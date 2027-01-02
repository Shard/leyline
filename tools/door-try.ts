#!/usr/bin/env bun
/**
 * Tries the door for agents with wrath-mcp's own SDK, on a server of its own.
 *
 *   tools/door-try.ts               starts a server, plays a first quest and a few checks, says what passed
 *   tools/door-try.ts up [held]     only starts the server, and says how to reach it
 *   tools/door-try.ts down          stops that one
 *   tools/door-try.ts only NAME...  some of the checks: entrance, firstQuests, spells, crafts, timers, shop, death, ways, rubbish, obstacles, steps, road, riding, shed, again, auction, arena, held, back, limits
 *   tools/door-try.ts pace [secs]   how fast one scripted character plays on a held clock, and where the time goes
 *
 * WRATH_MCP is a checkout of wrath-mcp with its packages installed (../wrathbench/wrath-mcp by default).
 * Ports are 38060 to 38062, or the three from DOOR_TRY_PORT; the state is in out/door-try. Build out/leyline first (tools/dev).
 */
import { existsSync, mkdirSync, openSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { spawn } from "node:child_process";
import { resolve } from "node:path";

const ROOT = resolve(import.meta.dir, "..");
const HOME = `${ROOT}/out/door-try`;
const MCP = resolve(process.env.WRATH_MCP ?? `${ROOT}/../wrathbench/wrath-mcp`);
const SECRET = "door-try-only-0123456789-0123456789-ab";
const PORT = Number(process.env.DOOR_TRY_PORT ?? 38060);
const BASE = `http://127.0.0.1:${PORT + 2}`;
const sdk = await import(`${MCP}/sdk/src/index.ts`);
const HAND = { authorization: `Bearer ${SECRET}`, "content-type": "application/json" };

const post = async (path: string, body: unknown, method = "POST", bearer = SECRET) => {
  const r = await fetch(BASE + path, { method, headers: { ...HAND, authorization: `Bearer ${bearer}` }, body: body === undefined ? undefined : JSON.stringify(body) });
  return { status: r.status, body: (await r.json()) as any };
};
const health = async () => (await (await fetch(`${BASE}/health`, { headers: HAND })).json()) as any;

export async function up(held: boolean, extra: Record<string, string> = {}) {
  await down();
  mkdirSync(HOME, { recursive: true });
  const env: Record<string, string> = { ...(process.env as Record<string, string>) };
  for (const line of readFileSync(`${ROOT}/.env`, "utf8").split("\n")) {
    const m = /^(?:export )?(\w+)=(.*)$/.exec(line);
    if (m) env[m[1]!] ??= m[2]!.replace(/^["']|["']$/g, "");
  }
  Object.assign(env, {
    LEYLINE_LOGIN_PORT: `${PORT}`, LEYLINE_WORLD_PORT: `${PORT + 1}`, LEYLINE_MODULE_PORT: `${PORT + 2}`, LEYLINE_MODULE_SECRET: SECRET,
    LEYLINE_STATE: `${HOME}/state`, LEYLINE_MODS: `${HOME}/mods.d`, LEYLINE_COMMANDS: "1", LEYLINE_CLOCK: held ? "held" : "", LEYLINE_SEED: "7", ...extra,
  });
  writeFileSync(`${HOME}/leyline`, readFileSync(`${ROOT}/out/leyline`), { mode: 0o755 });
  const log = openSync(`${HOME}/server.log`, "w");
  // Its ports may be somebody's outgoing ones for a moment, so it tries more than once.
  for (let n = 0; n < 10; n++) {
    const p = spawn(`${HOME}/leyline`, ["serve"], { cwd: ROOT, env, detached: true, stdio: ["ignore", log, log] });
    let gone = false;
    p.on("exit", () => { gone = true; });
    p.unref();
    writeFileSync(`${HOME}/server.pid`, String(p.pid));
    for (let i = 0; i < 100 && !gone; i++) {
      if (await health().then((h) => h.ok, () => false)) return;
      await Bun.sleep(100);
    }
    await Bun.sleep(1000);
  }
  throw new Error(`the server never answered; see ${HOME}/server.log`);
}

export async function down() {
  const file = `${HOME}/server.pid`;
  if (!existsSync(file)) return;
  const pid = Number(readFileSync(file, "utf8"));
  // Only what was started here: a number may have passed to something else since.
  const ours = process.platform === "darwin" ? Bun.spawnSync(["ps", "-E", "-ww", "-o", "command=", "-p", `${pid}`]).stdout.toString().includes(HOME)
    : await Bun.file(`/proc/${pid}/environ`).text().then((t) => t.includes(HOME), () => false);
  const there = () => { try { return process.kill(pid, 0); } catch { return false; } };
  if (ours) {
    process.kill(pid, "SIGTERM");
    for (let i = 0; i < 50 && there(); i++) await Bun.sleep(100);
  }
  rmSync(file);
}

const token = (name: string) => `door-try-${name}-${crypto.randomUUID()}`;
const connect = async (name: string, more: object = {}) => {
  const t = token(name);
  return Object.assign(await sdk.connect({ baseUrl: BASE, token: t, secret: SECRET, account: name.toUpperCase(), ...more }), { tag: t });
};
const letters = (n: number) => { let s = ""; for (; n > 0; n = Math.floor(n / 26)) s += String.fromCharCode(97 + (n % 26)); return s; };
/** A name nobody has yet. */
const fresh = (start: string) => (start + letters(Date.now() % 1e9)).replace(/(.)\1(?=\1)/gi, "$1$1x").slice(0, 12);

let failed = 0;
const check = (what: string, ok: unknown, more: unknown = "") => {
  if (!ok) failed++;
  console.log(`${ok ? "ok  " : "FAIL"} ${what}${more === "" ? "" : ` (${typeof more === "string" ? more : JSON.stringify(more)})`}`);
};
const alive = (entry: number) => (o: any) => o.entry?.value === entry && o.health?.value.current !== 0 && sdk.pointOf(o) !== undefined;

/** Coming in, being told of oneself, and what the door refuses. */
async function entrance() {
  check("no secret, no answer", (await fetch(`${BASE}/health`)).status === 401);
  const h = await health();
  check("health", h.ok && h.protocol === 1 && h.clock.held === false, h.build);
  const t = token("lease");
  const l = await post("/lease", { token: t, account: "LEASED" });
  check("a lease", l.status === 200 && /^[0-9a-f]{64}$/.test(l.body.secret));
  check("its secret can't lease", (await post("/lease", { token: t }, "POST", l.body.secret)).body.error === "operator_only");
  check("nor speak for another token", (await post("/action", { token: "x".repeat(32), action: "stop" }, "POST", l.body.secret)).body.error === "token_mismatch");
  check("no session yet", (await post("/action", { token: t, action: "stop" }, "POST", l.body.secret)).body.error === "no_session");
  const c = await sdk.connect({ baseUrl: BASE, token: t, secret: l.body.secret });
  const name = fresh("Le");
  check("no race, no character", await c.createSession({ character: name } as any).then(() => false, (e: any) => e.code === "invalid_race_class"));
  const s = await c.createSession({ character: name, race: 1, class: 1 });
  check("a character enters", s.inWorld && s.character === name, s.guid);
  await Bun.sleep(400);
  const me = c.state.self;
  check("it knows itself", me.level?.value === 1 && me.health?.value.current > 0, { level: me.level?.value, health: me.health?.value });
  check("its spells have names", c.state.spells().some((x: any) => x.name === "Heroic Strike"), c.state.spells().length);
  check("its things have names", c.state.inventory.some((x: any) => x.name === "Hearthstone"), c.state.inventory.length);
  check("its skills", c.state.skills().some((x: any) => x.name === "Swords"), c.state.skills().length);
  check("reputations", c.state.reputation().some((x: any) => x.name === "Stormwind"));
  check("people around it", c.state.nearbyUnits().some((x: any) => x.name?.value === "Marshal McBride" || x.name === "Marshal McBride"), c.state.nearbyUnits().length);
  check("where it is", c.state.zone?.name !== undefined || c.state.area !== undefined || c.state.self.zone !== undefined, (c.state.area ?? c.state.zone ?? c.state.self.zone)?.value);
  check("nothing it was told failed to read", c.state.anomalies.length === 0, c.state.anomalies.slice(0, 3));
  const bound = await c.createSession({ character: "Other", race: 1, class: 1 }).then(() => "", (e: any) => e.code);
  check("the token keeps its character", bound === "character_bound");
  // One that comes in later and asks for everything.
  const again = await sdk.connect({ baseUrl: BASE, token: t, secret: l.body.secret, subscribeEvents: false });
  await again.events.connect({ replay: true });
  await Bun.sleep(300);
  check("told all again, a second listener knows as much", again.state.self.level?.value === 1 && again.state.inventory.length === c.state.inventory.length && again.state.spells().length === c.state.spells().length, { units: again.state.nearbyUnits().length });
  await again.close?.();
  await c.logout();
  check("gone", (await post("/action", { token: t, action: "stop" })).body.error === "no_session");
  const list = await post("/characters", { token: token("list"), account: "LEASED" });
  check("the list of characters", list.body.enum?.characters?.some((x: any) => x.name === name), list.body.enum?.count);
  check("and deleted", (await post("/character-delete", { token: token("del"), account: "LEASED", character: name })).body.deleted === true);
  await c.close?.();
}

/** A walk, two quests, fights, loot and a level: the first minutes of a human. */
async function firstQuests() {
  const c = await connect("quests");
  const name = fresh("Qu");
  await c.createSession({ character: name, race: 1, class: 1 });
  const nearest = async (entry: number) => { await c.waitForNearby(alive(entry), { timeout: 10_000 }); return c.state.closest(alive(entry)); };
  const willem = await nearest(823);
  const intro = await c.acceptQuestFrom(willem.guid, 783);
  check("takes a quest", intro.ok, intro.status);
  const began = Date.now();
  const walked = await c.moveTo({ x: -8902.6, y: -162.6, z: 82.0 }, { timeout: 60_000 });
  check("walks into the abbey", walked.ok, { status: walked.status, ms: Date.now() - began });
  const mcbride = await nearest(197);
  const done = await c.turnInQuest(mcbride.guid, 783);
  check("turns it in", done.ok, { xp: done.xp });
  const kill = await c.acceptQuestFrom(mcbride.guid, 7);
  check("takes a quest to kill", kill.ok, kill.status);
  const out = await c.moveTo({ x: -8790, y: -160, z: 82.5 }, { timeout: 90_000 });
  check("walks out to the kobolds", out.ok, out.status);
  let kills = 0, looted = 0, gold = 0;
  for (let i = 0; i < 20 && c.state.quest(7)?.complete !== true; i++) {
    while ((c.state.self.health?.value.current ?? 0) < (c.state.self.health?.value.max ?? 0) * 0.5) await Bun.sleep(500);
    const k = await nearest(6);
    const fight = await c.killTarget(k);
    if (!fight.ok) { console.log("     a fight ended", fight.status); if (fight.status === "player_died") break; continue; }
    kills++;
    const loot = await c.lootCorpse(k);
    looted += loot.items?.length ?? 0; gold += loot.gold ?? 0;
  }
  check("kills what was asked", c.state.quest(7)?.complete === true, { kills, items: looted, copper: gold });
  check("and loots", looted > 0 || gold > 0);
  const back = await c.moveTo({ x: -8902.6, y: -162.6, z: 82.0 }, { timeout: 90_000 });
  check("walks back", back.ok, back.status);
  const paid = await c.turnInQuest((await nearest(197)).guid, 7);
  check("is paid for it", paid.ok && paid.xp > 0, { xp: paid.xp, level: c.state.self.level?.value });
  check("nothing it was told failed to read", c.state.anomalies.length === 0, c.state.anomalies.slice(0, 3));
  await c.logout();
}

/** A character made for one check, with the owner's commands in reach (`.levelup`, `.go`). */
async function made(name: string, race: number, klass: number, level = 1) {
  const c = await connect(name, { allowGm: true });
  const called = fresh(name.slice(0, 2)[0]!.toUpperCase() + name[1]);
  await c.createSession({ character: called, race, class: klass });
  const say = async (t: string, ms = 300) => { await c.say(t); await Bun.sleep(ms); };
  if (level > 1) { await say(`.levelup ${level - 1}`); await say(".learnall", 600); }
  return Object.assign(c, { order: say, called });
}
const heard = (c: any, opcode: string, test: (d: any) => boolean = () => true, timeout = 8000) =>
  c.events.waitFor((e: any) => e.opcode === opcode && test(e.data), { timeout, includeBuffered: false }).then((e: any) => e.data, () => undefined);
const point = (p: any) => ({ x: Math.round(p.x * 10) / 10, y: Math.round(p.y * 10) / 10, z: Math.round(p.z * 10) / 10 });

/** Spells, on oneself and on others, and what cuts them short. */
async function spells() {
  const c = await made("caster", 1, 8, 8);
  const armor = heard(c, "SMSG_AURA_UPDATE", (d) => d.auras.some((a: any) => a.name === "Frost Armor"));
  await c.castSpell(c.state.spells().filter((s: any) => s.name === "Frost Armor").at(-1).spellId);
  check("a spell on oneself", await armor);
  const ball = c.state.spells().filter((s: any) => s.name === "Fireball").at(-1).spellId;
  await c.order(".go -8780 -150 82", 1500);
  const k = await c.waitForNearby(alive(6), { timeout: 10_000 }).then(() => c.state.closest(alive(6)));
  await c.setTarget(k); await c.face({ x: k.x, y: k.y });
  const hit = heard(c, "SMSG_SPELLNONMELEEDAMAGELOG", (d) => d.targetGuid === k.guid);
  await c.castSpell(ball, k);
  check("a spell that hurts", (await hit)?.damage > 0);
  // `killTarget` only swings the staff, which takes a mage about as long as it waits. What else she casts goes alongside.
  let over = false;
  const fight = c.killTarget(k).catch((e: any) => ({ status: String(e) })).finally(() => { over = true; });
  while (!over) { await c.castSpell(ball, k).catch(() => {}); await Bun.sleep(1600); }
  const killed = await fight;
  check("a kill", killed.ok, killed.status);
  const water = c.state.spells().filter((s: any) => s.name === "Conjure Water").at(-1).spellId;
  // Only this one: the last Fireball fails as well when the kobold died under it.
  const cut = heard(c, "SMSG_SPELL_FAILURE", (d) => d.spellId === water);
  await Bun.sleep(1600);
  await c.castSpell(water);
  await Bun.sleep(400); await c.cancelCast(water);
  check("a cast called off", await cut);
  const tree = await c.queryTalentTree();
  check("the talent window", tree.tabs?.length === 3, tree.tabs?.map((t: any) => t.name));
  await c.logout();
}

/** What recipes take and make, and what a craft that fails says it lacked. */
async function crafts() {
  const c = await made("crafter", 1, 1, 10);
  for (const t of [".learn 2018", ".setskill 164 50 75", ".learn 2660", ".learn 2663", ".go -8901 -119 82"]) await c.order(t, 500);
  // Reading a recipe asks for the names of its items.
  c.state.spell(2663); c.state.spell(2660);
  await Bun.sleep(800);
  const r = c.state.spell(2663)?.recipe;
  check("a recipe", r?.reagents?.[0]?.name === "Copper Bar" && r.reagents[0].count === 2 && r.near === "anvil" && r.tools?.length === 1 && r.creates?.itemId === 2853 && r.skillId === 164 && r.grayAt > r.yellowAt, r);
  const tries = async (spellId: number) => { const no = heard(c, "SMSG_CAST_FAILED", (d) => d.spellId === spellId, 3000); await post("/action", { token: c.tag, action: "cast_spell", spellId }); return no; };
  const lacks = await tries(2660);
  check("a craft says which reagent is missing", lacks?.missingItem === 2835, lacks);
  await c.order(".additem 2840 2", 500);
  const tool = await tries(2663);
  check("or which tool, or where it is made", tool?.toolCategories?.[0] === 162 || tool?.spellFocus === 1, tool);
  await c.order(".additem 5956 1", 500);
  const place = await tries(2663);
  check("with the tool, only where", place?.spellFocus === 1, place);
  await c.order(".additem 2835 1", 500);
  const makes = heard(c, "SMSG_ITEM_PUSH_RESULT", (d) => d.itemId === 2862, 8000);
  await post("/action", { token: c.tag, action: "cast_spell", spellId: 2660 });
  check("and with everything it is made", await makes);
  const stone = c.state.inventory.find((x: any) => x.name === "Hearthstone");
  const begins = heard(c, "SMSG_SPELL_START", (d) => d.casterGuid === c.state.self.guid && d.castItemGuid !== undefined);
  const used = await c.useItem("Hearthstone").catch((e: any) => String(e));
  check("a cast from an item names it", (await begins)?.castItemGuid === stone.guid, used);
  await c.cancelCast(8690).catch(() => {});
  const teacher = c.state.units().find((u: any) => u.name?.includes?.("Llane"));
  await c.moveTo(teacher, { timeout: 30_000 });
  const list = heard(c, "SMSG_TRAINER_LIST");
  await c.trainerList(teacher).catch(() => {});
  const rows = (await list)?.spells ?? [];
  check("what a trainer teaches has names", rows.length > 0 && rows.every((x: any) => x.name), rows.length);
  check("nothing it was told failed to read", c.state.anomalies.length === 0, c.state.anomalies.slice(0, 3));
  await c.logout();
}

/** Whether what the SDK works out of cooldowns is what the server holds to, for three classes that cast what they will. */
async function timers() {
  const secs = Number(process.env.TIMERS_SECS ?? 20);
  const AWAY = /^(Shoot$|Teleport|Portal|Hearthstone|Stuck|Ritual|Vanish|Mind Control|Mind Vision|Levitate|Invisibility|Divine Intervention)/;
  const NOT_READY = 67;
  const plays = async (name: string, klass: number, learns: number[], sure: number) => {
    const c = await made(name, 1, klass, 80);
    for (const s of learns) await c.order(`.learn ${s}`, 150);
    const me = c.state.self.guid;
    const left = (id: number, now = Date.now()) => { const r = c.state.cooldowns(now).find((x: any) => x.spellId === id); return r === undefined ? 0 : (r.readyAt ?? Infinity) - now; };
    /** What the server's first word on a cast is, and how long the state thought that it had to wait. */
    const cast = async (spellId: number) => {
      const from = Date.now(), seen = c.state.lastSeq, wait = left(spellId), ended = wait === 0 && left(spellId, Date.now() - 60) > 0;
      await post("/action", { token: c.tag, action: "cast_spell", spellId });
      for (const end = Date.now() + 700; Date.now() < end; await Bun.sleep(15)) for (const e of c.events.recent(60)) {
        const d = e.data as any;
        if (e.seq <= seen || d?.spellId !== spellId) continue;
        if (e.opcode === "SMSG_CAST_FAILED") return { late: e.ts - from, wait, ended, word: d.result === NOT_READY ? "not_ready" : d.result };
        if (e.opcode === "SMSG_SPELL_START" && d.casterGuid === me) return { late: e.ts - from, wait, ended, word: "went" };
      }
      return { late: 0, wait, ended, word: undefined };
    };
    check(`${name}: its haste is known`, c.state.self.fields.get("castSpeed")?.value > 0, c.state.self.fields.get("castSpeed")?.value);
    const book = c.state.spells().filter((s: any) => s.recipe === undefined && s.name !== undefined && !AWAY.test(s.name));
    const ran = new Set<number>(), wrong: string[] = [], n = { casts: 0, refused: 0, went: 0, close: 0, silent: 0 };
    const any = <T,>(v: T[]) => v[Math.floor(Math.random() * v.length)];
    for (const end = Date.now() + secs * 1000; Date.now() < end; await Bun.sleep(40 + Math.random() * 400)) {
      const held = c.state.cooldowns().filter((r: any) => book.some((s: any) => s.spellId === r.spellId));
      for (const r of held) if (r.gcd !== true) ran.add(r.spellId);
      const roll = Math.random();
      const id = (roll < 0.25 ? any(held.filter((r: any) => r.gcd !== true)) as any : roll < 0.45 ? any(held) as any : undefined)?.spellId ?? (roll < 0.65 ? any([...ran]) : undefined) ?? (any(book) as any).spellId;
      const r = await cast(id);
      n.casts++;
      // While something is being cast nothing else is looked at. Another ran out before the server came to it.
      if (r.word === undefined || r.word === 105) n.silent++;
      else if (r.ended || r.wait > 0 && r.wait <= Math.max(r.late, 0) + 60) n.close++;
      else if (r.wait > 0 && r.word === "not_ready") n.refused++;
      else if (r.wait === 0 && r.word !== "not_ready") n.went++;
      else wrong.push(`${c.state.spell(id)?.name} ${id}: ${Math.round(r.wait)}ms left to the state, the server said ${r.word}`);
    }
    check(`${name}: what may be cast and what not is known`, wrong.length === 0 && n.refused > 3 && n.went > 3, { ...n, timed: ran.size, wrong });
    // Another program that comes in late works out the same.
    for (let i = 0; i < 20 && left(sure) < 3000; i++) { await cast(sure); await Bun.sleep(500); }
    const late = await sdk.connect({ baseUrl: BASE, token: c.tag, secret: SECRET, subscribeEvents: false });
    await late.events.connect({ replay: true });
    await Bun.sleep(700);
    const now = Date.now();
    const times = (k: any) => new Map<number, number>(k.state.cooldowns(now).filter((r: any) => r.gcd !== true).map((r: any) => [r.spellId, r.readyAt]));
    const [a, b] = [times(c), times(late)];
    // That a trinket and the like hold each other up is a wait of a spell that nobody casts.
    const off = [...new Set([...a.keys(), ...b.keys()])].filter((id) => id !== 72752 && a.get(id) !== b.get(id) && !(Math.abs((a.get(id) ?? 0) - (b.get(id) ?? 0)) <= 250)).map((id) => `${c.state.spell(id)?.name ?? id}: ${Math.round((a.get(id) ?? now) - now)} and ${Math.round((b.get(id) ?? now) - now)}`);
    check(`${name}: told all again, another program knows the same`, a.size > 0 && off.length === 0, { timed: a.size, off });
    late.close?.();
    // What is put on has to wait.
    await c.order(".cool", 300);
    await c.order(".additem 37864", 600);
    const waits = heard(c, "SMSG_ITEM_COOLDOWN", () => true, 3000);
    await c.equipItem("Medallion of the Alliance").catch((e: any) => String(e));
    const w = await waits;
    check(`${name}: a trinket just put on waits half a minute`, w?.spellId === 42292 && Math.abs((c.state.cooldowns().find((r: any) => r.itemId === 37864)?.readyAt ?? 0) - Date.now() - 30_000) < 1500, w);
    check(`${name}: nothing it was told failed to read`, c.state.anomalies.length === 0, c.state.anomalies.slice(0, 3));
    return Object.assign(c, { cast, left });
  };
  // Frost Nova, Hand of Protection and Evasion wait longest of what anyone can do alone.
  const [mage, , rogue] = await Promise.all([plays("mage", 8, [11958, 12043, 12472], 42917), plays("paladin", 2, [31884], 10278), plays("sneak", 4, [14185, 14177], 26669)]);
  for (let i = 0; i < 20 && mage.left(42917) < 2000; i++) { await mage.cast(42917); await Bun.sleep(600); }
  const nova = mage.left(42917);
  for (let i = 0; i < 20 && mage.left(11958) < 2000; i++) { await mage.cast(11958); await Bun.sleep(600); }
  await Bun.sleep(1600);
  check("a mage's Cold Snap ends the wait of Frost Nova", nova > 2000 && mage.left(42917) === 0, [nova, mage.left(42917), mage.left(11958)].map(Math.round));
  // A stealth's wait runs from its end, and a refusal meanwhile doesn't begin it.
  const STEALTH = 1784;
  for (let i = 0; i < 20 && rogue.left(STEALTH) !== Infinity; i++) { await rogue.cast(STEALTH); await Bun.sleep(1100); }
  const on = rogue.left(STEALTH), again = (await rogue.cast(STEALTH)).word, still = rogue.left(STEALTH);
  await rogue.raw("CMSG_CANCEL_AURA", [{ u32: STEALTH }]);
  await Bun.sleep(600);
  const then = rogue.left(STEALTH);
  check("a rogue's Stealth waits from its end", on === Infinity && again === "not_ready" && still === Infinity && then > 0 && then < 11_000, { on: String(on), again, still: String(still), then: Math.round(then) });
  for (const c of [mage, rogue]) await c.logout();
}

/** Buying, wearing, selling, learning and speaking. */
async function shop() {
  const c = await made("shopper", 1, 1, 4);
  await c.order(".money 20000");
  await c.order(".go -8901 -119 82", 1500);
  const seller = c.state.units().find((u: any) => u.roles?.includes("vendor"));
  check("somebody who sells", seller, seller?.name);
  if (!seller) return;
  await c.moveTo(seller, { timeout: 30_000 });
  const list = heard(c, "SMSG_LIST_INVENTORY");
  await c.vendorList(seller);
  const wares = (await list)?.items ?? [];
  const had = c.state.money?.value;
  const bought = heard(c, "SMSG_ITEM_PUSH_RESULT");
  await c.buyItem(seller, wares[0].itemId, wares[0].slot, 1);
  check("buys", (await bought)?.itemId === wares[0].itemId, { wares: wares.length });
  await Bun.sleep(300);
  check("and pays", c.state.money!.value < had, `${had} to ${c.state.money?.value}`);
  const thing = c.state.bag().items.find((i: any) => i.entry === wares[0].itemId || i.itemId === wares[0].itemId) ?? c.state.bag().items.at(-1);
  const sold = await c.sellItem(seller, thing.guid).catch((e: any) => ({ status: String(e) }));
  check("sells", sold.ok, sold.status ?? "");
  await c.order(".additem 2361", 500);
  const worn = await c.equipItem("Battleworn Hammer").catch((e: any) => ({ status: String(e) }));
  check("wears", worn.ok, worn.status ?? "");
  const teacher = c.state.units().find((u: any) => u.name?.includes?.("Llane") );
  if (teacher) { await c.moveTo(teacher, { timeout: 30_000 }); const t = await c.trainerList(teacher).catch((e: any) => ({ status: String(e) })); check("a trainer's list", t.ok ?? t.spells?.length > 0, t.status ?? t.spells?.length); }
  const mine = c.state.self.guid;
  const said = heard(c, "SMSG_MESSAGECHAT", (d) => d.message === "hello there" && d.senderGuid === mine);
  await c.say("hello there");
  check("speaks", await said);
  await c.logout();
}

/** Dying, the way back, and rising. */
async function death() {
  const c = await made("dead", 1, 1);
  await c.order(".go -8949 -132 84", 800);
  const freed = heard(c, "MSG_CORPSE_QUERY", (d) => d.found);
  await c.order(".die", 500);
  check("dies", c.state.self.health?.value.current === 0);
  await c.repop();
  const body = await freed;
  check("a ghost is told where its body is", body, body && point(body));
  await Bun.sleep(500);
  const at = c.state.self.position?.value;
  let way = await c.moveTo({ x: body.x, y: body.y, z: body.z }, { timeout: 90_000 });
  check("walks back", way.ok, { from: point(at), status: way.status });
  const up = await c.reclaimCorpse(undefined, { timeout: 45_000 }).catch((e: any) => ({ status: String(e) }));
  check("and rises", up.ok, up.status ?? "");
  await c.logout();
}

/** Nothing that is asked for, however wrong, stops the server. */
async function rubbish() {
  const c = await made("rubbish", 1, 8, 20);
  const src = readFileSync(`${ROOT}/src/door/acts.blood`, "utf8");
  const acts = [...src.split('const ACTS: str = r"')[1]!.split('\n"')[0]!.matchAll(/^([a-z_]+) /gm)].map((m) => m[1]!)
    .concat("say", "move_to", "stop", "face", "jump", "cast_spell", "use_item", "interact", "gossip_select", "quest_abandon", "talent_tree", "learn_preview_talents", "raw");
  const raws = [...src.split('const RAW: str = r"')[1]!.split('\n"')[0]!.matchAll(/ ([A-Z_]+)$/gm)].map((m) => m[1]!);
  const keys = [...new Set([...src.matchAll(/([a-z][A-Za-z]+):[0-9a-z]+/g)].map((m) => m[1]!).concat("guid", "x", "y", "z", "o", "slot", "bag", "text", "type", "to", "targetGuid", "itemTargetGuid", "destX", "destY", "destZ", "spellId", "questId", "menuId", "optionId", "opcode", "payload", "talents"))];
  let n = 1;
  const roll = (m: number) => (n = (n * 1103515245 + 12345) % 2147483648) % m;
  const odd = () => [0, -1, 1, 255, 256, 65536, 4294967295, 4294967296, 1e18, 1e300, -1e300, 0.5, null, true, "", "x", "-1", "18446744073709551615", "99999999999999999999999", "\u0000\u20ac", [], [1, [2]], {}, { a: 1 }, c.state.self.guid, 133][roll(26)];
  let sent = 0;
  const act = async (body: object) => { sent++; const r = await post("/action", { token: c.tag, ...body }); if (r.status >= 500) throw new Error(`${r.status} for ${JSON.stringify(body)}`); };
  for (let i = 0; i < 12; i++) await Promise.all(acts.map((a) => act({ action: a, ...Object.fromEntries(keys.map((k) => [k, odd()])) })));
  for (let i = 0; i < 12; i++) await Promise.all(raws.map((o) => act({ action: "raw", opcode: o, payload: Array.from({ length: roll(40) }, () => roll(256).toString(16).padStart(2, "0")).join("") })));
  check("odd requests are answered", (await health()).ok, sent);
  const { connect: dial } = await import("node:net");
  const line = (data: string | Uint8Array) => new Promise<void>((f) => { const x = dial(PORT + 2, "127.0.0.1", () => { x.write(data); setTimeout(() => { x.destroy(); f(); }, 100); }); x.on("error", () => f()); });
  const auth = `Authorization: Bearer ${SECRET}\r\n`;
  const noise = () => Uint8Array.from({ length: roll(900) }, () => roll(256));
  const up = `GET /events?token=${c.tag} HTTP/1.1\r\nHost: a\r\n${auth}Upgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Version: 13\r\nSec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\n\r\n`;
  await Promise.all([
    ...Array.from({ length: 30 }, () => line(noise())),
    ...["GET", "GET / HTTP/1.1\r\n\r\n", "\r\n\r\n\r\n", "POST /action HTTP/1.1\r\nContent-Length: -5\r\n\r\n", "POST /action HTTP/1.1\r\nContent-Length: 99999999999999999999999\r\n\r\n",
      `POST /action HTTP/1.1\r\n${auth}Content-Length: 4\r\n\r\n{{{{`, `POST /advance HTTP/1.1\r\n${auth}Content-Length: 2\r\n\r\n[]`, "GET /events?token=%%%&replay=1 HTTP/1.1\r\nUpgrade: websocket\r\n\r\n",
      `POST /session HTTP/1.1\r\n${auth}Transfer-Encoding: chunked\r\n\r\nffffffffffffffff\r\n`].map(line),
    ...Array.from({ length: 10 }, () => line(new Uint8Array([...new TextEncoder().encode(up), ...noise()]))),
    line(new Uint8Array([...new TextEncoder().encode(up), 0x81, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 1, 2, 3, 4])),
  ]);
  check("and noise on the line changes nothing", (await health()).ok);
  await c.logout().catch(() => {});
}

/** On a held clock nothing waits for time to pass: each answer comes at once, and time only when asked for. */
async function held() {
  const c = await made("held", 1, 1);
  const before = (await health()).clock;
  const act = async (body: object) => { const a = performance.now(); const r = await post("/action", { token: c.tag, ...body }); return { ...r.body, ms: performance.now() - a }; };
  const step = (ms: number, stopOnEvent = false) => post("/advance", { token: c.tag, untilMs: now + ms, stopOnEvent }).then((r) => { now = r.body.nowMs; return r.body; });
  let now = before.nowMs as number;
  check("the clock is held", before.held === true);
  const ends: any[] = [];
  c.events.on("WB_MOVE_RESULT", (e: any) => { ends.push({ ...e.data, ts: e.ts }); });
  const m = await act({ action: "move_to", x: -8913.2, y: -137.6, z: 80.9 });
  check("the first walk is planned at once", m.pathLength > 30, m);
  await Bun.sleep(300);
  check("no time passed", (await health()).clock.nowMs === now);
  let r = await step(2000);
  check("time passes when asked for", r.reason === "until" && r.nowMs === before.nowMs + 2000, r);
  r = await step(60_000, true);
  check("and stops for an event", r.reason === "event" && r.nowMs < before.nowMs + 62_000, r);
  while (ends.length === 0 && now < before.nowMs + 60_000) await step(500);
  check("the walk took the time it takes", ends[0]?.status === "arrived" && Math.abs(ends[0].ts - before.nowMs - m.etaMs) < 200, { ms: ends[0]?.ts - before.nowMs, etaMs: m.etaMs });
  // What is done and time asked for may reach the server in one moment, when it was busy with something else.
  let lost = 0, purse = c.state.money?.value ?? 0;
  for (let i = 0; i < 40; i++) {
    const busy = step(3000);
    await new Promise((f) => setImmediate(f));
    const both = Promise.all([act({ action: "say", text: ".money 1", type: "say" }), post("/advance", { token: c.tag, untilMs: 0 })]);
    await busy; await both;
    const told = heard(c, "SMSG_UPDATE_OBJECT", (d) => d.objects.some((o: any) => o.fields?.money !== undefined), 1);
    await step(100);
    await Bun.sleep(20); await told;
    if (c.state.money?.value !== ++purse) { lost++; purse = c.state.money?.value ?? 0; }
  }
  check("nothing told is lost when both come at once", lost === 0, { lost, of: 40 });
  await c.say(".go -9465 62 56");
  const n = await act({ action: "move_to", x: -9440, y: 60, z: 56 });
  check("and so is one after going elsewhere", n.pathLength > 20, n);
  await Bun.sleep(200);
  check("whose people are there already", c.state.nearbyUnits().length > 5, c.state.nearbyUnits().length);
  await c.logout();
}

/** One puts something up for auction, another bids and then buys it, and both find what is theirs in the post. */
async function auction() {
  const [a, b] = await Promise.all([made("seller", 1, 1), made("bidder", 1, 1)]);
  const box = (c: any) => c.state.units({ type: "gameObject" }).find((u: any) => u.goType === "mailbox");
  for (const c of [a, b]) { await c.order(".money 10000"); await c.order(".go -8817.6 658.6 95.8", 1500); }
  await a.order(".additem 2840 5", 500);
  const open = await Promise.all([a, b].map((c) => c.openAuctionHouse(c.state.units({ role: "auctioneer" })[0])));
  check("the house is open", open.every((h: any) => h.house === "alliance" && h.depositPercent === 5 && h.cutPercent === 5), open[0]);
  const up: any = await a.postAuction("Copper Bar", { count: 5, bid: 100, buyout: 500, hours: 12 });
  check("posts an auction", up.ok, up);
  const found = async (c: any) => { const r = await c.searchAuctions({ name: "copper bar" }); return r.ok ? r.auctions.find((x: any) => x.auctionId === up.auctionId) : undefined; };
  const row = await found(b);
  check("another finds it", row?.count === 5 && row.minBid === 100 && row.buyout === 500 && row.sellerName === a.called, row);
  const had = b.state.money!.value, bid = await b.bidAuction(up.auctionId, 150);
  await Bun.sleep(300);
  check("bids", bid.ok && bid.status === "bid" && b.state.money!.value === had - 150, bid);
  check("leads with it", (await b.myBids()).auctions?.some((x: any) => x.auctionId === up.auctionId && x.winning && x.bid === 150));
  const sold = heard(a, "SMSG_AUCTION_OWNER_NOTIFICATION", (d) => d.auctionId === up.auctionId);
  const buy = await b.buyoutAuction(up.auctionId);
  await Bun.sleep(300);
  check("buys it out, for the rest of the price", buy.ok && buy.status === "bought" && b.state.money!.value === had - 500, { ...buy, paid: had - b.state.money!.value });
  check("the seller hears of it", (await sold)?.bid === 500);
  const mail = async (c: any, kind: string) => (await c.openMailbox(box(c))).mails.find((m: any) => m.auction?.kind === kind && m.auction.auctionId === up.auctionId);
  const won = await mail(b, "won"), due = await mail(a, "sale_pending");
  check("what was bought is in the post", won?.items?.[0]?.itemId === 2840 && won.items[0].count === 5, won?.subject);
  check("and the seller is told what will come", due?.auction?.bid === 500 && due.money === 0, due?.body);
  const took = won && await b.takeMailItem(won.mailId, won.items[0].itemGuidLow);
  await Bun.sleep(300);
  check("and taken out of it", took?.ok && b.state.bag().items.some((i: any) => i.itemId === 2840 && i.count === 5));
  for (const c of [a, b]) { check("nothing it was told failed to read", c.state.anomalies.length === 0, c.state.anomalies.slice(0, 3)); await c.logout(); }
}

/** Two against two in the Ring of Valor: queueing, the lifts, a fight, and back. */
async function arena() {
  const four: any[] = [];
  for (const [i, n] of ["gold", "golden", "green", "greens"].entries()) {
    const c = await made(n, 1, 1, 80);
    await c.order(".additem 49623", 600); await c.equipItem("Shadowmourne").catch(() => {});
    await c.order(`.go ${-7119 - i} ${-3804.5 + i * 2 - 3} 9.3 1`, 2500);
    four.push(c);
  }
  const phase = async (v: any[], want: string, ms: number) => { for (const end = Date.now() + ms; Date.now() < end; await Bun.sleep(100)) if (v.every((c) => (c.state.arena()?.phase ?? "none") === want)) return true; return false; };
  for (const [x, y] of [[four[0], four[1]], [four[2], four[3]]]) { const asked = heard(y, "SMSG_GROUP_INVITE"); await x.inviteToGroup(y.called); await asked; await y.acceptGroupInvite(); }
  await Bun.sleep(500);
  const master = (c: any) => c.state.units({ role: "battlemaster" }).find((u: any) => u.entry === 19859)?.guid;
  const joined = await Promise.all([four[0], four[2]].map((c) => c.joinArena(master(c), { size: 2, group: true })));
  check("two groups queue for an arena", joined.every((r: any) => r.ok), joined.map((r: any) => r.status));
  check("and are called", await phase(four, "invited", 10_000), four[0].state.arena());
  const into = await Promise.all(four.map((c) => c.acceptArena()));
  check("enter", into.every((r: any) => r.ok) && await phase(four, "preparing", 20_000), four[0].state.arena()?.map);
  await Bun.sleep(3000);
  const at = (c: any) => c.state.self.position.value;
  check("fall onto their lifts", four.every((c) => Math.abs(at(c).z - 2.78) < 0.3), four.map((c) => point(at(c))));
  const edge = await walker(four[0])({ x: 763.5, y: -284, z: 28.3, force: true });
  check("nobody gets off a deck", edge.end.status === "path_incomplete" && (await four[0].jump()).status === "on_transport", edge.end.reachedPos);
  // One that comes in anew is told of the match.
  const again = await sdk.connect({ baseUrl: BASE, token: four[1].tag, secret: SECRET, subscribeEvents: false });
  await again.events.connect({ replay: true }); await Bun.sleep(500);
  check("a second listener knows of the match", again.state.arena()?.phase === "preparing", again.state.arena()?.phase);
  again.close?.();
  check("the gates open", await phase(four, "in_progress", 75_000));
  await Bun.sleep(21_500);
  check("are carried up", four.every((c) => Math.abs(at(c).z - 28.2) < 0.4), four.map((c) => point(at(c))));
  const gold = four.filter((c) => c.state.arena().side === "gold"), green = four.filter((c) => c.state.arena().side === "green");
  const foes = gold[0].state.units({ type: "player" }).filter((u: any) => u.reaction === "hostile").length;
  check("the other side is hostile", gold.length === 2 && foes === 2, foes);
  let over = false;
  const fights = gold.map(async (c) => { while (!over) {
    const foe = c.state.units({ type: "player", alive: true }).filter((u: any) => u.reaction === "hostile").sort((x: any, y: any) => x.distance - y.distance)[0];
    if (!foe) { await Bun.sleep(300); continue; }
    if (foe.distance > 4) await c.moveTo(foe.guid, { timeout: 5000 }).catch(() => {});
    await c.face({ x: foe.x, y: foe.y }).catch(() => {}); await c.attackStart(foe.guid).catch(() => {}); await Bun.sleep(1500);
  } });
  check("fight to the end", await phase(four, "ended", 120_000)); over = true; await Promise.all(fights);
  const r = gold[0].state.arena().result;
  check("and who did better is told", r?.winner === "gold" && r.scoreboard?.length === 4 && r.scoreboard.some((s: any) => s.killingBlows > 0 && s.damage > 1000), r?.scoreboard);
  const still = await walker(gold[0])({ x: at(gold[0]).x + 3, y: at(gold[0]).y, z: at(gold[0]).z });
  check("nobody steers once it is over", still.end.status === "no_control" && (await gold[0].face(1).then(() => "", (e: any) => e.code ?? String(e))).includes("no_control"), still.end.status);
  const out = await Promise.all(four.map((c) => c.leaveArena()));
  await Bun.sleep(1500);
  check("leave, and are where they were", out.every((x: any) => x.ok) && four.every((c) => at(c).map === 1 && Math.abs(at(c).x + 7120) < 6), out.map((x: any) => x.status));
  const on = await walker(gold[0])({ x: -7116, y: -3804, z: 9.3 });
  check("and walk again", on.end.status === "arrived", on.end);
  for (const c of [gold[0], green[0]]) check("nothing it was told failed to read", c.state.anomalies.length === 0, c.state.anomalies.slice(0, 3));
  await Promise.all(four.map((c) => c.logout()));
}

/** Walks as the door itself takes them, each to its own verdict. */
const walker = (c: any) => {
  return async (body: object) => {
    const ends: any[] = [];
    const off = c.events.on("WB_MOVE_RESULT", (e: any) => { ends.push(e.data); });
    const ack = await post("/action", { token: c.tag, action: "move_to", ...body });
    for (let i = 0; i < 2400 && !ends.some((e) => e.moveId === ack.body.moveId); i++) await Bun.sleep(50);
    off?.();
    return { ack: ack.body, end: ends.find((e) => e.moveId === ack.body.moveId) ?? { status: "never" } };
  };
};

/** Ways of moving, and why one can't. */
async function ways() {
  const c = await made("walker", 1, 1, 30);
  const here = () => c.state.self.position.value;
  const start = here();
  const raw = walker(c);
  const far = await raw({ x: start.x + 400, y: start.y, z: start.z });
  check("too far", far.end.status === "too_far" && far.ack.moveId === far.end.moveId, far.end.status);
  const wall = await raw({ x: -8965, y: -300, z: 200 });
  check("nowhere to stand", ["target_off_mesh", "path_incomplete", "arrived"].includes(wall.end.status), wall.end.status);
  const jump = await c.jump({ forward: true });
  check("jumps", jump.ok, jump.status);
  check("turns", (await c.face(1.5)).orientation === 1.5);
  const first = c.moveToAsync({ x: -8913.2, y: -137.6, z: 80.9 });
  await Bun.sleep(800);
  await first;
  const stopped = heard(c, "WB_MOVE_RESULT");
  await c.stop();
  check("stops", (await stopped)?.status === "stopped");
  const wolf = await c.waitForNearby((o: any) => o.name?.value?.includes?.("Wolf") || o.entry?.value === 299, { timeout: 8000 }).then(() => c.state.closest(alive(299)));
  // A walk goes to where the other was; one that walks on is walked after.
  let after: any, now: any;
  for (let i = 0; i < 5 && !(now?.distance < 8); i++) { after = await c.moveTo(wolf, { timeout: 60_000 }); now = c.state.units().find((u: any) => u.guid === wolf.guid); }
  check("comes up to one that wanders", after.ok && now?.distance < 8, { status: after.status, yards: now?.distance });
  // Crystal Lake, south of Goldshire: out to its middle, down, and across.
  await c.order(".go -9381.4 -447.6 64", 1500);
  const swim = await raw({ x: -9425, y: -400, z: 58 });
  check("swims", swim.end.status === "arrived" && swim.end.swimming, { ...swim.end });
  const dive = await raw({ x: -9425, y: -395, z: swim.end.pos.z - 4 });
  check("dives", dive.end.status === "arrived" && dive.end.pos.z < swim.end.pos.z - 3, dive.end);
  const shore = await raw({ x: -9484, y: -395.8, z: 58.5 });
  check("and lands on the far shore", shore.end.status === "arrived" && !shore.end.swimming, shore.end);
  // The Deadmines, on foot through its door.
  await c.order(".go -11208 1672 24.7", 2000);
  const gone = heard(c, "SMSG_NEW_WORLD", () => true, 20_000);
  const door = await raw({ x: -11208.5, y: 1685.3, z: 25.7 });
  check("walks into a dungeon", door.end.status === "transferred" && (await gone)?.map === 36, door.end.status);
  await Bun.sleep(1500);
  check("and knows where it is", c.state.self.map?.value?.id === 36 || c.state.self.map?.value === 36, { map: c.state.self.map?.value, zone: c.state.self.zone?.value });
  const inside = here();
  const deeper = await c.moveTo({ x: -36.5, y: -374.2, z: 61 }, { timeout: 60_000 });
  check("walks on indoors", deeper.ok, { from: point(inside), to: deeper.status });
  check("nothing it was told failed to read", c.state.anomalies.length === 0, c.state.anomalies.slice(0, 3));
  await c.logout();
}

/**
 * Lets a program that waits by timers and the wall clock play on a held one: its timers run on the
 * world's time, which moves on whenever everything it asked for is answered and it only waits.
 */
async function pace(seconds: number) {
  const real = { now: Date.now, set: globalThis.setTimeout, clear: globalThis.clearTimeout, fetch: globalThis.fetch, perf: () => performance.now() };
  let now = (await health()).clock.nowMs as number;
  let reading = 0, flying = 0, asked = 0, count = 0, seen = -1, frames = 0, bytes = 0;
  const due = new Map<number, { at: number; f: () => void; every?: number }>();
  const put = (f: any, ms = 0, every: boolean, a: any[]) => { const id = ++count; due.set(id, { at: now + Math.max(ms, 1), f: () => f(...a), every: every ? Math.max(ms, 1) : undefined }); return id as any; };
  const drop = (id: any) => { due.delete(Number(id)); };
  Object.assign(globalThis, {
    setTimeout: Object.assign((f: any, ms?: number, ...a: any[]) => ({ id: put(f, ms, false, a), ref() { return this; }, unref() { return this; }, hasRef: () => true, [Symbol.toPrimitive]() { return this.id; } }), {}),
    clearTimeout: (t: any) => drop(t), setInterval: (f: any, ms?: number, ...a: any[]) => put(f, ms, true, a), clearInterval: drop,
    fetch: Object.assign((...a: Parameters<typeof fetch>) => { flying++; asked++; return real.fetch(...a).finally(() => { flying--; }); }, real.fetch),
  });
  Date.now = () => Math.floor(now);
  Bun.sleep = ((ms: number) => new Promise((f) => put(f, ms, false, []))) as any;
  const Socket = globalThis.WebSocket;
  globalThis.WebSocket = class extends Socket {
    constructor(...a: ConstructorParameters<typeof Socket>) { super(...a); this.addEventListener("message", (m) => { frames++; bytes += (m.data as string).length; seen = Number(/^\{"seq":(\d+)/.exec(m.data as string)?.[1] ?? seen); }); }
    set onmessage(f: any) { super.onmessage = f && ((m: any) => { const a = real.perf(); f.call(this, m); reading += real.perf() - a; }); }
    override addEventListener(type: any, f: any, o?: any) { super.addEventListener(type, type === "message" && this.timed ? (m: any) => { const a = real.perf(); f.call(this, m); reading += real.perf() - a; } : f, o); }
    timed = true;
  } as any;
  const turn = () => new Promise<void>((f) => setImmediate(f));

  const lost: Record<string, number> = {};
  let over = false, deaths = 0, kills = 0, copper = 0, walked = 0, fights = 0, c: any;
  const play = (async () => {
    c = await connect("pacer", { allowGm: true });
    await c.createSession({ character: fresh("Pa"), race: 1, class: 1 });
    await c.say(".levelup 7"); await c.say(".learnall"); await c.say(".go -8780 -150 82");
    await Bun.sleep(1500);
    while (!over) {
      if (c.state.self.health?.value.current === 0) { deaths++; await c.say(".revive"); await c.say(".go -8780 -150 82"); await Bun.sleep(1500); continue; }
      const k = await c.waitForNearby(alive(6), { timeout: 30_000 }).then(() => c.state.closest(alive(6)), () => undefined);
      if (!k) { await Bun.sleep(1000); continue; }
      const way = await c.moveTo(k, { timeout: 60_000 }); if (way.ok) walked++;
      fights++;
      const f = await c.killTarget(k).catch((e: any) => ({ ok: false, status: String(e) }));
      if (!f.ok) { lost[f.status] = (lost[f.status] ?? 0) + 1; if (process.env.WHY) console.log(JSON.stringify(point(c.state.self.position.value)), "to", JSON.stringify(point(c.state.units().find((u: any) => u.guid === k.guid) ?? k)), way.status, JSON.stringify(way.reachedPos ?? way.hint ?? ""), way.ok, JSON.stringify(f).slice(0, 400)); await Bun.sleep(500); continue; }
      kills++;
      const l = await c.lootCorpse(k).catch(() => ({}));
      copper += l.gold ?? 0;
    }
  })();
  play.catch((e) => { over = true; console.log("FAIL the program ended", e); });

  const quiet = async () => {
    for (let still = 0; still < 3; ) { const was = asked; await turn(); still = flying === 0 && asked === was ? still + 1 : 0; }
  };
  const start = now, began = real.perf();
  let advances = 0, waiting = 0;
  while (real.perf() - began < seconds * 1000 && !over) {
    await quiet();
    let next = now + 1000;
    for (const t of due.values()) next = Math.min(next, t.at);
    if (!c?.tag || !(c.state?.self?.guid)) { await turn(); if (next > now) now = Math.min(next, now + 1); for (const [id, t] of [...due]) if (t.at <= now) { due.delete(id); t.f(); } continue; }
    const a = real.perf();
    const r = (await (await real.fetch(`${BASE}/advance`, { method: "POST", headers: HAND, body: JSON.stringify({ token: c.tag, untilMs: Math.ceil(next), stopOnEvent: process.env.STOP !== "0" }) })).json()) as any;
    while (seen < r.seq) await turn();
    waiting += real.perf() - a; advances++;
    now = r.nowMs;
    for (const [id, t] of [...due].sort((x, y) => x[1].at - y[1].at)) if (t.at <= now && due.has(id)) { if (t.every) t.at = now + t.every; else due.delete(id); t.f(); }
  }
  const took = (real.perf() - began) / 1000, played = (now - start) / 1000;
  const empty = real.perf();
  for (let i = 0; i < 2000; i++) await (await real.fetch(`${BASE}/advance`, { method: "POST", headers: HAND, body: JSON.stringify({ token: c.tag, untilMs: now }) })).json();
  const trip = (real.perf() - empty) / 2000;
  over = true;
  console.log(`${played.toFixed(0)} s of game in ${took.toFixed(1)} s: ${(played / took).toFixed(0)} times as fast`);
  console.log(`${kills} kills of ${fights} fights, ${deaths} deaths, ${walked} walks, ${copper} copper; level ${c.state.self.level?.value}; not won: ${JSON.stringify(lost)}`);
  console.log(`${advances} advances (${(waiting / 1000).toFixed(1)} s until answered and read, ${(reading / 1000).toFixed(1)} s of all the time in the SDK's reading of events), ${asked} other requests, ${frames} events, ${(bytes / 1e6).toFixed(1)} MB`);
  console.log(`an advance by nothing takes ${trip.toFixed(3)} ms there and back, ${((trip * (advances + asked)) / 1000).toFixed(1)} s for as many requests`);
  Object.assign(globalThis, { setTimeout: real.set, clearTimeout: real.clear, fetch: real.fetch });
  Bun.sleep = ((ms: number) => new Promise((f) => real.set(f, ms))) as any;
  await down();
  console.log(readFileSync(`${HOME}/server.log`, "utf8").split("\n").filter((l) => l.includes("held for")).join("\n"));
  process.exit(0);
}

/** What stands in the way: shut doors, faces too steep to climb, and points nobody can stand on. */
async function obstacles() {
  const c = await made("blocked", 1, 1, 60);
  const raw = walker(c);
  const at = (p: number[]) => ({ x: p[0], y: p[1], z: p[2] });
  const near = await raw(at([-8897, 90, 90]));
  check("a point nobody can stand on names the nearest where one can", near.end.status === "target_off_mesh" && near.end.nearest, near.end);
  // It may be up a hill nobody can climb, but one who is there can stand and walk on it.
  const spot = near.end.nearest;
  if (spot) { await c.order(`.go ${spot.x} ${spot.y} ${spot.z + 1}`, 1500); const there = await raw(spot); check("and one can stand there", there.end.status === "arrived", there.end); }
  // The Deadmines' first door, which the creature before it opens when it dies.
  await c.order(".go -11208 1672 24.7", 2000);
  await raw(at([-11208.5, 1685.3, 25.7])); await Bun.sleep(1500);
  await c.order(".go -190.4 -446.8 54.6 36", 1500);
  const shut = await raw(at([-189.7, -470, 54.2]));
  check("a shut door ends the way short of it", shut.end.status === "path_incomplete" && shut.end.door?.entry === 13965 && Math.abs(shut.end.reachedPos.y + 455.4) < 1.5, shut.end);
  const said = await c.moveTo(at([-189.7, -470, 54.2])).catch((e: any) => ({ hint: String(e) }));
  check("and the SDK says so", /door/.test(said.hint ?? ""), said.hint);
  await c.logout();
}

/** Steps of a few yards to every side, from places all over floors that the mesh has in pieces: each gets an answer. */
async function steps() {
  const c = await made("stepper", 1, 1, 80);
  let n = 7, sent = 0;
  const roll = () => (n = (n * 1103515245 + 12345) % 2147483648) / 2147483648;
  // Onyxia's floor, the pirates' ship, Ironforge's forge, a shore.
  const floors: [number, number, number, number, number, number][] = [[-35, -215, -86, 249, 65, 45], [-70, -820, 40, 36, 45, 40], [-4800, -1110, 499, 0, 60, 60], [-9440, -1900, 62, 0, 60, 60]];
  for (const [x, y, z, map, w, h] of floors) for (let k = 0; k < 8; k++) {
    const at = [x + (roll() * 2 - 1) * w, y + (roll() * 2 - 1) * h];
    await c.order(`.go ${at[0]} ${at[1]} ${z} ${map}`, k ? 250 : 1500);
    const p = c.state.self.position.value ?? { x: at[0]!, y: at[1]!, z };
    for (let j = 0; j < 5; j++) await Promise.all(Array.from({ length: 30 }, async () => {
      const far = roll() * 5, way = roll() * 6.2832; sent++;
      const r = await post("/action", { token: c.tag, action: "move_to", x: p.x + Math.cos(way) * far, y: p.y + Math.sin(way) * far, z: p.z + roll() * 12 - 6, ...(roll() < 0.3 ? { force: true } : {}) });
      if (r.status >= 500) throw new Error(`${r.status} for a step`);
    }));
  }
  check("steps to every side are answered", (await health()).ok, sent);
  await c.logout();
}

/** The road up to Ironforge's gate, between the hills it runs through. */
async function road() {
  const c = await made("roader", 1, 1, 30);
  const raw = walker(c);
  await c.order(".go -5267.9 -513.3 388.7", 2500);
  // By the road itself: straight up from its foot is steeper than a client climbs.
  for (const p of [{ x: -5185, y: -585, z: 398 }, { x: -5095, y: -690, z: 421 }, { x: -5029.1, y: -813.1, z: 495.3 }, { x: -4903, y: -968.2, z: 501.5 }]) {
    const r = await raw(p);
    check(`road to ${p.x}`, r.end.status === "arrived", r.end);
  }
}

/** Someone of twenty learns to ride, buys a horse and is quicker on it, but not indoors. */
async function riding() {
  const c = await made("yonder", 1, 1, 20);
  await c.order(".money 1000000");
  await c.order(".go -9441 -1391 47", 2000);
  const near = (n: number) => c.state.units().find((u: any) => u.entry === n);
  const teacher = near(4732), seller = near(384);
  check("someone who teaches riding and someone with horses", teacher && seller, [teacher?.name, seller?.name]);
  if (!teacher || !seller) return;
  await c.moveTo(teacher, { timeout: 30_000 });
  const list = await c.trainerList(teacher).catch((e: any) => ({ status: String(e) }));
  check("the lessons in riding", list.spells?.length === 2, list.spells ?? list.status);
  const had = c.state.money!.value;
  const taught = await c.buySpell(teacher, 33388).catch((e: any) => ({ status: String(e) }));
  await Bun.sleep(400);
  check("learns to ride", taught.ok && c.state.money!.value < had && c.state.skills?.()?.some((k: any) => (k.skillId ?? k.id) === 762), [taught.status, had - c.state.money!.value]);
  await c.moveTo(seller, { timeout: 30_000 });
  const wares = heard(c, "SMSG_LIST_INVENTORY");
  await c.vendorList(seller);
  const ware = (await wares)?.items?.find((i: any) => i.itemId === 2414);
  const bought = heard(c, "SMSG_ITEM_PUSH_RESULT");
  if (ware) await c.buyItem(seller, ware.itemId, ware.slot, 1);
  check("buys a horse", ware && (await bought)?.itemId === 2414, ware);
  await Bun.sleep(400);
  const learned = await c.useItem("Pinto Bridle").catch((e: any) => ({ status: String(e) }));
  await Bun.sleep(4500);
  check("learns to call it", learned.ok && c.state.spells().some((x: any) => x.spellId === 472), learned.status);
  // Out of the stable, where nobody mounts, onto the road.
  const from = { x: -9475, y: -1370, z: 46 }, to = { x: -9530, y: -1330, z: 45 };
  await c.moveTo(from, { timeout: 30_000 });
  const pace = async () => { const a = c.state.self.position.value; const t = Date.now(); const r = await c.moveTo(c.state.self.position.value.x < -9500 ? from : to, { timeout: 30_000 }); return { yards: r.pathLength, ms: Date.now() - t, status: r.status, a }; };
  const foot = await pace();
  const up = await c.castSpell(472, c.state.self.guid).catch((e: any) => ({ status: String(e) }));
  await Bun.sleep(2500);
  check("sits on it", c.state.self.mounted?.value ?? c.state.self.mounted, up);
  const ride = await pace();
  const quicker = ride.yards / ride.ms / (foot.yards / foot.ms);
  check("rides, six tenths quicker", quicker > 1.45 && quicker < 1.75, [up.status, foot, ride, quicker]);
  // Up to an inn and in at its door: the horse stays outside, and doesn't come in.
  const mounted = () => c.state.self.mounted?.value ?? c.state.self.mounted;
  await c.order(".go -9450 56 57", 2500);
  const outside = mounted();
  const way = await c.moveTo({ x: -9462, y: 16, z: 57 }, { timeout: 30_000 });
  await Bun.sleep(500);
  check("the horse is gone once one is inside", outside && !mounted() && way.status === "arrived", [outside, mounted(), way.status, c.state.self.position.value]);
  const refused = heard(c, "SMSG_CAST_FAILED");
  await c.castSpell(472, c.state.self.guid).catch(() => {});
  const why = await refused;
  await Bun.sleep(2500);
  check("and can't be called there", !mounted() && why?.spellId === 472, why);
}

/** At a shed whose floor lies a yard over the bare ground: one stands on it, not in it, or no way leads on. */
async function shed() {
  const c = await made("vines", 1, 2, 5);
  const raw = walker(c);
  await c.order(".go -8938.253 -252 76.7", 2500);
  // Someone inside is walked up to, as far as the opening.
  const to = await raw({ x: -8938.2525, y: -242.12729, z: 78.45684 });
  check("up to the shed", to.end.status === "arrived" && to.end.pos.y < -243.5, to.end);
  check("onto its floor, as on AzerothCore", Math.abs(to.end.pos.z - 80.2239) < 0.01, to.end.pos.z);
  const on = await raw({ x: -8850.29, y: -224.03, z: 81.7778 });
  check("and on from it", on.end.status === "arrived", on.end);
}

/** One who lost everything is told the same again as one who comes in. */
async function again() {
  const c = await made("again", 1, 8, 12);
  const tree = await c.queryTalentTree();
  const first = tree.tabs?.flatMap((t: any) => t.talents ?? []).find((t: any) => (t.row ?? t.tier ?? 1) === 0);
  const learned = await c.learnTalent(first?.talentId ?? first?.id, 0).catch((e: any) => ({ status: String(e) }));
  check("learns a talent", learned.ok, learned.status ?? "");
  await c.castSpell(c.state.spells().find((s: any) => s.name === "Fire Blast")?.spellId ?? 2136, c.state.self.guid).catch(() => {});
  const same = ["SMSG_TALENTS_INFO", "SMSG_INITIALIZE_FACTIONS", "SMSG_BINDPOINTUPDATE", "SMSG_ALL_ACHIEVEMENT_DATA"];
  const listen = async (tag?: string) => { const got = new Map<string, string>(); const e = await connect("again", { subscribeEvents: false, ...(tag ? { token: tag } : {}) }); e.events.onAny((x: any) => { if (!got.has(x.opcode)) got.set(x.opcode, JSON.stringify(x.data)); }); return { e, got }; };
  const spells = (t: string) => JSON.parse(t).spells?.map((s: any) => s.spellId ?? s).sort().join();
  const name = c.state.self.name;
  const one = await listen(c.tag);
  await one.e.events.connect({ replay: true });
  for (let i = 0; i < 60 && !one.got.has("WB_REPLAY_DONE"); i++) await Bun.sleep(100);
  check("is told everything again", one.got.has("WB_REPLAY_DONE"), one.got.size);
  await c.logout(); await Bun.sleep(500);
  const two = await listen();
  await two.e.events.connect();
  await two.e.createSession({ character: name, race: 1, class: 8 });
  await Bun.sleep(1000);
  for (const op of same) check(`the same ${op} as on coming in`, one.got.get(op) !== undefined && one.got.get(op) === two.got.get(op), one.got.get(op) === two.got.get(op) ? "" : [one.got.get(op)?.slice(0, 200), two.got.get(op)?.slice(0, 200)]);
  check("and the same spells", spells(one.got.get("SMSG_INITIAL_SPELLS")!) === spells(two.got.get("SMSG_INITIAL_SPELLS")!));
  await two.e.logout();
}

/** What the holder of the secret sets for those who hold only a lease: accounts, how often, how many lines. */
async function limits() {
  const t = token("limits");
  check("an account that isn't listed is refused", (await post("/lease", { token: t, account: "NOBODY" })).body.error === "account_not_permitted");
  const lease = (await post("/lease", { token: t, account: "LISTED" })).body.secret;
  const all = await Promise.all(Array.from({ length: 12 }, () => post("/action", { token: t, action: "stop" }, "POST", lease)));
  const over = all.filter((r) => r.body.error === "rate_limited" && r.status === 429).length;
  check("a lease that asks too often is told so", over >= 6 && over <= 8, { over, of: 12 });
  check("the holder of the secret isn't", (await Promise.all(Array.from({ length: 12 }, () => post("/action", { token: t, action: "stop" })))).every((r) => r.status !== 429));
  await Bun.sleep(1100);
  check("and a second later it may again", (await post("/action", { token: t, action: "stop" }, "POST", lease)).status !== 429);
  const { connect: dial } = await import("node:net");
  const lines = await Promise.all(Array.from({ length: 30 }, () => new Promise<any>((f) => { const x: any = dial(PORT + 2, "127.0.0.1", () => setTimeout(() => f(x), 300)); x.on("close", () => { x.gone ??= performance.now(); }); x.on("error", () => {}); })));
  const began = performance.now();
  const kept = lines.filter((x) => !x.gone);
  check("half the lines at most are strangers'", kept.length > 0 && kept.length <= 20, { kept: kept.length, of: 30 });
  await Bun.sleep(10_300);
  check("who have ten seconds to say who they are", kept.every((x) => x.gone), kept.map((x) => Math.round(x.gone - began)));
  check("and the door still answers", (await health()).ok);
}

/** Going back to a moment: what was done since is undone, and the same again comes out the same. */
async function back() {
  const c = await connect("again", { allowGm: true }), name = fresh("Ag");
  await c.createSession({ character: name, race: 1, class: 1 });
  await c.say(".levelup 4"); await c.say(".money 100");
  let now = (await health()).clock.nowMs as number;
  const step = async (t: string, ms: number) => { now = (await post("/advance", { token: t, untilMs: now + ms })).body.nowMs; await Bun.sleep(100); };
  await step(c.tag, 8000);
  const purse = c.state.money.value, start = now, me = c.state.self.guid, where = point(c.state.self.position.value);
  const kept = await post("/moment", { name: "start" });
  check("a moment is kept", kept.status === 200 && kept.body.nowMs === start, kept.body);
  check("not by whoever holds a lease only", await (async () => { const t = token("low"); const l = (await post("/lease", { token: t, account: "LOW" })).body.secret; return (await post("/moment", { name: "x" }, "POST", l)).body.error; })() === "operator_only");
  const deeds = async (k: any) => {
    const heard: string[] = [];
    const off = k.events.onAny((e: any) => { if (e.ts > start) heard.push(`${e.ts} ${e.opcode} ${JSON.stringify(e.data)}`); });
    await k.say(".money 7");
    await post("/action", { token: k.tag, action: "move_to", x: -8913.2, y: -137.6, z: 80.9 });
    for (let i = 0; i < 20; i++) await step(k.tag, 1000);
    off?.();
    return heard;
  };
  const first = await deeds(c);
  check("time goes on after it", c.state.money.value === purse + 7 && first.length > 20, { money: c.state.money.value, events: first.length });
  const r = await post("/moment/back", { name: "start" });
  now = r.body.nowMs;
  await step(c.tag, 0); await Bun.sleep(300);
  check("and the world goes back", r.status === 200 && now === start && c.state.money.value === purse, { ...r.body, money: c.state.money.value });
  const second = await deeds(c);
  check("one who still listens can go on from there", c.state.money.value === purse + 7, second.length);
  // As a run that begins anew does it: a program of its own, on the same account.
  c.close?.();
  now = (await post("/moment/back", { name: "start" })).body.nowMs;
  const d = await connect("again", { allowGm: true });
  const s = await d.createSession({ character: name });
  await step(d.tag, 0); await Bun.sleep(300);
  check("another program goes on as the one that stands there", String(d.state.self.guid) === String(me) && d.state.money?.value === purse && JSON.stringify(point(d.state.self.position.value)) === JSON.stringify(where), { s, money: d.state.money?.value });
  const third = await deeds(d);
  // Each program asks things of its own, but the world's creatures go where they went.
  const moves = (v: string[]) => v.filter((l) => l.includes("SMSG_MONSTER_MOVE"));
  const a = moves(second), b = moves(third), odd = a.findIndex((l, i) => b[i] !== l);
  check("and what the world does is the same to the letter", a.length > 10 && a.length === b.length && odd < 0, { moves: [a.length, b.length], ...(odd < 0 ? {} : { a: a[odd]?.slice(0, 160), b: b[odd]?.slice(0, 160) }) });
  check("no moment of that name", (await post("/moment/back", { name: "none" })).body.error === "no_moment");
}

const what = process.argv[2] ?? "all";
if (what === "down") await down();
else if (what === "up") {
  await up(process.argv[3] === "held");
  console.log(`WRATHBENCH_MODULE_URL=${BASE} WRATHBENCH_MODULE_SECRET=${SECRET}`);
} else if (what === "pace") {
  await up(true, { LEYLINE_SAVE: "none" });
  await pace(Number(process.argv[3] ?? 30));
} else {
  await up(false, { LEYLINE_SAVE: "none" });
  // Side by side, each on an account of its own.
  // Each run begins with nobody: an account holds ten characters.
  const all = [entrance, firstQuests, spells, crafts, timers, shop, death, ways, rubbish, obstacles, steps, road, riding, shed, again, auction];
  await Promise.all(all.filter((f) => what === "all" || process.argv.includes(f.name)).map((f) => f().catch((e) => { failed++; console.log(`FAIL ${f.name}`, e); })));
  // An arena to itself. The SDK takes it to begin after a minute, as it does everywhere.
  if (what === "all" || process.argv.includes("arena")) { await up(false, { LEYLINE_SAVE: "none", LEYLINE_ARENAS: "11" }); try { await arena(); } catch (e) { failed++; console.log("FAIL arena", e); } }
  if (what === "all" || process.argv.includes("held")) { await up(true, { LEYLINE_SAVE: "none" }); try { await held(); } catch (e) { failed++; console.log("FAIL held", e); } }
  if (what === "all" || process.argv.includes("back")) { await up(true, { LEYLINE_SAVE: "none" }); try { await back(); } catch (e) { failed++; console.log("FAIL back", e); } }
  if (what === "all" || process.argv.includes("limits")) {
    await up(true, { LEYLINE_SAVE: "none", LEYLINE_MODULE_ACCOUNTS: "listed, Other", LEYLINE_MODULE_RATE: "5", LEYLINE_MODULE_BURST: "5", LEYLINE_MODULE_LINES: "40" });
    try { await limits(); } catch (e) { failed++; console.log("FAIL limits", e); }
  }
  if (process.env.KEEP !== "1") await down();
  console.log(failed === 0 ? "all passed" : `${failed} failed`);
  process.exit(failed === 0 ? 0 : 1);
}
