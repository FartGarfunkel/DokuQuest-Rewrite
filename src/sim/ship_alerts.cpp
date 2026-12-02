// sim/ship_alerts.cpp — see ship_alerts.h.
#include "sim/ship_alerts.h"
#include "sim/ship.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/suit.h"
#include "sim/rooms.h"
#include "gen/ship_realm.h"
#include "world/world.h"
#include "world/dims.h"
#include <algorithm>

namespace dq {

const char* shipAlertVoice(const std::string& k) {
  return k == "power" ? "ship_voice_power" : k == "drive" ? "ship_voice_drive" : k == "leak" ? "ship_voice_leak" : k == "fuel" ? "ship_voice_fuel"
       : k == "breach" ? "ship_voice_breach" : k == "air" ? "ship_voice_air" : k == "range" ? "ship_voice_range" : k == "emergency" ? "ship_voice_emergency" : "";
}

std::vector<ShipAlert> shipAlerts(Level& lv, const Player* p) {
  std::vector<ShipAlert> out;
  const json& rec = lv.info.data.is_object() && lv.info.data.contains("ship") && lv.info.data["ship"].is_object() ? lv.info.data["ship"] : json();
  const bool shipWorld = lv.info.rules.is_object() && lv.info.rules.value("shipStart", false);
  if (!rec.is_object() && !shipWorld) return out;
  const bool power = rec.is_object() && rec.value("power", false);
  // a fault in flight (sim/ship.cpp): the breaker's is the power failing — the lights out, the drive stalled
  const std::string f = shipFaultKind(lv);
  if (f == "breaker") out.push_back({"power", SHIP_CRITICAL, "POWER FAILURE"});
  else if (f == "coil") out.push_back({"drive", SHIP_WARNING, "DRIVE FAULT"});
  else if (f == "leak") out.push_back({"leak", SHIP_WARNING, "FUEL LEAK"});
  // waking on the reserve: the main breaker not yet thrown
  if (!power && f.empty()) out.push_back({"emergency", SHIP_CAUTION, "EMERGENCY POWER"});
  // low on fuel, once the ship can cruise at all (before that the empty tank is part of the wreck, not news)
  if (power && rec.is_object() && rec.value("level", 0) >= shipRepairNo("cargo")) {
    const int fuel = shipFuel(lv), cap = std::max(1, shipFuelCap(lv));
    if (fuel * 4 < cap) out.push_back({"fuel", SHIP_CAUTION, "FUEL LOW"});
  }
  if (p && !p->dead && p->realm == REALM_SHIP) {
    World& w = lv.world(REALM_SHIP);
    const ShipLayout& L = shipLayout(shipDesignOf(lv));
    const int b = dimBase(DIM_OVERWORLD);
    const ivec3 head(ifloor(p->pos.x), ifloor(p->pos.y + p->eye), ifloor(p->pos.z));
    const bool sealed = inSealedRoom(w, head);
    // a breach: no air in a room under the hull's own roof, away from the airlocks (an airlock open to space is no breach)
    if (!sealed && !p->creative()) {
      const bool inHull = head.x >= L.lo.x && head.x <= L.hi.x && head.z >= L.lo.z && head.z <= L.hi.z && head.y >= b + L.lo.y && head.y <= b + L.hi.y;
      const bool roofed = (w.getLight(head.x, head.y, head.z) >> 4) < 15;
      bool byLock = false;
      for (const ivec3& a : L.airlocks) byLock |= std::abs(a.x - head.x) <= 2 && std::abs(a.z - head.z) <= 2 && std::abs(a.y + b - head.y) <= 3;
      if (inHull && roofed && !byLock) out.push_back({"breach", SHIP_CRITICAL, "HULL BREACH"});
    }
    // adrift: past 30 blocks from the ship (its tractor beam takes you at 40, its teleporter at 64: sim/ship.cpp)
    const vec3 mid = vec3(L.lo + L.hi) * 0.5f + vec3(0.5f, (float)b, 0.5f);
    const float d = glm::distance(p->pos, mid);
    if (d > 30) { ShipAlert a{"range", SHIP_CAUTION, "DRIFTING FROM SHIP"}; a.urgency = std::clamp((d - 30) / 10.f, 0.f, 1.f); out.push_back(a); }
  }
  // the suit's air (any realm with none: its own chimes are the suit's)
  if (p && !p->dead && p->visorDown && p->suitTank >= 0) {
    const float mx = suitOf(*p).airMax;
    if (mx > 0 && p->suitTank < mx * 0.5f) { ShipAlert a{"air", p->suitTank < mx * 0.25f ? SHIP_WARNING : SHIP_CAUTION, "AIR LOW"}; a.tones = false; out.push_back(a); }
  }
  std::stable_sort(out.begin(), out.end(), [](const ShipAlert& a, const ShipAlert& b) { return a.level > b.level; });
  return out;
}

} // namespace dq
