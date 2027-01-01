// Lua 5.1 for mods behind a flat C interface: one Lua state, one environment per mod, and limits.
//
// Lua never calls into Blood. A command is written to a buffer that the host reads afterwards. A
// query suspends the handler, which runs as a coroutine: `fire` returns, the host answers, and
// `answer` resumes it. So no Blood frame ever sits below Lua's longjmp.
#include <math.h>
#ifdef __linux__
#include <malloc.h>
#endif
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
#include "leyline.h"
#include "ldo.h"
#include "lgc.h"
#include "lobject.h"
#include "lstate.h"
#include "lstring.h"
#include "ltable.h"
#include "ltm.h"

enum { HOOK = 1000, MAX_DEPTH = 16, TRACE_LINES = 12 };
#define PRELUDE "leyline"

typedef struct { uint8_t* p; size_t n, cap; } Buf;

typedef struct {
  char* name;
  uint32_t owner;          // what its memory is counted under
  int env, handlers;       // registry references: its globals; event name -> list of functions
} Mod;

typedef struct {
  lua_State *L, *run;      // the main thread, which runs no mod code, and the coroutine that does
  int run_ref, enter_ref, fn_ref, base_ref;
  Mod* mods; int mod_count;
  size_t* bytes; uint32_t owners;  // live memory by owner; owner 0 is the runtime itself
  uint32_t owner;
  uint64_t steps, max_steps;
  size_t max_memory;
  int guarded, loading;    // running mod code; running a mod's top level
  Mod* mod;                // whose code runs
  int at_mod, at_handler, handler_count;  // progress of the current event
  int only;                // the one mod it is for, or -1
  Buf events;              // the names `on` takes; any when there are none
  Buf event, args, out, ask, reply, at, trace;
} Runtime;

// ---- buffers

static void put(Buf* b, const void* p, size_t n) {
  if (b->n + n > b->cap) {
    b->cap = (b->n + n) * 2 + 64;
    b->p = realloc(b->p, b->cap);
    if (!b->p) { fputs("script: out of memory\n", stderr); abort(); }
  }
  if (n) memcpy(b->p + b->n, p, n);
  b->n += n;
}
static void put_u8(Buf* b, uint8_t x) { put(b, &x, 1); }
static void put_u32(Buf* b, uint32_t x) { put(b, &x, 4); }
static void put_text(Buf* b, const char* s) { put(b, s, strlen(s)); }
static void put_str(Buf* b, const void* s, size_t n) { put_u32(b, (uint32_t)n); put(b, s, n); }
static void set(Buf* b, const void* p, size_t n) { b->n = 0; put(b, p, n); }
static const char* cstr(Buf* b) { put_u8(b, 0); b->n--; return (const char*)b->p; }
static uint32_t get_u32(const uint8_t** p) { uint32_t x; memcpy(&x, *p, 4); *p += 4; return x; }
static const char* get_str(const uint8_t** p, size_t* n) { *n = get_u32(p); const char* s = (const char*)*p; *p += *n; return s; }

// ---- limits

static Runtime* runtime(lua_State* L) { return G(L)->ud; }
static int overdrawn(Runtime* rt) { return rt->guarded && rt->steps > rt->max_steps; }

// Whoever grows a block owns it. A growing request is refused past the budget too, which stops C code
// that builds strings without ever reaching the count hook.
static void* alloc(void* ud, void* ptr, size_t osize, size_t nsize) {
  Runtime* rt = ud;
  uint64_t* head = ptr ? (uint64_t*)ptr - 1 : NULL;
  uint32_t was = head ? (uint32_t)*head : rt->owner;
  if (nsize == 0) {
    if (head) { rt->bytes[was] -= osize; free(head); }
    return NULL;
  }
  if (nsize > osize) {
    size_t held = rt->bytes[rt->owner] + nsize - (was == rt->owner ? osize : 0);
    if (rt->guarded) rt->steps += (nsize - osize) >> 4;
    if (overdrawn(rt) || (rt->owner && held > rt->max_memory)) return NULL;
  }
  uint64_t* now = realloc(head, nsize + 8);
  if (!now) return nsize > osize ? NULL : ptr;
  uint32_t own = nsize > osize ? rt->owner : was;
  *now = own;
  rt->bytes[was] -= osize; rt->bytes[own] += nsize;
  return now + 1;
}

static int no_memory(lua_State* L) { (void)L; fputs("script: Lua failed outside a protected call\n", stderr); abort(); }

size_t ley_room(void* ud, size_t live) {
  size_t quarter = ((Runtime*)ud)->max_memory / 4;
  return live < quarter ? live : quarter;
}

void ley_count(lua_State* L, size_t n) {
  Runtime* rt = runtime(L);
  if (!rt->guarded) return;
  rt->steps += n;
  if (overdrawn(rt)) L->hookcount = 1;
}

// A memory error, because its message needs no memory; `overdrawn` tells the two apart later.
static void stop(lua_State* L) { luaD_throw(L, LUA_ERRMEM); }

void ley_spend(lua_State* L, size_t n) {
  ley_count(L, n);
  if (overdrawn(runtime(L))) stop(L);
}

static void hook(lua_State* L, lua_Debug* ar) {
  (void)ar;
  ley_spend(L, runtime(L)->guarded ? HOOK : 0);
}

// ---- where an error happened

static int frame(lua_State* L, int level, lua_Debug* ar) {
  if (!lua_getstack(L, level, ar)) return 0;
  lua_getinfo(L, "nSl", ar);
  return 1;
}
static int in_mod(const lua_Debug* ar) { return ar->currentline > 0 && strcmp(ar->source, "=" PRELUDE) != 0; }

static void put_place(lua_State* L, Buf* b) {
  lua_Debug ar; char line[LUA_IDSIZE + 32];
  for (int i = 0; frame(L, i, &ar); i++)
    if (in_mod(&ar)) { snprintf(line, sizeof line, "%s:%d: ", ar.short_src, ar.currentline); put_text(b, line); return; }
}

