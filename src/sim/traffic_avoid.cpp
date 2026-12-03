// sim/traffic_avoid.cpp — see traffic_avoid.h
#include "sim/traffic_avoid.h"
#include "sim/ship.h"
#include "sim/ship_fly.h"
#include "sim/space_places.h"
#include "sim/station_dock.h"
#include "sim/station_kind.h"
#include "sim/system_model.h"
#include "sim/level.h"
#include "gen/asteroids.h"
#include "gen/station_realm.h"
#include "gen/ship_realm.h"
#include <glm/gtc/matrix_transform.hpp>

namespace dq {

namespace {
constexpr float START = 3.f;   // (the reference's: avoidance starts at three times the reach)
constexpr float MARGIN = 1.15f;
}

float shipClearance(const ShipAvoid& a, vec3 q) {
  const vec3 F = glm::normalize(a.fwd + vec3(1e-6f));
  const vec3 d = q - a.at;
  const float al = glm::dot(d, F);
  const float l = glm::length(d - F * al);
  return std::sqrt((al / a.along) * (al / a.along) + (l / a.lateral) * (l / a.lateral));
}

vec3 avoidShip(const ShipAvoid& a, vec3 q) {
  if (!a.on) return q;
  const vec3 F = glm::normalize(a.fwd + vec3(1e-6f));
  const vec3 d = q - a.at;
  const float al = glm::dot(d, F);
  if (std::fabs(al) >= a.along * START) return q;
  const vec3 rej = d - F * al;
  const float l = glm::length(rej);
  // the swerve: full abeam of your ship, easing out ahead and behind (the reference's force falling off with distance)
  const float w = std::cos(1.5707963f * std::fabs(al) / (a.along * START));
  const float Lt = a.lateral * MARGIN * w;
  // its side: the way it already lies from your ship; dead ahead, to your right (the reference's traffic passes to starboard)
  vec3 side = glm::cross(F, vec3(0, 1, 0));
  if (glm::dot(side, side) < 1e-6f) side = glm::cross(F, vec3(1, 0, 0));
  side = glm::normalize(side);
  vec3 n = rej + side * (0.25f * a.lateral * w);
  if (glm::dot(n, n) < 1e-8f) return q;
  n = glm::normalize(n);
  const float lt = std::sqrt(l * l + Lt * Lt);
  return a.at + F * al + n * lt;
}

bool shipAvoidInStation(Level& lv, const std::string& station, ShipAvoid& out) {
  out = ShipAvoid();
  std::string st; DockPose P;
  if (shipStationPose(lv.info, st, P) && st == station) {   // docking, docked or on its way out: its pose in the station's frame
    const mat4 R = glm::rotate(mat4(1), P.yaw, vec3(0, 1, 0)) * glm::rotate(mat4(1), P.pitch, vec3(1, 0, 0));
    out.on = true;
    out.at = P.origin + vec3(R * vec4(0, SHIP_DECK_Y + 2, 0, 0));
    out.fwd = vec3(R * vec4(0, 0, -1, 0));
    return true;
  }
  // flying free near it: the flight's place in its world's land frame, into the station's
  const ShipPose& s = shipPoseOf(lv);
  if (s.mode != FlyMode::Space) return false;
  const StationKind* k = stationKind(station, (i32)lv.info.seed);
  if (!k) return false;
  glm::dvec3 c, at; glm::dmat3 M, frame; double r = 0;
  if (!placeSkyFrame(lv.info, s.body, c, M, r) || !stationPosition(*k, lv.info, at, &frame)) return false;
  const glm::dmat3 Mt = glm::transpose(M);
  const glm::dvec3 sys = c + Mt * (s.p / SPACE_BLOCKS_PER_UNIT);
  const glm::dvec3 q = glm::dvec3(stationBodyCentre()) + glm::transpose(frame) * (sys - at) / STATION_UNITS_PER_BLOCK;
  if (glm::length(q - glm::dvec3(stationBodyCentre())) > 6000) return false;
  out.on = true; out.at = vec3(q);
  out.fwd = vec3(glm::normalize(glm::transpose(frame) * (Mt * (glm::mat3_cast(s.q) * glm::dvec3(0, 0, -1)))));
  return true;
}

bool shipAvoidAtPlace(Level& lv, const std::string& place, ShipAvoid& out) {
  out = ShipAvoid(); out.along = 34; out.lateral = 18;   // (out in space the traffic gives a wider berth)
  if (shipInTransit(lv)) return false;
  const ShipPose& s = shipPoseOf(lv);
  if (s.mode == FlyMode::Orbit) {   // parked there: the ship's middle at the place's spot, its nose to the land's north
    if (shipOrbitKey(lv) != place) return false;
    out.on = true; out.at = vec3(0); out.fwd = vec3(0, 0, -1);
    return true;
  }
  if (s.mode != FlyMode::Space) return false;
  glm::dvec3 spot;
  if (const SpacePlace* P = spacePlace(place, (i32)lv.info.seed)) { if (P->body != s.body) return false; spot = spacePlaceAt(lv.info, *P); }
  else {
    if (place != s.body) return false;
    glm::dvec3 c; glm::dmat3 M; double r = 0;
    if (!placeSkyFrame(lv.info, place, c, M, r)) return false;
    spot = glm::normalize(glm::dvec3(-0.104, 0.966, -0.19)) * (shipFlightNums().edge.park * r * SPACE_BLOCKS_PER_UNIT);   // (where ships park over that world: sim/ship_fly.cpp)
  }
  out.on = true; out.at = vec3(s.p - spot);
  out.fwd = vec3(glm::mat3_cast(s.q) * glm::dvec3(0, 0, -1));
  return true;
}

} // namespace dq
