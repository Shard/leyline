// What a client is told as its character gains a level, by AzerothCore's own code, for comparison with `level_lines` in
// src/game/compare: every race and class from its first level to the last, by kills, by quests and by the owner's command.
// tools/oracle cuts the functions out of its files (GPL-2.0-or-later); the rest here stands in for the server around them.
// Left out: numbers of the sheet (`oracle-sheet` has those), companions, letters and achievements.
// Usage: oracle-level DBC_DIR TABLES_DIR
#include <algorithm>
#include <array>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <vector>
#define LOG_DEBUG(...) ((void)0)
#define ABORT(...) abort()
template <class T> using Optional = std::optional<T>;
#include "SharedDefines.h"
#include "DBCStructure.h"
#include "UnitDefines.h"
#include "AreaDefines.h"
#include "UpdateFields.h"
struct ObjectGuid { uint64 n; static ObjectGuid const Empty; }; ObjectGuid const ObjectGuid::Empty{0}; static uint32 MAKE_PAIR32(uint16 l, uint16 h) { return l | uint32(h) << 16; } static uint16 PAIR32_LOPART(uint32 x) { return uint16(x); } static uint16 PAIR32_HIPART(uint32 x) { return uint16(x >> 16); }
enum { SMSG_LOG_XPGAIN = 0x1D0, SMSG_LEVELUP_INFO = 0x1D4, SMSG_TALENTS_INFO = 0x4C0 };
#include "level_types.inc"
struct WorldPacket {
    int op; std::vector<uint8> b; WorldPacket(int o, size_t = 0) : op(o) {} size_t wpos() const { return b.size(); }
    template <class T> WorldPacket& operator<<(T v) { size_t n = b.size(); b.resize(n + sizeof v); memcpy(&b[n], &v, sizeof v); return *this; } template <class T> void put(size_t at, T v) { memcpy(&b[at], &v, sizeof v); }
};
struct ServerPacket { WorldPacket _worldPacket; ServerPacket(int o, size_t) : _worldPacket(o) {} virtual WorldPacket const* Write() = 0; };
namespace WorldPackets::Misc {
#include "level_packet.inc"
}
template <class T> struct Store {
    std::map<uint32, T> m; T const* LookupEntry(uint32 id) const { auto i = m.find(id); return i == m.end() ? nullptr : &i->second; } uint32 GetNumRows() const { return m.empty() ? 0 : m.rbegin()->first + 1; }
    void Load(std::string const& p, std::vector<int> const& columns, int id = 0) { // each a column of whole numbers
        std::ifstream f(p, std::ios::binary); std::vector<char> v((std::istreambuf_iterator<char>(f)), {}); uint32 h[5]; if (v.size() < 20) { fprintf(stderr, "cannot read %s\n", p.c_str()); exit(1); } memcpy(h, v.data(), 20);
        for (uint32 r = 0; r < h[1]; ++r) { uint32 const* row = reinterpret_cast<uint32 const*>(&v[20 + r * h[3]]); T t{}; uint32* o = reinterpret_cast<uint32*>(&t); for (int c : columns) *o++ = row[c]; m[row[id]] = t; }
    }
};
static Store<SkillRaceClassInfoEntry> skillRows; static Store<SkillLineEntry> sSkillLineStore; static Store<SkillTiersEntry> sSkillTiersStore; static Store<GlyphSlotEntry> sGlyphSlotStore;
typedef std::multimap<uint32, SkillRaceClassInfoEntry const*> SkillRaceClassInfoMap; typedef std::pair<SkillRaceClassInfoMap::iterator, SkillRaceClassInfoMap::iterator> SkillRaceClassInfoBounds; static SkillRaceClassInfoMap SkillRaceClassInfoBySkill;
struct PlayerClassLevelInfo { uint32 basehealth = 0, basemana = 0; }; struct PlayerLevelInfo { std::array<uint32, MAX_STATS> stats = {}; };
class Player; struct Guild { void UpdateMemberData(Player*, int, uint8) {} }; struct Pet { void SynchronizeLevelWithOwner() {} }; struct MailLevelReward { uint32 mailTemplateId, senderEntry; };
struct Tables {
    std::map<std::pair<uint32, uint32>, std::array<uint32, 7>> levels; std::map<uint32, std::array<int32, 5>> races; std::map<uint32, uint32> xp;
    void GetPlayerClassLevelInfo(uint32 c, uint8 l, PlayerClassLevelInfo* i) { auto& a = levels.at({c, l}); i->basehealth = a[0]; i->basemana = a[1]; }
    void GetPlayerLevelInfo(uint32 r, uint32 c, uint8 l, PlayerLevelInfo* i) { for (int k = 0; k < 5; ++k) i->stats[k] = levels.at({c, l})[2 + k] + races[r][k]; }
    uint32 GetXPForLevel(uint8 l) { auto i = xp.find(l); return i == xp.end() ? 0 : i->second; } MailLevelReward const* GetMailLevelReward(uint8, uint32) { return nullptr; }
} static tables, *sObjectMgr = &tables;
struct Hooks {
    bool OnPlayerCanGiveLevel(Player*, uint8) { return true; } bool OnPlayerCanGiveMailRewardAtGiveLevel(Player*, uint8) { return true; }
    void OnPlayerLevelChanged(Player*, uint8) {} void OnPlayerBeforeGetLevelForXPGain(Player*, uint8&) {} void OnPlayerCalculateTalentsPoints(Player const*, uint32&) {}
} static hooks, *sScriptMgr = &hooks;
enum { CONFIG_MAX_PLAYER_LEVEL, CONFIG_TRIAL_LEVEL_CAP, CONFIG_MAX_RECRUIT_A_FRIEND_BONUS_PLAYER_LEVEL, CONFIG_ALWAYS_MAXSKILL, CONFIG_ALWAYS_MAX_SKILL_FOR_LEVEL, RATE_TALENT };
struct World { uint32 getIntConfig(int c) const { return c == CONFIG_MAX_PLAYER_LEVEL ? 80 : 0; } bool getBoolConfig(int) const { return false; } float getRate(int) const { return 1.0f; } uint16 GetConfigMaxSkillValue() const { uint16 lvl = uint16(getIntConfig(CONFIG_MAX_PLAYER_LEVEL)); return lvl > 60 ? 300 + ((lvl - 60) * 75) / 10 : lvl * 5; } /* as World.h has it */ } static world, *sWorld = &world;
struct WorldSession { bool IsTrialAccount() const { return false; } uint32 GetRecruiterId() const { return 0; } bool HasPermission(int) const { return false; } bool PlayerLoading() const { return false; } };
namespace rbac { enum { RBAC_PERM_SKIP_CHECK_MORE_TALENTS_THAN_ALLOWED }; }
struct { int BeginTransaction() { return 0; } void CommitTransaction(int) {} } static CharacterDatabase; typedef int CharacterDatabaseTransaction; enum { MAIL_CREATURE };
struct MailSender { MailSender(int, uint32) {} }; struct MailDraft { MailDraft(uint32) {} void SendMailTo(int, Player*, MailSender) {} };
struct Unit { ObjectGuid guid; bool IsCreature() const { return true; } Unit* ToCreature() { return this; } bool hasLootRecipient() const { return true; } ObjectGuid GetGUID() const { return guid; } };
struct PlayerTaxi { std::map<uint32, bool> known; TaxiMask m_taximask{}; void SetTaximaskNode(uint32 n) { known[n] = true; } void InitTaxiNodesForLevel(uint32 race, uint32 chrClass, uint8 level); };
static TaxiMask sOldContinentsNodesMask{};
struct SkillStatusData { uint8 pos; int uState; }; typedef std::map<uint32, SkillStatusData> SkillStatusMap; struct PlayerTalent { int State; bool IsInSpec(uint8) const { return true; } }; typedef std::map<uint32, PlayerTalent*> PlayerTalentMap; static TalentSpellPos const* GetTalentSpellPos(uint32) { return nullptr; } static bool IsProfessionOrRidingSkill(uint32) { return false; }
class Player {
public:
    uint32 race, clas, f[PLAYER_END] = {}; std::string told; uint32 health = 0, mana = 0; int32 stats[MAX_STATS] = {}; uint32 m_Played_time[2] = {}; uint32 m_usedTalentCount = 0, m_questRewardTalentCount = 0, m_extraBonusTalentCount = 0, m_grantableLevels = 0; uint8 m_specsCount = 1, m_activeSpec = 0; uint16 m_Glyphs[2][6] = {}; SkillStatusMap mSkillStatus; PlayerTalentMap talents; PlayerTaxi m_taxi; WorldSession session;
    void SendDirectMessage(WorldPacket const* p) { char t[16]; snprintf(t, sizeof t, " %X:", p->op); told += t; for (uint8 x : p->b) { snprintf(t, sizeof t, "%02x", x); told += t; } }
    uint32 GetUInt32Value(uint32 i) const { return f[i]; } void SetUInt32Value(uint32 i, uint32 v) { f[i] = v; } bool HasByteFlag(int, int, int) { return false; } void SetByteFlag(int, int, int) {} bool HasPlayerFlag(uint32) const { return false; }
    uint8 GetLevel() const { return uint8(f[UNIT_FIELD_LEVEL]); } void SetLevel(uint8 l) { f[UNIT_FIELD_LEVEL] = l; } uint8 getRace(bool = false) const { return race; } uint8 getClass() const { return clas; } uint32 getRaceMask() const { return 1 << (race - 1); } bool IsClass(int c, int) const { return int(clas) == c; } uint32 GetMapId() const { return clas == CLASS_DEATH_KNIGHT ? MAP_EBON_HOLD : 0; }
    bool IsAlive() const { return true; } bool isDead() const { return false; } uint32 GetBattlegroundId() const { return 0; } uint32 GetZoneId() const { return 0; } bool HasAnyAuras(uint32, uint32) const { return false; } bool GetsRecruitAFriendBonus(bool) const { return false; } uint32 GetXPRestBonus(uint32) { return 0; } WorldSession* GetSession() { return &session; } Guild* GetGuild() { return nullptr; } Pet* GetPet() { return nullptr; }
    uint32 GetCreateHealth() const { return health; } uint32 GetCreateMana() const { return mana; } float GetCreateStat(Stats i) const { return stats[i]; } void SetCreateStat(Stats i, float v) { stats[i] = int32(v); } void SetCreateHealth(uint32 v) { health = v; SetUInt32Value(UNIT_FIELD_BASE_HEALTH, v); } void SetCreateMana(uint32 v) { mana = v; SetUInt32Value(UNIT_FIELD_BASE_MANA, v); }
    void UpdateAllStats() {} void UpdateSkillsToMaxSkillsForLevel() {} void _ApplyAllLevelScaleItemMods(bool) {} void SetFullHealth() {} void SetPower(Powers, uint32) {} uint32 GetPower(Powers) const { return 0; } uint32 GetMaxPower(Powers) const { return 0; } void UpdateAchievementCriteria(int) {} void SendQuestGiverStatusMultiple() {} void InitTaxiNodesForLevel() { m_taxi.InitTaxiNodesForLevel(race, clas, GetLevel()); }
    void SetFreeTalentPoints(uint32 n) { SetUInt32Value(PLAYER_CHARACTER_POINTS1, n); } uint32 GetFreeTalentPoints() const { return f[PLAYER_CHARACTER_POINTS1]; } void resetTalents(bool) {} PlayerTalentMap const& GetTalentMap() const { return talents; } void SetGlyphSlot(uint8 at, uint32 id) { SetUInt32Value(PLAYER_FIELD_GLYPH_SLOTS_1 + at, id); } void BuildPetTalentsInfoData(WorldPacket*) {}
    uint16 GetMaxSkillValueForLevel() const { return GetLevel() * 5; } uint16 GetSkillValue(uint32) const { return 0; } void SetSkill(uint16 id, uint16 step, uint16 v, uint16 max) { uint8 n = mSkillStatus.size(); mSkillStatus[id] = {n, SKILL_UNCHANGED}; f[PLAYER_SKILL_INDEX(n)] = MAKE_PAIR32(id, step); f[PLAYER_SKILL_VALUE_INDEX(n)] = MAKE_SKILL_VALUE(v, max); }
    static TeamId TeamIdForRace(uint8 r) { return r == 2 || r == 5 || r == 6 || r == 8 || r == 10 ? TEAM_HORDE : TEAM_ALLIANCE; }
    void SendLogXPGain(uint32 GivenXP, Unit* victim, uint32 BonusXP, bool recruitAFriend = false, float group_rate = 1.0f); void GiveXP(uint32 xp, Unit* victim, float group_rate = 1.0f, bool isLFGReward = false); void GiveLevel(uint8 level); void InitTalentForLevel(); uint32 CalculateTalentsPoints() const; void InitGlyphsForLevel(); void UpdateSkillsForLevel(); void LearnDefaultSkill(uint32 skillId, uint16 rank); void BuildPlayerTalentsInfoData(WorldPacket* data); void SendTalentsInfoData(bool pet);
};
#include "level_picked.inc"

