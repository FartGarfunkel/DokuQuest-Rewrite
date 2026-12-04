// gen/ship_volume.h — the open space a ship's hull draws round its rooms, from the same geometry its mesh is lofted through
// (gen/module_shape.h: each measured module's room, the inner sections between its stations, and the round doorway through
// its bulkhead; gen/canopy_bay.h: the faceted canopy bay's room behind its glass). Its rooms are the ones the ship's shell
// lays its cells from (gen/ship_shell.h shipShell: every spine module's, every mount's and every side room's, at its place).
//
// Walking aboard follows it (sim/ship_collide.h): the hull's invisible cells are cut back to it, so the walls, the canopy,
// the ceilings and the doorways stop you where they are drawn, not at the cells' faces; and whoever is in it is aboard
// (gravity, air, warmth: sim/suit.cpp).
//
// It is asked a column at a time: the spans of height open on the upright line at (x, z), each from a floor up to the
// ceiling or the wall over it. A room's span is open only where the line comes up through the room's floor: where it comes
// up through a wall leaning out from the floor (a chamfer, the canopy's sides), the part over that slope is the wall's (an
// upright body meets the wall's foot first, and there's no ledge to stand on up the slope). The deck's own row stays shut:
// a room's floor a hair over the deck is taken down to it (the room cells' floor). Hull space: x from the middle line (a
// cell's middle at its x), y from the deck, z along (a cell's low edge at its z).
#pragma once
#include "common/common.h"
#include "gen/module_shape.h"
#include <string>
#include <vector>

namespace dq {

struct ShipVolume {
  struct Room { mshape::Shape s; vec2 off{0}; float zlo = 0, zhi = 0, xr = 0, ytop = 0; };   // off: a side room's (x, y) from its host's frame
  struct Bay { float z = 0; };   // a canopy bay: its anchor cell's z (gen/canopy_bay.h's frame: x as the hull's, y from the deck)
  std::vector<Room> rooms;
  std::vector<Bay> bays;
  vec3 lo{1e9f}, hi{-1e9f};      // round them all

  void addRoom(const mshape::Shape& s, ivec3 off);
  void addBay(int z);
  bool empty() const { return rooms.empty() && bays.empty(); }
  // the open spans of height (lo, hi) on the upright line at (x, z), from the lowest up, overlapping ones joined
  void spans(float x, float z, std::vector<vec2>& out) const;
  bool inside(vec3 p) const;     // p in one of them
  // p in a room exactly as drawn (its inner loft, its doorway, a bay's room behind its glass), the walls' slopes too: what
  // the playtests measure the walls against (sim/ship_collide.h keeps you out of the slopes, as above)
  bool insideDrawn(vec3 p) const;
  // (for the playtests' log: the open spans at (x, z) and each room's inner section there)
  std::string describe(float x, float z) const;
};

} // namespace dq
