// AzerothCore's own spell rules over the client's tables and its exported SQL. `tools/oracle` picks
// the functions out of SpellInfo.cpp, SpellInfoCorrections.cpp, SpellMgr.cpp and Unit.cpp as they
// stand; this file holds only what they lean on: tables, a query over the exported files, dice that
// `src/game/` rolls the same way, and units that are nothing but the numbers asked of them.
//
//   oracle-spell fixes DBC CONTENT   what SpellInfoCorrections.cpp changes, as spell, column, value
//   oracle-spell spells DBC CONTENT  everything it works out about each spell, one line each
//   oracle-spell where DBC CONTENT   where each may be used, see where.inc
//   oracle-spell rules DBC CONTENT   costs, times, values and rolls, one line for each spell and caster
#include "Define.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <initializer_list>
#include <iterator>
#include <list>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#define ASSERT(...) ((void)0)
#define ASSERT_NOTNULL(x) (x)
#define ABORT(...) abort()
#define LOG_ERROR(...) ((void)0)
#define LOG_WARN(...) ((void)0)
#define LOG_INFO(...) ((void)0)
#define LOG_DEBUG(...) ((void)0)
#define AC_GAME_API
namespace boost::container { template <class T> using flat_set = std::set<T>; }
template <class T> using Optional = std::optional<T>;
#include "Util.h"
#include "SharedDefines.h"
#include "DBCStructure.h"
#include "DBCfmt.h"
#include "SpellAuraDefines.h"
#include "SpellDefines.h"
#include "UnitDefines.h"
#include "spell_enums.inc"

class Unit; class Player; class Spell; class Item; class WorldObject; class AuraEffect; class Aura; struct SpellModifier; struct Condition; struct SpellChainNode;
class SpellInfo;

// The dice of engine.Rng, and a mode where every roll is its least.
static bool leastRoll = true;
static uint64 dice = 0;
static uint64 nextDie() { dice += 0x9E3779B97F4A7C15ull; uint64 z = dice; z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull; z = (z ^ (z >> 27)) * 0x94D049BB133111EBull; return z ^ (z >> 31); }
// One roll for all that ask in ten thousand, to look for where the chances lie.
static int32 forced = -1;
static int32 irand(int32 a, int32 b) { if (forced >= 0 && b == 10000) return std::max(a, forced); return leastRoll ? a : a + int32(nextDie() % uint64(int64(b) - a + 1)); }
static uint32 urand(uint32 a, uint32 b) { if (forced >= 0 && b == 10000) return uint32(forced); if (a == b) return a; return leastRoll ? a : a + uint32(nextDie() % uint64(b - a + 1)); }
static double rand_norm() { return leastRoll ? 0.0 : double(nextDie() >> 40) / 16777216.0; }
static bool roll_chance_i(int c) { return c > irand(0, 99); }
static std::vector<float> rolled;
static bool roll_chance_f(float c) { rolled.push_back(c); if (rolled.size() > 4096) rolled.clear(); return c > float(rand_norm()) * 100.0f; }
constexpr auto IN_MILLISECONDS = 1000; constexpr float SPEED_CHARGE = 42.0f;
static uint32 getMSTime() { return 0; }
static uint32 GetMSTimeDiffToNow(uint32) { return 0; }

static std::string dbcDir, sqlDir;
static uint32 bits(float f) { uint32 u; memcpy(&u, &f, 4); return u; }

