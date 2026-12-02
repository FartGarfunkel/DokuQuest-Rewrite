// sim/station_traffic.h — the ships that come and go at a station (docs/research/OPEN_SPACE_NOTES.md 1.8 traffic): each of
// its pads but the build pad has its own round, worked out from the world's clock (so everyone sees the same ships in
// the same places, nothing to send or save): a ship comes in from far out along the station's one way in
// (sim/station_dock.h), through the mouth and the tube, settles on its pad, sits there a while, lifts off, turns to the
// mouth and goes out the way it came; then the pad stands empty a while before the next. Each round's ship is one of the
// ship designs with an outside, its modules' variants picked by the round (so they differ), and a name.
#pragma once
#include "sim/station_dock.h"
#include <string>
#include <vector>

namespace dq {

constexpr double TRAFFIC_ROUND = 170.0;   // seconds: a pad's round (in, sat, out, empty)
struct TrafficShip {
  int pad = 0;
  std::string design;   // the ship design its outside is built from
  int seed = 0;         // its modules' variants (assets/ship_hull.h shipHull(design, seed))
  std::string name;
  DockPose pose;
  enum Phase { ARRIVING, SAT, LEAVING } phase = SAT;
  double since = 0;     // seconds into its phase (arriving: since it dropped out of its jump, far out)
  double left = 0;      // seconds left of its phase (leaving: till it jumps away)
};
// the stations' clock: real seconds the world has run (info.data["stationClock"], kept by the host and sent to guests
// with the time of day: the day's own clock stops, speeds up and slows down with the rules, the traffic mustn't)
double stationClock(const LevelInfo& info);
// the ships at or on their way to and from a station now (+ ahead seconds); avoid: your ship there (its middle and heading in
// the station's frame, sim/traffic_avoid.h): the ones under way swerve round it, never into it
struct ShipAvoid;
std::vector<TrafficShip> stationTraffic(const LevelInfo& info, const std::string& station, double ahead = 0, const ShipAvoid* avoid = nullptr);
vec3 trafficShipMiddle(const TrafficShip& t);   // its hull's middle in the station's frame
// the traffic heard aboard (the host: touchdown, lift-off, the thrusters inside): from initCore's creature spawning
void registerStationTraffic();

} // namespace dq
