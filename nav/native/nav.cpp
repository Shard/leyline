// A flat C interface over Detour for Blood. Mesh and query handles are pointers as integers.
#include <cstring>
#include <cstdint>
#include <cstddef>
#include "DetourNavMesh.h"
#include "DetourNavMeshQuery.h"
#include "DetourAlloc.h"
extern "C" {
uint64_t ley_nav_mesh(const uint8_t* p, size_t n) {
  dtNavMeshParams q; if (n < sizeof q) return 0; memcpy(&q, p, sizeof q);
  dtNavMesh* m = dtAllocNavMesh(); if (dtStatusFailed(m->init(&q))) { dtFreeNavMesh(m); return 0; } return (uint64_t)m; }
uint32_t ley_nav_add(uint64_t m, const uint8_t* d, size_t n) {
  unsigned char* c = (unsigned char*)dtAlloc((int)n, DT_ALLOC_PERM); memcpy(c, d, n);
  dtTileRef r = 0; if (dtStatusSucceed(((dtNavMesh*)m)->addTile(c, (int)n, DT_TILE_FREE_DATA, 0, &r))) return 1; dtFree(c); return 0; }
uint64_t ley_nav_query(uint64_t m, int32_t nodes) {
  dtNavMeshQuery* q = dtAllocNavMeshQuery(); if (dtStatusFailed(q->init((const dtNavMesh*)m, nodes))) { dtFreeNavMeshQuery(q); return 0; } return (uint64_t)q; }
void ley_nav_query_free(uint64_t q) { dtFreeNavMeshQuery((dtNavMeshQuery*)q); }
static dtPolyRef nearest(dtNavMeshQuery* q, const float* p, const dtQueryFilter& f, float* o) {
  float e[3] = {3, 5, 3}; dtPolyRef r = 0; if (dtStatusSucceed(q->findNearestPoly(p, e, &f, &r, o)) && r) return r;
  e[1] = 50; q->findNearestPoly(p, e, &f, &r, o); return r; }
// WoW x,y,z in and out; returns the number of points, negative when the route is partial.
int32_t ley_nav_path(uint64_t qp, float x0, float y0, float z0, float x1, float y1, float z1, float* out, size_t n) {
  dtNavMeshQuery* q = (dtNavMeshQuery*)qp; dtQueryFilter f; f.setIncludeFlags(0x01 | 0x08); f.setExcludeFlags(0);
  float a[3] = {y0, z0, x0}, b[3] = {y1, z1, x1}, ca[3], cb[3]; dtPolyRef ra = nearest(q, a, f, ca), rb = nearest(q, b, f, cb);
  if (!ra || !rb) return 0; dtPolyRef polys[512]; int np = 0; q->findPath(ra, rb, ca, cb, &f, polys, &np, 512); if (!np) return 0;
  bool partial = polys[np - 1] != rb; if (partial) q->closestPointOnPoly(polys[np - 1], cb, cb, nullptr);
  int k = 0; float tmp[3 * 128]; int cap = (int)(n / 3); if (cap > 128) cap = 128; q->findStraightPath(ca, cb, polys, np, tmp, nullptr, nullptr, &k, cap);
  for (int i = 0; i < k; i++) { out[i*3] = tmp[i*3+2]; out[i*3+1] = tmp[i*3]; out[i*3+2] = tmp[i*3+1]; } return partial ? -k : k; }
}
