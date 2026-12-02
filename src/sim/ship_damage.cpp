// sim/ship_damage.cpp — see ship_damage.h
#include "sim/ship_damage.h"
#include "sim/ship.h"
#include "sim/ship_flight.h"
#include "sim/ship_modules.h"
#include "sim/space_places.h"
#include "sim/space_traffic.h"
#include "sim/traffic_avoid.h"
#include "sim/station_traffic.h"
#include "sim/station_kind.h"
#include "sim/system_model.h"
#include "sim/content.h"
#include "sim/player.h"
#include "sim/level.h"
#include "core/registry.h"
#include "core/tech_modules.h"
#include "gen/asteroids.h"
#include "gen/station_realm.h"
#include "gen/derelict_realm.h"
#include "gen/galaxy.h"
#include "common/fs.h"
#include "common/seeds.h"
#include <map>

namespace dq {

using glm::dvec3;

namespace {
const json& DMG() {
  static const json D = [] { auto j = readJson(dataDir() / "space" / "ship_damage.json"); return j ? *j : json::object(); }();
  return D;
}
const json& sub(const json& j, const char* k) { static const json none = json::object(); return j.is_object() && j.contains(k) && j[k].is_object() ? j[k] : none; }
double num(const json& j, const char* k, double d) { return j.is_object() && j.contains(k) && j[k].is_number() ? j[k].get<double>() : d; }
json& rec(Level& lv) { json& r = lv.info.data["ship"]; if (!r.is_object()) r = json::object(); return r; }
const json& techDef(const std::string& key) { return sub(sub(DMG(), "techs"), key.c_str()); }
const json& source(const std::string& key) { return sub(sub(DMG(), "sources"), key.c_str()); }
// an upgrade module's id ("pulse_b#04821") → the part it counts under ("pulse"), or ""
std::string moduleTech(const std::string& id) {
  const size_t h = id.find('#');
  const TechTemplate* t = techTemplate(h == std::string::npos ? id : id.substr(0, h));
  if (!t || t->target != "ship") return "";
  for (auto& [k, v] : sub(DMG(), "techs").items()) if (v.is_object() && v.value("family", std::string()) == t->family) return k;
  return "";
}
std::string moduleName(const std::string& id) {
  const size_t h = id.find('#');
  const TechTemplate* t = techTemplate(h == std::string::npos ? id : id.substr(0, h));
  return t ? t->name : id;
}
bool listed(const json& r, const std::string& key) {
  if (!r.contains("damaged") || !r["damaged"].is_array()) return false;
  for (const json& d : r["damaged"]) if (d.is_string() && d.get<std::string>() == key) return true;
  return false;
}
float shieldScale(Level& lv) {   // (the ship's shield points against the scout's: a bigger shield, more of it)
  static const float scout = [] { ShipAssembly A; return shipAssembly("scout", 0, A) ? shipShieldPoints(A) : 0.f; }();
  const float pts = shipStat(lv, "shield");
  return scout > 0 && pts > 0 ? std::clamp(pts / scout, 0.25f, 4.f) : 1.f;
}
void tellAboard(Level& lv, const std::string& m, const char* tone) {
  if (!lv.fx) return;
  for (auto& e : lv.entities()) if (e && !e->removed && e->isPlayer() && e->realm == REALM_SHIP) lv.fx->message(e->id, m, tone);
}
std::string plural(const std::string& name, int n) {
  if (n == 1) return name;
  if (!name.empty() && (name.back() == 's' || name.back() == 'h')) return name + "es";
  if (!name.empty() && name.back() == 'y') return name.substr(0, name.size() - 1) + "ies";
  return name + "s";
}
std::string lower(std::string s) { for (char& c : s) c = (char)std::tolower((unsigned char)c); return s; }
}  // namespace

ShipHealth shipHealth(Level& lv) {
  ShipHealth h;
  h.shieldMax = (float)num(sub(DMG(), "shield"), "max", 200) * shieldScale(lv);
  h.hullMax = (float)num(sub(DMG(), "hull"), "max", 200);
  const json& r = rec(lv);
  h.shield = shipTechDamaged(lv, "shield") ? 0.f : std::clamp(r.value("shield", h.shieldMax), 0.f, h.shieldMax);
  h.hull = std::clamp(r.value("hull", h.hullMax), 0.f, h.hullMax);
  return h;
}

// ---- the parts
const std::vector<std::string>& shipTechKeys() { static const std::vector<std::string> K = {"launcher", "pulse", "hyperdrive", "shield", "weapons"}; return K; }
std::string shipTechName(const std::string& key) {
  const json& t = techDef(key);
  if (t.contains("name")) return t.value("name", key);
  return moduleName(key);
}
bool shipTechFitted(Level& lv, const std::string& key) {
  if (key == "hyperdrive") return shipJumpRange(lv) > 0;
  if (key == "weapons") return shipStat(lv, "firepower") > 0;
  if (key == "launcher" || key == "pulse" || key == "shield") return true;
  const json& r = rec(lv);   // (an upgrade module: fitted at a bench)
  if (r.contains("tech") && r["tech"].is_array()) for (const json& t : r["tech"]) if (t.is_string() && t.get<std::string>() == key) return true;
  return false;
}
bool shipTechDamaged(Level& lv, const std::string& key) { return listed(rec(lv), key); }
std::vector<std::string> shipDamagedTech(Level& lv) {
  std::vector<std::string> out;
  const json& r = rec(lv);
  for (const std::string& k : shipTechKeys()) if (listed(r, k)) out.push_back(k);
  if (r.contains("damaged") && r["damaged"].is_array())
    for (const json& d : r["damaged"]) if (d.is_string() && std::find(out.begin(), out.end(), d.get<std::string>()) == out.end()) out.push_back(d.get<std::string>());
  return out;
}
void shipTechBreak(Level& lv, const std::string& key) {
  json& r = rec(lv);
  if (listed(r, key)) return;
  if (!r.contains("damaged") || !r["damaged"].is_array()) r["damaged"] = json::array();
  r["damaged"].push_back(key);
}
std::map<std::string, int> shipTechRepairBill(const std::string& key) {
  std::map<std::string, int> out;
  const std::string part = techDef(key).contains("repair") ? key : moduleTech(key);
  const json& bill = sub(techDef(part), "repair");
  for (auto& [k, v] : bill.items()) if (v.is_number_integer() && reg().item(k)) out[k] = v.get<int>();
  return out;
}
std::string shipTechBillText(const std::string& key) {
  std::string s;
  for (auto& [k, n] : shipTechRepairBill(key)) {
    const ItemDef* d = reg().item(k);
    s += (s.empty() ? "" : ", ") + std::to_string(n) + " " + lower(plural(d ? d->name : k, n));
  }
  return s.empty() ? std::string("nothing") : s;
}
bool shipTechRepair(Level& lv, Player& p, const std::string& key, std::string* why) {
  if (lv.isRemote()) return false;
  if (!shipTechDamaged(lv, key)) { if (why) *why = "The " + shipTechName(key) + " isn't damaged"; return false; }
  const std::map<std::string, int> bill = shipTechRepairBill(key);
  if (!p.creative()) {
    std::string lack;
    for (auto& [k, n] : bill) {
      const int have = countItem(p, k);
      if (have < n) { const ItemDef* d = reg().item(k); lack += (lack.empty() ? "" : ", ") + std::to_string(n - have) + " more " + lower(plural(d ? d->name : k, n - have)); }
    }
    if (!lack.empty()) { if (why) *why = "To repair the " + shipTechName(key) + ": " + shipTechBillText(key) + " (" + lack + ")"; return false; }
    for (auto& [k, n] : bill) {   // (from anywhere in the bag, the off hand last)
      int left = n;
      for (ItemStack& s : p.inv) if (left > 0 && !s.empty() && s.id == k) { const int take = std::min(left, s.n); s.n -= take; left -= take; if (s.n <= 0) s.clear(); }
      for (ItemStack& s : p.offhand) if (left > 0 && !s.empty() && s.id == k) { const int take = std::min(left, s.n); s.n -= take; left -= take; if (s.n <= 0) s.clear(); }
    }
  }
  json& r = rec(lv);
  json keep = json::array();
  for (const json& d : r["damaged"]) if (!(d.is_string() && d.get<std::string>() == key)) keep.push_back(d);
  if (keep.empty()) r.erase("damaged"); else r["damaged"] = keep;
  if (key == "shield") r["shieldHit"] = stationClock(lv.info) - num(sub(DMG(), "shield"), "wait", 60);   // (back up and filling at once)
  tellAboard(lv, p.name + " repairs the " + shipTechName(key) + ": it answers again.", "good");
  if (p.realm != REALM_SHIP && lv.fx) lv.fx->message(p.id, "The " + shipTechName(key) + " is repaired", "good");
  if (lv.fx) { FxRealmScope fr(lv, REALM_SHIP); lv.fx->sound("ship_repair_done", shipRealmMiddle(lv), 32); }
  return true;
}
void shipTechRepairOrSend(Level& lv, Player& p, const std::string& key) {
  if (lv.isRemote()) { contentAction(lv, p, "techFix", json{{"key", key}}); return; }
  std::string why;
  if (!shipTechRepair(lv, p, key, &why) && lv.fx && !why.empty()) lv.fx->message(p.id, why);
}

// ---- a hit
float shipSourceDamage(const std::string& s) { return (float)num(source(s), "damage", 10); }
float shipGunDamage() { return (float)num(DMG(), "gunDamage", 320); }
float shipBumpDamageMax() {
  float m = 0;
  for (const char* k : {"bump", "bumpHard", "rockSmall", "rockMedium", "rockLarge"}) m = std::max(m, shipSourceDamage(k));
  return m;
}

ShipHit shipDamage(Level& lv, const std::string& srcKey, float damage, u64 roll) {
  ShipHit out;
  const json& S = source(srcKey);
  if (damage < 0) damage = (float)num(S, "damage", 10);
  if (damage <= 0 || lv.isRemote()) return out;
  ShipHealth h = shipHealth(lv);
  const bool shielded = h.shield > 0;
  const float level = h.shieldMax > 0 ? h.shield / h.shieldMax : 0.f;
  out.toShield = std::min(h.shield, damage);
  out.toHull = damage - out.toShield;
  h.shield -= out.toShield;
  h.hull = std::max(0.f, h.hull - out.toHull);
  json& r = rec(lv);
  if (!shipTechDamaged(lv, "shield")) r["shield"] = std::round(h.shield * 10) / 10;
  r["hull"] = std::round(h.hull * 10) / 10;
  r["shieldHit"] = stationClock(lv.info);
  // the part: the row's chance x the difficulty's x the shields' factor (0.01 at full .. 0.75 empty, at most 0.5 while
  // they hold), then one of the parts its row lists that the ship has and isn't already broken
  const json& C = sub(DMG(), "chance");
  const double lo = num(C, "shieldFull", 0.01), hi = num(C, "shieldEmpty", 0.75), cap = num(C, "shieldedMax", 0.5);
  const double factor = shielded ? std::min(cap, lo + (hi - lo) * (1.0 - level)) : hi;
  const double chance = num(S, "chance", 0) * num(DMG(), "difficulty", 0.33) * factor;
  if (seeds::unit(seeds::child(roll, 1, Purpose::Ship)) >= chance) return out;
  std::vector<std::string> core, mods;
  if (S.contains("techs") && S["techs"].is_array()) for (const json& t : S["techs"]) {
    if (!t.is_string()) continue;
    const std::string k = t.get<std::string>();
    if (shipTechFitted(lv, k) && !shipTechDamaged(lv, k)) core.push_back(k);
    if (r.contains("tech") && r["tech"].is_array())
      for (const json& m : r["tech"]) if (m.is_string() && moduleTech(m.get<std::string>()) == k && !shipTechDamaged(lv, m.get<std::string>())) mods.push_back(m.get<std::string>());
  }
  if (core.empty() && mods.empty()) return out;
  const double pick = seeds::unit(seeds::child(roll, 2, Purpose::Ship)), which = seeds::unit(seeds::child(roll, 3, Purpose::Ship));
  const bool primary = mods.empty() || (!core.empty() && pick < num(C, "primary", 0.1));   // (a core part one time in ten when an upgrade could go)
  const std::vector<std::string>& from = primary ? core : mods;
  out.broke = from[std::min(from.size() - 1, (size_t)(which * from.size()))];
  shipTechBreak(lv, out.broke);
  const std::string k = primary ? out.broke : moduleTech(out.broke);
  const char* stops = k == "pulse" ? "no pulse drive and no charted hops but the crawl home" : k == "hyperdrive" ? "no jumps" : k == "shield" ? "no shields"
                    : k == "launcher" ? "no take-off from the ground" : k == "weapons" ? "the cannon won't fire" : "its upgrade's gone";
  tellAboard(lv, "The " + shipTechName(out.broke) + " is damaged: " + (primary ? std::string(stops) : std::string("its upgrade's lost")) +
                 " till it's repaired. Repair it anywhere (the ship's status screen, the drive's panel): " + shipTechBillText(out.broke) + ".", "warn");
  if (lv.fx) { FxRealmScope fr(lv, REALM_SHIP); lv.fx->sound("ship_sparks", shipRealmMiddle(lv), 24); lv.fx->particles("crit", shipRealmMiddle(lv), 12); }
  return out;
}

bool shipFaultMigrate(Level& lv) {
  json& r = rec(lv);
  bool had = false;
  if (r.contains("travel") && r["travel"].is_object()) { json& T = r["travel"]; if (T.contains("faultAt") || T.contains("faultT")) { T.erase("faultAt"); T.erase("faultT"); had = true; } }
  if (!r.contains("fault")) return had;
  const std::string kind = r["fault"].is_object() ? r["fault"].value("kind", std::string()) : std::string();
  r.erase("fault");
  if (kind == "breaker") shipTechBreak(lv, "shield");
  else if (kind == "coil") shipTechBreak(lv, "pulse");
  if (kind == "breaker") shipLampsRestore(lv);   // (its emergency lights off again, the lamps up)
  return true;
}

namespace {
// the derelict's masses in its own frame (assets/derelict_hull.cpp): the main hull, the fore section and prow, the tower
struct Box { vec3 lo, hi; };
const Box DERELICT_BOXES[] = {{vec3(-92, 106, -10), vec3(250, 166, 114)}, {vec3(-302, 108, -4), vec3(-92, 162, 108)}, {vec3(-372, 112, 10), vec3(-302, 158, 94)},
                              {vec3(112, 166, 20), vec3(168, 200, 84)}};
struct Hit { bool on = false; dvec3 n{0}; double depth = 0; float damp = 0.9f; std::string what, source; };
std::map<const void*, double> g_lastBump;   // (the level's last knock: one a collision, the reference's deflect time)
}  // namespace

BumpResult shipBumpSpace(Level& lv, ShipPose& pose, double dt) {
  BumpResult out;
  if (lv.isRemote() || pose.mode != FlyMode::Space || pose.phase == FlyPhase::Docking || pose.phase == FlyPhase::Undocking) return out;
  const json& CO = sub(DMG(), "collision");
  const double shipR = num(CO, "shipRadius", 7);
  const float shipDamp = (float)num(CO, "damping", 0.9), rockDamp = (float)num(CO, "rockDamp", 0.6);
  double rs0 = 6, rs1 = 14;
  if (DMG().contains("rockSize") && DMG()["rockSize"].is_array() && DMG()["rockSize"].size() == 2) { rs0 = DMG()["rockSize"][0].get<double>(); rs1 = DMG()["rockSize"][1].get<double>(); }
  Hit best;
  auto consider = [&](dvec3 centre, double r, float damp, const std::string& what, const std::string& src) {
    const dvec3 d = pose.p - centre;
    const double len = glm::length(d), depth = r + shipR - len;
    if (depth <= 0 || depth <= best.depth) return;
    best.on = true; best.depth = depth; best.damp = damp; best.what = what; best.source = src;
    best.n = len > 1e-6 ? d / len : dvec3(0, 1, 0);
  };
  const std::string sys = galaxySystemKeyOf(pose.body).empty() ? std::string("home") : galaxySystemKeyOf(pose.body);
  // its fields' rocks (the same land frame)
  for (const SpacePlace& P : systemSpacePlaces(sys, (i32)lv.info.seed)) {
    if (P.body != pose.body) continue;
    if (P.kind == 'f') {
      if (glm::length(pose.p - P.field.centre) > num(sub(spacePlacesData(), "asteroids"), "fieldRadius", 12000) + 200) continue;
      const std::vector<Rock>& R = spaceFieldRocks(P);
      for (size_t i = 0; i < R.size(); i++) {
        const dvec3 c = P.field.centre + dvec3(R[i].at);
        if (std::fabs(c.x - pose.p.x) > R[i].r + shipR + 1 || std::fabs(c.z - pose.p.z) > R[i].r + shipR + 1) continue;
        if (rockMined(lv.info, P.key, (int)i)) continue;
        consider(c, R[i].r * 0.88, rockDamp, "a rock", R[i].r < rs0 ? "rockSmall" : R[i].r < rs1 ? "rockMedium" : "rockLarge");
      }
    } else {   // a derelict's hull: its boxes, turned half round about the park spot (as it's drawn)
      const dvec3 park(0, DERELICT_DECK_Y + 6, 52 - 62 - 260);   // (where a ship alongside sits: assets/derelict_hull.cpp derelictParkSpot)
      const dvec3 local = park + dvec3(-(pose.p.x - P.at.x), pose.p.y - P.at.y, -(pose.p.z - P.at.z));   // (the half turn about y)
      for (const Box& b : DERELICT_BOXES) {
        const dvec3 lo = dvec3(b.lo) - shipR, hi = dvec3(b.hi) + shipR;
        if (local.x < lo.x || local.y < lo.y || local.z < lo.z || local.x > hi.x || local.y > hi.y || local.z > hi.z) continue;
        const double pen[6] = {local.x - lo.x, hi.x - local.x, local.y - lo.y, hi.y - local.y, local.z - lo.z, hi.z - local.z};
        int k = 0; for (int i = 1; i < 6; i++) if (pen[i] < pen[k]) k = i;
        dvec3 nl(0); nl[k / 2] = k % 2 ? 1.0 : -1.0;
        const dvec3 n(-nl.x, nl.y, -nl.z);   // (back to the land's axes)
        if (pen[k] > best.depth) { best.on = true; best.depth = pen[k]; best.n = n; best.damp = shipDamp; best.what = "the derelict's hull"; best.source = "bumpHard"; }
      }
    }
  }
  // the ships going about (they swerve clear of yours: a bump only when you outrun their swerve)
  {
    ShipAvoid me;
    shipAvoidAtPlace(lv, pose.body, me);
    const dvec3 spot = pose.p - dvec3(me.at);
    for (const SpaceShip& s : spaceTraffic(lv.info, pose.body, 0, me.on ? &me : nullptr)) consider(spot + dvec3(s.pos), num(CO, "aiRadius", 9), shipDamp, "a passing ship", "bump");
  }
  // a station's hull (its own frame; flown close, not coming in through its mouth)
  for (const std::string& key : stationsOfSystem(sys)) {
    const StationKind* k = stationKind(key, (i32)lv.info.seed);
    ShipAvoid me;
    if (!k || !shipAvoidInStation(lv, key, me)) continue;
    const vec3 c = stationBodyCentre();
    const float r = (float)(stationRadiusUnits(*k) / STATION_UNITS_PER_BLOCK) * 0.8f;
    const vec3 d = me.at - c;
    const float len = glm::length(d);
    if (len >= r) continue;
    if (me.at.z < (float)ST_MOUTH_Z && std::fabs(me.at.x) < ST_TUBE_HX && std::fabs(me.at.y - STATION_DECK_Y - 12) < ST_TUBE_H * 0.5f) continue;   // (in line with its mouth: the way in)
    glm::dvec3 sc; glm::dmat3 M; double sr = 0; glm::dvec3 at; glm::dmat3 frame;
    if (!placeSkyFrame(lv.info, pose.body, sc, M, sr) || !stationPosition(*k, lv.info, at, &frame)) continue;
    const dvec3 nl = glm::normalize(M * (frame * dvec3(len > 1e-3f ? d / len : vec3(0, 1, 0))));
    const double depth = (r - len) * STATION_UNITS_PER_BLOCK * SPACE_BLOCKS_PER_UNIT + shipR * 0.2;
    if (depth > best.depth) { best.on = true; best.depth = depth; best.n = nl; best.damp = shipDamp; best.what = "the station's hull"; best.source = "bumpHard"; }
  }
  if (!best.on) return out;
  // the reference's response: out of it, thrown back along the way it came, its speed damped; one knock a collision
  pose.p += best.n * (best.depth + 0.5);
  const dvec3 fwd = pose.q * dvec3(0, 0, -1);
  const double speed = pose.speed;
  if (glm::dot(fwd, best.n) < 0) pose.speed = (float)(-std::fabs(speed) * 0.5 * best.damp);   // (nose into it: thrown back)
  else pose.speed = (float)(speed * best.damp);
  pose.v = vec3(fwd * (double)pose.speed);
  pose.pulseSpeed = 0;
  if (pose.phase == FlyPhase::Pulse || pose.phase == FlyPhase::PulseExit || pose.phase == FlyPhase::PulseCharge) { pose.phase = FlyPhase::Space; pose.t = 0; }
  out.hit = true; out.what = best.what; out.source = best.source;
  const double now = stationClock(lv.info);
  double& last = g_lastBump[&lv];
  if (now - last >= num(CO, "deflectTime", 0.15) + dt * 0.5 || last == 0) {
    last = now;
    const u64 roll = seeds::mix64((u64)(now * 1000.0) ^ (u64)(u32)lv.info.seed ^ 0xB0A7ull);
    const ShipHit H = shipDamage(lv, best.source, -1.f, roll);
    out.damage = H.toShield + H.toHull; out.broke = H.broke;
    if (lv.fx) { FxRealmScope fr(lv, REALM_SHIP); lv.fx->sound(shipHealth(lv).shield > 0 ? "ship_shield_hit" : "ship_hull_hit", shipRealmMiddle(lv), 48, 0.6f, 1.f); }
  }
  return out;
}

namespace {
struct DamageSystem : LevelSystem {
  const char* name() const override { return "ship damage"; }
  double look = 0;
  void tick(Level& lv, double dt) override {
    if (lv.isRemote() || !lv.info.data.is_object() || !lv.info.data.contains("ship")) return;
    json& r = lv.info.data["ship"];
    if (!r.is_object()) return;
    if ((look -= dt) <= 0) { look = 0.5; shipFaultMigrate(lv); }   // (an old save's whole-ship fault: the part it was)
    if (!r.contains("shield") && !r.contains("hull")) return;
    const ShipHealth h = shipHealth(lv);
    const double now = stationClock(lv.info);
    // the shields come back a minute after the last hit, six a second (not while the shield itself is broken)
    if (!shipTechDamaged(lv, "shield") && h.shield < h.shieldMax && now - r.value("shieldHit", -1e9) >= num(sub(DMG(), "shield"), "wait", 60))
      r["shield"] = std::min(h.shieldMax, h.shield + (float)(num(sub(DMG(), "shield"), "rate", 6) * dt));
    // the hull mended while docked at a station (its yard's crews)
    std::string st; DockPose pose;
    if (h.hull < h.hullMax && !shipInTransit(lv) && shipStationPose(lv.info, st, pose) && (st == shipOrbitKey(lv)))
      r["hull"] = std::min(h.hullMax, h.hull + (float)(num(sub(DMG(), "hull"), "dockRate", 5) * dt));
    const ShipHealth n = shipHealth(lv);
    if ((n.shield >= n.shieldMax || shipTechDamaged(lv, "shield")) && n.hull >= n.hullMax) { r.erase("shield"); r.erase("hull"); r.erase("shieldHit"); }
  }
};
}  // namespace

void registerShipDamage() {
  registerLevelSystem([](Level&) -> std::shared_ptr<LevelSystem> { return std::make_shared<DamageSystem>(); });
}

} // namespace dq
