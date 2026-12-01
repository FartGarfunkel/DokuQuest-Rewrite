// render/skin_mesh.h — the low-poly skin of ship and station rooms (docs/superpowers/specs/2026-12-01-lowpoly-ships-design.md):
// rooms are walled with frame blocks (invisible, solid, airtight), and every frame face that looks into a sealed room's air
// gets low-poly panelling (a room: the air a fill from the face reaches, closed within ROOM_SPAN blocks and ROOM_CELLS
// cells, never meeting the unknown; its doors close it; the outside of a hull, open to the world, stays bare under its
// hull model): bevelled inset panels on walls and ceilings, carbon plates on floors with glowing runners along the
// walls' feet, a rib every third cell along a wall, an accent strip at waist height and at the ceiling's edge (azure toward
// -z of the room's middle, amber toward +z), chamfered fillets where walls meet the floor and the ceiling, and a frame round
// every window. No GL: the builder only makes quads (render/skin_layer.cpp draws them).
#pragma once
#include "common/common.h"
#include <functional>
#include <vector>

namespace dq {

// what a cell is to the skin: unknown (past what was looked at: a fill reaching it is no room), something solid, open air
// (and anything that doesn't fill its cell), a frame wall, floor or window, a door (it closes a room; the frame round it is
// panelled where the room is)
enum SkinKind : int { SKIN_VOID = -2, SKIN_OTHER = -1, SKIN_AIR = 0, SKIN_WALL = 1, SKIN_FLOOR = 2, SKIN_WINDOW = 3, SKIN_DOOR = 4, SKIN_LAMP_ON = 5, SKIN_LAMP_OFF = 6 };
constexpr int SKIN_ROOM_SPAN = 64, SKIN_ROOM_CELLS = 32768;   // the biggest room skinned (a hall 64 across)
// corners in order round it, its face out into the room; rgba r | g << 8 | b << 16; cell: the air its face looks into (its
// light is read there)
struct SkinQuad { vec3 p[4]; u32 rgba; bool glow; ivec3 cell{0}; u8 ao[4] = {3, 3, 3, 3}; };   // ao: each corner's shade, 0 dark .. 3 open (the creases)

// the skin of every skin cell in lo..hi (inclusive): skinAt says what each cell is (a cell outside lo..hi may be asked,
// to see what its faces look into)
void buildSkin(const std::function<int(ivec3)>& skinAt, ivec3 lo, ivec3 hi, std::vector<SkinQuad>& out);

} // namespace dq
