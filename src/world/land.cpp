// world/land.cpp — which blocks the land is, which it meets as cubes (world/land.h)
#include "world/land.h"
#include "world/shapes.h"
#include "world/placement.h"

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
  if (freePlaceBlock(id)) return false;                    // things set down where aimed sit on the land (world/placement.h)
  return true;
}

i8 landAfterSet(i8 old, BlockId oldId, BlockId id, u8 carve) {
  if (landCubeBlock(id, carve)) return LAND_CUBE;
  if (landBlock(id)) {
    if (landInside(old)) return old;
    if (old == LAND_CUBE && landBlock(oldId)) return LAND_CUBE;   // one ground block becoming another (grass spreading) keeps its form
    return landEncode(-0.5f);
  }
  if (landInside(old) || old == LAND_CUBE) return LAND_OPEN_FAR;   // dug out: its hollow opens to the full block (a shaft wide enough)
  return old > 0 ? old : landEncode(0.5f);   // open (air, water, plants, torches, ...)
}

i8 landReconcile(i8 stored, bool has, BlockId id, u8 carve) {
  has = has && stored != 0;   // (0 is never a distance: a cell of a land section with nothing stored)
  if (landCubeBlock(id, carve)) return LAND_CUBE;
  if (landBlock(id)) return has && (stored < 0) ? stored : LAND_IN;   // (a stored LAND_CUBE: ground set down as a cube)
  if (landSeated(id)) return has && stored != LAND_CUBE ? stored : LAND_OPEN;   // (the land may run on into its cell)
  return has && stored > 0 ? stored : LAND_OPEN;
}

bool landSeated(BlockId id) {
  const Registry& R = reg();
  if (!id) return false;
  if (R.tRender[id] == (u8)Render::Cross) return !traits(id).fire;
  const u8 k = R.tShape[id];
  return k == ShapeKind::Layer || k == ShapeKind::Carpet || k == ShapeKind::Petals;
}

} // namespace dq
