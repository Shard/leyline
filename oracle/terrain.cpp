// AzerothCore's own GridTerrainData over every .map tile. One line per tile: name, result, and a
// hash of the height, area and liquid level at POINTS places. `lab terrain` prints the same lines.
#include "GridDefines.h"
#include "GridTerrainData.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
static uint32 next(uint32& r) { r ^= r << 13; r ^= r >> 17; r ^= r << 5; return r; }
static uint32 bits(float f) { uint32 u; memcpy(&u, &f, 4); return u; }
int main(int argc, char** argv) {
    std::string dir = argv[1]; int points = atoi(argv[2]);
    std::vector<std::string> names;
    for (auto& e : std::filesystem::directory_iterator(dir)) if (e.path().extension() == ".map") names.push_back(e.path().filename());
    std::sort(names.begin(), names.end());
    for (auto& n : names) {
        GridTerrainData t;
        if (t.Load(dir + "/" + n) != TerrainMapDataReadResult::Success) { printf("%s bad\n", n.c_str()); continue; }
        int gx = atoi(n.substr(3, 2).c_str()), gy = atoi(n.substr(5, 2).c_str());
        uint32 r = 1 + uint32(atoi(n.substr(0, 7).c_str())); uint64_t h = 14695981039346656037ull;
        auto mix = [&](uint64_t v) { h = (h ^ v) * 1099511628211ull; };
        for (int i = 0; i < points; i++) {
            float u = float(next(r) % 100000) / 100000.0f, v = float(next(r) % 100000) / 100000.0f;
            float x = (float(32 - gx) - u) * SIZE_OF_GRIDS, y = (float(32 - gy) - v) * SIZE_OF_GRIDS;
            mix(bits(t.getHeight(x, y))); mix(t.getArea(x, y)); mix(bits(t.getLiquidLevel(x, y)));
        }
        printf("%s %lu\n", n.c_str(), (unsigned long)h);
    }
}
