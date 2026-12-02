// sim/station_traffic.cpp — see station_traffic.h
#include "sim/station_traffic.h"
#include "sim/ship_modules.h"
#include "sim/level.h"
#include "gen/station_realm.h"
#include "common/noise.h"

namespace dq {

namespace {
float smooth(float t) { t = std::clamp(t, 0.f, 1.f); return t * t * (3 - 2 * t); }
const char* NAMES[] = {"Long Haul", "Kestrel", "Mira's Luck", "Dustrunner", "Second Wind", "Iron Gull", "Farhold", "Lantern", "Quiet Reach",
                       "Copper Tern", "Wayfarer", "Old Faithful", "Brightwake", "Sable", "Halcyon", "Tinker's Pride"};
}

std::vector<TrafficShip> stationTraffic(const LevelInfo& info, const std::string& station, double ahead) {
  std::vector<TrafficShip> out;
  const double now = (double)info.day * DAY_LEN + std::max(0.0, info.time) + ahead;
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
    if (in < DOCK_ARRIVE_S) { s.phase = TrafficShip::ARRIVING; s.pose = dockPath((float)(in / DOCK_ARRIVE_S), pad); }
    else if (in < DOCK_ARRIVE_S + sit) { s.phase = TrafficShip::SAT; s.pose = dockPath(1.f, pad); }
    else if (in < DOCK_ARRIVE_S + sit + DOCK_LEAVE_S) {
      s.phase = TrafficShip::LEAVING;
      const float u = 1.f - (float)((in - DOCK_ARRIVE_S - sit) / DOCK_LEAVE_S) * 0.66f;
      s.pose = dockPath(u, pad, +1);
      s.pose.yaw = PI * smooth((u - 0.9f) / 0.1f);
    } else continue;   // (the pad stands empty)
    out.push_back(s);
  }
  return out;
}

} // namespace dq
