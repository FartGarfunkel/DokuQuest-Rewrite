// render/mesh_organic.h — round shapes of their own for what grows (blocks.json "organic"): a cactus is a ribbed column
// (a dome at its top), a pumpkin a squat ribbed ball with a stem, a melon a round striped ball. Painted with the block's
// own pictures. (A cube of each read as a block, not as the thing)
#pragma once
#include "render/mesh_ctx.h"

namespace dq {

// draws the organic block at (x, y, z) into d; false: not one of them
bool emitOrganic(MeshCtx& c, std::vector<ChunkVertex>& d, BlockId id, int x, int y, int z);

} // namespace dq