static void put_trace(lua_State* L, Buf* b) {
  lua_Debug ar; char line[LUA_IDSIZE + 128]; int lines = 0;
  for (int i = 0; frame(L, i, &ar); i++) {
    if (!in_mod(&ar)) continue;
    if (lines++ == TRACE_LINES) { put_text(b, "...\n"); return; }
    snprintf(line, sizeof line, "%s:%d: in %s%.60s\n", ar.short_src, ar.currentline,
             *ar.what == 'm' ? "the main chunk" : ar.name ? "" : "a function", *ar.what != 'm' && ar.name ? ar.name : "");
    put_text(b, line);
  }
}

// luaL_error, but blaming the mod's line when the caller is the prelude.
static int fail(lua_State* L, const char* format, const char* a) {
  Buf place = {0}; put_place(L, &place);
  char text[LUA_IDSIZE + 32]; snprintf(text, sizeof text, "%s", place.n ? cstr(&place) : ""); free(place.p);
  lua_pushstring(L, text); lua_pushfstring(L, format, a); lua_concat(L, 2);
  return lua_error(L);
}

// ---- values, in a fixed order

typedef struct { TValue key; const TValue* value; } Entry;

static int rank(const TValue* v) {
  switch (ttype(v)) { case LUA_TNUMBER: return 0; case LUA_TSTRING: return 1; case LUA_TBOOLEAN: return 2; case LUA_TTABLE: return 3; default: return 4; }
}
static uint32_t id(const TValue* v) { return ttistable(v) ? hvalue(v)->id : ttisfunction(v) ? clvalue(v)->c.id : 0; }

// Numbers, strings by bytes, booleans, then tables and functions by age.
static int compare(const void* x, const void* y) {
  const TValue *a = x, *b = y;
  int r = rank(a), d = r - rank(b);
  if (d) return d;
  if (r == 0) return (nvalue(a) > nvalue(b)) - (nvalue(a) < nvalue(b));
  if (r == 1) {
    size_t n = tsvalue(a)->len, m = tsvalue(b)->len;
    d = memcmp(svalue(a), svalue(b), n < m ? n : m);
    return d ? d : (n > m) - (n < m);
  }
  if (r == 2) return bvalue(a) - bvalue(b);
  return (id(a) > id(b)) - (id(a) < id(b));
}

static size_t slots(const Table* t) { return (size_t)t->sizearray + (size_t)sizenode(t); }

// The table's entry in slot `i`, or no value.
static int entry(const Table* t, size_t i, Entry* e) {
  if (i < (size_t)t->sizearray) { setnvalue(&e->key, (double)(i + 1)); e->value = &t->array[i]; }
  else { Node* n = gnode(t, i - (size_t)t->sizearray); e->key.value = gkey(n)->value; e->key.tt = gkey(n)->tt; e->value = gval(n); }
  return !ttisnil(e->value);
}

// All entries in order, for the caller to free.
static Entry* entries(const Table* t, size_t* count) {
  size_t n = 0, all = slots(t); int sorted = 1; Entry e;
  for (size_t i = 0; i < all; i++) n += (size_t)entry(t, i, &e);
  Entry* es = malloc((n + 1) * sizeof(Entry));
  if (!es) no_memory(NULL);
  n = 0;
  for (size_t i = 0; i < all; i++)
    if (entry(t, i, &es[n])) { if (n && compare(&es[n - 1], &es[n]) > 0) sorted = 0; n++; }
  if (!sorted) qsort(es, n, sizeof(Entry), compare);
  *count = n;
  return es;
}

typedef struct { Buf* b; size_t limit, work; int text; char path[160]; char why[80]; } Writer;

static void write_number(Writer* w, double x) {
  if (!w->text) { put_u8(w->b, 3); put(w->b, &x, 8); return; }
  char s[40];
  if (isnan(x)) strcpy(s, "nan"); else if (isinf(x)) strcpy(s, x > 0 ? "inf" : "-inf");
  else { snprintf(s, sizeof s, "%.14g", x); if (strtod(s, NULL) != x) snprintf(s, sizeof s, "%.17g", x); }
  put_text(w->b, s);
}

static void write_string(Writer* w, const char* s, size_t n) {
  if (!w->text) { put_u8(w->b, 4); put_str(w->b, s, n); return; }
  put_u8(w->b, '"');
  for (size_t i = 0; i < n; i++) {
    unsigned char c = (unsigned char)s[i]; char esc[8];
    if (c < 32 || c > 126 || c == '"' || c == '\\') { snprintf(esc, sizeof esc, "\\%03d", c); put_text(w->b, esc); } else put_u8(w->b, c);
  }
  put_u8(w->b, '"');
}

// Puts the key in front of the path to the value that could not be written.
static void blame(Writer* w, const TValue* key) {
  char rest[sizeof w->path]; strcpy(rest, w->path);
  if (ttisstring(key)) snprintf(w->path, sizeof w->path, ".%.40s%.100s", svalue(key), rest);
  else if (ttisnumber(key)) snprintf(w->path, sizeof w->path, "[%.14g]%.100s", nvalue(key), rest);
  else snprintf(w->path, sizeof w->path, "[%s]%.100s", luaT_typenames[ttype(key)], rest);
}

// Plain data only. False, with `why` and `path` set, when there is something else in it.
static int write_value(Writer* w, const TValue* v, int depth) {
  if (w->b->n > w->limit) { snprintf(w->why, sizeof w->why, "more than %zu bytes", w->limit); return 0; }
  switch (ttype(v)) {
    case LUA_TNIL: put_u8(w->b, 0); return 1;
    case LUA_TBOOLEAN: if (w->text) put_text(w->b, bvalue(v) ? "true" : "false"); else put_u8(w->b, bvalue(v) ? 2 : 1); return 1;
    case LUA_TNUMBER: write_number(w, nvalue(v)); return 1;
    case LUA_TSTRING: write_string(w, svalue(v), tsvalue(v)->len); return 1;
    case LUA_TTABLE: break;
    default: snprintf(w->why, sizeof w->why, "a %s", luaT_typenames[ttype(v)]); return 0;
  }
  if (depth == MAX_DEPTH) { snprintf(w->why, sizeof w->why, "tables nested more than %d deep (one that holds itself?)", MAX_DEPTH); return 0; }
  size_t n; Entry* es = entries(hvalue(v), &n);
  w->work += slots(hvalue(v)) / 4 + n * 8;
  if (w->text) put_u8(w->b, '{'); else { put_u8(w->b, 5); put_u32(w->b, (uint32_t)n); }
  int ok = 1;
  for (size_t i = 0; ok && i < n; i++) {
    if (w->text) put_text(w->b, i ? ",[" : "[");
    ok = write_value(w, &es[i].key, depth + 1);
    if (w->text) put_text(w->b, "]=");
    ok = ok && write_value(w, es[i].value, depth + 1);
    if (!ok) blame(w, &es[i].key);
  }
  free(es);
  if (w->text) put_u8(w->b, '}');
  return ok;
}

