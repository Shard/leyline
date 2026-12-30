// Where AzerothCore says a point is: the area, the zone, whether it is outdoors and whether it is in water,
// by `Map::GetFullTerrainStatusForPosition` as `tools/oracle` cuts it out of Map.cpp, over its own collision
// code (see sight.cpp) and its own terrain. `lab places` answers the same points with ours.
//   oracle-places ask DATA QUESTIONS N FILE    the points of `oracle-sight ask`, half of them moved down to the
//                                              floor there, and N over open ground in every tile of terrain
//   oracle-places answer DATA FILE [all]       one line per tile, or one per point
#include "World.h"
#include "MapCollisionData.h"
#include "DBCStores.h"
#include "GridDefines.h"
#include "GridTerrainData.h"
#include <G3D/g3dmath.h>
#include <algorithm>
#include <filesystem>
#include <set>
#include <G3D/System.h>
namespace G3D { void* System::malloc(size_t n) { return ::malloc(n); } void System::free(void* p) { ::free(p); } }
namespace VMAP { bool readChunk(FILE* rf, char* dest, char const* compare, uint32 len) { return fread(dest, 1, len, rf) == len && !memcmp(dest, compare, len); } }

struct MapEntry { uint32 linked_zone; };
// No doors, lifts or ships.
struct NoTree { bool GetAreaAndLiquidData(float, float, float, uint32, Optional<uint8>, VMAP::AreaAndLiquidData&) const { return false; } };
struct Collision { MapCollisionData data; Collision(::Map const& m) : data(const_cast<::Map&>(m), nullptr) {} StaticVMapCollisionData const& GetStaticTree() const { return data.GetStaticTree(); } NoTree GetDynamicTree() const { return {}; } };
using Base = Map;
#define Map PlacesMap
#include "places_status.inc"
class Map {
public:
    uint32 id; MapEntry entry; MapEntry const* i_mapEntry = &entry; Collision _mapCollisionData; GridTerrainData* grid = nullptr;
    Map(uint32 i, uint32 linked, Base const& b) : id(i), entry{linked}, _mapCollisionData(b) {}
    uint32 GetId() const { return id; }
    GridTerrainData* GetGridTerrainData(float, float) { return grid; }
    void GetFullTerrainStatusForPosition(uint32 phaseMask, float x, float y, float z, float collisionHeight, PositionFullTerrainStatus& data, Optional<uint8> reqLiquidType = {});
};
#include "places_picked.inc"
#undef Map

struct Section { uint32 map, gx, gy; std::vector<std::array<float, 3>> p; };
static uint32 seed;
static uint32 next() { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return seed; }
static std::string three(uint32 n, int w) { char b[8]; snprintf(b, 8, "%0*u", w, n); return b; }

struct Worlds {
    std::string data; std::map<uint32, uint32> linked; std::map<uint32, PlacesMap*> maps; uint32 last = ~0u;
    Worlds(std::string d) : data(d) {
        std::ifstream in(d + "/dbc/Map.dbc", std::ios::binary); std::string s((std::istreambuf_iterator<char>(in)), {}); uint32 h[5]; memcpy(h, s.data(), 20);
        for (uint32 r = 0; r < h[1]; r++) { uint32 id, z; memcpy(&id, s.data() + 20 + r * h[3], 4); memcpy(&z, s.data() + 20 + r * h[3] + 88, 4); linked[id] = z; }
    }
    PlacesMap& load(uint32 id, uint32 gx, uint32 gy) {
        if (last != id && last != ~0u) { delete maps[last]; maps.erase(last); }
        last = id; auto& m = maps[id];
        if (!m) { ::Map base; base.id = id; m = new PlacesMap(id, linked[id], base); }
        auto& c = m->_mapCollisionData.data; if (c.GetStaticTreeSharedPtr() && c.GetStaticTreeSharedPtr()->isTiled()) c.LoadVMapTile(gx, gy);
        delete m->grid; m->grid = new GridTerrainData(); std::string f = data + "/maps/" + three(id, 3) + three(gx, 2) + three(gy, 2) + ".map";
        if (!std::filesystem::exists(f) || m->grid->Load(f) != TerrainMapDataReadResult::Success) { delete m->grid; m->grid = nullptr; }
        return *m;
    }
};

