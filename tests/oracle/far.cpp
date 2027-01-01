// From how far off each kind of object is seen, by AzerothCore's own rules, for comparison with `ThingKind.seen_from`.
// tools/oracle cuts the struct out of its GameObjectData.h (GPL-2.0-or-later). Usage: oracle-far gameobject_template.tsv
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>
using int32 = int32_t; using uint32 = uint32_t; using uint64 = uint64_t;
#include "far_picked.inc"

int main(int argc, char** argv)
{
    if (argc != 2) return 2;
    std::ifstream f(argv[1]); std::string line, cell; std::map<std::string, size_t> col;
    if (!std::getline(f, line)) { fprintf(stderr, "cannot read %s\n", argv[1]); return 1; }
    { std::istringstream s(line); for (size_t i = 0; std::getline(s, cell, '\t'); ++i) col[cell] = i; }
    while (std::getline(f, line))
    {
        std::vector<std::string> v; std::istringstream s(line); while (std::getline(s, cell, '\t')) v.push_back(cell);
        GameObjectTemplate t{}; t.type = std::atoi(v.at(col.at("type")).c_str());
        for (size_t i = 0; i < MAX_GAMEOBJECT_DATA; ++i) t.raw.data[i] = uint32(std::atoll(v.at(col.at("Data0") + i).c_str()));
        // GameObject::Create asks for the second after the first, so that is what stays.
        float yards = 0; if (t.IsLargeGameObject()) yards = VISIBILITY_DISTANCE_LARGE; if (t.IsInfiniteGameObject()) yards = VISIBILITY_DISTANCE_INFINITE;
        printf("%s %.0f\n", v.at(col.at("entry")).c_str(), yards);
    }
}