// Writes the arguments of the running C function from `from` on: their number, then each. If one can't
// be written the buffer goes back to `undo` bytes.
static void write_args(lua_State* L, Buf* b, int from, const char* what, size_t undo) {
  Writer w = { .b = b, .limit = undo + runtime(L)->max_memory };
  int top = lua_gettop(L), ok = 1, i;
  put_u32(b, (uint32_t)(top >= from ? top - from + 1 : 0));
  for (i = from; ok && i <= top; i++) ok = write_value(&w, L->base + i - 1, 0);
  if (!ok) {
    b->n = undo;
    char text[320]; snprintf(text, sizeof text, "value %d%s of %.60s is %s, which can't leave Lua", i - from, w.path, what, w.why);
    fail(L, "%s", text);
  }
  ley_spend(L, w.work + 1);
}

static void read_value(lua_State* L, const uint8_t** p) {
  luaL_checkstack(L, 4, "values nested too deep");
  switch (*(*p)++) {
    case 0: lua_pushnil(L); return;
    case 1: lua_pushboolean(L, 0); return;
    case 2: lua_pushboolean(L, 1); return;
    case 3: { double x; memcpy(&x, *p, 8); *p += 8; lua_pushnumber(L, x); return; }
    case 4: { size_t n; const char* s = get_str(p, &n); lua_pushlstring(L, s, n); return; }
  }
  uint32_t n = get_u32(p);
  lua_createtable(L, 0, n < 1024 ? (int)n : 1024);
  while (n--) {
    read_value(L, p); read_value(L, p);
    if (lua_isnil(L, -2) || (lua_type(L, -2) == LUA_TNUMBER && isnan(lua_tonumber(L, -2)))) lua_pop(L, 2); else lua_rawset(L, -3);
  }
}

static int damaged(lua_State* L) { return luaL_error(L, "the saved state is damaged"); }

// Reads what write_value wrote as text. Not through the Lua compiler: saved state is data.
static void parse_value(lua_State* L, const char** p, int depth) {
  luaL_checkstack(L, 4, "state");
  const char* s = *p;
  if (depth > MAX_DEPTH + 1) damaged(L);
  if (*s == '{') {
    lua_newtable(L); s++;
    while (*s != '}') {
      if (*s != '[') damaged(L);
      s++; parse_value(L, &s, depth + 1);
      if (s[0] != ']' || s[1] != '=' || (lua_type(L, -1) == LUA_TNUMBER && isnan(lua_tonumber(L, -1)))) damaged(L);
      s += 2; parse_value(L, &s, depth + 1);
      lua_rawset(L, -3);
      if (*s == ',') s++; else if (*s != '}') damaged(L);
    }
    s++;
  } else if (*s == '"') {
    luaL_Buffer b; luaL_buffinit(L, &b);
    for (s++; *s != '"'; s++) {
      if (*s == 0) damaged(L);
      if (*s != '\\') { luaL_addchar(&b, *s); continue; }
      int c = 0;
      for (int i = 0; i < 3; i++) { s++; if (*s < '0' || *s > '9') damaged(L); c = c * 10 + *s - '0'; }
      if (c > 255) damaged(L);
      luaL_addchar(&b, (char)c);
    }
    s++; luaL_pushresult(&b);
  } else if (!strncmp(s, "true", 4)) { lua_pushboolean(L, 1); s += 4; }
  else if (!strncmp(s, "false", 5)) { lua_pushboolean(L, 0); s += 5; }
  else { char* end; double x = strtod(s, &end); if (end == s) damaged(L); lua_pushnumber(L, x); s = end; }
  *p = s;
}

// ---- what mods see

// Lua 5.1's tostring shows addresses, which differ from run to run.
static int l_tostring(lua_State* L) {
  luaL_checkany(L, 1);
  if (luaL_callmeta(L, 1, "__tostring")) return 1;
  switch (lua_type(L, 1)) {
    case LUA_TNUMBER: case LUA_TSTRING: lua_pushvalue(L, 1); lua_tostring(L, -1); break;
    case LUA_TBOOLEAN: lua_pushstring(L, lua_toboolean(L, 1) ? "true" : "false"); break;
    default: lua_pushstring(L, luaL_typename(L, 1));
  }
  return 1;
}

static int l_pairs_step(lua_State* L) {
  int n = (int)lua_objlen(L, lua_upvalueindex(2));
  for (int i = (int)lua_tointeger(L, lua_upvalueindex(3)) + 1; i <= n; i++) {
    lua_rawgeti(L, lua_upvalueindex(2), i);
    lua_pushvalue(L, -1); lua_rawget(L, lua_upvalueindex(1));
    if (!lua_isnil(L, -1)) { lua_pushinteger(L, i); lua_replace(L, lua_upvalueindex(3)); return 2; }  // else removed during the loop
    lua_pop(L, 2);
  }
  lua_pushinteger(L, n); lua_replace(L, lua_upvalueindex(3));
  return 0;
}

