#pragma once
#include "Common.h"
#define SIZE_OF_GRIDS 533.3333f
#define MAP_RESOLUTION 128
#define CENTER_GRID_ID 32
#define CENTER_GRID_OFFSET (SIZE_OF_GRIDS / 2)
#define MAP_HALFSIZE (SIZE_OF_GRIDS * 64 / 2)
struct GridCoord { uint32 x_coord, y_coord; };
namespace Acore { inline GridCoord ComputeGridCoordSimple(float x, float y) { return { uint32(63 - int(32 - x / SIZE_OF_GRIDS)), uint32(63 - int(32 - y / SIZE_OF_GRIDS)) }; } }
