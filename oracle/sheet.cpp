// AzerothCore's own character sheet: `tools/oracle` picks out of StatSystem.cpp, Player.cpp,
// PlayerUpdates.cpp, PlayerStorage.cpp, Unit.cpp, Item.cpp and SpellAuraEffects.cpp what adds up a
// player's gear, enchantments and auras, as it stands. This file makes characters up, dresses them in
// real items and puts real spells' auras on them, and writes both: the questions for `lab sheet`, and
// what AzerothCore answers.
//
//   oracle-sheet DBC CONTENT COUNT QUESTIONS > ANSWERS
#define main spell_main
#include "spell.cpp"
#undef main
#undef LOG_ERROR
#define LOG_ERROR(...) ((void)0)

static Store<ScalingStatDistributionEntry> sScalingStatDistributionStore; static Store<ScalingStatValuesEntry> sScalingStatValuesStore; static Store<GemPropertiesEntry> sGemPropertiesStore; static Store<SpellItemEnchantmentConditionEntry> sSpellItemEnchantmentConditionStore;
static Store<ItemRandomSuffixEntry> sItemRandomSuffixStore; static Store<ItemRandomPropertiesEntry> sItemRandomPropertiesStore; static Store<RandomPropertiesPointsEntry> sRandomPropertiesPointsStore; static Store<ChrClassesEntry> sChrClassesStore;
static Store<GtCombatRatingsEntry> sGtCombatRatingsStore; static Store<GtChanceToMeleeCritBaseEntry> sGtChanceToMeleeCritBaseStore; static Store<GtChanceToMeleeCritEntry> sGtChanceToMeleeCritStore; static Store<GtChanceToSpellCritBaseEntry> sGtChanceToSpellCritBaseStore;
static Store<GtChanceToSpellCritEntry> sGtChanceToSpellCritStore; static Store<GtOCTClassCombatRatingScalarEntry> sGtOCTClassCombatRatingScalarStore; static Store<GtRegenMPPerSptEntry> sGtRegenMPPerSptStore;

SpellGroupStackRule ruleOf(SpellGroup g) { auto i = manager.mSpellGroupStack.find(g); return i == manager.mSpellGroupStack.end() ? SPELL_GROUP_STACK_RULE_DEFAULT : i->second; }

