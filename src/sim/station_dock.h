// sim/station_dock.h — ships coming into a station and leaving it, along one real path in the station's own frame
// (gen/station_realm.h: x across, y up, z along its axis, the mouth at -z): in from far out on its axis, slowing to the
// approach point in front of the mouth, through the mouth and the tube, across the hangar to over its pad, and down onto
// it; leaving the same way out. Your ship takes it at the end of a trip to a station (the last DOCK_ARRIVE_S seconds of the
// trip: the view from the ship is the station growing to fill the canopy, then the tube, then the hangar round you) and
// sits on the build pad while it's docked (sim/ship_workshop.h); the station's traffic takes it to and from its other pads
// (sim/station_traffic.h).
//
// A pose places a ship's design (its band-local blocks, its deck at SHIP_DECK_Y) in the station's frame: station = R(yaw)
// * design + origin; yaw 0 its bow toward -z (the mouth), pi toward the concourse.
#pragma once
#include "common/common.h"
#include <string>

namespace dq {
struct LevelInfo;

constexpr float DOCK_ARRIVE_S = 20.f;   // the trip's last seconds: in from far out to settled on the pad
constexpr float DOCK_LEAVE_S = 16.f;    // off the pad and out past the approach point
struct DockPose { vec3 origin{0}; float yaw = 0; float pitch = 0; };
// a ship's pose on the way in to pad `pad` (0..3), u from 0 (far out) to 1 (settled); leaving is the way in backwards
// lane: -1 the way in (the tube's left as you come in), +1 the way out (the other side), so ships coming and going pass
DockPose dockPath(float u, int pad, int lane = -1);
// your ship and a station: the station it's arriving at or docked at, and its pose there now (false: neither: in orbit
// over a world, under way elsewhere, or still far off on the trip)
bool shipStationPose(const LevelInfo& info, std::string& station, DockPose& pose);
// the sky from your ship at that pose (sim/system_model.h SkyTurn): its eye in the system, the sky turned with the ship
struct SkyTurn;
struct StationKind;
bool stationSkyTurn(const LevelInfo& info, const StationKind& k, const DockPose& pose, SkyTurn& out);

} // namespace dq
