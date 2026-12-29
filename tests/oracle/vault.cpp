// Moves in and out of a guild's bank by AzerothCore's own code, cut out of Guild.cpp by tools/oracle. What it
// stands on is only as much as that code asks for: items in arrays, a backpack instead of all bags, and a
// database that keeps nothing. `lab vaults` plays the same moves in Leyline; both print what is where.
#include <algorithm>
#include <array>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <list>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
typedef uint8_t uint8; typedef uint16_t uint16; typedef uint32_t uint32; typedef uint64_t uint64;
typedef int8_t int8; typedef int16_t int16; typedef int32_t int32; typedef int64_t int64;
#define UI64LIT(n) UINT64_C(n)
#define ASSERT(x) assert(x)
#define LOG_DEBUG(...) ((void)0)
#define LOG_ERROR(...) ((void)0)
#define LOG_GM(...) ((void)0)
template <class T> using Optional = std::optional<T>;
constexpr uint32 GOLD = 10000, MAX_MONEY_AMOUNT = 0x7FFFFFFF - 1; constexpr uint8 NULL_BAG = 255, NULL_SLOT = 255;
enum LocaleConstant { LOCALE_enUS }; enum { LANG_UNIVERSAL };
enum class HighGuid { Player };
struct ObjectGuid {
    typedef uint32 LowType; uint32 low = 0; static ObjectGuid const Empty;
    uint32 GetCounter() const { return low; } bool operator==(ObjectGuid const& o) const { return low == o.low; }
    template <HighGuid> static ObjectGuid Create(uint32 n) { return { n }; }
};
ObjectGuid const ObjectGuid::Empty;
enum InventoryResult { EQUIP_ERR_OK = 0, EQUIP_ERR_ITEM_DOESNT_GO_INTO_BAG = 15, EQUIP_ERR_ITEM_CANT_STACK = 19, EQUIP_ERR_ITEMS_CANT_BE_SWAPPED = 21, EQUIP_ERR_ITEM_NOT_FOUND = 23, EQUIP_ERR_CANT_DROP_SOULBOUND = 24, EQUIP_ERR_CAN_ONLY_DO_WITH_EMPTY_BAGS = 31, EQUIP_ERR_INVENTORY_FULL = 50, EQUIP_ERR_BANK_FULL = 51 };
struct Statement { template <class... T> void SetData(T&&...) {} };
typedef Statement CharacterDatabasePreparedStatement;
struct Transaction { template <class... T> void Append(T&&...) {} Transaction* operator->() { return this; } };
typedef Transaction CharacterDatabaseTransaction;
enum { CHAR_DEL_GUILD_BANK_ITEM, CHAR_INS_GUILD_BANK_ITEM, CHAR_INS_GUILD_MEMBER_WITHDRAW, CHAR_UPD_GUILD_BANK_MONEY, CHAR_DEL_GUILD_MEMBER };
struct Database {
    Statement one; Statement* GetPreparedStatement(int) { return &one; } Transaction BeginTransaction() { return {}; }
    template <class... T> void Execute(T&&...) {} template <class... T> void ExecuteOrAppend(T&&...) {} template <class... T> void CommitTransaction(T&&...) {}
} CharacterDatabase;
struct Scripts { template <class... T> void OnGuildItemMove(T&&...) {} template <class... T> void OnGuildBankEvent(T&&...) {} template <class... T> void OnGuildMemberDepositMoney(T&&...) {} template <class... T> void OnGuildMemberWitdrawMoney(T&&...) {} } scripts;
#define sScriptMgr (&scripts)
struct Field {}; struct WorldPacket {}; struct Player;
namespace rbac { enum { RBAC_PERM_LOG_GM_TRADE }; }
struct WorldSession { Player* player; Player* GetPlayer() const { return player; } bool HasPermission(int) const { return false; } uint32 GetAccountId() const { return 0; } std::string GetRemoteAddress() const { return ""; } };
namespace Acore::Impl { std::string ByteArrayToHexStr(uint8 const*, uint32, bool) { return ""; } }

