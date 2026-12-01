// render/skin_mesh.h — the low-poly skin of ship and station rooms (docs/superpowers/specs/2026-12-01-lowpoly-ships-design.md):
// rooms are walled with frame blocks (invisible, solid, airtight), and every frame face that looks into open air gets
// low-poly panelling: bevelled inset panels on walls and ceilings, carbon plates on floors with glowing runners along the
// walls' feet, a rib every third cell along a wall, an accent strip at waist height and at the ceiling's edge (azure toward
// -z of the room's middle, amber toward +z), chamfered fillets where walls meet the floor and the ceiling, and a frame round
// every window. No GL: the builder only makes quads (render/skin_layer.cpp draws them).
#pragma once
#include "common/common.h"
#include <functional>
#include <vector>

namespace dq {

enum SkinKind : int { SKIN_OTHER = -1, SKIN_AIR = 0, SKIN_WALL = 1, SKIN_FLOOR = 2, SKIN_WINDOW = 3 };
struct SkinQuad { vec3 p[4]; u32 rgba; bool glow; };   // corners in order round it, its face out into the room; rgba r | g << 8 | b << 16

// the skin of every skin cell in lo..hi (inclusive): skinAt says what each cell is (a cell outside lo..hi may be asked,
// to see what its faces look into)
void buildSkin(const std::function<int(ivec3)>& skinAt, ivec3 lo, ivec3 hi, std::vector<SkinQuad>& out);

} // namespace dq
