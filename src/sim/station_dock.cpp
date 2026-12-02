// sim/station_dock.cpp — see station_dock.h
#include "sim/station_dock.h"
#include "sim/station_kind.h"
#include "sim/level.h"
#include "gen/station_realm.h"
#include "gen/ship_realm.h"
#include "sim/system_model.h"
#include <glm/gtc/matrix_transform.hpp>

namespace dq {

namespace {
float smooth(float t) { t = std::clamp(t, 0.f, 1.f); return t * t * (3 - 2 * t); }
}

DockPose dockPath(float u, int pad, int lane) {
  u = std::clamp(u, 0.f, 1.f);
  const ivec3 pc = stationPadCentre(std::clamp(pad, 0, 3));
  const float D = (float)STATION_DECK_Y, mouth = (float)(ST_MOUTH_Z - 2);
  const float fly = D + 10 - SHIP_DECK_Y, rest = D + 3 - SHIP_DECK_Y;   // (the deck mid-tube in flight; three over the pad landed)
  struct K { float u; vec3 p; };
  const float lx = 9.f * (float)lane;   // (its lane)
  const K keys[] = {{0.f, vec3(lx * 4, fly + 40, mouth - 1800)}, {0.5f, vec3(lx, fly, mouth - 260)}, {0.66f, vec3(lx, fly, mouth)},
                    {0.78f, vec3(lx, fly, (float)ST_TUBE_Z1)}, {0.9f, vec3((float)pc.x, rest + 9, (float)pc.z)}, {1.f, vec3((float)pc.x, rest, (float)pc.z)}};
  DockPose P; P.yaw = PI;
  for (int i = 0; i + 1 < (int)(sizeof(keys) / sizeof(keys[0])); i++) {
    if (u > keys[i + 1].u) continue;
    float s = (u - keys[i].u) / (keys[i + 1].u - keys[i].u);
    s = i == 0 ? 1.f - (1.f - s) * (1.f - s) : smooth(s);   // (in from far out slowing all the way; the rest eased)
    P.origin = glm::mix(keys[i].p, keys[i + 1].p, s);
    if (i == 0) P.pitch = -0.04f * (1.f - s);
    return P;
  }
  P.origin = keys[5].p;
  return P;
}

bool stationSkyTurn(const LevelInfo& info, const StationKind& k, const DockPose& pose, SkyTurn& out) {
  glm::dvec3 at; glm::dmat3 frame;
  if (!stationPosition(k, info, at, &frame)) return false;
  const glm::dmat3 R = glm::dmat3(glm::rotate(glm::dmat4(1), (double)pose.yaw, glm::dvec3(0, 1, 0)) * glm::rotate(glm::dmat4(1), (double)pose.pitch, glm::dvec3(1, 0, 0)));
  const glm::dvec3 eye = R * glm::dvec3(0, SHIP_DECK_Y + 1.6, 0) + glm::dvec3(pose.origin);   // (the ship's deck, in the station's frame)
  out.eye = at + frame * (eye - glm::dvec3(stationBodyCentre())) * STATION_UNITS_PER_BLOCK;
  out.frame = glm::transpose(R);   // (the station's sky, its land's, turned to the ship's)
  return true;
}

bool shipStationPose(const LevelInfo& info, std::string& station, DockPose& pose) {
  // docking or undocking by the ship's own flight (sim/ship_fly.h): its pose on the way, as the flight keeps it
  if (info.data.is_object() && info.data.contains("flight") && info.data["flight"].is_object() && info.data["flight"].contains("dock")) {
    const json& d = info.data["flight"]["dock"];
    if (d.is_object() && d.contains("o") && d["o"].is_array() && d["o"].size() >= 3) {
      station = d.value("st", std::string());
      pose.origin = vec3(d["o"][0].get<float>(), d["o"][1].get<float>(), d["o"][2].get<float>());
      pose.yaw = d.value("yaw", 0.f); pose.pitch = d.value("pitch", 0.f);
      return !station.empty();
    }
  }
  const json& rec = info.data.is_object() && info.data.contains("ship") && info.data["ship"].is_object() ? info.data["ship"] : json();
  if (!rec.is_object()) return false;
  const std::string orbit = rec.value("orbit", std::string("home"));
  if (rec.contains("travel") && rec["travel"].is_object()) {
    const json& T = rec["travel"];
    const std::string to = T.value("to", std::string());
    const double t = T.value("t", 0.0), total = 3 + T.value("cruise", 20.0);
    if (stationRealmOfKey(to) >= 0) {   // arriving: the trip's last seconds
      const double left = total - t, span = std::min<double>(DOCK_ARRIVE_S, total);
      if (left <= span) { station = to; pose = dockPath((float)(1.0 - left / span), STATION_BUILD_PAD); return true; }
    }
    if (stationRealmOfKey(orbit) >= 0 && t < DOCK_LEAVE_S) {   // leaving: lifting off, turning to the mouth, out the way it came
      const float u = 1.f - (float)(t / DOCK_LEAVE_S) * 0.66f;
      station = orbit; pose = dockPath(u, STATION_BUILD_PAD, +1);
      pose.yaw = PI * smooth((u - 0.9f) / 0.1f);
      return true;
    }
    return false;
  }
  if (stationRealmOfKey(orbit) < 0) return false;
  station = orbit; pose = dockPath(1.f, STATION_BUILD_PAD);
  return true;
}

} // namespace dq