// Sorted, over the keys as they were at the start. Lua's own order depends on how the table was built,
// so it would change when state is saved and restored.
static int l_pairs(lua_State* L) {
  luaL_checktype(L, 1, LUA_TTABLE); lua_settop(L, 1);
  const Table* t = hvalue(L->base);
  size_t n = 0; Entry e;
  for (size_t i = 0; i < slots(t); i++) n += (size_t)entry(t, i, &e);
  ley_spend(L, slots(t) / 4 + n * 4);
  lua_createtable(L, (int)n, 0);
  Entry* es = entries(t, &n);
  Table* keys = hvalue(L->base + 1);
  for (size_t i = 0; i < n; i++) { setobj2t(L, &keys->array[i], &es[i].key); luaC_barriert(L, keys, &es[i].key); }
  free(es);
  lua_pushinteger(L, 0);
  lua_pushcclosure(L, l_pairs_step, 3);
  return 1;
}

// In the order of pairs, so it has to look at the whole table.
static int l_next(lua_State* L) {
  luaL_checktype(L, 1, LUA_TTABLE); lua_settop(L, 2);
  const Table* t = hvalue(L->base); const TValue* after = L->base + 1;
  Entry best, e; int found = 0;
  ley_spend(L, slots(t));
  for (size_t i = 0; i < slots(t); i++)
    if (entry(t, i, &e) && (ttisnil(after) || compare(&e.key, after) > 0) && (!found || compare(&e.key, &best.key) < 0)) { best = e; found = 1; }
  if (!found) { lua_pushnil(L); return 1; }
  setobj2s(L, L->top, &best.key); incr_top(L);
  setobj2s(L, L->top, best.value); incr_top(L);
  return 2;
}

// Library functions whose work can far exceed one instruction, counted by what they go through.
enum { BY_RESULTS, BY_LENGTH, BY_REPEATS, BY_SLOTS, BY_SORT, BY_SHIFT };
static int counted(lua_State* L) {
  lua_CFunction f = lua_tocfunction(L, lua_upvalueindex(1));
  size_t n = 0;
  switch (lua_tointeger(L, lua_upvalueindex(2))) {
    case BY_LENGTH: if (lua_type(L, 1) == LUA_TSTRING) n = lua_objlen(L, 1) / 4; break;
    case BY_REPEATS: { double x = luaL_checknumber(L, 2); if (x > 0) n = x < 1e15 ? (size_t)x : (size_t)1e15; break; }
    case BY_SLOTS: luaL_checktype(L, 1, LUA_TTABLE); n = slots(hvalue(L->base)); break;
    case BY_SORT: luaL_checktype(L, 1, LUA_TTABLE); n = lua_objlen(L, 1); n *= 2 * (size_t)ceillog2((unsigned)n + 2); break;
    case BY_SHIFT: {
      luaL_checktype(L, 1, LUA_TTABLE);
      if (lua_gettop(L) < 2) break;
      double size = (double)lua_objlen(L, 1), at = lua_tonumber(L, 2);
      if (lua_toboolean(L, lua_upvalueindex(3)) && lua_gettop(L) == 2) break;  // insert(t, value) appends
      luaL_argcheck(L, lua_type(L, 2) == LUA_TNUMBER && at >= 1, 2, "position out of bounds");
      if (at < size) n = (size_t)(size - at);
      break;
    }
  }
  ley_spend(L, n);
  n = (size_t)f(L);
  ley_count(L, n / 4);
  return (int)n;
}

static int l_on(lua_State* L) {
  Runtime* rt = runtime(L);
  size_t n; const char* name = luaL_checklstring(L, 1, &n); luaL_checktype(L, 2, LUA_TFUNCTION); lua_settop(L, 2);
  if (rt->events.n) {
    const uint8_t* p = rt->events.p;
    uint32_t left = get_u32(&p);
    for (; left; left--) { size_t m; const char* s = get_str(&p, &m); if (m == n && !memcmp(s, name, n)) break; }
    if (!left) return fail(L, "there is no event \"%s\"", name);
  }
  lua_rawgeti(L, LUA_REGISTRYINDEX, rt->mod->handlers);
  lua_pushvalue(L, 1); lua_rawget(L, 3);
  if (lua_isnil(L, 4)) { lua_settop(L, 3); lua_newtable(L); lua_pushvalue(L, 1); lua_pushvalue(L, 4); lua_rawset(L, 3); }
  lua_pushvalue(L, 2); lua_rawseti(L, 4, (int)lua_objlen(L, 4) + 1);
  return 0;
}

static const char* host_name(lua_State* L, int at) {
  const char* name = lua_tostring(L, at);
  if (runtime(L)->loading) fail(L, "%s can only be called from an event handler", name);
  return name;
}

static int l_command(lua_State* L) {
  Runtime* rt = runtime(L); size_t n, was = rt->out.n;
  const char* name = host_name(L, lua_upvalueindex(1));
  if (was > rt->max_memory) fail(L, "%s: too many commands from one event", name);
  lua_tolstring(L, lua_upvalueindex(1), &n);
  put_u8(&rt->out, 'C'); put_str(&rt->out, rt->mod->name, strlen(rt->mod->name)); put_str(&rt->out, name, n);
  write_args(L, &rt->out, 1, name, was);
  return 0;
}

// ---- running handlers

// yield() or ask(name, ...): suspends, for the prelude to pass on or the host to answer.
static int suspend(lua_State* L) {
  if (L->nCcalls > L->baseCcalls)
    return fail(L, "%s", "the world can't be asked from inside a sort, gsub, metamethod or iterator function: ask before it");
  return lua_yield(L, 0);
}
static int l_yield(lua_State* L) { return suspend(L); }
static int l_ask(lua_State* L) {
  Runtime* rt = runtime(L); size_t n;
  const char* name = host_name(L, 1);
  lua_tolstring(L, 1, &n);
  rt->ask.n = 0; put_str(&rt->ask, name, n);
  write_args(L, &rt->ask, 2, name, 0);
  return suspend(L);
}
static int l_answer(lua_State* L) { const uint8_t* p = runtime(L)->reply.p; read_value(L, &p); return 1; }

static int l_thread(lua_State* L) {
  luaL_checkany(L, 1);
  lua_State* co = lua_newthread(L);
  lua_pushvalue(L, 1); lua_xmove(L, co, 1);
  return 1;
}