// A client table read by AzerothCore's own format string.
template <class T> struct Store {
    std::vector<T*> rows; std::vector<T*> all;
    static size_t size(char const* f) { size_t n = 0; for (; *f; ++f) n += *f == 's' ? 8 : *f == 'b' ? 1 : *f == 'x' || *f == 'X' || *f == 'd' ? 0 : 4; return n; }
    void put(uint32 id, T* t) { if (rows.size() <= id) rows.resize(id + 1); rows[id] = t; }
    void Load(char const* name, char const* fmt) {
        std::ifstream in(dbcDir + "/" + name, std::ios::binary); std::string s((std::istreambuf_iterator<char>(in)), {});
        if (s.size() < 20 || size(fmt) != sizeof(T)) { fprintf(stderr, "cannot read %s (%zu, %zu)\n", name, size(fmt), sizeof(T)); exit(1); }
        uint32 h[5]; memcpy(h, s.data(), 20);
        // The client's `gt` files hold one column; AzerothCore has the row numbers in its own database.
        if (*fmt == 'd' && h[2] + 1 == strlen(fmt)) ++fmt;
        for (uint32 r = 0; r < h[1]; ++r) {
            char const* p = s.data() + 20 + size_t(r) * h[3]; char* o = new char[sizeof(T)]; char* w = o; uint32 id = r;
            for (char const* f = fmt; *f; ++f) switch (*f) {
                case 'X': p += 1; break; case 'd': memcpy(&id, p, 4); [[fallthrough]]; case 'x': p += 4; break;
                case 'b': *w++ = *p++; break;
                case 's': { static char none[1]; char* n = none; memcpy(w, &n, 8); w += 8; p += 4; break; }
                case 'n': memcpy(&id, p, 4); [[fallthrough]];
                default: memcpy(w, p, 4); w += 4; p += 4;
            }
            put(id, reinterpret_cast<T*>(o));
        }
    }
    T const* LookupEntry(uint32 i) const { return i < rows.size() ? rows[i] : nullptr; }
    uint32 GetNumRows() const { return uint32(rows.size()); }
    auto begin() { all.clear(); for (auto r : rows) if (r) all.push_back(r); return all.begin(); }
    auto end() { return all.end(); }
};
static Store<SpellEntry> sSpellStore; static Store<SpellCastTimesEntry> sSpellCastTimesStore; static Store<SpellCategoryEntry> sSpellCategoryStore; static Store<SpellDurationEntry> sSpellDurationStore;
static Store<SpellRadiusEntry> sSpellRadiusStore; static Store<SpellRangeEntry> sSpellRangeStore; static Store<SpellShapeshiftFormEntry> sSpellShapeshiftFormStore; static Store<SpellVisualEntry> sSpellVisualStore;
static Store<SpellItemEnchantmentEntry> sSpellItemEnchantmentStore; static Store<TalentEntry> sTalentStore; static Store<SkillLineEntry> sSkillLineStore; static Store<SkillLineAbilityEntry> sSkillLineAbilityStore;
static Store<GtNPCManaCostScalerEntry> sGtNPCManaCostScalerStore;
static Store<AreaGroupEntry> sAreaGroupStore; static Store<AreaTableEntry> sAreaTableStore; static Store<MapEntry> sMapStore; static Store<WorldMapAreaEntry> sWorldMapAreaStore;

// Queries over the exported files: SELECT columns FROM table [ORDER BY ...].
struct Field { std::string v; template <class T> T Get() const { if constexpr (std::is_same_v<T, float>) return strtof(v.c_str(), nullptr); else if constexpr (std::is_same_v<T, std::string>) return v; else return T(strtoll(v.c_str(), nullptr, 10)); } };
static std::vector<std::string> cut(std::string const& s, char at) { std::vector<std::string> v; std::string x; std::istringstream in(s); while (std::getline(in, x, at)) v.push_back(x); return v; }
struct Result {
    std::vector<std::vector<Field>> rows; size_t at = 0;
    Field* Fetch() { return rows[at].data(); }
    bool NextRow() { return ++at < rows.size(); }
};
using QueryResult = std::shared_ptr<Result>;
struct {
    QueryResult Query(std::string q) {
        std::string t; for (char c : q) if (c != '`') t += c;
        size_t from = t.find(t.find(" FROM ") != std::string::npos ? " FROM " : " from "); std::string cols = t.substr(7, from - 7), rest = t.substr(from + 6);
        std::string table = rest.substr(0, rest.find(' ')); bool sorted = rest.find("ORDER BY") != std::string::npos;
        std::ifstream in(sqlDir + "/" + table + ".tsv"); std::string line; std::getline(in, line); auto names = cut(line, '\t');
        auto r = std::make_shared<Result>(); std::vector<size_t> pick;
        for (auto c : cut(cols, ',')) { c.erase(0, c.find_first_not_of(' ')); pick.push_back(std::find(names.begin(), names.end(), c) - names.begin()); }
        while (std::getline(in, line)) { auto f = cut(line, '\t'); std::vector<Field> row; for (auto p : pick) row.push_back({p < f.size() ? f[p] : ""}); r->rows.push_back(row); }
        if (sorted) std::stable_sort(r->rows.begin(), r->rows.end(), [](auto& a, auto& b) { return std::pair(a[0].template Get<uint32>(), a[2].template Get<uint32>()) < std::pair(b[0].template Get<uint32>(), b[2].template Get<uint32>()); });
        return r->rows.empty() ? nullptr : r;
    }
} static WorldDatabase;

#include "SpellInfo.h"
#include "spell_mgr_types.inc"

