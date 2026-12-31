// Where spells may be used: `SpellInfo::CheckLocation` and all it asks, over the client's areas and
// AzerothCore's `spell_area`, by players whose quests and auras come out of a hash that
// `src/game/compare/whereabouts_lines.blood` reckons the same way. Included by spell.cpp; nobody holds a battlefield.
static uint32 pot(uint32 a, uint32 b) { uint32 h = (a * 2654435761u) ^ (b * 40503u + 977u); h ^= h >> 15; h *= 2246822519u; return h ^ h >> 13; }

struct Traveler { uint32 k = 0, area = 0; bool fielded = false; };
static Traveler now; static std::set<uint32> again;
bool Player::HasSpell(uint32) const { return now.k & 1; }
uint8 Player::getGender() const { return now.k >> 1 & 1; }
uint32 Player::getRaceMask() const { static uint32 const r[] = {1, 2, 3, 5, 6, 8, 10, 11}; return 1u << (r[now.k % 8] - 1); }
uint32 Player::GetQuestStatus(uint32 q) const { static uint32 const s[] = {0, 1, 3, 5, 6}; uint32 v = s[pot(q, now.k) % 5]; return v == 6 && again.count(q) ? 0 : v; }
bool Player::HasAura(uint32 a) const { return pot(a, now.k + 100) & 1; }
uint32 Player::GetAreaId() const { return now.area; } uint32 Player::GetZoneId() const { return now.area; }
bool Player::HasIncreaseMountedFlightSpeedAura() const { return now.k & 1; } bool Player::HasFlyAura() const { return now.k & 2; } bool Player::HasTransformAura() const { return now.k & 4; }
float Player::GetPositionZ() const { return now.k & 1 ? 600.0f : 700.0f; }
bool Player::InBattleground() const { return now.fielded; }
// The same ones are in a copy of a dungeon, where the gifts of Icecrown Citadel are to be had.
InstanceScript* Player::GetInstanceScript() { static InstanceScript s; return now.fielded ? &s : nullptr; }

static void where() {
    sAreaGroupStore.Load("AreaGroup.dbc", AreaGroupEntryfmt); sAreaTableStore.Load("AreaTable.dbc", AreaTableEntryfmt); sMapStore.Load("Map.dbc", MapEntryfmt); sWorldMapAreaStore.Load("WorldMapArea.dbc", WorldMapAreaEntryfmt);
    std::ifstream in(sqlDir + "/worldmaparea_dbc.tsv"); std::string line; std::getline(in, line);
    while (std::getline(in, line)) { auto f = cut(line, '\t'); auto e = new WorldMapAreaEntry{}; e->map_id = atoi(f[1].c_str()); e->area_id = atoi(f[2].c_str()); e->virtual_map_id = atoi(f[8].c_str()); sWorldMapAreaStore.put(e->area_id, e); }
    if (auto r = WorldDatabase.Query("SELECT ID, SpecialFlags FROM quest_template_addon")) do { if (r->Fetch()[1].Get<uint32>() & 1) again.insert(r->Fetch()[0].Get<uint32>()); } while (r->NextRow());
    correctAreas(); manager.LoadSpellAreas();
    // Which rows it keeps.
    std::vector<std::string> kept;
    for (auto& t : manager.mSpellAreaMap) { auto& a = t.second; char b[200]; snprintf(b, 200, "tie %u %u %u %u %u %u %d %u %u %d", a.spellId, a.areaId, a.questStart, a.questStartStatus, a.questEnd, a.questEndStatus, a.auraSpell, a.raceMask, uint32(a.gender), a.autocast); kept.push_back(b); }
    std::sort(kept.begin(), kept.end()); for (auto& s : kept) puts(s.c_str());
    std::vector<AreaTableEntry const*> areas; for (auto a : sAreaTableStore) areas.push_back(a);
    static std::set<uint32> const fields = {23333, 23335, 34976, 2584, 22011, 22012, 42792, 43681, 44535, 32724, 32725, 35774, 35775};
    static uint32 const abroad[] = {0, 530, 571, 489, 566, 559, 631, 999};
    Player p;
    for (auto s : manager.mSpellInfoMap) if (s) {
        auto b = manager.GetSpellAreaMapBounds(s->Id);
        bool tied = s->AreaGroupId > 0 || s->HasAttribute(SPELL_ATTR4_ONLY_FLYING_AREAS) || s->HasAttribute(SPELL_ATTR6_NOT_IN_RAID_INSTANCES) || b.first != b.second || fields.count(s->Id);
        // The ninth is no player.
        for (uint32 k = 0; k < 9; ++k) {
            // For want of a player AzerothCore would read through a null pointer.
            if (k == 8 && s->HasAttribute(SPELL_ATTR4_ONLY_FLYING_AREAS)) continue;
            uint64 h = 14695981039346656037ull; uint32 ok = 0, n = 0;
            for (uint32 i = tied ? 0 : s->Id % 40; i < areas.size(); i += tied ? 1 : 40) {
                auto a = areas[i]; uint32 zone = a->zone ? a->zone : a->ID, map = i % 5 == k % 5 ? abroad[(i + k) % 8] : a->mapid;
                now.k = k; now.area = a->ID; now.fielded = k >> 2 & 1;
                auto r = s->CheckLocation(map, zone, a->ID, k == 8 ? nullptr : &p, k % 3 != 0); ok += r == SPELL_CAST_OK; ++n; h = mix(h, r == SPELL_CAST_OK ? 0 : uint32(r));
            }
            printf("%u %u %u of %u %lu\n", s->Id, k, ok, n, (unsigned long)h);
        }
    }
}
