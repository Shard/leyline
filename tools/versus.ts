// tools/versus.ts: the same players doing the same things on two servers, and what each server spends on it.
//
//   bun tools/versus.ts load NAME PLAYERS SECONDS       against MODULE_URL, with MODULE_SECRET
//   bun tools/versus.ts raiders PLAYERS                 makes who `raid` needs; for AzerothCore, prints the SQL
//                                                       that does it once they are offline
//
// Any server that speaks wrath-mcp's module protocol will do: Leyline, or AzerothCore with its module. The
// players are driven from here over that protocol, so both servers get the same requests at the same pace; what
// is measured is the server's own process: SERVER_PID, or on Linux every process of the containers in SERVER_CONTAINERS.
// The loads: `idle`, nobody; `stand`, everyone in one place; `walk`, everyone walking about; `hunt`, everyone
// killing what is nearest; `raid`, level 80s round the training dummy in Stormwind that is as tough as a raid's
// boss, half warriors and half rogues, whose blows never run dry.
import { existsSync, readFileSync } from "node:fs";
import { resolve } from "node:path";

const ROOT = resolve(import.meta.dir, "..");
const sdk: any = await import(`${resolve(process.env.WRATH_MCP ?? `${ROOT}/../wrathbench/wrath-mcp`)}/sdk/src/index.ts`);
const BASE = process.env.MODULE_URL!, SECRET = process.env.MODULE_SECRET!;
const [, , , load = "idle", many = "0", seconds = "60"] = process.argv;
const N = load === "idle" ? 0 : Number(many), S = Number(seconds);
const START = { x: -8949.95, y: -132.49, z: 83.53 };

/** Seconds of processor time so far, and memory held now in MB. */
function spent(): { cpu: number; mb: number } {
  const pids = process.env.SERVER_PID ? [process.env.SERVER_PID] : pidsOf(process.env.SERVER_CONTAINERS ?? "");
  let cpu = 0, mb = 0;
  for (const p of pids) {
    if (process.platform === "darwin") { // no /proc: minutes:seconds and kilobytes
      const [time = "0", kb = "0"] = Bun.spawnSync(["ps", "-o", "time=", "-o", "rss=", "-p", p]).stdout.toString().trim().split(/\s+/);
      cpu += time.split(":").reduce((s, x) => s * 60 + Number(x), 0); mb += Number(kb) / 1024;
      continue;
    }
    if (!existsSync(`/proc/${p}/stat`)) continue;
    const f = readFileSync(`/proc/${p}/stat`, "utf8").split(") ")[1]!.split(" ");
    cpu += (Number(f[11]) + Number(f[12])) / 100;
    mb += Number(/VmRSS:\s+(\d+)/.exec(readFileSync(`/proc/${p}/status`, "utf8"))?.[1] ?? 0) / 1024;
  }
  return { cpu, mb };
}
function pidsOf(names: string): string[] {
  const out: string[] = [];
  for (const n of names.split(",").filter(Boolean)) {
    const r = Bun.spawnSync(["docker", "top", n, "-eo", "pid"]);
    out.push(...r.stdout.toString().split("\n").slice(1).map((l) => l.trim()).filter(Boolean));
  }
  return out;
}

const letters = (n: number) => String.fromCharCode(97 + Math.floor(n / 26), 97 + (n % 26));
/** No name may have one letter three times running, as "Raid" and "dd" would. */
const named = (kind: string, n: number) => { const s = kind + letters(n); return /(.)\1\1/i.test(s) ? `${kind}o${letters(n)}` : s; };
const players: any[] = [];
let kills = 0, swings = 0, walks = 0, deaths = 0, going = true;

const RAID = load === "raid" || process.argv[2] === "raiders";
const DUMMY = { entry: 31146, x: -8791.87, y: 340.817, z: 101.102 };
const round = (n: number) => { const a = (n * 6.2832) / 40, r = 3 + (n % 2); return { x: DUMMY.x + Math.cos(a) * r, y: DUMMY.y + Math.sin(a) * r, z: DUMMY.z + 0.5 }; };
let casts = 0;

async function enter(n: number) {
  const c = await sdk.connect({ baseUrl: BASE, token: `versus-${crypto.randomUUID()}`, secret: SECRET, account: `${process.env.ACCOUNTS ?? "VERSUS"}${n + 1}` });
  const name = named(RAID ? "Raid" : "Vers", n);
  await c.createSession({ character: name, race: 1, class: RAID && n % 2 ? 4 : 1 });
  c.events.on("SMSG_SPELL_GO", (e: any) => { if (e.data.casterGuid === c.state.self.guid) casts++; });
  c.events.on("SMSG_ATTACKERSTATEUPDATE", (e: any) => { if (e.data.attackerGuid === c.state.self.guid) swings++; });
  c.events.on("SMSG_PARTYKILLLOG", () => { kills++; });
  players[n] = c;
}

