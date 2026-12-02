// sim/space_traffic.h — the ships going about a system round where your ship is (stream 10; data/space/space_places.json
// "traffic" and "pirates", tools/port/space_places_kit.py), the open-space reference's way:
//   traffic  at most 15 near you (within 10,000 blocks), how many by how busy the system is (its conflict's spawn rate);
//            each drops out of its jump with a flash a few thousand blocks off, crosses past at its class's speed and jumps
//            away (or goes down to the world below). Its class by the system's economy's weights (shuttle, hauler, fighter,
//            explorer, the rare exotic), 10% flying a pirate's colours (85% in a pirate system). Each one's look is a
//            corvette put together from the ship parts by its class and seed. Worked out from the stations' clock alone (no
//            record, nothing to send: everyone sees the same ships in the same places), as a station's traffic is.
//   pirates  now and then (the reference's 300-500 s, a slower 400-600 s three times in ten) while your ship is out in space
//            (over a world, in a field, alongside a derelict; never docked), a roll by how lawless the system is: one to three
//            of them drop out of a red flash and come at you, circling, firing at the ship: its shields, then its hull (a
//            fault now and then: the breaker, a fuel leak). They break off after their battle (20 s) and a while circling
//            (30 s), taking a little of the hold if they got through. Set a course and they're left behind; out on a
//            spacewalk a multitool's bolts and beam can drive them off (each a few hits; a wreck's salvage where one falls).
//            Its record: the world's "spaceplaces" "pirates" (sent to guests); their paths are worked out from it.
// Positions are in blocks from where your ship is (the place's spot), along its world's land axes: the ship's realm's axes.
#pragma once
#include "common/common.h"
#include "common/fs.h"
#include <string>
#include <vector>

namespace dq {
class Level; class Player; struct LevelInfo;
struct ShipAssembly;

struct SpaceShip {
  int slot = 0;
  std::string cls;          // shuttle, hauler, fighter, explorer, exotic
  int look = 0;             // its variant of its class's look (0..15: a seed of its starship family, sim/starships.h)
  bool pirate = false;
  std::string name;
  vec3 pos{0};              // blocks from your ship's place
  vec3 fwd{0, 0, -1};       // the way its nose points
  float speed = 0;
  enum Phase { WARP_IN, CRUISE, WARP_OUT } phase = CRUISE;
  double since = 0, left = 0;   // seconds into its phase, and left of it
};
// the ships round a place now (+ ahead seconds): "" or a station's key gives none (a station has its own traffic)
// avoid: your ship in the place's space (sim/traffic_avoid.h): they swerve round it, never into it
struct ShipAvoid;
std::vector<SpaceShip> spaceTraffic(const LevelInfo& info, const std::string& place, double ahead = 0, const ShipAvoid* avoid = nullptr);
// a class's look: its starship family's ship (sim/starships.h) from the look's seed; else a corvette of the ship parts (its
// cockpit, rooms, side pieces and engine by the variant)
bool spaceShipAssembly(const std::string& cls, int look, ShipAssembly& out);
// the system's busyness and its classes' weights (its station's economy and conflict; a system without one: by its seed)
int systemConflict(const LevelInfo& info, const std::string& systemKey);
int systemEconomy(const LevelInfo& info, const std::string& systemKey);

// ---- pirates
struct Pirate {
  int i = 0; std::string cls; int look = 0;
  vec3 pos{0}, fwd{0, 0, -1};
  bool down = false;        // shot down
  bool hidden = false;      // not come yet (the warning: the hold being scanned)
  bool firing = false;      // a bolt in flight from it now (its shot: from pos toward your ship)
  float shotT = 0;          // 0..1 along the shot's way
};
struct PirateRaid { bool on = false; double t = 0; int count = 0; u64 seed = 0; std::string place; std::vector<Pirate> ships; bool leaving = false; };
PirateRaid pirateRaid(const LevelInfo& info, double ahead = 0, const ShipAvoid* avoid = nullptr);   // the raid now (on: false: none)
double pirateWarnSeconds();                                          // the warning before they come (the hold scanned)
bool pirateRaidStart(Level& lv, int count = 0);                      // one now, where your ship is (count 0: by the hold); false: can't
// the raid over (sim/ship_fly.cpp: its raiders fought in free flight, all down or gone): the next roll's wait begins
void pirateRaidEnd(Level& lv);
// raiders who got through take this share of the hold's biggest stack (what they took, "" none)
std::string pirateTakeShare(Level& lv, float share);
// a ray (the ship's realm, global) against the raiders: the nearest within reach
bool pirateRay(Level& lv, vec3 from, vec3 dir, float reach, int& pirate, vec3& hit);
void pirateHit(Level& lv, Player& p, int pirate, float damage);     // the host's side; a guest's goes as content action "pirate"
void registerSpaceTraffic();                                         // the raids' system and the traffic's sounds

} // namespace dq
