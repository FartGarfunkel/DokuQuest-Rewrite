// render/mesh_home_flora.h — the home world's small plants low-poly, built from the plant kit (render/mesh_flora.cpp's
// leaves and heads, render/mesh_organic_kit.h's facets) as the other worlds' plants are: grass and tall grass, ferns,
// flowers and tall flowers, bushes, saplings, crops at each stage of their growth, mushrooms, sugar cane, kelp and
// seagrass, dead bushes, vines on their walls and lily pads on the water. A block takes part by blocks.json "homePlant":
// the key of its part tree (data/parts/home_plant.json, written by tools/port/home_flora.py: the tree's rig is the plant's
// plan, its slots its leaf and head, its ranges its numbers; "double", "stages", "sway" among its own fields). Its leaves,
// blades and petals wear strips of the plant's own pack picture (its stage's for a crop, its upper half's or its head's
// for a flower; alpha-cut to their pixels); its stems, berries and caps are facets in that picture's own colours; tinted
// by the climate as the plant was, and the soft parts sway as the foliage does. Past the plants' detail ring it is the
// same plant with fewer blades. The block itself is unchanged: what it drops, how it's harvested, how it grows. Only with
// foliage detail Low are the plants the flat cross they were.
#pragma once
#include "render/mesh_ctx.h"

namespace dq {
// draws the plant at (x, y, z) if its block has a home plant; false: not one, or not in detail (the cross draws it)
bool emitHomeFlora(MeshCtx& c, std::vector<ChunkVertex>& d, BlockId id, int x, int y, int z, u8 meta);
// the plans emitHomeFlora knows (a part tree's rig): for the data's checks
bool homeFloraPlanKnown(const std::string& plan);
// would this block be drawn as a sprite (the old flat cross or flat plant picture) with foliage detail on? A plant with
// no home tree: not fire (particles), another world's plant (its own shape), a player's carpet or stone (dripstone)
bool plantDrawnAsSprite(const Registry& R, BlockId id);
} // namespace dq
