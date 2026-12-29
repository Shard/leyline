// tools/versus.ts: the same players doing the same things on two servers, and what each server spends on it.
//
//   bun tools/versus.ts load NAME PLAYERS SECONDS       against MODULE_URL, with MODULE_SECRET
//
// Any server that speaks wrath-mcp's module protocol will do: Leyline, or AzerothCore with its module. The
// players are driven from here over that protocol, so both servers get the same requests at the same pace; what
// is measured is the server's own process: SERVER_PID, or every process of the containers in SERVER_CONTAINERS.
// The loads: `idle`, nobody; `stand`, everyone in one place; `walk`, everyone walking about; `hunt`, everyone
// killing what is nearest.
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
const players: any[] = [];
let kills = 0, swings = 0, walks = 0, deaths = 0, going = true;

async function enter(n: number) {
  const c = await sdk.connect({ baseUrl: BASE, token: `versus-${crypto.randomUUID()}`, secret: SECRET, account: `${process.env.ACCOUNTS ?? "VERSUS"}${n + 1}` });
  const name = `Vers${letters(n)}`;
  await c.createSession({ character: name, race: 1, class: 1 });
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

if (process.argv[2] !== "load") { console.error("versus.ts load idle|stand|walk|hunt PLAYERS SECONDS"); process.exit(2); }
for (let n = 0; n < N; n += 5) await Promise.all(Array.from({ length: Math.min(5, N - n) }, (_, k) => enter(n + k)));
await nap(5000);
const doing = players.map((c, n) => (load === "walk" ? walk(c, n) : load === "hunt" ? hunt(c) : Promise.resolve()));
await nap(3000);
const a = spent(), t = performance.now(), before = { kills, swings, walks };
await nap(S * 1000);
const b = spent(), took = (performance.now() - t) / 1000;
going = false;
console.log(JSON.stringify({ load, players: N, seconds: Math.round(took), cpuPercent: +(((b.cpu - a.cpu) / took) * 100).toFixed(2), memoryMB: Math.round(b.mb), swings: swings - before.swings, walks: walks - before.walks, kills: kills - before.kills, deaths }));
await Promise.race([Promise.allSettled(doing), nap(16_000)]);
await Promise.allSettled(players.map((c) => c.logout()));
process.exit(0);
