// Which line of every loot table asks something, and which of 64 made-up players it lets have the thing,
// for comparison with game/claims.blood. tools/oracle cuts how a table takes up its lines and their
// conditions out of AzerothCore's LootMgr.cpp, and how a list of them is judged out of its ConditionMgr.cpp
// (both GPL-2.0-or-later), with the kinds of condition that loot has; the rest here stands in for the
// server around them. What the players are like comes out of a hash that game/claims_lines.blood
// reckons the same way. A condition on a line that stands for a whole table is left out: nothing asks it.
// Usage: oracle-claims TABLES_DIR
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <list>
#include <map>
#include <set>
#include <string>
#include <vector>
using uint8 = uint8_t; using int8 = int8_t; using uint16 = uint16_t; using int32 = int32_t; using uint32 = uint32_t; using int64 = int64_t; using uint64 = uint64_t;
#define LOG_DEBUG(...)
#define LOG_ERROR(...)
#define ASSERT(...)
static uint32 pot(uint32 a, uint32 b) { uint32 h = (a * 2654435761u) ^ (b * 40503u + 977u); h ^= h >> 15; h *= 2246822519u; return h ^ h >> 13; }
static uint32 k; static std::set<uint32> again; static std::vector<uint32> lands;

enum { ALLIANCE = 469, HORDE = 67, TEAM_ALLIANCE = 0, TEAM_HORDE = 1 };
struct ObjectGuid { uint64 v; explicit ObjectGuid(uint64 x) : v(x) {} bool operator==(ObjectGuid const& o) const { return v == o.v; } };
#include "claims_types.inc"
struct FactionEntry { uint32 id; }; struct Factions { FactionEntry const* LookupEntry(uint32 id) const { static FactionEntry e; e.id = id; return &e; } }; static Factions sFactionStore;
struct Reputations { uint32 GetRank(FactionEntry const* f) const { return pot(f->id, k + 500) % 8; } };
struct InstanceScript {
    uint32 GetData(uint32 a) const { return pot(a, k + 800) % 6; } ObjectGuid GetGuidData(uint32) const { return ObjectGuid(0); }
    EncounterState GetBossState(uint32) const { return TO_BE_DECIDED; } uint64 GetData64(uint32) const { return 0; }
};
struct Map { InstanceScript s; bool IsDungeon() const { return true; } Map* ToInstanceMap() { return this; } InstanceScript* GetInstanceScript() { return &s; } uint32 GetSpawnMode() const { return k % 4; } uint32 GetDifficulty() const { return k % 4; } };
struct GameObject { GOState GetGoState() const { return GO_STATE_READY; } };
struct Player; struct Unit;
struct WorldObject { Map m; Unit* ToUnit(); Map* GetMap() { return &m; } uint32 GetMapId() const { return lands[k % lands.size()]; } };
static uint32 race() { static uint32 const r[] = {1, 2, 3, 5, 6, 8, 10, 11}; return r[k % 8]; }
struct Unit : WorldObject {
    Player* GetCharmerOrOwnerPlayerOrPlayerItself(); Player* ToPlayer();
    bool HasAuraEffect(uint32 a, uint8 e) const { return pot(a, k + 100) >> e & 1; }
    uint32 getClassMask() const { static uint32 const c[] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 11}; return 1u << (c[k % 10] - 1); }
};
struct Player : Unit {
    bool worn(uint32 i) const { return pot(i, k + 400) & 1; }
    bool HasItemCount(uint32 i, uint32 n, bool bank) const { return pot(i, k + 200) % 4 + worn(i) + (bank ? pot(i, k + 300) % 2 : 0) >= n; }
    bool HasItemOrGemWithIdEquipped(uint32 i, uint32) const { return worn(i); }
    Reputations GetReputationMgr() const { return {}; }
    uint32 GetTeamId() const { return race() == 1 || race() == 3 || race() == 11 ? TEAM_ALLIANCE : TEAM_HORDE; }
    uint32 GetBaseSkillValue(uint32 s) const { static uint32 const v[] = {0, 1, 75, 225, 450}; return v[pot(s, k + 600) % 5]; }
    bool HasSkill(uint32 s) const { return GetBaseSkillValue(s) > 0; }
    // What can be done again isn't kept as done.
    QuestStatus GetQuestStatus(uint32 q) const { static QuestStatus const s[] = {QUEST_STATUS_NONE, QUEST_STATUS_COMPLETE, QUEST_STATUS_INCOMPLETE, QUEST_STATUS_FAILED, QUEST_STATUS_REWARDED}; auto v = s[pot(q, k) % 5]; return v == QUEST_STATUS_REWARDED && again.count(q) ? QUEST_STATUS_NONE : v; }
    bool GetQuestRewardStatus(uint32 q) const { return GetQuestStatus(q) == QUEST_STATUS_REWARDED; }
    bool HasSpell(uint32 s) const { return pot(s, k + 900) & 1; }
    ObjectGuid GetGUID() const { return ObjectGuid(1); }
};
Unit* WorldObject::ToUnit() { return static_cast<Unit*>(this); }
Player* Unit::GetCharmerOrOwnerPlayerOrPlayerItself() { return static_cast<Player*>(this); } Player* Unit::ToPlayer() { return static_cast<Player*>(this); }
static GameObject* GetClosestGameObjectWithEntry(WorldObject*, uint32 e, float) { static GameObject g; return pot(e, k + 1000) & 1 ? &g : nullptr; }
struct Events { bool IsActiveEvent(uint32 e) const { return pot(e, k + 700) & 1; } }; static Events events, *sGameEventMgr = &events;
struct Finder { bool IsPlayerQueuedForRandomDungeon(ObjectGuid) const { return false; } }; static Finder finder, *sLFGMgr = &finder;
enum Difficulty : uint8 {};