// resume(co, ...) gives nothing when `co` asked the host, else true and results, or false and the error.
// Depth and instruction counts carry over, so nesting pcall escapes neither limit.
static int l_resume(lua_State* L) {
  Runtime* rt = runtime(L); lua_State* co = lua_tothread(L, 1); int n = lua_gettop(L) - 1;
  co->nCcalls = L->nCcalls; co->hookcount = L->hookcount;
  if (n > 0) {  // `co` isn't running, so an error while its stack grows has to land in this thread
    co->errorJmp = L->errorJmp;
    if (!lua_checkstack(co, n)) { co->errorJmp = NULL; return luaL_error(L, "too many arguments"); }
    co->errorJmp = NULL;
    lua_xmove(L, co, n);
  }
  int status = lua_resume(co, n);
  L->hookcount = co->hookcount;
  if (status == LUA_YIELD) return 0;
  if (overdrawn(rt)) {  // the one error pcall can't catch
    if (!rt->at.n) put_place(co, &rt->at);
    put_trace(co, &rt->trace);
    stop(L);
  }
  n = status ? 1 : lua_gettop(co);
  luaL_checkstack(L, n + 1, "too many results");
  lua_pushboolean(L, status == 0); lua_xmove(co, L, n);
  return n + 1;
}

static int l_begin(lua_State* L) {
  Runtime* rt = runtime(L);
  lua_rawgeti(L, LUA_REGISTRYINDEX, rt->fn_ref);
  if (rt->loading) return 1;
  const uint8_t* p = rt->args.p; uint32_t n = get_u32(&p);
  luaL_checkstack(L, (int)n, "too many arguments");
  for (uint32_t i = 0; i < n; i++) read_value(L, &p);
  return (int)n + 1;
}

static int l_finish(lua_State* L) {
  Runtime* rt = runtime(L); int n = lua_gettop(L), any = 0; size_t was = rt->out.n;
  for (int i = 1; i <= n; i++) any |= !lua_isnil(L, i);
  if (rt->loading || !any) return 0;
  put_u8(&rt->out, 'R'); put_str(&rt->out, rt->mod->name, strlen(rt->mod->name));
  write_args(L, &rt->out, 1, "what the handler returned", was);
  return 0;
}

// pcall is a coroutine here because Lua 5.1 can't suspend across its own.
static const char prelude[] =
  "local thread, resume, yield, ask, answer, begin, finish = ...\n"
  "local function settle(co, done, ...)\n"
  "  if done == nil then yield() return settle(co, resume(co)) end\n"
  "  return done, ...\n"
  "end\n"
  "local function pcall(f, ...) local co = thread(f) return settle(co, resume(co, ...)) end\n"
  "local function handled(handler, ok, ...) if ok then return true, ... end return false, handler(...) end\n"
  "local function xpcall(f, handler) return handled(handler, pcall(f)) end\n"
  "local function call(f, ...) return f(...) end\n"
  "local function enter() finish(call(begin())) end\n"
  // One that is a command as well: what was answered goes with the command, in front of its arguments.
  "local function query(name, act)\n"
  "  if not act then return function(...) ask(name, ...) return answer() end end\n"
  "  return function(...) ask(name, ...) local got = answer() if got ~= nil then act(got, ...) end return got end\n"
  "end\n"
  "return enter, pcall, xpcall, query\n";

static void new_runner(Runtime* rt) {
  rt->run = lua_newthread(rt->L);
  lua_rawseti(rt->L, LUA_REGISTRYINDEX, rt->run_ref);
}

static void put_failure(Runtime* rt, const char* message, size_t n) {
  put_u8(&rt->out, 'E'); put_str(&rt->out, rt->mod->name, strlen(rt->mod->name));
  put_str(&rt->out, message, n); put_str(&rt->out, rt->trace.p, rt->trace.n);
}

// Runs the coroutine until it ends (0), fails (-1, reported in `out`) or asks the host (1).
static int go(Runtime* rt) {
  rt->guarded = 1; rt->owner = rt->mod->owner;
  int status = lua_resume(rt->run, 0), over = overdrawn(rt);
  rt->guarded = 0; rt->owner = 0;
  if (status == LUA_YIELD) return 1;
  if (status == 0) { lua_settop(rt->run, 0); return 0; }
  if (!rt->at.n) put_place(rt->run, &rt->at);
  put_trace(rt->run, &rt->trace);
  char text[120]; size_t n; const char* s = lua_tolstring(rt->run, -1, &n);
  if (over) snprintf(text, sizeof text, "ran past its budget of %llu steps", (unsigned long long)rt->max_steps);
  else if (status == LUA_ERRMEM) snprintf(text, sizeof text, "went past its memory limit of %zu bytes", rt->max_memory);
  else if (!s) snprintf(text, sizeof text, "the error is a %s", luaL_typename(rt->run, -1));
  if (over || status == LUA_ERRMEM || !s) { put_text(&rt->at, text); s = (const char*)rt->at.p; n = rt->at.n; }
  put_failure(rt, s, n);
  new_runner(rt);
  if (status == LUA_ERRMEM) lua_gc(rt->L, LUA_GCCOLLECT, 0);
  return -1;
}

// Calls the function on top of the main stack as `mod`.
static int enter(Runtime* rt, Mod* mod) {
  lua_rawseti(rt->L, LUA_REGISTRYINDEX, rt->fn_ref);
  rt->mod = mod; rt->steps = 0; rt->at.n = rt->trace.n = 0;
  if (lua_status(rt->run) == LUA_YIELD) new_runner(rt);  // the host never answered
  lua_rawgeti(rt->L, LUA_REGISTRYINDEX, rt->enter_ref); lua_xmove(rt->L, rt->run, 1);
  rt->run->hookcount = rt->run->basehookcount;
  return go(rt);
}

// The rest of the current event. 1 when a handler asks the host, 0 at the end.
static uint32_t resume_event(Runtime* rt) {
  lua_State* L = rt->L;
  for (; rt->at_mod < rt->mod_count; rt->at_mod++, rt->at_handler = 0) {
    Mod* m = &rt->mods[rt->at_mod];
    if (rt->only != -1 && rt->only != rt->at_mod) continue;
    for (;;) {
      lua_rawgeti(L, LUA_REGISTRYINDEX, m->handlers);
      lua_pushlstring(L, (const char*)rt->event.p, rt->event.n); lua_rawget(L, -2);
      if (rt->at_handler == 0) rt->handler_count = lua_istable(L, -1) ? (int)lua_objlen(L, -1) : 0;  // not those added meanwhile
      if (rt->at_handler == rt->handler_count) { lua_settop(L, 0); break; }
      lua_rawgeti(L, -1, ++rt->at_handler); lua_replace(L, 1); lua_settop(L, 1);
      if (enter(rt, m) == 1) return 1;
    }
  }
  return 0;
}

