// gen/land_density.h — a Smooth world's land, filled in as a generated chunk's blocks are stored (GenBuf::store).
// Only the cells near the land's surface (a cell with a neighbour of the other kind) keep a distance; the rest read
// through their blocks (world/land.h landReconcile). The distance is the band's own shape where its generator gives one
// (GenBuf::landField; NaN from it where it has none), else estimated from the blocks round the cell. Either way the block wins: a land block never
// stores an outside distance and an open cell never an inside one, and what a structure built (GenBuf::fixed) is a cube.
#pragma once
#include "gen/gendefs.h"

namespace dq {

void landFill(const GenBuf& b, Chunk& c);

// The estimate from the blocks: how much of the 3x3x3 round the cell is ground or cube (0..1) -> (0.5 - share) * 3
// blocks. (A flat floor reads -0.5 just under it and +0.5 just over it; a one-block step becomes a slope.)
float landEstimate(const GenBuf& b, int x, int y, int z);

} // namespace dq
