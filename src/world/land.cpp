// world/land.cpp — which blocks the land is, which it meets as cubes (world/land.h)
#include "world/land.h"
#include "world/shapes.h"
#include "world/placement.h"
#include "sim/blockinfo.h"
#include <vector>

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
  if (R.tOrganic[id]) return false;                       // a pumpkin, a melon, a cactus: round, on the land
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
  // a plant or a cover the land ran into, picked or melted: the land stays as it was, its cell just open at its middle (it
  // opened to a hollow as if dug)
  if (landInside(old) && landSeated(oldId)) return landSeated(id) ? old : (i8)1;   // (another plant in its place: as it was)
  if (landInside(old) || old == LAND_CUBE) return LAND_OPEN_FAR;   // dug out: its hollow opens to the full block (a shaft wide enough)
  return old > 0 ? old : landEncode(0.5f);   // open (air, water, plants, torches, ...)
}

i8 landReconcile(i8 stored, bool has, BlockId id, u8 carve) {
  has = has && stored != 0;   // (0 is never a distance: a cell of a land section with nothing stored)
  if (landCubeBlock(id, carve)) return LAND_CUBE;
  if (landBlock(id)) return has && (stored < 0) ? stored : LAND_IN;   // (a stored LAND_CUBE: ground set down as a cube)
  if (landSeated(id)) return has && stored != LAND_CUBE ? stored : LAND_OPEN;   // (the land may run on into its cell)
  // a liquid's cell is open to its middle at least: where the land's shape said ground and a structure dug a channel (or a
  // pool was filled by hand), the stored distance is just outside, and the land's surface ran on through the water to the
  // cell's middle (a channel drawn as a film of water over the ground)
  if (reg().tLiquid[id]) return has && stored > LAND_OPEN ? stored : LAND_OPEN;
  return has && stored > 0 ? stored : LAND_OPEN;
}

bool landSoil(BlockId id) {
  static const std::vector<u8> soil = [] {
    std::vector<u8> v(MAX_BLOCKS, 0);
    for (const char* k : {"grass", "snowy_grass", "dirt", "coarse_dirt", "podzol", "rooted_dirt", "mud", "gravel", "sand", "red_sand",
                          "silver_sand", "desert_sand", "dirt_path", "farmland", "dirt_with_dry_grass", "dry_dirt", "dry_dirt_with_dry_grass",
                          "dirt_with_coniferous_litter", "dirt_with_rainforest_litter", "mycelium", "sky_grass", "scorched_dirt", "rich_scorched_dirt"})
      if (const BlockId b = reg().blockId(k); b && b < MAX_BLOCKS) v[b] = 1;
    return v;
  }();
  return id < soil.size() && soil[id];
}

bool landPaintCover(BlockId id, u8 meta) {
  if (!id) return false;
  const Registry& R = reg();
  if (R.tShape[id] == ShapeKind::Layer) return (meta & 7) <= 2;   // (a snow or ash layer up to 3/8 of a block)
  return R.block(id).key == "moss_carpet";
}

bool landSeated(BlockId id) {
  const Registry& R = reg();
  if (!id) return false;
  // (not what hangs from a ceiling or is held by a wall: a vine, a torch, a sign. They'd slide down onto the land under them)
  if (bhas(id, BF::Hangs) || bhas(id, BF::Attached) || R.tRender[id] == (u8)Render::Torch) return false;
  if (R.tRender[id] == (u8)Render::Cross) return !traits(id).fire;
  const u8 k = R.tShape[id];
  if (k == ShapeKind::Layer || k == ShapeKind::Carpet || k == ShapeKind::Petals) return true;
  if (R.tOrganic[id]) return true;   // (a pumpkin, a melon, a cactus: set on the land's top)
  // a thing set on the ground that the land doesn't meet as a cube (loose stones, twigs, a lantern, bamboo, sea pickles,
  // candles): a model, or set down where aimed; not a torch (one on a wall is held there by the wall)
  // (a model sits on whatever's under it, held up or not: a hollow log, a sculk vein)
  if (R.tRender[id] == (u8)Render::Model) return freePlaceBlock(id) && !landCubeBlock(id, 0);
  return bhas(id, BF::NeedsSupport) && freePlaceBlock(id) && !landCubeBlock(id, 0);
}

} // namespace dq
