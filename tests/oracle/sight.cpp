// AzerothCore's own static collision (MapCollisionData, StaticMapTree, WorldModel, BIH, G3D) over
// the extracted vmaps. It makes up the questions, writes them to a file, and answers them; `lab
// sight` answers the same file with ours.
//   oracle-sight ask DATA N FILE [MAP GX GY RING]   N questions for every tile, or those around one
//   oracle-sight answer DATA FILE [all]             one line per tile, or one per question
//   oracle-sight time DATA FILE                     ns per question with everything loaded
// FILE is a run of sections: map, gx, gy, n (u32), then n questions of 7 floats, in world
// coordinates: from, to, how far down to look for a floor.
#include "World.h"
#include "MapCollisionData.h"
#include "MapDefines.h"
#include "ModelIgnoreFlags.h"
#include "ModelInstance.h"
#include <algorithm>
#include <chrono>
#include <filesystem>
#ifdef __APPLE__
#include <malloc/malloc.h>
#else
#include <malloc.h>
#endif
#include <map>
using G3D::Vector3;
// As in TileAssembler.cpp, which needs too much to compile here.
namespace VMAP { bool readChunk(FILE* rf, char* dest, char const* compare, uint32 len) { return fread(dest, 1, len, rf) == len && !memcmp(dest, compare, len); } }

// G3D's own allocator lives in a file that needs half the library.
#include <G3D/System.h>
namespace G3D { void* System::malloc(size_t n) { return ::malloc(n); } void System::free(void* p) { ::free(p); } }

struct Question { float a[3], b[3], down; };
struct Section { uint32 map, gx, gy; std::vector<Question> q; };
static uint32 bits(float f) { uint32 u; memcpy(&u, &f, 4); return u; }
static uint32 seed;
static uint32 next() { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return seed; }
static float between(float lo, float hi) { return lo + (hi - lo) * (float(next() % 1000000) / 1000000.0f); }

// The spawns of one tile file, or the one spawn of a map without tiles.
static std::vector<VMAP::ModelSpawn> spawns(std::string const& file, bool tile) {
    std::vector<VMAP::ModelSpawn> all; FILE* f = fopen(file.c_str(), "rb"); if (!f) return all;
    uint32 n = 1, ref; VMAP::ModelSpawn s;
    if (tile) { fseek(f, 8, SEEK_SET); if (fread(&n, 4, 1, f) != 1) n = 0; }
    else { uint32 words; fseek(f, 37, SEEK_SET); if (fread(&words, 4, 1, f) != 1) abort(); fseek(f, words * 4, SEEK_CUR); if (fread(&words, 4, 1, f) != 1) abort(); fseek(f, words * 4 + 4, SEEK_CUR); }
    // One wheelbarrow in Northrend has scale 0: a ray through it turns to NaN and AzerothCore runs off its stack.
    for (; n && VMAP::ModelSpawn::readFromFile(f, s); n--) { if (s.iScale > 0) all.push_back(s); if (tile && fread(&ref, 4, 1, f) != 1) break; }
    fclose(f); return all;
}

static Vector3 near(VMAP::ModelSpawn const& s, float out) {
    Vector3 lo = s.iBound.low(), hi = s.iBound.high(); float mid = 0.5f * MAX_NUMBER_OF_GRIDS * SIZE_OF_GRIDS;
    return { mid - between(lo.x - out, hi.x + out), mid - between(lo.y - out, hi.y + out), between(lo.z - out, hi.z + out) };
}

