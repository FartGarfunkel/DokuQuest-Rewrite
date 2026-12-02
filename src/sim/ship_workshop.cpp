// sim/ship_workshop.cpp — see ship_workshop.h
#include "sim/ship_workshop.h"
#include "sim/ship.h"
#include "sim/ship_modules.h"
#include "sim/station_kind.h"
#include "sim/wallet.h"
#include "sim/content.h"
#include "sim/level.h"
#include "sim/player.h"
#include "gen/station_realm.h"
#include "gen/ship_realm.h"
#include "world/dims.h"

namespace dq {

namespace {
ShipBuilderOpen& builder() { static ShipBuilderOpen f; return f; }
std::string moduleName(const std::string& k) { const ShipModuleDef* d = shipModule(k); return d && !d->name.empty() ? d->name : k; }
}

bool stationBuildSite(const std::string& stationKey, ShipBuildSite& out) {
  const int realm = stationRealmOfKey(stationKey);
  if (realm < 0) return false;
  out.station = stationKey; out.realm = realm;
  out.padCentre = stationPadCentre(STATION_BUILD_PAD);
  out.padSize = ivec2(ST_PAD_W, ST_PAD_L);
  // its gear holds the deck three blocks over the pad (SHIPS_AND_STATIONS_NOTES 6.0), its bow toward the concourse
  out.shipOrigin = vec3((float)out.padCentre.x, (float)(STATION_DECK_Y + 3 - SHIP_DECK_Y), (float)out.padCentre.z);
  out.yaw = PI;
  return true;
}

std::string shipDockedStation(Level& lv) {
  if (shipInTransit(lv)) return std::string();
  const std::string k = shipOrbitKey(lv);
  return stationRealmOfKey(k) >= 0 ? k : std::string();
}

void setShipBuilderOpen(ShipBuilderOpen f) { builder() = std::move(f); }

bool stationOpenShipBuilder(Level& lv, Player& p) {
  const std::string here = stationKeyOfRealm(p.realm), docked = shipDockedStation(lv);
  auto say = [&](const std::string& t) { if (lv.fx) lv.fx->message(p.id, t); };
  if (here.empty()) return false;
  if (docked != here) { say(docked.empty() ? "Your ship isn't docked: bring it to this station's build pad to work on it" : "Your ship is docked at " + docked + ", not here"); return false; }
  ShipBuildSite site;
  if (!stationBuildSite(here, site)) return false;
  if (!builder()) { say("The workshop's builder is being fitted: soon your ship's modules are changed here, on the build pad"); return false; }
  return builder()(lv, p, site);
}

int blueprintPrice(const std::string& module) {
  const ShipModuleDef* d = shipModule(module);
  if (!d) return 0;
  if (d->params.is_object() && d->params.contains("price") && d->params["price"].is_number()) return std::max(1, d->params["price"].get<int>());
  // by its kind, then what it adds to the ship
  static const std::pair<const char*, int> BASE[] = {{"cockpit", 600}, {"hab", 500}, {"corridor", 250}, {"cargo", 450}, {"engine", 900}, {"wing", 350},
                                                     {"thrusters", 450}, {"legs", 200}, {"lift", 300}, {"scanner", 500}, {"shield", 650}, {"turret", 700}};
  int base = 400;
  for (auto& [k, v] : BASE) if (d->kind == k) base = v;
  float add = 0; for (auto& [k, v] : d->stats) add += std::fabs(v) * (k == "fuel" || k == "cargo" ? 6.f : 120.f);
  return base + (int)std::lround(add / 10.f) * 10;
}

std::vector<std::string> blueprintsKnown(const Player& p) {
  std::vector<std::string> out;
  if (p.data.is_object() && p.data.contains("blueprints") && p.data["blueprints"].is_array())
    for (const json& k : p.data["blueprints"]) if (k.is_string()) out.push_back(k.get<std::string>());
  return out;
}
bool blueprintKnown(const Player& p, const std::string& module) {
  for (const std::string& k : blueprintsKnown(p)) if (k == module) return true;
  // the ship you started with: its own modules
  ShipAssembly a;
  if (shipAssembly("scout", 0, a)) {
    for (auto& m : a.spine) if (m.def && m.def->key == module) return true;
    for (auto& m : a.mounts) if (m.def && m.def->key == module) return true;
  }
  return false;
}
std::vector<std::string> blueprintStock() { return shipModuleKeys(); }

bool buyBlueprint(Level& lv, Player& p, const std::string& module) {
  auto say = [&](const std::string& t, const char* tone = "") { if (lv.fx) lv.fx->message(p.id, t, tone); };
  const int price = blueprintPrice(module);
  if (!price) return false;
  if (!isStationRealm(p.realm)) return false;   // (sold at a station's stall)
  if (blueprintKnown(p, module)) { say("You have the " + moduleName(module) + " blueprint already"); return false; }
  if (!walletPay(lv, p, price, moduleName(module) + " blueprint")) { say("The " + moduleName(module) + " blueprint is " + coinText(price) + "; your account holds " + coinText(walletBalance(p))); return false; }
  if (!p.data.is_object()) p.data = json::object();
  json& B = p.data["blueprints"];
  if (!B.is_array()) B = json::array();
  B.push_back(module);
  say("Bought the " + moduleName(module) + " blueprint for " + coinText(price) + ": the workshop can build it now", "good");
  if (lv.fx) lv.fx->sound("page", p.pos, 8, 0.6f, 1.f);
  return true;
}
void buyBlueprintOrSend(Level& lv, Player& p, const std::string& module) {
  if (lv.isRemote()) contentAction(lv, p, "blueprint", json{{"module", module}});
  else buyBlueprint(lv, p, module);
}

} // namespace dq
