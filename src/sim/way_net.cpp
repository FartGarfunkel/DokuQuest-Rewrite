// sim/way_net.cpp — the waystones' network across the universe (see way_net.h).
#include "sim/way_net.h"
#include "sim/portals.h"
#include "sim/travel.h"
#include "sim/content.h"
#include "sim/village_life.h"
#include "sim/ship.h"
#include "sim/ship_fly.h"
#include "sim/station_kind.h"
#include "sim/commands.h"
#include "gen/space_bodies.h"
#include "gen/galaxy.h"
#include "gen/derelict_realm.h"
#include "gen/station_realm.h"
#include "common/noise.h"
#include "core/registry.h"
#include "sim/land_physics.h"
#include "world/land.h"
#include <algorithm>
#include <set>

namespace dq {

namespace {

BlockId stoneBlock() { static const BlockId b = reg().blockId("waystone"); return b; }
BlockId topBlock() { static const BlockId b = reg().blockId("waystone_upper"); return b; }
json& objAt(json& parent, const char* k) { if (!parent.is_object()) parent = json::object(); json& j = parent[k]; if (!j.is_object()) j = json::object(); return j; }
json& netRec(Level& lv) { return objAt(lv.info.data, "wayNet"); }
json& gateRec(Level& lv) { return objAt(lv.info.data, "wayGates"); }
json& goneRec(Level& lv) { return objAt(lv.info.data, "wayGone"); }
json& waysOf(Player& p) { return objAt(p.stats, "ways"); }
const json* waysOfC(const Player& p) {
  if (!p.stats.is_object()) return nullptr;
  auto it = p.stats.find("ways");
  return it != p.stats.end() && it->is_object() ? &*it : nullptr;
}
vec3 footOf(const WayStone& s) { return vec3(s.pos) + vec3(0.5f, 0, 0.5f); }
std::string noA(const std::string& n) { return n.rfind("A ", 0) == 0 ? n.substr(2) : n; }
// the land a stone stands on: its realm, and on the home world its layer
bool sameLand(const WayStone& a, int realm, int y) { return a.realm == realm && (realm != REALM_MAIN || landOf(dimOfY(a.pos.y)) == landOf(dimOfY(y))); }

WayStone fromJson(const std::string& id, const json& r) {
  WayStone s; s.id = id; s.known = true;
  s.realm = r.value("r", r.value("realm", 0));
  s.pos = ivec3(r.value("x", 0), r.value("y", 0), r.value("z", 0));
  s.facing = r.value("f", 0) & 3; s.side = std::clamp(r.value("g", 1), -1, 1); s.size = std::clamp(r.value("gs", 0), 0, 1); s.floor = std::clamp(r.value("gy", 0.f), -3.f, 3.f);
  s.name = r.value("name", std::string("A waystone"));
  s.place = r.value("place", std::string());
  s.kind = r.value("kind", std::string("built"));
  s.owner = r.value("owner", std::string());
  return s;
}
json toJson(const WayStone& s) {
  return {{"r", s.realm}, {"x", s.pos.x}, {"y", s.pos.y}, {"z", s.pos.z}, {"f", s.facing}, {"g", s.side}, {"gs", s.size}, {"gy", std::round(s.floor * 100) / 100}, {"name", s.name}, {"place", s.place}, {"kind", s.kind}, {"owner", s.owner}};
}

// the levels a hop costs: across one land as the home world's waystones always did, between lands nothing
int hopCost(Level& lv, Player& p, const WayStone& to) {
  if (p.creative() || !sameLand(to, p.realm, ifloor(p.pos.y))) return 0;
  if (to.kind == "village" && wayFreeFor(lv, p, to.id)) return 0;
  return wayCost(std::hypot(to.pos.x - p.pos.x, to.pos.z - p.pos.z));
}

void gateFx(Level& lv, int realm, glm::dvec3 bottom, bool open, float h = WAY_GATE_H) {
  if (!lv.fx) return;
  FxRealmScope fs(lv, realm);
  const vec3 c = vec3(bottom) + vec3(0, h * 0.5f, 0);
  lv.fx->sound(open ? "portal" : "spell_blink", c, 24);
  for (int i = 0; i < 28; i++) {
    const float a = i / 28.f * TAU;
    lv.fx->particles("mana_arcane", c + vec3(std::cos(a) * 0.2f, std::sin(a) * h * 0.5f, std::sin(a) * 0.2f), 1,
                     {{"vel", {std::cos(a) * 0.6f, std::sin(a) * 0.6f, 0.f}}, {"life", 0.9}, {"size", 0.07}, {"glow", true}, {"grav", 0}});
  }
}

}  // namespace

// ---------------------------------------------------------------------------------------------------- places and names
std::string wayPlaceOfRealm(Level& lv, int realm) {
  (void)lv;
  if (realm == REALM_MAIN) return "home";
  if (realm == REALM_SHIP) return "ship";
  if (realm == REALM_POCKET) return "pocket";
  if (realm == REALM_HIS) return "his";
  if (realm == REALM_DRIFT) return "drift";
  if (isStationRealm(realm)) { const std::string k = stationKeyOfRealm(realm); if (!k.empty()) return k; }
  if (const BodyCard* b = bodyOfRealm(realm)) return b->key;
  if (isDerelictRealm(realm)) return "derelict:" + derelictSystemOfRealm(realm);
  return "realm" + std::to_string(realm);
}

std::string wayStarOfPlace(Level& lv, const std::string& place) {
  if (place == "ship") { const std::string s = galaxySystemKeyOf(shipOrbitKey(lv)); return s.empty() ? std::string("home") : s; }
  if (place.rfind("derelict:", 0) == 0) { const std::string s = place.substr(9); return s.empty() ? std::string("home") : s; }
  if (place == "home" || place == "pocket" || place == "his" || place == "drift" || place == "waystation" || place.rfind("realm", 0) == 0) return "home";
  const std::string s = galaxySystemKeyOf(place);
  return s.empty() ? std::string("home") : s;
}

std::string wayPlaceTitle(Level& lv, const std::string& place) {
  (void)lv;
  if (place == "home") return "the home world";
  if (place == "ship") return "the ship";
  if (place == "pocket") return "the pocket realm";
  if (place == "his") return "the dark realm";
  if (place == "drift") return "the Drift";
  if (place == "waystation") return "the Waystation";
  if (place.rfind("derelict:", 0) == 0) return "a derelict freighter";
  if (const StarSystem* st = systemOfStation(place)) return st->stationName();
  if (const BodyCard* b = bodyCard(place)) return b->name;
  return place;
}

std::string wayStarTitle(Level& lv, const std::string& star) {
  (void)lv;
  if (star.empty() || star == "home") return "the home system";
  if (const StarSystem* s = starSystem(star)) return s->name;
  return star;
}

vec3 wayFront(int f) { static const vec3 F[4] = {{0, 0, 1}, {-1, 0, 0}, {0, 0, -1}, {1, 0, 0}}; return F[f & 3]; }
vec3 wayRight(int f) { return glm::cross(-wayFront(f), vec3(0, 1, 0)); }
void wayHoloFace(int facing, vec3& c, vec3& right, vec3& up) {
  const vec3 f = wayFront(facing), Y(0, 1, 0);
  const float tilt = 0.61f;   // (35 degrees back: square to the eye of someone standing a step and a half before it)
  const vec3 r = glm::normalize(glm::cross(Y, f)), n = f * std::cos(tilt) + Y * std::sin(tilt);
  c = vec3(0.5f, 1.02f, 0.5f) + f * 0.74f;
  right = r * 0.46f; up = glm::normalize(glm::cross(n, r)) * 0.32f;
}

// ---------------------------------------------------------------------------------------------------- the address
WayAddress wayAddress(Level& lv, const WayStone& s) {
  WayAddress a{};
  const std::string place = s.place.empty() ? wayPlaceOfRealm(lv, s.realm) : s.place;
  const std::string star = wayStarOfPlace(lv, place);
  // the world's number in its system: 1 the home world (and its side realms), 2.. its other worlds, a far world's place
  // in its star's list + 1; a station 15, the ship 0, a derelict 14
  int world = 1;
  if (place == "ship") world = 0;
  else if (isStationRealm(s.realm) || place == "waystation") world = 15;
  else if (place.rfind("derelict:", 0) == 0) world = 14;
  else if (const BodyCard* b = bodyCard(place)) {
    if (b->system.empty()) {
      const auto& C = bodyCards();
      for (size_t i = 0; i < C.size(); i++) if (C[i].key == place) world = (int)i + 2;
    } else {
      const size_t p = place.rfind('p');
      if (p != std::string::npos && p + 1 < place.size()) world = std::atoi(place.c_str() + p + 1) + 1;
    }
  }
  a[0] = (u8)(world & 15);
  // the star: home 0, a near star its number + 1, an open star its packed address
  u32 code = 0, packed = 0;
  if (star != "home") {
    if (galaxyPackedOf(star, packed)) code = packed;
    else if (star.size() > 1 && star[0] == 's') code = (u32)std::atoi(star.c_str() + 1) + 1;
  }
  for (int i = 0; i < 8; i++) a[1 + i] = (u8)((code >> (28 - i * 4)) & 15);
  // its own spot in that world (the ship's: none, it goes where the ship goes)
  const u32 h = place == "ship" ? 0u : hash32(s.realm, s.pos.x >> 4, s.pos.z >> 4, 7717);
  for (int i = 0; i < 3; i++) a[9 + i] = (u8)((h >> (i * 4)) & 15);
  return a;
}

std::string wayAddressText(const WayAddress& a) {
  static const char* H = "0123456789abcdef";
  std::string t;
  for (int i = 0; i < 12; i++) { if (i == 1 || i == 9) t += ' '; t += H[a[(size_t)i] & 15]; }
  return t;
}

// ---------------------------------------------------------------------------------------------------- records
std::string wayStoneId(int realm, ivec3 p) {
  if (realm == REALM_MAIN) return "p:" + std::to_string(p.x) + "," + std::to_string(p.y) + "," + std::to_string(p.z);
  return "p:" + std::to_string(realm) + ":" + std::to_string(p.x) + "," + std::to_string(p.y) + "," + std::to_string(p.z);
}

ivec3 wayStationSpot() { return ivec3(ST_WAYSTONE_X, STATION_DECK_Y, ST_WAYSTONE_Z); }   // the concourse's back (gen/station_realm.h)
int wayStationFacing() { return ST_WAYSTONE_FACING; }

bool wayStationStone(Level& lv, int realm, WayStone& out) {
  if (!isStationRealm(realm)) return false;
  const std::string key = stationKeyOfRealm(realm);
  if (key.empty()) return false;
  out = WayStone();
  out.id = "st:" + key; out.realm = realm; out.kind = "station"; out.place = key; out.known = true;
  out.pos = wayStationSpot() + ivec3(0, dimBase(DIM_OVERWORLD), 0); out.facing = wayStationFacing(); out.side = 1;
  out.name = wayPlaceTitle(lv, key) + " Waystone";
  if (out.name.rfind("the ", 0) == 0) out.name[0] = 'T';
  return true;
}

bool wayStone(Level& lv, const std::string& id, WayStone& out, const Player* p) {
  const json& N = netRec(lv);
  if (auto it = N.find(id); it != N.end() && it->is_object()) { out = fromJson(id, *it); if (out.place.empty()) out.place = wayPlaceOfRealm(lv, out.realm); return true; }
  if (id.rfind("st:", 0) == 0) {
    const int r = stationRealmOfKey(id.substr(3));
    if (r >= 0 && wayStationStone(lv, r, out)) return true;
  }
  if (lv.info.data.is_object() && lv.info.data.contains("waystones") && lv.info.data["waystones"].is_object()) {   // a village's (sim/travel.cpp)
    const json& V = lv.info.data["waystones"];
    if (auto it = V.find(id); it != V.end() && it->is_object()) {
      out = fromJson(id, *it); out.realm = REALM_MAIN; out.kind = "village"; out.place = "home"; out.side = 1;
      return true;
    }
  }
  if (p) if (const json* W = waysOfC(*p)) if (auto it = W->find(id); it != W->end() && it->is_object()) {   // one you know of (set down before the network)
    if (goneRec(lv).contains(id)) return false;
    out = fromJson(id, *it); out.known = false;
    if (out.place.empty()) out.place = wayPlaceOfRealm(lv, out.realm);
    if (id.rfind("v:", 0) == 0) out.kind = "village";
    return true;
  }
  return false;
}

void wayRegister(Level& lv, const WayStone& s) {
  if (s.id.empty() || s.kind == "village") return;   // (the villages' are in their own record)
  WayStone c = s;
  if (c.place.empty()) c.place = wayPlaceOfRealm(lv, c.realm);
  netRec(lv)[s.id] = toJson(c);
  goneRec(lv).erase(s.id);
}

void wayForget(Level& lv, const std::string& id) {
  netRec(lv).erase(id);
  if (id.rfind("st:", 0) != 0) goneRec(lv)[id] = true;
  std::vector<std::string> close;
  for (auto& [k, g] : gateRec(lv).items()) if (g.value("a", std::string()) == id || g.value("b", std::string()) == id) close.push_back(k);
  for (auto& k : close) wayCloseGate(lv, k);
  for (Player* p : levelPlayers(lv, true)) if (p->stats.is_object() && p->stats.contains("ways") && p->stats["ways"].is_object()) p->stats["ways"].erase(id);
}

bool wayKnows(const Player& p, const std::string& id) { const json* W = waysOfC(p); return W && W->contains(id); }

void wayLearn(Level& lv, Player& p, const WayStone& s, bool quiet) {
  json& W = waysOf(p);
  const bool fresh = !W.contains(s.id);
  W[s.id] = {{"x", s.pos.x}, {"y", s.pos.y}, {"z", s.pos.z}, {"dim", jsDimOf(s.realm, s.pos.y)}, {"realm", s.realm}, {"place", s.place}, {"name", s.name}};
  if (fresh && !quiet) {
    toast(lv, p, "Attuned to the " + noA(s.name), "good");
    sfxUi(lv, p, "enchant");
  }
}

// ---------------------------------------------------------------------------------------------------- the gate's place
vec2 wayGateDims(int size) { return size ? vec2(1.5f, 2.4f) : vec2(WAY_GATE_W, WAY_GATE_H); }

void wayGateSpot(const WayStone& s, glm::dvec3& bottom, float& yaw) {
  const vec3 f = wayFront(s.facing), r = wayRight(s.facing), foot = footOf(s);
  const vec2 dims = wayGateDims(s.size);
  vec3 c, n;
  if (s.side == 0) { c = foot + f * (dims.x * 0.5f + 2.2f); n = f; }
  else {
    // beside the stone, a little before it, turned a quarter of the way toward where you stand to use the stone
    c = foot + r * ((dims.x * 0.5f + 1.4f) * (float)s.side) + f * 0.4f;
    const float k = 0.42f;   // (25 degrees)
    n = glm::normalize(f * std::cos(k) - r * ((float)s.side * std::sin(k)));
  }
  bottom = glm::dvec3(c.x, (double)s.pos.y + s.floor, c.z);
  yaw = std::atan2(n.x, n.z);
}

namespace {
// its opening clear above its foot (the foot itself may be in the land: the window's bottom set into a slope), and a body's
// room to step out before it
bool gateClear(World& w, const WayStone& s) {
  const Registry& R = reg();
  auto solid = [&](vec3 q, int y) { const BlockId id = w.getBlock(ifloor(q.x), y, ifloor(q.z)); return id && R.tSolid[id] && !R.tReplaceable[id]; };
  glm::dvec3 b; float yaw; wayGateSpot(s, b, yaw);
  const vec2 dims = wayGateDims(s.size);
  const vec3 along(std::cos(yaw), 0, -std::sin(yaw)), n(std::sin(yaw), 0, std::cos(yaw));
  const int y0 = ifloor(b.y + 0.01), top = y0 + (int)std::ceil(dims.y) - 1;
  for (float t : {-(dims.x * 0.5f - 0.25f), 0.f, dims.x * 0.5f - 0.25f}) {
    const vec3 q = vec3(b) + along * t;
    for (int y = y0 + 1; y <= top; y++) if (solid(q, y)) return false;
  }
  for (float t : {-0.35f, 0.35f}) for (float k : {0.7f, -0.7f}) {
    const vec3 q = vec3(b) + n * k + along * t;
    if (solid(q, y0 + 1)) return false;
  }
  // in the stone's own room or open ground: nothing between the stone's face and the gate's middle (not through a wall, not
  // up on a roof over it)
  const vec3 from = footOf(s) + wayFront(s.facing) * 0.6f + vec3(0, 1.2f, 0), to = vec3(b) + vec3(0, 1.0f, 0);
  const int steps = (int)std::ceil(glm::distance(from, to) / 0.25f);
  for (int i = 1; i < steps; i++) {
    const vec3 q = glm::mix(from, to, i / (float)steps);
    if (solid(q, ifloor(q.y))) return false;
  }
  return true;
}
// the ground at (x, z) nearest height y (within 3): the land as drawn (a Smooth world) or a block's top with room over it,
// whichever lies nearest y (indoors: the deck, not the ceiling over it); NaN none
float groundAt(World& w, float x, float z, float y) {
  const Registry& R = reg();
  auto solid = [&](int cy) { const BlockId id = w.getBlock(ifloor(x), cy, ifloor(z)); return id && R.tSolid[id] && !R.tReplaceable[id]; };
  float best = NAN;
  auto take = [&](float g) { if (std::fabs(g - y) <= 3.f && (!std::isfinite(best) || std::fabs(g - y) < std::fabs(best - y))) best = g; };
  const float land = landDrawnTopBelow(w, x, y + 3.f, z, 7.f);
  if (land > -INFINITY) take(land);
  for (int cy = ifloor(y) - 4; cy <= ifloor(y) + 2; cy++) {
    if (!solid(cy) || (w.smooth && landInside(w.getDens(ifloor(x), cy, ifloor(z))))) continue;
    if (solid(cy + 1) || solid(cy + 2)) continue;   // (no room over it: inside a wall, or a ceiling)
    take((float)cy + 1.f);
  }
  return best;
}
}  // namespace

bool wayGateRoom(World& w, ivec3 pos, int facing, int& side, int& size, float* floor) {
  for (int sz = 0; sz < 2; sz++) for (int sd : {1, -1, 0}) {
    WayStone s; s.pos = pos; s.facing = facing; s.side = sd; s.size = sz;
    glm::dvec3 b; float yaw; wayGateSpot(s, b, yaw);
    const float g = groundAt(w, (float)b.x, (float)b.z, (float)pos.y);   // (its foot on the ground there: a slope's)
    s.floor = std::isfinite(g) && std::fabs(g - pos.y) <= 3.f ? g - (float)pos.y : 0.f;   // (a slope's rise or fall)
    if (gateClear(w, s)) { side = sd; size = sz; if (floor) *floor = s.floor; return true; }
  }
  return false;
}
bool wayFitGate(World& w, WayStone& s) {
  int sd = 1, sz = 0; float fl = 0;
  if (!wayGateRoom(w, s.pos, s.facing, sd, sz, &fl)) { s.side = 1; s.size = 1; s.floor = 0; return false; }
  s.side = sd; s.size = sz; s.floor = fl;
  return true;
}

namespace { std::string canPlaceAt(Level& lv, int realm, ivec3 pos, int facing); }
std::string wayCanPlace(Level& lv, const Player& p, int realm, ivec3 pos, int facing) { (void)p; return canPlaceAt(lv, realm, pos, facing); }
namespace {
std::string canPlaceAt(Level& lv, int realm, ivec3 pos, int facing) {
  if (facing >= 0) if (World* w = lv.worldIfOpen(realm)) if (w->isLoaded(pos.x, pos.y, pos.z)) {
    int sd = 1, sz = 0;
    if (!wayGateRoom(*w, pos, facing, sd, sz)) return "No room for its gate here: it opens beside the stone or before it, 2 blocks wide and 3 tall";
  }
  // one to a base: none within WAY_SPACING of another in this realm
  auto near = [&](const WayStone& s) { return s.realm == realm && std::hypot((float)(s.pos.x - pos.x), (float)(s.pos.z - pos.z)) < WAY_SPACING && std::abs(s.pos.y - pos.y) < WAY_SPACING && s.pos != pos; };
  for (auto& [id, r] : netRec(lv).items()) if (r.is_object() && near(fromJson(id, r))) return "Another waystone stands too near: one to a base (" + std::to_string(WAY_SPACING) + " blocks apart)";
  if (lv.info.data.contains("waystones") && lv.info.data["waystones"].is_object())
    for (auto& [id, r] : lv.info.data["waystones"].items()) { WayStone s = fromJson(id, r); s.realm = REALM_MAIN; if (r.is_object() && near(s)) return "The village's waystone stands too near: one to a base (" + std::to_string(WAY_SPACING) + " blocks apart)"; }
  WayStone st;
  if (wayStationStone(lv, realm, st) && near(st)) return "The station's own waystone stands too near";
  return "";
}
}  // namespace

std::string wayPlaced(Level& lv, Player& p, ivec3 pos) {
  World& w = lv.world(p.realm);
  if (w.getBlock(pos.x, pos.y, pos.z) != stoneBlock()) return "No waystone there";
  WayStone s;
  s.id = wayStoneId(p.realm, pos); s.realm = p.realm; s.pos = pos; s.facing = w.getMeta(pos.x, pos.y, pos.z) & 3;
  s.place = wayPlaceOfRealm(lv, p.realm); s.kind = p.realm == REALM_SHIP ? "ship" : "built"; s.owner = p.name;
  s.name = p.realm == REALM_SHIP ? "The Ship's Waystone" : p.name + "'s Waystone";
  if (p.realm != REALM_MAIN && p.realm != REALM_SHIP) s.name = p.name + "'s Waystone on " + wayPlaceTitle(lv, s.place);
  wayFitGate(w, s);
  json* e = w.blockEntity(pos.x, pos.y, pos.z, true);
  if (!e->is_object()) *e = json::object();
  (*e)["type"] = "waystone"; (*e)["wayId"] = s.id; (*e)["name"] = s.name;
  w.blockEntityChanged(pos.x, pos.y, pos.z);
  wayRegister(lv, s);
  wayLearn(lv, p, s);
  return "";
}

// ---------------------------------------------------------------------------------------------------- where to go
std::vector<WayDest> wayDests(Level& lv, Player& p, const std::string& hereId) {
  std::vector<WayDest> out;
  const json* W = waysOfC(p);
  if (!W) return out;
  const std::string myStar = wayStarOfPlace(lv, wayPlaceOfRealm(lv, p.realm));
  GalaxyStar me; const bool meOk = galaxyStar((i32)lv.info.seed, myStar, me);
  for (auto& [id, r] : W->items()) {
    if (id == hereId) continue;
    WayDest d;
    if (!wayStone(lv, id, d.s, &p)) continue;
    d.placeTitle = wayPlaceTitle(lv, d.s.place);
    const std::string star = wayStarOfPlace(lv, d.s.place);
    d.starTitle = wayStarTitle(lv, star);
    if (star != myStar) { GalaxyStar o; if (meOk && galaxyStar((i32)lv.info.seed, star, o)) d.ly = glm::distance(me.pos, o.pos); else d.ly = -1; }
    if (sameLand(d.s, p.realm, ifloor(p.pos.y))) d.blocks = std::hypot(d.s.pos.x - p.pos.x, d.s.pos.z - p.pos.z);
    d.cost = hopCost(lv, p, d.s);
    d.can = p.creative() || p.level >= d.cost;
    if (!d.can) d.why = "Needs " + std::to_string(d.cost) + " level" + (d.cost > 1 ? "s" : "") + " of experience";
    d.addr = wayAddress(lv, d.s);
    out.push_back(std::move(d));
  }
  // within a system: the home world first, then its other worlds, its station, the ship, anywhere else
  auto rank = [](const WayStone& s) { return s.place == "home" ? 0 : s.place == "ship" ? 3 : (isStationRealm(s.realm) || s.place == "waystation") ? 2 : bodyOfRealm(s.realm) ? 1 : 4; };
  std::stable_sort(out.begin(), out.end(), [&](const WayDest& a, const WayDest& b) {
    const int ka = a.blocks >= 0 ? 0 : a.ly == 0 ? 1 : 2, kb = b.blocks >= 0 ? 0 : b.ly == 0 ? 1 : 2;
    if (ka != kb) return ka < kb;
    if (ka == 0) return a.blocks < b.blocks;
    if (ka == 2 && a.ly != b.ly) return a.ly < b.ly;
    if (rank(a.s) != rank(b.s)) return rank(a.s) < rank(b.s);
    return a.s.name < b.s.name;
  });
  return out;
}

// ---------------------------------------------------------------------------------------------------- gates
std::string wayGateAt(Level& lv, const std::string& stoneId) {
  for (auto& [k, g] : gateRec(lv).items()) if (g.is_object() && (g.value("a", std::string()) == stoneId || g.value("b", std::string()) == stoneId)) return k;
  return "";
}
std::string wayGateTo(Level& lv, const std::string& stoneId) {
  for (auto& [k, g] : gateRec(lv).items()) {
    if (!g.is_object()) continue;
    if (g.value("a", std::string()) == stoneId) return g.value("b", std::string());
    if (g.value("b", std::string()) == stoneId) return g.value("a", std::string());
  }
  return "";
}

void wayCloseGate(Level& lv, const std::string& key) {
  json& G = gateRec(lv);
  auto it = G.find(key);
  if (it == G.end()) return;
  if (it->is_object() && !lv.isRemote()) {
    const json& g = *it;
    auto P = [](const json& a) { return a.is_array() && a.size() == 3 ? glm::dvec3(a[0].get<double>(), a[1].get<double>(), a[2].get<double>()) : glm::dvec3(0); };
    gateFx(lv, g.value("ra", 0), P(g.value("pa", json())), false);
    gateFx(lv, g.value("rb", 0), P(g.value("pb", json())), false);
  }
  G.erase(it);
}

bool wayOpenGate(Level& lv, Player& p, const std::string& hereId, const std::string& toId, std::string* why) {
  auto fail = [&](const std::string& m) { if (why) *why = m; toast(lv, p, m, "warn"); return false; };
  WayStone a, b;
  if (!wayStone(lv, hereId, a, &p)) return fail("This waystone isn't in the network");
  if (a.realm != p.realm || glm::distance(footOf(a), p.pos) > WAY_REACH + 2) return fail("Stand by the waystone to open its gate");
  if (hereId == toId) return fail("That's this waystone");
  if (!wayKnows(p, toId) && !lv.isRemote() && !p.ghost) return fail("You haven't found that waystone");
  if (!wayStone(lv, toId, b, &p)) return fail("That waystone is gone");
  // each end fitted again where its world is loaded (the land round it may have changed since it was set down)
  for (WayStone* s : {&a, &b}) {
    World* w = lv.worldIfOpen(s->realm);
    if (!w || !w->isLoaded(s->pos.x, s->pos.y, s->pos.z) || s->kind == "station") continue;
    WayStone c = *s;
    wayFitGate(*w, c);
    if (c.side != s->side || c.size != s->size || std::fabs(c.floor - s->floor) > 0.01f) { *s = c; if (netRec(lv).contains(s->id)) wayRegister(lv, *s); }
  }
  const int cost = hopCost(lv, p, b);
  if (!p.creative() && p.level < cost) return fail("You need " + std::to_string(cost) + " level" + (cost > 1 ? "s" : "") + " of experience to go that far");
  if (!p.creative()) p.level = std::max(0, p.level - cost);
  for (const std::string& id : {hereId, toId}) for (std::string k = wayGateAt(lv, id); !k.empty(); k = wayGateAt(lv, id)) wayCloseGate(lv, k);
  glm::dvec3 pa, pb; float ya, yb;
  wayGateSpot(a, pa, ya); wayGateSpot(b, pb, yb);
  // both ends the smaller of the two (each window shows the other's whole opening)
  const int gs = std::max(a.size, b.size);
  { WayStone a2 = a, b2 = b; a2.size = b2.size = gs; wayGateSpot(a2, pa, ya); wayGateSpot(b2, pb, yb); }
  gateRec(lv)[hereId] = {{"a", hereId}, {"b", toId}, {"ra", a.realm}, {"pa", {pa.x, pa.y, pa.z}}, {"ya", ya}, {"rb", b.realm}, {"pb", {pb.x, pb.y, pb.z}}, {"yb", yb}, {"gs", gs},
                         {"by", p.name}, {"an", a.name}, {"bn", b.name}};   // (its idle time is the system's own, not sent)
  gateFx(lv, a.realm, pa, true, wayGateDims(gs).y);
  gateFx(lv, b.realm, pb, true, wayGateDims(gs).y);
  toast(lv, p, "The gate opens to " + noA(b.name), "good");
  if (lv.events) lv.events->emit("wayGate", json::array({p.name, hereId, toId, a.realm, b.realm}));
  DQ_LOG("waystone gate %s (realm %d) -> %s (realm %d) by %s", hereId.c_str(), a.realm, toId.c_str(), b.realm, p.name.c_str());
  return true;
}

// ---------------------------------------------------------------------------------------------------- the ship comes along
namespace { WayShipHook& shipHook() { static WayShipHook h; return h; } }
void setWayShipHook(WayShipHook h) { shipHook() = std::move(h); }

bool wayShipFollow(Level& lv, Player& p, const WayStone& to, std::string* said) {
  std::string w;
  auto out = [&](bool moved, const std::string& m) { if (said) *said = m; if (!m.empty()) toast(lv, p, m, moved ? "good" : ""); return moved; };
  if (lv.isRemote() || to.realm == REALM_SHIP) return false;   // (aboard it already)
  if (shipHook() && shipHook()(lv, p, to, w)) return out(true, w);   // (their own ship: a traveller's)
  if (!lv.info.data.is_object() || !lv.info.data.contains("ship") || !lv.info.data["ship"].is_object()) return false;   // (no ship in this world)
  const bool station = isStationRealm(to.realm);
  const bool world = to.realm == REALM_MAIN ? to.place == "home" : bodyOfRealm(to.realm) != nullptr;
  if (!station && !world) return out(false, "Your ship can't follow you there: it stays where it is");
  for (Player* o : levelPlayers(lv, true)) if (o != &p && o->realm == REALM_SHIP && !o->dead) return out(false, "Your ship stays where it is: " + o->name + " is aboard");
  if (!shipFlyable(lv, &w)) return out(false, "Your ship stays where it is: " + w);
  const glm::dvec3 here = glm::dvec3(to.pos) + glm::dvec3(0.5, 0, 0.5);
  if (station) {
    if (shipOrbitKey(lv) == to.place && shipPoseOf(lv).mode == FlyMode::Orbit) return false;   // (docked there already)
    json& rec = lv.info.data["ship"];
    rec["orbit"] = to.place; rec.erase("travel");
    shipFlightToOrbit(lv);   // (docked: on the build pad, sim/ship_workshop.h)
    galaxyMarkVisited(objAt(lv.info.data, "galaxy"), wayStarOfPlace(lv, to.place), lv.info.day);
    DQ_LOG("waystone hop: the ship docks at %s with %s", to.place.c_str(), p.name.c_str());
    return out(true, "Your ship came with you: it's docked on the pad");
  }
  // a world: already standing (or coming down) in it near the stone, it stays; else it comes down by the stone, out in front of
  // it where the gate isn't (the landing finder spirals out from there to a flat clear spot)
  const ShipPose& s = shipPoseOf(lv);
  if ((s.mode == FlyMode::Landed || s.mode == FlyMode::Air) && s.realm == to.realm && glm::length(glm::dvec2(s.p.x - here.x, s.p.z - here.z)) < 160) return false;
  const vec3 f = wayFront(to.facing);
  const glm::dvec3 at = here + glm::dvec3(f.x, 0, f.z) * 26.0;
  if (!shipFlightTouchdown(lv, to.place, at.x, at.z, true, &w)) return out(false, "Your ship can't follow you there: " + w);
  galaxyMarkVisited(objAt(lv.info.data, "galaxy"), wayStarOfPlace(lv, to.place), lv.info.day);
  DQ_LOG("waystone hop: the ship comes down at %s (%.0f, %.0f) with %s", to.place.c_str(), at.x, at.z, p.name.c_str());
  return out(true, "Your ship came with you: it's coming down by the waystone");
}

// ---------------------------------------------------------------------------------------------------- refits
std::vector<WayStone> wayShipStones(Level& lv) {
  std::vector<WayStone> out;
  for (auto& [id, r] : netRec(lv).items()) if (r.is_object() && r.value("r", 0) == REALM_SHIP) out.push_back(fromJson(id, r));
  return out;
}

void wayAfterShipRefit(Level& lv, const std::vector<WayStone>& before, int z0, int dz) {
  if (before.empty() || lv.isRemote()) return;
  World& w = lv.world(REALM_SHIP);
  const Registry& R = reg();
  auto tell = [&](const WayStone& s, const std::string& m) {
    for (Player* p : levelPlayers(lv, true)) if (p->realm == REALM_SHIP || p->name == s.owner) toast(lv, *p, m, "warn");
    DQ_LOG("ship refit: %s: %s", s.id.c_str(), m.c_str());
  };
  auto clearCell = [&](ivec3 q) { const BlockId b = w.getBlock(q.x, q.y, q.z); if (b == stoneBlock() || b == topBlock()) { w.setBlock(q.x, q.y, q.z, AIR, 0, SetFlags::Urgent); w.setBlockEntity(q.x, q.y, q.z, json()); } };
  for (WayStone s : before) {
    // where its row went (a module in: the rows aft of it moved aft; out: moved fore, the module's own rows gone)
    ivec3 q = s.pos;
    if (dz > 0 && s.pos.z >= z0) q.z += dz;
    if (dz < 0 && s.pos.z >= z0) q.z += dz;
    const bool lostRow = dz < 0 && s.pos.z >= z0 + dz && s.pos.z < z0;
    json* e = w.blockEntity(q.x, q.y, q.z);
    const bool standing = !lostRow && w.getBlock(q.x, q.y, q.z) == stoneBlock() && e && e->is_object() && e->value("wayId", std::string()) == s.id;
    for (std::string k = wayGateAt(lv, s.id); !k.empty(); k = wayGateAt(lv, s.id)) wayCloseGate(lv, k);   // (its gate's ends were where it stood)
    if (standing) {
      if (w.getBlock(q.x, q.y + 1, q.z) != topBlock()) wayGrowTop(w, q.x, q.y, q.z);
      WayStone n = s; n.pos = q;
      if (w.getBlock(q.x, q.y + 1, q.z) == topBlock() && wayFitGate(w, n)) {
        wayRegister(lv, n);
        if (q != s.pos) DQ_LOG("ship refit: %s moved with its row to %d %d %d", s.id.c_str(), q.x, q.y, q.z);
        continue;
      }
    }
    // its cell taken, or no room left for its gate: set down again nearby, else back to its owner
    clearCell(q); clearCell(q + ivec3(0, 1, 0)); clearCell(s.pos); clearCell(s.pos + ivec3(0, 1, 0));
    netRec(lv).erase(s.id);   // (out of the spacing check while a new spot is found)
    float best = 1e9f; ivec3 at(0); int facing = s.facing;
    for (int dy = -2; dy <= 2; dy++) for (int dzz = -14; dzz <= 14; dzz++) for (int dx = -14; dx <= 14; dx++) {
      const ivec3 c = q + ivec3(dx, dy, dzz);
      const float d = std::sqrt((float)(dx * dx + dzz * dzz)) + std::abs(dy) * 2.f;
      if (d >= best) continue;
      const BlockId a = w.getBlock(c.x, c.y, c.z), b = w.getBlock(c.x, c.y + 1, c.z), fl = w.getBlock(c.x, c.y - 1, c.z);
      if ((a && !R.tReplaceable[a]) || (b && !R.tReplaceable[b]) || !fl || !R.tSolid[fl]) continue;
      for (int k = 0; k < 4; k++) {
        const int f = (s.facing + k) & 3;
        if (!canPlaceAt(lv, REALM_SHIP, c, f).empty()) continue;
        best = d; at = c; facing = f; break;
      }
    }
    if (best < 1e8f) {
      w.setBlock(at.x, at.y, at.z, stoneBlock(), (u8)facing, SetFlags::Urgent);
      w.setBlock(at.x, at.y + 1, at.z, topBlock(), (u8)facing, SetFlags::Urgent);
      w.setBlockEntity(at.x, at.y, at.z, {{"type", "waystone"}, {"wayId", s.id}, {"name", s.name}});
      WayStone n = s; n.pos = at; n.facing = facing;
      wayFitGate(w, n);
      wayRegister(lv, n);
      tell(s, "The refit needed the ship's waystone's spot: it stands " + std::to_string((int)std::lround(best)) + " blocks from there now");
      continue;
    }
    wayForget(lv, s.id);
    bool given = false;
    for (Player* p : levelPlayers(lv, true)) if (p->name == s.owner && !p->ghost) { giveOrDrop(lv, *p, ItemStack("waystone", 1)); given = true; break; }
    if (!given) dropItem(lv, REALM_SHIP, ItemStack("waystone", 1), vec3(q) + vec3(0.5f, 0.5f, 0.5f));
    tell(s, given ? std::string("The refit left no room aboard for the ship's waystone: it's back in your bag") : std::string("The refit left no room aboard for the ship's waystone: it lies where it stood"));
  }
}

void wayOpenOrSend(Level& lv, Player& p, const std::string& hereId, const std::string& toId) {
  if (lv.isRemote()) { contentAction(lv, p, "way", {{"op", "open"}, {"here", hereId}, {"to", toId}}); return; }
  wayOpenGate(lv, p, hereId, toId);
}
void wayCloseOrSend(Level& lv, Player& p, const std::string& hereId) {
  if (lv.isRemote()) { contentAction(lv, p, "way", {{"op", "close"}, {"here", hereId}}); return; }
  const std::string k = wayGateAt(lv, hereId);
  if (!k.empty()) { wayCloseGate(lv, k); toast(lv, p, "The gate closes"); }
}

// ---------------------------------------------------------------------------------------------------- the system
void wayNetAction(Level& lv, Player& p, const json& a);   // (sim/content.cpp: a guest's ask)
void wayNetAction(Level& lv, Player& p, const json& a) {
  if (!a.is_object()) return;
  const std::string op = a.value("op", std::string()), here = a.value("here", std::string());
  if (op == "open" && a.contains("to") && a["to"].is_string()) {
    WayStone to;
    if (wayStone(lv, a["to"].get<std::string>(), to, &p) && !wayKnows(p, to.id)) wayLearn(lv, p, to, true);   // (their game knew it: their bags reach us late)
    wayOpenGate(lv, p, here, a["to"].get<std::string>());
  } else if (op == "close") {
    WayStone s;
    if (wayStone(lv, here, s, &p) && s.realm == p.realm && glm::distance(footOf(s), p.pos) < WAY_REACH + 2) { const std::string k = wayGateAt(lv, here); if (!k.empty()) wayCloseGate(lv, k); }
  }
}

namespace {

class WayNetSystem : public LevelSystem {
public:
  explicit WayNetSystem(Level& l) : lv(l) {}
  ~WayNetSystem() override = default;
  const char* name() const override { return "waynet"; }