static Question question(std::vector<VMAP::ModelSpawn> const& all, std::vector<VMAP::ModelSpawn> const& wmos) {
    auto pick = [&]() -> VMAP::ModelSpawn const& { auto& v = !wmos.empty() && next() % 2 ? wmos : all; return v[next() % v.size()]; };
    auto& s = pick(); Vector3 a = near(s, next() % 2 ? 3.0f : 0.0f), b; float down = 50.0f;
    uint32 kind = next() % 20;
    if (kind < 8) b = a + Vector3(between(-40, 40), between(-40, 40), between(-8, 8));  // a fight or a pull
    else if (kind < 11) b = near(pick(), 1.0f);                                        // somewhere else in the tile
    else if (kind < 13) b = near(s, 1.0f);                                             // the same building
    else if (kind == 13) b = a + Vector3(0, 0, between(-60, 60));                      // straight up or down
    else if (kind == 14) b = a + Vector3(between(-60, 60), 0, 0);                      // along an axis
    else if (kind == 15) b = a + Vector3(0, between(-60, 60), 0);
    else if (kind == 16) b = a;
    else if (kind == 17) b = a + Vector3(between(-2000, 2000), between(-2000, 2000), between(-200, 200));
    else if (kind == 18) { Vector3 c = s.iBound.high(); float mid = 0.5f * MAX_NUMBER_OF_GRIDS * SIZE_OF_GRIDS; b = { mid - c.x, mid - c.y, c.z }; } // a corner
    else b = a + Vector3(between(-1e-3f, 1e-3f), 0, between(-1e-3f, 1e-3f));
    switch (next() % 8) { case 0: down = 250000.0f; break; case 1: down = 5.0f; break; case 2: down = 0.0f; break; case 3: down = 1e19f; break; default: break; }
    return { { a.x, a.y, a.z }, { b.x, b.y, b.z }, down };
}

static void ask(std::string const& dir, uint32 n, char const* out, int argc, char** argv) {
    FILE* f = fopen(out, "wb"); std::vector<std::string> names; int only = argc > 0 ? atoi(argv[0]) : -1;
    int cx = argc > 1 ? atoi(argv[1]) : 0, cy = argc > 2 ? atoi(argv[2]) : 0, ring = argc > 3 ? atoi(argv[3]) : 99;
    for (auto& e : std::filesystem::directory_iterator(dir)) names.push_back(e.path().filename());
    std::sort(names.begin(), names.end());
    for (auto& name : names) {
        bool tile = name.ends_with(".vmtile"); if (!tile && !name.ends_with(".vmtree")) continue;
        // A tile's file is named map, y, x.
        uint32 head[4] = { uint32(atoi(name.c_str())), tile ? uint32(atoi(name.c_str() + 7)) : 0, tile ? uint32(atoi(name.c_str() + 4)) : 0, n };
        if (only >= 0 && (int(head[0]) != only || abs(int(head[1]) - cx) > ring || abs(int(head[2]) - cy) > ring)) continue;
        auto all = spawns(dir + "/" + name, tile); if (all.empty()) continue;
        std::vector<VMAP::ModelSpawn> wmos; for (auto& s : all) if (!(s.flags & VMAP::MOD_M2)) wmos.push_back(s);
        seed = 1 + head[0] * 4096 + head[1] * 64 + head[2]; fwrite(head, 4, 4, f);
        for (uint32 i = 0; i < n; i++) { Question q = question(all, wmos); fwrite(&q, 4, 7, f); }
    }
    fclose(f);
}

static std::vector<Section> sections(char const* file) {
    std::vector<Section> all; FILE* f = fopen(file, "rb"); uint32 h[4]; if (!f) abort();
    while (fread(h, 4, 4, f) == 4) { Section s{ h[0], h[1], h[2], {} }; s.q.resize(h[3]); if (fread(s.q.data(), 28, h[3], f) != h[3]) abort(); all.push_back(std::move(s)); }
    fclose(f); return all;
}

struct Worlds {
    std::map<uint32, std::unique_ptr<MapCollisionData>> maps;
    StaticVMapCollisionData const& load(Section const& s) {
        auto& m = maps[s.map]; if (!m) { Map map; map.id = s.map; m = std::make_unique<MapCollisionData>(map, nullptr); }
        if (m->GetStaticTreeSharedPtr() && m->GetStaticTreeSharedPtr()->isTiled()) m->LoadVMapTile(s.gx, s.gy);
        return m->GetStaticTree();
    }
};
using VMAP::ModelIgnoreFlags;

