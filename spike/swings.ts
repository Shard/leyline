// Fresh paladins fight what stands about Northshire with nothing but their first weapon; every swing is written down.
// The same on AzerothCore and on Leyline; swings.py compares. Paths are those of this trial.
// swings.ts ac|ley ACCOUNT GAME_SECONDS OUT
const [where, account, secs, out] = process.argv.slice(2) as [string, string, string, string];
const D = import.meta.dir + "/../out/spike/", ac = where === "ac";
const S = (await Bun.file(D + (ac ? "ac/secret" : "srv/secret")).text()).trim(), U = `http://127.0.0.1:${ac ? 38292 : 38192}`;
const post = async (p: string, b: unknown) => (await (await fetch(U + p, { method: "POST", headers: { authorization: `Bearer ${S}`, "content-type": "application/json" }, body: JSON.stringify(b) })).json()) as any;
const token = "probe-" + crypto.randomUUID(); const l = await post("/lease", { token, account });
process.env.WRATHBENCH_TOKEN = token; process.env.WRATHBENCH_SECRET = l.secret;
const real = { now: Date.now.bind(Date) };
const drive = ac ? undefined : (await import(D + "wb/wrath-mcp/mcp/src/sandbox/held.ts")).drive;
let over = false; const rows: any[] = [];
const main = async () => {
  const { WrathClient } = await import(D + "wb/wrath-mcp/sdk/src/index.ts");
  const sdk: any = new WrathClient({ baseUrl: U, token, secret: l.secret, account } as any);
  await sdk.events.connect();
  const name = "Sw" + Array.from({ length: 7 }, () => "abcdefghijklmnoprstuvwyz"[Math.floor(Math.random() * 24)]).join("");
  await sdk.createSession({ character: name, race: 1, class: 2, gender: 0 });
  await Bun.sleep(2000);
  const me = String(sdk.state.self.guid), entry = new Map<string, any>();
  sdk.events.on("SMSG_ATTACKERSTATEUPDATE", (e: any) => { const d = e.data; const a = String(d.attackerGuid ?? d.attacker), v = String(d.victimGuid ?? d.targetGuid ?? d.victim); if (a !== me && v !== me) return; const o = entry.get(a === me ? v : a); rows.push({ ts: e.ts, mine: a === me, level: sdk.state.self.level?.value, foe: o, ...d }); });
  const end = Date.now() + Number(secs) * 1000, bad = new Set<string>();
  while (Date.now() < end) {
    const hp = sdk.state.self.health?.value; if (hp?.current === 0) { rows.push({ died: Date.now() }); break; }
    const us = (sdk.state.units({ type: "unit", maxDistance: 100 } as any) as any[]).filter((u) => !u.dead && [299, 6, 69].includes(u.entry) && !bad.has(u.guid));
    for (const u of sdk.state.units({ type: "unit", maxDistance: 100 } as any) as any[]) entry.set(String(u.guid), [u.entry, u.level]);
    const on = us.find((u) => String(u.targetGuid ?? u.target) === me) ?? us[0];
    if (!on) { await Bun.sleep(1000); continue; }
    if (hp && hp.current < hp.max * 0.6 && String(on.targetGuid ?? on.target) !== me) { await Bun.sleep(1000); continue; }
    await sdk.moveTo(on.guid, { timeout: 30000 }).catch(() => 0);
    const p = sdk.state.units({ type: "unit", maxDistance: 100 } as any).find((x: any) => x.guid === on.guid);
    if (!p || p.dead) continue; if (p.distance > 5) { bad.add(on.guid); continue; }
    await sdk.setTarget(on.guid).catch(() => 0); await sdk.face({ x: p.x, y: p.y }).catch(() => 0); await sdk.attackStart(on.guid).catch(() => 0);
    const t = Date.now(); rows.push({ began: t, foe: [on.entry, on.level], guid: on.guid });
    for (;;) {
      await Bun.sleep(250); const q = (sdk.state.units({ type: "unit", maxDistance: 100 } as any) as any[]).find((x) => x.guid === on.guid);
      if (!q || q.dead) { rows.push({ ended: Date.now(), took: Date.now() - t, foe: [on.entry, on.level], level: sdk.state.self.level?.value }); break; }
      if (Date.now() - t > 60000 || sdk.state.self.health?.value.current === 0) break;
      if (q.distance > 4) await sdk.moveTo(on.guid, { timeout: 5000 }).catch(() => 0);
      await sdk.face({ x: q.x, y: q.y }).catch(() => 0);
    }
  }
  await Bun.write(out, rows.map((r) => JSON.stringify(r, (_, v) => typeof v === "bigint" ? String(v) : v)).join("\n"));
  console.log(where, account, rows.length, "rows", JSON.stringify(rows.find((r) => r.mine)).slice(0, 500));
  over = true;
};
void main().catch((e) => { console.log(where, String(e), e?.stack?.slice(0, 400)); over = true; });
if (drive) await drive(() => over); else while (!over) await Bun.sleep(200);
process.exit(0);
