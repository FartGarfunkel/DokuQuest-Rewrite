// sim/space_traffic.cpp — see space_traffic.h
#include "sim/ship_fly.h"
#include "sim/space_traffic.h"
#include "sim/traffic_avoid.h"
#include "sim/ship_damage.h"
#include "common/fs.h"
#include "core/tech_modules.h"
#include "sim/space_places.h"
#include "sim/station_traffic.h"
#include "sim/station_kind.h"
#include "sim/ship_modules.h"
#include "sim/starships.h"
#include "sim/ship_salvage.h"
#include "sim/ship_hold.h"
#include "core/itemstack.h"
#include "sim/ship.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/content.h"
#include "gen/asteroids.h"
#include "gen/galaxy.h"
#include "gen/space_bodies.h"
#include "common/noise.h"
#include "common/seeds.h"
#include "core/registry.h"
#include "world/dims.h"
#include <map>

namespace dq {

namespace {
const json& sub(const json& j, const char* k) { static const json none; return j.is_object() && j.contains(k) ? j[k] : none; }
double num(const json& j, const char* k, double d);
const json& TR() { return sub(spacePlacesData(), "traffic"); }
const json& PR() { return sub(spacePlacesData(), "pirates"); }
// the ships' own numbers, the reference's (data/space/ai_ships.json, tools/port/ai_ships.py)
const json& AI() {
  static const json D = [] { auto j = readJson(dataDir() / "space" / "ai_ships.json"); return j ? *j : json::object(); }();
  return D;
}
// a raider: the reference's pirate (its hull, its strong shield: back in full 8 s after 10 s unhit, and no hull hurt while
// it holds), measured in the base ship cannon's shots; your multitool's bolt counts as that cannon's shot at the base
// multitool's damage (sim/ship_damage.h shipGunDamage)
struct RaiderNums { double hull = 5200, shield = 10000, recharge = 8, delay = 10; bool blocks = true; double gun = 14 * 1.5; };
const RaiderNums& raider() {
  static const RaiderNums R = [] {
    RaiderNums r;
    const json& c = sub(sub(AI(), "combat"), "pirate");
    r.hull = num(c, "health", r.hull);
    const json& s = sub(sub(AI(), "shields"), c.value("shield", std::string("STRONG")).c_str());
    r.shield = num(s, "health", r.shield); r.recharge = num(s, "recharge", r.recharge); r.delay = num(s, "delay", r.delay);
    r.blocks = s.is_object() ? s.value("blocksHull", true) : true;
    r.gun = num(sub(sub(AI(), "guns"), c.value("gun", std::string("AISHIPGUN")).c_str()), "damage", 14) * num(sub(AI(), "pirates"), "extraDamage", 1.5);
    return r;
  }();
  return R;
}
float boltToShip(float bolt) {   // (a bolt of yours in the ship cannon's damage)
  static const float base = [] { const float b = multitoolStats(multitoolSpec(ItemStack("multitool", 1))).boltDmg; return b > 0 ? b : 4.f; }();
  return bolt / base * shipGunDamage();
}
double num(const json& j, const char* k, double d) { return j.is_object() && j.contains(k) && j[k].is_number() ? j[k].get<double>() : d; }
double lerp2(const json& r, double u, double a, double b) { return r.is_array() && r.size() >= 2 ? r[0].get<double>() + (r[1].get<double>() - r[0].get<double>()) * u : a + (b - a) * u; }
double u01(u32 h) { return (h & 0xFFFFFF) / 16777216.0; }
const char* NAMES[] = {"Long Haul", "Kestrel", "Mira's Luck", "Dustrunner", "Second Wind", "Iron Gull", "Farhold", "Lantern", "Quiet Reach", "Copper Tern",
                       "Wayfarer", "Old Faithful", "Brightwake", "Sable", "Halcyon", "Tinker's Pride", "Grey Heron", "Moth", "Starling", "Patience"};
const char* PIRATE_NAMES[] = {"Red Hand", "Gutter Knife", "Black Tooth", "Ashen Wolf", "Cutpurse", "Rust Jaw", "Sly Runner", "Grin"};
std::string systemOf(const std::string& place) { const std::string s = galaxySystemKeyOf(place); return s.empty() ? std::string("home") : s; }
bool isStation(const std::string& place) { return place == "waystation" || systemOfStation(place) != nullptr; }
// a unit way from a hash, the up and down squeezed (traffic keeps near the system's plane)
vec3 wayOf(u32 h1, u32 h2, float flat = 0.35f) {
  const float a = (float)(u01(h1) * 6.2831853), y = (float)(u01(h2) * 2 - 1) * flat;
  return glm::normalize(vec3(std::cos(a), y, std::sin(a)));
}
}  // namespace

int systemConflict(const LevelInfo& info, const std::string& sys) {
  for (const std::string& k : stationsOfSystem(sys)) if (const StationKind* s = stationKind(k, (i32)info.seed)) return std::clamp(s->conflict, 0, 3);
  const StarSystem* st = starSystem(sys);
  if (st && st->pirates) return 3;
  return 1 + (int)(hash32((i32)info.seed, (i32)seeds::hashStr(sys), 3, 0xC0F1) % 2);   // (no station: uneasy or unsafe)
}
int systemEconomy(const LevelInfo& info, const std::string& sys) {
  for (const std::string& k : stationsOfSystem(sys)) if (const StationKind* s = stationKind(k, (i32)info.seed)) return s->economy;
  return (int)(hash32((i32)info.seed, (i32)seeds::hashStr(sys), 5, 0xEC0) % EC_COUNT);
}

bool spaceShipAssembly(const std::string& cls, int look, ShipAssembly& out) {
  // the class's starship family (sim/starships.h: its part tree of our ship parts), a look a seed of it
  if (starshipAssembly(cls, seeds::child(seeds::hashStr(cls), (u64)look, Purpose::Ship), out)) { out.design = "ai_" + cls + "_" + std::to_string(look); return true; }
  const json& L = sub(sub(TR(), "looks"), cls.c_str());
  auto pick = [&](const char* k, int i) -> std::string {
    const json& a = sub(L, k);
    if (!a.is_array() || a.empty()) return "";
    const json& v = a[(size_t)(i % (int)a.size())];
    return v.is_string() ? v.get<std::string>() : std::string();
  };
  out = ShipAssembly(); out.design = "ai_" + cls + "_" + std::to_string(look);
  std::vector<std::string> spine;
  spine.push_back(pick("cockpits", look));
  const json& R = sub(L, "rooms");
  if (R.is_array() && !R.empty()) for (const json& m : R[(size_t)(look % (int)R.size())]) spine.push_back(m.get<std::string>());
  if (spine.size() < 2) spine.push_back("hab_core_1x1");   // (a cockpit needs a room behind it before the engines)
  spine.push_back("engine_room");
  int len = 0; for (const std::string& k : spine) if (const ShipModuleDef* d = shipModule(k)) len += d->length;
  int z = -len / 2;
  for (const std::string& k : spine) {
    PlacedModule m;
    if (!shipPlace(k, 0, m, z)) return false;
    z += m.def->length;
    out.spine.push_back(m);
  }
  const int eng = (int)out.spine.size() - 1, hab = eng - 1;
  const std::string side = pick("side", look / 2 + look), aft = pick("aft", look);
  for (const char* face : {"port", "starboard"}) { PlacedModule m; if (!side.empty() && shipPlace(side, look % 2, m, 0, hab, face)) out.mounts.push_back(m); }
  { PlacedModule m; if (!aft.empty() && shipPlace(aft, 0, m, 0, eng, "aft")) out.mounts.push_back(m); }
  { PlacedModule m; if (cls != "fighter" && shipPlace("cowl_raked", 0, m, 0, eng, "top")) out.mounts.push_back(m); }
  return shipAssemblyProblem(out).empty();
}

std::vector<SpaceShip> spaceTraffic(const LevelInfo& info, const std::string& place, double ahead, const ShipAvoid* avoid) {
  std::vector<SpaceShip> out;
  if (place.empty() || isStation(place)) return out;
  const json& T = TR();
  const std::string sys = systemOf(place);
  const int conflict = systemConflict(info, sys);
  const json& slotsAt = sub(T, "slotsAt");
  const int most = (int)num(T, "most", 15);
  const int slots = std::min(most, slotsAt.is_array() && (int)slotsAt.size() > conflict ? slotsAt[(size_t)conflict].get<int>() : 9);
  const json& W = sub(T, "weights");
  const json& row = W.is_array() && !W.empty() ? W[(size_t)(systemEconomy(info, sys) % (int)W.size())] : json::object();
  const json& classes = sub(T, "classes");
  std::vector<std::string> cls; std::vector<double> wt;
  for (const json& c : classes) { cls.push_back(c.get<std::string>()); wt.push_back(row.value(c.get<std::string>(), 0.0)); }
  double wsum = 0; for (double w : wt) wsum += w;
  if (cls.empty() || wsum <= 0) return out;
  const StarSystem* st = starSystem(sys);
  const bool pirateSys = conflict >= 3 || (st && st->pirates);
  const double pirateOdds = pirateSys ? num(T, "pirateClassPirateSystem", 0.85) : num(T, "pirateClass", 0.1);
  const double now = stationClock(info) + ahead;
  const i32 ph = (i32)(seeds::hashStr(place) & 0x7fffffff), sd = (i32)info.seed;
  const double warpIn = num(T, "warpIn", 0.5) + num(T, "fadeIn", 2.0);
  for (int slot = 0; slot < slots; slot++) {
    const double period = lerp2(sub(T, "roundSeconds"), u01(hash32(sd, ph, slot, 0x7A1)), 70, 160);
    const double t = now + period * u01(hash32(sd, ph, slot, 0x7A2));
    const i64 round = (i64)std::floor(t / period);
    const double in = t - (double)round * period;
    const u32 h = hash32(sd, ph, slot * 7919 + (int)(round & 0x3fffffff), 0x7A3);
    const double gap = std::min(period * 0.4, lerp2(sub(T, "gapSeconds"), u01(h >> 3), 10, 60));
    if (in < gap) continue;
    const double fly = period - gap, at = in - gap;
    SpaceShip s; s.slot = slot;
    // its class by the economy's weights; a pirate's colours now and then
    double r = u01(hash32(sd, ph, (int)h, 0x7A4)) * wsum; size_t ci = 0;
    for (; ci + 1 < cls.size(); ci++) { if (r < wt[ci]) break; r -= wt[ci]; }
    s.cls = cls[ci]; s.look = (int)(h >> 26) % 16;
    s.pirate = u01(hash32(sd, ph, (int)h, 0x7A5)) < pirateOdds;
    s.name = s.pirate ? PIRATE_NAMES[(h >> 11) % (sizeof(PIRATE_NAMES) / sizeof(PIRATE_NAMES[0]))] : NAMES[(h >> 11) % (sizeof(NAMES) / sizeof(NAMES[0]))];
    s.speed = (float)lerp2(sub(sub(T, "speeds"), s.cls.c_str()), u01(h >> 5), 80, 200);
    // its way: out of its jump a few thousand blocks off, past near you, on till it jumps away
    const vec3 from = wayOf(hash32(sd, (int)h, 1, 0x7A6), hash32(sd, (int)h, 2, 0x7A6)) * (float)lerp2(sub(T, "spawnFrom"), u01(h >> 7), 2500, 9000);
    const vec3 near = wayOf(hash32(sd, (int)h, 3, 0x7A6), hash32(sd, (int)h, 4, 0x7A6), 0.6f) * (float)(120 + 900 * u01(hash32(sd, (int)h, 5, 0x7A6)));
    s.fwd = glm::normalize(near - from);
    s.pos = from + s.fwd * s.speed * (float)at;
    s.phase = at < warpIn ? SpaceShip::WARP_IN : fly - at < 1.0 ? SpaceShip::WARP_OUT : SpaceShip::CRUISE;
    s.since = s.phase == SpaceShip::WARP_IN ? at : at - warpIn;
    s.left = fly - at;
    if (avoid && avoid->on) s.pos = avoidShip(*avoid, s.pos);   // (round your ship, never into it: sim/traffic_avoid.h)
    out.push_back(s);
  }
  return out;
}

// ---------------------------------------------------------------- pirates
namespace {
json& raidRec(Level& lv) { json& sp = lv.info.data["spaceplaces"]; if (!sp.is_object()) sp = json::object(); json& r = sp["pirates"]; if (!r.is_object()) r = json::object(); return r; }
const json& raidRecC(const LevelInfo& info) { return sub(sub(info.data, "spaceplaces"), "pirates"); }
// the hold: how many stacks are in it, and a share of its biggest stack taken ("" nothing)
int shipHoldStacks(Level& lv) { int n = 0; const json& H = shipHoldItems(lv); if (H.is_array()) for (const json& x : H) n += !x.is_null(); return n; }
std::string shipHoldTakeShare(Level& lv, float share) {
  json& H = shipHoldItems(lv);
  if (!H.is_array()) return "";
  int best = -1, bn = 0;
  for (size_t i = 0; i < H.size(); i++) if (!H[i].is_null()) { const ItemStack s = ItemStack::fromJson(H[i]); if (s.n > bn) { bn = s.n; best = (int)i; } }
  if (best < 0) return "";
  ItemStack s = ItemStack::fromJson(H[(size_t)best]);
  const int take = std::max(1, (int)std::ceil(s.n * share));
  s.n -= take;
  H[(size_t)best] = s.n > 0 ? s.toJson() : json();
  const ItemDef* d = reg().item(s.id);
  return std::to_string(take) + " " + (d ? d->name : s.id);
}
bool shipOutInSpace(Level& lv) {
  if (shipInTransit(lv)) return false;
  { const FlyMode m = shipPoseOf(lv).mode; if (m == FlyMode::Air || m == FlyMode::Landed) return false; }   // (down in a world's air or on its land: sim/ship_fly.h)
  const std::string k = shipOrbitKey(lv);
  return !isStation(k);
}
}  // namespace

double pirateWarnSeconds() { return num(PR(), "warn", 15); }

PirateRaid pirateRaid(const LevelInfo& info, double ahead, const ShipAvoid* avoid) {
  PirateRaid R;
  const json& rec = raidRecC(info);
  const json& on = sub(rec, "on");
  if (!on.is_object()) return R;
  R.on = true;
  R.t = stationClock(info) + ahead - on.value("start", 0.0) - pirateWarnSeconds();   // (its clock from their coming: the warning before it)
  R.count = on.value("count", 1);
  R.seed = std::stoull(on.value("seed", std::string("1")));
  R.place = on.value("place", std::string());
  const json& P = PR();
  const double arrive = num(P, "arrive", 3), battle = num(P, "battle", 20), interest = num(P, "interestTime", 30);
  R.leaving = R.t > arrive + battle + interest || on.value("fled", false);
  const json& down = sub(on, "down");
  for (int i = 0; i < R.count; i++) {
    Pirate p; p.i = i;
    SeedStream s(seeds::child(R.seed, (u64)i, Purpose::Ship));
    static const char* C[3] = {"fighter", "shuttle", "hauler"};
    p.cls = C[s.rangeInt(0, i == 0 ? 0 : 2)]; p.look = s.rangeInt(0, 15);
    p.down = down.is_array() && std::find(down.begin(), down.end(), json(i)) != down.end();
    // out of its red flash 1,500-2,600 off, closing to its follow distance, circling you (in and out on attack runs)
    const vec3 from = wayOf((u32)s.next(), (u32)s.next(), 0.3f) * (float)lerp2(sub(P, "spawnFrom"), s.f(), 1500, 2600);
    const float follow = (float)num(P, "follow", 120), phase = (float)s.range(0, 6.283), rate = (float)s.range(0.18, 0.26) * (s.chance(0.5) ? 1.f : -1.f);
    const float tilt = (float)s.range(-0.35, 0.35);
    const double tc = std::max(0.0, R.t - arrive);
    const float close = (float)std::clamp(tc / 8.0, 0.0, 1.0);   // (eight seconds to close in)
    const float ang = phase + rate * (float)tc;
    const float rad = follow * (0.55f + 0.45f * std::cos((float)tc * 0.37f + phase)) + 18.f;   // (attack runs: in to ~25, out to ~140)
    vec3 ring(std::cos(ang) * rad, std::sin(ang * 0.7f) * rad * tilt + 10.f, std::sin(ang) * rad);
    vec3 pos = glm::mix(from, ring, close * close * (3 - 2 * close));
    if (R.leaving) {   // (off the way they came, out of a red flash)
      const double lt = R.t - (on.value("fled", false) ? on.value("fledAt", R.t) - on.value("start", 0.0) : arrive + battle + interest);
      pos += glm::normalize(pos + vec3(0, 1, 0)) * (float)(std::max(0.0, lt) * 300.0);
    }
    const vec3 next = glm::mix(from, vec3(std::cos(ang + rate * 0.2f) * rad, std::sin((ang + rate * 0.2f) * 0.7f) * rad * tilt + 10.f, std::sin(ang + rate * 0.2f) * rad), close * close * (3 - 2 * close));
    p.pos = pos; p.fwd = glm::length(next - pos) > 1e-3f ? glm::normalize(next - pos) : glm::normalize(-pos + vec3(1e-3f));
    p.hidden = R.t < 0;   // (the warning: not come yet)
    if (avoid && avoid->on) p.pos = avoidShip(*avoid, p.pos);   // (their attack runs swerve past your hull, never into it)
    // its shots: every shotEvery seconds through the battle, each a third of a second in flight
    const double every = num(P, "shotEvery", 1.6);
    if (!p.down && !R.leaving && R.t > arrive + 2) {
      const double st = std::fmod(R.t - arrive + i * 0.53, every);
      if (st < 0.35) { p.firing = true; p.shotT = (float)(st / 0.35); }
    }
    R.ships.push_back(p);
  }
  return R;
}

bool pirateRaidStart(Level& lv, int count) {
  if (lv.isRemote() || !shipOutInSpace(lv)) return false;
  json& rec = raidRec(lv);
  if (rec.contains("on")) return false;
  if (count <= 0) {   // by what's in the hold (the reference: the levels of your cargo's worth draw more)
    const int stacks = shipHoldStacks(lv);
    const json& lv0 = sub(PR(), "count");
    const int idx = stacks < 4 ? 0 : stacks < 20 ? 1 : stacks < 100 ? 2 : 3;
    count = lv0.is_array() && (int)lv0.size() > idx ? lv0[(size_t)idx].get<int>() : 1;
  }
  const u64 seed = seeds::child(seeds::root((i32)lv.info.seed), (u64)(stationClock(lv.info) * 10), Purpose::Ship);
  rec["on"] = {{"start", stationClock(lv.info)}, {"count", std::clamp(count, 1, 3)}, {"seed", std::to_string(seed)}, {"place", shipOrbitKey(lv)}, {"hits", 0}, {"hull", 0}, {"down", json::array()}, {"hp", json::array()}, {"sh", json::array()}, {"hitAt", json::array()}};
  for (int i = 0; i < count; i++) { rec["on"]["hp"].push_back(raider().hull); rec["on"]["sh"].push_back(raider().shield); rec["on"]["hitAt"].push_back(-1e9); }
  if (lv.fx) {   // (the warning first: the hold scanned; they come after it)
    for (auto& e : lv.entities()) if (e && !e->removed && e->isPlayer() && e->realm == REALM_SHIP) lv.fx->message(e->id, PR().value("scan", std::string("Your hold is being scanned")), "warn");
    lv.fx->sound("ship_warning", shipRealmMiddle(lv), 64, 0.8f, 1.f);
  }
  return true;
}

bool pirateRay(Level& lv, vec3 from, vec3 dir, float reach, int& pirate, vec3& hit) {
  ShipAvoid hull; hull.on = true; hull.along = 34; hull.lateral = 18;   // (as they're drawn: round your hull)
  { const ShipPose& fp = shipPoseOf(lv); hull.fwd = fp.mode == FlyMode::Space ? vec3(glm::mat3_cast(fp.q) * glm::dvec3(0, 0, -1)) : vec3(0, 0, -1); }
  const PirateRaid R = pirateRaid(lv.info, 0, &hull);
  if (!R.on || R.place != shipOrbitKey(lv) || shipCombatOwnsRaid(lv)) return false;   // (flying free the fight is the ship's own: sim/ship_combat.h)
  const vec3 mid = shipRealmMiddle(lv);
  float best = reach; pirate = -1;
  for (const Pirate& p : R.ships) {
    if (p.down || p.hidden) continue;
    const vec3 c = mid + vec3(shipPlaceToRealm(lv, R.place, glm::dvec3(p.pos), true)), oc = from - c;   // (flying free: turned with the ship, sim/ship_fly.h)
    const float rr = 7.f;   // (a corvette's reach about its middle)
    const float b = glm::dot(oc, dir), cc = glm::dot(oc, oc) - rr * rr, disc = b * b - cc;
    if (disc < 0 || (cc > 0 && b > 0)) continue;
    const float t = std::max(0.f, -b - std::sqrt(disc));
    if (t < best) { best = t; pirate = p.i; }
  }
  if (pirate < 0) return false;
  hit = from + dir * best;
  return true;
}

std::string pirateTakeShare(Level& lv, float share) { return shipHoldTakeShare(lv, share); }

void pirateRaidEnd(Level& lv) {
  json& rec = raidRec(lv);
  rec.erase("on");
  rec["next"] = stationClock(lv.info) + lerp2(sub(PR(), "timer"), 1.0, 300, 500);
}

void pirateHit(Level& lv, Player& p, int i, float damage) {
  if (lv.isRemote()) { contentAction(lv, p, "pirate", json{{"i", i}, {"d", damage}}); return; }
  json& rec = raidRec(lv);
  if (!rec.contains("on") || !rec["on"].is_object()) return;
  json& on = rec["on"];
  json& hp = on["hp"];
  if (!hp.is_array() || i < 0 || i >= (int)hp.size()) return;
  json& down = on["down"];
  for (const json& d : down) if (d == i) return;
  // the shield first (while it holds, the hull isn't touched), then the hull; the shield back 8 s after 10 s unhit
  const double d = boltToShip(std::clamp(damage, 0.f, 20.f));
  if (!on.contains("sh") || !on["sh"].is_array() || on["sh"].size() != hp.size()) { on["sh"] = json::array(); on["hitAt"] = json::array(); for (size_t k = 0; k < hp.size(); k++) { on["sh"].push_back(0.0); on["hitAt"].push_back(-1e9); } }
  json& sh = on["sh"];
  on["hitAt"][(size_t)i] = stationClock(lv.info);
  const double shield = sh[(size_t)i].get<double>();
  if (shield > 0) { sh[(size_t)i] = std::max(0.0, shield - d); if (raider().blocks || shield >= d) return; }
  const double left = hp[(size_t)i].get<double>() - (shield > 0 ? d - shield : d);
  hp[(size_t)i] = left;
  if (left > 0) return;
  down.push_back(i);
  const PirateRaid R = pirateRaid(lv.info);
  const vec3 at = shipRealmMiddle(lv) + R.ships[(size_t)i].pos;
  if (lv.fx) {
    FxRealmScope fr(lv, REALM_SHIP);
    lv.fx->particles("explosion", at, 6); lv.fx->particles("smoke", at, 24);
    lv.fx->sound("explode", at, 400, 1.f, 0.8f);
    lv.fx->message(p.id, "A pirate breaks apart: its salvage drifts to you", "good");
  }
  // its salvage (the reference's pirate loot: one pick), into the bag of whoever brought it down
  const SalvageLoot L = salvageRoll(PR().value("loot", std::string("pirate_loot")), seeds::child(R.seed, 100 + (u64)i, Purpose::Loot));
  for (const ItemStack& s : L.items) giveOrDrop(lv, p, s);
  bool all = true; for (const Pirate& q : pirateRaid(lv.info).ships) all &= q.down;
  if (all && !on.value("fled", false)) { on["fled"] = true; on["fledAt"] = stationClock(lv.info); if (lv.fx) lv.fx->message(p.id, "The raiders are driven off", "good"); }
}

namespace {
struct TrafficSystem : LevelSystem {
  const char* name() const override { return "space traffic"; }
  double t = 0;
  std::map<int, int> lastPhase;   // (a traffic slot's phase last heard)
  int lastShot = -1;
  void tick(Level& lv, double dt) override {
    t += dt;
    if (lv.isRemote()) return;
    json& rec = raidRec(lv);
    const json& P = PR();
    // ---- the raid's clock: arriving somewhere out in space starts the wait for the next roll
    const std::string place = shipOrbitKey(lv);
    const bool out = shipOutInSpace(lv) && lv.info.rules.is_object() && lv.info.rules.value("shipStart", false);
    // the traffic heard aboard: a ship dropping out of its jump near you, one jumping away (a quarter second's look)
    if (out && lv.fx && std::fmod(t, 0.25) < dt) {
      bool aboard = false; for (auto& e : lv.entities()) aboard |= e && !e->removed && e->isPlayer() && e->realm == REALM_SHIP;
      if (aboard) {
        const vec3 mid = shipRealmMiddle(lv);
        std::map<int, int> now;
        for (const SpaceShip& s : spaceTraffic(lv.info, place)) {
          now[s.slot] = (int)s.phase;
          auto it = lastPhase.find(s.slot);
          const float d = glm::length(s.pos);
          if (d > 4000) continue;
          const vec3 heard = mid + glm::normalize(s.pos + vec3(1e-3f)) * std::min(d, 120.f);   // (heard from its way, nearer than it is)
          const float vol = std::clamp(1.2f - d / 4000.f, 0.15f, 1.f);
          if (s.phase == SpaceShip::WARP_IN && (it == lastPhase.end() || it->second != (int)SpaceShip::WARP_IN)) lv.fx->sound("ship_jump_out", heard, 260, vol * 0.6f, s.pirate ? 0.8f : 1.1f);
          if (s.phase == SpaceShip::WARP_OUT && it != lastPhase.end() && it->second != (int)SpaceShip::WARP_OUT) lv.fx->sound("ship_jump", heard, 260, vol * 0.5f, 1.2f);
        }
        lastPhase = now;
      }
    }
    if (rec.contains("on") && rec["on"].is_object()) {
      json& on = rec["on"];
      const PirateRaid R = pirateRaid(lv.info);
      const double arrive = num(P, "arrive", 3), battle = num(P, "battle", 20), interest = num(P, "interestTime", 30);
      // set off: they're left behind
      if (shipInTransit(lv) || R.place != place) {
        if (!on.value("fled", false)) for (auto& e : lv.entities()) if (e && !e->removed && e->isPlayer() && e->realm == REALM_SHIP && lv.fx) lv.fx->message(e->id, "The pirates are left behind", "good");
        rec.erase("on"); return;
      }
      // the warning over: they come out of a red flash
      if (R.t >= 0 && !on.value("came", false)) {
        on["came"] = true;
        if (lv.fx) {
          for (auto& e : lv.entities()) if (e && !e->removed && e->isPlayer() && e->realm == REALM_SHIP) lv.fx->message(e->id, PR().value("hail", std::string("Pirates!")), "warn");
          lv.fx->sound("ship_klaxon", shipRealmMiddle(lv), 64, 0.8f, 1.f);
          lv.fx->sound("ship_jump_out", shipRealmMiddle(lv) + vec3(0, 0, -60), 260, 0.7f, 0.75f);
        }
      }
      // their shields back by themselves: in full over 8 s, once 10 s have passed unhit
      if (on.contains("sh") && on["sh"].is_array() && on.contains("hitAt") && on["hitAt"].is_array()) {
        const double now = stationClock(lv.info);
        for (size_t k = 0; k < on["sh"].size() && k < on["hitAt"].size(); k++)
          if (now - on["hitAt"][k].get<double>() >= raider().delay) on["sh"][k] = std::min(raider().shield, on["sh"][k].get<double>() + raider().shield / std::max(0.5, raider().recharge) * dt);
      }
      if (shipCombatOwnsRaid(lv)) return;   // (flying free: its raiders are real ships the flight fights: sim/ship_combat.h)
      // their shots at the ship (the reference's ship gun, a pirate's half again): the shields take them first, then the
      // hull, and now and then one of the parts that fire may break (sim/ship_damage.h): never the launch thrusters
      int shotsNow = 0;
      for (const Pirate& p : R.ships) if (p.firing && p.shotT > 0.9f) shotsNow++;
      const int beat = (int)std::floor(R.t / num(P, "shotEvery", 1.6));
      if (shotsNow > 0 && beat != lastShot && !R.leaving && R.t > 0) {
        lastShot = beat;
        u32 h = hash32((i32)R.seed, beat, 1, 0x9A7);
        for (int k = 0; k < shotsNow; k++, h = hash32((i32)h, k, 2, 0x9A7)) {
          if (u01(h) > num(P, "hitOdds", 0.6)) continue;
          on["hits"] = on.value("hits", 0) + 1;
          const bool shielded = shipHealth(lv).shield > 0;
          const ShipHit H = shipDamage(lv, "pirateGun", (float)raider().gun, seeds::child(R.seed, (u64)beat * 8 + (u64)k, Purpose::Ship));
          const std::string part = H.broke;
          if (H.toHull > 0) on["hull"] = on.value("hull", 0) + 1;
          if (lv.fx) lv.fx->sound(shielded ? "ship_shield_hit" : "ship_hull_hit", shipRealmMiddle(lv), 64, 0.9f, 1.f);
          if (!part.empty() && lv.fx) lv.fx->sound("explode", shipRealmMiddle(lv), 48, 0.35f, 1.6f);
        }
        if (shipHealth(lv).hull <= 0 && !on.value("fled", false)) { on["fled"] = true; on["fledAt"] = stationClock(lv.info); }   // (they've had what they came for)
      }
      // their battle over and their interest spent: off they go, with a little of the hold if they got through
      if (R.t > arrive + battle + interest + 6) {
        const int hull = on.value("hull", 0);
        const bool allDown = on.contains("down") && on["down"].is_array() && (int)on["down"].size() >= on.value("count", 1);
        if (hull > 0 && !allDown) {
          const std::string took = shipHoldTakeShare(lv, (float)num(P, "takeShare", 0.1));
          for (auto& e : lv.entities()) if (e && !e->removed && e->isPlayer() && e->realm == REALM_SHIP && lv.fx)
            lv.fx->message(e->id, took.empty() ? "The pirates break off" : "The pirates break off, with " + took + " from the hold", took.empty() ? "info" : "warn");
        }
        rec.erase("on");
        rec["next"] = stationClock(lv.info) + lerp2(sub(P, "timer"), 1.0, 300, 500);
      }
      return;
    }
    if (!out) { rec.erase("next"); return; }
    // ---- the wait for the next roll (the reference's timers), and the roll by how lawless the system is
    const double now = stationClock(lv.info);
    if (!rec.contains("next") || !rec["next"].is_number() || rec.value("at", std::string()) != place) {
      const u32 h = hash32((i32)lv.info.seed, (int)now, 3, 0x9A8);
      const bool slow = u01(h) < num(P, "lowChance", 0.3);
      rec["next"] = now + lerp2(sub(P, slow ? "lowTimer" : "timer"), u01(h >> 7), 300, 500);
      rec["at"] = place;
      return;
    }
    if (now < rec["next"].get<double>()) return;
    const std::string sys = systemOf(place);
    static const char* CN[4] = {"calm", "uneasy", "unsafe", "lawless"};
    double chance = num(sub(P, "chance"), CN[systemConflict(lv.info, sys)], 0.25);
    if (sys == "home") chance = num(P, "homeChance", 0);
    const u32 h = hash32((i32)lv.info.seed, (int)now, 4, 0x9A8);
    rec.erase("next");
    if (u01(h) < chance) pirateRaidStart(lv);
  }
};
}  // namespace

void registerSpaceTraffic() {
  registerLevelSystem([](Level&) -> std::shared_ptr<LevelSystem> { return std::make_shared<TrafficSystem>(); });
}

} // namespace dq