struct ScriptMgr { void OnLoadSpellCustomAttr(SpellInfo*) {} bool OnIsAffectedBySpellModCheck(...) { return true; } bool OnPlayerCanFlyInZone(...) { return true; } } static scripts, *sScriptMgr = &scripts;
struct SpellModifier { SpellModOp op; uint32 spellId; flag96 mask; };
class SpellMgr {
public:
    std::vector<SpellInfo*> mSpellInfoMap; SpellChainMap mSpellChains; SpellSpellGroupMap mSpellSpellGroup; SpellGroupSpellMap mSpellGroupSpell; SpellGroupStackMap mSpellGroupStack; SameEffectStackMap mSpellSameEffectStack;
    SkillLineAbilityMap mSkillLineAbilityMap; SpellBonusMap mSpellBonusMap; SpellCooldownOverrideMap mSpellCooldownOverrideMap; TalentAdditionalSet mTalentSpellAdditionalSet;
    SpellInfo const* GetSpellInfo(uint32 id) const { return id < mSpellInfoMap.size() ? mSpellInfoMap[id] : nullptr; }
    SpellInfo const* AssertSpellInfo(uint32 id) const { return GetSpellInfo(id); }
    SpellInfo* _GetSpellInfo(uint32 id) { return id < mSpellInfoMap.size() ? mSpellInfoMap[id] : nullptr; }
    uint32 GetSpellInfoStoreSize() const { return uint32(mSpellInfoMap.size()); }
    void UnloadSpellInfoChains() {}
    uint32 GetFirstSpellInChain(uint32 id) const { auto i = mSpellChains.find(id); return i == mSpellChains.end() ? id : i->second.first->Id; }
    SkillLineAbilityMapBounds GetSkillLineAbilityMapBounds(uint32 id) const { return mSkillLineAbilityMap.equal_range(id); }
    SpellSpellGroupMapBounds GetSpellSpellGroupMapBounds(uint32 id) const;
    SpellGroupSpellMapBounds GetSpellGroupSpellMapBounds(SpellGroup g) const { return mSpellGroupSpell.equal_range(g); }
    bool HasSpellCooldownOverride(uint32 id) const { return mSpellCooldownOverrideMap.count(id); }
    SpellCooldownOverride GetSpellCooldownOverride(uint32 id) const { return mSpellCooldownOverrideMap.at(id); }
    uint32 GetNextSpellInChain(uint32 id) const { auto i = mSpellChains.find(id); return i == mSpellChains.end() || !i->second.next ? 0 : i->second.next->Id; } bool IsSpellMemberOfSpellGroup(uint32, SpellGroup) const; void GetSetOfSpellsInSpellGroup(SpellGroup, std::set<uint32>&) const; void GetSetOfSpellsInSpellGroup(SpellGroup, std::set<uint32>&, std::set<SpellGroup>&) const;
    SpellGroupStackRule CheckSpellGroupStackRules(SpellInfo const*, SpellInfo const*) const; SpellBonusEntry const* GetSpellBonusData(uint32) const;
    void LoadSpellCooldownOverrides(); void LoadSpellInfoCorrections(); void LoadSpellTalentRanks(); void LoadSpellRanks(); void LoadSpellSpecificAndAuraState(); void LoadSkillLineAbilityMap(); void LoadSpellInfoCustomAttributes();
    void LoadSpellGroups(); void LoadSpellGroupStackRules(); void LoadSpellBonuses(); void LoadSpellAreas();
    SpellAreaMap mSpellAreaMap; SpellAreaForQuestMap mSpellAreaForQuestMap, mSpellAreaForQuestEndMap; SpellAreaForAuraMap mSpellAreaForAuraMap; SpellAreaForAreaMap mSpellAreaForAreaMap;
    SpellAreaMapBounds GetSpellAreaMapBounds(uint32) const; SpellAreaForAuraMapBounds GetSpellAreaForAuraMapBounds(uint32) const;
} static manager, *sSpellMgr = &manager;
static uint32 GetTalentSpellCost(uint32 id) { static std::set<uint32> t; if (t.empty()) for (auto e : sTalentStore) for (auto r : e->RankID) t.insert(r); return id && t.count(id); }
bool IsPrimaryProfessionSkill(uint32 skill);
static bool IsProfessionSkill(uint32 s) { return IsPrimaryProfessionSkill(s) || s == SKILL_FISHING || s == SKILL_COOKING || s == SKILL_FIRST_AID; }
static bool IsProfessionOrRidingSkill(uint32 s) { return IsProfessionSkill(s) || s == SKILL_RIDING; }
bool IsPartOfSkillLine(uint32, uint32);