struct ConditionSourceInfo;
struct Condition {
    uint32 SourceType = 0, SourceGroup = 0; int32 SourceEntry = 0; uint32 SourceId = 0, ElseGroup = 0; ConditionTypes ConditionType = CONDITION_NONE;
    uint32 ConditionValue1 = 0, ConditionValue2 = 0, ConditionValue3 = 0, ReferenceId = 0; uint8 ConditionTarget = 0; bool NegativeCondition = false;
    bool isLoaded() const { return ConditionType > CONDITION_NONE || ReferenceId; }
    bool Meets(ConditionSourceInfo& sourceInfo);
};
using ConditionList = std::list<Condition*>; using ConditionReferenceContainer = std::map<uint32, ConditionList>;
struct ConditionSourceInfo { WorldObject* mConditionTargets[MAX_CONDITION_TARGETS] = {}; Condition* mLastFailedCondition = nullptr; };
struct ConditionMgr { ConditionReferenceContainer ConditionReferenceStore; bool IsObjectMeetToConditionList(ConditionSourceInfo& sourceInfo, ConditionList const& conditions); bool IsObjectMeetToConditions(ConditionSourceInfo& sourceInfo, ConditionList const& conditions); };

struct LootStoreItem { uint32 itemid; int32 reference; float chance; uint8 groupid; ConditionList conditions; };
using LootStoreItemList = std::list<LootStoreItem*>;
struct LootTemplate {
    struct LootGroup { LootStoreItemList ExplicitlyChanced, EqualChanced; void AddEntry(LootStoreItem*); LootStoreItemList* GetExplicitlyChancedItemList() { return &ExplicitlyChanced; } LootStoreItemList* GetEqualChancedItemList() { return &EqualChanced; } };
    using LootGroups = std::vector<LootGroup*>;
    LootStoreItemList Entries; LootGroups Groups;
    void AddEntry(LootStoreItem* item); bool addConditionItem(Condition* cond);
};
#include "claims.inc"

struct Table {
    std::map<std::string, size_t> col; std::ifstream f; std::vector<std::string> v;
    static std::vector<std::string> cut(std::string const& l) { std::vector<std::string> v; size_t at = 0, to; while ((to = l.find('\t', at)) != std::string::npos) { v.push_back(l.substr(at, to - at)); at = to + 1; } v.push_back(l.substr(at)); return v; }
    explicit Table(std::string const& p) : f(p) { std::string l; if (!std::getline(f, l)) { fprintf(stderr, "cannot read %s\n", p.c_str()); exit(1); } auto h = cut(l); for (size_t i = 0; i < h.size(); ++i) col[h[i]] = i; }
    bool next() { std::string l; if (!std::getline(f, l)) return false; v = cut(l); return true; }
    long long n(char const* c) const { return atoll(v[col.at(c)].c_str()); } float x(char const* c) const { return strtof(v[col.at(c)].c_str(), nullptr); }
};

int main(int argc, char** argv)
{
    if (argc != 2) return 2;
    std::string dir = argv[1];
    { Table t(dir + "/quest_template_addon.tsv"); while (t.next()) if (t.n("SpecialFlags") & 1) again.insert(t.n("ID")); }
    std::vector<Condition*> all;
    { Table t(dir + "/conditions.tsv"); while (t.next()) {
        auto s = t.n("SourceTypeOrReferenceId"), y = t.n("ConditionTypeOrReference"); if (s < 1 || s > 12) continue;
        if (y < 0) { fprintf(stderr, "a condition refers to others: compare those too\n"); return 1; }
        auto c = new Condition; c->SourceType = s; c->SourceGroup = t.n("SourceGroup"); c->SourceEntry = t.n("SourceEntry"); c->ElseGroup = t.n("ElseGroup"); c->ConditionType = ConditionTypes(y); c->ConditionTarget = t.n("ConditionTarget");
        c->ConditionValue1 = t.n("ConditionValue1"); c->ConditionValue2 = t.n("ConditionValue2"); c->ConditionValue3 = t.n("ConditionValue3"); c->NegativeCondition = t.n("NegativeCondition"); all.push_back(c);
        if (y == CONDITION_MAPID) lands.push_back(c->ConditionValue1);
    } }
    std::sort(lands.begin(), lands.end()); lands.erase(std::unique(lands.begin(), lands.end()), lands.end());
    char const* names[] = {"creature", "disenchant", "fishing", "gameobject", "item", "mail", "milling", "pickpocketing", "prospecting", "reference", "skinning", "spell"};
    ConditionMgr judge;
    for (uint32 s = 1; s <= 12; ++s) {
        std::map<uint32, LootTemplate> tables; std::vector<std::pair<uint32, LootStoreItem*>> lines;
        Table t(dir + "/" + names[s - 1] + "_loot_template.tsv");
        while (t.next()) { auto l = new LootStoreItem{ uint32(t.n("Item")), int32(t.n("Reference")), t.x("Chance"), uint8(t.n("GroupId")), {} }; uint32 e = t.n("Entry"); tables[e].AddEntry(l); lines.push_back({e, l}); }
        for (auto c : all) if (c->SourceType == s && tables.count(c->SourceGroup)) tables[c->SourceGroup].addConditionItem(c);
        for (auto& [e, l] : lines) {
            if (l->reference || l->conditions.empty()) continue;
            uint64 may = 0;
            for (k = 0; k < 64; ++k) { Player p; ConditionSourceInfo i; i.mConditionTargets[0] = &p; if (judge.IsObjectMeetToConditions(i, l->conditions)) may |= 1ull << k; }
            printf("%u %u %u %u %u %llu\n", s, e, l->itemid, uint32(l->groupid), uint32(l->chance > 0), (unsigned long long)may);
        }
    }
}