  void tick(Level& l, double dt) override {
    applyGates(l);
    if (l.isRemote()) { learnStations(l, true); return; }
    hops(l);
    // the gates: kept open while anyone is near either end
    std::vector<std::string> close;
    for (auto& [k, g] : gateRec(l).items()) {
      if (!g.is_object()) { close.push_back(k); continue; }
      bool near = false;
      for (Player* p : levelPlayers(l, true)) {
        for (const char* e : {"a", "b"}) {
          const int r = g.value(std::string("r") + e, 0);
          const json& P = g.value(std::string("p") + e, json());
          if (p->realm != r || !P.is_array() || P.size() != 3) continue;
          if (glm::distance(p->pos, vec3(P[0].get<float>(), P[1].get<float>(), P[2].get<float>())) < WAY_GATE_NEAR) near = true;
        }
      }
      auto it = idle.find(k);
      float& t = it == idle.end() ? (idle[k] = WAY_GATE_IDLE) : it->second;
      t = near ? WAY_GATE_IDLE : t - (float)dt;
      if (t <= 0) close.push_back(k);
    }
    for (auto& k : close) wayCloseGate(l, k);
    for (auto it = idle.begin(); it != idle.end();) it = gateRec(l).contains(it->first) ? std::next(it) : idle.erase(it);
    if ((scanT -= dt) > 0) return;
    scanT = 1.0;
    learnStations(l, false);
    // stones broken (their cell loaded and no stone there) leave the network; a station's own is put back
    std::vector<std::string> gone;
    for (auto& [id, r] : netRec(l).items()) {
      if (!r.is_object()) { gone.push_back(id); continue; }
      const WayStone s = fromJson(id, r);
      World* w = l.worldIfOpen(s.realm);
      if (!w || !w->isLoaded(s.pos.x, s.pos.y, s.pos.z)) continue;
      if (w->getBlock(s.pos.x, s.pos.y, s.pos.z) != stoneBlock()) gone.push_back(id);
    }
    for (auto& id : gone) { DQ_LOG("waystone %s is gone", id.c_str()); wayForget(l, id); }
    for (auto& [r, w] : l.allRealms()) {
      WayStone s;
      if (!wayStationStone(l, r, s) || !w->isLoaded(s.pos.x, s.pos.y, s.pos.z) || w->getBlock(s.pos.x, s.pos.y, s.pos.z) == stoneBlock()) continue;
      const BlockId here = w->getBlock(s.pos.x, s.pos.y, s.pos.z), above = w->getBlock(s.pos.x, s.pos.y + 1, s.pos.z);
      if ((here && !reg().tReplaceable[here]) || (above && !reg().tReplaceable[above])) continue;
      w->setBlock(s.pos.x, s.pos.y, s.pos.z, stoneBlock(), (u8)s.facing);   // (a station saved before it had one)
      w->setBlock(s.pos.x, s.pos.y + 1, s.pos.z, topBlock(), (u8)s.facing);
      w->setBlockEntity(s.pos.x, s.pos.y, s.pos.z, {{"type", "waystone"}, {"station", true}, {"name", s.name}});
    }
  }

private:
  Level& lv;
  double scanT = 0;
  std::map<std::string, std::string> applied;   // virtual portals set up from the gates' record (id -> its record)
  std::map<std::string, float> idle;            // each gate's seconds left with nobody near
  std::map<u32, int> lastRealm;                 // each player's realm as last seen (a hop: it changed at a gate's far end)

