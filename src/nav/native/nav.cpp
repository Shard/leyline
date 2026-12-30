// A flat C interface over Detour for Blood. Mesh and query handles are pointers as integers.
#ifdef __linux__
#include <malloc.h>
#endif
#include <cstring>
#include <cstdint>
#include <cstddef>
#include "DetourNavMesh.h"
#include "DetourNavMeshQuery.h"
#include "DetourAlloc.h"
#include "DetourCommon.h"
#include <algorithm>
#include <cmath>
#include <unordered_set>
#include <vector>
// How much of a polygon is steeper than a client walks up (its normal under cos 50 degrees), by area.
// Ported from wrath-mcp's WbNav.cpp (MIT).
static float steep(const dtMeshTile* t, const dtPoly* p) {
  if (p->getType() == DT_POLYTYPE_OFFMESH_CONNECTION || !t->detailMeshes) return 0;
  const dtPolyDetail& d = t->detailMeshes[p - t->polys]; float all = 0, bad = 0;
  for (int i = 0; i < d.triCount; i++) { const unsigned char* c = &t->detailTris[(d.triBase + i) * 4]; const float* v[3];
    for (int k = 0; k < 3; k++) v[k] = c[k] < p->vertCount ? &t->verts[p->verts[c[k]] * 3] : &t->detailVerts[(d.vertBase + c[k] - p->vertCount) * 3];
    float a[3], b[3], n[3]; dtVsub(a, v[1], v[0]); dtVsub(b, v[2], v[0]); dtVcross(n, a, b); float l = dtVlen(n); all += l; if (l > 0 && std::fabs(n[1]) < 0.6427876f * l) bad += l; }
  return all > 0 ? bad / all : 0; }
// Polygons' areas say how steep they are, which nothing else reads: 40 is not at all, 60 all of it.
static const int FLAT = 40, STEPS = 20;
static bool passes(const dtNavMesh* m, dtPolyRef r, const dtQueryFilter& f) {
  const dtMeshTile* t = nullptr; const dtPoly* p = nullptr; return dtStatusSucceed(m->getTileAndPolyByRef(r, &t, &p)) && f.passFilter(r, t, p); }
// Whether `ref` is on a small piece of the mesh, under 1024 polygons, that doesn't hold `from`; `piece` is that piece.
static bool apart(const dtNavMesh* m, const dtQueryFilter& f, dtPolyRef from, dtPolyRef ref, std::unordered_set<dtPolyRef>& piece) {
  piece.clear(); if (ref == from) return false; std::vector<dtPolyRef> open{ref}; piece.insert(ref);
  for (size_t h = 0; h < open.size(); h++) { const dtMeshTile* t = nullptr; const dtPoly* p = nullptr;
    if (dtStatusFailed(m->getTileAndPolyByRef(open[h], &t, &p))) continue;
    for (unsigned i = p->firstLink; i != DT_NULL_LINK; i = t->links[i].next) { dtPolyRef n = t->links[i].ref;
      if (!n || piece.count(n) || !passes(m, n, f)) continue; if (n == from || piece.size() + 1 >= 1024) return false; piece.insert(n); open.push_back(n); } }
  return true; }
// A filter that also keeps out of some polygons.
struct Barred : dtQueryFilter { std::unordered_set<dtPolyRef> out;
  bool passFilter(const dtPolyRef r, const dtMeshTile* t, const dtPoly* p) const override { return !out.count(r) && dtQueryFilter::passFilter(r, t, p); } };
