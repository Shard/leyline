// What immunities keep off and take off, by AzerothCore's own rules: `tools/oracle` picks the immunities of a
// spell out of SpellInfo.cpp, what a unit and a creature make of them out of Unit.cpp and Creature.cpp, and what
// happens as such an aura comes out of SpellAuraEffects.cpp, all as they stand.
//
//   oracle-wards DBC CONTENT COUNT > ANSWERS
//
// Each line is one who bears auras, some of them immunities, and a spell, and then what it is immune to of that:
// the spell, the spell once more in parts, its effects, its damage, its ticks, a blow of so many schools; or, for
// `S`, which auras go as an immunity comes; for `T`, whom a creature turns to, of foes under auras, near and far; for
// `F`, what a fall does to someone. `lab wards` holds its own against them.
#include <bitset>
#include <functional>
#define main spell_main
#include "spell.cpp"
#undef main
#undef LOG_ERROR
#define LOG_ERROR(...) ((void)0)
#include "wards_global.inc"

namespace wards {
struct ObjectGuid { enum { Empty }; uint64 v = 0; ObjectGuid(uint64 x = 0) : v(x) {} explicit operator bool() const { return v; } bool operator==(ObjectGuid const& o) const { return v == o.v; } };
#define Unit WardUnit
#define Player WardPlayer
#define AuraEffect WardEffect
#define Aura WardAura
class Unit; class Player; struct Aura; struct AuraEffect; struct AuraApplication; static void handle(AuraEffect&, AuraApplication&, bool);
struct Spell { Unit* c; SpellInfo const* s; Unit* GetCaster() const { return c; } SpellSchoolMask GetSpellSchoolMask() const { return s->GetSchoolMask(); } };
// The same immunities, handed to the units of this file.
struct WardSpell : SpellInfo { void ApplyAllSpellImmunitiesTo(Unit*, SpellEffectInfo const*, bool) const; };
struct ThreatMgr { void EvaluateSuppressed() {} };
struct Battleground { void EventPlayerDroppedFlag(Player*) {} }; struct { void HandleDropFlag(Player*, uint32) {} } static outdoors, *sOutdoorPvPMgr = &outdoors;
struct CreatureTemplate { uint32 type = 0; };
struct AuraEffect {
    WardSpell const* m_spellInfo; uint8 m_effIndex; Aura* base; Aura* GetBase() const { return base; } SpellInfo const* GetSpellInfo() const { return m_spellInfo; } int32 GetMiscValue() const { return m_spellInfo->Effects[m_effIndex].MiscValue; }
    uint32 GetId() const { return m_spellInfo->Id; } AuraType GetAuraType() const { return AuraType(uint32(m_spellInfo->Effects[m_effIndex].ApplyAuraName)); }
#include "wards_handlers_decl.inc"
};
struct Aura { SpellInfo const* s; Unit* by; bool good; AuraApplication* on = nullptr; AuraEffect e[3]; SpellInfo const* GetSpellInfo() const { return s; } uint32 GetId() const { return s->Id; } Unit* GetCaster() const { return by; } ObjectGuid GetCasterGUID() const { return {}; } AuraApplication* GetApplicationOfTarget(ObjectGuid) { return on; } };
struct AuraApplication { Aura* a; Unit* t; Aura* GetBase() const { return a; } Unit* GetTarget() const { return t; } bool IsPositive() const { return a->good; } uint32 GetRemoveMode() const { return 0; } };
class Unit {
public:
    float x = 0, y = 0, z = 0, reach = 1.5f; uint32 health = 0; uint32 school = 1; float GetPositionX() const { return x; } float GetPositionY() const { return y; } float GetPositionZ() const { return z; } float GetCombatReach() const { return reach; }
    float GetLeewayBonusRange(Unit const*) const { return 0; } bool IsInMap(Unit const*) const { return true; } bool InSamePhase(Unit const*) const { return true; } float GetMeleeRange(Unit const*) const; bool IsWithinMeleeRange(Unit const*, float = 0.0f) const;
    bool HasAuraType(AuraType t) const { return !m_modAuras[t].empty(); } bool HasBreakableByDamageAuraType(AuraType, uint32 = 0) const; SpellSchoolMask GetMeleeDamageSchoolMask() const { return SpellSchoolMask(school); }
    int32 GetTotalAuraModifier(AuraType t) const { int32 n = 0; for (auto* e : m_modAuras[t]) n += e->m_spellInfo->Effects[e->m_effIndex].CalcValue(); return n; } bool HasAura(uint32 id) const { return m_appliedAuras.count(id); } bool HasHoverAura() const { return HasAuraType(SPELL_AURA_HOVER); } bool HasFeatherFallAura() const { return HasAuraType(SPELL_AURA_FEATHER_FALL); } bool HasFlyAura() const { return HasAuraType(SPELL_AURA_FLY); }
    typedef std::list<AuraEffect*> AuraEffectList; typedef std::multimap<uint32, AuraApplication*> AuraApplicationMap;
    bool player = true, friendly = false; int unmoved = 0; AuraApplicationMap m_appliedAuras; AuraEffectList m_modAuras[TOTAL_AURAS]; uint32 m_removedAurasCount = 0; ThreatMgr threat; std::vector<std::string> gone;
    typedef std::unordered_multimap<uint32, uint32> SpellImmuneContainer; SpellImmuneContainer m_spellImmune[MAX_SPELL_IMMUNITY];
    Player* ToPlayer() { return player ? reinterpret_cast<Player*>(this) : nullptr; } ObjectGuid GetGUID() const { return {}; } ObjectGuid GetOwnerGUID() const { return {}; } ThreatMgr& GetThreatMgr() { return threat; }
    bool HasSpiritOfRedemptionAura() const { return !m_modAuras[SPELL_AURA_SPIRIT_OF_REDEMPTION].empty(); } bool HasSpell(uint32) const { return false; }
    bool IsFriendlyTo(Unit const*) const { return friendly; } void AddUnitState(uint32) {} void ClearUnitState(uint32) {} AuraApplicationMap& GetAppliedAuras() { return m_appliedAuras; }
    AuraEffectList const& GetAuraEffectsByType(AuraType t) const { return m_modAuras[t]; }
    void RemoveAura(AuraApplicationMap::iterator& i, AuraRemoveMode = AURA_REMOVE_BY_DEFAULT) { auto* a = i->second; i = m_appliedAuras.erase(i); drop(a); }
    void RemoveAura(AuraApplication* a) { for (auto i = m_appliedAuras.begin(); i != m_appliedAuras.end(); ++i) if (i->second == a) { m_appliedAuras.erase(i); drop(a); return; } }
    void drop(AuraApplication* a) { gone.push_back(std::to_string(a->a->s->Id)); ++m_removedAurasCount; for (auto& e : a->a->e) if (e.m_spellInfo) m_modAuras[e.GetAuraType()].remove(&e); for (auto& e : a->a->e) if (e.m_spellInfo) { handle(e, *a, false); } }
    void RemoveAurasWithInterruptFlags(uint32 f) { for (auto i = m_appliedAuras.begin(); i != m_appliedAuras.end();) if (i->second->a->s->AuraInterruptFlags & f) RemoveAura(i); else ++i; }
    void RemoveAppliedAuras(std::function<bool(AuraApplication const*)> const& check); void RemoveAurasWithMechanic(uint64, AuraRemoveMode = AURA_REMOVE_BY_DEFAULT, uint32 = 0); void RemoveAurasByType(AuraType, ObjectGuid = {}, Aura* = nullptr, bool = true, bool = true);
    static bool IsImmuneMaskFully(SpellSchoolMask immuneMask, SpellSchoolMask schoolMask) { return (immuneMask & schoolMask) == schoolMask; }
    bool HasSchoolImmunityForMask(SpellSchoolMask, Unit const*, SpellInfo const*) const; bool IgnoresSchoolImmunityFromFriendlyCaster(Unit const*, uint32, SpellInfo const*) const; bool IsImmunedToDamage(SpellSchoolMask) const; bool IsImmunedToDamage(Unit const*, SpellInfo const*) const;
    bool IsImmunedToAuraPeriodicTick(Unit const*, SpellInfo const*) const; bool IsImmunedToSpell(SpellInfo const*, uint32, Unit const* = nullptr); bool IsImmunedToSpell(SpellInfo const*, Unit const*); bool IsImmunedToSpell(SpellInfo const*, Unit const*, SpellSchoolMask); virtual bool IsImmunedToSpell(SpellInfo const*, Spell const*);
    virtual bool IsImmunedToSpellEffect(SpellInfo const*, uint32, Unit const* = nullptr) const; bool IsImmunedToSchool(SpellSchoolMask) const; bool IsImmunedToDamageOrSchool(SpellSchoolMask) const; void ApplySpellImmune(uint32, uint32, uint32, bool, SpellImmuneBlockType = SPELL_BLOCK_TYPE_ALL); bool CanRestoreMana(SpellInfo const*) const;
};
struct FallPosition { float z; float GetPositionZ() const { return z; } }; struct MovementInfo { FallPosition pos; uint32 fallTime = 0; }; struct { float getRate(int) const { return 1; } } static rates; auto* sWorld = &rates;
#undef LOG_DEBUG
#define LOG_DEBUG(...) ((void)0)
enum { RATE_DAMAGE_FALL, CHEAT_GOD, DAMAGE_FALL, ACHIEVEMENT_CRITERIA_TYPE_FALL_WITHOUT_DYING };
class Player : public Unit { public: float m_lastFallZ = 0; uint32 most = 0, hurt = 0; bool isDead() const { return false; } bool IsAlive() const { return true; } bool IsGameMaster() const { return false; } bool GetCommandStatus(int) const { return false; } uint32 GetHealth() const { return most; } uint32 GetMaxHealth() const { return most; }
    uint32 EnvironmentalDamage(int, uint32 n) { hurt = n; return n; } void UpdateAchievementCriteria(int, uint32) {} void HandleFall(MovementInfo const&); bool InBattleground() const { return false; } Battleground* GetBattleground() const { return nullptr; } };
class Creature : public Unit { public: int32 _creatureImmunitiesId = 0; void LoadTemplateImmunities(int32); uint64 template_mechanics = 0; CreatureTemplate kind; CreatureTemplate const* GetCreatureTemplate() const { return &kind; } bool HasMechanicTemplateImmunity(uint64 m) const { return template_mechanics & m; }
    using Unit::IsImmunedToSpell; bool IsImmunedToSpell(SpellInfo const*, Spell const*) override; bool IsImmunedToSpellEffect(SpellInfo const*, uint32, Unit const* = nullptr) const override; };
#include "wards_picked.inc"
// The table of what creatures are immune to, read and put on them by AzerothCore's own functions.
namespace Acore { static std::vector<std::string_view> Tokenize(std::string_view s, char by, bool) { std::vector<std::string_view> v; while (!s.empty()) { auto n = s.find(by); if (n) v.push_back(s.substr(0, n)); if (n == s.npos) break; s.remove_prefix(n + 1); } return v; } template <class T> std::optional<T> StringTo(std::string_view s) { if (s.empty() || s.find_first_not_of("0123456789") != s.npos) return {}; return T(strtoul(std::string(s).c_str(), nullptr, 10)); } }
#include "wards_table.inc"
#include "wards_fall.inc"
// Threat as a creature weighs it. Who is offline and who taunts are left out: the world sees to both before.
struct ThreatReference {
    enum OnlineState { ONLINE_STATE_ONLINE = 2, ONLINE_STATE_SUPPRESSED = 1, ONLINE_STATE_OFFLINE = 0 }; Unit const* _owner; Unit const* _victim; float threat; int _online = 0; uint32 _taunted = 1; int number = 0;
    bool IsTaunting() const { return _taunted >= 2; } bool IsAvailable() const { return _online > 0; } bool IsOffline() const { return !_online; } void UpdateOffline() {} float GetThreat() const { return threat; } bool ShouldBeSuppressed() const;
};
struct ThreatManager {
    struct Sorted { std::vector<ThreatReference const*> all; bool empty() const { return all.empty(); } ThreatReference const* top() const { return all[0]; } auto ordered_begin() const { return all.begin(); } auto ordered_end() const { return all.end(); } } list; Sorted* _sortedThreatList = &list;
    std::map<int, ThreatReference*> _myThreatListEntries; ThreatReference const* _fixateRef = nullptr; ThreatReference const* _currentVictimRef = nullptr; Unit const* _owner = nullptr;
    static bool CompareReferencesLT(ThreatReference const* a, ThreatReference const* b, float aWeight); ThreatReference const* ReselectVictim();
};
#include "wards_threat.inc"

static uint32 pick(uint32 n) { return uint32(nextDie() % n); }
struct Worn { std::vector<std::unique_ptr<Aura>> all; std::vector<std::unique_ptr<AuraApplication>> on; };
static void wear(Unit& u, Worn& w, SpellInfo const* s, Unit* by, bool good) {
    w.all.push_back(std::make_unique<Aura>()); Aura* a = w.all.back().get(); w.on.push_back(std::make_unique<AuraApplication>(AuraApplication{a, &u})); a->s = s; a->by = by; a->good = good; a->on = w.on.back().get(); u.m_appliedAuras.emplace(s->Id, a->on);
    for (uint8 i = 0; i < 3; ++i) { a->e[i] = {nullptr, i, a}; if (!s->Effects[i].IsAura()) continue; a->e[i].m_spellInfo = static_cast<WardSpell const*>(s); u.m_modAuras[a->e[i].GetAuraType()].push_back(&a->e[i]); }
    for (uint8 i = 0; i < 3; ++i) if (a->e[i].m_spellInfo) handle(a->e[i], *a->on, true);
}
static void run(int count) {
    std::vector<SpellInfo const*> any, warding, held; std::set<uint32> const kinds = {37, 38, 39, 40, 41, 77, 147, 267};
    for (auto s : manager.mSpellInfoMap) if (s) {
        s->_LoadImmunityInfo(); any.push_back(s); bool is = false, aura = false; for (auto& e : s->Effects) { if (e.IsAura()) aura = true; if (e.IsEffect() && kinds.count(uint32(e.ApplyAuraName))) is = true; }
        if (is) warding.push_back(s); if (s->GetAllEffectsMechanicMask() || s->Dispel || aura && !s->IsPositive()) held.push_back(s);
    }
    dice = 20261229; leastRoll = false; rows.LoadCreatureImmunities(); std::vector<std::pair<uint32, int32>> born; { auto q = WorldDatabase.Query("SELECT entry, CreatureImmunitiesId FROM creature_template"); do { auto f = q->Fetch(); if (int32 id = f[1].Get<int32>()) born.push_back({f[0].Get<uint32>(), id}); } while (q->NextRow()); }
    for (int n = 0; n < count; ++n) {
        Player p; Creature c; Player from; bool beast = !pick(3); Unit& u = beast ? static_cast<Unit&>(c) : p; u.player = !beast; Worn w; uint32 side = pick(3); bool kin = side < 2; Unit* by = side ? &from : &u; from.friendly = kin; u.friendly = kin;
        uint32 school = 0, entry = 0;
        if (beast && pick(2)) { auto& b = born[pick(uint32(born.size()))]; entry = b.first; c.LoadTemplateImmunities(b.second); if (auto* r = rows.GetCreatureImmunities(b.second)) c.template_mechanics = r->Mechanic.to_ullong(); } else if (beast) { if (pick(2)) c.template_mechanics = nextDie() & nextDie() & 0x1FFFFFFFFEull; if (!pick(3)) c.kind.type = CREATURE_TYPE_MECHANICAL; if (!pick(3)) school = nextDie() & nextDie() & 127; for (int i = 0; i < 7; ++i) if (school >> i & 1) c.ApplySpellImmune(0xFFFFFFFFu, IMMUNITY_SCHOOL, 1u << i, true); for (int i = 1; i < 37; ++i) if (c.template_mechanics >> i & 1) c.ApplySpellImmune(0xFFFFFFFFu, IMMUNITY_MECHANIC, i, true); }
        auto one = [&](std::vector<SpellInfo const*>& of) { return of[pick(uint32(of.size()))]; };
        if (n % 4) {
            std::string worn; for (uint32 k = 1 + pick(3); k; --k) { auto s = one(warding); wear(u, w, s, &u, true); worn += (worn.empty() ? "" : ",") + std::to_string(s->Id); } if (!pick(40)) { wear(u, w, manager.GetSpellInfo(27827), &u, true); worn += ",27827"; }
            // What one comes under may have taken something off again.
            std::string still; for (auto& [id, a] : u.m_appliedAuras) still += (still.empty() ? "" : ",") + std::to_string(id);
            auto s = pick(3) ? one(held) : pick(3) ? one(any) : one(warding); Spell x{by, s}; uint32 blow = pick(4) ? 1u << pick(7) : 1 + pick(127);
            printf("I %u %u %d %lu %u %d %u %u %s|", s->Id, side, beast, (unsigned long)c.template_mechanics, school, c.kind.type == CREATURE_TYPE_MECHANICAL, blow, entry, still.c_str());
            printf("%d %d %d%d%d %d %d %d\n", u.IsImmunedToSpell(s, &x), u.IsImmunedToSpell(s, &x) || u.IsImmunedToSpell(s, 7u, by), s->Effects[0].IsEffect() && u.IsImmunedToSpellEffect(s, 0, by), s->Effects[1].IsEffect() && u.IsImmunedToSpellEffect(s, 1, by), s->Effects[2].IsEffect() && u.IsImmunedToSpellEffect(s, 2, by), u.IsImmunedToDamage(by, s), u.IsImmunedToAuraPeriodicTick(by, s), u.IsImmunedToDamageOrSchool(SpellSchoolMask(blow)));
        } else {
            std::string worn; for (uint32 k = 2 + pick(6); k; --k) { auto s = one(held); if (u.m_appliedAuras.count(s->Id)) continue; bool good = s->IsPositive(); w.all.reserve(8); wear(u, w, s, &u, good); worn += (worn.empty() ? "" : ",") + std::to_string(s->Id) + (good ? "+" : "-"); }
            worn.clear(); for (auto& [id, a] : u.m_appliedAuras) worn += (worn.empty() ? "" : ",") + std::to_string(id) + (a->a->good ? "+" : "-");
            u.gone.clear(); SpellInfo const* s; do s = one(warding); while (!s->HasAttribute(SPELL_ATTR1_IMMUNITY_PURGES_EFFECT) && pick(20) || u.m_appliedAuras.count(s->Id)); wear(u, w, s, &u, s->IsPositive());
            std::sort(u.gone.begin(), u.gone.end(), [](auto& a, auto& b) { return atoi(a.c_str()) < atoi(b.c_str()); }); std::string left; for (auto& g : u.gone) left += (left.empty() ? "" : ",") + g; printf("S %u %d %s|%s\n", s->Id, beast, worn.c_str(), left.c_str());
        }
    }
}
// Whom a creature turns to, and what falls do.
static void turn(int count) {
    std::vector<uint32> const odd = {118, 1776, 408, 642, 10278, 498, 853, 6770, 30651, 39544, 62732, 2094, 31224, 45438, 5782, 27795, 19263, 48066, 3355, 6358, 33786}, falls = {1860, 18443, 20719, 23409, 24350, 32474, 42787, 58681, 66251, 68298, 68721, 498, 642, 10278, 43621, 130, 1706, 31224, 1022};
    for (int n = 0; n < count; ++n) {
        Player p; Worn w; std::string worn; for (uint32 k = pick(3); k; --k) { auto s = manager.GetSpellInfo(falls[pick(uint32(falls.size()))]); if (!s || p.m_appliedAuras.count(s->Id)) continue; wear(p, w, s, &p, true); }
        for (auto& [id, a] : p.m_appliedAuras) worn += (worn.empty() ? "" : ",") + std::to_string(id);
        p.most = 100 + pick(40000); p.m_lastFallZ = pick(90000) / 1000.0f; p.HandleFall({{0.0f}, 0}); printf("F %u %u %s|%u\n", p.most, uint32(std::lround(p.m_lastFallZ * 1000)), worn.c_str(), p.hurt);
    }
    for (int n = 0; n < count; ++n) {
        Unit me; me.reach = 1.0f + pick(60) / 10.0f; me.school = pick(3) ? 1u : 1u << pick(7); uint32 foes = 1 + pick(6); int now = int(pick(foes + 1)) - 1; std::vector<std::unique_ptr<Player>> all; std::vector<Worn> w(foes); std::vector<ThreatReference> refs(foes); ThreatManager m; m._owner = &me; std::string told;
        uint32 base = 100 + pick(5000);
        for (uint32 i = 0; i < foes; ++i) {
            all.push_back(std::make_unique<Player>()); Player& v = *all.back(); v.x = pick(160) / 10.0f; v.y = pick(40) / 10.0f; v.z = pick(20) / 10.0f; bool let = false;
            if (!pick(3)) { auto s = manager.GetSpellInfo(odd[pick(uint32(odd.size()))]); if (s) { wear(v, w[i], s, &me, s->IsPositive()); } }
            std::string worn; for (auto& [id, a] : v.m_appliedAuras) worn += std::to_string(id); let = v.HasAuraType(SPELL_AURA_MOD_DETAUNT);
            ThreatReference& r = refs[i]; r._owner = &me; r._victim = &v; r.threat = float(base * (70 + pick(75)) + pick(1000)) / 64.0f; r._taunted = let ? 0 : 1; r._online = r.ShouldBeSuppressed() ? 1 : 2; r.number = int(i); m._myThreatListEntries[int(i)] = &r; m.list.all.push_back(&r); if (int(i) == now) m._currentVictimRef = &r;
            char t[200]; snprintf(t, sizeof t, ";%.6f,%.1f,%.1f,%.1f,%s", r.threat, v.x, v.y, v.z, worn.c_str()); told += t;
        }
        std::stable_sort(m.list.all.begin(), m.list.all.end(), [](auto* a, auto* b) { return ThreatManager::CompareReferencesLT(b, a, 1.0f); });
        printf("T %u %.1f %d%s|%d\n", me.school, me.reach, now, told.c_str(), m.ReselectVictim()->number);
    }
}
}

int main(int, char** argv) {
    dbcDir = argv[1]; sqlDir = argv[2]; loadStores();
    manager.LoadSpellCooldownOverrides(); manager.LoadSpellInfoCorrections(); manager.LoadSpellRanks(); manager.LoadSpellSpecificAndAuraState(); manager.LoadSkillLineAbilityMap(); manager.LoadSpellInfoCustomAttributes(); manager.LoadSpellGroups(); manager.LoadSpellGroupStackRules();
    wards::run(atoi(argv[3])); wards::turn(atoi(argv[3]) / 4);
}