enum { ITEM_CHANGED, ITEM_NEW, ITEM_FIELD_CONTAINED, ITEM_FIELD_OWNER };
struct ItemTemplate { std::string Name1; uint32 Stack, Duration; };
// Stacks of twenty and of five, single things, and one that lasts only a while.
ItemTemplate const KINDS[5] = { {}, { "", 20, 0 }, { "", 5, 0 }, { "", 1, 0 }, { "", 1, 60 } };
struct Item {
    uint32 entry, count; bool bound = false; ObjectGuid GetGUID() const { return {}; }
    uint32 GetEntry() const { return entry; } uint32 GetCount() const { return count; } void SetCount(uint32 n) { count = n; } uint32 GetMaxStackCount() const { return KINDS[entry].Stack; }
    ItemTemplate const* GetTemplate() const { return &KINDS[entry]; } bool IsSoulBound() const { return bound; } bool IsNotEmptyBag() const { return false; } bool CanBeTraded() const { return !bound; }
    Item* CloneItem(uint32 n) const { return new Item{ entry, n, bound }; }
    template <class... T> void SetState(T&&...) {} void FSetState(int) {} void SaveToDB(Transaction) {} void DeleteFromDB(Transaction) {} void DeleteFromInventoryDB(Transaction) {} void RemoveFromWorld() {} void SetGuidValue(int, ObjectGuid) {}
};
struct ItemPosCount { ItemPosCount(uint16 p, uint32 c) : pos(p), count(c) {} bool isContainedIn(std::vector<ItemPosCount> const& v) const { for (auto& x : v) if (x.pos == pos) return true; return false; } uint16 pos; uint32 count; };
typedef std::vector<ItemPosCount> ItemPosCountVec;
struct Player {
    uint32 id; WorldSession session{ this }; Item* pack[39] = {}; uint32 money = 0;
    ObjectGuid GetGUID() const { return { id }; } std::string GetName() const { return ""; } WorldSession* GetSession() { return &session; } uint8 GetLevel() const { return 1; }
    void SendEquipError(InventoryResult, Item*) {} void SaveInventoryAndGoldToDB(Transaction) {} void SaveGoldToDB(Transaction) {}
    bool ModifyMoney(int32 n) { if (n > 0 && uint64(money) + n > MAX_MONEY_AMOUNT) return false; money += n; return true; }
    Item* GetItemByPos(uint8 bag, uint8 s) const { return bag == NULL_BAG && s < 39 ? pack[s] : nullptr; }
    void MoveItemFromInventory(uint8, uint8 s, bool) { pack[s] = nullptr; }
    void MoveItemToInventory(ItemPosCountVec const& v, Item* it, bool) { for (auto& p : v) if (pack[p.pos]) pack[p.pos]->count += p.count; else pack[p.pos] = it->CloneItem(p.count); }
    // PlayerStorage.cpp's rule for a backpack: the place asked for, then stacks of the kind, then free places.
    InventoryResult CanStoreItem(uint8, uint8 slot, ItemPosCountVec& v, Item* it, bool swap) const {
        uint32 left = it->count, most = it->GetMaxStackCount();
        auto put = [&](uint8 s, Item* there) { uint32 n = std::min(left, most - (there ? there->count : 0)); if (n) v.push_back({ s, n }); left -= n; };
        if (slot != NULL_SLOT) { Item* there = swap ? nullptr : pack[slot]; if (there && (there->entry != it->entry || there->count >= most)) return EQUIP_ERR_ITEM_CANT_STACK; put(slot, there); }
        for (uint8 s = 23; s < 39 && left; ++s) if (s != slot && pack[s] && pack[s]->entry == it->entry && pack[s]->count < most) put(s, pack[s]);
        for (uint8 s = 23; s < 39 && left; ++s) if (s != slot && !pack[s]) put(s, nullptr);
        return left ? EQUIP_ERR_INVENTORY_FULL : EQUIP_ERR_OK;
    }
};
Player people[2] = { { 1 }, { 2 } };
namespace ObjectAccessor { Player* FindConnectedPlayer(ObjectGuid g) { return &people[g.low - 1]; } }

#define private public
#define protected public
#include "Guild.h"
#undef private
#undef protected

Guild::Guild() : m_id(1), m_createdDate(0), m_accountsNumber(0), m_bankMoney(0) { m_leaderGuid = { 1 }; }
Guild::~Guild() {}
template <typename E> Guild::LogHolder<E>::LogHolder() : m_maxRecords(25), m_nextGUID(0) {}
template <typename E> template <typename... T> void Guild::LogHolder<E>::AddEvent(CharacterDatabaseTransaction, T&&... a) { if (!CanInsert()) m_log.pop_front(); m_log.emplace_back(std::forward<T>(a)...); }
template <typename E> uint32 Guild::LogHolder<E>::GetNextGUID() { return 0; }
Guild::LogEntry::LogEntry(uint32 g, ObjectGuid::LowType n) : m_guildId(g), m_guid(n), m_timestamp(0) {}
void Guild::BankEventLogEntry::SaveToDB(CharacterDatabaseTransaction) const {}
void Guild::EventLogEntry::SaveToDB(CharacterDatabaseTransaction) const {}
void Guild::SendCommandResult(WorldSession*, GuildCommandType, GuildCommandError, std::string_view) {}
void Guild::_SendBankContentUpdate(MoveItemData*, MoveItemData*) const {}
void Guild::_BroadcastEvent(GuildEvents, ObjectGuid, Optional<std::string_view>, Optional<std::string_view>, Optional<std::string_view>) const {}
#include "vault_picked.inc"

