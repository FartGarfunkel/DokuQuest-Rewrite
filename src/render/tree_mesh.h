// render/tree_mesh.h — trees drawn as grown wood and leafy crowns (internal to the mesher, like render/mesh_ctx.h).
// A growing tree's branch (sim/dyntree.h: meta bit 4, its radius in the bits over it) is a tapered round piece from its
// cell's middle out to each piece of wood it joins (through a face, or across an edge or a corner where no face joins
// them), each half meeting its neighbour's at their shared boundary with the radius between theirs, bent a little by a
// hash of where it is; the wood's bark all round, its end grain on a stub. A trunk's foot reaches down to what it stands on
// (on a Smooth world's land, to the land's surface). A branch a whole block thick is round too, as wide as its cell.
// A felled tree's wood (MeshInput::feet, render/felled_mesh.h) keeps the foot it stood on, with end grain where it was cut.
// Leaves at foliage detail Medium or High are clumps on twigs: a twig from the wood beside it (or from deeper in the
// crown) into the clump's middle, round it overlapping leaf cards cut from the species' own leaf picture (alpha-cut,
// tinted by the climate), shaded as one rounded mass, the crown's clumps overlapping into one with the block tree's
// outline, swaying with the leaves; a leaf buried in leaves on every side draws nothing.
#pragma once
#include "render/mesh_ctx.h"

namespace dq {

constexpr float LEAF_CARD_REACH = 0.35f;   // how far past its cell a leafy card reaches

// false: not a growing tree's branch drawn this way (the caller draws it as before)
bool emitTreeWood(MeshCtx& c, std::vector<ChunkVertex>& d, BlockId id, int x, int y, int z, u8 meta);
// A tree's log (an upright log in a column standing on soil or meeting leaves, nothing built against it) round, as the
// growing trees' wood is: eight-sided, its bark all round, end grain where its column ends, flared over its cell where it
// stands (so nothing it stood on shows a hole); the block itself is the log it was. false: drawn as the cube (foliage
// detail Low, a built log, a 2x2 trunk)
bool emitTrunkLog(MeshCtx& c, std::vector<ChunkVertex>& d, BlockId id, int x, int y, int z, u8 meta);
// A huge mushroom or Nether fungus (MeshInput::caps: the top of each one's stem, found round the section as it is
// gathered) drawn low-poly over its unchanged blocks, whole from the top of its stem: a round dome of a cap (a brown
// mushroom's a wide gentle disc with a thick rim), its rim curling under, gills in a shallow cone up to the stem, from its
// cap block's and stem's pack pictures; the stem round, thick at its foot, tapering, bowed a little; the blocks of its cap
// draw nothing (a shroomlight a glowing lump in it). Size, tilt and bow by where it stands. A player's mushroom blocks
// with no stem under them stay blocks. False: not one, or foliage detail Low (the blocks).
bool emitHugePlant(MeshCtx& c, std::vector<ChunkVertex>& d, BlockId id, int x, int y, int z, u8 meta);
bool hugePlantBlock(const Registry& R, BlockId id);   // (the blocks emitHugePlant may draw, for the checks)
void findHugeCapsIn(MeshInput& in);                   // (a stem's top with a cap on it, in the input's own cells: tests)
// false: leaves drawn as cubes (foliage detail Low, or not a leaf block)
bool emitLeafCluster(MeshCtx& c, std::vector<ChunkVertex>& d, BlockId id, int x, int y, int z, u8 meta);

} // namespace dq