// ---- loading

static void copy_table(lua_State* L, int from, int depth) {
  lua_newtable(L);
  for (lua_pushnil(L); lua_next(L, from);) {
    if (depth && lua_istable(L, -1)) { copy_table(L, lua_gettop(L), depth - 1); lua_remove(L, -2); }
    lua_pushvalue(L, -2); lua_insert(L, -2); lua_rawset(L, -4);
  }
}

typedef struct { Mod* mod; const char* state; } Build;

static int build(lua_State* L) {
  Build* b = lua_touserdata(L, 1); Runtime* rt = runtime(L);
  lua_rawgeti(L, LUA_REGISTRYINDEX, rt->base_ref);
  copy_table(L, lua_gettop(L), 1);
  lua_pushvalue(L, -1); lua_setfield(L, -2, "_G");
  if (*b->state) {
    const char* s = b->state;
    parse_value(L, &s, 0);
    if (*s || !lua_istable(L, -1)) damaged(L);
  } else lua_newtable(L);
  lua_setfield(L, -2, "state");
  lua_rawseti(L, LUA_REGISTRYINDEX, b->mod->env);
  lua_newtable(L); lua_rawseti(L, LUA_REGISTRYINDEX, b->mod->handlers);
  return 0;
}

static int slot(lua_State* L) { lua_pushboolean(L, 0); return luaL_ref(L, LUA_REGISTRYINDEX); }

static uint32_t free_owner(Runtime* rt) {
  for (uint32_t o = 1;; o++) {
    int taken = 0;
    for (int i = 0; i < rt->mod_count; i++) taken |= rt->mods[i].owner == o;
    if (taken) continue;
    if (o == rt->owners) {
      rt->bytes = realloc(rt->bytes, ++rt->owners * sizeof *rt->bytes);
      if (!rt->bytes) no_memory(NULL);
      rt->bytes[o] = 0;
    }
    return o;
  }
}

static void drop(Runtime* rt, Mod* m) {
  luaL_unref(rt->L, LUA_REGISTRYINDEX, m->env); luaL_unref(rt->L, LUA_REGISTRYINDEX, m->handlers); free(m->name);
}

static int find(Runtime* rt, const char* name, size_t n) {
  for (int i = 0; i < rt->mod_count; i++) if (strlen(rt->mods[i].name) == n && !memcmp(rt->mods[i].name, name, n)) return i;
  return -1;
}

// Reports what is on top of the main stack as the reason a mod did not load.
static int refuse(Runtime* rt, int status) {
  char text[80]; size_t n; const char* s = lua_tolstring(rt->L, -1, &n);
  if (status == LUA_ERRMEM) { snprintf(text, sizeof text, "went past its memory limit of %zu bytes", rt->max_memory); s = text; n = strlen(s); }
  rt->trace.n = 0; put_failure(rt, s, n); lua_settop(rt->L, 0);
  return 0;
}

static int run_files(Runtime* rt, Mod* m, const uint8_t* files, const char* state) {
  lua_State* L = rt->L; Build b = { m, state };
  rt->mod = m;
  rt->owner = m->owner; int status = lua_cpcall(L, build, &b); rt->owner = 0;
  if (status) return refuse(rt, status);
  for (uint32_t count = get_u32(&files); count--;) {
    size_t name_n, n; const char* name = get_str(&files, &name_n); const char* text = get_str(&files, &n);
    lua_pushfstring(L, "@%s/", m->name); lua_pushlstring(L, name, name_n); lua_concat(L, 2);
    if (n && text[0] == LUA_SIGNATURE[0]) { lua_pushfstring(L, "%s: precompiled code is not accepted", lua_tostring(L, 1) + 1); return refuse(rt, 0); }
    rt->owner = m->owner; status = luaL_loadbuffer(L, text, n, lua_tostring(L, 1)); rt->owner = 0;
    if (status) return refuse(rt, status);
    lua_rawgeti(L, LUA_REGISTRYINDEX, m->env); lua_setfenv(L, 2);
    rt->loading = 1; status = enter(rt, m); rt->loading = 0;
    lua_settop(L, 0);
    if (status) return 0;
  }
  return 1;
}

// ---- the interface

static void add(lua_State* L, const char* name, int kind, int appends) {  // wraps the field `name` of the table on top
  lua_getfield(L, -1, name); lua_pushinteger(L, kind); lua_pushboolean(L, appends);
  lua_pushcclosure(L, counted, 3); lua_setfield(L, -2, name);
}
static void clear(lua_State* L, const char* name) { lua_pushnil(L); lua_setfield(L, -2, name); }