// Units: the numbers the picked functions ask for. Every aura total is what `auras` says of its type.
struct CreatureTemplate { uint32 flags_extra = 0, expansion = 0; };
struct CreatureBaseStats { float BaseDamage[3]; };
struct { CreatureBaseStats s; CreatureBaseStats const* GetCreatureBaseStats(uint8 level, uint8) { for (auto& d : s.BaseDamage) d = 10.0f + level; return &s; } bool GetQuestTemplate(uint32 id) { static std::set<uint32> all; if (all.empty()) for (auto r = WorldDatabase.Query("SELECT ID FROM quest_template"); r;) { all.insert(r->Fetch()[0].Get<uint32>()); if (!r->NextRow()) break; } return all.count(id); } } static objects, *sObjectMgr = &objects;
struct { bool getBoolConfig(int) { return true; } int32 getRate(int r) { return r == 1 ? 7 : 11; } uint32 getIntConfig(int c) { return c == 101 ? 73822 : c == 102 ? 73828 : 1; } } static world, *sWorld = &world;
enum { CONFIG_ICC_BUFF_HORDE = 101, CONFIG_ICC_BUFF_ALLIANCE, CONFIG_WINTERGRASP_ENABLE, CONFIG_WINTERGRASP_ESSENCE_BOTH_FACTIONS };
enum { CONFIG_MISS_CHANCE_MULTIPLIER_ONLY_FOR_PLAYERS, RATE_MISS_CHANCE_MULTIPLIER_TARGET_PLAYER, RATE_MISS_CHANCE_MULTIPLIER_TARGET_CREATURE, CREATURE_FLAG_EXTRA_NO_DODGE = 0x800000, CREATURE_FLAG_EXTRA_NO_CRUSHING_BLOWS = 0x20, CREATURE_FLAG_EXTRA_NO_CRIT = 0x20000, CREATURE_FLAG_EXTRA_NO_PARRY = 4, CREATURE_FLAG_EXTRA_NO_BLOCK = 16, UNIT_MOD_CAST_SPEED = 0, UNIT_FIELD_POWER_COST_MODIFIER = 100, UNIT_FIELD_POWER_COST_MULTIPLIER = 200, WORLD_TRIGGER = 12999, CR_HIT_TAKEN_SPELL = 0, CR_ARMOR_PENETRATION = 1 };
struct AuraBase { bool IsUsingCharges() const { return false; } };
class AuraEffect { public: int32 GetAmount() const { return 0; } int32 GetMiscValue() const { return 0; } bool IsAffectedOnSpell(SpellInfo const*) const { return false; } uint32 GetId() const { return 0; } SpellInfo const* GetSpellInfo() const { return nullptr; } bool HasSpellClassMask() const { return false; } AuraBase* GetBase() const { return nullptr; } };
class Unit {
public:
    typedef std::list<AuraEffect*> AuraEffectList;
    bool player = true, stunned = false, front = true, casting = false, friendly = false; uint32 level = 1, armor = 0, resistance = 0, health = 1000, baseHealth = 500, baseMana = 400, power = 300, maxPower = 1000, combo = 0, skill = 5, speed = 2000, form = 0;
    float dodge = 5, parry = 5, block = 5, castSpeed = 1, spellHit = 0, meleeHit = 0; std::map<int, int> auras; CreatureTemplate kind;
    bool IsPlayer() const { return player; } bool IsCreature() const { return !player; } bool IsControlledByPlayer() const { return player; } bool IsVehicle() const { return false; } bool IsTotem() const { return false; } bool IsPet() const { return false; } bool IsTrigger() const { return false; }
    bool IsAlive() const { return true; } bool HasUnitState(uint32) const { return stunned; } bool HasInArc(float, Unit const*) const { return front; } bool HasIgnoreHitDirectionAura() const { return false; } bool CanInstantCast() const { return false; } bool HasAura(uint32) const { return false; }
    bool HasOffhandWeaponForAttack() const { return false; } bool IsNonMeleeSpellCast(bool, bool, bool) const { return casting; }
    Unit* ToCreature() { return this; } Unit const* ToCreature() const { return this; } Player* ToPlayer() { return reinterpret_cast<Player*>(this); } Player const* ToPlayer() const { return reinterpret_cast<Player const*>(this); }
    Unit* GetOwner() const { return nullptr; } Player* GetSpellModOwner() const { return nullptr; } CreatureTemplate const* GetCreatureTemplate() const { return &kind; } uint32 GetEntry() const { return 0; }
    uint8 GetLevel() const { return uint8(level); } uint8 getClass() const { return 1; } uint8 GetComboPoints() const { return uint8(combo); } int32 getLevelForTarget(Unit const*) const { return int32(level); } uint32 GetMaxSkillValueForLevel(Unit const* = nullptr) const { return level * 5; }
    uint32 GetWeaponSkillValue(int, Unit const* = nullptr) const { return skill; } uint32 GetHealth() const { return health; } uint32 GetCreateHealth() const { return baseHealth; } uint32 GetCreateMana() const { return baseMana; } uint32 GetPower(Powers) const { return power; } uint32 GetMaxPower(Powers) const { return maxPower; }
    uint32 GetAttackTime(int) const { return speed; } uint32 GetShapeshiftForm() const { return form; } int32 GetInt32Value(uint16) const { auto i = auras.find(-1); return i == auras.end() ? 0 : i->second; } float GetFloatValue(uint16 f) const { auto i = auras.find(-2); return f == UNIT_MOD_CAST_SPEED ? castSpeed : i == auras.end() ? 0.0f : i->second / 100.0f; }
    uint32 GetArmor() const { return armor; } uint32 GetResistance(SpellSchoolMask) const { return resistance; } float GetUnitDodgeChance() const { return dodge; } float GetUnitParryChance() const { return parry; } float GetUnitBlockChance() const { return block; } float GetUnitMissChance(int) const { return 5.0f; }
    int of(int t) const { auto i = auras.find(t); return i == auras.end() ? 0 : i->second; }
    template <class... A> int32 GetTotalAuraModifier(AuraType t, A...) const { return of(t); } template <class... A> float GetTotalAuraMultiplier(AuraType t, A...) const { return 1.0f + of(t) / 100.0f; } template <class... A> int32 GetTotalAuraModifierByMiscMask(AuraType t, A...) const { return of(t); }
    template <class... A> int32 GetTotalAuraModifierByMiscValue(AuraType t, A...) const { return of(t); } template <class... A> int32 GetMaxPositiveAuraModifierByMiscValue(AuraType t, A...) const { return std::max(of(t), 0); } template <class... A> int32 GetMaxNegativeAuraModifierByMiscValue(AuraType t, A...) const { return std::min(of(t), 0); }
    AuraEffectList const& GetAuraEffectsByType(AuraType) const { static AuraEffectList none; return none; }
    float m_modSpellHitChance = 0, m_modMeleeHitChance = 0, m_modRangedHitChance = 0; float m_modAttackSpeedPct[3] = {1, 1, 1}; struct Current { bool IsNextMeleeSwingSpell() { return false; } }; Current* m_currentSpells[4] = {};
    float ApplyEffectModifiers(SpellInfo const*, uint8, float v) const { return v; }
    void ModSpellCastTime(SpellInfo const*, int32&, Spell* = nullptr);
    SpellMissInfo MeleeSpellHitResult(Unit*, SpellInfo const*); SpellMissInfo MagicSpellHitResult(Unit*, SpellInfo const*); float MeleeSpellMissChance(Unit const*, WeaponAttackType, int32, uint32) const; int32 GetMechanicResistChance(SpellInfo const*);
    static float GetEffectiveResistChance(Unit const*, SpellSchoolMask, Unit const*, SpellInfo const* = nullptr); static uint32 CalcArmorReducedDamage(Unit const*, Unit const*, uint32 const, SpellInfo const*, uint8 = 0, WeaponAttackType = BASE_ATTACK); static bool IsDamageReducedByArmor(SpellSchoolMask, SpellInfo const* = nullptr, uint8 = MAX_SPELL_EFFECTS);
    float CalculateDefaultCoefficient(SpellInfo const*, DamageEffectType) const; float CalculateLevelPenalty(SpellInfo const*) const; uint32 GetCastingTimeForBonus(SpellInfo const*, DamageEffectType, uint32) const; int32 CalcSpellDuration(SpellInfo const*);
};
class Player : public Unit { public: template <class... A> void ApplySpellMod(A&&...) {} float GetRatingBonusValue(int) const { return 0; } float GetExpertiseDodgeOrParryReduction(int) const { return 0; } bool HasItemFitToSpellRequirements(SpellInfo const*) const { return true; } int32 GetSpellPenetrationItemMod() const { return 0; }
    bool HasSpell(uint32) const; uint8 getGender() const; uint32 getRaceMask() const; uint32 GetQuestStatus(uint32) const; bool HasAura(uint32) const; uint32 GetAreaId() const; uint32 GetZoneId() const; float GetPositionZ() const; bool InBattleground() const;
    bool HasIncreaseMountedFlightSpeedAura() const; bool HasFlyAura() const; bool HasTransformAura() const; bool canFlyInZone(uint32, uint32, SpellInfo const*); TeamId GetTeamId() const { return TEAM_ALLIANCE; } struct Battleground* GetBattleground() const { return nullptr; } struct InstanceScript* GetInstanceScript() { return nullptr; } };