  // a player come through a gate into another realm (theirs changed, and they stand at the gate's end there): their ship
  // follows (the host sees a guest's as well as its own players')
  void hops(Level& l) {
    std::map<u32, int> seen;
    for (Player* p : levelPlayers(l, true)) {
      seen[p->id] = p->realm;
      auto it = lastRealm.find(p->id);
      if (it == lastRealm.end() || it->second == p->realm) continue;
      const int from = it->second;
      for (auto& [k, g] : gateRec(l).items()) {
        if (!g.is_object()) continue;
        for (const char* e : {"a", "b"}) {
          const char* o = e[0] == 'a' ? "b" : "a";
          const json& P = g.value(std::string("p") + e, json());
          if (g.value(std::string("r") + e, -1) != p->realm || g.value(std::string("r") + o, -1) != from || !P.is_array() || P.size() != 3) continue;
          if (glm::distance(p->pos, vec3(P[0].get<float>(), P[1].get<float>(), P[2].get<float>())) > 5.f) continue;
          WayStone to;
          if (!wayStone(l, g.value(e, std::string()), to, p)) continue;
          if (l.events) l.events->emit("wayHop", json::array({p->name, from, p->realm, to.id}));
          wayShipFollow(l, *p, to);
          goto next;
        }
      }
      next:;
    }
    lastRealm = std::move(seen);
  }

