// render/mesh_home_flora.h — the home world's small plants low-poly, built from the plant kit (render/mesh_flora.cpp's
// leaves and heads, render/mesh_organic_kit.h's facets) as the other worlds' plants are: grass and tall grass, ferns,
// flowers and tall flowers, bushes, saplings, crops at each stage of their growth, mushrooms, sugar cane, kelp and
// seagrass, dead bushes, vines on their walls and lily pads on the water. A block takes part by blocks.json "homePlant":
// the key of its part tree (data/parts/home_plant.json, written by tools/port/home_flora.py: the tree's rig is the plant's
// plan, its slots its leaf and head, its ranges its numbers; "double", "stages", "sway" among its own fields). Each facet
// is one colour of the plant's own picture (its stage's for a crop, its upper half's for the head of a two-tall one;
// green parts from its greens, a flower's head from its brightest), tinted by the climate as the plant was, and the
// soft parts sway as the foliage does. The block itself is unchanged: what it drops, how it's harvested, how it grows.
// With foliage detail Low (or plant detail off) the plants stay the flat cross they were.
#pragma once
#include "render/mesh_ctx.h"

namespace dq {
// draws the plant at (x, y, z) if its block has a home plant; false: not one, or not in detail (the cross draws it)
bool emitHomeFlora(MeshCtx& c, std::vector<ChunkVertex>& d, BlockId id, int x, int y, int z, u8 meta);
// the plans emitHomeFlora knows (a part tree's rig): for the data's checks
bool homeFloraPlanKnown(const std::string& plan);
} // namespace dq