const nap = (ms: number) => Bun.sleep(ms);
async function walk(c: any, n: number) {
  for (let k = 0; going; k++) {
    const a = (n * 2.4 + k * 1.7) % 6.283, r = 10 + ((n * 7 + k * 13) % 25);
    await c.moveTo({ x: START.x + Math.cos(a) * r, y: START.y + Math.sin(a) * r, z: START.z }, { timeout: 15_000 }).catch(() => {});
    walks++; await nap(200);
  }
}
async function hunt(c: any) {
  while (going) {
    if (c.state.self.health?.value.current === 0) { deaths++; await c.repop?.().catch(() => {}); await nap(3000); await c.reclaimCorpse?.().catch(() => {}); await nap(2000); continue; }
    const prey = c.state.units({ type: "unit" }).filter((u: any) => (u.entry?.value ?? u.entry) === 299 && !u.dead).sort((a: any, b: any) => (a.distance ?? 1e9) - (b.distance ?? 1e9));
    const u = prey[Math.floor(Math.random() * Math.min(3, prey.length))];
    if (!u) { await nap(500); continue; }
    if ((u.distance ?? 99) > 4) { await c.moveTo({ guid: u.guid, x: u.x, y: u.y, z: u.z }, { timeout: 15_000 }).catch(() => {}); walks++; }
    await c.setTarget(u.guid).catch(() => {}); await c.face?.({ x: u.x, y: u.y }).catch(() => {}); await c.attackStart(u.guid).catch(() => {});
    await nap(1000);
  }
}

/** Swinging, with Heroic Strike or Sinister Strike whenever there is the rage or energy for it. */
async function raid(c: any, n: number) {
  const it = () => c.state.units({ type: "unit" }).filter((u: any) => (u.entry?.value ?? u.entry) === DUMMY.entry)[0];
  for (let k = 0; going; k++) {
    const u = it(); if (!u) { await nap(500); continue; }
    if (k % 10 === 0) { await c.setTarget(u.guid).catch(() => {}); await c.face(DUMMY).catch(() => {}); await c.attackStart(u.guid).catch(() => {}); }
    await c.castSpell(n % 2 ? 1752 : 78, u.guid).catch(() => {});
    await nap(1000);
  }
}

/** Everyone `raid` needs, at level 80 in their places: by `/place` where there is one, else by SQL to run. */
async function raiders(many: number) {
  for (let n = 0; n < many; n += 5) await Promise.all(Array.from({ length: Math.min(5, many - n) }, (_, k) => enter(n + k)));
  await Promise.allSettled(players.map((c) => c.logout()));
  await nap(1000);
  for (let n = 0; n < many; n++) {
    const at = round(n), name = named("Raid", n);
    const r = await fetch(`${BASE}/place`, { method: "POST", headers: { authorization: `Bearer ${SECRET}`, "content-type": "application/json" },
      body: JSON.stringify({ account: `${process.env.ACCOUNTS ?? "VERSUS"}${n + 1}`, character: name, place: { level: 80, maxSkills: true, position: { map: 0, zone: 1519, o: 0, ...at } } }) });
    if (r.ok) { if (n === 0) console.error(await r.text()); continue; }
    if (r.status !== 404) throw new Error(`${name}: ${r.status} ${await r.text()}`);
    console.log(`UPDATE characters SET level=80, xp=0, map=0, zone=1519, position_x=${at.x}, position_y=${at.y}, position_z=${at.z}, health=30000 WHERE name='${name}' AND online=0;`);
    console.log(`UPDATE character_skills s JOIN characters c USING(guid) SET s.value=400, s.max=400 WHERE c.name='${name}' AND c.online=0 AND s.skill IN (43,44,45,46,54,55,95,118,160,162,172,173,176);`);
  }
}

if (process.argv[2] === "raiders") { await raiders(Number(process.argv[3] ?? 40)); process.exit(0); }
if (process.argv[2] !== "load") { console.error("versus.ts load idle|stand|walk|hunt|raid PLAYERS SECONDS, or raiders PLAYERS"); process.exit(2); }
// Docker on a Mac runs in a virtual machine: a process's number in there is nobody's out here, or somebody else's.
if (process.platform === "darwin" && process.env.SERVER_CONTAINERS && !process.env.SERVER_PID) { console.error("versus.ts: SERVER_CONTAINERS only works on Linux; on a Mac, run the server without Docker and name its SERVER_PID"); process.exit(2); }
for (let n = 0; n < N; n += 5) await Promise.all(Array.from({ length: Math.min(5, N - n) }, (_, k) => enter(n + k)));
await nap(5000);
const doing = players.map((c, n) => (load === "walk" ? walk(c, n) : load === "hunt" ? hunt(c) : load === "raid" ? raid(c, n) : Promise.resolve()));
await nap(3000);
const a = spent(), t = performance.now(), before = { kills, swings, walks, casts };
await nap(S * 1000);
const b = spent(), took = (performance.now() - t) / 1000;
going = false;
console.log(JSON.stringify({ load, players: N, seconds: Math.round(took), cpuPercent: +(((b.cpu - a.cpu) / took) * 100).toFixed(2), memoryMB: Math.round(b.mb), swings: swings - before.swings, casts: casts - before.casts, walks: walks - before.walks, kills: kills - before.kills, deaths }));
await Promise.race([Promise.allSettled(doing), nap(16_000)]);
// AzerothCore keeps them in the world for a minute more, where they would go on fighting and come back with the rage.
await Promise.allSettled(players.map((c) => c.attackStop()));
await Promise.allSettled(players.map((c) => c.logout()));
process.exit(0);
