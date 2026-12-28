#pragma once
#include "Common.h"
#include "DetourNavMesh.h"
#include "DetourNavMeshQuery.h"
namespace MMAP {
enum MMAP_LOAD_RESULT { MMAP_LOAD_RESULT_ERROR, MMAP_LOAD_RESULT_OK, MMAP_LOAD_RESULT_IGNORED };
using ManagedNavMeshQuery = std::unique_ptr<dtNavMeshQuery>;
struct MMapMgr {
    static std::shared_ptr<dtNavMesh> LoadNavMesh(uint32) { return nullptr; }
    static int LoadTile(dtNavMesh*, uint32, int32, int32) { return MMAP_LOAD_RESULT_IGNORED; }
    static ManagedNavMeshQuery CreateNavMeshQuery(dtNavMesh*) { return nullptr; }
};
}
