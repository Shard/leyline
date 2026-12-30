// Which casts AzerothCore keeps when they come too early, by its own Player::CanExecutePendingSpellCastRequest and
// CanRequestSpellCast, for comparison with `Cooldowns.timing` in src/game/spells/early.blood. tools/oracle cuts these and
// what they ask out of the server's files (GPL-2.0-or-later); the rest here stands in for the player around them.
// Usage: oracle-early CASES
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <random>
#include <unordered_map>
using int32 = int32_t; using uint8 = uint8_t; using uint32 = uint32_t;
enum { SPELL_STATE_PREPARING = 1, SPELL_STATE_CASTING, SPELL_STATE_FINISHED, SPELL_STATE_DELAYED = 5, SPELL_ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 1 };
static uint32 const NOW = 10'000'000;
static uint32 getMSTime() { return NOW; }
static uint32 getMSTimeDiff(uint32 a, uint32 b) { return b - a; }
struct GameTime { struct T { uint32 count() const { return NOW; } }; static T GetGameTimeMS() { return {}; } };
struct WorldPacket {};
struct SpellInfo { uint32 Id, category, StartRecoveryCategory, StartRecoveryTime = 1500; uint32 GetCategory() const { return category; } bool IsAutoRepeatRangedSpell() const { return false; } bool HasAttribute(int) const { return false; } };
struct Spell { SpellInfo const* m_spellInfo; int state, whole; int32 m_timer; int getState() const { return state; } int GetCastTime() const { return whole; } int32 GetCastTimeRemaining() { return m_timer; } };
enum { CONFIG_SPELL_QUEUE_ENABLED, CONFIG_SPELL_QUEUE_WINDOW };
struct World { uint32 set[2]; bool getBoolConfig(int k) const { return set[k]; } uint32 getIntConfig(int k) const { return set[k]; } template <class T> void SetConfigValue(int k, char const*, T v) { set[k] = v; } void defaults(); } world;
#define sWorld (&world)
#include "early_types.inc"
struct Unit { Spell* m_currentSpells[CURRENT_MAX_SPELL] = {}; Spell* GetCurrentSpell(uint32 k) const { return m_currentSpells[k]; } bool IsNonMeleeSpellCast(bool withDelayed, bool skipChanneled = false, bool skipAutorepeat = false, bool isAutoshoot = false, bool skipInstant = true) const; };
struct Player : Unit {
    uint32 own = 0; GlobalCooldownMgr global; std::deque<PendingSpellCastRequest> SpellQueue;
    GlobalCooldownMgr& GetGlobalCooldownMgr() { return global; } uint32 GetSpellCooldownDelay(uint32) const { return own; }
    uint32 GetSpellQueueWindow() const; PendingSpellCastRequest const* GetCastRequest(uint32 category) const; bool CanExecutePendingSpellCastRequest(SpellInfo const*); bool CanRequestSpellCast(SpellInfo const*);
};
#include "early.inc"

static std::mt19937 dice(5);
static int upto(int n) { return int(dice() % n); }
/// Mostly nothing, or about as long as a cast may come too early.
static uint32 some() { return upto(3) == 0 ? 0 : upto(3) == 0 ? 398 + upto(5) : 1 + upto(900); }
int main(int argc, char** argv) {
    if (argc < 2) return 1;
    world.defaults();
    for (int n = atoi(argv[1]); n > 0; --n) {
        // Many start no global cooldown of their own, and wait for another's nevertheless.
        SpellInfo sp{ 1, 0, upto(4) ? 133u : 0u, upto(3) ? 1500u : 0u }, other{ 2, 0, upto(4) ? 133u : 0u };
        uint32 global = some(), own = upto(2) ? 0 : some(), cast = upto(2) ? 0 : some(), channel = upto(4) ? 0 : some();
        Player p; p.own = own;
        if (global) p.global.m_GlobalCooldowns[other.StartRecoveryCategory] = GlobalCooldown(1500, NOW - (1500 - global));
        Spell going{ &other, SPELL_STATE_PREPARING, 3000, int32(cast) }, held{ &other, SPELL_STATE_CASTING, 0, int32(channel) }, swing{ &other, SPELL_STATE_PREPARING, 0, 0 };
        if (cast) p.m_currentSpells[CURRENT_GENERIC_SPELL] = &going;
        if (channel) p.m_currentSpells[CURRENT_CHANNELED_SPELL] = &held;
        if (!upto(4)) p.m_currentSpells[CURRENT_MELEE_SPELL] = &swing;
        char const* how = p.CanExecutePendingSpellCastRequest(&sp) ? "right" : p.CanRequestSpellCast(&sp) ? "near" : "far";
        printf("E %u %u %u %u %u %u|%s\n", sp.StartRecoveryCategory, other.StartRecoveryCategory, global, own, cast, sp.StartRecoveryTime, how);
    }
}
