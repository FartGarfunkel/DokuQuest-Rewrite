// world/land.cpp — which blocks the land is, which it meets as cubes (world/land.h)
#include "world/land.h"
#include "world/shapes.h"

namespace dq {

bool landBlock(BlockId id) { return reg().tTerrain[id] != 0; }

bool landCubeBlock(BlockId id, u8 carve) {
  const Registry& R = reg();
  if (id == AIR || R.tLiquid[id]) return false;
  if (carve) return R.tSolid[id] != 0;                    // a chiselled cell: a shape, whatever it's made of
  if (!R.tSolid[id] || R.tTerrain[id] || R.tLeaves[id]) return false;
  const u8 r = R.tRender[id];
  if (r == (u8)Render::Cross || r == (u8)Render::Torch || r == (u8)Render::None) return false;
  const u8 k = R.tShape[id];
  if (k == ShapeKind::Layer || k == ShapeKind::Carpet || k == ShapeKind::Petals || k == ShapeKind::Cocoa) return false;   // covers that lie on the land
  if (traits(id).branch) return false;                    // tree parts stand on the land
  return true;
}

i8 landAfterSet(i8 old, BlockId oldId, BlockId id, u8 carve) {
  if (landCubeBlock(id, carve)) return LAND_CUBE;
  if (landBlock(id)) {
    if (landInside(old)) return old;
    if (old == LAND_CUBE && landBlock(oldId)) return LAND_CUBE;   // one ground block becoming another (grass spreading) keeps its form
    return landEncode(-0.5f);
  }
  return old > 0 ? old : landEncode(0.5f);   // open (air, water, plants, torches, ...)
}

} // namespace dq