// The table every mod's globals are copied from. Only what is named here can be reached.
static void make_base(Runtime* rt) {
  static const luaL_Reg libs[] = { {"", luaopen_base}, {LUA_TABLIBNAME, luaopen_table}, {LUA_STRLIBNAME, luaopen_string}, {LUA_MATHLIBNAME, luaopen_math} };
  static const char* const keep[] = { "assert", "error", "getmetatable", "ipairs", "rawequal", "rawget", "rawset", "select", "setmetatable",
                                      "tonumber", "type", "unpack", "math", "string", "table" };
  lua_State* L = rt->L;
  for (size_t i = 0; i < sizeof libs / sizeof *libs; i++) { lua_pushcfunction(L, libs[i].func); lua_pushstring(L, libs[i].name); lua_call(L, 1, 0); }
  lua_newtable(L);
  for (size_t i = 0; i < sizeof keep / sizeof *keep; i++) { lua_getglobal(L, keep[i]); lua_setfield(L, -2, keep[i]); }
  lua_pushcfunction(L, l_tostring); lua_setfield(L, -2, "tostring");
  lua_pushcfunction(L, l_pairs); lua_setfield(L, -2, "pairs");
  lua_pushcfunction(L, l_next); lua_setfield(L, -2, "next");
  lua_pushcfunction(L, l_on); lua_setfield(L, -2, "on");
  add(L, "tonumber", BY_LENGTH, 0); add(L, "unpack", BY_RESULTS, 0); add(L, "select", BY_RESULTS, 0);
  lua_getfield(L, -1, "string"); add(L, "rep", BY_REPEATS, 0); add(L, "byte", BY_RESULTS, 0); clear(L, "gfind"); lua_pop(L, 1);
  lua_getfield(L, -1, "table"); add(L, "sort", BY_SORT, 0); add(L, "concat", BY_SLOTS, 0); add(L, "maxn", BY_SLOTS, 0);
  add(L, "insert", BY_SHIFT, 1); add(L, "remove", BY_SHIFT, 0);
  clear(L, "foreach"); clear(L, "foreachi"); clear(L, "getn"); clear(L, "setn"); lua_pop(L, 1);
  lua_getfield(L, -1, "math"); clear(L, "random"); clear(L, "randomseed"); lua_pop(L, 1);
  // ("x"):upper() goes through the strings' metatable, which all mods share: keep it out of their reach.
  lua_pushliteral(L, ""); lua_getmetatable(L, -1); lua_pushboolean(L, 0); lua_setfield(L, -2, "__metatable");
  lua_newtable(L); lua_getfield(L, 1, "string");
  for (lua_pushnil(L); lua_next(L, -2);) { lua_pushvalue(L, -2); lua_insert(L, -2); lua_rawset(L, -5); }
  lua_pop(L, 1); lua_setfield(L, -2, "__index"); lua_settop(L, 1);
}

// Adds the functions for `names` to the base table; a name like "world.say" goes in a table `world`.
static void add_host(lua_State* L, const uint8_t* names, int query) {
  for (uint32_t count = get_u32(&names); count--;) {
    size_t n; const char* name = get_str(&names, &n); const char* dot = memchr(name, '.', n);
    lua_pushvalue(L, 1);
    if (dot) {
      lua_pushlstring(L, name, (size_t)(dot - name)); lua_pushvalue(L, -1); lua_rawget(L, 1);
      if (!lua_istable(L, -1)) { lua_pop(L, 1); lua_newtable(L); lua_pushvalue(L, -2); lua_pushvalue(L, -2); lua_rawset(L, 1); }
      lua_pushlstring(L, dot + 1, n - (size_t)(dot + 1 - name));
    } else lua_pushlstring(L, name, n);
    if (query) { lua_pushvalue(L, 2); lua_pushlstring(L, name, n); lua_pushvalue(L, -3); lua_rawget(L, -5); lua_call(L, 2, 1); }
    else { lua_pushlstring(L, name, n); lua_pushcclosure(L, l_command, 1); }
    lua_rawset(L, -3); lua_settop(L, 2);
  }
}

// One heap for all threads. glibc gives each thread its own, and what one thread makes and another frees leaves holes
// that are hardly used again. Large blocks stay out of it: glibc would take them in once it has seen a few.
void ley_script_one_heap(void) {
#ifdef __GLIBC__
  mallopt(M_ARENA_MAX, 1);
  mallopt(M_MMAP_THRESHOLD, 128 * 1024);
#endif
}

// Gives what lies free between things still in use back to the system. Without it everyone who logs in and out
// leaves about 8 KB of holes. Takes a fifth of a millisecond.
void ley_script_tidy(void) {
#ifdef __GLIBC__
  malloc_trim(0);
#endif
}

uint64_t ley_script_new(const uint8_t* commands, size_t cn, const uint8_t* queries, size_t qn, uint64_t max_steps, uint64_t max_memory) {
  (void)cn; (void)qn;
  Runtime* rt = calloc(1, sizeof *rt);
  rt->bytes = calloc(1, sizeof *rt->bytes); rt->owners = 1;
  rt->max_steps = max_steps; rt->max_memory = max_memory;
  lua_State* L = rt->L = lua_newstate(alloc, rt);
  if (!L) no_memory(NULL);
  lua_atpanic(L, no_memory);
  lua_gc(L, LUA_GCSETSTEPMUL, 400);
  // Lua makes these messages outside any protected call, so they must exist before memory runs out.
  static const char* const fixed[] = { "error in error handling", "C stack overflow", "cannot resume non-suspended coroutine" };
  for (int i = 0; i < 3; i++) luaS_fix(luaS_new(L, fixed[i]));
  lua_sethook(L, hook, LUA_MASKCOUNT, HOOK);
  make_base(rt);
  static const lua_CFunction parts[] = { l_thread, l_resume, l_yield, l_ask, l_answer, l_begin, l_finish };
  if (luaL_loadbuffer(L, prelude, sizeof prelude - 1, "=" PRELUDE)) no_memory(L);
  for (int i = 0; i < 7; i++) lua_pushcfunction(L, parts[i]);
  lua_call(L, 7, 4);  // base, enter, pcall, xpcall, query
  lua_pushvalue(L, 2); rt->enter_ref = luaL_ref(L, LUA_REGISTRYINDEX);
  lua_pushvalue(L, 3); lua_setfield(L, 1, "pcall");
  lua_pushvalue(L, 4); lua_setfield(L, 1, "xpcall");
  lua_replace(L, 2); lua_settop(L, 2);
  add_host(L, commands, 0); add_host(L, queries, 1);
  lua_settop(L, 1); rt->base_ref = luaL_ref(L, LUA_REGISTRYINDEX);
  rt->fn_ref = slot(L); rt->run_ref = slot(L); new_runner(rt);
  lua_gc(L, LUA_GCCOLLECT, 0);
  return (uint64_t)(uintptr_t)rt;
}

// The only names that `on` takes from now on, or any for an empty list.
void ley_script_events(uint64_t h, const uint8_t* names, size_t n) {
  Runtime* rt = (Runtime*)(uintptr_t)h;
  const uint8_t* p = names;
  if (get_u32(&p)) set(&rt->events, names, n); else rt->events.n = 0;
}

