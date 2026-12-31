// Which line of every loot table, which item, line of a menu and quest asks something, and which of 64
// made-up players answer it, for comparison with src/game/items/claims.blood, told.blood and quest.blood. tools/oracle
// cuts how a table takes up its lines and their conditions, and what an item asks by itself, out of
// AzerothCore's LootMgr.cpp, and how a list of conditions is judged out of its ConditionMgr.cpp
// (both GPL-2.0-or-later), with the kinds that these have; the rest here stands in for the server around
// them. What the players and those they talk to are like comes out of a hash that src/game/compare/claims_lines.blood
// reckons the same way. A condition on a line that stands for a whole table is left out: nothing asks it.
// So are menus' lines about quests that shut each other out, and about where zeppelins are.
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
#define ABORT() abort()
static uint32 pot(uint32 a, uint32 b) { uint32 h = (a * 2654435761u) ^ (b * 40503u + 977u); h ^= h >> 15; h *= 2246822519u; return h ^ h >> 13; }
static uint32 k; static std::set<uint32> again, real; static std::vector<uint32> lands, zones, areas, folk;

enum { ALLIANCE = 469, HORDE = 67, TEAM_ALLIANCE = 0, TEAM_HORDE = 1 };
struct ObjectGuid { uint64 v; explicit ObjectGuid(uint64 x) : v(x) {} bool operator==(ObjectGuid const& o) const { return v == o.v; } };
#include "claims_types.inc"
struct FactionEntry { uint32 id; }; struct Factions { FactionEntry const* LookupEntry(uint32 id) const { static FactionEntry e; e.id = id; return &e; } }; static Factions sFactionStore;
struct Reputations { uint32 GetRank(FactionEntry const* f) const { return pot(f->id, k + 500) % 8; } };
struct InstanceScript {
    uint32 GetData(uint32 a) const { return pot(a, k + 800) % 6; } ObjectGuid GetGuidData(uint32) const { return ObjectGuid(0); }
    EncounterState GetBossState(uint32 b) const { return EncounterState(b < 64 ? pot(b, k + 1300) % 6 : TO_BE_DECIDED); } uint64 GetData64(uint32) const { return 0; }
};
struct Map { InstanceScript s; bool IsDungeon() const { return true; } Map* ToInstanceMap() { return this; } InstanceScript* GetInstanceScript() { return &s; } uint32 GetSpawnMode() const { return k % 4; } uint32 GetDifficulty() const { return k % 4; } };
struct GameObject { GOState GetGoState() const { return GO_STATE_READY; } uint32 GetSpawnId() const { return 0; } };
struct Player; struct Unit; struct Creature { uint32 GetSpawnId() const { return 0; } };
enum { TYPEID_UNIT = 3, TYPEID_PLAYER = 4, TYPEID_GAMEOBJECT = 5, UNIT_FLAG_NON_ATTACKABLE = 2, UNIT_FLAG_NOT_SELECTABLE = 0x2000000 };
struct WorldObject {
    Map m; bool npc = false; Unit* ToUnit(); Map* GetMap() { return &m; } uint32 GetMapId() const { return lands[k % lands.size()]; }
    uint32 GetZoneId() const { return npc ? 0 : zones[k % zones.size()]; } uint32 GetAreaId() const { return npc ? 0 : areas[k % areas.size()]; }
    int GetTypeId() const { return npc ? TYPEID_UNIT : TYPEID_PLAYER; } uint32 GetEntry() const { return npc ? folk[k % folk.size()] : 0; }
    Creature* ToCreature() const { static Creature c; return &c; } GameObject* ToGameObject() const { static GameObject g; return &g; }
};
static uint32 race() { static uint32 const r[] = {1, 2, 3, 5, 6, 8, 10, 11}; return r[k % 8]; }
struct Unit : WorldObject {
    Player* GetCharmerOrOwnerPlayerOrPlayerItself(); Player* ToPlayer();
    bool HasAuraEffect(uint32 a, uint8 e) const { return pot(a, k + (npc ? 1100 : 100)) >> e & 1; }
    bool HasUnitFlag(int) const { return false; } bool IsAlive() const { return true; } uint32 GetLevel() const { return 1 + pot(7, k) % 80; } uint32 getRaceMask() const { return 1u << (race() - 1); }
    uint32 getClassMask() const { static uint32 const c[] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 11}; return 1u << (c[k % 10] - 1); }
};
struct Player : Unit {
    bool worn(uint32 i) const { return pot(i, k + 400) & 1; }
    bool HasItemCount(uint32 i, uint32 n, bool bank) const { return pot(i, k + 200) % 4 + worn(i) + (bank ? pot(i, k + 300) % 2 : 0) >= n; }
    bool HasItemOrGemWithIdEquipped(uint32 i, uint32) const { return worn(i); }
    Reputations GetReputationMgr() const { return {}; }
    uint32 GetTeamId(bool = false) const { return race() == 1 || race() == 3 || race() == 11 ? TEAM_ALLIANCE : TEAM_HORDE; }
    uint32 GetBaseSkillValue(uint32 s) const { static uint32 const v[] = {0, 1, 75, 225, 450}; return v[pot(s, k + 600) % 5]; }
    bool HasSkill(uint32 s) const { return GetBaseSkillValue(s) > 0; }
    // What can be done again isn't kept as done, and nobody had a quest that there isn't.
    QuestStatus GetQuestStatus(uint32 q) const { static QuestStatus const s[] = {QUEST_STATUS_NONE, QUEST_STATUS_COMPLETE, QUEST_STATUS_INCOMPLETE, QUEST_STATUS_FAILED, QUEST_STATUS_REWARDED}; auto v = real.count(q) ? s[pot(q, k) % 5] : QUEST_STATUS_NONE; return v == QUEST_STATUS_REWARDED && again.count(q) ? QUEST_STATUS_NONE : v; }
    bool GetQuestRewardStatus(uint32 q) const { return GetQuestStatus(q) == QUEST_STATUS_REWARDED; }
    bool HasSpell(uint32 s) const { return pot(s, k + 900) & 1; }
    ObjectGuid GetGUID() const { return ObjectGuid(1); }
    bool HasAchieved(uint32 a) const { return pot(a, k + 1400) & 1; } bool IsDailyQuestDone(uint32 q) const { return pot(q, k + 1500) & 1; } uint32 getGender() const { return k / 8 % 2; }
    static uint32 GetDrunkenstateByValue(uint8) { return 0; } uint8 GetDrunkValue() const { return 0; }
    // Whether something needed for a quest is, isn't asked here.
    bool HasQuestForItem(uint32) const { return true; }
};
Unit* WorldObject::ToUnit() { return static_cast<Unit*>(this); }
Player* Unit::GetCharmerOrOwnerPlayerOrPlayerItself() { return npc ? nullptr : static_cast<Player*>(this); } Player* Unit::ToPlayer() { return static_cast<Player*>(this); }
static GameObject* GetClosestGameObjectWithEntry(WorldObject*, uint32 e, float) { static GameObject g; return pot(e, k + 1000) & 1 ? &g : nullptr; }
struct Events { bool IsActiveEvent(uint32 e) const { return pot(e, k + 700) & 1; } }; static Events events, *sGameEventMgr = &events;
struct Finder { bool IsPlayerQueuedForRandomDungeon(ObjectGuid) const { return false; } }; static Finder finder, *sLFGMgr = &finder;
enum Difficulty : uint8 {};
static Creature* GetClosestCreatureWithEntry(WorldObject* o, uint32 e, float, bool alive) { static Creature c; return pot(e, k + 1200) % 3 == (alive ? 1 : 2) || (alive && !o->npc && folk[k % folk.size()] == e) ? &c : nullptr; }
// The scourge invades nothing, and nobody has won a contest.
struct Weather { uint32 getWorldState(uint32) const { return 0; } bool IsConditionFulfilled(uint32, uint32) const { return false; } }; static Weather weather, *sWorldState = &weather;

