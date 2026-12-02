// render/mesh_organic.h — round shapes of their own for what grows (blocks.json "organic"): a cactus is a ribbed column
// (a dome at its top), a pumpkin a squat ribbed ball with a stem, a melon a round striped ball. Painted with the block's
// own pictures. (A cube of each read as a block, not as the thing)
#pragma once
#include "render/mesh_ctx.h"

namespace dq {

// draws the organic block at (x, y, z) into d; false: not one of them. The other worlds' plants ("organicShape": crystal,
// reeds, bulb, root, tuft, bladder, cap) are low-poly shapes, each facet one colour of the plant's own picture
bool emitOrganic(MeshCtx& c, std::vector<ChunkVertex>& d, BlockId id, int x, int y, int z);
bool organicShapeKnown(const std::string& shape);
// the other worlds' land decor (render/mesh_decor.cpp: rocks, rock, boulder, spire, pillar, formation, vent, ribs, skull,
// wreck, snag) and their plants past the first few (render/mesh_flora.cpp), by "organicShape"; false: not one of them
bool emitDecorShape(MeshCtx& c, std::vector<ChunkVertex>& d, const BlockDef& b, const std::string& shape, int x, int y, int z);
bool emitFloraShape(MeshCtx& c, std::vector<ChunkVertex>& d, const BlockDef& b, const std::string& shape, int x, int y, int z);
bool decorShapeKnown(const std::string& shape);
// the far worlds' sites' shells (render/mesh_sites.cpp: site_dome, site_hull, site_monolith, site_mast, site_pod)
bool emitSiteShape(MeshCtx& c, std::vector<ChunkVertex>& d, const BlockDef& b, const std::string& shape, int x, int y, int z);
bool siteShapeKnown(const std::string& shape);
bool emitSettleShape(MeshCtx& c, std::vector<ChunkVertex>& d, const BlockDef& b, const std::string& shape, int x, int y, int z);   // render/mesh_settle.cpp: the settlements' roofs
bool settleShapeKnown(const std::string& shape);
bool floraShapeKnown(const std::string& shape);

} // namespace dq
