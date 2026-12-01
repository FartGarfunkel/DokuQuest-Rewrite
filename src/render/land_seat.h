// render/land_seat.h — how far the mesher sets a thing down onto a Smooth world's land (render/mesher.cpp placeAfter: a solid
// thing seated by the land as drawn under its corners, the lowest of it, half a block under its middle at most). Layers
// that draw on or in such a thing (a trough's food, a waystone's runes, what lies on a table or a shelf) move with it.
#pragma once
#include "common/common.h"

namespace dq {
class World;
// in blocks, 0 when the mesher doesn't seat it (a Classic world, no land under it within a row or two, a block between)
float landSeatOffset(const World& w, ivec3 at);
}