namespace sheet {
#include "sheet_types.inc"
#include "ItemTemplate.h"
#include "UpdateFields.h"
#include "sheet_enums.inc"

class Player; class AuraEffect; class Item; struct Guardian { void UpdateAttackPowerAndDamage() {} };
struct Everything { template <class... A> bool OnPlayerCanApplyEnchantment(A&&...) { return true; } template <class... A> bool OnPlayerCanArmorDamageModifier(A&&...) { return true; }
#define SILENT(f) template <class... A> void f(A&&...) {}
    SILENT(OnPlayerAfterUpdateMaxHealth) SILENT(OnPlayerAfterUpdateMaxPower) SILENT(OnPlayerBeforeUpdateAttackPowerAndDamage) SILENT(OnPlayerAfterUpdateAttackPowerAndDamage) SILENT(OnPlayerCustomScalingStatValueBefore) SILENT(OnPlayerCustomScalingStatValue)
    SILENT(OnPlayerApplyItemModsBefore) SILENT(OnPlayerApplyWeaponDamage) SILENT(OnPlayerGetFeralApBonus) SILENT(OnPlayerApplyEnchantmentItemModsBefore) SILENT(OnPlayerApplyAmmoBonuses)
} static hooks, *sScriptMgr = &hooks;
struct { template <class T> T GetOption(char const*, T v) { return v; } } static config, *sConfigMgr = &config;
struct { std::map<uint32, ItemTemplate> all; ItemTemplate const* GetItemTemplate(uint32 id) { auto i = all.find(id); return i == all.end() ? nullptr : &i->second; } } static things, *sObjectMgr = &things;
struct Rules { SpellInfo const* GetSpellInfo(uint32 id) { return manager.GetSpellInfo(id); } SpellSpellGroupMapBounds GetSpellSpellGroupMapBounds(uint32 id) const { return manager.GetSpellSpellGroupMapBounds(id); } SpellGroupStackRule GetSpellGroupStackRule(SpellGroup g) { return ruleOf(g); }
    bool IsSpellMemberOfSpellGroup(uint32 id, SpellGroup g) { return manager.IsSpellMemberOfSpellGroup(id, g); } SameEffectStackMap& mSpellSameEffectStack = manager.mSpellSameEffectStack;
    bool AddSameEffectStackRuleSpellGroups(SpellInfo const*, uint32, int32, std::map<SpellGroup, int32>&) const; } static judge, *sSpellMgr = &judge;
typedef Rules SpellMgr;

class Unit; struct AuraApplication { Unit* target; Unit* GetTarget() const { return target; } };
struct Worn { uint32 at, id; };
class AuraEffect {
public:
    SpellInfo const* s; uint8 i; int32 amount;
    int32 GetAmount() const { return amount; } int32 GetMiscValue() const { return s->Effects[i].MiscValue; } int32 GetMiscValueB() const { return s->Effects[i].MiscValueB; } SpellInfo const* GetSpellInfo() const { return s; } uint8 GetEffIndex() const { return i; }
    AuraType GetAuraType() const { return AuraType(s->Effects[i].ApplyAuraName); } uint32 GetId() const { return s->Id; }
    SpellInfo const* const& m_spellInfo = s;
#include "sheet_handlers_decl.inc"
};
enum { AURA_EFFECT_HANDLE_REAL = 1, AURA_EFFECT_HANDLE_SEND_FOR_CLIENT = 2, AURA_EFFECT_HANDLE_CHANGE_AMOUNT = 4, AURA_EFFECT_HANDLE_CHANGE_AMOUNT_MASK = 5, AURA_EFFECT_HANDLE_STAT = 8, AURA_EFFECT_HANDLE_CHANGE_AMOUNT_SEND_FOR_CLIENT_MASK = 7, AURA_EFFECT_HANDLE_SKILL = 16 };
class Item {
public:
    ItemTemplate const* proto; uint8 slot = 0; int32 random = 0; uint32 factor = 0; uint32 works[MAX_ENCHANTMENT_SLOT] = {}; bool broken = false;
    ItemTemplate const* GetTemplate() const { return proto; } bool IsBroken() const { return broken; } bool IsEquipped() const { return true; } uint8 GetSlot() const { return slot; } uint32 GetEnchantmentId(EnchantmentSlot s) const { return works[s]; } int32 GetItemRandomPropertyId() const { return random; }
    uint32 GetItemSuffixFactor() const { return factor; } uint32 GetSkill() { return proto->GetSkill(); } uint32 GetEnchantmentDuration(EnchantmentSlot) const { return 0; } uint64 GetGUID() const { return 0; } bool HasSocket() const { return works[SOCK_ENCHANTMENT_SLOT] || works[SOCK_ENCHANTMENT_SLOT_2] || works[SOCK_ENCHANTMENT_SLOT_3] || works[PRISMATIC_ENCHANTMENT_SLOT] || proto->Socket[0].Color || GetEnchantmentId(PRISMATIC_ENCHANTMENT_SLOT); }
    bool IsFitToSpellRequirements(SpellInfo const*) const;
};
class Unit {
public:
    typedef std::list<AuraEffect*> AuraEffectList;
    union { int32 m_int32Values[PLAYER_END]; uint32 m_uint32Values[PLAYER_END]; float m_floatValues[PLAYER_END]; };
    AuraEffectList byType[TOTAL_AURAS]; uint32 level = 1, cls = 1, race = 1, form = 0, disarmed = 0; bool m_canModifyStats = false; Powers power = POWER_MANA; uint32 createHealth = 1, createMana = 0; float m_createStats[MAX_STATS];
    float m_auraFlatModifiersGroup[UNIT_MOD_END][MODIFIER_TYPE_FLAT_END], m_auraPctModifiersGroup[UNIT_MOD_END][MODIFIER_TYPE_PCT_END], m_weaponDamage[MAX_ATTACK][MAX_WEAPON_DAMAGE_RANGE][MAX_ITEM_PROTO_DAMAGES] = {}; float m_modAttackSpeedPct[3] = {1, 1, 1}; int32 m_attackTimer[3] = {};
    float m_modMeleeHitChance = 0, m_modRangedHitChance = 0, m_modSpellHitChance = 0, m_baseSpellCritChance = 0; bool m_canDualWield = false;
    uint32 GetUnitMeleeSkill(Unit const*) const { return 0; } bool IsControlledByPlayer() const { return true; } bool IsPlayer() const { return true; } bool IsCreature() const { return false; } bool IsPet() const { return false; } bool IsAlive() const { return true; } Player* ToPlayer(); Player const* ToPlayer() const; bool CanModifyStats() const { return m_canModifyStats; } void SetCanModifyStats(bool b) { m_canModifyStats = b; }
    uint8 GetLevel() const { return uint8(level); } uint8 getClass() const { return uint8(cls); } uint32 getClassMask() const { return 1u << (cls - 1); } bool IsClass(Classes c, ClassContext) const { return cls == uint32(c); } uint16 GetMaxSkillValueForLevel(Unit const* = nullptr) const { return uint16(level * 5); }
    ShapeshiftForm GetShapeshiftForm() const { return ShapeshiftForm(form); } bool IsInFeralForm() const { return form == FORM_CAT || form == FORM_BEAR || form == FORM_DIREBEAR || form == FORM_GHOSTWOLF; } bool IsAttackSpeedOverridenShapeShift() const; Powers getPowerType() const { return power; } void setPowerType(Powers p) { power = p; }
    bool CanUseAttackType(WeaponAttackType t) const { return !(disarmed & (1 << t)); } bool HasOffhandWeaponForAttack() const; std::string GetName() const { return ""; } struct Guid { std::string ToString() const { return ""; } }; Guid GetGUID() const { return {}; }
    int32 GetInt32Value(uint16 i) const { return m_int32Values[i]; } uint32 GetUInt32Value(uint16 i) const { return m_uint32Values[i]; } float GetFloatValue(uint16 i) const { return m_floatValues[i]; }
    void SetInt32Value(uint16 i, int32 v) { m_int32Values[i] = v; } void SetUInt32Value(uint16 i, uint32 v) { m_uint32Values[i] = v; } void SetFloatValue(uint16 i, float v) { m_floatValues[i] = v; } void SetUInt16Value(uint16, uint8, uint16) {}
    void SetStatFloatValue(uint16 i, float v) { if (v < 0) v = 0.0f; SetFloatValue(i, v); } void SetStatInt32Value(uint16 i, int32 v) { if (v < 0) v = 0; SetUInt32Value(i, uint32(v)); }
    void ApplyModUInt32Value(uint16 i, int32 v, bool a) { int32 c = GetUInt32Value(i); c += a ? v : -v; if (c < 0) c = 0; SetUInt32Value(i, c); } void ApplyModInt32Value(uint16 i, int32 v, bool a) { int32 c = GetInt32Value(i); c += a ? v : -v; SetInt32Value(i, c); }
    void ApplyModSignedFloatValue(uint16 i, float v, bool a) { float c = GetFloatValue(i); c += a ? v : -v; SetFloatValue(i, c); }
    float GetStat(Stats s) const { return float(GetUInt32Value(UNIT_FIELD_STAT0 + s)); } void SetStat(Stats s, int32 v) { SetStatInt32Value(UNIT_FIELD_STAT0 + s, v); } float GetCreateStat(Stats s) const { return m_createStats[s]; } uint32 GetArmor() const { return GetInt32Value(UNIT_FIELD_RESISTANCES); } void SetArmor(int32 v) { SetStatInt32Value(UNIT_FIELD_RESISTANCES, v); }
    void SetResistance(SpellSchools s, int32 v) { SetStatInt32Value(UNIT_FIELD_RESISTANCES + s, v); } uint32 GetCreateHealth() const { return createHealth; } uint32 GetCreatePowers(Powers p) const { switch (p) { case POWER_MANA: return createMana; case POWER_RAGE: return 1000; case POWER_FOCUS: return 0; case POWER_ENERGY: return 100; case POWER_RUNIC_POWER: return 1000; default: return 0; } }
    void SetMaxHealth(uint32 v) { if (!v) v = 1; SetUInt32Value(UNIT_FIELD_MAXHEALTH, v); } void SetMaxPower(Powers p, uint32 v) { SetStatInt32Value(UNIT_FIELD_MAXPOWER1 + p, v); } uint32 GetMaxHealth() const { return GetUInt32Value(UNIT_FIELD_MAXHEALTH); } uint32 GetHealth() const { return 0; } void SetHealth(uint32) {} void ModifyHealth(int32) {} float GetHealthPct() const { return 0; }
    void SetInstantCast(bool) {} Guardian* GetGuardianPet() const { return nullptr; }
    uint32 GetAttackTime(WeaponAttackType att) const { return (uint32)(GetFloatValue(UNIT_FIELD_BASEATTACKTIME + att) / m_modAttackSpeedPct[att]); } void SetAttackTime(WeaponAttackType att, uint32 v) { SetFloatValue(UNIT_FIELD_BASEATTACKTIME + att, v * m_modAttackSpeedPct[att]); }
    void SetBaseWeaponDamage(WeaponAttackType t, WeaponDamageRange r, float v, uint8 i = 0) { m_weaponDamage[t][r][i] = v; }
    AuraEffectList const& GetAuraEffectsByType(AuraType t) const { return byType[t]; } bool HasAuraType(AuraType t) const { return !byType[t].empty(); } bool HasAuraTypeWithMiscvalue(AuraType t, int32 m) const { for (auto e : byType[t]) if (e->GetMiscValue() == m) return true; return false; }
    void CastSpell(...) {} void CastCustomSpell(...) {} void RemoveAurasDueToItemSpell(...) {}
    template <class F> void each(F) {}
#include "sheet_unit_decl.inc"
    virtual void UpdateDamageDoneMods(WeaponAttackType, int32 = -1); virtual bool CheckAttackFitToAuraRequirement(WeaponAttackType, AuraEffect const*) const { return true; } virtual ~Unit() {}
    void UpdateDamagePhysical(WeaponAttackType); void UpdateAllResistances();
};
class Player : public Unit {
public:
    Item* m_items[19] = {}; float m_auraBaseFlatMod[BASEMOD_END], m_auraBasePctMod[BASEMOD_END]; std::map<uint32, uint32> skills; std::map<uint32, int32> skillMore; bool m_canParry = false, m_canBlock = false;
    int32 m_baseRatingValue[MAX_COMBAT_RATING] = {}; uint32 m_baseSpellPower = 0, m_baseSpellDamage = 0, m_baseSpellHealing = 0, m_baseManaRegen = 0, m_baseHealthRegen = 0, m_baseFeralAP = 0; int32 m_spellPenetrationItemMod = 0; float m_realDodge = 0, m_realParry = 0, m_Expertise = 0, m_OffhandExpertise = 0, m_ammoDPS = 0;
    bool CanParry() const { return m_canParry; } bool CanBlock() const { return m_canBlock; } bool CanDualWield() const { return m_canDualWield; } void SetCanParry(bool b) { m_canParry = b; } float GetAmmoDPS() const { return m_ammoDPS; } uint32 GetBaseSpellPowerBonus() const { return m_baseSpellPower; } uint32 GetBaseSpellDamageBonus() const { return m_baseSpellDamage; } uint32 GetBaseSpellHealingBonus() const { return m_baseSpellHealing; }
    uint16 GetSkillValue(uint32 s) const { auto i = skills.find(s); if (!s || i == skills.end()) return 0; auto m = skillMore.find(s); int32 v = int32(i->second) + (m == skillMore.end() ? 0 : m->second); return v < 0 ? 0 : v; } uint16 GetMaxSkillValue(uint32) const { return uint16(level * 5); }
    Item* GetItemByPos(uint8, uint8 s) const { return s < 19 ? m_items[s] : nullptr; } Item* GetUseableItemByPos(uint8, uint8 s) const { if (s >= 19) return nullptr; if (s >= 15 && !CanUseAttackType(GetAttackBySlot(s))) return nullptr; return m_items[s]; }
    static WeaponAttackType GetAttackBySlot(uint8 s) { return s == 15 ? BASE_ATTACK : s == 16 ? OFF_ATTACK : s == 17 ? RANGED_ATTACK : MAX_ATTACK; }
    void AddEnchantmentDuration(...) {} void UpdateEquipSpellsAtFormChange() {} void UpdateRuneRegen(int) {} void UpdateEnergyRegen() {}
#include "sheet_player_decl.inc"
};
Player* Unit::ToPlayer() { return static_cast<Player*>(this); } Player const* Unit::ToPlayer() const { return static_cast<Player const*>(this); }
bool Unit::HasOffhandWeaponForAttack() const { return CanUseAttackType(OFF_ATTACK) && ToPlayer()->GetWeaponForAttack(OFF_ATTACK, true); }
static uint32 GetItemEnchantMod(int32) { return 0; }

#include "sheet_picked.inc"

typedef void (AuraEffect::*Handler)(AuraApplication const*, uint8, bool) const;
#include "sheet_table.inc"

static std::vector<uint32> numbers(std::string const& s, char at) { std::vector<uint32> v; for (auto& x : cut(s, at)) v.push_back(uint32(strtoll(x.c_str(), nullptr, 10))); return v; }

static void loadItems() {
    std::ifstream in(sqlDir + "/item_template.tsv"); std::string line; std::getline(in, line); auto names = cut(line, '\t'); std::map<std::string, size_t> at; for (size_t i = 0; i < names.size(); ++i) at[names[i]] = i;
    while (std::getline(in, line)) {
        auto f = cut(line, '\t'); auto n = [&](std::string c) { size_t i = at.at(c); return i < f.size() ? strtoll(f[i].c_str(), nullptr, 10) : 0; }; auto x = [&](std::string c) { size_t i = at.at(c); return i < f.size() ? strtof(f[i].c_str(), nullptr) : 0.0f; };
        ItemTemplate& t = things.all[uint32(n("entry"))]; t = ItemTemplate(); t.ItemId = uint32(n("entry")); t.Class = uint32(n("class")); t.SubClass = uint32(n("subclass")); t.Quality = uint32(n("Quality")); t.InventoryType = uint32(n("InventoryType")); t.AllowableClass = uint32(n("AllowableClass"));
        t.ItemLevel = uint32(n("ItemLevel")); t.RequiredLevel = uint32(n("RequiredLevel")); t.StatsCount = 0;
        for (int i = 1; i <= 10; ++i) if (int32 v = int32(n("stat_value" + std::to_string(i)))) { t.ItemStat[t.StatsCount].ItemStatType = uint32(n("stat_type" + std::to_string(i))); t.ItemStat[t.StatsCount++].ItemStatValue = v; }
        t.ScalingStatDistribution = uint32(n("ScalingStatDistribution")); t.ScalingStatValue = uint32(n("ScalingStatValue")); for (int i = 0; i < 2; ++i) { auto k = std::to_string(i + 1); t.Damage[i] = {x("dmg_min" + k), x("dmg_max" + k), uint32(n("dmg_type" + k))}; }
        t.Armor = uint32(n("armor")); t.HolyRes = int32(n("holy_res")); t.FireRes = int32(n("fire_res")); t.NatureRes = int32(n("nature_res")); t.FrostRes = int32(n("frost_res")); t.ShadowRes = int32(n("shadow_res")); t.ArcaneRes = int32(n("arcane_res")); t.Delay = uint32(n("delay")); t.AmmoType = uint32(n("ammo_type"));
        for (int i = 0; i < 5; ++i) { auto k = std::to_string(i + 1); t.Spells[i].SpellId = int32(n("spellid_" + k)); t.Spells[i].SpellTrigger = uint32(n("spelltrigger_" + k)); }
        t.RandomProperty = int32(n("RandomProperty")); t.RandomSuffix = int32(n("RandomSuffix")); t.Block = uint32(n("block")); for (int i = 0; i < 3; ++i) t.Socket[i].Color = uint32(n("socketColor_" + std::to_string(i + 1))); t.socketBonus = uint32(n("socketBonus")); t.GemProperties = uint32(n("GemProperties")); t.ArmorDamageModifier = x("ArmorDamageModifier"); t.MaxDurability = uint32(n("MaxDurability"));
    }
}

struct Birth { std::map<std::pair<uint32, uint32>, std::array<uint32, 7>> levels; std::map<uint32, std::array<int32, 5>> races; std::vector<std::pair<uint32, uint32>> kinds; } static births;
static void loadBirths() {
    auto q = WorldDatabase.Query("SELECT Class, Level, BaseHP, BaseMana, Strength, Agility, Stamina, Intellect, Spirit FROM player_class_stats"); if (q) do { auto f = q->Fetch(); std::array<uint32, 7> a; for (int i = 0; i < 7; ++i) a[i] = f[2 + i].Get<uint32>(); births.levels[{f[0].Get<uint32>(), f[1].Get<uint32>()}] = a; } while (q->NextRow());
    q = WorldDatabase.Query("SELECT Race, Strength, Agility, Stamina, Intellect, Spirit FROM player_race_stats"); if (q) do { auto f = q->Fetch(); std::array<int32, 5> a; for (int i = 0; i < 5; ++i) a[i] = f[1 + i].Get<int32>(); births.races[f[0].Get<uint32>()] = a; } while (q->NextRow());
    q = WorldDatabase.Query("SELECT race, class FROM playercreateinfo"); if (q) do { auto f = q->Fetch(); births.kinds.push_back({f[0].Get<uint32>(), f[1].Get<uint32>()}); } while (q->NextRow());
}

static uint32 pick(uint32 n) { return uint32(nextDie() % n); }

struct Aura { SpellInfo const* s; int32 amount[3]; };
struct Question { uint32 race, cls, level, ammo = 0, flags = 0; std::map<uint32, uint32> skills; std::vector<Item> items; std::vector<Aura> auras; };

// Spells whose auras change the sheet and nothing that isn't compared.
// Ours stops at ten blows a second, so those that make one a good deal faster are left out.
static std::set<uint32> const fast = {9, 138, 140, 141, 192, 193, 218, 252};
static std::vector<SpellInfo const*> choices(std::set<uint32> const& kinds) {
    std::vector<SpellInfo const*> v;
    for (auto s : manager.mSpellInfoMap) if (s) {
        bool any = false, bad = false;
        for (auto& e : s->Effects) { if (!e.Effect) continue; if (e.ApplyAuraName == SPELL_AURA_MOD_SHAPESHIFT) bad = true; if (e.IsAura() && kinds.count(e.ApplyAuraName)) { any = true; if (e.DieSides > 1 || e.RealPointsPerLevel != 0 || std::abs(e.BasePoints) > 5000) bad = true; if (fast.count(e.ApplyAuraName) && std::abs(e.BasePoints) > 200) bad = true; } }
        if (any && !bad) v.push_back(s);
    }
    return v;
}

static Question make(std::vector<SpellInfo const*> const& spells, std::map<uint32, std::vector<ItemTemplate const*>> const& wear, std::vector<uint32> const& works, std::vector<uint32> const& gems, std::vector<ItemTemplate const*> const& darts, uint32 n) {
    Question q; auto k = births.kinds[pick(uint32(births.kinds.size()))]; q.race = k.first; q.cls = k.second; q.level = n % 4 == 0 ? 80 : 1 + pick(80); if (q.cls == 6 && q.level < 55) q.level = 55 + pick(26);
    q.flags = pick(8); q.skills[95] = uint32(std::max(1, int(q.level * 5) - int(pick(4) * pick(12)))); uint32 dressed = pick(4);
    for (uint32 slot = 0; slot < 19; ++slot) {
        if (slot == 3 || slot == 18 || (dressed == 0 && slot != 15) || pick(8) == 0) continue;
        auto& list = wear.at(slot); Item it; it.proto = nullptr;
        for (int t = 0; t < 60 && !it.proto; ++t) { auto p = list[pick(uint32(list.size()))]; if ((p->AllowableClass & (1u << (q.cls - 1))) && p->RequiredLevel <= q.level && (dressed < 3 || p->ScalingStatValue || t > 30 || p->Quality > 2)) it.proto = p; }
        if (!it.proto) continue; it.slot = uint8(slot); it.broken = pick(40) == 0 && it.proto->MaxDurability;
        if (it.proto->Class == ITEM_CLASS_WEAPON) { uint32 s = it.proto->GetSkill(); if (s) q.skills[s] = uint32(std::max(1, int(q.level * 5) - int(pick(3) * pick(30)))); }
        if (dressed > 1) {
            if (pick(2)) it.works[PERM_ENCHANTMENT_SLOT] = works[pick(uint32(works.size()))]; if (pick(5) == 0) it.works[TEMP_ENCHANTMENT_SLOT] = works[pick(uint32(works.size()))];
            for (int i = 0; i < 3; ++i) if ((it.proto->Socket[i].Color || pick(12) == 0) && pick(5)) it.works[SOCK_ENCHANTMENT_SLOT + i] = gems[pick(uint32(gems.size()))];
            if (it.proto->socketBonus && pick(2)) it.works[BONUS_ENCHANTMENT_SLOT] = it.proto->socketBonus; if (pick(10) == 0) it.works[PRISMATIC_ENCHANTMENT_SLOT] = pick(2) ? 3717 : 3723;
        }
        if (it.proto->RandomSuffix && pick(2)) { auto e = sItemRandomSuffixStore.LookupEntry(1 + pick(90)); if (e) { it.random = -int32(e->ID); it.factor = 1 + pick(60); for (int i = 0; i < 5; ++i) it.works[PROP_ENCHANTMENT_SLOT_0 + i] = e->Enchantment[i]; } }
        else if (it.proto->RandomProperty && pick(2)) { auto e = sItemRandomPropertiesStore.LookupEntry(1 + pick(2100)); if (e) { it.random = int32(e->ID); for (int i = 0; i < 5; ++i) it.works[PROP_ENCHANTMENT_SLOT_0 + i] = e->Enchantment[i]; } }
        q.items.push_back(it);
    }
    q.skills[162] = uint32(std::max(1, int(q.level * 5) - int(pick(30)))); if (q.items.size() > 3 && pick(3)) q.skills[pick(2) ? 333 : 755] = pick(451);
    for (auto& i : q.items) if (i.slot == 17 && pick(4)) q.ammo = darts[pick(uint32(darts.size()))]->ItemId;
    // Shapes and stances, then auras of any kind, none that another would push off.
    static uint32 const druid[] = {768, 5487, 9634, 24858, 33891, 783}, warrior[] = {2457, 71, 2458}; uint32 shape = 0;
    if (q.cls == 11 && pick(4)) shape = druid[pick(6)]; if (q.cls == 1 && pick(2)) shape = warrior[pick(3)]; if (q.cls == 7 && pick(4) == 0) shape = 2645; if (q.cls == 5 && pick(3) == 0) shape = 15473;
    if (shape) { Aura a{manager.GetSpellInfo(shape), {}}; q.auras.push_back(a); }
    if (q.cls == 11 && pick(2)) { Aura a{manager.GetSpellInfo(16972 + (pick(2) ? 2 : 0)), {}}; q.auras.push_back(a); }
    uint32 count = pick(3) ? pick(9) : 0;
    for (uint32 i = 0; i < count; ++i) {
        SpellInfo const* s = spells[pick(uint32(spells.size()))]; bool bad = false;
        for (auto& a : q.auras) bad |= a.s->GetFirstRankSpell() == s->GetFirstRankSpell() || (a.s->GetSpellSpecific() == s->GetSpellSpecific() && s->GetSpellSpecific() != SPELL_SPECIFIC_NORMAL) || (a.s->SpellFamilyName == s->SpellFamilyName && a.s->SpellIconID == s->SpellIconID)
            || (manager.CheckSpellGroupStackRules(a.s, s) != SPELL_GROUP_STACK_RULE_DEFAULT && manager.CheckSpellGroupStackRules(a.s, s) != SPELL_GROUP_STACK_RULE_EXCLUSIVE_SAME_EFFECT);
        if (!bad) q.auras.push_back({s, {}});
    }
    for (auto& a : q.auras) for (int i = 0; i < 3; ++i) a.amount[i] = a.s->Effects[i].BasePoints + a.s->Effects[i].DieSides;
    return q;
}

static void write(FILE* f, Question const& q) {
    fprintf(f, "%u %u %u %u %u|", q.race, q.cls, q.level, q.ammo, q.flags); for (auto& s : q.skills) fprintf(f, "%u:%u ", s.first, s.second); fprintf(f, "|");
    for (auto& i : q.items) { fprintf(f, "%u:%u:%u:%d:%u", i.slot, i.proto->ItemId, i.broken, i.random, i.factor); for (int k = 0; k < 7; ++k) fprintf(f, ":%u", i.works[k]); fprintf(f, " "); } fprintf(f, "|");
    for (auto& a : q.auras) fprintf(f, "%u:%d:%d:%d ", a.s->Id, a.amount[0], a.amount[1], a.amount[2]); fprintf(f, "\n");
}

static void answer(Question& q) {
    static Player* old = nullptr; delete old; Player& p = *(old = new Player()); memset(p.m_uint32Values, 0, sizeof(p.m_uint32Values)); p.level = q.level; p.cls = q.cls; p.race = q.race; p.skills = q.skills;
    // As InitStatsForLevel leaves it.
    auto& b = births.levels[{q.cls, q.level}]; auto& r = births.races[q.race]; for (int i = 0; i < 5; ++i) { p.m_createStats[i] = float(uint32(b[2 + i] + r[i])); p.SetStat(Stats(i), int32(p.m_createStats[i])); } p.createHealth = b[0]; p.createMana = b[1];
    for (int i = 0; i < UNIT_MOD_END; ++i) { p.m_auraFlatModifiersGroup[i][BASE_VALUE] = 0; p.m_auraFlatModifiersGroup[i][TOTAL_VALUE] = 0; p.m_auraPctModifiersGroup[i][BASE_PCT] = 1; p.m_auraPctModifiersGroup[i][TOTAL_PCT] = 1; } p.m_auraPctModifiersGroup[UNIT_MOD_DAMAGE_OFFHAND][TOTAL_PCT] = 0.5f;
    for (int i = 0; i < BASEMOD_END; ++i) { p.m_auraBaseFlatMod[i] = 0; p.m_auraBasePctMod[i] = 1; }
    for (int i = 0; i < 3; ++i) p.SetFloatValue(UNIT_FIELD_BASEATTACKTIME + i, BASE_ATTACK_TIME); p.SetFloatValue(UNIT_MOD_CAST_SPEED, 1.0f); p.SetBaseWeaponDamage(BASE_ATTACK, MINDAMAGE, BASE_MINDAMAGE); p.SetBaseWeaponDamage(BASE_ATTACK, MAXDAMAGE, BASE_MAXDAMAGE); for (int i = 0; i < 7; ++i) p.SetFloatValue(PLAYER_FIELD_MOD_DAMAGE_DONE_PCT + i, 1.0f);
    p.m_canParry = q.flags & 1; p.m_canBlock = q.flags & 2; p.m_canDualWield = true; p.SetUInt32Value(PLAYER_AMMO_ID, q.ammo);
    for (auto& i : q.items) { p.m_items[i.slot] = &i; if (i.proto->Class != ITEM_CLASS_WEAPON && i.slot >= 15) continue; }
    std::list<AuraEffect> all; std::set<uint32> disarms; for (auto& a : q.auras) for (uint8 i = 0; i < 3; ++i) if (a.s->Effects[i].IsAura()) { disarms.insert(a.s->Effects[i].ApplyAuraName); all.push_back(AuraEffect{a.s, i, a.amount[i]}); if (a.s->Effects[i].ApplyAuraName == SPELL_AURA_MOD_SHAPESHIFT) p.form = uint32(a.s->Effects[i].MiscValue); }
    // Items first, as the weapon in hand decides what some auras do.
    for (auto& i : q.items) if (!i.broken) { p._ApplyItemBonuses(i.proto, i.slot, true); } for (auto& i : q.items) p.ApplyEnchantment(&i, true); p._ApplyAmmoBonuses(); p.InitDataForForm(true);
    p.m_canModifyStats = false; AuraApplication on{&p};
    for (auto& e : all) { p.byType[e.GetAuraType()].push_back(&e); auto t = e.GetAuraType(); if (t == SPELL_AURA_MOD_SKILL || t == SPELL_AURA_MOD_SKILL_TALENT) p.skillMore[e.GetMiscValue()] += e.amount; if (Handler h = handler(t)) (e.*h)(&on, AURA_EFFECT_HANDLE_REAL | AURA_EFFECT_HANDLE_STAT, true); }
    // As HandleAuraModDisarm does it.
    if (!p.IsInFeralForm() || p.form == FORM_GHOSTWOLF) { int h = 0; for (auto t : {SPELL_AURA_MOD_DISARM, SPELL_AURA_MOD_DISARM_OFFHAND, SPELL_AURA_MOD_DISARM_RANGED}) { if (disarms.count(t)) { if (p.m_items[15 + h]) p._ApplyWeaponDamage(15 + h, p.m_items[15 + h]->proto, nullptr, false); p.disarmed |= 1u << h; } ++h; } }
    for (int i = 0; i < 3; ++i) p.UpdateWeaponDependentAuras(WeaponAttackType(i));
    p.m_canModifyStats = true; p.UpdateAllStats(); for (int i = 0; i < 5; ++i) p.UpdateStatBuffMod(Stats(i));
    for (int i = 0; i < 25; ++i) p.UpdateRating(CombatRating(i)); p.UpdateAllStats(); p.UpdateMeleeHitChances(); p.UpdateRangedHitChances(); p.UpdateSpellHitChances(); p.UpdateDamagePhysical(OFF_ATTACK);
    // A little mana for a warrior with the right ring is left out: it does nothing but show.
    auto n = [&](uint16 i) { printf("%d ", p.GetInt32Value(i)); }; auto x = [&](float f) { printf("%.9gf ", f); }; auto d = [&](uint16 i, bool on = true) { printf("%.9gd ", on ? p.GetFloatValue(i) : 0.0f); }; auto t = [&](uint32 v) { printf("%ut ", std::max(v, 100u)); };
    for (int i = 0; i < 5; ++i) { n(UNIT_FIELD_STAT0 + i); } for (int i = 0; i < 5; ++i) { x(p.GetFloatValue(UNIT_FIELD_POSSTAT0 + i)); x(p.GetFloatValue(UNIT_FIELD_NEGSTAT0 + i)); } printf("%dr ", p.GetInt32Value(UNIT_FIELD_RESISTANCES)); for (int i = 1; i < 7; ++i) n(UNIT_FIELD_RESISTANCES + i); printf("%d ", std::max(1, p.GetInt32Value(UNIT_FIELD_MAXHEALTH))); if (b[1]) n(UNIT_FIELD_MAXPOWER1); else printf("0 "); printf("%u ", p.power == POWER_MANA ? 0 : p.GetUInt32Value(UNIT_FIELD_MAXPOWER1 + p.power));
    for (int i = 0; i < 2; ++i) { n(UNIT_FIELD_ATTACK_POWER + i * 3); n(UNIT_FIELD_ATTACK_POWER_MODS + i * 3); x(p.GetFloatValue(UNIT_FIELD_ATTACK_POWER_MULTIPLIER + i * 3)); }
    bool left = p.m_items[16] && !p.m_items[16]->broken && p.m_items[16]->proto->Class == ITEM_CLASS_WEAPON && !p.IsInFeralForm() && !(p.disarmed & 2); d(UNIT_FIELD_MINDAMAGE); d(UNIT_FIELD_MAXDAMAGE); d(UNIT_FIELD_MINOFFHANDDAMAGE, left); d(UNIT_FIELD_MAXOFFHANDDAMAGE, left); d(UNIT_FIELD_MINRANGEDDAMAGE); d(UNIT_FIELD_MAXRANGEDDAMAGE);
    t(uint32(p.GetFloatValue(UNIT_FIELD_BASEATTACKTIME))); t(left ? uint32(p.GetFloatValue(UNIT_FIELD_BASEATTACKTIME + 1)) : 2000); t(uint32(p.GetFloatValue(UNIT_FIELD_BASEATTACKTIME + 2))); x(p.GetFloatValue(UNIT_MOD_CAST_SPEED));
    for (int i = 0; i < 25; ++i) n(PLAYER_FIELD_COMBAT_RATING_1 + i); for (int i : {PLAYER_BLOCK_PERCENTAGE, PLAYER_DODGE_PERCENTAGE, PLAYER_PARRY_PERCENTAGE, PLAYER_CRIT_PERCENTAGE, PLAYER_OFFHAND_CRIT_PERCENTAGE, PLAYER_RANGED_CRIT_PERCENTAGE}) x(p.GetFloatValue(i)); for (int i = 0; i < 7; ++i) x(p.GetFloatValue(PLAYER_SPELL_CRIT_PERCENTAGE1 + i));
    n(PLAYER_EXPERTISE); n(PLAYER_OFFHAND_EXPERTISE); n(PLAYER_SHIELD_BLOCK); for (int i = 1; i < 7; ++i) n(PLAYER_FIELD_MOD_DAMAGE_DONE_POS + i); n(PLAYER_FIELD_MOD_HEALING_DONE_POS); n(PLAYER_FIELD_MOD_TARGET_RESISTANCE); n(PLAYER_FIELD_MOD_TARGET_PHYSICAL_RESISTANCE);
    x(p.GetFloatValue(UNIT_FIELD_POWER_REGEN_FLAT_MODIFIER)); x(p.GetFloatValue(UNIT_FIELD_POWER_REGEN_INTERRUPTED_FLAT_MODIFIER)); x(p.m_realDodge); x(p.m_realParry); x(p.GetMissPercentageFromDefence()); x(p.m_modMeleeHitChance); x(p.m_modRangedHitChance); x(p.m_modSpellHitChance);
    x(p.GetExpertiseDodgeOrParryReduction(BASE_ATTACK)); x(p.GetExpertiseDodgeOrParryReduction(OFF_ATTACK)); for (int i : {CR_CRIT_TAKEN_MELEE, CR_CRIT_TAKEN_RANGED, CR_CRIT_TAKEN_SPELL, CR_ARMOR_PENETRATION}) x(p.GetRatingBonusValue(CombatRating(i))); printf("%u\n", p.m_baseHealthRegen);
}

static void run(uint32 count, char const* path) {
    loadItems(); loadBirths();
    std::map<uint32, std::vector<ItemTemplate const*>> wear; std::vector<ItemTemplate const*> darts; std::vector<uint32> works, gems;
    std::map<uint32, std::vector<uint32>> where = {{1, {0}}, {2, {1}}, {3, {2}}, {16, {14}}, {5, {4}}, {20, {4}}, {4, {3}}, {19, {18}}, {6, {5}}, {7, {6}}, {8, {7}}, {9, {8}}, {10, {9}}, {11, {10, 11}}, {12, {12, 13}}, {13, {15, 16}}, {17, {15, 16}}, {21, {15}}, {22, {16}}, {14, {16}}, {23, {16}}, {15, {17}}, {25, {17}}, {26, {17}}, {28, {17}}};
    for (auto& i : things.all) { auto& t = i.second; if (t.Class == ITEM_CLASS_PROJECTILE) darts.push_back(&t); if ((t.Class != ITEM_CLASS_WEAPON && t.Class != ITEM_CLASS_ARMOR) || (t.Class == ITEM_CLASS_ARMOR && (t.InventoryType == INVTYPE_RANGED || t.InventoryType == INVTYPE_THROWN || t.InventoryType == INVTYPE_RANGEDRIGHT))) continue; auto w = where.find(t.InventoryType); if (w != where.end()) for (auto s : w->second) wear[s].push_back(&t); }
    for (auto e : sSpellItemEnchantmentStore) { bool shared = false; for (int i = 0; i < 3; ++i) shared |= (e->type[i] == 4 || e->type[i] == 5) && !e->amount[i]; if (shared) continue; auto g = things.GetItemTemplate(e->GemID); if (g && g->GemProperties) gems.push_back(e->ID); else works.push_back(e->ID); }
    std::set<uint32> kinds; for (uint32 t = 0; t < TOTAL_AURAS; ++t) if (handler(AuraType(t)) && t != SPELL_AURA_DUMMY) kinds.insert(t); kinds.insert(SPELL_AURA_MOD_SKILL); kinds.insert(SPELL_AURA_MOD_SKILL_TALENT); kinds.insert(SPELL_AURA_MOD_DISARM); kinds.insert(SPELL_AURA_MOD_DISARM_OFFHAND); kinds.insert(SPELL_AURA_MOD_DISARM_RANGED);
    auto spells = choices(kinds); fprintf(stderr, "%zu spells, %zu enchantments, %zu gems\n", spells.size(), works.size(), gems.size());
    FILE* f = fopen(path, "w"); dice = 20090; leastRoll = false;
    for (uint32 n = 0; n < count; ++n) { Question q = make(spells, wear, works, gems, darts, n); write(f, q); answer(q); }
    fclose(f);
}
}

