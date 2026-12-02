// sim/traffic_avoid.h — the traffic keeping its hulls clear of your ship, the open-space reference's way (its ships look
// ahead along their way and are pushed off it by whatever's there, harder the nearer, starting at twice a hull's reach
// and done by three times it: "avoidance", its rays and force): a ship of the traffic swerves aside round yours, out of its
// way and back onto its own once past. Ours is worked out from where everything is (no state, so everyone sees the same),
// in the frame the traffic flies in (a station's own; a place's space): your ship a capsule along its heading, a hull's
// half length ahead and behind, a beam's half across; a ship of the traffic swerving square to your heading so that it never
// comes inside it, the swerve easing in from three times that distance ahead and out the same behind.
#pragma once
#include "common/common.h"
#include <string>

namespace dq {
class Level;

struct ShipAvoid {
  bool on = false;
  vec3 at{0};              // your ship's middle (the frame's blocks)
  vec3 fwd{0, 0, -1};      // its heading
  float along = 26, lateral = 14;   // the clearance a hull must keep: ahead and behind, and across (both hulls' reach)
};
// the share of the clearance a point keeps from your ship (an ellipsoid round it): 1 and over is clear
float shipClearance(const ShipAvoid& a, vec3 q);
// a ship of the traffic at q swerved clear of yours (unchanged when it's clear by three times over)
vec3 avoidShip(const ShipAvoid& a, vec3 q);
// your ship in a station's own frame (docking, docked or flying near it), or in a place's space (blocks from where ships
// park there, its world's land axes): false when it isn't there to be avoided
bool shipAvoidInStation(Level& lv, const std::string& station, ShipAvoid& out);
bool shipAvoidAtPlace(Level& lv, const std::string& place, ShipAvoid& out);

} // namespace dq
