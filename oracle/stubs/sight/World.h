#pragma once
#include "Common.h"
struct World { std::string path; std::string const& GetDataPath() const { return path; } };
inline World gWorld;
#define sWorld (&gWorld)
class MapCollisionData;
class Map { public: uint32 id; uint32 GetId() const { return id; } MapCollisionData const& GetMapCollisionData() const { abort(); } };
