// The client's tables that say what a place is, read by AzerothCore's own formats and structures, which
// `tools/oracle` cuts out of its headers.
#pragma once
#include "Common.h"
#include <cstring>
#include <fstream>
#include <map>
#include <tuple>
#include <vector>
#include "AreaDefines.h"
#pragma pack(push, 1)
#include "places_types.inc"
#pragma pack(pop)
template <class T> struct Store {
    std::vector<T*> rows;
    void Load(std::string const& file, char const* fmt) {
        std::ifstream in(file, std::ios::binary); std::string s((std::istreambuf_iterator<char>(in)), {}); uint32 h[5]; if (s.size() < 20) abort(); memcpy(h, s.data(), 20);
        for (uint32 r = 0; r < h[1]; ++r) {
            char const* p = s.data() + 20 + size_t(r) * h[3]; char* o = new char[sizeof(T)]; char* w = o; uint32 id = r;
            for (char const* f = fmt; *f; ++f, p += 4) { if (*f == 'x') continue; if (*f == 's') { static char none[1]; char* n = none; memcpy(w, &n, 8); w += 8; continue; } if (*f == 'n') memcpy(&id, p, 4); memcpy(w, p, 4); w += 4; }
            if (w != o + sizeof(T)) abort();
            if (rows.size() <= id) rows.resize(id + 1);
            rows[id] = reinterpret_cast<T*>(o);
        }
    }
    T const* LookupEntry(uint32 i) const { return i < rows.size() ? rows[i] : nullptr; }
};
inline Store<LiquidTypeEntry> sLiquidTypeStore; inline Store<AreaTableEntry> sAreaTableStore; inline Store<WMOAreaTableEntry> sWMOAreaTableStore;
