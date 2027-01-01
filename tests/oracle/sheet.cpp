// AzerothCore's own character sheet: `tools/oracle` picks out of StatSystem.cpp, Player.cpp,
// PlayerUpdates.cpp, PlayerStorage.cpp, Unit.cpp, Item.cpp and SpellAuraEffects.cpp what adds up a
// player's gear, enchantments and auras, as it stands. This file makes characters up, dresses them in
// real items and puts real spells' auras on them, and writes both: the questions for `lab sheet`, and
// what AzerothCore answers.
//
//   oracle-sheet DBC CONTENT COUNT QUESTIONS > ANSWERS
//
// With a fifth word it sets two of them, or creatures, against each other: `blows` has one swing a weapon at
// the other, `spells` has it cast one, on the same dice as the lab's. `gear` has what one wears keep spells up
// and set them off with a blow of each hand.
#define main spell_main
#include "spell.cpp"
#undef main
#undef LOG_ERROR
#define LOG_ERROR(...) ((void)0)

static Store<ScalingStatDistributionEntry> sScalingStatDistributionStore; static Store<ScalingStatValuesEntry> sScalingStatValuesStore; static Store<ItemSetEntry> sItemSetStore; static Store<GemPropertiesEntry> sGemPropertiesStore; static Store<SpellItemEnchantmentConditionEntry> sSpellItemEnchantmentConditionStore;
static Store<ItemRandomSuffixEntry> sItemRandomSuffixStore; static Store<ItemRandomPropertiesEntry> sItemRandomPropertiesStore; static Store<RandomPropertiesPointsEntry> sRandomPropertiesPointsStore; static Store<ChrClassesEntry> sChrClassesStore;
static Store<GtCombatRatingsEntry> sGtCombatRatingsStore; static Store<GtChanceToMeleeCritBaseEntry> sGtChanceToMeleeCritBaseStore; static Store<GtChanceToMeleeCritEntry> sGtChanceToMeleeCritStore; static Store<GtChanceToSpellCritBaseEntry> sGtChanceToSpellCritBaseStore;
static Store<GtChanceToSpellCritEntry> sGtChanceToSpellCritStore; static Store<GtOCTClassCombatRatingScalarEntry> sGtOCTClassCombatRatingScalarStore; static Store<GtRegenMPPerSptEntry> sGtRegenMPPerSptStore;

SpellGroupStackRule ruleOf(SpellGroup g) { auto i = manager.mSpellGroupStack.find(g); return i == manager.mSpellGroupStack.end() ? SPELL_GROUP_STACK_RULE_DEFAULT : i->second; }

namespace sheet {
#include "sheet_types.inc"
#include "ItemTemplate.h"
#include "UpdateFields.h"
#include "sheet_enums.inc"

class Player; class Creature; class AuraEffect; class Item; class Unit; struct Guardian { void UpdateAttackPowerAndDamage() {} };
struct Everything {
#define GRANT(f) template <class... A> bool f(A&&...) { return true; }
    GRANT(OnPlayerCanCastItemCombatSpell) GRANT(OnCastItemCombatSpell) GRANT(OnPlayerCanApplyEquipSpell) GRANT(CanItemApplyEquipSpell)
    template <class... A> bool OnPlayerCanApplyEnchantment(A&&...) { return true; } template <class... A> bool OnPlayerCanArmorDamageModifier(A&&...) { return true; }
#define SILENT(f) template <class... A> void f(A&&...) {}
    SILENT(OnPlayerAfterUpdateMaxHealth) SILENT(OnPlayerAfterUpdateMaxPower) SILENT(OnPlayerBeforeUpdateAttackPowerAndDamage) SILENT(OnPlayerAfterUpdateAttackPowerAndDamage) SILENT(OnPlayerCustomScalingStatValueBefore) SILENT(OnPlayerCustomScalingStatValue)
    SILENT(OnPlayerApplyItemModsBefore) SILENT(OnPlayerApplyWeaponDamage) SILENT(OnPlayerGetFeralApBonus) SILENT(OnPlayerApplyEnchantmentItemModsBefore) SILENT(OnPlayerApplyAmmoBonuses) SILENT(ModifyMeleeDamage) SILENT(OnBeforeRollMeleeOutcomeAgainst) SILENT(ModifySpellDamageTaken) template <class... A> bool OnSpellHealingBonusTakenNegativeModifiers(A&&...) { return false; }
} static hooks, *sScriptMgr = &hooks;
struct { template <class T> T GetOption(char const*, T v) { return v; } } static config, *sConfigMgr = &config;
struct { std::map<uint32, ItemTemplate> all; ItemTemplate const* GetItemTemplate(uint32 id) { auto i = all.find(id); return i == all.end() ? nullptr : &i->second; } } static things, *sObjectMgr = &things;
#include "sheet_worn.inc"
struct Rules { SpellEnchantProcEntry const* GetSpellEnchantProcEvent(uint32) const; SpellInfo const* GetSpellInfo(uint32 id) { return manager.GetSpellInfo(id); } SpellSpellGroupMapBounds GetSpellSpellGroupMapBounds(uint32 id) const { return manager.GetSpellSpellGroupMapBounds(id); } SpellGroupStackRule GetSpellGroupStackRule(SpellGroup g) { return ruleOf(g); }
    bool IsSpellMemberOfSpellGroup(uint32 id, SpellGroup g) { return manager.IsSpellMemberOfSpellGroup(id, g); } SameEffectStackMap& mSpellSameEffectStack = manager.mSpellSameEffectStack;
    SpellBonusEntry const* GetSpellBonusData(uint32 id) const { return manager.GetSpellBonusData(id); } uint32 GetFirstSpellInChain(uint32 id) const { return manager.GetFirstSpellInChain(id); } uint32 GetNextSpellInChain(uint32 id) const { return manager.GetNextSpellInChain(id); }
    bool AddSameEffectStackRuleSpellGroups(SpellInfo const*, uint32, int32, std::map<SpellGroup, int32>&) const; } static judge, *sSpellMgr = &judge;
typedef Rules SpellMgr;
static std::map<uint32, SpellEnchantProcEntry> strikes; SpellEnchantProcEntry const* Rules::GetSpellEnchantProcEvent(uint32 id) const { auto i = strikes.find(id); return i == strikes.end() ? nullptr : &i->second; }

class Unit; typedef uint64 ObjectGuid; enum { NOBODY = 0 };
// An aura with its effects, as one spell left it.
struct Cast { SpellInfo const* s; int32 amount[3]; uint32 by = 0; };
struct Aura { SpellInfo const* s; uint64 caster; AuraEffect* e[3]; Unit* on = nullptr; void Remove(AuraRemoveMode); bool IsUsingCharges() const { return false; } int GetCharges() const { return 0; } uint8 GetStackAmount() const { return 1; } uint64 GetCasterGUID() const { return caster; } uint64 GetCastItemGUID() const { return 0; } AuraEffect* GetEffect(uint8 i) const { return e[i]; } SpellInfo const* GetSpellInfo() const { return s; } };
struct AuraApplication { Unit* target; Aura const* base = nullptr; Unit* GetTarget() const { return target; } Aura const* GetBase() const { return base; } bool HasEffect(uint8 i) const { return base->e[i]; } };
struct Spell { std::set<Aura const*> m_appliedMods; bool IsNextMeleeSwingSpell() const { return true; } };
struct SpellModifier : ::SpellModifier { SpellModType type; int32 value; Aura* ownerAura = nullptr; };
struct Worn { uint32 at, id; };
class AuraEffect {
public:
    SpellInfo const* s; uint8 i; int32 amount; Aura* base = nullptr; Aura* GetBase() const { return base; } uint64 GetCasterGUID() const { return base->caster; } bool HasSpellClassMask() const { return bool(s->Effects[i].SpellClassMask); } uint8 m_effIndex = i; bool IsAffectedOnSpell(SpellInfo const*) const; float CalcPeriodicCritChance(Unit const*, Unit const*) const;
    int32 GetAmount() const { return amount; } void SetAmount(int32 n) { amount = n; } int32 GetMiscValue() const { return s->Effects[i].MiscValue; } int32 GetMiscValueB() const { return s->Effects[i].MiscValueB; } SpellInfo const* GetSpellInfo() const { return s; } uint8 GetEffIndex() const { return i; }
    AuraType GetAuraType() const { return AuraType(s->Effects[i].ApplyAuraName); } uint32 GetId() const { return s->Id; }
    SpellInfo const* m_spellInfo = s;
#include "sheet_handlers_decl.inc"
};
enum { AURA_EFFECT_HANDLE_REAL = 1, AURA_EFFECT_HANDLE_SEND_FOR_CLIENT = 2, AURA_EFFECT_HANDLE_CHANGE_AMOUNT = 4, AURA_EFFECT_HANDLE_CHANGE_AMOUNT_MASK = 5, AURA_EFFECT_HANDLE_STAT = 8, AURA_EFFECT_HANDLE_CHANGE_AMOUNT_SEND_FOR_CLIENT_MASK = 7, AURA_EFFECT_HANDLE_SKILL = 16 };
class Item {
public:
    ItemTemplate const* proto; uint8 slot = 0; int32 random = 0; uint32 factor = 0; uint32 works[MAX_ENCHANTMENT_SLOT] = {}; bool broken = false;
    ItemTemplate const* GetTemplate() const { return proto; } bool IsBroken() const { return broken; } bool IsEquipped() const { return true; } uint8 GetSlot() const { return slot; } uint32 GetEnchantmentId(EnchantmentSlot s) const { return works[s]; } int32 GetItemRandomPropertyId() const { return random; }
    uint32 GetEnchantmentCharges(EnchantmentSlot) const { return 0; } void SetEnchantmentCharges(EnchantmentSlot, uint32) {} void ClearEnchantment(EnchantmentSlot) {}
    uint32 GetItemSuffixFactor() const { return factor; } uint32 GetSkill() { return proto->GetSkill(); } uint32 GetEnchantmentDuration(EnchantmentSlot) const { return 0; } uint64 GetGUID() const { return 0; } bool HasSocket() const { return works[SOCK_ENCHANTMENT_SLOT] || works[SOCK_ENCHANTMENT_SLOT_2] || works[SOCK_ENCHANTMENT_SLOT_3] || works[PRISMATIC_ENCHANTMENT_SLOT] || proto->Socket[0].Color || GetEnchantmentId(PRISMATIC_ENCHANTMENT_SLOT); }
    bool IsFitToSpellRequirements(SpellInfo const*) const;
};
struct CalcDamageInfo; struct SpellNonMeleeDamage;
#include "sheet_blow.inc"
struct Kind { uint32 family = 0, type = 7, type_flags = 0, flags_extra = 0, school = 0; float BaseVariance = 1, RangeVariance = 1, DamageModifier = 1; std::array<int32, 7> resistance = {}; uint32 immuneSchools = 0, rank = 0, type_ = 0; };
struct Mind { void OnCalculateMeleeDamageReceived(uint32&, Unit*) {} void OnCalculateSpellDamageReceived(int32&, Unit*) {} };
class Unit {
public:
    bool human = true, casting = false, sitting = false; uint64 guid = 0; uint32 entry = 0; float x = 0, o = 0; Player* owner = nullptr; std::multimap<uint32, uint32> m_spellImmune[MAX_SPELL_IMMUNITY]; Spell* m_currentSpells[4] = {}; bool instant = false; uint32 healthPct = 100; std::multimap<uint32, AuraApplication*> m_appliedAuras; typedef std::multimap<uint32, AuraApplication*> AuraApplicationMap; typedef std::pair<AuraApplicationMap::const_iterator, AuraApplicationMap::const_iterator> AuraApplicationMapBounds; AuraApplicationMap const& GetAppliedAuras() const { return m_appliedAuras; }
    MeleeHitOutcome RollMeleeOutcomeAgainst(Unit const*, WeaponAttackType) const; MeleeHitOutcome RollMeleeOutcomeAgainst(Unit const*, WeaponAttackType, int32, int32, int32, int32, int32) const; bool HealthAbovePct(int32 p) const { return int32(healthPct) > p; } bool HealthBelowPct(int32 p) const { return int32(healthPct) < p; } bool HasAura(uint32 id) const { return m_appliedAuras.count(id); } bool HasAura(uint32 id, uint64 by) const { auto r = m_appliedAuras.equal_range(id); for (auto i = r.first; i != r.second; ++i) if (i->second->base->caster == by) return true; return false; } bool IsTotem() const { return false; } bool IsSitState() const { return sitting; } uint8 getStandState() const { return 0; } void* FindCurrentSpellBySpellId(uint32) const { return nullptr; } bool CanInstantCast() const { return instant; }
    AuraEffect* GetAuraEffect(uint32, uint8, ObjectGuid = 0) const; AuraEffect* GetAuraEffectOfRankedSpell(uint32, uint8, ObjectGuid = 0) const; AuraEffect* GetAuraEffect(AuraType, SpellFamilyNames, uint32, uint8) const; AuraEffect* GetAuraEffect(AuraType, SpellFamilyNames, uint32, uint32, uint32, ObjectGuid = 0) const; AuraEffect* GetDummyAuraEffect(SpellFamilyNames n, uint32 icon, uint8 i) const { return GetAuraEffect(SPELL_AURA_DUMMY, n, icon, i); }
    uint32 GetDiseasesByCaster(uint64 g) const { uint32 n = 0; for (auto t : {SPELL_AURA_PERIODIC_DAMAGE, SPELL_AURA_LINKED}) for (auto e : byType[t]) n += e->GetSpellInfo()->Dispel == DISPEL_DISEASE && e->GetCasterGUID() == g; return n; } bool HasAuraWithMechanic(uint64 m) const { for (auto& a : m_appliedAuras) { if (a.second->base->s->Mechanic && (m & (1ull << a.second->base->s->Mechanic))) return true; for (auto& e : a.second->base->s->Effects) if (e.Effect && e.Mechanic && (m & (1ull << e.Mechanic))) return true; } return false; }
    bool HasAttackerSpellCritChanceAura() const { return HasAuraType(SPELL_AURA_MOD_ATTACKER_SPELL_CRIT_CHANCE); }
    float GetMeleeCritChanceReduction() const { return GetCombatRatingReduction(CR_CRIT_TAKEN_MELEE); } float GetRangedCritChanceReduction() const { return GetCombatRatingReduction(CR_CRIT_TAKEN_RANGED); } float GetSpellCritChanceReduction() const { return GetCombatRatingReduction(CR_CRIT_TAKEN_SPELL); }
    uint32 GetMeleeCritDamageReduction(uint32 d) const { return GetCombatRatingDamageReduction(CR_CRIT_TAKEN_MELEE, 2.2f, 33.0f, d); } uint32 GetRangedCritDamageReduction(uint32 d) const { return GetCombatRatingDamageReduction(CR_CRIT_TAKEN_RANGED, 2.2f, 33.0f, d); } uint32 GetSpellCritDamageReduction(uint32 d) const { return GetCombatRatingDamageReduction(CR_CRIT_TAKEN_SPELL, 2.2f, 33.0f, d); }
    uint32 GetMeleeDamageReduction(uint32 d) const { return GetCombatRatingDamageReduction(CR_CRIT_TAKEN_MELEE, 2.0f, 100.0f, d); } uint32 GetRangedDamageReduction(uint32 d) const { return GetCombatRatingDamageReduction(CR_CRIT_TAKEN_RANGED, 2.0f, 100.0f, d); } uint32 GetSpellDamageReduction(uint32 d) const { return GetCombatRatingDamageReduction(CR_CRIT_TAKEN_SPELL, 2.0f, 100.0f, d); }
   
