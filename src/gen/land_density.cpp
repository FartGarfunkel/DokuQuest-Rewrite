// gen/land_density.cpp — filling in a generated chunk's land (gen/land_density.h)
#include "gen/land_density.h"
#include "world/land.h"
#include <vector>
#include <cmath>
#include <limits>

namespace dq {

namespace {
// per block id: 1 ground or cube (what the land's shape is made of), 0 open (air, water, plants, leaves...)
const std::vector<u8>& bulkTable() {
  static const std::vector<u8> t = [] {
    std::vector<u8> v(MAX_BLOCKS, 0);
    for (const BlockDef& d : reg().blocks) if (d.id < MAX_BLOCKS) v[d.id] = landBlock(d.id) || landCubeBlock(d.id, 0);
    return v;
  }();
  return t;
}
constexpr int N = 18;   // x,z -1..16 (the chunk's edge columns stand in for its neighbours')
inline int gi(int x, int y, int z) { return (y * N + (z + 1)) * N + (x + 1); }
}  // namespace

float landEstimate(const GenBuf& b, int x, int y, int z) {
  const auto& T = bulkTable();
  int n = 0;
  for (int dy = -1; dy <= 1; dy++) for (int dz = -1; dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++) {
    const int xx = std::clamp(x + dx, 0, 15), yy = std::clamp(y + dy, 0, DIM_H - 1), zz = std::clamp(z + dz, 0, 15);
    n += T[b.blocks[colIdx(xx, yy, zz)]];
  }
  return (0.5f - n / 27.f) * 3.f;
}

void landFill(const GenBuf& b, Chunk& c) {
  const auto& T = bulkTable();
  // how many of the 3x3x3 round each cell are bulk (0..27): sums along x, then z, then y
  std::vector<u8> g((size_t)N * N * DIM_H), sx(g.size()), sz(g.size());
  for (int y = 0; y < DIM_H; y++) for (int z = -1; z <= 16; z++) for (int x = -1; x <= 16; x++)
    g[gi(x, y, z)] = T[b.blocks[colIdx(std::clamp(x, 0, 15), y, std::clamp(z, 0, 15))]];
  for (int y = 0; y < DIM_H; y++) for (int z = -1; z <= 16; z++) for (int x = 0; x <= 15; x++)
    sx[gi(x, y, z)] = (u8)(g[gi(x - 1, y, z)] + g[gi(x, y, z)] + g[gi(x + 1, y, z)]);
  for (int y = 0; y < DIM_H; y++) for (int z = 0; z <= 15; z++) for (int x = 0; x <= 15; x++)
    sz[gi(x, y, z)] = (u8)(sx[gi(x, y, z - 1)] + sx[gi(x, y, z)] + sx[gi(x, y, z + 1)]);
  i8 out[4096];
  for (int sy = 0; sy < SECS; sy++) {
    bool any = false;
    for (int ly = 0; ly < 16; ly++) {
      const int y = sy * 16 + ly;
      for (int z = 0; z < 16; z++) for (int x = 0; x < 16; x++) {
        const int k = gi(x, y, z);
        const int n = sz[gi(x, std::max(y - 1, 0), z)] + sz[k] + sz[gi(x, std::min(y + 1, DIM_H - 1), z)];
        i8 v = 0;
        if (n != 0 && n != 27) {   // near the surface: something of the other kind round it
          const int ci = colIdx(x, y, z);
          const BlockId id = b.blocks[ci];
          if (b.fixed[ci] == 1 && T[id]) v = LAND_CUBE;             // a structure's: a cube, ground or not
          else if (landCubeBlock(id, 0)) v = 0;                      // (reads as a cube by its block)
          else {
            float f = b.landField ? b.landField(x, y, z) : std::numeric_limits<float>::quiet_NaN();
            if (std::isnan(f)) f = (0.5f - n / 27.f) * 3.f;   // (no shape of the band's own here: the estimate)
            if (landBlock(id)) f = std::min(f, -1.f / LAND_SCALE);   // the block wins: ground is inside...
            // ...and anything else outside (a plant or a cover lies on the land's top: the land runs on into its cell). A hollow a
            // structure dug where the shape says rock (a mine's stairwell, a cellar) is as open as the rock round it is deep: its
            // hollow meets the rock at the cell's faces. Just outside, the rock had reached to the middle of every cell of it:
            // drawn and walked, the stairwell was a crawl, the body held at the top and lifted out onto the roof
            else if (!landSeated(id)) f = b.fixed[ci] == 2 && f < 0 ? std::min(1.f, std::max(-f, 1.f / LAND_SCALE)) : std::max(f, 1.f / LAND_SCALE);
            else {   // ...to its top in the cell, never on over it: in a corridor or room hollowed after the land's shape
                     // (a mineshaft's torch, a carpet), the shape still says rock, and the thing would be a lump of land
              const BlockId up = y + 1 < DIM_H ? b.blocks[colIdx(x, y + 1, z)] : AIR;
              float fu = y + 1 < DIM_H && b.landField ? b.landField(x, y + 1, z) : std::numeric_limits<float>::quiet_NaN();
              if (std::isnan(fu)) fu = y + 1 < DIM_H ? landEstimate(b, x, y + 1, z) : 1.f;
              const BlockId dn = y > 0 ? b.blocks[colIdx(x, y - 1, z)] : AIR;   // (and only on the ground: over a plant, it'd bury it)
              const bool openOver = fu > 0 && !(up && (landBlock(up) || landCubeBlock(up, 0))) && landBlock(dn);
              f = openOver ? std::max(f, -0.45f) : std::max(f, 1.f / LAND_SCALE);
            }
            v = landEncode(f);
          }
        }
        out[(ly << 8) | (z << 4) | x] = v;
        any = any || v != 0;
      }
    }
    if (any) std::memcpy(c.ensureDens(sy), out, sizeof out);
    else c.dropDens(sy);
  }
}

} // namespace dq