// The dice, the same as in tests/lab/vaults.blood.
uint32 r; uint32 dice(uint32 n) { r ^= r << 13; r ^= r >> 17; r ^= r << 5; return r % n; }
Item* some(bool all) { uint32 e = 1 + dice(all ? 4 : 3), n = 1 + dice(KINDS[e].Stack); return new Item{ e, n, all && dice(6) == 0 }; }
void show(uint8 s, Item* i) { if (i) printf(" %u:%u*%u%s", s, i->entry, i->count, i->bound ? "b" : ""); }

int main(int argc, char** argv) {
    for (uint32 round = 1; round <= uint32(atoi(argv[1])); ++round) {
        r = round * 7919; Guild g;
        for (uint8 k = 0; k < 5; ++k) g.m_ranks.emplace_back(1, k, "", k ? 0x40u : 0x1DF1FFu, 0);
        g.m_members.try_emplace(1, 1, ObjectGuid{ 1 }, uint8(0)); g.m_members.try_emplace(2, 1, ObjectGuid{ 2 }, uint8(4));
        g.m_ranks[4].m_rights |= dice(3) ? 0x80000u : 0u; g.m_ranks[4].m_bankMoneyPerDay = dice(5000);
        bool full = round & 1; uint8 rights[3];
        for (uint8 t = 0; t < 3; ++t) {
            g.m_bankTabs.emplace_back(1, t);
            rights[t] = std::array<uint8, 4>{ 0, 1, 3, 3 }[dice(4)];
            g.m_ranks[4].m_bankTabRightsAndSlots[t] = GuildBankRightsAndSlots(t, rights[t], dice(12));
            for (uint8 s = 0; s < 98; ++s) if (s < 8 ? dice(3) != 0 : full) g.m_bankTabs[t].m_items[s] = some(false);
        }
        for (auto& p : people) { p.money = 10000; for (uint8 s = 23; s < 39; ++s) p.pack[s] = dice(4) ? some(true) : nullptr; }
        for (int n = 0; n < 80; ++n) {
            Player& p = people[dice(2)]; uint32 what = dice(8);
            uint8 a = dice(3), b = dice(3), s = dice(9), t = dice(9), own = dice(17) + 23; uint32 part = dice(3) ? 0 : dice(22);
            if (own == 39) own = NULL_SLOT;
            if (dice(9) == 0) t = NULL_SLOT;
            if (what < 3) { if (t != NULL_SLOT && (a != b || p.id == 1 || rights[a])) g.SwapItems(&p, a, s, b, t, part); }
            else if (what < 5) g.SwapItemsWithInventory(&p, true, a, s, NULL_BAG, own, part);
            else if (what < 7) { if (own != NULL_SLOT) g.SwapItemsWithInventory(&p, false, a, t, NULL_BAG, own, part); }
            else { uint32 m = 1 + dice(3000); if (dice(2)) { if (p.money >= m) g.HandleMemberDepositMoney(&p.session, m); } else g.HandleMemberWithdrawMoney(&p.session, m, false); }
            printf("%u.%d", round, n);
            for (auto& x : g.m_bankTabs) { printf(" |"); uint64 h = 14695981039346656037u; for (uint8 s = 0; s < 98; ++s) { Item* i = x.m_items[s]; if (s < 12) show(s, i); if (i) for (uint64 v : { uint64(s), uint64(i->entry), uint64(i->count) }) h = (h ^ v) * 1099511628211u; } printf(" %lu", (unsigned long)h); }
            for (auto& x : people) { printf(" / %u", x.money); for (uint8 s = 23; s < 39; ++s) show(s, x.pack[s]); }
            printf(" $%lu", (unsigned long)g.m_bankMoney); for (int t : { 0, 1, 2, 6 }) printf(" %d", g.m_members.at(2).m_bankWithdraw[t]);
            printf("\n");
        }
        for (int t : { 0, 1, 2, 6 }) { printf("log %d", t); for (auto& e : g.m_bankEventLog[t].m_log) printf(" %d:%u:%u:%u:%u", e.m_eventType, e.m_playerGuid.low, e.m_itemOrMoney, e.m_itemStackCount, e.m_destTabId); printf("\n"); }
    }
}