int main(int, char** argv) {
    dbcDir = argv[1]; sqlDir = argv[2]; loadStores();
    sScalingStatDistributionStore.Load("ScalingStatDistribution.dbc", ScalingStatDistributionfmt); sScalingStatValuesStore.Load("ScalingStatValues.dbc", ScalingStatValuesfmt); sGemPropertiesStore.Load("GemProperties.dbc", GemPropertiesEntryfmt); sSpellItemEnchantmentConditionStore.Load("SpellItemEnchantmentCondition.dbc", SpellItemEnchantmentConditionfmt);
    { auto& s = sScalingStatValuesStore; std::vector<ScalingStatValuesEntry*> v; for (auto r : s) { if (v.size() <= r->Level) v.resize(r->Level + 1); v[r->Level] = r; } s.rows = v; }
    sItemRandomSuffixStore.Load("ItemRandomSuffix.dbc", ItemRandomSuffixfmt); sItemRandomPropertiesStore.Load("ItemRandomProperties.dbc", ItemRandomPropertiesfmt); sChrClassesStore.Load("ChrClasses.dbc", ChrClassesEntryfmt);
    sGtCombatRatingsStore.Load("gtCombatRatings.dbc", GtCombatRatingsfmt); sGtChanceToMeleeCritBaseStore.Load("gtChanceToMeleeCritBase.dbc", GtChanceToMeleeCritBasefmt); sGtChanceToMeleeCritStore.Load("gtChanceToMeleeCrit.dbc", GtChanceToMeleeCritfmt); sGtChanceToSpellCritBaseStore.Load("gtChanceToSpellCritBase.dbc", GtChanceToSpellCritBasefmt);
    sGtChanceToSpellCritStore.Load("gtChanceToSpellCrit.dbc", GtChanceToSpellCritfmt); sGtOCTClassCombatRatingScalarStore.Load("gtOCTClassCombatRatingScalar.dbc", GtOCTClassCombatRatingScalarfmt); sGtRegenMPPerSptStore.Load("gtRegenMPPerSpt.dbc", GtRegenMPPerSptfmt);
    manager.LoadSpellCooldownOverrides(); manager.LoadSpellInfoCorrections(); manager.LoadSpellRanks(); manager.LoadSpellSpecificAndAuraState(); manager.LoadSkillLineAbilityMap(); manager.LoadSpellInfoCustomAttributes(); manager.LoadSpellGroups(); manager.LoadSpellBonuses(); manager.LoadSpellGroupStackRules();
    // What each group of spells shares, of which only the strongest counts.
    for (auto const& g : std::map<uint32, std::unordered_set<uint32>>(manager.mSpellSameEffectStack.begin(), manager.mSpellSameEffectStack.end())) { printf("G %u", g.first); for (uint32 a : std::set<uint32>(g.second.begin(), g.second.end())) printf(" %u", a); printf("\n"); }
    sheet::run(uint32(atoi(argv[3])), argv[4]);
}
