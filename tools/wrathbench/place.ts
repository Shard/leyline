// place.ts --account A --character C --scenario S: what WrathBench's infra/fixtures/apply.ts does with SQL, by
// Leyline's POST /place. Copied into WrathBench's infra/fixtures by tools/wrathbench/run.
import { ACHIEVEMENT_FIXTURE_DATE, SCENARIOS } from "./scenarios";
const arg = (n: string) => { const i = process.argv.indexOf(`--${n}`); return i < 0 ? undefined : process.argv[i + 1]; };
const s = (SCENARIOS as Record<string, object>)[arg("scenario") ?? ""];
if (!s) { console.error(`no scenario ${arg("scenario")}`); process.exit(2); }
const r = await fetch(`http://${process.env.MODULE_HOST}:${process.env.MODULE_PORT}/place`, {
  method: "POST",
  headers: { authorization: `Bearer ${process.env.WRATHBENCH_MODULE_SECRET}` },
  body: JSON.stringify({ account: arg("account"), character: arg("character"), place: { ...s, achievedAt: ACHIEVEMENT_FIXTURE_DATE } }),
});
console.log(`placed ${arg("character")} for ${arg("scenario")}: ${r.status} ${await r.text()}`);
process.exit(r.ok ? 0 : 1);