struct ConditionSourceInfo;
struct Condition {
    uint32 SourceType = 0, SourceGroup = 0; int32 SourceEntry = 0; uint32 SourceId = 0, ElseGroup = 0; ConditionTypes ConditionType = CONDITION_NONE;
    uint32 ConditionValue1 = 0, ConditionValue2 = 0, ConditionValue3 = 0, ReferenceId = 0; uint8 ConditionTarget = 0; bool NegativeCondition = false;
    bool isLoaded() const { return ConditionType > CONDITION_NONE || ReferenceId; }
    bool Meets(ConditionSourceInfo& sourceInfo);
};
using ConditionList = std::list<Condition*>; using ConditionReferenceContainer = std::map<uint32, ConditionList>;
struct ConditionSourceInfo { WorldObject* mConditionTargets[MAX_CONDITION_TARGETS] = {}; Condition* mLastFailedCondition = nullptr; };
struct ConditionMgr { ConditionReferenceContainer ConditionReferenceStore; bool IsObjectMeetToConditionList(ConditionSourceInfo& sourceInfo, ConditionList const& conditions); bool IsObjectMeetToConditions(ConditionSourceInfo& sourceInfo, ConditionList const& conditions); bool IsObjectMeetToConditions(Player*, ConditionList const&) { return true; } };
static ConditionMgr judge, *sConditionMgr = &judge;

