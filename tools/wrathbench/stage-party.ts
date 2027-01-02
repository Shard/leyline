// Leyline's stand-in for stage-party.ts (its original beside it as stage-party-ac.ts): the same request and
// outcome, without a database or a console. One POST /place a member does what SQL and SOAP did.
export * from "./stage-party-ac";
import { connect, type WrathClient } from "@wrathbench/sdk";
import { readFileSync } from "node:fs";
import { MODULE_SECRET } from "../smoke/lib/auth";
import { moduleBase } from "../smoke/lib/module";
import { itemEnchantments, raidTrainerSpells } from "./raid-loadouts";
import { partyScenario, soloLoadout, stagedLoadout, type Loadout } from "./loadouts";
import { SCENARIOS, type Scenario } from "./scenarios";
import { convertToRaid, groupKind } from "./stage-party-ac";
import type { StageOptions, StageOutcome, StageRequest, StagedMember } from "./stage-party-ac";

const taught = readFileSync(process.env.LEYLINE_CONTENT + "/trainer_spell.tsv", "utf8").split("\n").slice(1).map((l) => l.split("\t").map(Number));
const rowsOf = (l: Loadout, level: number) => taught.filter((r) => r[0] === l.trainerId && r[8]! <= level).map((r) => ({ spell: r[1]!, reqs: r.slice(5, 8).filter((x) => x > 0) }));
const spellsOf = (l: Loadout, level: number) => [...new Set(rowsOf(l, level).map((r) => r.spell))].sort((a, b) => a - b);

export async function stageParty(req: StageRequest, opts: StageOptions = {}): Promise<StageOutcome> {
  const t0 = Date.now(), log = opts.log ?? console.log, base = moduleBase();
  const headers = { authorization: `Bearer ${MODULE_SECRET}`, "content-type": "application/json" };
  const post = async (path: string, body: unknown): Promise<any> => (await fetch(base + path, { method: "POST", headers, body: JSON.stringify(body) })).json();
  const token = (what: string) => `stage-${what}-${crypto.randomUUID()}`;
  const scenario = SCENARIOS[req.scenario as keyof typeof SCENARIOS] as Scenario;
  const online: { c: WrathClient; name: string }[] = [], staged: StagedMember[] = [];
  try {
    for (const [i, m] of req.members.entries()) {
      const l = req.kit === "loadout" ? soloLoadout(m as any, req.level) : stagedLoadout(m as any, req.level);
      if (typeof l === "string") throw new Error(l);
      for (const c of (await post("/characters", { token: token("list"), account: m.account })).enum?.characters ?? []) await post("/character-delete", { token: token("del"), account: m.account, character: c.name });
      const c = await connect({ baseUrl: base, token: token("make"), secret: MODULE_SECRET, account: m.account });
      await c.createSession({ account: m.account, character: m.character, race: l.race, class: l.class });
      // One built for its level learns nothing that hangs on a talent it did not take.
      const spells = l.level !== undefined ? raidTrainerSpells(l, rowsOf(l, req.level), await c.queryTalentTree()) : spellsOf(l, req.level);
      await c.logout(); c.close();
      const items = [
        ...l.bags.map((b, n) => ({ entry: b.item, slot: 19 + n })),
        // "id duration charges" for each place.
        ...l.gear.map((g) => ({ entry: g.item, slot: g.slot, works: (itemEnchantments(g) ?? "").split(" ").filter((_, n, all) => n % 3 === 0 && n < all.length - 1).map(Number) })),
        { entry: 6948, count: 1 },
        ...l.supplies.map((s) => ({ entry: s.item, count: s.count })),
        ...(i === 0 ? scenario.items ?? [] : []),
      ];
      const place = { ...partyScenario(l, spells, scenario, req.level, req.kit === "loadout" ? req.spot ?? 0 : i), clearItems: true, items, keys: i === 0 ? scenario.keys ?? [] : [] };
      const r = await post("/place", { account: m.account, character: m.character, place });
      if (!r.ok || r.notGiven.length) throw new Error(`${m.character}: ${JSON.stringify(r)}`);
      const s = await connect({ baseUrl: base, token: token("party"), secret: MODULE_SECRET, account: m.account });
      online.push({ c: s, name: m.character });
      await s.createSession({ account: m.account, character: m.character }); await Bun.sleep(300);
      const equipped: Record<number, number> = {};
      for (const it of s.state.inventory) if (it.slot < 19 && it.itemId !== undefined) equipped[it.slot] = it.itemId;
      staged.push({ member: m.member, account: m.account, character: m.character, loadout: l.id, characterGuid: Number(s.state.self.guid), equipped, talents: l.talents.map((t) => t.spell) } as StagedMember);
    }
    for (const [i, o] of online.slice(1).entries()) {
      const lead = online[0]!, inv = await lead.c.inviteToGroup(o.name, { timeout: 10_000 });
      if (!inv.ok) throw new Error(`no invite for ${o.name}: ${inv.hint}`);
      await o.c.events.waitForOpcode("SMSG_GROUP_INVITE", { timeout: 10_000 });
      const g = await o.c.acceptGroupInvite({ timeout: 10_000 });
      if ("status" in g) throw new Error(`${o.name} could not accept: ${g.hint}`);
      // A raid's door lets only a raid in, and a party holds five.
      if (i === 0 && groupKind(req.scenario) === "raid") await convertToRaid(lead.c);
    }
    await Bun.sleep(300);
    const detail = `staged ${staged.length} in ${Date.now() - t0} ms`; log(detail);
    return { ok: true, detail, leader: online[0]!.name, members: staged, ms: Date.now() - t0 };
  } catch (e) {
    return { ok: false, step: "request", reason: e instanceof Error ? e.message : String(e), ms: Date.now() - t0 };
  } finally {
    for (const o of online) { await o.c.logout().catch(() => {}); o.c.close(); }
  }
}