static void answer(std::vector<Section> const& all, bool each) {
    Worlds w;
    for (auto& s : all) {
        auto& t = w.load(s); uint64 h = 14695981039346656037ull; auto mix = [&](uint32 v) { h = (h ^ v) * 1099511628211ull; };
        uint32 blocked = 0, floors = 0, inside = 0, wet = 0; int i = 0;
        for (auto& q : s.q) {
            bool los = t.isInLineOfSight(q.a[0], q.a[1], q.a[2], q.b[0], q.b[1], q.b[2], ModelIgnoreFlags::Nothing);
            bool los2 = t.isInLineOfSight(q.a[0], q.a[1], q.a[2], q.b[0], q.b[1], q.b[2], ModelIgnoreFlags::M2);
            float z = t.getHeight(q.a[0], q.a[1], q.a[2], q.down);
            VMAP::AreaAndLiquidData d; bool in = t.GetAreaAndLiquidData(q.a[0], q.a[1], q.a[2], {}, d);
            auto a = d.areaInfo.value_or(VMAP::AreaAndLiquidData::AreaInfo()); auto l = d.liquidInfo.value_or(VMAP::AreaAndLiquidData::LiquidInfo());
            uint32 v[] = { los, los2, bits(z), in, bits(d.floorZ), uint32(a.groupId), uint32(a.adtId), uint32(a.rootId), a.mogpFlags, a.uniqueId, d.liquidInfo.has_value(), l.type, bits(l.level) };
            for (uint32 x : v) mix(x);
            blocked += !los; floors += z > VMAP_INVALID_HEIGHT; inside += in; wet += d.liquidInfo.has_value();
            if (each) { printf("%u %u %u %d", s.map, s.gx, s.gy, i++); for (uint32 x : v) printf(" %x", x); printf("\n"); }
        }
        if (!each) printf("%u %u %u blocked %u floors %u inside %u wet %u %lu\n", s.map, s.gx, s.gy, blocked, floors, inside, wet, (unsigned long)h);
    }
}

#ifdef __APPLE__
static size_t held() { return mstats().bytes_used; }
#else
static size_t held() { return mallinfo2().uordblks + mallinfo2().hblkhd; }
#endif
static void time(std::vector<Section> const& all) {
    size_t before = held(); Worlds w; uint64 n = 0; auto now = [] { return std::chrono::steady_clock::now(); };
    auto t0 = now(); for (auto& s : all) { w.load(s); n += s.q.size(); }
    double load = std::chrono::duration<double, std::milli>(now() - t0).count();
    printf("loaded in %.0f ms, %zu bytes held\n", load, held() - before);
    char const* names[] = { "sees", "floor", "place" }; uint32 sum = 0; int rounds = int(std::max<uint64>(1, 1000000 / n));
    // The best of the rounds, since other work on the machine only ever adds.
    for (int kind = 0; kind < 3; kind++) {
        double best = 1e18;
        for (int r = 0; r < rounds; r++) {
            auto t = now();
            for (auto& s : all) {
                auto& m = w.maps[s.map]->GetStaticTree();
                for (auto& q : s.q) {
                    if (kind == 0) sum += m.isInLineOfSight(q.a[0], q.a[1], q.a[2], q.b[0], q.b[1], q.b[2], ModelIgnoreFlags::Nothing);
                    else if (kind == 1) sum += bits(m.getHeight(q.a[0], q.a[1], q.a[2], 50.0f));
                    else { VMAP::AreaAndLiquidData d; sum += m.GetAreaAndLiquidData(q.a[0], q.a[1], q.a[2], {}, d); }
                }
            }
            best = std::min(best, std::chrono::duration<double, std::nano>(now() - t).count() / double(n));
        }
        printf("%s %.0f ns\n", names[kind], best);
    }
    printf("sum %u\n", sum);
}

int main(int argc, char** argv) {
    std::string mode = argv[1], data = argv[2]; gWorld.path = data + "/";
    if (mode == "ask") ask(data + "/vmaps", atoi(argv[3]), argv[4], argc - 5, argv + 5);
    else if (mode == "answer") answer(sections(argv[3]), argc > 4);
    else time(sections(argv[3]));
}
