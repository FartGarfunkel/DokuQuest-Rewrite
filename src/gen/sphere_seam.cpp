// gen/sphere_seam.cpp — see sphere_seam.h.
#include "gen/sphere_seam.h"
#include "gen/generator.h"
#include "world/chunk.h"
#include "world/cube_sphere.h"
#include "world/dims.h"
#include "world/land.h"
#include "core/registry.h"
#include <cmath>
#include <algorithm>

namespace dq {

namespace {
constexpr int MARGIN = 48;   // blocks from a seam the land is drawn toward the shared height
double groundAt(const DimGenerator& g, int x, int z) { ColumnSample s; g.sample(x, z, s); return s.height; }
}  // namespace

double sphereSeamShift(const DimGenerator& g, const CubeSphere& S, int x, int z) {
  const int Sd = S.side();
  double i0; const int f = S.laneFace(x, i0);
  const int i = (int)std::floor(i0), j = z;
  if (i < 0 || i >= Sd || j < 0 || j >= Sd) return 0;
  double delta = 0;
  // each edge near: (its distance, the edge cell, the cell just past it)
  const int eds[4][5] = {{i, 0, j, -1, j}, {Sd - 1 - i, Sd - 1, j, Sd, j}, {j, i, 0, i, -1}, {Sd - 1 - j, i, Sd - 1, i, Sd}};
  for (const auto& e : eds) {
    const int d = e[0];
    if (d >= MARGIN) continue;
    int f2, i2, j2, turn;
    if (!S.remapCell(f, e[3], e[4], f2, i2, j2, turn)) continue;
    const double hA = groundAt(g, CubeSphere::faceX0(f) + e[1], e[2]), hB = groundAt(g, CubeSphere::faceX0(f2) + i2, j2);
    const double t = 1.0 - (d + 0.5) / MARGIN, w = t * t * (3 - 2 * t);
    delta += w * ((hA + hB) * 0.5 - hA);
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
}

}  // namespace dq
