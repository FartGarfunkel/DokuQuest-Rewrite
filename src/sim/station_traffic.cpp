// sim/station_traffic.cpp — see station_traffic.h
#include "sim/station_traffic.h"
#include "sim/traffic_avoid.h"
#include <glm/gtc/matrix_transform.hpp>
#include "sim/ship_modules.h"
#include "sim/level.h"
#include "gen/station_realm.h"
#include "common/noise.h"
#include "sim/entity.h"
#include "sim/station_kind.h"
#include "gen/ship_realm.h"
#include "world/dims.h"
#include <map>
#include <set>

namespace dq {

namespace {
float smooth(float t) { t = std::clamp(t, 0.f, 1.f); return t * t * (3 - 2 * t); }
const char* NAMES[] = {"Long Haul", "Kestrel", "Mira's Luck", "Dustrunner", "Second Wind", "Iron Gull", "Farhold", "Lantern", "Quiet Reach",
                       "Copper Tern", "Wayfarer", "Old Faithful", "Brightwake", "Sable", "Halcyon", "Tinker's Pride"};
}

double stationClock(const LevelInfo& info) {
  if (!info.data.is_object()) return 0;
  auto it = info.data.find("stationClock");
  return it != info.data.end() && it->is_number() ? std::max(0.0, it->get<double>()) : 0.0;
}

vec3 trafficShipMiddle(const TrafficShip& t) {
  const mat4 R = glm::rotate(mat4(1), t.pose.yaw, vec3(0, 1, 0)) * glm::rotate(mat4(1), t.pose.pitch, vec3(1, 0, 0));
  return t.pose.origin + vec3(R * vec4(0, SHIP_DECK_Y + 2, 0, 0));
}

std::vector<TrafficShip> stationTraffic(const LevelInfo& info, const std::string& station, double ahead, const ShipAvoid* avoid) {
  std::vector<TrafficShip> out;
  const double now = stationClock(info) + ahead;
  const u32 st = (u32)(std::hash<std::string>()(station) & 0x7fffffff);
  std::vector<std::string> designs = shipAssemblyKeys();
  if (designs.empty()) designs = {"scout"};
  for (int pad = 0; pad < 4; pad++) {
    if (pad == STATION_BUILD_PAD) continue;   // (your ship's)
    const int slot = pad < STATION_BUILD_PAD ? pad : pad - 1;   // (the pads' rounds a third apart, so few meet in the tube)
    const double off = slot * TRAFFIC_ROUND / 3.0 + (hash32((i32)info.seed, (int)st, pad, 41) % 100) / 10.0;
    const double t = now + off;
    const i64 round = (i64)std::floor(t / TRAFFIC_ROUND);
    const double in = t - (double)round * TRAFFIC_ROUND;
    const u32 h = hash32((i32)info.seed, (int)st, pad * 7919 + (int)(round & 0x3fffffff), 43);
    const double sit = 55.0 + (h % 60);   // (sat on the pad a minute or two)
    TrafficShip s; s.pad = pad;
    s.design = designs[(h >> 8) % designs.size()];
    s.seed = (int)((h >> 12) % 6) + 1;
    s.name = NAMES[(h >> 16) % (sizeof(NAMES) / sizeof(NAMES[0]))];
    if (in < DOCK_ARRIVE_S) { s.phase = TrafficShip::ARRIVING; s.pose = dockPath((float)(in / DOCK_ARRIVE_S), pad); s.since = in; s.left = DOCK_ARRIVE_S - in; }
    else if (in < DOCK_ARRIVE_S + sit) { s.phase = TrafficShip::SAT; s.pose = dockPath(1.f, pad); s.since = in - DOCK_ARRIVE_S; s.left = DOCK_ARRIVE_S + sit - in; }
    else if (in < DOCK_ARRIVE_S + sit + DOCK_LEAVE_S) {
      s.phase = TrafficShip::LEAVING; s.since = in - DOCK_ARRIVE_S - sit; s.left = DOCK_ARRIVE_S + sit + DOCK_LEAVE_S - in;
      const float u = 1.f - (float)((in - DOCK_ARRIVE_S - sit) / DOCK_LEAVE_S) * 0.66f;
      s.pose = dockPath(u, pad, +1);
      s.pose.yaw = PI * smooth((u - 0.9f) / 0.1f);
    } else continue;   // (the pad stands empty)
    if (avoid && avoid->on && s.phase != TrafficShip::SAT) {   // (under way: round your ship, never into it: sim/traffic_avoid.h)
      const vec3 m = trafficShipMiddle(s);
      s.pose.origin += avoidShip(*avoid, m) - m;
    }
    out.push_back(s);
  }
  return out;
}

// ------------------------------------------------------------------ the traffic heard (audio/ship_sfx.cpp's names)
namespace {
struct TrafficSystem : LevelSystem {
  double clock = 0;
  std::map<std::pair<int, int>, int> last;   // (realm, pad) -> its phase last heard
  std::set<std::pair<int, int>> jumped;       // (realm, pad): heard jumping away
  const char* name() const override { return "station traffic"; }
  void tick(Level& lv, double dt) override {
    // the stations' clock runs with the world (a guest's between the host's, which it follows: net/server_sync.cpp)
    if (!lv.info.data.is_object()) lv.info.data = json::object();
    lv.info.data["stationClock"] = stationClock(lv.info) + dt;
    if (lv.isRemote() || !lv.fx) return;
    clock += dt;
    if (std::fmod(clock, 0.25) > dt) return;   // (four times a second)
    std::map<int, int> aboard;
    for (auto& e : lv.entities()) if (e && !e->removed && e->isPlayer() && isStationRealm(e->realm)) aboard[e->realm]++;
    const float base = (float)dimBase(DIM_OVERWORLD);
    const bool puff = std::fmod(clock, 1.0) < 0.25;
    for (auto& [realm, n] : aboard) {
      const std::string key = stationKeyOfRealm(realm);
      if (key.empty()) continue;
      std::set<int> seen;
      for (const TrafficShip& t : stationTraffic(lv.info, key)) {
        seen.insert(t.pad);
        const vec3 at = t.pose.origin + vec3(0, base + SHIP_DECK_Y, 0);
        auto it = last.find({realm, t.pad});
        const int was = it == last.end() ? -1 : it->second;
        // dropping out of its jump far out past the mouth (a flash there: render/station_layer.cpp), and jumping away
        if (was != TrafficShip::ARRIVING && t.phase == TrafficShip::ARRIVING && t.since < 0.6) lv.fx->sound("ship_jump_out", at, 260, 0.45f, 1.15f);
        if (t.phase == TrafficShip::LEAVING && t.left < 0.5 && !jumped.count({realm, t.pad})) { jumped.insert({realm, t.pad}); lv.fx->sound("ship_jump", at, 260, 0.4f, 1.2f); }
        if (t.phase != TrafficShip::LEAVING) jumped.erase({realm, t.pad});
        if (was == TrafficShip::ARRIVING && t.phase == TrafficShip::SAT) lv.fx->sound("ship_touchdown", at, 64, 0.9f, 1.f);
        if (was == TrafficShip::SAT && t.phase == TrafficShip::LEAVING) lv.fx->sound("ship_liftoff", at, 72, 0.9f, 1.f);
        // under its own power inside: its thrusters puffing as it steers (in through the tube and down; up and out)
        if (t.phase != TrafficShip::SAT && at.z > ST_MOUTH_Z - 30 && puff) lv.fx->sound("ship_thruster_puff", at, 48, 0.6f, 0.9f + 0.05f * (float)t.pad);
        last[{realm, t.pad}] = (int)t.phase;
      }
      for (int pad = 0; pad < 4; pad++) if (!seen.count(pad)) last.erase({realm, pad});
    }
  }
};
}  // namespace

void registerStationTraffic() {
  registerLevelSystem([](Level&) -> std::shared_ptr<LevelSystem> { return std::make_shared<TrafficSystem>(); });
}

} // namespace dq