struct Battlefield { bool CanFlyIn() { return true; } bool IsWarTime() { return false; } uint32 GetData(uint32) { return 0; } TeamId GetDefenderTeam() { return TEAM_ALLIANCE; } uint32 GetTypeId() { return 0; } };
struct Battleground { uint32 GetBgTypeID(bool) { return 0; } Battleground* ToBattlegroundIC() { return this; } uint8 GetNodeState(uint8) { return 0; } }; struct InstanceScript { uint32 GetData(uint32) { return 0; } };
struct { Battlefield* GetBattlefieldToZoneId(uint32) { return nullptr; } Battlefield* GetBattlefieldByBattleId(uint32) { return nullptr; } } static battlefields, *sBattlefieldMgr = &battlefields; struct { uint32 GetPlayableRaceMask() { return 1791; } } static races, *sRaceMgr = &races;
enum { BATTLEFIELD_BATTLEID_WG = 1, BATTLEFIELD_WG = 1, NODE_TYPE_REFINERY, NODE_TYPE_QUARRY, NODE_STATE_CONTROLLED_A, NODE_STATE_CONTROLLED_H };

#include "spell_picked.inc"

SpellSpellGroupMapBounds SpellMgr::GetSpellSpellGroupMapBounds(uint32 id) const { return mSpellSpellGroup.equal_range(GetFirstSpellInChain(id)); }
SpellInfo::~SpellInfo() {}

