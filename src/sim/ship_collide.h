// sim/ship_collide.h — walking aboard a ship as its hull is drawn (the owner, 2026-12-03: "why blocks, why does it not
// follow the low poly mesh of the ship?"). The rooms you see are low-poly meshes (render/hull_layer.cpp) lofted through
// each module's measured shape; under them the game keeps invisible cells (gen/ship_shell.h: the deck, the light-tight
// hull cells round each room, the glass cells under its windows), whole blocks that stuck out of the curved and sloping
// walls into the room you see: you stopped short of the canopy's glass and the cabin's walls, and where a fitting stood in
// a wall's cell, or the saved cells were laid from another cut of a room than the one drawn, you could slip past them out of
// the rooms, which read as open space (no gravity, no air, the cold).
//
// Now the ship's world carries its hull as drawn (World::shipHull: gen/ship_volume.h, the rooms of the assembly its hull
// is drawn from, the world's record's on both ends of a game, and the design's own cells), and
//   - the hull's invisible cells (sk_hull_cell, sk_glass_cell, a canopy bay's sk_canopy) collide and are picked only where
//     the drawn hull fills them: each cut back to the rooms' open space, in boxes an eighth of a block across, worked out
//     once per cell and kept (a cell clear of every room stays a whole block);
//   - where the drawn hull has one of those cells and the world has something else there (a fitting set in a wall's cell,
//     or nothing at all: a room drawn wider than its saved cells, a hole in the deck), that cell's cut is solid as well;
//     a way through is left alone (an air curtain, a ladder down an old keel's shaft, a trapdoor);
//   - a cell the drawn rooms reach into that the modules left empty (a sloping wall or ceiling reaching past the cells
//     round it) counts as one of the hull's cells: solid outside the rooms, so nothing slips out between them;
//   - the column of space over a room's floor is the room's from the floor up; where a wall leans out from the floor (a
//     chamfer, the glass's sides) the floor's edge is the wall all the way up: an upright body meets its foot, and can't
//     climb the slope in eighth-of-a-block steps. A room's floor drawn a hair over the deck (within 0.15) is the deck's;
//   - no hull cell is a ledge to hang from and pull up onto (sim/player.cpp ledgeSurface): the sliver of a top a wall's
//     cell keeps would lift you out through the glass;
//   - anyone in the drawn rooms, or on the design's room cells, is aboard (sim/suit.cpp: the ship's gravity, air and
//     warmth; client/ship_audio.cpp: the ship's music, not space's). Out past the hull (on its roof, under its belly) is
//     open space as before: the hull's outside is unchanged.
// Nothing new is sent between host and guests: both make it from the same blocks and the same record (a guest's level
// keeps its own, made by the same level system). Saved ships keep their cells: the cut is made over whatever stands there.
// Checked by tools/playtests/ship_collide.json and ship_collide_flood.json (client/test_script.cpp aboardFlood).
#pragma once
#include "common/common.h"
#include "gen/ship_volume.h"
#include <array>
#include <mutex>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace dq {

class Level; class Player; class World;

struct ShipHull {
  ShipVolume vol;
  int deckY = 0;                     // the world's y of the deck's top (hull y 0)
  std::unordered_set<u64> rooms;     // the design's room cells (its air and doorways), world cells
  std::unordered_set<u64> solid;     // its invisible solid cells (the hull's, the glass's, a canopy bay's)
  std::string sig;                   // (the assembly it was made from)
  static u64 key(int x, int y, int z) { return ((u64)(u32)(x + 0x100000) << 42) | ((u64)(u32)(y + 0x100000) << 21) | (u64)(u32)(z + 0x100000); }
  vec3 hullOf(vec3 w) const { return vec3(w.x - 0.5f, w.y - (float)deckY, w.z); }   // a world point in hull space
  bool inside(vec3 worldPoint) const { return vol.inside(hullOf(worldPoint)); }
  // what of a cell the drawn hull fills: whole, or these boxes (sixteenths of the cell: x0 y0 z0 x1 y1 z1; none: it's open)
  struct Cut { bool full = true; std::vector<std::array<float, 6>> boxes; };
  const Cut& cut(ivec3 cell) const;
private:
  mutable std::mutex mx;
  mutable std::unordered_map<u64, Cut> cuts;
};

void registerShipCollide();   // the cells' boxes, the solid under fittings, the level's upkeep (sim/creature_spawn.cpp)
// the hull of the ship's realm (and each visiting ship's) made again when its assembly changes; its level system calls it
void shipHullUpkeep(Level& lv);
// is the player aboard the ship whose realm they're in: in its rooms as drawn, or over the design's room cells (walking down
// from the feet through open cells to one); false where the realm has no ship hull
bool shipHullAboard(Level& lv, const Player& p);

} // namespace dq
