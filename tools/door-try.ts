#!/usr/bin/env bun
/**
 * Tries the door for agents with wrath-mcp's own SDK, on a server of its own.
 *
 *   tools/door-try.ts               starts a server, plays a first quest and a few checks, says what passed
 *   tools/door-try.ts up [held]     only starts the server, and says how to reach it
 *   tools/door-try.ts down          stops that one
 *   tools/door-try.ts pace [secs]   how fast one scripted character plays on a held clock, and where the time goes
 *
 * WRATH_MCP is a checkout of wrath-mcp with its packages installed (../wrathbench/wrath-mcp by default).
 * Ports are 38060 to 38062; the state is in out/door-try. Build out/leyline first (tools/dev).
 */
import { existsSync, mkdirSync, openSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { spawn } from "node:child_process";
import { resolve } from "node:path";

const ROOT = resolve(import.meta.dir, "..");
const HOME = `${ROOT}/out/door-try`;
const MCP = resolve(process.env.WRATH_MCP ?? `${ROOT}/../wrathbench/wrath-mcp`);
const SECRET = "door-try-only-0123456789-0123456789-ab";
const BASE = "http://127.0.0.1:38062";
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
    LEYLINE_LOGIN_PORT: "38060", LEYLINE_WORLD_PORT: "38061", LEYLINE_MODULE_PORT: "38062", LEYLINE_MODULE_SECRET: SECRET,
    LEYLINE_STATE: `${HOME}/state`, LEYLINE_MODS: `${HOME}/mods.d`, LEYLINE_COMMANDS: "1", LEYLINE_CLOCK: held ? "held" : "", LEYLINE_SEED: "7", ...extra,
  });
  writeFileSync(`${HOME}/leyline`, readFileSync(`${ROOT}/out/leyline`), { mode: 0o755 });
  const log = openSync(`${HOME}/server.log`, "w");
  const p = spawn(`${HOME}/leyline`, ["serve"], { cwd: ROOT, env, detached: true, stdio: ["ignore", log, log] });
  p.unref();
  writeFileSync(`${HOME}/server.pid`, String(p.pid));
  for (let i = 0; i < 100; i++) {
    if (await health().then((h) => h.ok, () => false)) return;
    await Bun.sleep(100);
  }
  throw new Error(`the server never answered; see ${HOME}/server.log`);
}

export async function down() {
  const file = `${HOME}/server.pid`;
  if (!existsSync(file)) return;
  const pid = Number(readFileSync(file, "utf8"));
  // Only what was started here: a number may have passed to something else since.
  const ours = await Bun.file(`/proc/${pid}/environ`).text().then((t) => t.includes(HOME), () => false);
  if (ours) {
    process.kill(pid, "SIGTERM");
    for (let i = 0; i < 50 && existsSync(`/proc/${pid}`); i++) await Bun.sleep(100);
  }
  rmSync(file);
}

const token = (name: string) => `door-try-${name}-${crypto.randomUUID()}`;
const connect = (name: string, more: object = {}) => sdk.connect({ baseUrl: BASE, token: token(name), secret: SECRET, account: name.toUpperCase(), ...more });
const letters = (n: number) => { let s = ""; for (; n > 0; n = Math.floor(n / 26)) s += String.fromCharCode(97 + (n % 26)); return s; };
/** A name nobody has yet. */
const fresh = (start: string) => (start + letters(Date.now() % 1e9)).slice(0, 12);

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

const what = process.argv[2] ?? "all";
if (what === "down") await down();
else if (what === "up") {
  await up(process.argv[3] === "held");
  console.log(`WRATHBENCH_MODULE_URL=${BASE} WRATHBENCH_MODULE_SECRET=${SECRET}`);
} else {
  await up(false);
  // Side by side, each on an account of its own.
  await Promise.all([entrance, firstQuests].map((f) => f().catch((e) => { failed++; console.log(`FAIL ${f.name}`, e); })));
  if (process.env.KEEP !== "1") await down();
  console.log(failed === 0 ? "all passed" : `${failed} failed`);
  process.exit(failed === 0 ? 0 : 1);
}