// The client's columns of a spell as AzerothCore now has it; pointers as the ids they came from.
static std::map<uint32, uint32> columns(SpellInfo const* s) {
    std::map<uint32, uint32> c; auto id = [](auto const* e) { uint32 v = 0; if (e) memcpy(&v, e, 4); return v; };
    uint32 const plain[][2] = {{2, s->Dispel}, {3, s->Mechanic}, {4, s->Attributes}, {5, s->AttributesEx}, {6, s->AttributesEx2}, {7, s->AttributesEx3}, {8, s->AttributesEx4}, {9, s->AttributesEx5}, {10, s->AttributesEx6}, {11, s->AttributesEx7}, {12, s->Stances}, {14, s->StancesNot},
        {16, s->Targets}, {17, s->TargetCreatureType}, {18, s->RequiresSpellFocus}, {19, s->FacingCasterFlags}, {20, s->CasterAuraState}, {21, s->TargetAuraState}, {22, s->CasterAuraStateNot}, {23, s->TargetAuraStateNot}, {24, s->CasterAuraSpell}, {25, s->TargetAuraSpell}, {26, s->ExcludeCasterAuraSpell},
        {27, s->ExcludeTargetAuraSpell}, {29, s->RecoveryTime}, {30, s->CategoryRecoveryTime}, {31, s->InterruptFlags}, {32, s->AuraInterruptFlags}, {33, s->ChannelInterruptFlags}, {34, s->ProcFlags}, {35, s->ProcChance}, {36, s->ProcCharges}, {37, s->MaxLevel}, {38, s->BaseLevel}, {39, s->SpellLevel},
        {41, s->PowerType}, {42, s->ManaCost}, {43, s->ManaCostPerlevel}, {44, s->ManaPerSecond}, {45, s->ManaPerSecondPerLevel}, {47, bits(s->Speed)}, {49, s->StackAmount}, {68, uint32(s->EquippedItemClass)}, {69, uint32(s->EquippedItemSubClassMask)}, {70, uint32(s->EquippedItemInventoryTypeMask)},
        {131, s->SpellVisual[0]}, {133, s->SpellIconID}, {204, s->ManaCostPercentage}, {205, s->StartRecoveryCategory}, {206, s->StartRecoveryTime}, {207, s->MaxTargetLevel}, {208, s->SpellFamilyName}, {209, s->SpellFamilyFlags[0]}, {210, s->SpellFamilyFlags[1]}, {211, s->SpellFamilyFlags[2]},
        {212, s->MaxAffectedTargets}, {213, s->DmgClass}, {214, s->PreventionType}, {224, uint32(s->AreaGroupId)}, {225, s->SchoolMask}, {226, s->RuneCostID}, {1, id(s->CategoryEntry)}, {28, id(s->CastTimeEntry)}, {40, id(s->DurationEntry)}, {46, id(s->RangeEntry)}, {999, s->AttributesCu}};
    for (auto& p : plain) c[p[0]] = p[1];
    for (uint32 i = 0; i < 3; i++) {
        auto& e = s->Effects[i];
        uint32 const v[][2] = {{71, e.Effect}, {74, uint32(e.DieSides)}, {77, bits(e.RealPointsPerLevel)}, {80, uint32(e.BasePoints)}, {83, e.Mechanic}, {86, e.TargetA.GetTarget()}, {89, e.TargetB.GetTarget()}, {92, id(e.RadiusEntry)}, {95, e.ApplyAuraName}, {98, e.Amplitude}, {101, bits(e.ValueMultiplier)},
            {104, e.ChainTarget}, {107, e.ItemType}, {110, uint32(e.MiscValue)}, {113, uint32(e.MiscValueB)}, {116, e.TriggerSpell}, {119, bits(e.PointsPerComboPoint)}, {216, bits(e.DamageMultiplier)}, {229, bits(e.BonusMultiplier)}};
        for (auto& p : v) c[p[0] + i] = p[1];
        for (uint32 k = 0; k < 3; k++) c[122 + i * 3 + k] = e.SpellClassMask[k];
    }
    return c;
}