    std::multimap<AuraStateType, AuraApplication*> m_auraStateAuras; typedef std::multimap<AuraStateType, AuraApplication*> AuraStateAurasMap; typedef std::pair<AuraStateAurasMap::const_iterator, AuraStateAurasMap::const_iterator> AuraStateAurasMapBounds; typedef std::multimap<uint32, uint32> SpellImmuneContainer;
    typedef std::list<AuraEffect*> AuraEffectList;
    union { int32 m_int32Values[PLAYER_END]; uint32 m_uint32Values[PLAYER_END]; float m_floatValues[PLAYER_END]; };
    AuraEffectList byType[TOTAL_AURAS]; uint32 level = 1, cls = 1, race = 1, form = 0, disarmed = 0; bool m_canModifyStats = false; Powers power = POWER_MANA; uint32 createHealth = 1, createMana = 0; float m_createStats[MAX_STATS];
    float m_auraFlatModifiersGroup[UNIT_MOD_END][MODIFIER_TYPE_FLAT_END], m_auraPctModifiersGroup[UNIT_MOD_END][MODIFIER_TYPE_PCT_END], m_weaponDamage[MAX_ATTACK][MAX_WEAPON_DAMAGE_RANGE][MAX_ITEM_PROTO_DAMAGES] = {}; float m_modAttackSpeedPct[3] = {1, 1, 1}; int32 m_attackTimer[3] = {};
    float m_modMeleeHitChance = 0, m_modRangedHitChance = 0, m_modSpellHitChance = 0, m_baseSpellCritChance = 0; bool m_canDualWield = false;
    uint8 getLevelForTarget(Unit const*) const; uint32 GetUnitMeleeSkill(Unit const* t = nullptr) const { return (t ? getLevelForTarget(t) : GetLevel()) * 5; } bool IsControlledByPlayer() const { return human || owner; } bool IsPlayer() const { return human; } bool IsCreature() const { return !human; } bool IsPet() const { return owner; } bool IsVehicle() const { return false; } bool CanApplyResilience() const { return human || owner; }
    Creature* ToCreature(); Creature const* ToCreature() const; Unit* GetOwner() const; ObjectGuid GetOwnerGUID() const; Player* GetSpellModOwner() const; std::list<AuraEffect> mine; std::list<Aura> held; std::list<AuraApplication> apps; std::list<SpellModifier> mods; void bear(std::vector<struct Cast> const&, uint64 other); Mind* GetAI() const { return nullptr; } uint32 GetEntry() const { return entry; } virtual SpellSchoolMask GetMeleeDamageSchoolMask(WeaponAttackType = BASE_ATTACK, uint8 = 0) const = 0; virtual uint32 GetShieldBlockValue() const = 0;
    uint32 GetCreatureTypeMask() const { uint32 t = GetCreatureType(); return t >= 1 ? 1 << (t - 1) : 0; } bool HasIgnoreHitDirectionAura() const { return HasAuraType(SPELL_AURA_IGNORE_HIT_DIRECTION); } bool HasIgnoreTargetResistModifiersAura() const { return HasAuraType(SPELL_AURA_MOD_IGNORE_TARGET_RESIST_MODIFIERS); } bool HasInArc(float, Unit const* t) const { return (t->x - x) * std::cos(o) >= 0; } bool IsNonMeleeSpellCast(bool, bool, bool) const { return casting; } bool HasUnitState(uint32 s) const { return HasAuraType(SPELL_AURA_MOD_STUN) || s != UNIT_STATE_STUNNED && (HasAuraType(SPELL_AURA_MOD_CONFUSE) || HasAuraType(SPELL_AURA_MOD_FEAR)); }
    static bool IsImmuneMaskFully(SpellSchoolMask a, SpellSchoolMask b) { return (a & b) == b; } bool IsImmunedToDamage(SpellSchoolMask) const; bool HasFlag(uint16 i, uint32 f) const { return GetUInt32Value(i) & f; } uint32 GetResistance(SpellSchools s) const { return GetInt32Value(UNIT_FIELD_RESISTANCES + s); } bool HasWeapon(WeaponAttackType) const { return false; } bool HasWeaponForAttack(WeaponAttackType) const { return true; }
    bool IsAlive() const { return true; } Player* ToPlayer(); Player const* ToPlayer() const; bool CanModifyStats() const { return m_canModifyStats; } void SetCanModifyStats(bool b) { m_canModifyStats = b; }
    uint8 GetLevel() const { return uint8(level); } uint8 getClass() const { return uint8(cls); } uint32 getClassMask() const { return 1u << (cls - 1); } bool IsClass(Classes c, ClassContext) const { return cls == uint32(c); } uint16 GetMaxSkillValueForLevel(Unit const* t = nullptr) const { return uint16(GetUnitMeleeSkill(t)); }
    ShapeshiftForm GetShapeshiftForm() const { return ShapeshiftForm(form); } bool IsInFeralForm() const { return form == FORM_CAT || form == FORM_BEAR || form == FORM_DIREBEAR || form == FORM_GHOSTWOLF; } bool IsAttackSpeedOverridenShapeShift() const; Powers getPowerType() const { return power; } void setPowerType(Powers p) { power = p; }
    bool CanUseAttackType(WeaponAttackType t) const { return !(disarmed & (1 << t)); } virtual bool HasOffhandWeaponForAttack() const { return false; } std::string GetName() const { return ""; } struct Guid { uint64 v; std::string ToString() const { return ""; } operator uint64() const { return v; } }; Guid GetGUID() const { return {guid}; }
    int32 GetInt32Value(uint16 i) const { return m_int32Values[i]; } uint32 GetUInt32Value(uint16 i) const { return m_uint32Values[i]; } float GetFloatValue(uint16 i) const { return m_floatValues[i]; }
    void SetInt32Value(uint16 i, int32 v) { m_int32Values[i] = v; } void SetUInt32Value(uint16 i, uint32 v) { m_uint32Values[i] = v; } void SetFloatValue(uint16 i, float v) { m_floatValues[i] = v; } void SetUInt16Value(uint16, uint8, uint16) {}
    void SetStatFloatValue(uint16 i, float v) { if (v < 0) v = 0.0f; SetFloatValue(i, v); } void SetStatInt32Value(uint16 i, int32 v) { if (v < 0) v = 0; SetUInt32Value(i, uint32(v)); }
    void ApplyModUInt32Value(uint16 i, int32 v, bool a) { int32 c = GetUInt32Value(i); c += a ? v : -v; if (c < 0) c = 0; SetUInt32Value(i, c); } void ApplyModInt32Value(uint16 i, int32 v, bool a) { int32 c = GetInt32Value(i); c += a ? v : -v; SetInt32Value(i, c); }
    void ApplyModSignedFloatValue(uint16 i, float v, bool a) { float c = GetFloatValue(i); c += a ? v : -v; SetFloatValue(i, c); }
    float GetStat(Stats s) const { return float(GetUInt32Value(UNIT_FIELD_STAT0 + s)); } void SetStat(Stats s, int32 v) { SetStatInt32Value(UNIT_FIELD_STAT0 + s, v); } float GetCreateStat(Stats s) const { return m_createStats[s]; } uint32 GetArmor() const { return GetInt32Value(UNIT_FIELD_RESISTANCES); } void SetArmor(int32 v) { SetStatInt32Value(UNIT_FIELD_RESISTANCES, v); }
    void SetResistance(SpellSchools s, int32 v) { SetStatInt32Value(UNIT_FIELD_RESISTANCES + s, v); } uint32 GetCreateHealth() const { return createHealth; } uint32 GetCreatePowers(Powers p) const { switch (p) { case POWER_MANA: return createMana; case POWER_RAGE: return 1000; case POWER_FOCUS: return 0; case POWER_ENERGY: return 100; case POWER_RUNIC_POWER: return 1000; default: return 0; } }
    void SetMaxHealth(uint32 v) { if (!v) v = 1; SetUInt32Value(UNIT_FIELD_MAXHEALTH, v); } void SetMaxPower(Powers p, uint32 v) { SetStatInt32Value(UNIT_FIELD_MAXPOWER1 + p, v); } uint32 GetMaxHealth() const { return GetUInt32Value(UNIT_FIELD_MAXHEALTH); } uint32 GetHealth() const { return 0; } void SetHealth(uint32) {} void ModifyHealth(int32) {} float GetHealthPct() const { return 0; }
    void SetInstantCast(bool b) { instant = b; } Guardian* GetGuardianPet() const { return nullptr; }
    uint32 GetAttackTime(WeaponAttackType att) const { return (uint32)(GetFloatValue(UNIT_FIELD_BASEATTACKTIME + att) / m_modAttackSpeedPct[att] + 0.01f); } void SetAttackTime(WeaponAttackType att, uint32 v) { SetFloatValue(UNIT_FIELD_BASEATTACKTIME + att, v * m_modAttackSpeedPct[att]); }
    void SetBaseWeaponDamage(WeaponAttackType t, WeaponDamageRange r, float v, uint8 i = 0) { m_weaponDamage[t][r][i] = v; }
    AuraEffectList const& GetAuraEffectsByType(AuraType t) const { return byType[t]; } bool HasAuraType(AuraType t) const { return !byType[t].empty(); } bool HasAuraTypeWithMiscvalue(AuraType t, int32 m) const { for (auto e : byType[t]) if (e->GetMiscValue() == m) return true; return false; }
    uint32 m_removedAurasCount = 0, angered = 0; void ModifyPower(Powers, int32 n) { angered = uint32(n); }
    void CastSpell(...) {} void CastCustomSpell(...) {} void RemoveAurasDueToItemSpell(...) {} void RemoveAurasDueToSpell(...) {} bool ready[3] = {}; bool isAttackReady(WeaponAttackType t) const { return ready[t]; }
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
    uint16 GetSkillValue(uint32 s) const { auto i = skills.find(s); if (!s || i == skills.end()) return 0; auto m = skillMore.find(s); int32 v = int32(i->second) + (m == skillMore.end() ? 0 : m->second); return v < 0 ? 0 : v; } uint16 GetMaxSkillValue(uint32 s) const { if (!s || !skills.count(s)) return 0; auto m = skillMore.find(s); return uint16(std::max(0, int32(level * 5) + (m == skillMore.end() ? 0 : m->second))); }
    Item* GetItemByPos(uint8, uint8 s) const { return s < 19 ? m_items[s] : nullptr; } Item* GetUseableItemByPos(uint8, uint8 s) const { if (s >= 19) return nullptr; if (s >= 15 && !CanUseAttackType(GetAttackBySlot(s))) return nullptr; return m_items[s]; }
    static WeaponAttackType GetAttackBySlot(uint8 s) { return s == 15 ? BASE_ATTACK : s == 16 ? OFF_ATTACK : s == 17 ? RANGED_ATTACK : MAX_ATTACK; }
    // Whatever something worn casts, with what it is worth where a suffix says so.
    struct Done { uint32 spell; Item const* by; int32 points; bool self; }; std::vector<Done> done; std::vector<ItemSetEffect*> ItemSetEff; bool shiv = false; ~Player() { for (auto e : ItemSetEff) delete e; }
    bool FindCurrentSpellBySpellId(uint32) const { return shiv; }
    void CastSpell(Unit* t, SpellInfo const* s, bool, Item* by = nullptr) { done.push_back({s->Id, by, 0, t == this}); } void CastSpell(Unit* t, uint32 id, bool, Item* by = nullptr) { if (manager.GetSpellInfo(id)) done.push_back({id, by, 0, t == this}); }
    void CastSpell(Unit* t, SpellInfo const* s, TriggerCastFlags, Item* by = nullptr) { CastSpell(t, s, true, by); } void CastSpell(Unit* t, uint32 id, TriggerCastFlags, Item* by = nullptr) { CastSpell(t, id, true, by); }
    void CastCustomSpell(Unit* t, uint32 id, int32 const* points, int32 const*, int32 const*, bool, Item* by) { if (manager.GetSpellInfo(id)) done.push_back({id, by, *points, t == this}); }
    void AddEnchantmentDuration(...) {} void UpdateEquipSpellsAtFormChange() {} void UpdateRuneRegen(int) {} void UpdateEnergyRegen() {} std::vector<SpellModifier*> m_spellMods[MAX_SPELLMOD]; Spell* m_spellModTakingSpell = nullptr; bool HasSpellModApplied(SpellModifier*, Spell*) { return true; } void ApplyModToSpell(SpellModifier*, Spell*) {} template <class T> void ApplySpellMod(uint32, SpellModOp, T&, Spell* = nullptr, bool = false); bool IsAffectedBySpellmod(SpellInfo const*, SpellModifier*, Spell* = nullptr); int32 GetSpellPenetrationItemMod() const { return m_spellPenetrationItemMod; } bool HasOffhandWeaponForAttack() const override { return CanUseAttackType(OFF_ATTACK) && GetWeaponForAttack(OFF_ATTACK, true); } SpellSchoolMask GetMeleeDamageSchoolMask(WeaponAttackType = BASE_ATTACK, uint8 = 0) const override; float GetRealDodge() const { return m_realDodge; } float GetRealParry() const { return m_realParry; }
#include "sheet_player_decl.inc"
};
class Creature : public Unit {
public:
    Kind kind; Creature() { human = false; } Kind const* GetCreatureTemplate() const { return &kind; } bool isWorldBoss() const { return (kind.type_flags & CREATURE_TYPE_FLAG_BOSS_MOB) && !IsPet(); } bool HasFlagsExtra(uint32 f) const { return kind.flags_extra & f; } /* Creature.cpp: CREATURE_FLAG_EXTRA_USE_OFFHAND_ATTACK lets it strike with both. */ bool HasOffhandWeaponForAttack() const override { return HasFlagsExtra(0x800); } bool IsTotem() const { return false; } bool IsEvadingAttacks() const { return false; } bool IsGuardian() const { return owner; } bool IsTrigger() const { return false; } float GetSpellDamageMod(int32) const { return 1.0f; }
    uint32 GetShieldBlockValue() const override { return GetLevel() / 2; } SpellSchoolMask GetMeleeDamageSchoolMask(WeaponAttackType = BASE_ATTACK, uint8 = 0) const override { return SpellSchoolMask(1 << kind.school); }
    bool UpdateStats(Stats) override; bool UpdateAllStats() override; void UpdateResistances(uint32) override; void UpdateArmor() override; void UpdateMaxHealth() override; void UpdateMaxPower(Powers) override; void UpdateAttackPowerAndDamage(bool = false) override; void CalculateMinMaxDamage(WeaponAttackType, bool, bool, float&, float&, uint8 = 0) override;
};
Player* Unit::ToPlayer() { return human ? static_cast<Player*>(this) : nullptr; } Player const* Unit::ToPlayer() const { return human ? static_cast<Player const*>(this) : nullptr; } Creature* Unit::ToCreature() { return human ? nullptr : static_cast<Creature*>(this); } Creature const* Unit::ToCreature() const { return human ? nullptr : static_cast<Creature const*>(this); }
Unit* Unit::GetOwner() const { return owner; } ObjectGuid Unit::GetOwnerGUID() const { return owner ? owner->guid : 0; } Player* Unit::GetSpellModOwner() const { return human ? const_cast<Player*>(static_cast<Player const*>(this)) : owner; }
// As WorldObject, Creature and Unit have it in their headers.
uint8 Unit::getLevelForTarget(Unit const* t) const { return !human && ToCreature()->isWorldBoss() ? uint8(std::min(t->GetLevel() + 3, 255)) : GetLevel(); }
static uint32 GetItemEnchantMod(int32) { return 0; } static int32 CalculateSpellDamage(Unit const*, SpellInfo const* s, uint8 i) { return s->Effects[i].BasePoints + s->Effects[i].DieSides; }

enum { RATE_POWER_RAGE_INCOME = 99 }; struct { float getRate(int r) { return r == RATE_POWER_RAGE_INCOME ? 1.0f : float(world.getRate(r)); } bool getBoolConfig(int c) { return world.getBoolConfig(c); } } static fury;
void Aura::Remove(AuraRemoveMode) { ++on->m_removedAurasCount; for (auto x : e) if (x) on->byType[x->GetAuraType()].remove(x); }
#define sWorld (&fury)
#include "sheet_picked.inc"
#undef sWorld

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
        for (int i = 0; i < 5; ++i) { auto k = std::to_string(i + 1); t.Spells[i].SpellId = int32(n("spellid_" + k)); t.Spells[i].SpellTrigger = uint32(n("spelltrigger_" + k)); t.Spells[i].SpellPPMRate = x("spellppmRate_" + k); } t.ItemSet = uint32(n("itemset"));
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

struct Question { uint32 race, cls, level, ammo = 0, flags = 0; std::map<uint32, uint32> skills; std::vector<Item> items; std::vector<Cast> auras; };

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

// The set that whoever is dressed next has a liking for.
static uint32 liked = 0;
static Question make(std::vector<SpellInfo const*> const& spells, std::map<uint32, std::vector<ItemTemplate const*>> const& wear, std::vector<uint32> const& works, std::vector<uint32> const& gems, std::vector<ItemTemplate const*> const& darts, uint32 n) {
    Question q; auto k = births.kinds[pick(uint32(births.kinds.size()))]; q.race = k.first; q.cls = k.second; q.level = n % 4 == 0 ? 80 : 1 + pick(80); if (q.cls == 6 && q.level < 55) q.level = 55 + pick(26);
    q.flags = pick(8); q.skills[95] = uint32(std::max(1, int(q.level * 5) - int(pick(4) * pick(12)))); uint32 dressed = pick(4);
    for (uint32 slot = 0; slot < 19; ++slot) {
        if (slot == 3 || slot == 18 || (dressed == 0 && slot != 15) || pick(8) == 0) continue;
        auto& list = wear.at(slot); Item it; it.proto = nullptr;
        if (liked) for (auto p : list) if (p->ItemSet == liked && pick(4)) it.proto = p;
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
    if (shape) { Cast a{manager.GetSpellInfo(shape), {}}; q.auras.push_back(a); }
    if (q.cls == 11 && pick(2)) { Cast a{manager.GetSpellInfo(16972 + (pick(2) ? 2 : 0)), {}}; q.auras.push_back(a); }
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

static void write(FILE* f, Question const& q, char const* end = "\n") {
    fprintf(f, "%u %u %u %u %u|", q.race, q.cls, q.level, q.ammo, q.flags); for (auto& s : q.skills) fprintf(f, "%u:%u ", s.first, s.second); fprintf(f, "|");
    for (auto& i : q.items) { fprintf(f, "%u:%u:%u:%d:%u", i.slot, i.proto->ItemId, i.broken, i.random, i.factor); for (int k = 0; k < 7; ++k) fprintf(f, ":%u", i.works[k]); fprintf(f, " "); } fprintf(f, "|");
    for (auto& a : q.auras) { fprintf(f, "%u:%d:%d:%d", a.s->Id, a.amount[0], a.amount[1], a.amount[2]); fprintf(f, a.by ? ":1 " : " "); } fprintf(f, "%s", end);
}

// Puts auras on: one's own, or `other`'s.
void Unit::bear(std::vector<Cast> const& all, uint64 other) {
    for (auto& a : all) {
        held.push_back(Aura{a.s, a.by ? other : guid, {}}); Aura* h = &held.back(); h->on = this; apps.push_back(AuraApplication{this, h}); m_appliedAuras.insert({a.s->Id, &apps.back()});
        for (uint8 i = 0; i < 3; ++i) if (a.s->Effects[i].IsAura()) { mine.push_back(AuraEffect{a.s, i, a.amount[i], h}); h->e[i] = &mine.back(); }
        if (AuraStateType t = a.s->GetAuraState()) { SetUInt32Value(UNIT_FIELD_AURASTATE, GetUInt32Value(UNIT_FIELD_AURASTATE) | 1u << (t - 1)); if ((1u << (t - 1)) & PER_CASTER_AURA_STATE_MASK) m_auraStateAuras.insert({t, &apps.back()}); }
    }
    if (healthPct < 20) SetUInt32Value(UNIT_FIELD_AURASTATE, GetUInt32Value(UNIT_FIELD_AURASTATE) | 1u << (AURA_STATE_HEALTHLESS_20_PERCENT - 1)); if (healthPct < 35) SetUInt32Value(UNIT_FIELD_AURASTATE, GetUInt32Value(UNIT_FIELD_AURASTATE) | 1u << (AURA_STATE_HEALTHLESS_35_PERCENT - 1));
}

static Player& dress(Question& q, uint64 guid, uint64 other = 0, uint32 healthPct = 100) {
    static Player* before[4] = {}; Player*& old = before[guid % 4]; delete old; Player& p = *(old = new Player()); p.guid = guid; p.healthPct = healthPct; memset(p.m_uint32Values, 0, sizeof(p.m_uint32Values)); p.level = q.level; p.cls = q.cls; p.race = q.race; p.skills = q.skills;
    // As InitStatsForLevel leaves it.
    auto& b = births.levels[{q.cls, q.level}]; auto& r = births.races[q.race]; for (int i = 0; i < 5; ++i) { p.m_createStats[i] = float(uint32(b[2 + i] + r[i])); p.SetStat(Stats(i), int32(p.m_createStats[i])); } p.createHealth = b[0]; p.createMana = b[1];
    for (int i = 0; i < UNIT_MOD_END; ++i) { p.m_auraFlatModifiersGroup[i][BASE_VALUE] = 0; p.m_auraFlatModifiersGroup[i][TOTAL_VALUE] = 0; p.m_auraPctModifiersGroup[i][BASE_PCT] = 1; p.m_auraPctModifiersGroup[i][TOTAL_PCT] = 1; } p.m_auraPctModifiersGroup[UNIT_MOD_DAMAGE_OFFHAND][TOTAL_PCT] = 0.5f;
    for (int i = 0; i < BASEMOD_END; ++i) { p.m_auraBaseFlatMod[i] = 0; p.m_auraBasePctMod[i] = 1; }
    for (int i = 0; i < 3; ++i) p.SetFloatValue(UNIT_FIELD_BASEATTACKTIME + i, BASE_ATTACK_TIME); p.SetFloatValue(UNIT_MOD_CAST_SPEED, 1.0f); p.SetBaseWeaponDamage(BASE_ATTACK, MINDAMAGE, BASE_MINDAMAGE); p.SetBaseWeaponDamage(BASE_ATTACK, MAXDAMAGE, BASE_MAXDAMAGE); for (int i = 0; i < 7; ++i) p.SetFloatValue(PLAYER_FIELD_MOD_DAMAGE_DONE_PCT + i, 1.0f);
    p.m_canParry = q.flags & 1; p.m_canBlock = q.flags & 2; p.m_canDualWield = true; p.SetUInt32Value(PLAYER_AMMO_ID, q.ammo);
    for (auto& i : q.items) { p.m_items[i.slot] = &i; if (i.proto->Class != ITEM_CLASS_WEAPON && i.slot >= 15) continue; }
    p.bear(q.auras, other); auto& all = p.mine; std::set<uint32> disarms; for (auto& e : all) { auto t = e.GetAuraType(); disarms.insert(t); if (t == SPELL_AURA_MOD_SHAPESHIFT) p.form = uint32(e.GetMiscValue());
        if (t == SPELL_AURA_ADD_FLAT_MODIFIER || t == SPELL_AURA_ADD_PCT_MODIFIER) { SpellModifier m; m.op = SpellModOp(e.GetMiscValue()); m.type = SpellModType(t); m.value = e.amount; m.mask = e.s->Effects[e.i].SpellClassMask; m.spellId = e.s->Id; p.mods.push_back(m); if (m.op < MAX_SPELLMOD) p.m_spellMods[m.op].push_back(&p.mods.back()); } }
    // Items first, as the weapon in hand decides what some auras do.
    for (auto& i : q.items) if (!i.broken) { p._ApplyItemBonuses(i.proto, i.slot, true); } for (auto& i : q.items) p.ApplyEnchantment(&i, true); p._ApplyAmmoBonuses(); p.InitDataForForm(true);
    p.m_canModifyStats = false; AuraApplication on{&p};
    for (auto& e : all) { p.byType[e.GetAuraType()].push_back(&e); auto t = e.GetAuraType(); if (t == SPELL_AURA_MOD_SKILL || t == SPELL_AURA_MOD_SKILL_TALENT) p.skillMore[e.GetMiscValue()] += e.amount; if (Handler h = handler(t)) (e.*h)(&on, AURA_EFFECT_HANDLE_REAL | AURA_EFFECT_HANDLE_STAT, true); }
    // As HandleAuraModDisarm does it.
    { bool shaped = p.IsInFeralForm() && p.form != FORM_GHOSTWOLF; int h = 0; for (auto t : {SPELL_AURA_MOD_DISARM, SPELL_AURA_MOD_DISARM_OFFHAND, SPELL_AURA_MOD_DISARM_RANGED}) { if (disarms.count(t)) { if (p.m_items[15 + h] && !shaped) p._ApplyWeaponDamage(15 + h, p.m_items[15 + h]->proto, nullptr, false); p.disarmed |= 1u << h; } ++h; } }
    for (int i = 0; i < 3; ++i) p.UpdateWeaponDependentAuras(WeaponAttackType(i));
    p.m_canModifyStats = true; p.UpdateAllStats(); for (int i = 0; i < 5; ++i) p.UpdateStatBuffMod(Stats(i));
    for (int i = 0; i < 25; ++i) p.UpdateRating(CombatRating(i)); p.UpdateAllStats(); p.UpdateMeleeHitChances(); p.UpdateRangedHitChances(); p.UpdateSpellHitChances(); p.UpdateDamagePhysical(OFF_ATTACK);
    return p;
}

static void answer(Question& q) {
    Player& p = dress(q, 1); auto& b = births.levels[{q.cls, q.level}];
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

// ---- Two against each other

struct Beast { uint32 entry, level, least, most, power, armor, ms, pet; std::vector<Cast> auras; };
static std::map<uint32, Kind> kinds;
static void loadKinds() {
    std::map<uint32, uint32> wards; auto q = WorldDatabase.Query("SELECT ID, SchoolMask FROM creature_immunities"); do { auto f = q->Fetch(); wards[f[0].Get<uint32>()] = f[1].Get<uint32>() & 127; } while (q->NextRow());
    q = WorldDatabase.Query("SELECT entry, type, type_flags, flags_extra, dmgschool, BaseVariance, DamageModifier, CreatureImmunitiesId, family FROM creature_template"); do { auto f = q->Fetch(); Kind k; k.type = f[1].Get<uint32>(); k.type_flags = f[2].Get<uint32>(); k.flags_extra = f[3].Get<uint32>(); k.school = f[4].Get<uint32>(); k.BaseVariance = f[5].Get<float>(); k.DamageModifier = f[6].Get<float>(); k.immuneSchools = wards[f[7].Get<uint32>()]; k.family = f[8].Get<uint32>(); kinds[f[0].Get<uint32>()] = k; } while (q->NextRow());
    q = WorldDatabase.Query("SELECT CreatureID, School, Resistance FROM creature_template_resistance"); do { auto f = q->Fetch(); auto k = kinds.find(f[0].Get<uint32>()); if (k != kinds.end()) k->second.resistance[f[1].Get<uint32>()] = f[2].Get<int32>(); } while (q->NextRow());
}

// What a player's companions take from them. The auras are those that `Guardian::InitStatsForLevel` puts on
// their kind and the passive ones of a pet's family; what they are worth is up to their scripts. Only what
// they do for hitting, expertise, resistances and penetration is looked at: health, armor and power are in
// the question. Raise Ally's ghoul and the rune weapon, which get theirs elsewhere, are left out.
struct AuraScript {
    struct Hook { std::function<void(AuraEffect const*, int32&, bool&)> f; uint32 i, type; }; std::vector<Hook> DoEffectCalcAmountList; struct { std::vector<Hook>* list; void operator+=(Hook h) { list->push_back(h); } } DoEffectCalcAmount{&DoEffectCalcAmountList};
    Creature* on = nullptr; Creature* GetUnitOwner() const { return on; } virtual void Register() = 0; virtual ~AuraScript() {}
};
#define AuraEffectCalcAmountFn(F, I, T) Hook{[this](AuraEffect const* e, int32& n, bool& b) { this->F(e, n, b); }, uint32(I), uint32(T)}
#include "sheet_scaling.inc"
#undef AuraEffectCalcAmountFn
typedef std::map<uint32, std::set<uint32>> PetFamilySpellsStore; static PetFamilySpellsStore sPetFamilySpellsStore; static Store<CreatureFamilyEntry> sCreatureFamilyStore;
static void loadFamilies() {
    sCreatureFamilyStore.Load("CreatureFamily.dbc", CreatureFamilyfmt);
#include "sheet_passives.inc"
}
struct PetLevelInfo { uint32 min_dmg, max_dmg; };
static bool tameable(Kind const& k) { return k.type == CREATURE_TYPE_BEAST && k.family && (k.type_flags & CREATURE_TYPE_FLAG_TAMEABLE); }
// One that has just come: it only writes down what it is given.
struct Follower {
    struct Aura { struct Effect { void SetAmount(int32) {} }; Effect* GetEffect(uint8) { return nullptr; } };
    uint32 entry; Player* owner; PetType petType; std::vector<uint32> given; uint32 GetEntry() const { return entry; } bool IsPet() const { return petType != MAX_PET_TYPE; } Aura* AddAura(uint32 id, Follower*) { given.push_back(id); return nullptr; }
    void SetBaseWeaponDamage(...) {} void SetUInt32Value(...) {} void SetCreateHealth(uint32) {} void SetCreateMana(uint32) {} void SetReactState(uint32) {} void SetDisplayId(uint32) {} void SetPower(...) {} uint32 GetMaxPower(Powers) const { return 0; } void CastSpell(...) {}
    void init(uint8 petlevel) {
        PetLevelInfo const* pInfo = nullptr; struct { uint32 GetXPForLevel(uint8) { return 0; } } xp, *sObjectMgr = &xp; struct { float getRate(uint32) { return 1; } } world, *sWorld = &world; enum { RATE_XP_PET_NEXT_LEVEL, REACT_DEFENSIVE };
        struct Master { Player* p; uint32 getRace() const { return p->race; } uint32 GetDisplayId() const { return 0; } uint64 GetGUID() const { return p->guid; } float GetTotalAttackPowerValue(WeaponAttackType t) const { return p->GetTotalAttackPowerValue(t); } AuraEffect* GetAuraEffect(AuraType, SpellFamilyNames, uint32, uint8) const { return nullptr; } } master{this->owner}, *owner = &master;
#include "sheet_pets.inc"
    }
};
static void lend(Creature& c, uint32 level) {
    static std::set<uint32> const summoned = {416, 417, 1860, 1863, 17252, NPC_RISEN_GHOUL, NPC_WATER_ELEMENTAL_PERM};
    Follower f{c.entry, c.owner, c.owner->cls == CLASS_HUNTER && tameable(c.kind) ? HUNTER_PET : summoned.count(c.entry) ? SUMMON_PET : MAX_PET_TYPE, {}}; f.init(uint8(level));
    if (f.IsPet()) for (uint32 id : sPetFamilySpellsStore[c.kind.family]) f.given.push_back(id);
    for (uint32 id : f.given) {
        SpellInfo const* s = manager.GetSpellInfo(id); if (!s) continue; auto script = scriptOf(id); if (script) { script->on = &c; script->Register(); }
        c.held.push_back(Aura{s, c.guid, {}}); Aura* h = &c.held.back(); h->on = &c;
        for (uint8 i = 0; i < 3; ++i) {
            uint32 t = s->Effects[i].ApplyAuraName; if (!s->Effects[i].IsAura() || !(t == SPELL_AURA_MOD_HIT_CHANCE || t == SPELL_AURA_MOD_SPELL_HIT_CHANCE || t == SPELL_AURA_MOD_EXPERTISE || t == SPELL_AURA_MOD_TARGET_RESISTANCE || t == SPELL_AURA_MOD_RESISTANCE && s->Effects[i].MiscValue != SPELL_SCHOOL_MASK_NORMAL)) continue;
            AuraEffect e{s, i, s->Effects[i].BasePoints + s->Effects[i].DieSides, h}; bool again = true; if (script) for (auto& k : script->DoEffectCalcAmountList) if ((k.i == EFFECT_ALL || k.i == i) && k.type == t) k.f(&e, e.amount, again); c.mine.push_back(e); h->e[i] = &c.mine.back();
        }
    }
}
// Those whom each class has at its side; a hunter's are tamed.
static uint32 companion(uint32 cls, uint32 n, uint32 entry) {
    static std::map<uint32, std::vector<uint32>> const all = {{CLASS_PRIEST, {19668}}, {CLASS_DEATH_KNIGHT, {26125, 27829, 24207, 28017}}, {CLASS_SHAMAN, {29264, 15438, 15352}}, {CLASS_MAGE, {510, 37994, 31216}}, {CLASS_WARLOCK, {416, 1860, 1863, 417, 17252, 89, 11859}}, {CLASS_DRUID, {1964}}};
    static std::vector<uint32> tame; if (tame.empty()) for (auto& k : kinds) if (tameable(k.second)) tame.push_back(k.first);
    if (n % 4 == 0) return entry; auto i = all.find(cls); return cls == CLASS_HUNTER ? tame[n % tame.size()] : i == all.end() ? entry : i->second[n / 4 % i->second.size()];
}

static Creature& hatch(Beast& q, uint64 guid, uint64 other, Player* owner, uint32 healthPct) {
    static Creature* before[4] = {}; Creature*& old = before[guid]; delete old; Creature& c = *(old = new Creature()); memset(c.m_uint32Values, 0, sizeof(c.m_uint32Values)); c.guid = guid; c.level = q.level; c.kind = kinds[q.entry]; c.entry = q.entry; c.healthPct = healthPct;
    if (q.pet) { c.owner = owner; c.kind.BaseVariance = c.kind.DamageModifier = 1; }
    for (int i = 0; i < UNIT_MOD_END; ++i) { c.m_auraFlatModifiersGroup[i][BASE_VALUE] = 0; c.m_auraFlatModifiersGroup[i][TOTAL_VALUE] = 0; c.m_auraPctModifiersGroup[i][BASE_PCT] = 1; c.m_auraPctModifiersGroup[i][TOTAL_PCT] = 1; }
    for (int i = 0; i < 3; ++i) { c.SetFloatValue(UNIT_FIELD_BASEATTACKTIME + i, float(q.ms)); c.SetBaseWeaponDamage(WeaponAttackType(i), MINDAMAGE, float(q.least)); c.SetBaseWeaponDamage(WeaponAttackType(i), MAXDAMAGE, float(q.most)); } c.SetFloatValue(UNIT_MOD_CAST_SPEED, 1.0f);
    c.m_auraFlatModifiersGroup[UNIT_MOD_ARMOR][BASE_VALUE] = float(q.armor); for (int i = 1; i < 7; ++i) c.m_auraFlatModifiersGroup[UNIT_MOD_RESISTANCE_START + i][BASE_VALUE] = float(c.kind.resistance[i]); c.m_auraFlatModifiersGroup[UNIT_MOD_ATTACK_POWER][BASE_VALUE] = float(q.power); c.m_auraFlatModifiersGroup[UNIT_MOD_ATTACK_POWER_RANGED][BASE_VALUE] = float(q.power); c.kind.RangeVariance = c.kind.BaseVariance; c.m_auraFlatModifiersGroup[UNIT_MOD_HEALTH][BASE_VALUE] = 100;
    c.m_baseSpellCritChance = 5; c.bear(q.auras, other); if (q.pet) lend(c, q.level); for (auto& e : c.mine) c.byType[e.GetAuraType()].push_back(&e);
    for (int i = 0; i < 7; ++i) if (c.kind.immuneSchools & (1 << i)) c.m_spellImmune[IMMUNITY_SCHOOL].insert({1u << i, 0});
    AuraApplication on{&c}; c.m_canModifyStats = true; for (auto& e : c.mine) { auto t = e.GetAuraType(); if (Handler h = handler(t)) (e.*h)(&on, AURA_EFFECT_HANDLE_REAL | AURA_EFFECT_HANDLE_STAT, true); } c.UpdateAllStats();
    return c;
}

struct Side { bool beast = false; Question q; Beast b; };
struct Fight { uint64 seed; uint32 flags, spell = 0, amount = 0, effect = 0, pct[2] = {100, 100}; Side side[2]; bool owned = false; Question owner; };

static void write(FILE* f, Fight& x) {
    fprintf(f, "%lu %u %u %u %u %u %u#", (unsigned long)x.seed, x.flags, x.spell, x.amount, x.effect, x.pct[0], x.pct[1]);
    for (auto& s : x.side) { if (s.beast) { fprintf(f, "C %u %u %u %u %u %u %u %u|", s.b.entry, s.b.level, s.b.least, s.b.most, s.b.power, s.b.armor, s.b.ms, s.b.pet); for (auto& a : s.b.auras) fprintf(f, "%u:%d:%d:%d:%u ", a.s->Id, a.amount[0], a.amount[1], a.amount[2], a.by); } else write(f, s.q, ""); fprintf(f, "#"); }
    if (x.owned) write(f, x.owner, ""); fprintf(f, "\n");
}

// Where in ten thousand each way for it to go ends.
template <class F> static void ends(int n, F order) { int32 from = 0; for (int k = 0; k < n; ++k) { int32 low = from, high = 10001; while (low < high) { int32 mid = (low + high) / 2; forced = mid; if (order() > k) high = mid; else low = mid + 1; } from = low; printf("%db ", low); } forced = -1; }

static void answer(Fight& x, bool spells) {
    Player* owner = x.owned ? &dress(x.owner, 3) : nullptr; Unit* u[2];
    for (int i = 0; i < 2; ++i) u[i] = x.side[i].beast ? static_cast<Unit*>(&hatch(x.side[i].b, i + 1, 2 - i, owner, x.pct[i])) : static_cast<Unit*>(&dress(x.side[i].q, i + 1, 2 - i, x.pct[i]));
    Unit &a = *u[0], &v = *u[1]; v.x = 3; v.o = x.flags & 2 ? 0 : M_PI; v.casting = x.flags & 4; v.sitting = (x.flags & 8) && v.human; static Spell next; if (x.flags & 16) a.m_currentSpells[CURRENT_MELEE_SPELL] = &next;
    // Schools shut by auras, which their handler would do.
    for (Unit* w : u) for (auto e : w->byType[SPELL_AURA_SCHOOL_IMMUNITY]) w->m_spellImmune[IMMUNITY_SCHOOL].insert({uint32(e->GetMiscValue()), e->GetId()});
    for (Unit* w : u) for (auto e : w->byType[SPELL_AURA_DAMAGE_IMMUNITY]) w->m_spellImmune[IMMUNITY_DAMAGE].insert({uint32(e->GetMiscValue()), e->GetId()});
    if (!spells) {
        WeaponAttackType hand = x.flags & 1 ? OFF_ATTACK : BASE_ATTACK; static int const order[] = {9, 0, 1, 3, 2, 4, 6, 5, 7};
        ends(7, [&] { return order[a.RollMeleeOutcomeAgainst(&v, hand)]; });
        dice = x.seed; CalcDamageInfo i; a.CalculateMeleeDamage(&v, &i, hand, v.sitting);
        printf("%d %uh %uh %uh %uh %uh\n", i.TargetState == VICTIMSTATE_IS_IMMUNE ? 8 : order[i.hitOutCome], i.damages[0].damage, i.damages[0].resist, i.damages[1].damage, i.damages[1].resist, i.blocked_amount); return;
    }
    SpellInfo const* s = manager.GetSpellInfo(x.spell); SpellSchoolMask school = s->GetSchoolMask(); WeaponAttackType att = s->DmgClass == SPELL_DAMAGE_CLASS_RANGED && s->IsRangedWeaponSpell() || s->IsAutoRepeatRangedSpell() ? RANGED_ATTACK : s->HasAttribute(SPELL_ATTR3_REQUIRES_OFF_HAND_WEAPON) ? OFF_ATTACK : BASE_ATTACK; uint8 e = uint8(x.effect);
    int32 cast = int32(s->CalcCastTime(nullptr)); a.ModSpellCastTime(s, cast); printf("%dh ", std::max(cast, 0));
    printf("%uh %uh ", a.SpellDamageBonusDone(&v, s, x.amount, SPELL_DIRECT_DAMAGE, e), a.SpellDamageBonusDone(&v, s, x.amount, DOT, e)); printf("%uh %uh ", v.SpellDamageBonusTaken(&a, s, x.amount, SPELL_DIRECT_DAMAGE), v.SpellDamageBonusTaken(&a, s, x.amount, DOT));
    printf("%uh %uh ", a.MeleeDamageBonusDone(&v, x.amount, att, s, school), v.MeleeDamageBonusTaken(&a, x.amount, att, s, school));
    printf("%uh %uh ", a.SpellHealingBonusDone(&v, s, x.amount, HEAL, e), a.SpellHealingBonusDone(&v, s, x.amount, DOT, e, a.SpellPctHealingModsDone(&v, s, DOT, false))); printf("%uh %uh ", v.SpellHealingBonusTaken(&a, s, x.amount, HEAL), v.SpellHealingBonusTaken(&a, s, x.amount, DOT));
    float crit = v.SpellTakenCritChance(&a, s, school, a.SpellDoneCritChance(&v, s, school, att, false), att, false); printf("%.9gf ", std::clamp(crit, 0.0f, 100.0f));
    if (s->DmgClass == SPELL_DAMAGE_CLASS_MELEE || s->DmgClass == SPELL_DAMAGE_CLASS_RANGED) ends(6, [&] { switch (a.MeleeSpellHitResult(&v, s)) { case SPELL_MISS_MISS: return 0; case SPELL_MISS_RESIST: return 1; case SPELL_MISS_DEFLECT: return 2; case SPELL_MISS_DODGE: return 3; case SPELL_MISS_PARRY: return 4; case SPELL_MISS_BLOCK: return 5; default: return 6; } });
    else ends(6, [&] { switch (a.MagicSpellHitResult(&v, s)) { case SPELL_MISS_MISS: return 0; case SPELL_MISS_RESIST: return 1; case SPELL_MISS_DEFLECT: return 2; default: return 6; } });
    // Whether its ticks strike critically, and what else auras make of a number: how long, how far, how many, how soon again.
    { AuraEffect t{s, e, 0}; printf("%.9gf ", a.human ? std::min(t.CalcPeriodicCritChance(&a, &v), 100.0f) : 0.0f); } for (uint32 op : {1, 3, 4, 5, 6, 8, 9, 11, 12, 13, 15, 16, 17, 18, 21, 23, 24, 26, 27}) { int32 m = int32(x.amount); if (Player* o = a.GetSpellModOwner()) o->ApplySpellMod(s->Id, SpellModOp(op), m); printf("%d ", m); }
    dice = x.seed; SpellNonMeleeDamage i(&a, &v, s, school); a.CalculateSpellDamageTaken(&i, int32(x.amount), s, att, x.flags & 32); printf("%uh %uh %uh %uh", i.damage, i.blocked, i.resist, x.flags & 32 ? Unit::SpellCriticalHealingBonus(&a, s, x.amount, &v) : 0);
    // What a whole area makes of it, how much of a shield it goes through, the rage it gives and takes, and what is left of so much healing.
    printf(" %uh %.9gf", uint32(v.CalculateAOEDamageReduction(int32(x.amount), s->SchoolMask, !a.IsControlledByPlayer() || s->HasAttribute(SPELL_ATTR7_TREAT_AS_NPC_AOE))), piercing(&a, s, school)); a.RewardRage(x.amount, x.effect * 5, true); v.RewardRage(x.amount, 0, false); printf(" %uh %uh", a.angered, v.angered);
    HealInfo h(&a, &v, x.amount, s, school); Unit::CalcHealAbsorb(h); printf(" %uh %d\n", h.GetHeal(), [&] { int t = 0; for (auto e : v.byType[SPELL_AURA_SCHOOL_HEAL_ABSORB]) t += e->amount; return t; }());
}

// What is worn keeps up, by the slot it is in after nought for a set's, and what a blow with each hand sets off: with which chance each is asked, and which come of it.
static void answerGear(Question& q, uint64 seed, uint32 flags, uint32 hits) {
    Player& p = dress(q, 1); p.done.clear(); p.ready[0] = flags & 1; p.ready[1] = flags & 2; p.shiv = flags & 4; bool hurt = flags & 8, spell = flags & 16;
    for (auto& i : q.items) { if (i.proto->ItemSet) AddItemsSetItem(&p, &i); if (!i.broken) { p.ApplyItemEquipSpell(&i, true); p.ApplyEnchantment(&i, true); } }
    std::multiset<std::array<int64, 3>> kept; for (auto& c : p.done) kept.insert({c.spell, c.by ? c.by->slot + 1 : 0, c.points}); for (auto& c : kept) printf("%ld:%ld:%ld ", long(c[0]), long(c[1]), long(c[2]));
    static Creature other; other.guid = 2; dice = seed;
    for (int h = 0; h < 3; ++h) {
        if (h == 1 && !p.HasOffhandWeaponForAttack()) { printf("| > "); continue; }
        p.done.clear(); rolled.clear(); p.CastItemCombatSpell(&other, WeaponAttackType(h), (hurt ? PROC_FLAG_TAKEN_DAMAGE : 0) | (spell ? PROC_FLAG_TAKEN_SPELL_MELEE_DMG_CLASS : PROC_FLAG_TAKEN_MELEE_AUTO_ATTACK), hits);
        printf("| "); for (float c : rolled) printf("%u ", bits(c)); printf("> "); for (auto& c : p.done) printf("%u:%u:%d ", c.spell, c.by->slot + 1, c.self);
    }
    printf("\n");
}

static void run(uint32 count, char const* path, std::string what) {
    loadItems(); loadBirths();
    std::map<uint32, std::vector<ItemTemplate const*>> wear; std::vector<ItemTemplate const*> darts; std::vector<uint32> works, gems;
    std::map<uint32, std::vector<uint32>> where = {{1, {0}}, {2, {1}}, {3, {2}}, {16, {14}}, {5, {4}}, {20, {4}}, {4, {3}}, {19, {18}}, {6, {5}}, {7, {6}}, {8, {7}}, {9, {8}}, {10, {9}}, {11, {10, 11}}, {12, {12, 13}}, {13, {15, 16}}, {17, {15, 16}}, {21, {15}}, {22, {16}}, {14, {16}}, {23, {16}}, {15, {17}}, {25, {17}}, {26, {17}}, {28, {17}}};
    for (auto& i : things.all) { auto& t = i.second; if (t.Class == ITEM_CLASS_PROJECTILE) darts.push_back(&t); if ((t.Class != ITEM_CLASS_WEAPON && t.Class != ITEM_CLASS_ARMOR) || (t.Class == ITEM_CLASS_ARMOR && (t.InventoryType == INVTYPE_RANGED || t.InventoryType == INVTYPE_THROWN || t.InventoryType == INVTYPE_RANGEDRIGHT))) continue; auto w = where.find(t.InventoryType); if (w != where.end()) for (auto s : w->second) wear[s].push_back(&t); }
    for (auto e : sSpellItemEnchantmentStore) { bool shared = false; for (int i = 0; i < 3; ++i) shared |= (e->type[i] == 4 || e->type[i] == 5) && !e->amount[i]; if (shared) continue; auto g = things.GetItemTemplate(e->GemID); if (g && g->GemProperties) gems.push_back(e->ID); else works.push_back(e->ID); }
    std::set<uint32> shows; for (uint32 t = 0; t < TOTAL_AURAS; ++t) if (handler(AuraType(t)) && t != SPELL_AURA_DUMMY) shows.insert(t); shows.insert(SPELL_AURA_MOD_SKILL); shows.insert(SPELL_AURA_MOD_SKILL_TALENT); shows.insert(SPELL_AURA_MOD_DISARM); shows.insert(SPELL_AURA_MOD_DISARM_OFFHAND); shows.insert(SPELL_AURA_MOD_DISARM_RANGED); 
    auto spells = choices(shows); fprintf(stderr, "%zu spells, %zu enchantments, %zu gems\n", spells.size(), works.size(), gems.size());
    FILE* f = fopen(path, "w"); dice = 20090; leastRoll = false;
    if (what.empty()) for (uint32 n = 0; n < count; ++n) { Question q = make(spells, wear, works, gems, darts, n); write(f, q); answer(q); }
    else if (what == "gear") {
        auto r = WorldDatabase.Query("SELECT entry, customChance, PPMChance, procEx, attributeMask FROM spell_enchant_proc_data"); do { auto f = r->Fetch(); strikes[f[0].Get<uint32>()] = {f[1].Get<uint32>(), f[2].Get<float>(), f[3].Get<uint32>(), f[4].Get<uint32>()}; } while (r->NextRow());
        // Enchantments that strike or keep a spell up come up as often as all the rest.
        std::vector<uint32> busy; for (auto id : works) { auto e = sSpellItemEnchantmentStore.LookupEntry(id); for (int i = 0; i < 3; ++i) if (e->type[i] == 1 || e->type[i] == 3) { busy.push_back(id); break; } } for (size_t i = 0, most = works.size(); i < most; ++i) works.push_back(busy[i % busy.size()]);
        std::vector<uint32> all; std::set<uint32> named; for (auto& i : things.all) if (i.second.ItemSet && sItemSetStore.LookupEntry(i.second.ItemSet)) named.insert(i.second.ItemSet); all.assign(named.begin(), named.end());
        for (uint32 n = 0; n < count; ++n) {
            liked = pick(3) ? all[pick(uint32(all.size()))] : 0; Question q = make(spells, wear, works, gems, darts, n * 2 + 1); if (auto t = sItemSetStore.LookupEntry(liked); t && t->required_skill_id && pick(3)) q.skills[t->required_skill_id] = 200 + pick(251);
            static uint32 const ways[] = {1, 1, 2, 4, 16, 32, 65, 0}; uint32 hits = ways[pick(8)], flags = pick(4) == 0 ? pick(32) : 8 + (1u << pick(2)) + 16 * pick(2); uint64 seed = nextDie() >> 8;
            fprintf(f, "%lu %u %u#", (unsigned long)seed, flags, hits); write(f, q); uint64 on = dice; answerGear(q, seed, flags, hits); dice = on;
        }
    } else {
        loadKinds(); loadFamilies(); bool casts = what == "spells"; std::vector<uint32> beasts; for (auto& k : kinds) if (k.second.DamageModifier > 0 && k.first != 27893) beasts.push_back(k.first); std::vector<uint32> bosses; for (auto& k : kinds) if ((k.second.type_flags & 4) && k.second.DamageModifier > 0) bosses.push_back(k.first);
        // What a sheet doesn't show and a fight does.
        auto all = shows;
        for (uint32 t : {5, 12, 39, 54, 55, 59, 87, 102, 114, 115, 118, 123, 125, 126, 127, 131, 163, 165, 168, 169, 179, 180, 184, 185, 186, 187, 188, 197, 203, 204, 240, 248, 249, 251, 253, 255, 269, 271, 280, 283, 286, 288, 303, 308}) all.insert(t);
        if (casts) for (uint32 t : {107, 108, 112, 3, 8, 117, 136, 142, 202, 216, 194, 195, 213, 229, 301, 310}) all.insert(t);
        // Those that few spells have come up more often, and so does one that nothing but its number tells.
        std::vector<SpellInfo const*> scarce; std::set<uint32> const few = {194, 195, 213, 229, 301, 310};
        auto fierce = choices(all); std::vector<SpellInfo const*> fit; for (auto s : fierce) { bool bad = false; for (auto& e : s->Effects) bad |= e.Effect && (e.ApplyAuraName == SPELL_AURA_MOD_DISARM || e.ApplyAuraName == SPELL_AURA_MOD_DISARM_OFFHAND || e.ApplyAuraName == SPELL_AURA_MOD_DISARM_RANGED); if (!bad) fit.push_back(s); }
        for (auto s : fit) for (auto& e : s->Effects) if (e.Effect && few.count(uint32(e.ApplyAuraName))) { scarce.push_back(s); break; } if (casts) { scarce.push_back(manager.GetSpellInfo(18499)); for (auto s : manager.mSpellInfoMap) if (s) for (auto& e : s->Effects) if (e.Effect && e.ApplyAuraName == SPELL_AURA_SCHOOL_HEAL_ABSORB) { scarce.push_back(s); break; } } std::vector<SpellInfo const*> doers; std::map<uint32, std::vector<SpellInfo const*>> kin; for (auto s : fit) kin[s->SpellFamilyName].push_back(s);
        for (auto s : manager.mSpellInfoMap) if (s) for (auto& e : s->Effects) if (e.Effect == SPELL_EFFECT_SCHOOL_DAMAGE || e.Effect == SPELL_EFFECT_HEAL || e.Effect == SPELL_EFFECT_HEALTH_LEECH || e.Effect == SPELL_EFFECT_WEAPON_DAMAGE || e.Effect == SPELL_EFFECT_WEAPON_PERCENT_DAMAGE || e.Effect == SPELL_EFFECT_NORMALIZED_WEAPON_DMG || e.ApplyAuraName == SPELL_AURA_PERIODIC_DAMAGE || e.ApplyAuraName == SPELL_AURA_PERIODIC_HEAL) { for (int k = 0; k < (s->SpellFamilyName ? 12 : 1); ++k) doers.push_back(s); break; }
        // A glyph comes up often with the spells of its class, those that nothing but their number tells too.
        std::map<uint32, std::vector<SpellInfo const*>> inked; if (casts) for (auto s : manager.mSpellInfoMap) if (s && s->SpellIconID == 1 && s->IsPassive() && s->SpellFamilyName && !strncmp(s->SpellName[0], "Glyph of ", 9)) inked[s->SpellFamilyName].push_back(s);
        fprintf(stderr, "%zu auras for fights, %zu spells to cast, %zu creatures\n", fit.size(), doers.size(), beasts.size());
        for (uint32 n = 0; n < count; ++n) {
            Fight x; x.seed = nextDie() >> 8; x.flags = pick(4) == 0 ? pick(32) : pick(2); uint32 level = 1 + pick(80); SpellInfo const* s = casts ? doers[pick(uint32(doers.size()))] : nullptr; if (s) { x.spell = s->Id; x.amount = pick(5) ? pick(3000) : pick(20); x.flags |= pick(2) * 32; for (int k = 0; k < 2; ++k) if (pick(4) == 0) x.pct[k] = 1 + pick(60); while (x.effect < 2 && (!s->Effects[x.effect].Effect || pick(3) == 0)) ++x.effect; if (!s->Effects[x.effect].Effect) x.effect = 0; }
            uint32 pair = pick(4); bool pet = false;
            for (int i = 0; i < 2; ++i) {
                Side& w = x.side[i]; w.beast = pair == 0 ? i == 1 : pair == 1 ? i == 0 : pair == 2 ? false : pick(2); auto& auras = w.beast ? w.b.auras : w.q.auras;
                if (w.beast) { auto& from = pick(6) == 0 ? bosses : beasts; w.b = Beast{from[pick(uint32(from.size()))], uint32(std::max(1, int(level) - 5 + int(pick(12)))), pick(400), 0, pick(800), pick(12000), 1000 * (1 + pick(3)), pick(4) == 0}; w.b.most = w.b.least + pick(200); w.b.auras.clear(); pet |= w.b.pet; }
                else { do w.q = make(spells, wear, works, gems, darts, n * 2 + 1); while (w.q.level + 9 < level && pick(20)); if (i == 0) level = w.q.level; w.q.auras.resize(std::min<size_t>(w.q.auras.size(), 2 + pick(3))); std::vector<Cast> kept; for (auto& c : w.q.auras) { bool bad = false; for (auto& e : c.s->Effects) bad |= e.Effect && (e.ApplyAuraName == SPELL_AURA_MOD_DISARM || e.ApplyAuraName == SPELL_AURA_MOD_DISARM_OFFHAND || e.ApplyAuraName == SPELL_AURA_MOD_DISARM_RANGED); if (!bad) kept.push_back(c); } w.q.auras = kept; }
                uint32 many = pick(3) ? pick(7) : 0;
                for (uint32 k = 0; k < many; ++k) {
                    auto& list = s && inked.count(s->SpellFamilyName) && pick(4) == 0 ? inked[s->SpellFamilyName] : !scarce.empty() && pick(6) == 0 ? scarce : s && s->SpellFamilyName && kin.count(s->SpellFamilyName) && pick(3) ? kin[s->SpellFamilyName] : fit; SpellInfo const* t = list[pick(uint32(list.size()))]; bool bad = false;
                    for (auto& c : auras) bad |= c.s->GetFirstRankSpell() == t->GetFirstRankSpell() || (c.s->GetSpellSpecific() == t->GetSpellSpecific() && t->GetSpellSpecific() != SPELL_SPECIFIC_NORMAL) || (c.s->SpellFamilyName == t->SpellFamilyName && c.s->SpellIconID == t->SpellIconID) || manager.CheckSpellGroupStackRules(c.s, t) != SPELL_GROUP_STACK_RULE_DEFAULT;
                    if (bad) continue; Cast c{t, {}, pick(3) == 0}; for (int j = 0; j < 3; ++j) c.amount[j] = t->Effects[j].ApplyAuraName == SPELL_AURA_SCHOOL_HEAL_ABSORB ? 1 + pick(3000) : t->Effects[j].BasePoints + t->Effects[j].DieSides; auras.push_back(c);
                }
            }
            if (pet) { x.owned = true; x.owner = make(spells, wear, works, gems, darts, n * 2 + 1); if (x.owner.cls == CLASS_WARLOCK && n % 3 == 0) { auto t = manager.GetSpellInfo(SPELL_WARLOCK_PET_VOID_STAR_TALISMAN); x.owner.auras.push_back(Cast{t, {t->Effects[0].BasePoints + t->Effects[0].DieSides, t->Effects[1].BasePoints + t->Effects[1].DieSides, 0}}); } for (auto& w : x.side) if (w.beast && w.b.pet) w.b.entry = companion(x.owner.cls, n, w.b.entry); } else for (auto& w : x.side) w.b.pet = 0;
            // Only a weapon in the other hand strikes with it.
            if (x.side[0].beast) x.flags &= ~1u; else { bool left = false; for (auto& i : x.side[0].q.items) left |= i.slot == 16 && i.proto->Class == ITEM_CLASS_WEAPON && !i.broken; for (auto& c : x.side[0].q.auras) if (c.s->Effects[0].ApplyAuraName == SPELL_AURA_MOD_SHAPESHIFT) left = false; if (!left) x.flags &= ~1u; }
            write(f, x); answer(x, casts);
        }
    }
    fclose(f);
}
}

int main(int argc, char** argv) {
    dbcDir = argv[1]; sqlDir = argv[2]; loadStores();
    sScalingStatDistributionStore.Load("ScalingStatDistribution.dbc", ScalingStatDistributionfmt); sScalingStatValuesStore.Load("ScalingStatValues.dbc", ScalingStatValuesfmt); sGemPropertiesStore.Load("GemProperties.dbc", GemPropertiesEntryfmt); sItemSetStore.Load("ItemSet.dbc", ItemSetEntryfmt); sSpellItemEnchantmentConditionStore.Load("SpellItemEnchantmentCondition.dbc", SpellItemEnchantmentConditionfmt);
    { auto& s = sScalingStatValuesStore; std::vector<ScalingStatValuesEntry*> v; for (auto r : s) { if (v.size() <= r->Level) v.resize(r->Level + 1); v[r->Level] = r; } s.rows = v; }
    sItemRandomSuffixStore.Load("ItemRandomSuffix.dbc", ItemRandomSuffixfmt); sItemRandomPropertiesStore.Load("ItemRandomProperties.dbc", ItemRandomPropertiesfmt); sChrClassesStore.Load("ChrClasses.dbc", ChrClassesEntryfmt);
    sGtCombatRatingsStore.Load("gtCombatRatings.dbc", GtCombatRatingsfmt); sGtChanceToMeleeCritBaseStore.Load("gtChanceToMeleeCritBase.dbc", GtChanceToMeleeCritBasefmt); sGtChanceToMeleeCritStore.Load("gtChanceToMeleeCrit.dbc", GtChanceToMeleeCritfmt); sGtChanceToSpellCritBaseStore.Load("gtChanceToSpellCritBase.dbc", GtChanceToSpellCritBasefmt);
    sGtChanceToSpellCritStore.Load("gtChanceToSpellCrit.dbc", GtChanceToSpellCritfmt); sGtOCTClassCombatRatingScalarStore.Load("gtOCTClassCombatRatingScalar.dbc", GtOCTClassCombatRatingScalarfmt); sGtRegenMPPerSptStore.Load("gtRegenMPPerSpt.dbc", GtRegenMPPerSptfmt);
    manager.LoadSpellCooldownOverrides(); manager.LoadSpellInfoCorrections(); manager.LoadSpellRanks(); manager.LoadSpellSpecificAndAuraState(); manager.LoadSkillLineAbilityMap(); manager.LoadSpellInfoCustomAttributes(); manager.LoadSpellGroups(); manager.LoadSpellBonuses(); manager.LoadSpellGroupStackRules();
    // What each group of spells shares, of which only the strongest counts.
    for (auto const& g : std::map<uint32, std::unordered_set<uint32>>(manager.mSpellSameEffectStack.begin(), manager.mSpellSameEffectStack.end())) { printf("G %u", g.first); for (uint32 a : std::set<uint32>(g.second.begin(), g.second.end())) printf(" %u", a); printf("\n"); }
    for (auto s : manager.mSpellInfoMap) if (s) const_cast<SpellInfo*>(s)->SetCritCapable(s->ComputeIsCritCapable());
    sheet::run(uint32(atoi(argv[3])), argv[4], argc > 5 ? argv[5] : "");
}
