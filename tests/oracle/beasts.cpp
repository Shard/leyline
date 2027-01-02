// What each kind of creature has and strikes with, by AzerothCore's own code, for comparison with `Creature.of`.
// tools/oracle cuts the pieces out of CreatureData.h, ObjectMgr.cpp and StatSystem.cpp (GPL-2.0-or-later).
// Usage: oracle-beasts content-folder
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>
using int32 = int32_t; using uint32 = uint32_t; using uint8 = uint8_t; using uint16 = uint16_t;
struct CreatureTemplate { uint32 Entry, expansion, unit_class, BaseAttackTime, RangeAttackTime; float ModHealth, ModMana, ModArmor, DamageModifier, BaseVariance, RangeVariance; };
enum WeaponAttackType { BASE_ATTACK, OFF_ATTACK, RANGED_ATTACK };
enum { MINDAMAGE, MAXDAMAGE }; enum UnitMods { UNIT_MOD_DAMAGE_MAINHAND, UNIT_MOD_DAMAGE_OFFHAND, UNIT_MOD_DAMAGE_RANGED }; enum { BASE_VALUE, TOTAL_VALUE, BASE_PCT, TOTAL_PCT };
#include "beasts_stats.inc"
// One that nothing has changed yet: no auras, its weapon in hand.
struct Creature
{
    CreatureTemplate const* t; CreatureBaseStats const* s;
    CreatureTemplate const* GetCreatureTemplate() const { return t; }
    bool HasOffhandWeaponForAttack() const { return true; } bool HasWeapon(int) const { return true; } bool HasWeaponForAttack(int) const { return true; }
    float GetWeaponDamageRange(int, int which) const { float basedamage = s->GenerateBaseDamage(t); return which == MINDAMAGE ? basedamage : float(basedamage * 1.5); }
    float GetTotalAttackPowerValue(int) const { return s->AttackPower; }
    float GetAPMultiplier(int, bool) const { return float(t->BaseAttackTime) / 1000.0f; }
    float GetFlatModifierValue(int, int) const { return 0; } float GetPctModifierValue(int, int) const { return 1; }
    void CalculateMinMaxDamage(WeaponAttackType attType, bool normalized, bool addTotalPct, float& minDamage, float& maxDamage, uint8 damageIndex);
};
#include "beasts_damage.inc"
void check(CreatureTemplate const* cInfo)
{
#include "beasts_check.inc"
}

using Row = std::map<std::string, std::string>;
template<class F> void rows(std::string const& path, F f)
{
    std::ifstream in(path); std::string line, cell; std::vector<std::string> names;
    if (!std::getline(in, line)) { fprintf(stderr, "cannot read %s\n", path.c_str()); exit(1); }
    { std::istringstream s(line); while (std::getline(s, cell, '\t')) names.push_back(cell); }
    while (std::getline(in, line)) { Row r; std::istringstream s(line); for (size_t i = 0; i < names.size() && std::getline(s, cell, '\t'); ++i) r[names[i]] = cell; f(r); }
}
int main(int argc, char** argv)
{
    if (argc != 2) return 2;
    std::string at = argv[1]; std::map<uint32, CreatureBaseStats> all;
    auto u = [](Row& r, char const* n) { return uint32(atoll(r.at(n).c_str())); }; auto f = [](Row& r, char const* n) { return strtof(r.at(n).c_str(), nullptr); };
    rows(at + "/creature_classlevelstats.tsv", [&](Row& r) {
        CreatureBaseStats s{}; for (int e = 0; e < 3; ++e) { s.BaseHealth[e] = u(r, ("basehp" + std::to_string(e)).c_str()); s.BaseDamage[e] = f(r, e ? ("damage_exp" + std::to_string(e)).c_str() : "damage_base"); }
        s.BaseMana = u(r, "basemana"); s.BaseArmor = u(r, "basearmor"); s.AttackPower = u(r, "attackpower"); all[u(r, "class") << 8 | u(r, "level")] = s; });
    rows(at + "/creature_template.tsv", [&](Row& r) {
        CreatureTemplate t{u(r, "entry"), u(r, "exp"), u(r, "unit_class"), u(r, "BaseAttackTime"), u(r, "RangeAttackTime"), f(r, "HealthModifier"), f(r, "ManaModifier"), f(r, "ArmorModifier"), f(r, "DamageModifier"), f(r, "BaseVariance"), f(r, "RangeVariance")};
        check(&t);
        for (uint32 level : {u(r, "minlevel"), u(r, "maxlevel")})
        {
            auto i = all.find(t.unit_class << 8 | level); if (i == all.end()) continue;
            Creature c{&t, &i->second}; float a = 0, b = 0; c.CalculateMinMaxDamage(BASE_ATTACK, false, true, a, b, 0);
            printf("%u %u %u %u %.0f %llu %llu %u\n", t.Entry, level, std::max<uint32>(1, i->second.GenerateHealth(&t)), i->second.GenerateMana(&t), i->second.GenerateArmor(&t), (unsigned long long)(a * 10.0f + 0.5f), (unsigned long long)(b * 10.0f + 0.5f), t.BaseAttackTime);
        } });
}