static void loadStores() {
    sSpellStore.Load("Spell.dbc", SpellEntryfmt); sSpellCastTimesStore.Load("SpellCastTimes.dbc", SpellCastTimefmt); sSpellCategoryStore.Load("SpellCategory.dbc", SpellCategoryfmt); sSpellDurationStore.Load("SpellDuration.dbc", SpellDurationfmt);
    sSpellRadiusStore.Load("SpellRadius.dbc", SpellRadiusfmt); sSpellRangeStore.Load("SpellRange.dbc", SpellRangefmt); sSpellShapeshiftFormStore.Load("SpellShapeshiftForm.dbc", SpellShapeshiftFormEntryfmt); sSpellVisualStore.Load("SpellVisual.dbc", SpellVisualfmt);
    sSpellItemEnchantmentStore.Load("SpellItemEnchantment.dbc", SpellItemEnchantmentfmt); sTalentStore.Load("Talent.dbc", TalentEntryfmt); sSkillLineStore.Load("SkillLine.dbc", SkillLinefmt); sSkillLineAbilityStore.Load("SkillLineAbility.dbc", SkillLineAbilityfmt); sGtNPCManaCostScalerStore.Load("gtNPCManaCostScaler.dbc", GtNPCManaCostScalerfmt);
    // AzerothCore's own rows, in the client's column order.
    std::ifstream in(sqlDir + "/spell_dbc.tsv"); std::string line; std::getline(in, line);
    while (std::getline(in, line)) {
        auto f = cut(line, '\t'); char* o = new char[sizeof(SpellEntry)]; char* w = o;
        for (size_t i = 0; SpellEntryfmt[i]; ++i) {
            std::string v = i < f.size() && f[i] != "NULL" ? f[i] : "";
            if (SpellEntryfmt[i] == 'x') continue;
            if (SpellEntryfmt[i] == 's') { static char none[1]; char* n = none; memcpy(w, &n, 8); w += 8; continue; }
            uint32 x = SpellEntryfmt[i] == 'f' ? bits(strtof(v.c_str(), nullptr)) : uint32(strtoll(v.c_str(), nullptr, 10)); memcpy(w, &x, 4); w += 4;
        }
        uint32 id; memcpy(&id, o, 4); sSpellStore.put(id, reinterpret_cast<SpellEntry*>(o));
    }
    manager.mSpellInfoMap.resize(sSpellStore.GetNumRows());
    for (SpellEntry const* e : sSpellStore) manager.mSpellInfoMap[e->Id] = new SpellInfo(e);
}

static uint64 mix(uint64 h, uint64 v) { return (h ^ v) * 1099511628211ull; }