static void ask(std::string const& data, char const* questions, uint32 n, char const* out) {
    std::map<std::array<uint32, 3>, Section> all; Worlds w(data); FILE* f = fopen(questions, "rb"); uint32 h[4]; if (!f) abort();
    while (fread(h, 4, 4, f) == 4) { auto& s = all[{h[0], h[1], h[2]}]; for (uint32 i = 0; i < h[3]; i++) { float q[7]; if (fread(q, 4, 7, f) != 7) abort(); s.p.push_back({q[0], q[1], q[2]}); } }
    fclose(f);
    for (auto& e : std::filesystem::directory_iterator(data + "/maps")) { std::string s = e.path().filename(); if (s.size() == 11 && s.ends_with(".map")) all[{uint32(atoi(s.substr(0, 3).c_str())), uint32(atoi(s.substr(3, 2).c_str())), uint32(atoi(s.substr(5, 2).c_str()))}]; }
    f = fopen(out, "wb");
    for (auto& [k, s] : all) {
        // `oracle-sight ask` also looks past the edge of a tile, where other terrain lies than the one loaded here.
        auto here = [](float v, uint32 g) { return uint32(32.0f - v / SIZE_OF_GRIDS) == g; };
        std::erase_if(s.p, [&](auto& p) { return !here(p[0], k[1]) || !here(p[1], k[2]); });
        auto& m = w.load(k[0], k[1], k[2]); seed = 7 + k[0] * 4096 + k[1] * 64 + k[2];
        for (size_t i = 0; i < s.p.size(); i += 2) { auto& p = s.p[i]; float z = m._mapCollisionData.GetStaticTree().getHeight(p[0], p[1], p[2], 50.0f); if (z > VMAP_INVALID_HEIGHT) p[2] = z + (i % 4 ? 0.0f : 0.3f); }
        for (uint32 i = 0; i < n; i++) {
            float u = float(next() % 100000) / 100000.0f, v = float(next() % 100000) / 100000.0f, x = (float(32 - int(k[1])) - u) * SIZE_OF_GRIDS, y = (float(32 - int(k[2])) - v) * SIZE_OF_GRIDS;
            float z = m.grid ? m.grid->getHeight(x, y) : 0.0f; if (z < -50000.0f) z = 0.0f;
            float const off[] = {0.0f, 0.0f, 0.5f, 3.0f, -1.0f, -30.0f, 60.0f, -0.05f}; s.p.push_back({x, y, z + off[next() % 8]});
        }
        uint32 head[4] = {k[0], k[1], k[2], uint32(s.p.size())}; fwrite(head, 4, 4, f); fwrite(s.p.data(), 12, s.p.size(), f);
    }
    fclose(f);
}

static void answer(std::string const& data, char const* file, bool each) {
    Worlds w(data); FILE* f = fopen(file, "rb"); uint32 h[4]; if (!f) abort();
    while (fread(h, 4, 4, f) == 4) {
        auto& m = w.load(h[0], h[1], h[2]); uint64_t sum = 14695981039346656037ull; auto mix = [&](uint32 v) { sum = (sum ^ v) * 1099511628211ull; };
        uint32 in = 0, wet = 0; std::set<uint32> areas;
        for (uint32 i = 0; i < h[3]; i++) {
            float p[3]; if (fread(p, 4, 3, f) != 3) abort();
            PositionFullTerrainStatus s; m.GetFullTerrainStatusForPosition(1, p[0], p[1], p[2], DEFAULT_COLLISION_HEIGHT, s);
            uint32 zone = s.areaId; if (auto a = sAreaTableStore.LookupEntry(s.areaId)) if (a->zone) zone = a->zone;
            bool water = (s.liquidInfo.Status & MAP_LIQUID_STATUS_SWIMMING) != 0;
            mix(s.areaId); mix(zone); mix(s.outdoors); mix(water); mix(s.liquidInfo.Entry); mix(s.liquidInfo.Flags); in += !s.outdoors; wet += water; areas.insert(s.areaId);
            if (each) printf("%u %u %u %u: %u %u %d %d %u %u\n", h[0], h[1], h[2], i, s.areaId, zone, s.outdoors, water, s.liquidInfo.Entry, s.liquidInfo.Flags);
        }
        if (!each) printf("%u %u %u inside %u wet %u areas %zu of %u %lu\n", h[0], h[1], h[2], in, wet, areas.size(), h[3], (unsigned long)sum);
    }
}

int main(int argc, char** argv) {
    std::string mode = argv[1], data = argv[2]; gWorld.path = data + "/";
    sLiquidTypeStore.Load(data + "/dbc/LiquidType.dbc", LiquidTypefmt); sAreaTableStore.Load(data + "/dbc/AreaTable.dbc", AreaTableEntryfmt); sWMOAreaTableStore.Load(data + "/dbc/WMOAreaTable.dbc", WMOAreaTableEntryfmt);
    for (auto e : sWMOAreaTableStore.rows) if (e) sWMOAreaInfoByTripple[WMOAreaTableKey(e->rootId, e->adtId, e->groupId)] = e;
    if (mode == "ask") ask(data, argv[3], atoi(argv[4]), argv[5]); else answer(data, argv[3], argc > 4);
}
