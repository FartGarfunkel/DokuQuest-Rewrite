// gen/sphere_seam.cpp — see sphere_seam.h.
#include "gen/sphere_seam.h"
#include "gen/generator.h"
#include "gen/structures.h"
#include "world/chunk.h"
#include "world/cube_sphere.h"
#include "world/dims.h"
#include "world/land.h"
#include "core/registry.h"
#include <cmath>
#include <mutex>
#include <unordered_map>
#include <algorithm>

namespace dq {

namespace {
constexpr int MARGIN = 48;   // blocks from a seam the land is drawn toward the shared height
// the ground's height at a column, asked once and kept (a sample of the generator is costly: a seam's rows ask the same
// few columns again and again)
double groundAt(const DimGenerator& g, int x, int z) {
  static std::mutex mx; static std::unordered_map<u64, float> memo; static const void* owner = nullptr;
  const u64 k = ((u64)(u32)x << 32) | (u32)z;
  { std::lock_guard<std::mutex> l(mx); if (owner != &g) { memo.clear(); owner = &g; } auto it = memo.find(k); if (it != memo.end()) return it->second; }
  // (the land's own height, before any structure levels it: asking the generator's whole column plans the places of a
  // far stretch of land, seconds a seam)
  double h;
  if (const TerrainQuery* tq = g.terrain()) h = tq->terrainColumn(x, z).y;
  else { ColumnSample s; g.sample(x, z, s); h = s.height; }
  std::lock_guard<std::mutex> l(mx); if (owner == &g) memo[k] = (float)h;
  return h;
}
// a face's edge cell `t` along edge e (0 i=0, 1 i=S-1, 2 j=0, 3 j=S-1): the cell, and the one just past it
void edgeCell(int Sd, int e, int t, int& i, int& j, int& pi, int& pj) {
  if (e == 0) { i = 0; j = t; pi = -1; pj = t; } else if (e == 1) { i = Sd - 1; j = t; pi = Sd; pj = t; }
  else if (e == 2) { i = t; j = 0; pi = t; pj = -1; } else { i = t; j = Sd - 1; pi = t; pj = Sd; }
}
// the ground on face f's own side of the seam, and the height both sides share there, at edge cell t (between the
// 4-block corners: the canonical side's corners, so both faces read the very same shared height)
void seamHeights(const DimGenerator& g, const CubeSphere& S, int f, int e, double t, double& own, double& shared) {
  const int Sd = S.side();
  auto ownAt = [&](int tt) { int i, j, pi, pj; edgeCell(Sd, e, std::clamp(tt, 0, Sd - 1), i, j, pi, pj); return groundAt(g, CubeSphere::faceX0(f) + i, j); };
  const int t0 = std::clamp((int)std::floor(t) & ~3, 0, Sd - 1), t1 = std::min(t0 + 4, Sd - 1);
  const double fr = t1 > t0 ? std::clamp((t - t0) / (t1 - t0), 0.0, 1.0) : 0.0;
  own = ownAt(t0) * (1 - fr) + ownAt(t1) * fr;
  // the partner face and where this edge cell lies along its edge
  int i, j, pi, pj; edgeCell(Sd, e, std::clamp((int)std::lround(t), 0, Sd - 1), i, j, pi, pj);
  int f2, i2, j2, turn;
  if (!S.remapCell(f, pi, pj, f2, i2, j2, turn)) { shared = own; return; }
  // the canonical side (the lower face): its edge and its coordinate along it
  if (f2 < f) {
    const int e2 = i2 == 0 ? 0 : i2 == Sd - 1 ? 1 : j2 == 0 ? 2 : 3;
    const double t2c = (e2 < 2 ? j2 : i2) + (t - std::lround(t)) * ((e2 < 2 ? j2 : i2) >= 0 ? 1 : 1);   // (near enough: the cell's own)
    double o2, sh2; seamHeights(g, S, f2, e2, (double)(e2 < 2 ? j2 : i2), o2, sh2); (void)t2c;
    shared = sh2; return;
  }
  auto pairAt = [&](int tt) {
    int a, b, pa, pb; edgeCell(Sd, e, std::clamp(tt, 0, Sd - 1), a, b, pa, pb);
    int g2, a2, b2, tn; if (!S.remapCell(f, pa, pb, g2, a2, b2, tn)) return groundAt(g, CubeSphere::faceX0(f) + a, b);
    return 0.5 * (groundAt(g, CubeSphere::faceX0(f) + a, b) + groundAt(g, CubeSphere::faceX0(g2) + a2, b2));
  };
  shared = pairAt(t0) * (1 - fr) + pairAt(t1) * fr;
}
}  // namespace

double sphereSeamShift(const DimGenerator& g, const CubeSphere& S, int x, int z) {
  const int Sd = S.side();
  double i0; const int f = S.laneFace(x, i0);
  const int i = (int)std::floor(i0), j = z;
  if (i < 0 || i >= Sd || j < 0 || j >= Sd) return 0;
  double delta = 0;
  const int dist[4] = {i, Sd - 1 - i, j, Sd - 1 - j}, along[4] = {j, j, i, i};
  for (int e = 0; e < 4; e++) {
    const int d = dist[e];
    if (d >= MARGIN) continue;
    double own, shared; seamHeights(g, S, f, e, along[e], own, shared);
    const double t = 1.0 - (d + 0.5) / MARGIN, w = t * t * (3 - 2 * t);
    delta += w * (shared - own);
  }
  return delta;
}

void sphereSeamBlend(const DimGenerator& g, const CubeSphere& S, Chunk& c) {
  const int Sd = S.side();
  double i0; const int f = S.laneFace(c.cx * 16.0, i0);
  const int ci = (int)i0, cj = c.cz * 16;
  if (ci >= MARGIN && ci + 16 <= Sd - MARGIN && cj >= MARGIN && cj + 16 <= Sd - MARGIN) return;   // (far from every seam)
  const Registry& R = reg();
  const BlockId water = R.blockId("water");
  const double t0 = nowSeconds();
  constexpr int LO = 24;   // (the deep rock under it stays: only the land over it moves)
  for (int lz = 0; lz < 16; lz++) for (int lx = 0; lx < 16; lx++) {
    const double delta = sphereSeamShift(g, S, CubeSphere::faceX0(f) + ci + lx, cj + lz);
    const int k = (int)std::lround(delta);
    if (std::fabs(delta) < 0.05) continue;
    const bool sea = c.get(lx, SEA_LEVEL, lz) == water;
    // the blocks (and their metas) moved up or down by k
    if (k != 0) {
      BlockId ids[DIM_H]; u8 ms[DIM_H];
      for (int y = 0; y < DIM_H; y++) { ids[y] = c.get(lx, y, lz); ms[y] = c.getMeta(lx, y, lz); }
      for (int y = LO; y < DIM_H; y++) {
        const int from = y - k;
        BlockId b; u8 m;
        if (from < LO) { b = ids[LO]; m = ms[LO]; }
        else if (from >= DIM_H) { b = AIR; m = 0; }
        else { b = ids[from]; m = ms[from]; }
        if (b != ids[y] || m != ms[y]) c.set(lx, y, lz, b, m);
      }
    }
    // the sea stays at its level: none over it, filled up to it where it was sea
    int top = DIM_H - 1; while (top > 0 && (c.get(lx, top, lz) == AIR || c.get(lx, top, lz) == water)) top--;
    for (int y = SEA_LEVEL + 1; y < DIM_H; y++) if (c.get(lx, y, lz) == water) c.set(lx, y, lz, AIR, 0);
    if (sea) for (int y = top + 1; y <= SEA_LEVEL; y++) if (c.get(lx, y, lz) == AIR) c.set(lx, y, lz, water, 0);
    // the smooth land's distances, moved by the shift exactly (between cells: read between them)
    bool anyDens = false; for (int sy = 0; sy < SECS; sy++) anyDens = anyDens || c.hasDens(sy);
    if (anyDens) {
      float d[DIM_H];
      for (int y = 0; y < DIM_H; y++) d[y] = landDecode(c.dens(lx, y, lz));
      for (int y = LO; y < DIM_H; y++) {
        const double from = y - delta;
        const int a = std::clamp((int)std::floor(from), 0, DIM_H - 1), b = std::min(a + 1, DIM_H - 1);
        const double fr = std::clamp(from - std::floor(from), 0.0, 1.0);
        const i8 va = c.dens(lx, a, lz), vb = c.dens(lx, b, lz);
        if (va == LAND_CUBE || vb == LAND_CUBE) { c.setDens(lx, y, lz, from < LO ? c.dens(lx, LO, lz) : va); continue; }
        c.setDens(lx, y, lz, landEncode((float)(d[a] * (1 - fr) + d[b] * fr)));
      }
    }
  }
  c.recomputeMaxY();
  static int said = 0; if (said++ < 6) DQ_LOG("round planet: a seam chunk (%d, %d) blended in %.1f ms", c.cx, c.cz, (nowSeconds() - t0) * 1000);
}

}  // namespace dq