struct Gather : dtPolyQuery { std::vector<dtPolyRef> all; void process(const dtMeshTile*, dtPoly**, dtPolyRef* r, int n) override { all.insert(all.end(), r, r + n); } };
extern "C" {
uint64_t ley_nav_mesh(const uint8_t* p, size_t n) {
  dtNavMeshParams q; if (n < sizeof q) return 0; memcpy(&q, p, sizeof q);
  dtNavMesh* m = dtAllocNavMesh(); if (dtStatusFailed(m->init(&q))) { dtFreeNavMesh(m); return 0; } return (uint64_t)m; }
uint32_t ley_nav_add(uint64_t m, const uint8_t* d, size_t n) {
  unsigned char* c = (unsigned char*)dtAlloc((int)n, DT_ALLOC_PERM); memcpy(c, d, n);
  dtTileRef r = 0; if (dtStatusSucceed(((dtNavMesh*)m)->addTile(c, (int)n, DT_TILE_FREE_DATA, 0, &r))) {
    const dtNavMesh* mesh = (const dtNavMesh*)m; dtMeshTile* t = const_cast<dtMeshTile*>(mesh->getTileByRef(r));
    for (int i = 0; t && i < t->header->polyCount; i++) t->polys[i].setArea((unsigned char)(FLAT + (int)std::lround(steep(t, &t->polys[i]) * STEPS)));
    return 1; }
  dtFree(c); return 0; }
// Takes out a tile that ley_nav_add put in, by its place in the mesh. Ways that were found stay as they are.
uint32_t ley_nav_drop(uint64_t m, int32_t x, int32_t y) {
  dtNavMesh* mesh = (dtNavMesh*)m; dtTileRef r = mesh->getTileRefAt(x, y, 0);
  return r && dtStatusSucceed(mesh->removeTile(r, nullptr, nullptr)) ? 1 : 0; }
// What was freed goes back to the system, where the C library keeps it otherwise.
void ley_nav_trim() {
#ifdef __GLIBC__
  malloc_trim(0);
#endif
}
void ley_nav_mesh_free(uint64_t m) { dtFreeNavMesh((dtNavMesh*)m); }
uint64_t ley_nav_query(uint64_t m, int32_t nodes) {
  dtNavMeshQuery* q = dtAllocNavMeshQuery(); if (dtStatusFailed(q->init((const dtNavMesh*)m, nodes))) { dtFreeNavMeshQuery(q); return 0; } return (uint64_t)q; }
void ley_nav_query_free(uint64_t q) { dtFreeNavMeshQuery((dtNavMeshQuery*)q); }
static dtPolyRef nearest(dtNavMeshQuery* q, const float* p, const dtQueryFilter& f, float* o) {
  float e[3] = {3, 5, 3}; dtPolyRef r = 0; if (dtStatusSucceed(q->findNearestPoly(p, e, &f, &r, o)) && r) return r;
  e[1] = 50; q->findNearestPoly(p, e, &f, &r, o); return r; }
// WoW x,y,z in and out; returns the number of points, negative when the route is partial.
static int32_t path(uint64_t qp, bool gentle, const float* bars, size_t nbars, float x0, float y0, float z0, float x1, float y1, float z1, float* out, size_t n) {
  dtNavMeshQuery* q = (dtNavMeshQuery*)qp; Barred f; f.setIncludeFlags(0x01 | 0x08); f.setExcludeFlags(0);
  if (gentle) for (int i = 0; i <= STEPS; i++) f.setAreaCost(FLAT + i, 1.0f + 20.0f * i / STEPS);
  float a[3] = {y0, z0, x0}, b[3] = {y1, z1, x1}, ca[3], cb[3]; dtPolyRef ra = nearest(q, a, f, ca), rb = nearest(q, b, f, cb);
  if (!ra || !rb) return 0;
  // Those under each barred stretch, but for the ones it starts and ends on.
  std::vector<dtPolyRef> under;
  for (size_t i = 0; i + 6 <= nbars; i += 6) { const float *s = bars + i; float u[3] = {s[1], s[2], s[0]}, v[3] = {s[4], s[5], s[3]}, c[3], t = 0, side[3]; dtPolyRef crossed[16]; int k = 0;
    if (dtPolyRef r = nearest(q, u, f, c)) { under.push_back(r); q->raycast(r, u, v, &f, &t, side, crossed, &k, 16); under.insert(under.end(), crossed, crossed + k); }
    if (dtPolyRef r = nearest(q, v, f, c)) under.push_back(r); }
  for (dtPolyRef r : under) if (r != ra && r != rb) f.out.insert(r);
  dtPolyRef polys[512]; int np = 0; q->findPath(ra, rb, ca, cb, &f, polys, &np, 512); if (!np) return 0;
  bool partial = polys[np - 1] != rb; if (partial) q->closestPointOnPoly(polys[np - 1], cb, cb, nullptr);
  int k = 0; float tmp[3 * 128]; int cap = (int)(n / 3); if (cap > 128) cap = 128; q->findStraightPath(ca, cb, polys, np, tmp, nullptr, nullptr, &k, cap);
  for (int i = 0; i < k; i++) { out[i*3] = tmp[i*3+2]; out[i*3+1] = tmp[i*3]; out[i*3+2] = tmp[i*3+1]; } return partial ? -k : k; }
int32_t ley_nav_path(uint64_t q, float x0, float y0, float z0, float x1, float y1, float z1, float* out, size_t n) { return path(q, false, nullptr, 0, x0, y0, z0, x1, y1, z1, out, n); }
// The same, but it goes a long way round before it goes up what a client can't climb, and never over
// the polygons under `bars`, stretches of six numbers each.
int32_t ley_nav_gentle(uint64_t q, const float* bars, size_t nbars, float x0, float y0, float z0, float x1, float y1, float z1, float* out, size_t n) { return path(q, true, bars, nbars, x0, y0, z0, x1, y1, z1, out, n); }
// The point of the mesh nearest to the second one, at most `across` from it on the map, that can be
// reached from the first; with `any`, from anywhere. Up to eight pieces out of reach are passed over.
int32_t ley_nav_near(uint64_t qp, int32_t any, float x0, float y0, float z0, float x1, float y1, float z1, float across, float up, float* out, size_t n) {
  dtNavMeshQuery* q = (dtNavMeshQuery*)qp; if (n < 3) return 0; const dtNavMesh* m = q->getAttachedNavMesh(); dtQueryFilter f; f.setIncludeFlags(0x01 | 0x08); f.setExcludeFlags(0);
  float a[3] = {y0, z0, x0}, b[3] = {y1, z1, x1}, c[3], e[3] = {across, up, across}; dtPolyRef from = 0;
  if (!any && !(from = nearest(q, a, f, c))) return 0;
  Gather g; if (dtStatusFailed(q->queryPolygons(b, e, &f, &g))) return 0;
  struct Spot { float d; dtPolyRef r; float p[3]; }; std::vector<Spot> spots;
  for (dtPolyRef r : g.all) { Spot s; s.r = r; bool over = false; if (dtStatusFailed(q->closestPointOnPoly(r, b, s.p, &over))) continue;
    float dx = s.p[0] - b[0], dy = s.p[1] - b[1], dz = s.p[2] - b[2]; if (dx * dx + dz * dz > across * across || std::fabs(dy) > up) continue;
    s.d = dx * dx + dy * dy + dz * dz; spots.push_back(s); }
  std::sort(spots.begin(), spots.end(), [](const Spot& l, const Spot& r) { return l.d < r.d || (l.d == r.d && l.r < r.r); });
  std::unordered_set<dtPolyRef> out_of_reach, piece; int pieces = 0;
  for (const Spot& s : spots) { if (out_of_reach.count(s.r)) continue;
    if (!any && apart(m, f, from, s.r, piece)) { out_of_reach.insert(piece.begin(), piece.end()); if (++pieces > 8) return 0; continue; }
    out[0] = s.p[2]; out[1] = s.p[0]; out[2] = s.p[1]; return 1; }
  return 0; }
}
