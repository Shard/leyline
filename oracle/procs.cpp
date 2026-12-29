// What sets auras off, by AzerothCore's own rules: `tools/oracle` picks SpellMgr::LoadSpellProcs,
// SpellMgr::CanSpellTriggerProcOnEvent, Aura::CalcProcChance and Unit::GetPPMProcChance out as they stand.
//
//   oracle-procs DBC CONTENT EVENTS > ANSWERS
//
// First the rule of every aura that has one, then for each of them so many events, with whether it
// answers and how often. `lab procs` reads the lines and holds them against its own.
#include <chrono>
#define main spell_main
#include "spell.cpp"
#undef main
#undef LOG_ERROR
#define LOG_ERROR(...) ((void)0)
#include "procs_global.inc"

namespace procs {
typedef std::chrono::milliseconds Milliseconds;
#include "procs_types.inc"
struct Spell { SpellInfo const* s; SpellInfo const* GetSpellInfo() const { return s; } };
struct Player; 
struct Unit { uint32 level = 1, pace[3] = {}; Player* ToPlayer() { return nullptr; } uint32 GetLevel() const { return level; } Player* GetSpellModOwner() const { return nullptr; } uint32 GetAttackTime(WeaponAttackType t) const { return pace[t]; } float GetPPMProcChance(uint32, float, SpellInfo const*) const; };
struct Player : Unit { bool isHonorOrXPTarget(Unit*) { return true; } void ApplySpellMod(uint32, SpellModOp, float&) {} };
struct DamageInfo { WeaponAttackType t; WeaponAttackType GetAttackType() const { return t; } };
struct HealInfo {};
struct ProcEventInfo {
    Unit* actor; uint32 flags, types, phase, hits; Spell* spell; DamageInfo* harm; HealInfo* heal; SpellSchoolMask school;
    Unit* GetActor() { return actor; } Unit* GetActionTarget() const { return nullptr; } uint32 GetTypeMask() const { return flags; } uint32 GetSpellTypeMask() const { return types; } uint32 GetSpellPhaseMask() const { return phase; } uint32 GetHitMask() const { return hits; }
    SpellInfo const* GetSpellInfo() const { return spell ? spell->s : nullptr; } SpellSchoolMask GetSchoolMask() const { return spell ? spell->s->GetSchoolMask() : school; } DamageInfo* GetDamageInfo() const { return harm; } HealInfo* GetHealInfo() const { return heal; }
};
struct Aura { SpellInfo const* s; Unit* by; Unit* GetCaster() const { return by; } SpellInfo const* GetSpellInfo() const { return s; } uint32 GetId() const { return s->Id; } float CalcProcChance(SpellProcEntry const&, ProcEventInfo&) const; };
struct Rules {
    std::vector<SpellInfo*>& mSpellInfoMap = manager.mSpellInfoMap; SpellProcMap mSpellProcMap;
    SpellInfo const* GetSpellInfo(uint32 id) const { return manager.GetSpellInfo(id); } void LoadSpellProcs(); bool CanSpellTriggerProcOnEvent(SpellProcEntry const&, ProcEventInfo&) const;
} static rules;
typedef Rules SpellMgr;
bool InitTriggerAuraData();
#include "procs_picked.inc"

static uint32 pick(uint32 n) { return uint32(nextDie() % n); }
template <size_t N> static uint32 one(uint32 const (&of)[N]) { return of[pick(N)]; }

static std::map<uint32, std::vector<SpellInfo const*>> kin; static std::vector<SpellInfo const*> any;
static std::map<uint32, SpellProcEntry> begin() {
    for (auto s : manager.mSpellInfoMap) if (s) { any.push_back(s); if (s->SpellFamilyName) kin[s->SpellFamilyName].push_back(s); }
    rules.LoadSpellProcs(); dice = 20260301; leastRoll = false; return {rules.mSpellProcMap.begin(), rules.mSpellProcMap.end()};
}
// Something that happens to one who bears an aura with such a rule.
struct Drawn { Unit from; Spell by{}; DamageInfo harm{BASE_ATTACK}; HealInfo heal; ProcEventInfo i{&from, 0, 7, 2, 1, nullptr, nullptr, nullptr, SPELL_SCHOOL_MASK_NORMAL}; };
static void draw(SpellProcEntry const& e, Drawn& d) {
    static uint32 const swings[] = {0x400004, 0x800004, 0x100008, 0x8}, ends[] = {1, 2, 0x1000000}, fared[] = {1, 1, 2, 2, 0x401, 0x402, 0x41, 4, 8, 0x10, 0x20, 0x40, 0x400, 0x800};
    static uint32 const told[] = {0x400010, 0x800010, 0x20, 0x100020, 0x40, 0x80, 0x100, 0x200, 0x100200, 0x400, 0x800, 0x1000, 0x2000, 0x102000, 0x4000, 0x8000, 0x10000, 0x20000, 0x120000, 0x40000, 0x80000, 0x180000, 0x201000};
    auto& [from, by, harm, heal, i] = d; from.level = 1 + pick(80); for (auto& p : from.pace) p = 1000 + 100 * pick(30);
    i.hits = one(fared);
    if (!pick(5)) { i.flags = pick(4) ? one(swings) : one(ends); if (i.flags & 0x140000C) { i.types = 1; if (i.flags != 0x1000000) i.harm = &harm; } if (i.flags & 0x800000 || i.flags & 8 && pick(2)) harm.t = OFF_ATTACK; }
    else {
        auto& near = kin[e.SpellFamilyName]; by.s = e.SpellFamilyName && !near.empty() && pick(5) ? near[pick(uint32(near.size()))] : any[pick(uint32(any.size()))];
        // Mostly one of those it asks for, or few of them would ever answer.
        if (e.SpellFamilyName && pick(4)) for (int k = 0; k < 400 && !by.s->IsAffected(e.SpellFamilyName, e.SpellFamilyMask); ++k) by.s = near.empty() ? by.s : near[pick(uint32(near.size()))];
        i.spell = &by; i.flags = one(told); for (int k = 0; k < 20 && pick(6) && !(i.flags & e.ProcFlags); ++k) i.flags = one(told);
        if ((i.flags & 0x215550) && !pick(3)) i.phase = pick(2) ? 1 : 4; else i.types = 1u << pick(3);
        if (i.flags & 0x100000) i.types = 1; if (i.phase == 2) { if (i.types == 2) i.heal = &heal; else i.harm = &harm; }
        if (by.s->DmgClass == SPELL_DAMAGE_CLASS_MELEE) { if (i.flags & 0x800000 || !(i.flags & 0x400000) && pick(2)) harm.t = OFF_ATTACK; } else if (by.s->IsRangedWeaponSpell()) harm.t = RANGED_ATTACK;
        // A strike heals nobody in the picked rule, which asks it for its hand.
        if (i.heal && (by.s->DmgClass == SPELL_DAMAGE_CLASS_MELEE || by.s->IsRangedWeaponSpell())) { i.heal = nullptr; i.harm = &harm; i.types = 1; }
    }
}

static void run(int events) {
    auto all = begin();
    for (auto& [id, e] : all) printf("P %u %u %u %u %u %u %u %u %u %u %u %u %u %u %lu %u\n", id, e.SchoolMask, e.SpellFamilyName, e.SpellFamilyMask[0], e.SpellFamilyMask[1], e.SpellFamilyMask[2], e.ProcFlags, e.SpellTypeMask, e.SpellPhaseMask, e.HitMask, e.AttributesMask, e.DisableEffectsMask,
        bits(e.ProcsPerMinute), bits(e.Chance), (unsigned long)e.Cooldown.count(), e.Charges);
    for (auto& [id, e] : all) for (int n = 0; n < events; ++n) {
        Drawn d; draw(e, d); auto& [from, by, harm, heal, i] = d;
        Aura a{manager.GetSpellInfo(id), &from}; bool can = rules.CanSpellTriggerProcOnEvent(e, i);
        printf("E %u %u %u %u %u %u %u %u %u %u %u %u | %d %u\n", id, by.s ? by.s->Id : 0, i.flags, i.types, i.phase, i.hits, uint32(harm.t), i.harm ? 1 : i.heal ? 2 : 0, from.level, from.pace[0], from.pace[1], from.pace[2], can, can ? bits(a.CalcProcChance(e, i)) : 0);
    }
}
}

#ifndef GEAR
int main(int, char** argv) {
    dbcDir = argv[1]; sqlDir = argv[2]; loadStores();
    manager.LoadSpellCooldownOverrides(); manager.LoadSpellInfoCorrections(); manager.LoadSpellRanks(); manager.LoadSpellSpecificAndAuraState(); manager.LoadSkillLineAbilityMap(); manager.LoadSpellInfoCustomAttributes(); manager.LoadSpellGroups(); manager.LoadSpellBonuses(); manager.LoadSpellGroupStackRules();
    procs::run(atoi(argv[3]));
}
#endif
