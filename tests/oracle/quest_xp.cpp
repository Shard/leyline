// AzerothCore's own reward formulas over every quest and level, for comparison with src/game/quests/quest.blood.
// tools/oracle cuts the three functions out of its QuestDef.cpp (GPL-2.0-or-later); the rest here stands in
// for the server around them. Usage: oracle-quest quest_template.tsv DBC_DIR
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>
using uint8 = uint8_t; using int32 = int32_t; using uint32 = uint32_t; using uint64 = uint64_t;
enum { COPPER = 1, GT_MAX_LEVEL = 100, QUEST_FLAGS_NO_MONEY_FROM_XP = 0x100, CONFIG_MAX_PLAYER_LEVEL, RATE_REWARD_BONUS_MONEY };
struct QuestXPEntry { uint32 id; uint32 Exp[10]; };
struct TeamContributionPointsEntry { float value; };
template <class T> struct Store { std::map<uint32, T> m; T const* LookupEntry(uint32 id) const { auto i = m.find(id); return i == m.end() ? nullptr : &i->second; } };
static Store<QuestXPEntry> sQuestXPStore; static Store<TeamContributionPointsEntry> sTeamContributionPointsStore;
struct World { uint32 getIntConfig(int) const { return 80; } float getRate(int) const { return 1.0f; } }; static World world; static World* sWorld = &world;
struct Quest {
    int32 Level; uint32 RewardXPDifficulty, Flags, RewardHonor; float RewardKillHonor;
    bool HasFlag(uint32 f) const { return (Flags & f) != 0; }
    uint32 GetRewHonorAddition() const { return RewardHonor; }
    float GetRewHonorMultiplier() const { return RewardKillHonor; }
    uint32 XPValue(uint8 playerLevel) const; uint32 GetRewMoneyMaxLevel() const; uint32 CalculateHonorGain(uint8 level) const;
};
#include "quest_xp.inc"

static std::vector<char> slurp(std::string const& p) { std::ifstream f(p, std::ios::binary); std::vector<char> v((std::istreambuf_iterator<char>(f)), {}); if (v.size() < 20) { fprintf(stderr, "cannot read %s\n", p.c_str()); exit(1); } return v; }
static uint32 word(std::vector<char> const& v, size_t at) { uint32 x; memcpy(&x, &v[at], 4); return x; }

int main(int argc, char** argv)
{
    if (argc != 3) return 2;
    std::string dbc = argv[2];
    auto x = slurp(dbc + "/QuestXP.dbc");
    for (uint32 i = 0; i < word(x, 4); ++i) { QuestXPEntry e; memcpy(&e, &x[20 + i * word(x, 12)], sizeof e); sQuestXPStore.m[e.id] = e; }
    auto h = slurp(dbc + "/TeamContributionPoints.dbc");
    for (uint32 i = 0; i < word(h, 4); ++i) { TeamContributionPointsEntry e; memcpy(&e.value, &h[24 + i * word(h, 12)], 4); sTeamContributionPointsStore.m[word(h, 20 + i * word(h, 12))] = e; }
    std::ifstream f(argv[1]); std::string line, cell; std::map<std::string, size_t> col;
    std::getline(f, line); { std::istringstream s(line); for (size_t i = 0; std::getline(s, cell, '\t'); ++i) col[cell] = i; }
    while (std::getline(f, line))
    {
        std::vector<std::string> v; std::istringstream s(line); while (std::getline(s, cell, '\t')) v.push_back(cell);
        auto n = [&](char const* c) { return std::atoll(v[col.at(c)].c_str()); };
        Quest q{ int32(n("QuestLevel")), uint32(n("RewardXPDifficulty")), uint32(n("Flags")), uint32(n("RewardHonor")), std::strtof(v[col.at("RewardKillHonor")].c_str(), nullptr) };
        uint64 hash = 14695981039346656037ull; uint64 xp = 0;
        auto mix = [&](uint64 a) { hash = (hash ^ a) * 1099511628211ull; };
        for (int level = 1; level <= 80; ++level) { uint32 one = q.XPValue(level); xp += one; mix(one); mix(q.CalculateHonorGain(level)); }
        mix(q.GetRewMoneyMaxLevel());
        printf("%lld %llu %llu\n", n("ID"), (unsigned long long)xp, (unsigned long long)hash);
    }
}