static std::string dir; typedef std::vector<int64> Row;
static std::vector<Row> rows(char const* name) { std::ifstream f(dir + "/" + name + ".tsv"); std::string l, c; std::vector<Row> v; std::getline(f, l); while (std::getline(f, l)) { Row r; std::istringstream s(l); while (std::getline(s, c, '\t')) r.push_back(atoll(c.c_str())); v.push_back(r); } if (v.empty()) { fprintf(stderr, "cannot read %s\n", name); exit(1); } return v; }

int main(int argc, char** argv)
{
    if (argc != 3) return 2;
    std::string dbc = argv[1]; dir = argv[2];
    skillRows.Load(dbc + "/SkillRaceClassInfo.dbc", {1, 2, 3, 4, 6}); for (auto& r : skillRows.m) SkillRaceClassInfoBySkill.emplace(r.second.SkillID, &r.second);
    sSkillLineStore.Load(dbc + "/SkillLine.dbc", {0, 1}); sGlyphSlotStore.Load(dbc + "/GlyphSlot.dbc", {0, 1, 2}); { std::vector<int> c{0}; for (int i = 17; i < 33; ++i) c.push_back(i); sSkillTiersStore.Load(dbc + "/SkillTiers.dbc", c); }
    for (auto& r : rows("player_class_stats")) for (int k = 0; k < 7; ++k) tables.levels[{r[0], r[1]}][k] = r[2 + k];
    for (auto& r : rows("player_race_stats")) for (int k = 0; k < 5; ++k) tables.races[r[0]][k] = r[1 + k];
    for (auto& r : rows("player_xp_for_level")) tables.xp[r[0]] = r[1];
    std::map<std::pair<uint32, uint32>, int> born; for (auto& r : rows("playercreateinfo")) born[{r[0], r[1]}] = 1;
    auto first = rows("playercreateinfo_skills");
    for (auto& b : born) for (int way = 0; way < 4; ++way)
    {
        Player p; p.race = b.first.first; p.clas = b.first.second; p.SetLevel(p.clas == CLASS_DEATH_KNIGHT ? 55 : 1);
        PlayerLevelInfo i; PlayerClassLevelInfo c; tables.GetPlayerLevelInfo(p.race, p.clas, p.GetLevel(), &i); tables.GetPlayerClassLevelInfo(p.clas, p.GetLevel(), &c);
        for (int k = 0; k < 5; ++k) p.stats[k] = i.stats[k]; p.SetCreateHealth(c.basehealth); p.SetCreateMana(c.basemana); p.SetUInt32Value(PLAYER_NEXT_LEVEL_XP, tables.GetXPForLevel(p.GetLevel()));
        for (auto& s : first) if ((!s[0] || (s[0] & p.getRaceMask())) && (!s[1] || (s[1] & (1 << (p.clas - 1))))) p.LearnDefaultSkill(s[2], s[3]);
        // By command they begin with more Defense than their level allows: the best of the last level, or the most there is.
        if (way > 1) p.f[PLAYER_SKILL_VALUE_INDEX(p.mSkillStatus.at(SKILL_DEFENSE).pos)] = way == 2 ? MAKE_SKILL_VALUE(400, 400) : MAKE_SKILL_VALUE(450, 450);
        while (true)
        {
            uint32 was = p.GetLevel(); p.told.clear();
            // Seven more than it takes; by command one level at a time, or up to seven.
            uint32 xp = p.f[PLAYER_NEXT_LEVEL_XP] - p.f[PLAYER_XP] + 7; Unit victim{0xF130000001000001ull};
            if (way < 2) p.GiveXP(xp, way ? nullptr : &victim);
            // As HandleCharacterLevel does it, but that it tells of the talents twice.
            else if (was < 80) { p.GiveLevel(std::min<uint32>(80, was + (way == 2 ? 1 : 7))); p.SetUInt32Value(PLAYER_XP, 0); }
            printf("%u %u %u way %d:%s; %u %u %u %u %u %u %u; %d;", p.race, p.clas, was, way, p.told.c_str(), p.GetLevel(), p.f[PLAYER_XP], p.f[PLAYER_NEXT_LEVEL_XP], p.f[PLAYER_CHARACTER_POINTS1], p.f[PLAYER_GLYPHS_ENABLED], p.f[UNIT_FIELD_BASE_HEALTH], p.f[UNIT_FIELD_BASE_MANA], int(p.m_taxi.known.count(213)));
            // Not those that go by ranks, which no level changes.
            for (auto& s : p.mSkillStatus) if (!(p.f[PLAYER_SKILL_INDEX(s.second.pos)] >> 16)) printf(" %u:%u", s.first, p.f[PLAYER_SKILL_VALUE_INDEX(s.second.pos)]);
            printf("\n");
            if (was == 80) break;
        }
    }
}
