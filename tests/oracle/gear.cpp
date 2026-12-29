// What the scripts of items, sets and enchantments do, by AzerothCore's own classes: `tools/oracle` copies each of
// them whole out of src/server/scripts, with the enums of its file, and here they are handed made-up moments.
//
//   oracle-gear DBC CONTENT MOMENTS > ANSWERS
//
// Each line is a moment and what the script made of it: `no` when it doesn't answer, `default` and the spells
// that the row sets off when those are what happens, and else each spell cast as `who>spell:whom:worth`, each
// aura taken away as `-spell`, each wait cut short as `cut:spell:ms`. `lab scripts` holds its own against them.
#define GEAR
#include "procs.cpp"

namespace gear {
using namespace std::chrono_literals; using procs::PROC_SPELL_TYPE_HEAL; using procs::PROC_SPELL_TYPE_DAMAGE; enum { MAX_RUNES = 6 }; static auto const SPELL_AURA_ANY = AuraType(0xFFFF);
typedef uint64 ObjectGuid;
static std::string said; static void say(std::string const& s) { if (!said.empty()) said += ' '; said += s; }
static uint32 const flameShock = 49233;
struct Player; struct Creature; struct Unit; struct Item;
struct Aura {
    uint32 id = 0; int32 stacks = 0, left = 0, most = 0, amount = 0;
    int32 GetStackAmount() const { return stacks; } int32 GetDuration() const { return left; } int32 GetMaxDuration() const { return most; } void SetDuration(int32 n) { left = n; say("left:" + std::to_string(n)); } void SetMaxDuration(int32 n) { most = n; say("most:" + std::to_string(n)); }
    void RefreshDuration() { say("again"); } void Remove();
};
struct AuraEffect { SpellInfo const* s; uint8 i; int32 amount; Aura* a; int32 GetAmount() const { return amount; } uint8 GetEffIndex() const { return i; } SpellInfo const* GetSpellInfo() const { return s; } uint32 GetId() const { return s->Id; } Aura* GetBase() const { return a; } void SetAmount(int32 n) { say("amount:" + std::to_string(n)); } };
struct Group {}; struct Map { bool IsBattlegroundOrArena() const { return false; } };
struct Later { template <class F, class T> void AddEventAtOffset(F f, T) { f(); } };
struct Unit : ::Unit {
    char name = '0'; uint8 cls = 1; uint32 entry = 0, most = 1000, uses = 0; float stats[5] = {}; bool grouped = false, resting = false, off = false, armored = false, critter = false, summoned = false, chaos = false; Unit* pet = nullptr;
    std::map<uint32, Aura> held; Aura* burning = nullptr; Later m_Events; Map map; Group group;
    Player* ToPlayer() { return player ? reinterpret_cast<Player*>(this) : nullptr; } Creature* ToCreature() { return player ? nullptr : reinterpret_cast<Creature*>(this); } bool IsPlayer() const { return player; } bool IsCreature() const { return !player; }
    uint8 getClass() const { return cls; } uint32 GetEntry() const { return player ? 0 : entry; } bool IsCritter() const { return critter; } bool IsSummon() const { return summoned; } bool IsAlive() const { return health > 0; } ObjectGuid GetGUID() const { return ObjectGuid(uint64(name)); }
    uint32 GetMaxHealth() const { return most; } Powers getPowerType() const { return Powers(uses); } float GetStat(Stats s) const { return stats[s]; } ShapeshiftForm GetShapeshiftForm() const { return ShapeshiftForm(form); } Unit* GetPet() const { return pet; } Group* GetGroup() { return grouped ? &group : nullptr; }
    uint32 GetRuneCooldown(uint8) const { return resting ? 5000 : 0; } Item* GetWeaponForAttack(WeaponAttackType, bool = false) const { return off ? (Item*)this : nullptr; } Map* FindMap() { return &map; }
    uint32 CountPctFromMaxHealth(int32 pct) const { return CalculatePct(most, pct); } bool HealthBelowPct(int32 pct) const { return health < CountPctFromMaxHealth(pct); } bool HealthBelowPctDamaged(int32 pct, uint32 damage) const { return int64(health) - int64(damage) < int64(CountPctFromMaxHealth(pct)); }
    bool HasAura(uint32 id) const { return id == 73422 && chaos || id == 54818 && off || id == 60141 && resting; } int32 GetCreatePowers(Powers) const { return baseMana; }
    // Players of one side; none of the creatures here is anyone's friend.
    bool IsFriendlyTo(Unit const* u) const { auto horde = [](uint8 c) { return c == 7 || c == 11; }; return u == this || player && u->player && horde(cls) == horde(u->cls); } Aura* GetAura(uint32 id) { auto i = held.find(id); return i == held.end() ? nullptr : &i->second; }
    void RemoveAurasDueToSpell(uint32 id) { if (held.erase(id)) say("-" + std::to_string(id)); }
    void cast(uint32 id, Unit* v, std::string worth) { if (!v) v = this; say(std::string(1, name) + ">" + std::to_string(id) + ":" + v->name + ":" + worth); }
    template <class... A> void CastSpell(Unit* v, uint32 id, A...) { cast(id, v, "-"); }
    template <class... A> void CastCustomSpell(uint32 id, SpellValueMod, int32 n, Unit* v, A...) { cast(id, v, std::to_string(n)); }
    template <class... A> void CastCustomSpell(Unit* v, uint32 id, int32 const* n, A...) { cast(id, v, n ? std::to_string(*n) : "-"); }
    void CastDelayedSpellWithPeriodicAmount(Unit* by, uint32 id, AuraType, int32 n, uint8 = 0) { by->cast(id, this, std::to_string(n)); }
    template <class... A> void Say(A...) {}
    void ModifySpellCooldown(uint32 id, int32 ms) { say("cut:" + std::to_string(id) + ":" + std::to_string(-ms)); }
    AuraEffect mine{}; AuraEffect* GetAuraEffect(AuraType t, SpellFamilyNames, uint32, uint32, uint32, ObjectGuid = ObjectGuid()) { if (t == SPELL_AURA_PERIODIC_DAMAGE) { mine.a = burning; if (burning) mine.s = manager.GetSpellInfo(burning->id); return burning ? &mine : nullptr; } return armored ? &mine : nullptr; }
    AuraEffect* GetAuraEffect(uint32 id, uint8, ObjectGuid = ObjectGuid()) { auto a = GetAura(id); if (!a) return nullptr; mine.a = a; mine.amount = a->amount; return &mine; }
};
static Unit* all[3]; void Aura::Remove() { say("-" + std::to_string(id)); }
struct Player : Unit { bool isHonorOrXPTarget(Unit*) { return true; } }; struct Creature : Unit {};
struct ObjectAccessor { static Unit* GetUnit(Unit const& by, ObjectGuid g); };
Unit* ObjectAccessor::GetUnit(Unit const&, ObjectGuid g) { for (auto u : all) if (u && u->GetGUID() == g) return u; return nullptr; }
struct DamageInfo { uint32 n; uint32 GetDamage() const { return n; } }; struct HealInfo { uint32 n, gained; Unit* to; SpellInfo const* s; SpellInfo const* GetSpellInfo() const { return s; } uint32 GetHeal() const { return n; } uint32 GetEffectiveHeal() const { return gained; } Unit* GetTarget() const { return to; } };
struct ProcEventInfo {
    Unit *actor, *action, *other; uint32 flags, types; SpellInfo const* spell; DamageInfo* harm; HealInfo* heal;
    Unit* GetActor() { return actor; } Unit* GetActionTarget() const { return action; } Unit* GetProcTarget() const { return other; } uint32 GetTypeMask() const { return flags; } uint32 GetSpellTypeMask() const { return types; } SpellInfo const* GetSpellInfo() const { return spell; }
    SpellSchoolMask GetSchoolMask() const { return spell ? spell->GetSchoolMask() : SPELL_SCHOOL_MASK_NORMAL; } DamageInfo* GetDamageInfo() const { return harm; } HealInfo* GetHealInfo() const { return heal; }
};
enum AuraEffectHandleModes { AURA_EFFECT_HANDLE_REAL = 1, AURA_EFFECT_HANDLE_REAPPLY = 8 };
struct AuraScript {
    struct Hook { std::function<void(AuraEffect const*, ProcEventInfo&)> f; uint8 i; AuraType t; }; struct Nothing { template <class T> void operator+=(T const&) {} };
    std::vector<std::function<bool(ProcEventInfo&)>> DoCheckProc; std::vector<Hook> OnEffectProc; Nothing AfterEffectRemove, AfterEffectApply, OnEffectRemove; bool stopped = false; Unit *bearer = nullptr; SpellInfo const* s = nullptr; int32 stacks = 1;
    void PreventDefaultAction() { stopped = true; } Unit* GetTarget() const { return bearer; } Unit* GetCaster() const { return bearer; } Unit* GetUnitOwner() const { return bearer; } SpellInfo const* GetSpellInfo() const { return s; } uint32 GetId() const { return s->Id; } int32 GetStackAmount() const { return stacks; } void Remove() { say("-" + std::to_string(s->Id)); }
    virtual bool Validate(SpellInfo const*) { return true; } virtual void Register() = 0; template <class T> static bool ValidateSpellInfo(std::initializer_list<T>) { return true; } virtual ~AuraScript() {}
};
template <class T, class F> static void operator+=(std::vector<T>& v, F f) { v.push_back(f); }
}
namespace Acore { namespace Containers { template <class C> static auto const& SelectRandomContainerElement(C const& c) { return c[urand(0, uint32(c.size()) - 1)]; } } }
namespace gear {
#define PrepareAuraScript(X) typedef X Self
#define AuraCheckProcFn(F) [this](ProcEventInfo& e) { return this->F(e); }
#define AuraEffectProcFn(F, I, T) Hook{[this](AuraEffect const* a, ProcEventInfo& e) { this->F(a, e); }, I, T}
#define AuraEffectRemoveFn(...) 0
#define AuraEffectApplyFn(...) 0
struct { SpellInfo const* GetSpellInfo(uint32 id) const { return manager.GetSpellInfo(id); } SpellInfo const* AssertSpellInfo(uint32 id) const { return manager.GetSpellInfo(id); } } static const spells, *sSpellMgr = &spells; struct { bool GetBroadcastText(uint32) const { return true; } } static const texts, *sObjectMgr = &texts;
typedef std::function<AuraScript*()> Make; static std::map<std::string, Make> const& scripts();
#include "gear_picked.inc"

using procs::pick; using procs::one;
static void dress(Unit& u, char name, bool player, uint32 level) {
    static uint32 const classes[] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 11}, kinds[] = {37886, 36853, 299, 721, 3300, 15467, 11583, 1412}, forms[] = {0, 1, 2, 5, 8, 31};
    u.name = name; u.player = player; u.level = level; u.cls = one(classes); u.entry = one(kinds); u.most = 1000 + pick(20000); u.health = pick(4) ? 1 + pick(u.most) : u.most; u.baseMana = 100 + pick(4000); u.baseHealth = 100 + pick(4000); u.maxPower = 5000;
    u.uses = u.cls == 1 ? 1 : u.cls == 4 ? 3 : u.cls == 6 ? 6 : 0; if (player && u.cls == 11) { u.form = one(forms); u.uses = u.form == 1 ? 3 : u.form == 5 || u.form == 8 ? 1 : 0; }
    for (auto& s : u.stats) s = 20 + pick(900); u.grouped = player && pick(2); u.resting = player && pick(2); u.off = player && pick(2);
}
static void run(std::string const& names, int moments) {
    auto rules = procs::begin(); std::map<std::string, std::vector<uint32>> ids; std::ifstream in(names); std::string line; while (std::getline(in, line)) { auto f = cut(line, '\t'); if (f.size() == 2) ids[f[1]].push_back(uint32(abs(atoi(f[0].c_str())))); }
    static uint32 const wanted[] = {45284, 70691, 55078, 25912, 48078, 57759, 59879, 48156, 25898, 16359, 16390, 16350, 48782, 48063}, stacks[] = {37658, 54842, 67713, 67759, 71432};
    // What each glyph waits for, which its row lets through with much else.
    static std::map<uint32, uint32> const inked = {{54821, 48574}, {54832, 29166}, {54754, 48441}, {54845, 48465}, {54815, 48572}, {54937, 48782}, {55680, 48072}, {55677, 988}, {55440, 49273}, {63310, 61290}, {56218, 47813}, {63320, 57946}, {58642, 55271}, {57870, 48990}, {63057, 22812}, {58375, 47488}, {54939, 48788}};
    for (auto& [name, make] : scripts()) for (uint32 id : ids[name]) for (int n = 0, tried = 0; n < moments && tried < moments * 200; ++tried) {
        leastRoll = false; auto s = manager.GetSpellInfo(id); auto e = rules.find(id); if (!s || e == rules.end()) { fprintf(stderr, "%s has no rule for %u\n", name.c_str(), id); break; }
        procs::Drawn d; procs::draw(e->second, d); if (d.by.s && !pick(8)) if (auto w = manager.GetSpellInfo(one(wanted))) d.by.s = w; if (auto k = inked.find(id); d.by.s && k != inked.end() && pick(2)) d.by.s = manager.GetSpellInfo(k->second); if (!procs::rules.CanSpellTriggerProcOnEvent(e->second, d.i)) continue;
        Unit a, b, p; bool taken = d.i.flags & 0x1AAAA8, self = !taken && !pick(4); dress(a, 'A', true, d.from.level); dress(b, 'B', pick(2), 1 + pick(83)); p.name = 'P'; if (pick(2)) a.pet = &p;
        if (!b.player) { auto k = b.entry; b.cls = 1; b.uses = 0; b.critter = k == 721 || k == 1412 || k == 3300; b.summoned = !b.critter && k != 37886 && k != 36853 && pick(3) == 0; }
        a.armored = pick(2); a.chaos = !pick(4); Unit* o = self ? &a : &b; all[0] = &a; all[1] = &b; all[2] = &p;
        int32 heaped = pick(3) ? 0 : 1 + int32(pick(9)), had = pick(2) ? 0 : 1000 + int32(pick(18000)), mine = 1 + int32(pick(5)); Aura burn{flameShock, 1, int32(1000 + pick(17000)), 18000}; if (id == 54815) { burn.id = 49800; burn.most = 12000 + 2000 * int32(pick(9)); burn.left = 1000 + int32(pick(11000)); }
        if (heaped) { for (uint32 k : stacks) a.held[k] = {k, std::min(heaped, 9)}; a.held[71905] = {71905, heaped}; } if (had) o->held[64413] = {64413, 1, 8000, 8000, had}; Unit* struck = taken ? &a : o; bool lit = pick(2); if (lit) struck->burning = &burn;
        uint32 worth = d.i.types != 4 && pick(6) ? 1 + pick(6000) : 0, gained = pick(4) ? pick(worth + 1) : 0; DamageInfo harm{worth}; HealInfo heal{worth, gained, struck, d.i.GetSpellInfo()};
        ProcEventInfo i{taken ? o : &a, struck, o, d.i.flags, d.i.types, d.i.GetSpellInfo(), d.i.harm ? &harm : nullptr, d.i.heal ? &heal : nullptr};
        std::unique_ptr<AuraScript> x(make()); x->Register(); x->bearer = &a; x->s = s; x->stacks = mine; int32 amounts[3]; leastRoll = true; for (int k = 0; k < 3; ++k) amounts[k] = s->Effects[k].CalcValue(&a); leastRoll = false;
        a.held[id] = {id, mine}; int32 left = burn.left, burnt = burn.most; dice >>= 1; uint64 seed = dice; said.clear(); bool well = true; for (auto& c : x->DoCheckProc) well = well && c(i); bool any = false;
        if (well) for (int k = 0; k < 3; ++k) { if (!s->Effects[k].IsEffect()) continue; AuraEffect f{s, uint8(k), amounts[k], nullptr}; for (auto& h : x->OnEffectProc) if (h.i == k && (h.t == s->Effects[k].ApplyAuraName || h.t == SPELL_AURA_ANY)) { h.f(&f, i); any = true; } }
        if (well && (!any || !x->stopped)) { if (said.empty() && !(any && s->Effects[0].ApplyAuraName == SPELL_AURA_ADD_PCT_MODIFIER)) said = "default"; for (auto& f : s->Effects) if (f.TriggerSpell && (f.ApplyAuraName == SPELL_AURA_PROC_TRIGGER_SPELL || f.ApplyAuraName == SPELL_AURA_DUMMY)) say(std::to_string(f.TriggerSpell)); }
        std::string answer = !well ? "no" : said; ++n;
        printf("%u %lu %u %u %u %u %u %u|", id, (unsigned long)seed, i.flags, i.types, i.spell ? i.spell->Id : 0, i.harm || i.heal ? worth : 0, i.heal ? gained : 0, self);
        for (Unit* u : {&a, &b}) printf("%u %u %u %u %u %u %u %u %u %u %u %u %u %u %u %u %u %u %u|", u->player, u->cls, u->entry, u->level, u->health, u->most, u->baseMana, u->uses, u->form, uint32(u->stats[0]), uint32(u->stats[1]), uint32(u->stats[2]), uint32(u->stats[3]), uint32(u->stats[4]), u->grouped, u->resting, u->off, u->summoned, u->baseHealth);
        printf("%u %u %u %d %d %d %d %d %d %d %d|%s\n", a.pet ? 1 : 0, a.armored, a.chaos, heaped, had, mine, lit ? left : 0, amounts[0], amounts[1], amounts[2], burnt, answer.c_str());
    }
}
}

int main(int, char** argv) {
    dbcDir = argv[1]; sqlDir = argv[2]; loadStores();
    manager.LoadSpellCooldownOverrides(); manager.LoadSpellInfoCorrections(); manager.LoadSpellRanks(); manager.LoadSpellSpecificAndAuraState(); manager.LoadSkillLineAbilityMap(); manager.LoadSpellInfoCustomAttributes(); manager.LoadSpellGroups(); manager.LoadSpellBonuses(); manager.LoadSpellGroupStackRules();
    gear::run(sqlDir + "/spell_script_names.tsv", atoi(argv[3]));
}
