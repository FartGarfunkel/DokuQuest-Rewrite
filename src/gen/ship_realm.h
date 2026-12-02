// gen/ship_realm.h — the ship you start aboard (world type "ship", the side realm REALM_SHIP; gen/ship_realm.cpp) and its
// designs (gen/ship_designs.cpp): every world's ship is one of a handful of designs, each its own hull, look and rooms, with
// the same systems in each (the teleporter pad, the main breaker, the status board, the lamps, the eight burnt-out panels
// of the repairs) in places of its own. A new world starts aboard the scout (the rule shipDesign can name another) and keeps it.
#pragma once
#include "common/common.h"
#include "common/fs.h"
#include "world/placement.h"
#include <map>
#include <string>
#include <vector>

namespace dq {

// the ship's deck: band-local y you stand at aboard (the realm is one band, stored as the Overworld's), in every design
constexpr int SHIP_DECK_Y = 128;

// where a design's systems are (band-local blocks)
struct ShipLayout {
  std::string key, name, blurb;            // "scout", "Scout", a line for the create-world screen
  ivec3 pad{0, SHIP_DECK_Y, 0};            // the teleporter pad, set in the deck; you come aboard standing beside it
  std::vector<ivec3> lamps;                // the roof's lamps, dark on emergency power: [0, mainLamps) light when the breaker is
  int mainLamps = 2;                       //   thrown, the rest once the power couplings are mended
  std::string litLamp = "sea_lantern";     // what a lit lamp is
  std::string darkLamp = "redstone_lamp";  // ... and a dark one (the scout's: a trough's dark segment)
  std::vector<ivec3> emergency;            // the red emergency lights on the deck, out when the power comes back
  std::string emergencyLamp = "redstone_torch", emergencyOff;   // an emergency light lit, and out ("": gone; the scout's: its beacon dark)
  ivec3 breaker{0}, status{0};             // the main breaker (in a wall); the status board (a sign)
  std::map<std::string, ivec3> faults;     // repair key (data/space/repairs.json) -> its burnt-out panel
  std::string hullBlock = "light_gray_concrete";   // a mended hull plate ("fixed": "@hull")
  std::vector<ivec3> airlocks;             // each airlock's inner door (its lower half, in the side wall)
  std::vector<ivec3> doorways;             // a big doorway's cells, each an air curtain (walked through, the air kept in: sim/rooms.h)
  ivec3 fabricator{0};                     // the fabricator (sim/ship.cpp: powered once the couplings are mended)
  ivec3 computer{0};                       // the bridge's computer (its monitor beside it, a keyboard by the seat)
  ivec3 lo{0}, hi{0};                      // the whole ship's bounds, its thrusters and wings too
  ivec3 standOff{0, 0, 1};                 // where you stand beside the pad (the designs: to its south)
  vec3 stand() const { return vec3(pad.x + standOff.x + 0.5f, (float)pad.y, pad.z + standOff.z + 0.5f); }   // beside the pad (band-local: add the band's base)
};

const std::vector<std::string>& shipDesigns();                 // the design keys, in the order the create-world screen shows them
// a ship the players built and commissioned (sim/ship_commission.cpp): design "custom", its layout kept in the ship's record
// and set here when the world opens or the ship is commissioned; its realm's generator builds nothing new
void setCustomShipLayout(const ShipLayout& L);
ShipLayout customLayoutFromJson(const json& j);
json customLayoutToJson(const ShipLayout& L);
const ShipLayout& shipLayout(const std::string& design);        // an unknown key: the scout
// the design a new ship is built to: the rule's ("random" or "" picks one by the world's seed)
std::string chooseShipDesign(const std::string& rule, i32 seed);

// the status board's four lines for the ship as it is (power on or not)
inline void shipStatusLines(bool power, const char* out[4]) {
  out[0] = power ? "POWER: ON" : "POWER: EMERGENCY"; out[1] = "TELEPORT: LOCAL"; out[2] = "DRIVE: BURNT OUT"; out[3] = "FUEL: EMPTY";
}

// a design's blocks and block entities, as built (band-local x, y, z), for the generator
struct ShipCell { u16 id = 0; u8 meta = 0; };
struct ShipBuilt {
  std::map<std::tuple<int, int, int>, ShipCell> cells;
  std::map<std::tuple<int, int, int>, json> entities;
  std::map<std::tuple<int, int, int>, PlaceRec> placed;   // where a fitting sits in its cell (world/placement.h): flush on its wall
};
const ShipBuilt& shipBuilt(const std::string& design);

void registerShipWorldGen();

} // namespace dq
