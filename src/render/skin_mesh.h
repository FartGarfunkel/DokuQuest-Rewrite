// render/skin_mesh.h — the low-poly skin of ship and station rooms (docs/superpowers/specs/2026-12-01-lowpoly-ships-design.md,
// docs/research/DIRECTION_NOTES.md B5): rooms are walled with frame blocks (invisible, solid, airtight), and every frame
// face that looks into a sealed room's air gets low-poly panelling, painted from the ship's own pictures (a room: the air a
// fill from the face reaches, closed within SKIN_ROOM_SPAN blocks and SKIN_ROOM_CELLS cells, never meeting the unknown; its
// doors close it; the outside of a hull, open to the world, stays bare under its hull model):
//   walls     two bands: a dark skirt, the lower plate (one plate three blocks long), a thin lit strip at the waist, the
//             upper plates (portrait pairs), the second strip under the ceiling's chamfer (in a wood frame, a cabin's or a
//             bridge's, both bands the ship's timber in iron);
//             a heavy light rib between two plates every third block (in a wood frame a timber post); fillets down to
//             the floor and up to the ceiling. Every strip and bar runs whole and lies on its face: from a face's end, a
//             corner (meeting the next round it) or a post's side, to the next; nothing hangs, overlaps or stands open
//   doorways  the faces round a door (an air curtain) plain, nothing reaching into the doorway
//   floors    the deck plan: a twill aisle two wide down the room's long way, an amber runner on its left and an azure one
//             on its right, light riveted plates outside them, hazard edging at doors
//   ceilings  plates three blocks by two (timber boards over a wood frame: a cabin, a bridge), a beam across every third
//             block over the walls' ribs (heavy, iron-strapped timber under the boards); lamps set in them a trough (lit
//             or dark), its channel running on between
//   windows   a frame round a run of them, a mullion every second block, a hairline of light
// The strips' two colours are the room's own, by what's in it (its purpose: the helm makes a bridge...). Every face's
// corners are shaded by how near they are to where it meets another (the creases). No GL: the builder only makes quads
// (render/skin_layer.cpp packs the pictures and draws them).
#pragma once
#include "common/common.h"
#include <functional>
#include <vector>

namespace dq {

// what a cell is to the skin: unknown (past what was looked at: a fill reaching it is no room), something solid, open air
// (and anything that doesn't fill its cell), a frame wall (metal, or a cabin's with wood infill), floor or window, a door
// (it closes a room; the frame round it is panelled where the room is), a lamp set into the frame (lit or dark)
enum SkinKind : int { SKIN_VOID = -2, SKIN_OTHER = -1, SKIN_AIR = 0, SKIN_WALL = 1, SKIN_FLOOR = 2, SKIN_WINDOW = 3, SKIN_DOOR = 4,
                      SKIN_LAMP_ON = 5, SKIN_LAMP_OFF = 6, SKIN_WALL_WOOD = 7 };
constexpr int SKIN_ROOM_SPAN = 64, SKIN_ROOM_CELLS = 32768;   // the biggest room skinned (a hall 64 across)
// what a fitting in a room says of it (its strips' colours): the room takes its most telling one
enum SkinTag : int { TAG_NONE = 0, TAG_BRIDGE, TAG_CABIN, TAG_ENGINE, TAG_CARGO, TAG_GALLEY, TAG_MED };

// the ship pictures the skin is painted with (32 x 32 tiles: tools/port/ship_skin_paint.py, and the kit's own)
enum SkinPic : int { SP_SKIRT, SP_LOWER_L, SP_LOWER_M, SP_LOWER_R, SP_UPPER_L, SP_UPPER_M, SP_UPPER_R, SP_WOOD_L, SP_WOOD_M, SP_WOOD_R,
                     SP_CEIL_LA, SP_CEIL_MA, SP_CEIL_RA, SP_CEIL_LB, SP_CEIL_MB, SP_CEIL_RB, SP_PLATE_TL, SP_PLATE_TR, SP_PLATE_BL, SP_PLATE_BR,
                     SP_RIB, SP_TWILL, SP_DARK, SP_LIGHT, SP_HAZARD, SP_TIMBER, SP_BEAM, SP_POST, SP_WLOW_L, SP_WLOW_M, SP_WLOW_R, SP_COUNT };
const char* skinPicTile(int pic);   // its tile's name
constexpr u32 skinRGB(int r, int g, int b) { return (u32)r | (u32)g << 8 | (u32)b << 16; }

// a quad: corners in order round it, its face out into the room. Painted (pic >= 0: uv in its picture's texels, 0..32,
// y down) or a flat colour (rgba r | g << 8 | b << 16; glow: a light, unlit). cell: the air its face looks into (its light
// is read there); ao: each corner's shade, 0 dark .. 3 open (the creases)
// dir: the frame face it dresses looks this way (from the frame cell into `cell`)
struct SkinQuad { vec3 p[4]; u32 rgba = 0; bool glow = false; ivec3 cell{0}; ivec3 dir{0}; u8 ao[4] = {3, 3, 3, 3}; int pic = -1; vec2 uv[4]{}; };

// the skin of every skin cell in lo..hi (inclusive): skinAt says what each cell is (a cell outside lo..hi may be asked,
// to see what its faces look into); tagAt (optional) what a cell of air holds (SkinTag)
// what each block (by id) is to the skin (SkinKind) and what it says of a room it stands in (SkinTag), from the registry
void skinClassify(std::vector<signed char>& kinds, std::vector<signed char>& tags);

// maxSpan / maxCells: the biggest room skinned here (a station's hangar and tube are one hall: render/skin_layer.cpp)
void buildSkin(const std::function<int(ivec3)>& skinAt, ivec3 lo, ivec3 hi, std::vector<SkinQuad>& out,
               const std::function<int(ivec3)>* tagAt = nullptr, int maxSpan = SKIN_ROOM_SPAN, int maxCells = SKIN_ROOM_CELLS);
constexpr int SKIN_HALL_SPAN = 192, SKIN_HALL_CELLS = 400000;   // a station's halls (its hangar with its tube)

} // namespace dq