void ley_script_close(uint64_t h) {
  Runtime* rt = (Runtime*)(uintptr_t)h;
  lua_close(rt->L);
  for (int i = 0; i < rt->mod_count; i++) free(rt->mods[i].name);
  Buf* all[] = { &rt->events, &rt->event, &rt->args, &rt->out, &rt->ask, &rt->reply, &rt->at, &rt->trace };
  for (size_t i = 0; i < sizeof all / sizeof *all; i++) free(all[i]->p);
  free(rt->mods); free(rt->bytes); free(rt);
}

static int save(Runtime* rt, const Mod* m) {  // into `out`; 0 with the reason there instead
  lua_State* L = rt->L; Writer w = { .b = &rt->out, .limit = rt->max_memory, .text = 1 };
  lua_rawgeti(L, LUA_REGISTRYINDEX, m->env); lua_pushliteral(L, "state"); lua_rawget(L, -2);
  int table = lua_istable(L, -1), ok = table && write_value(&w, L->top - 1, 0);
  lua_settop(L, 0);
  if (ok) return 1;
  char text[320];
  if (table) snprintf(text, sizeof text, "state%s is %s, which can't be saved", w.path, w.why);
  else snprintf(text, sizeof text, "state is no longer a table");
  set(&rt->out, text, strlen(text));
  return 0;
}

// 1 when the mod runs. 0 with a failure in `out` when it doesn't; a mod it would have replaced runs on.
uint32_t ley_script_load(uint64_t h, const uint8_t* name, size_t n, const uint8_t* files, size_t fn, const uint8_t* state, size_t sn) {
  (void)fn;
  Runtime* rt = (Runtime*)(uintptr_t)h; int old = find(rt, (const char*)name, n);
  Mod m = { .name = strndup((const char*)name, n), .owner = free_owner(rt), .env = slot(rt->L), .handlers = slot(rt->L) };
  Buf text = {0}; int ok = 1;
  rt->out.n = 0; rt->trace.n = 0; rt->mod = &m;
  if (old < 0) set(&text, state, sn);
  else {
    ok = save(rt, &rt->mods[old]); set(&text, rt->out.p, rt->out.n); rt->out.n = 0;
    if (!ok) put_failure(rt, cstr(&text), text.n);
  }
  ok = ok && run_files(rt, &m, files, cstr(&text));
  free(text.p);
  if (!ok) drop(rt, &m);
  else if (old >= 0) { drop(rt, &rt->mods[old]); rt->mods[old] = m; }
  else {
    rt->mods = realloc(rt->mods, (size_t)(rt->mod_count + 1) * sizeof(Mod));
    if (!rt->mods) no_memory(NULL);
    rt->mods[rt->mod_count++] = m;
  }
  rt->mod = NULL;
  lua_pushboolean(rt->L, 0); lua_rawseti(rt->L, LUA_REGISTRYINDEX, rt->fn_ref);
  lua_gc(rt->L, LUA_GCCOLLECT, 0);
  return (uint32_t)ok;
}

uint32_t ley_script_unload(uint64_t h, const uint8_t* name, size_t n) {
  Runtime* rt = (Runtime*)(uintptr_t)h; int i = find(rt, (const char*)name, n);
  if (i < 0) return 0;
  drop(rt, &rt->mods[i]);
  memmove(&rt->mods[i], &rt->mods[i + 1], (size_t)(--rt->mod_count - i) * sizeof(Mod));
  lua_pushboolean(rt->L, 0); lua_rawseti(rt->L, LUA_REGISTRYINDEX, rt->fn_ref);
  lua_gc(rt->L, LUA_GCCOLLECT, 0);
  return 1;
}

// 1 with the text in `out`, 0 with the reason there, 2 when there is no such mod.
uint32_t ley_script_save(uint64_t h, const uint8_t* name, size_t n) {
  Runtime* rt = (Runtime*)(uintptr_t)h; int i = find(rt, (const char*)name, n);
  rt->out.n = 0;
  return i < 0 ? 2 : (uint32_t)save(rt, &rt->mods[i]);
}

uint32_t ley_script_fire(uint64_t h, const uint8_t* event, size_t n, const uint8_t* args, size_t an) {
  Runtime* rt = (Runtime*)(uintptr_t)h;
  // An event for one mod alone carries that mod's name after a byte 1.
  const uint8_t* cut = n ? memchr(event, 1, n) : 0;
  rt->only = -1;
  if (cut) {
    size_t len = n - (size_t)(cut + 1 - event);
    rt->only = -2;
    for (int i = 0; i < rt->mod_count; i++) if (strlen(rt->mods[i].name) == len && !memcmp(rt->mods[i].name, cut + 1, len)) rt->only = i;
    n = (size_t)(cut - event);
  }
  set(&rt->event, event, n); set(&rt->args, args, an);
  rt->out.n = 0; rt->at_mod = rt->at_handler = 0;
  return resume_event(rt);
}

uint32_t ley_script_answer(uint64_t h, const uint8_t* value, size_t n) {
  Runtime* rt = (Runtime*)(uintptr_t)h;
  set(&rt->reply, value, n);
  return go(rt) == 1 ? 1 : resume_event(rt);
}

// Copies what fits of `out` (0) or the pending question (1), and gives its whole size.
uint64_t ley_script_read(uint64_t h, uint32_t which, uint8_t* to, size_t n) {
  Runtime* rt = (Runtime*)(uintptr_t)h; const Buf* b = which ? &rt->ask : &rt->out;
  if (n && b->n) memcpy(to, b->p, b->n < n ? b->n : n);
  return b->n;
}

uint64_t ley_script_memory(uint64_t h) {
  Runtime* rt = (Runtime*)(uintptr_t)h; size_t all = sizeof *rt;
  for (uint32_t i = 0; i < rt->owners; i++) all += rt->bytes[i];
  const Buf* bufs[] = { &rt->event, &rt->args, &rt->out, &rt->ask, &rt->reply, &rt->at, &rt->trace };
  for (size_t i = 0; i < sizeof bufs / sizeof *bufs; i++) all += bufs[i]->cap;
  return all;
}
