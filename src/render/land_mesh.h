// render/land_mesh.h — a Smooth world's land surface for one section (world/land.h): a surface net over the cells'
// distances. One point in each dual cell (the 8 cells round a block corner) where the surface crosses it; a quad for each
// pair of neighbouring cells, one land and one open, joining the points of the 4 dual cells round them. A point in a dual
// cell with a cube in it sits on the block corner, so the land meets every cube at its edges; the land's face against a
// cube that doesn't cover it (a slab, a fence, a carved block) is drawn flat on the cell face. No GL here.
#pragma once
#include "common/common.h"
#include "core/registry.h"
#include "world/chunk.h"
#include <vector>

namespace dq {

// the section's cells and one more on every side (-1..16 on each axis), section-relative
struct LandInput {
  static constexpr int N = 18;
  static int idx(int x, int y, int z) { return ((y + 1) * N + (z + 1)) * N + (x + 1); }
  i8 dens[N * N * N];        // as read (Chunk::dens: through the block)
  BlockId ids[N * N * N];
  u8 carve[N * N * N];
  u8 meta[N * N * N];        // (a cover's height: a thin one is painted on the land, world/land.h landPaintCover)
  LightRgb rgb[N * N * N];   // sun + block RGB (as the chunk mesher has it)
  u8 climate[N * N * 2];     // temp, humidity per column (x, z)
};

#pragma pack(push, 1)
struct LandVertex {
  float px, py, pz;          // section-relative, blocks
  i8 nx, ny, nz;             // the surface's normal (x127)
  u8 corner;                 // which of the triangle's 3 corners this is (0..2): the shader's blend weights
  u16 mat[3];                // the triangle's three corners' blocks (the same in all three of its vertices)
  u8 tint[3];                // temp, humidity of the column, the block's tint kind (Tint::)
  u8 pad[3];
  u32 lit;                   // sun RGB, block RGB, 5 bits each (world/chunk.h packRgbLight): the brightest open cell round it
};
#pragma pack(pop)
static_assert(sizeof(LandVertex) == 32, "land vertex must be 32 bytes");

struct LandMesh { std::vector<LandVertex> tris; };   // 3 vertices to a triangle, counter-clockwise from outside

// does a cube cell's block cover its whole face (so the land beside it draws nothing there)?
bool landCoversFace(BlockId id, u8 carve);

void buildLandMesh(const LandInput& in, LandMesh& out);

} // namespace dq
