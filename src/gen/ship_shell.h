// gen/ship_shell.h — a ship's shell from its modules' interior templates (data/space/ship_modules.json: a module's
// "interior", tools/port/ship_parts/<family>.py): the frame ring, deck, roof and bulkheads a module's cells are, its
// openings (the doorway's air curtain, windows and glass, the canopy bay's cells) and its structural pieces (the drive's
// nozzles), so a ship's rooms are assembled from its modules the way its outside is (assets/ship_hull.h). The fittings
// stay the design's own (gen/ship_designs.cpp). Mounts may lay cells too (a lift's hatch in the deck over it).
//
// A template, every z from the module's fore cell (a mount's from its host's), y from the deck you stand on (-1 the deck's
// own cells), x across (the middle line 0):
//   shell        [z0, z1]: the rows walled: the deck under them, side walls x = +-halfWidth up to the roof, the roof at
//                `roof`; wall / roofBlock / deck / end: their blocks (end: a closing wall across); closeFore / closeAft:
//                close the first or last row across (default: when no spine module joins that face)
//   ops          in order, each over what was laid before:
//     bay        the faceted canopy bay at z (gen/canopy_bay.h): its glass cells and the air behind, its anchor block
//     wall       a bulkhead across at z (block), open |x| <= open[0] below y = open[1]
//     door       a doorway in the side wall (side -1 port, +1 starboard) over z0..z1, h high, its top corners cut by cut:
//                air curtains, each a doorway cell
//     cells      cells at each [x, y, z] of `at` (or, fromAt, one at y under the mount's own "at" [x, z]: a lift's hatch
//                under its platform): a block (block, meta), or by kind (a module drawn as a low-poly mesh
//                inside and out keeps blocks only for its deck and its collision and air):
//                  "deck"     the template's deck block (placeable on: benches, fittings)
//                  "air"      the room's air
//                  "solid"    an invisible solid cell (collision; seals the air): the mesh draws what you see
//                  "seal"     the same, kept apart by name for an invisible pane the air stops at (a glass panel's cell)
//                  "doorway"  an air curtain you walk through, a doorway cell (the hull leaves it open)
//                  "block"    the cell's block by key (the default when "block" is given)
//     shape      a module drawn as one low-poly mesh inside and out (its params' "shape": gen/module_shape.h): the room's
//                air, and round it what the game needs underneath, never drawn: the deck you stand and build on and the
//                light-tight cells for collision and air (hull, default sk_hull_cell), the cells under its glass (glass,
//                default sk_glass_cell: the daylight let in); the bulkhead across its flange but the doorway
#pragma once
#include "common/common.h"
#include "sim/ship_modules.h"
#include <memory>
#include <string>
#include <vector>

namespace dq {

struct ShellCell { ivec3 p{0}; std::string key; u8 meta = 0; bool air = false, doorway = false; };
struct ShipVolume;   // (gen/ship_volume.h)

// the cells an assembly's modules lay (band-local, the deck at SHIP_DECK_Y), in order: later over earlier. vol: the rooms
// they're laid round, gathered as the hull draws them (each measured module's and side room's at its place, a canopy bay's)
std::vector<ShellCell> shipShell(const ShipAssembly& a, ShipVolume* vol = nullptr);

// ---- the rooms' real surfaces (the owner, 2026-12-02: fittings floated off the walls). A measured module's room is its
// inner loft at 7/6 blocks a metre, so its walls, chamfers and ceiling stand off the cells' faces; a fitting set against
// one is brought onto it (gen/ship_designs.cpp). Hull space throughout: x from the middle line (a cell's middle at its x),
// y from the deck, z along (a cell's low edge at its z).
struct RoomShape;   // (one spine module's room: gen/module_shape.h)
struct ShipRooms { std::vector<std::shared_ptr<RoomShape>> rooms; };
ShipRooms shipRooms(const ShipAssembly& a);
bool shipInRoom(const ShipRooms& r, vec3 p);   // in a room (or a doorway through a bulkhead between two)
// from p along dir (unit) to the room's surface: t > 0, p in a room and the surface that far on; t < 0, p past the surface
// (in a wall), that far back to it. false: none within reach
bool shipSurfaceAlong(const ShipRooms& r, vec3 p, vec3 dir, float reach, float& t);
// what a fitting puts to its room's surface, by its block (model space: one block across, the floor at y -0.5, its back toward
// -z): WALL its back plane at z0 over x0..x1, y0..y1 (onto the wall it stands against), SET its front plane at z0 (set in a
// wall's cell: its face flush with the wall's), CEIL its top plane at y z0 over x0..x1, z y0..y1 (hung from the ceiling).
// lean: it may lean to a sloping face (a panel set in the hull; a lamp or a box stays upright); slide: how far it may move
// up or down (sixteenths) to sit wholly on one face (0: it stands on the deck)
struct ShipMount { enum Kind { WALL, SET, CEIL }; const char* key; Kind kind; float z0, x0, x1, y0, y1; bool lean = false; int slide = 0; };
const ShipMount* shipMountOf(const std::string& blockKey);   // null: stands on the deck as it is

} // namespace dq
