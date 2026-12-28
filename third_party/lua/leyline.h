/*
** Leyline: what the runtime around this copy of Lua provides (script/native/script.c).
** The count hook sees VM instructions only, so C loops report their work here.
*/
#ifndef leyline_h
#define leyline_h

#include "lua.h"

/* Counts work against the running call's budget; the next instruction stops an overdrawn call. */
void ley_count (lua_State *L, size_t steps);
/* The same, but stops the call at once. Only where an error may be raised. */
void ley_spend (lua_State *L, size_t steps);
/* How far the heap may grow past its live size before the next collection. */
size_t ley_room (void *ud, size_t live);

#endif