  // a station's waystone is in your network the first time you're aboard it (and in the world's)
  void learnStations(Level& l, bool remote) {
    for (Player* p : levelPlayers(l, !remote)) {
      if (!isStationRealm(p->realm)) continue;
      WayStone s;
      if (!wayStationStone(l, p->realm, s)) continue;
      if (!remote && !netRec(l).contains(s.id)) wayRegister(l, s);
      if (!wayKnows(*p, s.id)) wayLearn(l, *p, s, remote);
    }
  }

  // the gates' record as true portals (both games: a guest's from the host's record)
  void applyGates(Level& l) {
    PortalSystem* ps = portalSystem(l);
    if (!ps) return;
    std::set<std::string> now;
    for (auto& [k, g] : gateRec(l).items()) {
      if (!g.is_object()) continue;
      const std::string sig = g.value("a", std::string()) + "|" + g.value("b", std::string()) + "|" + g.value("pa", json()).dump() + g.value("pb", json()).dump() +
                              std::to_string(g.value("ra", 0)) + "," + std::to_string(g.value("rb", 0)) + "," + std::to_string(g.value("gs", 0));
      for (int end = 0; end < 2; end++) {
        const std::string id = "way:" + k + (end ? "<" : ">");
        now.insert(id);
        if (applied.count(id) && applied[id] == sig) continue;
        auto P = [](const json& a) { return a.is_array() && a.size() == 3 ? glm::dvec3(a[0].get<double>(), a[1].get<double>(), a[2].get<double>()) : glm::dvec3(0); };
        const char* me = end ? "b" : "a"; const char* far = end ? "a" : "b";
        VirtualPortal v;
        v.realm = g.value(std::string("r") + me, 0); v.bottom = P(g.value(std::string("p") + me, json())); v.yaw = g.value(std::string("y") + me, 0.f);
        v.destRealm = g.value(std::string("r") + far, 0); v.destBottom = P(g.value(std::string("p") + far, json())); v.destYaw = g.value(std::string("y") + far, 0.f);
        const vec2 dims = wayGateDims(g.value("gs", 0));
        v.w = dims.x; v.h = dims.y; v.walk = true; v.torn = false; v.round = true;
        v.rim = vec3(0.6f, 0.9f, 1.0f);
        ps->setVirtual(id, v);
        applied[id] = sig;
        l.world(v.destRealm);   // (the far realm open: its land streams in for the window)
      }
    }
    for (auto it = applied.begin(); it != applied.end();) {
      if (now.count(it->first)) { ++it; continue; }
      ps->removeVirtual(it->first);
      it = applied.erase(it);
    }
  }
};

// /way: the network for testing and for anyone with the world's commands
std::string wayCommand(CommandSource& src, const std::vector<std::string>& args) {
  Level* lvp = src.level; Player* p = src.player;
  if (!lvp || !p) return "Only a player can use that";
  Level& lv = *lvp;
  const std::string sub = args.empty() ? "list" : args[0];
  // the stone nearest you (within reach)
  auto nearest = [&](WayStone& out) {
    float best = 1e9f; bool got = false;
    const float reach = sub == "front" || sub == "list" ? 96.f : 24.f;   // (front: walk up to the nearest in sight; the rest: the one you're by)
    auto consider = [&](const WayStone& s) { const float d = glm::distance(footOf(s), p->pos); if (s.realm == p->realm && d < best && d < reach) { best = d; out = s; got = true; } };
    for (auto& [id, r] : netRec(lv).items()) if (r.is_object()) consider(fromJson(id, r));
    WayStone st; if (wayStationStone(lv, p->realm, st)) consider(st);
    if (lv.info.data.contains("waystones") && lv.info.data["waystones"].is_object())
      for (auto& [id, r] : lv.info.data["waystones"].items()) { WayStone s; if (wayStone(lv, id, s, p)) consider(s); }
    return got;
  };
  WayStone here; const bool atOne = nearest(here);
  if (sub == "list") {
    std::string out = atOne ? "At " + here.name + " [" + wayAddressText(wayAddress(lv, here)) + "]" : std::string("No waystone near");
    int i = 0;
    for (const WayDest& d : wayDests(lv, *p, atOne ? here.id : std::string())) {
      out += "\n" + std::to_string(++i) + ". " + d.s.name + " (" + d.placeTitle + ", " + d.starTitle + (d.ly > 0 ? ", " + std::to_string((int)std::lround(d.ly)) + " ly" : "") +
             (d.blocks >= 0 ? ", " + std::to_string((int)d.blocks) + " blocks" : "") + (d.cost ? ", " + std::to_string(d.cost) + " levels" : "") + ") " + d.s.id;
    }
    return out;
  }
  if (sub == "place") {   // a waystone set down near you, facing you: the nearest spot before you with room for it and its gate
    World& w = lv.world(p->realm);
    const Registry& R = reg();
    const vec3 look(-std::sin(p->yaw), 0, -std::cos(p->yaw));
    std::string why = "No room near you for a waystone and its gate";
    float best = 1e9f; ivec3 at(0); int facing = 0;
    const ivec3 me(ifloor(p->pos.x), ifloor(p->pos.y + 0.01f), ifloor(p->pos.z));
    for (int dy = -2; dy <= 2; dy++) for (int dz = -10; dz <= 10; dz++) for (int dx = -10; dx <= 10; dx++) {
      const ivec3 q = me + ivec3(dx, dy, dz);
      const vec3 to = vec3(q) + vec3(0.5f, 0, 0.5f) - p->pos;
      const float d = glm::length(vec2(to.x, to.z));
      if (d < 2.f) continue;
      const float behind = glm::dot(glm::normalize(vec3(to.x, 0, to.z)), look) < 0.3f ? 5.f : 0.f;   // (before you sooner than behind)
      const BlockId a = w.getBlock(q.x, q.y, q.z), b = w.getBlock(q.x, q.y + 1, q.z), fl = w.getBlock(q.x, q.y - 1, q.z);
      if ((a && !R.tReplaceable[a]) || (b && !R.tReplaceable[b]) || !fl || !R.tSolid[fl]) continue;
      const int f0 = std::fabs(to.x) > std::fabs(to.z) ? (to.x > 0 ? 1 : 3) : (to.z > 0 ? 0 : 2);   // (its front toward you, else any way)
      for (int k = 0; k < 4; k++) {
        const int f = (f0 + k) & 3;
        const float score = d + std::abs(dy) * 2.f + (k ? 6.f : 0.f) + behind;
        if (score >= best) continue;
        const std::string e = wayCanPlace(lv, *p, p->realm, q, f);
        if (!e.empty()) { why = e; continue; }
        best = score; at = q; facing = f;
      }
    }
    if (best > 1e8f) return why;
    w.setBlock(at.x, at.y, at.z, stoneBlock(), (u8)facing);
    w.setBlock(at.x, at.y + 1, at.z, topBlock(), (u8)facing);
    const std::string e = wayPlaced(lv, *p, at);
    WayStone s; wayStone(lv, wayStoneId(p->realm, at), s, p);
    return e.empty() ? "A waystone set down at " + std::to_string(at.x) + " " + std::to_string(at.y) + " " + std::to_string(at.z) + " (its gate " + (s.side == 0 ? "before it" : s.side > 0 ? "on its right" : "on its left") + (s.size ? ", compact)" : ")") : e;
  }
  if (sub == "faceship") {   // turn to the world's ship where it stands in this world (playtests: the ship come along)
    const ShipPose& sp = shipPoseOf(lv);
    if ((sp.mode != FlyMode::Landed && sp.mode != FlyMode::Air) || sp.realm != p->realm) return "The ship isn't in this world";
    const glm::dvec3 d = sp.p - glm::dvec3(p->pos);
    p->yaw = (float)std::atan2(-d.x, -d.z); p->pitch = (float)std::atan2(d.y + 4, std::hypot(d.x, d.z)) * 0.5f;
    return "Facing the ship, " + std::to_string((int)std::hypot(d.x, d.z)) + " blocks off (" + (sp.mode == FlyMode::Landed ? "landed" : "coming down") + ")";
  }
  if (!atOne) return "No waystone near";
  if (sub == "open" && args.size() >= 2) {
    const auto D = wayDests(lv, *p, here.id);
    const WayDest* pick = nullptr;
    const int n = std::atoi(args[1].c_str());
    if (n >= 1 && n <= (int)D.size()) pick = &D[(size_t)n - 1];
    std::string want = args[1]; for (size_t i = 2; i < args.size(); i++) want += " " + args[i];
    for (const WayDest& d : D) if (!pick && (d.s.id == want || d.s.place == want || d.s.name.find(want) != std::string::npos)) pick = &d;
    if (!pick) return "No such waystone in your network";
    std::string why;
    if (!wayOpenGate(lv, *p, here.id, pick->s.id, &why)) return why;
    return "The gate opens to " + pick->s.name;
  }
  if (sub == "close") { wayCloseOrSend(lv, *p, here.id); return "Closed"; }
  if (sub == "approach") {   // stand before the open gate here, looking into it (playtests)
    const std::string k = wayGateAt(lv, here.id);
    if (k.empty()) return "No gate open here";
    glm::dvec3 b; float yaw; wayGateSpot(here, b, yaw);
    const vec3 n(std::sin(yaw), 0, std::cos(yaw));
    const float want = args.size() >= 2 ? (float)std::atof(args[1].c_str()) : 3.f;
    // as far back as asked, short of anything in the way (aboard a ship there's little room)
    World& w = lv.world(p->realm);
    float back = 1.2f;
    for (float d = 1.2f; d <= want + 1e-3f; d += 0.2f) {
      const vec3 q = vec3(b) + n * d;
      bool clear = true;
      for (int y = ifloor(b.y); y <= ifloor(b.y) + 1; y++) { const BlockId id = w.getBlock(ifloor(q.x), y, ifloor(q.z)); if (id && reg().tSolid[id] && !reg().tReplaceable[id]) clear = false; }
      if (!clear) break;
      back = d;
    }
    p->pos = vec3(b) + n * back;
    { const float g = groundAt(w, p->pos.x, p->pos.z, (float)b.y); if (std::isfinite(g)) p->pos.y = g + 0.02f; }   // (on the ground there, nearest the gate's foot)
    p->prevPos = p->pos; p->vel = vec3(0);
    p->yaw = std::atan2(n.x, n.z); p->pitch = -0.05f;
    if (PortalSystem* ps = portalSystem(lv)) ps->forget(p->id);   // (put there, not walked: no crossing on the way)
    return "Before the gate";
  }
  if (sub == "front") {   // stand before the stone, looking at its holo (playtests)
    const vec3 f = wayFront(here.facing);
    p->pos = footOf(here) + f * 1.6f; p->prevPos = p->pos; p->vel = vec3(0);
    p->yaw = std::atan2(f.x, f.z); p->pitch = -0.12f;
    if (PortalSystem* ps = portalSystem(lv)) ps->forget(p->id);
    return "Before " + here.name;
  }
  return "Use: /way list | place | open <n|name> | close | approach [dist] | front | faceship";
}

}  // namespace

void registerWayNet() {
  registerLevelSystem([](Level& lv) -> std::shared_ptr<LevelSystem> { return std::make_shared<WayNetSystem>(lv); });
  registerChatCommand("way", "the waystones' network: your list, a gate opened, one set down", wayCommand, true, "/way list | place | open <n|name> | close | approach | front");
}

} // namespace dq