static void rules() {
    // Every spell by casters of a few levels, the same casters `src/game/compare/spell_lines.blood` makes. Durations differ on
    // purpose where the target's aura decides: passive ones last for good, and haste shortens a few.
    for (auto s : manager.mSpellInfoMap) if (s) for (uint32 k = 0; k < 6; ++k) {
        uint32 const levels[6] = {1, 5, 10, 38, 80, 9};
        Unit a, v; a.level = levels[k]; a.player = k != 5; a.skill = a.level * 5; a.combo = k % 3 * 2; a.castSpeed = k == 3 ? 0.8f : 1.0f; a.speed = 1500 + k * 400;
        v.level = a.level + k; v.player = k % 2 == 1; v.front = k != 2; v.stunned = k == 4; v.armor = 40 * v.level; v.resistance = k * 15; if (k == 1) a.auras[-1] = -5; if (k == 3) a.auras[-2] = -20;
        dice = uint64(s->Id) << 8 | k; leastRoll = false;
        int32 cost = s->CalcPowerCost(&a, s->GetSchoolMask()); uint32 cast = s->CalcCastTime(&a); int32 lasts = a.CalcSpellDuration(s); std::vector<uint32> all;
        for (auto& e : s->Effects) { all.push_back(uint32(e.CalcValue(&a))); all.push_back(bits(e.CalcRadius(&a))); }
        all.push_back(bits(a.CalculateDefaultCoefficient(s, SPELL_DIRECT_DAMAGE))); all.push_back(bits(a.CalculateDefaultCoefficient(s, DOT))); all.push_back(bits(a.CalculateLevelPenalty(s)));
        all.push_back(bits(Unit::GetEffectiveResistChance(&a, s->GetSchoolMask(), &v, s))); all.push_back(Unit::CalcArmorReducedDamage(&a, &v, 100 + s->Id % 900, s)); all.push_back(s->CheckShapeshift(k == 3 ? 17 : k));
        uint32 magic = a.MagicSpellHitResult(&v, s), melee = a.MeleeSpellHitResult(&v, s);
        printf("%u %u %d %u %d %u %u", s->Id, a.level, cost, cast, lasts, magic, melee); for (auto n : all) printf(" %u", n); printf("\n");
        leastRoll = true;
    }
    // Which of two spells' auras gives way: every pair that shares a group.
    std::map<uint32, std::set<uint32>> groups; for (auto& g : manager.mSpellSpellGroup) groups[g.second].insert(g.first);
    std::set<std::pair<uint32, uint32>> pairs; for (auto& g : groups) for (auto a : g.second) for (auto b : g.second) pairs.insert({a, b});
    for (auto& p : pairs) printf("pair %u %u %d\n", p.first, p.second, int(manager.CheckSpellGroupStackRules(manager.GetSpellInfo(p.first), manager.GetSpellInfo(p.second))));
}

#include "where.inc"

int main(int, char** argv) {
    std::string what = argv[1]; dbcDir = argv[2]; sqlDir = argv[3];
    loadStores();
    std::vector<std::map<uint32, uint32>> before;
    if (what == "fixes") for (auto s : manager.mSpellInfoMap) before.push_back(s ? columns(s) : std::map<uint32, uint32>());
    manager.LoadSpellCooldownOverrides(); manager.LoadSpellInfoCorrections();
    if (what == "fixes") {
        printf("spell\tcolumn\tvalue\n");
        for (size_t i = 0; i < before.size(); ++i) if (auto s = manager.mSpellInfoMap[i]) { auto now = columns(s); for (auto& c : now) if (before[i][c.first] != c.second) printf("%u\t%u\t%u\n", s->Id, c.first, c.second); }
        return 0;
    }
    manager.LoadSpellRanks(); manager.LoadSpellSpecificAndAuraState(); manager.LoadSkillLineAbilityMap(); manager.LoadSpellInfoCustomAttributes(); manager.LoadSpellGroups(); manager.LoadSpellBonuses(); manager.LoadSpellGroupStackRules();
    if (what == "where") { where(); return 0; }
    if (what == "rules") { rules(); return 0; }
    for (auto s : manager.mSpellInfoMap) if (s) {
        uint64 h = 14695981039346656037ull; for (auto& c : columns(s)) if (c.first != 999 && c.first != 225) h = mix(mix(h, c.first), c.second);
        auto next = s->GetNextRankSpell(), prev = s->GetPrevRankSpell(); auto b = manager.GetSpellBonusData(s->Id);
        // The enchantment mark needs tables the game side leaves out.
        printf("%u %u %u %u %u %u %u %u %u %d %d %d%d%d%d %d %u %u %lu\n", s->Id, s->AttributesCu & ~1u, s->ExplicitTargetMask, unsigned(s->_spellSpecific), unsigned(s->_auraState), s->GetFirstRankSpell()->Id, s->GetRank(), next ? next->Id : 0, prev ? prev->Id : 0, s->ComputeIsStackableWithRanks(), s->ComputeIsCritCapable(),
            s->IsPositive(), s->IsPositiveEffect(0), s->IsPositiveEffect(1), s->IsPositiveEffect(2), s->IsAffectingArea(), b ? bits(b->direct_damage) ^ bits(b->ap_dot_bonus) : 0, s->SchoolMask, (unsigned long)h);
    }
}
