// sim/ship_build_hands.h — building your ship by hand at the station's build pad, the way the corvette builder does it: no
// menu. With a ship part in hand (sim/ship_builder.h, an item), the places it fits light up on the ship itself (a seam in
// the spine lit over the roof there, a face of a module lit off that face); look at one and the ship shows the part fitted
// there (assets/ship_hull.h's preview: its ghost on the hull), use it and the part goes on (the same fit the builder's screen
// makes, a guest's sent to the host). With the ship wrench in hand, the parts fitted light up instead, red: look at one and
// use it, and it comes off into your bags. The holo shelf by the pad (a station block, "holoShelf") hands you the next ship
// part from your bags, or, crouched, makes the next blueprint you know into its part. The builder's screen at the workshop
// terminal stays, a fallback.
#pragma once
#include "common/common.h"
#include "sim/ship_builder.h"
#include <string>
#include <vector>

namespace dq {

class Level;
class Player;

struct HandSnap {
  vec3 at{0};             // where it's lit (world, the station's realm)
  int snap = -1;          // a place to fit: its index in shipSnaps for the part in hand
  bool fitted = false;    // a part on the ship (the wrench's): spine or a mount, its index
  bool spine = false; int index = -1;
  bool paint = false;     // a dye in hand: the part painted that colour (sim/ship_paint.h)
  u32 colour = 0;         // (the dye's, to light it in)
  std::string label;
};

// at the build pad of the station your ship is docked at (in its realm, within reach of the pad)
bool handBuildHere(Level& lv, const Player& p);
// a ship hull point (blocks: x from the middle line, y from the deck, z along) in the station's realm while the ship is
// docked there; false: it isn't
bool handHullToWorld(Level& lv, vec3 hull, vec3& world);
// the hull point lit for a place: a face of spine module `on` (its middle, a block out from it), or the seam a spine module
// goes in at (over the roof there)
vec3 shipFacePoint(const ShipAssembly& a, int on, const std::string& face);
vec3 shipSeamPoint(const ShipAssembly& a, int spineAt);
// what's lit for this player now: a part in hand, where it fits; the wrench in hand, what's fitted (not the cockpit or the
// engine section); a dye in hand, every part (to paint, lit in the dye's colour); nothing otherwise
std::vector<HandSnap> handSnaps(Level& lv, const Player& p);
// the lit place looked at (from eye along dir): the nearest within a block and a half of the look, within 28 blocks; -1 none
int handSnapLooked(const std::vector<HandSnap>& S, vec3 eye, vec3 dir);
// the ship as it would be with the part in hand fitted at that place (the ghost); false: it wouldn't hold
bool handSnapPreview(Level& lv, const Player& p, const HandSnap& s, ShipAssembly& out);
// use: the part in hand fitted where you look, or the part looked at taken off (the wrench); true when it did (or went to the
// host), with what it said
bool handBuildUse(Level& lv, Player& p, vec3 eye, vec3 dir, std::string* said = nullptr);
// the holo shelf's use: the next ship part from your bags into your hand, or (crouched) the next blueprint's part made
bool holoShelfUse(Level& lv, Player& p);
// the paint rack's use: the ship's next paint scheme (sim/ship_paint.h)
bool paintRackUse(Level& lv, Player& p);

void registerHandBuilder();   // its use hooks (sim/gameplay.h)

} // namespace dq