struct LootStoreItem { uint32 itemid; int32 reference; float chance; uint8 groupid; ConditionList conditions; };
using LootStoreItemList = std::list<LootStoreItem*>;
struct LootTemplate {
    struct LootGroup { LootStoreItemList ExplicitlyChanced, EqualChanced; void AddEntry(LootStoreItem*); LootStoreItemList* GetExplicitlyChancedItemList() { return &ExplicitlyChanced; } LootStoreItemList* GetEqualChancedItemList() { return &EqualChanced; } };
    using LootGroups = std::vector<LootGroup*>;
    LootStoreItemList Entries; LootGroups Groups;
    void AddEntry(LootStoreItem* item); bool addConditionItem(Condition* cond);
};
// An item, as far as it asks anything itself.
enum { ITEM_CLASS_RECIPE = 9, BIND_WHEN_PICKED_UP = 1, DISABLE_TYPE_LOOT = 1 };
struct ItemTemplate {
    uint32 Class, Bonding, Flags, Flags2, FlagsCu, RequiredSkill, MaxCount, StartQuest; struct { uint32 SpellId; } Spells[2];
    bool HasFlag(ItemFlags f) const { return Flags & f; } bool HasFlag2(ItemFlags2 f) const { return Flags2 & f; } bool HasFlagCu(ItemFlagsCustom f) const { return FlagsCu & f; }
};
struct Quest { uint32 prev; uint32 GetPrevQuestId() const { return prev; } };
struct ObjectMgr {
    std::map<uint32, ItemTemplate> items; std::map<uint32, Quest> quests;
    ItemTemplate const* GetItemTemplate(uint32 i) const { auto x = items.find(i); return x == items.end() ? nullptr : &x->second; } Quest const* GetQuestTemplate(uint32 q) const { auto x = quests.find(q); return x == quests.end() ? nullptr : &x->second; }
};
static ObjectMgr objects, *sObjectMgr = &objects;
struct Disables { bool IsDisabledFor(int, uint32, void*) const { return false; } }; static Disables disables, *sDisableMgr = &disables;
struct Scripts { bool OnAllowedForPlayerLootCheck(Player const*, ObjectGuid) const { return true; } }; static Scripts scripts, *sScriptMgr = &scripts;
struct LootItem { uint32 itemid; bool needs_quest = false; ConditionList conditions; bool AllowedForPlayer(Player const* player, ObjectGuid source) const; };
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
    std::vector<Condition*> all; std::map<std::pair<int, std::pair<uint32, uint32>>, ConditionList> asks;
    { Table t(dir + "/conditions.tsv"); while (t.next()) {
        auto s = t.n("SourceTypeOrReferenceId"), y = t.n("ConditionTypeOrReference"); bool line = s == 14 || s == 15 || s == 19; if (!line && s != 28 && (s < 1 || s > 12)) continue;
        if (y < 0) { fprintf(stderr, "a condition refers to others: compare those too\n"); return 1; }
        auto c = new Condition; c->SourceType = s; c->SourceGroup = t.n("SourceGroup"); c->SourceEntry = t.n("SourceEntry"); c->ElseGroup = t.n("ElseGroup"); c->ConditionType = ConditionTypes(y); c->ConditionTarget = t.n("ConditionTarget");
        c->ConditionValue1 = t.n("ConditionValue1"); c->ConditionValue2 = t.n("ConditionValue2"); c->ConditionValue3 = t.n("ConditionValue3"); c->NegativeCondition = t.n("NegativeCondition"); if (line) asks[{int(s), {c->SourceGroup, uint32(c->SourceEntry)}}].push_back(c); else all.push_back(c);
        if (y == CONDITION_MAPID) lands.push_back(c->ConditionValue1); if (y == CONDITION_ZONEID) zones.push_back(c->ConditionValue1); if (y == CONDITION_AREAID) areas.push_back(c->ConditionValue1);
        if (y == CONDITION_OBJECT_ENTRY_GUID && c->ConditionValue1 == TYPEID_UNIT) folk.push_back(c->ConditionValue2);
    } }
    for (auto l : {&lands, &zones, &areas, &folk}) { std::sort(l->begin(), l->end()); l->erase(std::unique(l->begin(), l->end()), l->end()); }
    { Table t(dir + "/quest_template.tsv"); while (t.next()) objects.quests[t.n("ID")] = {0}, real.insert(t.n("ID")); }
    { Table t(dir + "/quest_template_addon.tsv"); while (t.next()) if (objects.quests.count(t.n("ID"))) objects.quests[t.n("ID")].prev = t.n("PrevQuestID"); }
    { Table t(dir + "/item_template.tsv"); while (t.next()) objects.items[t.n("entry")] = { uint32(t.n("class")), uint32(t.n("bonding")), uint32(t.n("Flags")), uint32(t.n("FlagsExtra")), uint32(t.n("flagsCustom")), uint32(t.n("RequiredSkill")), uint32(t.n("maxcount")), uint32(t.n("startquest")), {{0}, {uint32(t.n("spellid_2"))}} }; }
    for (auto& [id, i] : objects.items) {
        uint64 may = 0; for (k = 0; k < 64; ++k) { Player p; if (LootItem{id}.AllowedForPlayer(&p, ObjectGuid(0))) may |= 1ull << k; }
        // Ours lists those that ask anything, even of nobody here.
        if ((i.Flags2 & 3) || (i.Flags & ITEM_FLAG_HIDE_UNUSABLE_RECIPE) || (i.Class == 9 && i.Bonding == 1 && i.Spells[1].SpellId) || (i.StartQuest && !(i.FlagsCu & ITEM_FLAGS_CU_IGNORE_QUEST_STATUS)) || ~may) printf("0 0 %u 0 0 %llu\n", id, (unsigned long long)may);
    }
    std::set<std::pair<int, std::pair<uint32, uint32>>> there;
    { Table t(dir + "/gossip_menu.tsv"); while (t.next()) there.insert({14, {uint32(t.n("MenuID")), uint32(t.n("TextID"))}}); }
    { Table t(dir + "/gossip_menu_option.tsv"); while (t.next()) there.insert({15, {uint32(t.n("MenuID")), uint32(t.n("OptionID"))}}); }
    for (auto& q : objects.quests) there.insert({19, {0, q.first}});
    for (auto& [at, l] : asks) {
        if (!there.count(at) || std::any_of(l.begin(), l.end(), [](Condition* c) { return c->ConditionType == 101 || (c->ConditionType == CONDITION_WORLD_SCRIPT && c->ConditionValue1 >= 100000); })) continue;
        uint64 may = 0; for (k = 0; k < 64; ++k) { Player p; Player it; it.npc = true; ConditionSourceInfo i; i.mConditionTargets[0] = &p; if (at.first != 19) i.mConditionTargets[1] = &it; if (judge.IsObjectMeetToConditions(i, l)) may |= 1ull << k; }
        printf("%d %u %u 0 0 %llu\n", at.first, at.second.first, at.second.second, (unsigned long long)may);
    }
    char const* names[] = {"creature", "disenchant", "fishing", "gameobject", "item", "mail", "milling", "pickpocketing", "prospecting", "reference", "skinning", "spell"};
    for (uint32 s : {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 28}) {
        std::map<uint32, LootTemplate> tables; std::vector<std::pair<uint32, LootStoreItem*>> lines;
        Table t(dir + "/" + (s == 28 ? "player" : names[s - 1]) + "_loot_template.tsv");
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
