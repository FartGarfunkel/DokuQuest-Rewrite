// world/land.h — Smooth land worlds (rules.smoothTerrain): every cell keeps its block, and the cells of natural ground also
// keep a signed distance to the land's surface at the cell's centre (Chunk::dens, 16 to a block, negative inside). The land
// is drawn as a surface through those distances (render/land_mesh.h), and what is drawn is what you walk on and aim at.
// A cell the land isn't (a building's block, a slab, a fence, anything a player sets down as a cube) is LAND_CUBE: drawn
// as a block, and the land's surface meets its corners exactly, so land and blocks join without a gap.
#pragma once
#include "common/common.h"
#include "core/registry.h"
#include <algorithm>
#include <cmath>

namespace dq {

constexpr i8 LAND_CUBE = -128;    // a cube the land meets (never land itself)
constexpr i8 LAND_OPEN = 8;       // open, half a block out: what an open cell with nothing better known reads
constexpr i8 LAND_IN = -8;        // land, half a block in: what a land cell with nothing better known reads
constexpr i8 LAND_OPEN_FAR = 127; // open and well away from the land: a dug-out cell (its hollow opens to the full block)
constexpr float LAND_SCALE = 16.f;   // i8 units to a block
// (a cell's distance is always read through its block, landReconcile: what's stored can't contradict what's there, so a
// block changed by any path — a mod, a late generation pass — still meshes and collides as what it is)

// signed distance in blocks (negative inside) -> i8, clamped to -127..127 and never 0 (on the surface reads just outside)
inline i8 landEncode(float d) {
  const float v = std::round(d * LAND_SCALE);
  if (v >= 127.f) return 127;
  if (v <= -127.f) return -127;
  const int i = (int)v;
  return (i8)(i == 0 ? (d < 0 ? -1 : 1) : i);
}
inline float landDecode(i8 v) { return v == LAND_CUBE ? -8.f : (float)v / LAND_SCALE; }
inline bool landInside(i8 v) { return v < 0 && v != LAND_CUBE; }   // a land cell

bool landBlock(BlockId id);                 // natural ground that can be land (blocks.json "terrain")
bool landCubeBlock(BlockId id, u8 carve);   // a solid that the land meets as a cube (see the file comment); false for land,
                                            // open things (air, liquids, plants, torches, snow layers, carpets) and tree parts
// a plant, a cover or a small thing on the ground that lies on the land's top (a Cross plant but fire; a snow layer, carpet or
// petals; loose stones, twigs, a lantern standing on the ground — an unsolid model that needs support): the land may run
// on into its cell as the land's shape has it (it's drawn and stood on at the land's top), where anything else open keeps its
// cell open (a hollow in the land round it, where it was half buried in the land beside)
bool landSeated(BlockId id);
// soil a structure lays down as ground (grass, dirt, sand, gravel, mud, paths, farm plots): land in a Smooth world, not a
// structure's fixed cube (a village's levelled ground, its roads and fields follow the land); stone, snow and clay it builds with
// stay cubes (walls, igloos)
bool landSoil(BlockId id);
// a thin cover lying on the land (a snow or ash layer up to 3/8 of a block, moss): a Smooth world draws it as the land's own
// surface there (render/land_mesh.cpp), not as plates of its own (on a steep slope they broke apart with gaps between)
bool landPaintCover(BlockId id, u8 meta);

// What a cell's distance becomes when its block changes in a Smooth world (World::setBlock): open things open it, cubes
// make it a cube, land blocks make it land unless it already was (or was a ground block set down as a cube: grass spreading
// over a cube of dirt keeps it a cube). `old`/`oldId`: the cell's distance and block before.
i8 landAfterSet(i8 old, BlockId oldId, BlockId id, u8 carve);
// A cell's distance as read: cubes are LAND_CUBE; land keeps a stored inside value (or a stored cube mark: ground set
// down as a cube), else LAND_IN; open cells keep a stored outside value, else LAND_OPEN. has: something is stored.
i8 landReconcile(i8 stored, bool has, BlockId id, u8 carve);
// the model of ground held in a Smooth world: a rounded lump while it goes into the land ("lump:<item>",
// assets/item_models.h), the plain block while the holder puts it down as cubes; "" for anything else
inline std::string landHeldModel(bool smoothWorld, bool asCubes, const std::string& itemId) {
  if (!smoothWorld || asCubes || itemId.empty()) return "";
  const ItemDef* d = reg().item(itemId);
  return d && !d->block.empty() && landBlock(reg().blockId(d->block)) ? "lump:" + itemId : "";
}

// The vertex of the dual cell whose lowest corner cell is (x,y,z): the 8 cells (x..x+1, y..y+1, z..z+1) round the block
// corner (x+1, y+1, z+1). The average of the points where the surface crosses the dual cell's 12 edges (between a land
// cell and an open one), in block units; snapped to the block corner when any of the 8 is LAND_CUBE. Returns false when no
// edge of it crosses. dens(x, y, z) -> i8 for any cell. (Shared by the mesher and the physics, so both see one surface.)
template <class D> bool landDualVertex(const D& dens, int x, int y, int z, float out[3], bool* snapped = nullptr) {
  i8 v[8]; bool cube = false;
  for (int i = 0; i < 8; i++) { v[i] = dens(x + (i & 1), y + ((i >> 1) & 1), z + ((i >> 2) & 1)); cube = cube || v[i] == LAND_CUBE; }
  static const int E[12][2] = {{0, 1}, {2, 3}, {4, 5}, {6, 7}, {0, 2}, {1, 3}, {4, 6}, {5, 7}, {0, 4}, {1, 5}, {2, 6}, {3, 7}};
  float sx = 0, sy = 0, sz = 0; int n = 0;
  for (auto& e : E) {
    const i8 a = v[e[0]], b = v[e[1]];
    const bool ia = landInside(a) || a == LAND_CUBE, ib = landInside(b) || b == LAND_CUBE;
    if (ia == ib) continue;
    // (a cell beside the surface is never more than a block from it: clamping keeps a far value from dragging the point)
    const float fa = std::clamp(landDecode(a), -1.f, 1.f), fb = std::clamp(landDecode(b), -1.f, 1.f);
    const float t = std::clamp(fa / (fa - fb), 0.f, 1.f);
    const int c0 = e[0], c1 = e[1];
    sx += (c0 & 1) + t * ((c1 & 1) - (c0 & 1));
    sy += ((c0 >> 1) & 1) + t * (((c1 >> 1) & 1) - ((c0 >> 1) & 1));
    sz += ((c0 >> 2) & 1) + t * (((c1 >> 2) & 1) - ((c0 >> 2) & 1));
    n++;
  }
  if (snapped) *snapped = cube;
  if (!n && !cube) return false;
  if (cube) { out[0] = x + 1.f; out[1] = y + 1.f; out[2] = z + 1.f; return true; }
  // (cell centres are at +0.5: the dual cell spans x+0.5 .. x+1.5. The offset in it is kept to 1/256 of a block, so the
  // same point seen from the sections on either side of a border is the same float, bit for bit: no cracks)
  auto q = [](float v) { return std::round(v * 256.f) / 256.f; };
  out[0] = x + 0.5f + q(sx / n); out[1] = y + 0.5f + q(sy / n); out[2] = z + 0.5f + q(sz / n);
  return true;
}

} // namespace dq
