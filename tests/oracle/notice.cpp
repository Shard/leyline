// Who notices whom, by AzerothCore's own WorldObject::CanDetectInvisibilityOf and CanDetectStealthOf, for
// comparison with `overlooks` in src/game/classes/kits.blood. tools/oracle cuts these and what they ask of a Position out
// of the server's files (GPL-2.0-or-later); the rest here stands in for the objects around them. What an aura
// does to the five sums is what its handler says: 16 and 154 add to stealth, 17 to its detection, 18 to
// invisibility and 19 to its detection. Usage: oracle-notice CASES
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>
#include <vector>
using uint8 = uint8_t; using int32 = int32_t; using uint32 = uint32_t; using uint64 = uint64_t;
enum { TYPEMASK_PLAYER = 1, TYPEMASK_GAMEOBJECT = 2, TOTAL_STEALTH_TYPES = 2, TOTAL_INVISIBILITY_TYPES = 12, SPELL_AURA_MOD_INVISIBILITY = 18, SPELL_AURA_DETECT_STEALTH = 228 };
enum StealthType : int {}; enum InvisibilityType : int {};
#include "notice_limits.inc"
struct SpellInfo { int32 most; int32 GetMaxDuration() const { return most; } };
struct AuraEffect { int kind, misc, amount; SpellInfo spell; SpellInfo const* GetSpellInfo() const { return &spell; } };
template <int N, class T> struct Sums { uint32 flags = 0; int32 v[N] = {}; void Add(int t, int a) { flags |= 1u << t; v[t] += a; } void AddValue(int t, int a) { v[t] += a; } uint32 GetFlags() const { return flags; } int32 GetValue(T t) const { return v[int(t)]; } };
struct Position {
    float m_positionX = 0, m_positionY = 0, m_positionZ = 0, m_orientation = 0;
    float GetPositionX() const { return m_positionX; } float GetPositionY() const { return m_positionY; }
    float GetExactDist(Position const* p) const { float x = p->m_positionX - m_positionX, y = p->m_positionY - m_positionY, z = p->m_positionZ - m_positionZ; return std::sqrt(x * x + y * y + z * z); }
    float GetExactDist2dSq(Position const* p) const { float x = p->m_positionX - m_positionX, y = p->m_positionY - m_positionY; return x * x + y * y; }
    static float NormalizeOrientation(float o) { if (o < 0) { float mod = o * -1; mod = std::fmod(mod, 2.0f * static_cast<float>(M_PI)); mod = -mod + 2.0f * static_cast<float>(M_PI); return mod; } return std::fmod(o, 2.0f * static_cast<float>(M_PI)); }
    static float getAngle(float x1, float y1, float x2, float y2) { float dx = x2 - x1, dy = y2 - y1; float a = std::atan2(dy, dx); return a >= 0 ? a : 2 * float(M_PI) + a; }
    float GetAngle(Position const* o) const { return getAngle(m_positionX, m_positionY, o->m_positionX, o->m_positionY); }
    bool HasInArc(float arc, Position const* obj, float targetRadius = 0.0f) const;
};
struct Unit; struct Player; struct Creature; struct GameObject;
struct WorldObject : Position {
    bool player = false, alive = true; uint32 level = 1; float reach = 1.5f; std::vector<AuraEffect> all;
    Sums<TOTAL_STEALTH_TYPES, StealthType> m_stealth, m_stealthDetect; Sums<TOTAL_INVISIBILITY_TYPES, InvisibilityType> m_invisibility, m_invisibilityDetect;
    bool isType(int m) const { return m == TYPEMASK_PLAYER && player; } bool IsUnit() const { return true; }
    uint32 getLevelForTarget(WorldObject const*) const { return level; }
    Player const* ToPlayer() const { return player ? (Player const*)this : nullptr; } Creature const* ToCreature() const { return player ? nullptr : (Creature const*)this; } Unit const* ToUnit() const { return (Unit const*)this; }
    bool CanDetectInvisibilityOf(WorldObject const* obj) const; bool CanDetectStealthOf(WorldObject const* obj, bool checkAlert) const;
};
struct Unit : WorldObject {
    using AuraEffectList = std::vector<AuraEffect*>;
    AuraEffectList held; mutable AuraEffectList some;
    bool IsAlive() const { return alive; } bool IsPlayer() const { return player; } float GetCombatReach() const { return reach; }
    AuraEffectList const& GetAuraEffectsByType(int k) const { some.clear(); for (auto& e : all) if (e.kind == k) some.push_back(const_cast<AuraEffect*>(&e)); return some; }
    bool HasAuraTypeWithMiscvalue(int k, int m) const { for (auto& e : all) if (e.kind == k && e.misc == m) return true; return false; }
};
struct Player : Unit { }; struct Creature : Unit { float m_CombatDistance = 0; float GetAttackDistance(Unit const*) const { return 0; } }; struct GameObject : WorldObject { Unit* GetOwner() { return nullptr; } };
#include "notice.inc"

static std::mt19937 dice(4);
static int upto(int n) { return int(dice() % n); }
static float within(float a, float b) { return a + (b - a) * float(dice() % 100000) / 100000.0f; }
static std::string under(Unit& u, bool shy) {
    static int const steps[] = { 1, 5, 10, 15, 70, 100, 150, 280, 350, 400 };
    std::string s;
    for (int n = upto(4); n > 0; --n) {
        static int const kinds[] = { 16, 16, 17, 18, 18, 19, 19, 154, 228 }; int k = kinds[upto(9)];
        if (k == 16 && !shy && upto(3)) k = 17;
        int m = k == 18 || k == 19 ? (upto(3) ? 0 : upto(12)) : upto(6) ? 0 : 1, a = steps[upto(10)], most = upto(3) ? 10000 : -1;
        u.all.push_back({ k, m, a, { most } });
        if (k == 16) u.m_stealth.Add(m, a); if (k == 154) u.m_stealth.AddValue(m, a); if (k == 17) u.m_stealthDetect.Add(m, a);
        if (k == 18) u.m_invisibility.Add(m, a); if (k == 19) u.m_invisibilityDetect.Add(m, a);
        s += (s.empty() ? "" : ",") + std::to_string(k) + ":" + std::to_string(m) + ":" + std::to_string(a) + ":" + std::to_string(most);
    }
    return s.empty() ? "-" : s;
}
int main(int argc, char** argv) {
    if (argc < 2) return 1;
    for (int n = atoi(argv[1]); n > 0; --n) {
        Unit me, you; me.player = upto(2); me.alive = !me.player || upto(12) > 0; me.level = 1 + upto(83); me.reach = me.player ? 1.5f : within(0.5f, 9.0f); you.player = true;
        me.m_orientation = within(0.0f, 6.28f); float far = within(0.0f, upto(2) ? 6.0f : 60.0f), way = within(0.0f, 6.28f);
        me.m_positionX = within(-9000, 9000); me.m_positionY = within(-9000, 9000); you.m_positionX = me.m_positionX + far * std::cos(way); you.m_positionY = me.m_positionY + far * std::sin(way); you.m_positionZ = within(0, 3);
        std::string mine = under(me, false), yours = under(you, true);
        bool sees = me.CanDetectInvisibilityOf(&you) && me.CanDetectStealthOf(&you, false);
        printf("N %d %d %u %.9g %.9g %.9g %.9g %.9g %.9g %.9g %s %s|%d\n", me.player, me.alive, me.level, me.reach, me.m_positionX, me.m_positionY, me.m_orientation, you.m_positionX, you.m_positionY, you.m_positionZ, mine.c_str(), yours.c_str(), sees);
    }
}
