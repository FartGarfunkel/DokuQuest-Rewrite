// sim/ship_alerts.cpp — see ship_alerts.h.
#include "sim/space_places.h"
#include "sim/space_traffic.h"
#include "sim/ship_damage.h"
#include "sim/ship_alerts.h"
#include "sim/ship.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/suit.h"
#include "sim/air_lines.h"
#include <cctype>
#include "sim/rooms.h"
#include "gen/ship_realm.h"
#include "world/world.h"
#include "world/dims.h"
#include <algorithm>

namespace dq {

const char* shipAlertVoice(const std::string& k) {
  return k == "power" ? "ship_voice_power" : k == "drive" ? "ship_voice_drive" : k == "leak" ? "ship_voice_leak" : k == "fuel" ? "ship_voice_fuel"
       : k == "breach" ? "ship_voice_breach" : k == "air" ? "ship_voice_air" : k == "range" ? "ship_voice_range" : k == "emergency" ? "ship_voice_emergency"
       : k == "pirates" ? "ship_voice_shields" : k == "shields" ? "ship_voice_shields" : k == "hull" ? "ship_voice_hull" : "";
}

std::vector<ShipAlert> shipAlerts(Level& lv, const Player* p) {
  std::vector<ShipAlert> out;
  const json& rec = lv.info.data.is_object() && lv.info.data.contains("ship") && lv.info.data["ship"].is_object() ? lv.info.data["ship"] : json();
  const bool shipWorld = lv.info.rules.is_object() && lv.info.rules.value("shipStart", false);
  if (!rec.is_object() && !shipWorld) return out;
  const bool power = rec.is_object() && rec.value("power", false);
  const std::string f = shipFaultKind(lv);   // (an old save's, about to be turned into a damaged part)
  if (shipWorld) { const PirateRaid R = pirateRaid(lv.info); if (R.on && !R.leaving) out.push_back({"pirates", SHIP_WARNING, R.t < 0 ? "HOLD SCANNED" : "PIRATES"}); }   // (sim/space_traffic.h: the warning, then them)
  if (shipWorld) {   // the shields and the hull (sim/ship_damage.h)
    const ShipHealth h = shipHealth(lv);
    if (h.hull < h.hullMax * 0.5f) out.push_back({"hull", SHIP_WARNING, "HULL " + std::to_string((int)std::lround(100 * h.hull / std::max(1.f, h.hullMax))) + "%"});
    else if (h.shield < h.shieldMax * 0.1f) out.push_back({"shields", SHIP_CAUTION, "SHIELDS DOWN"});
  }
  if (shipWorld) for (const std::string& k : shipDamagedTech(lv)) {   // a damaged part (sim/ship_damage.h): it stops only itself, repaired anywhere
    std::string n = shipTechName(k); for (char& c : n) c = (char)std::toupper((unsigned char)c);
    out.push_back({"tech_" + k, SHIP_WARNING, n + " DAMAGED"});
  }
  // waking on the reserve: the ship's mind not yet rebooted (it brings main power back)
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
    // (the ship's air is its hull's, every room aboard, not a sealed room's: the same test the suit reads, sim/suit.h placeAir;
    // the old room-seal test said HULL BREACH in a whole cockpit or cabin)
    const bool sealed = inSealedRoom(w, head) || placeAir(lv, *p) == PlaceAir::Breathable;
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
    float pull = 40, catchAt = 64; shipTetherRange(lv, pull, catchAt);   // (wider parked among rocks: sim/space_places.h)
    if (d > pull - 10) { ShipAlert a{"range", SHIP_CAUTION, "DRIFTING FROM SHIP"}; a.urgency = std::clamp((d - pull + 10) / 10.f, 0.f, 1.f); out.push_back(a); }
  }
  // the suit's air (any realm with none: its own chimes are the suit's; on the air line it's filling, no warning)
  if (p && !p->dead && p->visorDown && p->suitTank >= 0 && !(p->airFlags & AIR_LINE)) {
    const float mx = suitOf(*p).airMax;
    if (p->airFlags & (AIR_HELD | AIR_CHOKE)) { ShipAlert a{"air", SHIP_CRITICAL, p->airFlags & AIR_CHOKE ? "NO AIR" : "AIR OUT"}; a.tones = false; out.push_back(a); }
    else if (mx > 0 && p->suitTank < mx * 0.5f) { ShipAlert a{"air", p->suitTank < mx * 0.25f ? SHIP_WARNING : SHIP_CAUTION, "AIR LOW"}; a.tones = false; out.push_back(a); }
  }
  // the crew's air (each player's game tells the others: net/), for the helm and every crewmate's tablet: the worst of them
  {
    int worst = 0; std::string who; int n = 0;
    for (auto& e : lv.entities()) {
      const Player* q = e && !e->removed && e->isPlayer() ? static_cast<const Player*>(e.get()) : nullptr;
      if (!q || q == p || q->dead || (q->airFlags & AIR_LINE) || !(q->airFlags & AIR_VISOR)) continue;
      const int l = q->airFlags & (AIR_CHOKE | AIR_HELD) ? SHIP_CRITICAL : q->airFlags & AIR_LOW ? SHIP_WARNING : q->airFlags & AIR_HALF ? SHIP_CAUTION : 0;
      if (!l) continue;
      n++;
      if (l > worst) { worst = l; who = q->name; }
    }
    if (worst) {
      std::string up; for (char ch : who) up += (char)std::toupper((unsigned char)ch);
      ShipAlert a{"crewair", worst, n > 1 ? "CREW AIR LOW" : (worst == SHIP_CRITICAL ? "NO AIR: " : "AIR LOW: ") + up.substr(0, 14)};
      a.tones = false; out.push_back(a);
    }
  }
  std::stable_sort(out.begin(), out.end(), [](const ShipAlert& a, const ShipAlert& b) { return a.level > b.level; });
  return out;
}

} // namespace dq
