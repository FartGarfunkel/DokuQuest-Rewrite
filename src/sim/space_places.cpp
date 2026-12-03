// sim/space_places.cpp — see space_places.h
#include "sim/space_places.h"
#include "sim/derelict.h"
#include "sim/space_traffic.h"
#include "sim/ship_damage.h"
#include "sim/system_model.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/ship.h"
#include "sim/content.h"
#include "sim/multitool.h"
#include "sim/ship_salvage.h"
#include "sim/ship_hold.h"
#include "sim/station_traffic.h"
#include "core/tech_modules.h"
#include "core/registry.h"
#include "gen/space_bodies.h"
#include "gen/galaxy.h"
#include "common/seeds.h"
#include "world/dims.h"
#include <map>
#include <mutex>

namespace dq {

namespace {
const json& sub(const json& j, const char* k) { static const json none; return j.is_object() && j.contains(k) ? j[k] : none; }
double num(const json& j, const char* k, double d) { return j.is_object() && j.contains(k) && j[k].is_number() ? j[k].get<double>() : d; }
std::pair<double, double> range2(const json& j, double a, double b) { return j.is_array() && j.size() >= 2 ? std::make_pair(j[0].get<double>(), j[1].get<double>()) : std::make_pair(a, b); }

std::mutex g_mu;
std::map<std::pair<i32, std::string>, std::vector<SpacePlace>> g_places;
std::map<std::string, std::vector<Rock>> g_rocks;   // (by field key and seed)

std::string worldName(const std::string& key) {
  if (key == "home") return "the home world";
  const BodyCard* b = bodyCard(key);
  return b ? b->name : key;
}

std::vector<SpacePlace> makePlaces(const std::string& systemKey, i32 worldSeed) {
  std::vector<SpacePlace> out;
  const json& D = spacePlacesData();
  const json& AS = sub(D, "asteroids");
  const json& DR = sub(D, "derelict");
  const bool home = systemKey.empty() || systemKey == "home";
  const SystemModel* S = systemByKey(home ? std::string("home") : systemKey);
  const StarSystem* st = home ? nullptr : starSystem(systemKey);
  if (!S || (!home && !st)) return out;
  // its worlds, in order (the home system: the home world first)
  std::vector<std::string> worlds;
  if (home) { worlds.push_back("home"); for (const BodyCard& b : bodyCards()) worlds.push_back(b.key); }
  else worlds = st->worlds;
  auto radiusOf = [&](const std::string& w) { const int i = S->find(w); return i >= 0 ? S->bodies[i].radius * SPACE_BLOCKS_PER_UNIT : 1000.0; };
  const std::string sys = home ? std::string("home") : systemKey;
  SeedStream r(seeds::child(seeds::child(seeds::root(worldSeed), seeds::hashStr(sys), Purpose::System), 1, Purpose::SpacePlace));
  // rare rocks in this system? (by its star's colour)
  const std::string cls = home ? std::string("amber") : st->cls;
  const bool rareSys = r.chance(num(sub(AS, "rareSystem"), cls.c_str(), 0.01));
  const double ff = num(AS, "fieldFrom", 15000), ft = num(AS, "fieldTo", 32000);
  auto upDir = [&](double ylo, double yhi) {
    const double a = r.f() * 6.283185307, y = r.range(ylo, yhi), h = std::sqrt(std::max(0.0, 1 - y * y));
    return glm::dvec3(std::cos(a) * h, y, std::sin(a) * h);
  };
  int n = 0;
  for (size_t i = 0; i < worlds.size(); i++) {
    const bool has = i == 0 || r.chance(0.7);
    const u64 fs = r.next();
    const glm::dvec3 dir = upDir(0.15, 0.8);
    const double dist = radiusOf(worlds[i]) + r.range(ff, ft);
    const bool fuelRich = r.chance(num(AS, "fuelRichField", 0.25));
    const double ru = r.f();
    if (!has) continue;
    SpacePlace p;
    p.kind = 'f'; p.index = n; p.key = spaceFieldKey(sys, n++); p.system = sys; p.body = worlds[i];
    p.at = dir * dist;
    p.field.key = p.key; p.field.seed = fs; p.field.centre = p.at; p.field.worldRadius = radiusOf(worlds[i]); p.field.fuelRich = fuelRich;
    p.field.rares = rareSys ? (ru < num(AS, "someRares", 0.2) ? 1 : ru < num(AS, "lotsOfRares", 0.9) ? 2 : 0) : 0;
    p.name = "the rocks off " + worldName(worlds[i]);
    p.about = std::string("an asteroid field") + (fuelRich ? ", rich in fuel rocks" : "") + (p.field.rares >= 2 ? ", rare rocks thick in it" : p.field.rares ? ", rare rocks in it" : "") +
              ": the ship parks among the rocks; mine them with your multitool's beam from outside";
    out.push_back(p);
  }
  // a derelict freighter (the home system's always: the first the ship finds)
  const double odds = home ? 1.0 : num(sub(DR, "odds"), st->people.c_str(), 0.5);
  const u64 ds = r.next();
  const double du = r.f();
  if (du < odds && !worlds.empty()) {
    SpacePlace p;
    p.kind = 'd'; p.key = derelictKey(sys); p.system = sys;
    SeedStream q(ds);
    p.body = home ? std::string("home") : worlds[(size_t)q.rangeInt(0, (int)worlds.size() - 1)];
    const auto [d0, d1] = range2(sub(DR, "fromWorld"), 18000, 30000);
    const double a = q.f() * 6.283185307, y = q.range(0.1, 0.7), h = std::sqrt(1 - y * y);
    p.at = glm::dvec3(std::cos(a) * h, y, std::sin(a) * h) * (radiusOf(p.body) + q.range(d0, d1));
    p.seed = q.next();
    std::vector<std::string> L;
    for (auto& [k, v] : sub(DR, "layouts").items()) L.push_back(k);
    if (!L.empty()) p.layout = L[(size_t)q.rangeInt(0, (int)L.size() - 1)];
    p.yaw = (float)(q.f() * 6.283185307);
    p.name = "a derelict freighter off " + worldName(p.body);
    p.about = "a freighter adrift, dark and cold, its crew long gone: the teleporter can put you aboard its hangar";
    out.push_back(p);
  }
  return out;
}

std::string minedKey(const std::string& field) { return field; }
const json& minedOf(const LevelInfo& info, const std::string& field) {
  static const json none;
  const json& sp = sub(info.data, "spaceplaces");
  const json& m = sub(sp, "mined");
  return sub(m, field.c_str());
}

// the host's count of a beam on each rock (by level, field and rock)
std::map<std::tuple<const void*, std::string, int>, std::pair<float, double>> g_beam;   // -> (progress, when last beamed)
}  // namespace

std::vector<SpacePlace> systemSpacePlaces(const std::string& systemKey, i32 worldSeed) {
  const std::string k = systemKey.empty() ? std::string("home") : systemKey;
  {
    std::lock_guard<std::mutex> lk(g_mu);
    auto it = g_places.find({worldSeed, k});
    if (it != g_places.end()) return it->second;
  }
  std::vector<SpacePlace> P = makePlaces(k, worldSeed);
  std::lock_guard<std::mutex> lk(g_mu);
  return g_places.emplace(std::make_pair(worldSeed, k), std::move(P)).first->second;   // (made once: pointers into it stay good)
}

const SpacePlace* spacePlace(const std::string& key, i32 worldSeed) {
  SpacePlaceKey pk;
  if (!parseSpacePlace(key, pk)) return nullptr;
  bool made;
  { std::lock_guard<std::mutex> lk(g_mu); made = g_places.count({worldSeed, pk.system}) > 0; }
  if (!made) systemSpacePlaces(pk.system, worldSeed);
  std::lock_guard<std::mutex> lk(g_mu);
  auto it = g_places.find({worldSeed, pk.system});
  if (it == g_places.end()) return nullptr;
  for (const SpacePlace& p : it->second) if (p.key == key) return &p;
  return nullptr;
}

bool spacePlacePosition(const LevelInfo& info, const std::string& key, glm::dvec3& pos, glm::dmat3* frame, double ahead) {
  const SpacePlace* P = spacePlace(key, (i32)info.seed);
  if (!P) return false;
  glm::dvec3 c; glm::dmat3 M; double r = 0;
  if (!placeSkyFrame(info, P->body, c, M, r, ahead)) return false;
  const glm::dmat3 Mt = glm::transpose(M);   // (the land's sky -> the system's frame)
  pos = c + Mt * (spacePlaceAt(info, *P) / SPACE_BLOCKS_PER_UNIT);
  if (frame) *frame = Mt;
  return true;
}

glm::dvec3 spacePlaceAt(const LevelInfo& info, const SpacePlace& P) {
  if (info.data.is_object() && info.data.contains("spaceplaces") && info.data["spaceplaces"].is_object()) {
    const json& M = info.data["spaceplaces"];
    if (M.contains("moved") && M["moved"].is_object() && M["moved"].contains(P.key)) {
      const json& a = M["moved"][P.key];
      if (a.is_array() && a.size() == 3) return glm::dvec3(a[0].get<double>(), a[1].get<double>(), a[2].get<double>());
    }
  }
  return P.at;
}
void spacePlaceMove(LevelInfo& info, const std::string& key, glm::dvec3 at) {
  if (!info.data.is_object()) info.data = json::object();
  json& M = info.data["spaceplaces"];
  if (!M.is_object()) M = json::object();
  M["moved"][key] = json::array({at.x, at.y, at.z});
}

bool spacePlaceSkyTurn(const LevelInfo& info, const std::string& key, SkyTurn& out, std::string& body) {
  const SpacePlace* P = spacePlace(key, (i32)info.seed);
  if (!P) return false;
  glm::dvec3 pos;
  if (!spacePlacePosition(info, key, pos)) return false;
  out.eye = pos; out.frame = glm::dmat3(1);   // (the sky's axes: its world's land axes, the frame the place keeps)
  body = P->body;
  return true;
}

const std::vector<Rock>& spaceFieldRocks(const SpacePlace& f) {
  static const std::vector<Rock> none;
  if (f.kind != 'f') return none;
  const std::string id = f.key + "#" + std::to_string(f.field.seed);
  {
    std::lock_guard<std::mutex> lk(g_mu);
    auto it = g_rocks.find(id);
    if (it != g_rocks.end()) return it->second;
  }
  std::vector<Rock> R = fieldRocks(f.field);
  std::lock_guard<std::mutex> lk(g_mu);
  auto it = g_rocks.find(id);
  if (it != g_rocks.end()) return it->second;
  return g_rocks[id] = std::move(R);
}

bool rockMined(const LevelInfo& info, const std::string& field, int rock) {
  const json& m = minedOf(info, field);
  const std::string k = std::to_string(rock);
  if (!m.is_object() || !m.contains(k) || !m[k].is_number()) return false;
  const double regrow = num(sub(spacePlacesData(), "asteroids"), "regrowSeconds", 1800);
  return stationClock(info) - m[k].get<double>() < regrow;
}
int rocksMined(const LevelInfo& info, const std::string& field) {
  const json& m = minedOf(info, field);
  int n = 0;
  if (m.is_object()) for (auto& [k, v] : m.items()) if (rockMined(info, field, std::atoi(k.c_str()))) n++;
  return n;
}

const SpacePlace* shipField(Level& lv) {
  if (shipInTransit(lv)) return nullptr;
  const SpacePlace* P = spacePlace(shipOrbitKey(lv), (i32)lv.info.seed);
  return P && P->kind == 'f' ? P : nullptr;
}

bool fieldRayRock(Level& lv, vec3 from, vec3 dir, float reach, int& rock, vec3& hit) {
  const SpacePlace* F = shipField(lv);
  if (!F) return false;
  const vec3 mid = shipRealmMiddle(lv);
  const std::vector<Rock>& R = spaceFieldRocks(*F);
  float best = reach; rock = -1;
  for (size_t i = 0; i < R.size(); i++) {
    const Rock& k = R[i];
    const vec3 c = mid + k.at;
    const float rr = k.r * 0.9f;
    const vec3 oc = from - c;
    const float b = glm::dot(oc, dir), cc = glm::dot(oc, oc) - rr * rr;
    if (cc > 0 && b > 0) continue;
    const float disc = b * b - cc;
    if (disc < 0) continue;
    const float t = std::max(0.f, -b - std::sqrt(disc));
    if (t < best && !rockMined(lv.info, F->key, (int)i)) { best = t; rock = (int)i; }
  }
  if (rock < 0) return false;
  hit = from + dir * best;
  return true;
}

float spaceRockProgress(Level& lv, const std::string& field, int rock) {
  auto it = g_beam.find({&lv, field, rock});
  return it == g_beam.end() ? 0.f : it->second.first;
}

void spaceRockBeamHost(Level& lv, Player& p, const std::string& field, int rock, float dt) {
  const SpacePlace* F = shipField(lv);
  if (!F || F->key != field || p.realm != REALM_SHIP || dt <= 0) return;
  const std::vector<Rock>& R = spaceFieldRocks(*F);
  if (rock < 0 || rock >= (int)R.size() || rockMined(lv.info, field, rock)) return;
  const Rock& k = R[(size_t)rock];
  const vec3 c = shipRealmMiddle(lv) + k.at, eye = p.pos + vec3(0, p.eye, 0);
  if (glm::distance(eye, c) > k.r + multitoolReach(p, 6.f) + 3.f) return;   // (checked: within the beam's reach)
  const ItemStack& held = p.held();
  const float speed = isMultitool(held) ? multitoolStats(multitoolSpec(held)).speed : 6.f;
  if (!rockMineable(k.kind)) {
    if (lv.fx && (int)(stationClock(lv.info) * 2) % 6 == 0) lv.fx->message(p.id, "Too big to break: a landmark of the field. Its smaller neighbours break.");
    return;
  }
  auto& B = g_beam[{&lv, field, rock}];
  if (stationClock(lv.info) - B.second > 6) B.first = 0;   // (left a while: it cools and the cut closes)
  B.second = stationClock(lv.info);
  B.first += dt / rockBeamSeconds(k.kind, speed);
  const RockLook& L = rockLook(k.kind);
  const vec3 dirTo = glm::normalize(eye - c);
  if (lv.fx && std::fmod(B.first * 37.f, 1.f) < 0.35f) lv.fx->particles("block", c + dirTo * k.r * 0.9f, 2, json{{"tile", L.body[0]}, {"speed", 1.5}, {"grav", 0}});
  if (B.first < 1.f) return;
  // broken: its pieces fly apart, and what it gives goes into the bag
  g_beam.erase({&lv, field, rock});
  json& m = lv.info.data["spaceplaces"]["mined"][field];
  if (!m.is_object()) m = json::object();
  m[std::to_string(rock)] = stationClock(lv.info);
  if (lv.fx) {
    lv.fx->particles("block", c, 40, json{{"tile", L.body[0]}, {"speed", 4.0}, {"grav", 0}});
    if (!L.vein.empty()) lv.fx->particles("block", c, 16, json{{"tile", L.vein[0]}, {"speed", 3.0}, {"grav", 0}});
    lv.fx->sound("explode", c, 64, 0.55f, 1.4f);
  }
  const RockYield y = rockYield(k);
  std::string got;
  for (const auto& [item, n] : y.items) {
    if (!reg().item(item) || n <= 0) continue;
    giveOrDrop(lv, p, ItemStack(item, n));
    got += (got.empty() ? "" : ", ") + std::to_string(n) + " " + reg().item(item)->name;
  }
  u64 gs = seeds::child(k.seed, 9, Purpose::Loot);
  for (const std::string& cat : y.goods) {
    const std::string g = salvageGoodOf(cat, gs++);
    if (g.empty() || !reg().item(g)) continue;
    giveOrDrop(lv, p, ItemStack(g, 1));
    got += (got.empty() ? "" : ", ") + std::string("a ") + reg().item(g)->name;
  }
  if (lv.fx) lv.fx->message(p.id, got.empty() ? "The rock breaks apart: nothing worth keeping in it" : "The rock breaks apart: " + got, "good");
  if (y.locator && lv.fx) lv.fx->message(p.id, "A data shard was in it: it points somewhere (the locators aren't charted yet)", "rare");
}

std::string spaceRockBreakToHold(Level& lv, const std::string& field, int rock, vec3 at) {
  const SpacePlace* F = spacePlace(field, (i32)lv.info.seed);
  if (!F || lv.isRemote()) return "";
  const std::vector<Rock>& R = spaceFieldRocks(*F);
  if (rock < 0 || rock >= (int)R.size() || rockMined(lv.info, field, rock)) return "";
  const Rock& k = R[(size_t)rock];
  json& m = lv.info.data["spaceplaces"]["mined"][field];
  if (!m.is_object()) m = json::object();
  m[std::to_string(rock)] = stationClock(lv.info);
  const RockLook& L = rockLook(k.kind);
  if (lv.fx) {
    FxRealmScope fr(lv, REALM_SHIP);
    lv.fx->particles("block", at, 40, json{{"tile", L.body[0]}, {"speed", 6.0}, {"grav", 0}});
    if (!L.vein.empty()) lv.fx->particles("block", at, 16, json{{"tile", L.vein[0]}, {"speed", 5.0}, {"grav", 0}});
    lv.fx->sound("explode", at, 400, 0.7f, 1.3f);
  }
  const RockYield y = rockYield(k);
  std::string got;
  for (const auto& [item, n] : y.items) {
    if (!reg().item(item) || n <= 0) continue;
    shipHoldPut(lv, ItemStack(item, n));
    got += (got.empty() ? "" : ", ") + std::to_string(n) + " " + reg().item(item)->name;
  }
  u64 gs = seeds::child(k.seed, 9, Purpose::Loot);
  for (const std::string& cat : y.goods) {
    const std::string g = salvageGoodOf(cat, gs++);
    if (g.empty() || !reg().item(g)) continue;
    shipHoldPut(lv, ItemStack(g, 1));
    got += (got.empty() ? "" : ", ") + std::string("a ") + reg().item(g)->name;
  }
  return got;
}

float spaceRockBeam(Level& lv, Player& p, int rock, float dt) {
  const SpacePlace* F = shipField(lv);
  if (!F) return 0;
  if (!lv.isRemote()) { spaceRockBeamHost(lv, p, F->key, rock, dt); return spaceRockProgress(lv, F->key, rock); }
  // a guest: its own count for the look, the beam's time sent to the host a quarter second at a time
  static std::map<std::pair<std::string, int>, std::pair<float, float>> mine;   // (rock -> progress, unsent seconds)
  auto& M = mine[{F->key, rock}];
  const std::vector<Rock>& R = spaceFieldRocks(*F);
  if (rock >= 0 && rock < (int)R.size()) {
    const ItemStack& held = p.held();
    M.first = std::min(1.f, M.first + dt / rockBeamSeconds(R[(size_t)rock].kind, isMultitool(held) ? multitoolStats(multitoolSpec(held)).speed : 6.f));
  }
  M.second += dt;
  if (M.second >= 0.25f) { contentAction(lv, p, "rock", json{{"f", F->key}, {"i", rock}, {"dt", M.second}}); M.second = 0; }
  if (rockMined(lv.info, F->key, rock)) M.first = 0;
  return M.first;
}

void shipTetherRange(Level& lv, float& pull, float& catchAt) {
  pull = 40; catchAt = 64;
  if (shipField(lv)) { pull = 150; catchAt = 200; }   // (parked among rocks: its tractor beam reaches out to them)
}

namespace {
struct SpacePlacesSystem : LevelSystem {
  const char* name() const override { return "space places"; }
  double t = 0;
  void tick(Level& lv, double dt) override {
    t += dt;
    const SpacePlace* F = shipField(lv);
    if (!F) return;
    // a spacewalker meets the rocks: kept to their surfaces (they don't move)
    const vec3 mid = shipRealmMiddle(lv);
    const std::vector<Rock>& R = spaceFieldRocks(*F);
    for (auto& e : lv.entities()) {
      if (!e || e->removed || !e->isPlayer() || e->realm != REALM_SHIP) continue;
      Player& p = *static_cast<Player*>(e.get());
      if (p.ghost) continue;   // (a guest moves its own: its game keeps it out)
      const vec3 c0 = p.pos + vec3(0, p.h * 0.5f, 0);
      if (glm::distance(c0, mid) > 400) continue;
      for (size_t i = 0; i < R.size(); i++) {
        const Rock& k = R[i];
        const vec3 c = mid + k.at;
        const float rr = k.r * 0.88f + 0.5f;
        const vec3 d = c0 - c;
        const float dd = glm::dot(d, d);
        if (dd >= rr * rr || rockMined(lv.info, F->key, (int)i)) continue;
        const float len = std::sqrt(dd);
        const vec3 n = len > 1e-4f ? d / len : vec3(0, 1, 0);
        p.pos += n * (rr - len);
        const float into = glm::dot(p.vel, n);
        if (into < 0) p.vel -= n * into;
      }
    }
    // mined rocks drifting back (their entries cleared once their time is up)
    if (std::fmod(t, 5.0) < dt && !lv.isRemote()) {
      json& sp = lv.info.data["spaceplaces"];
      if (sp.is_object() && sp.contains("mined") && sp["mined"].is_object())
        for (auto& [field, m] : sp["mined"].items()) {
          if (!m.is_object()) continue;
          std::vector<std::string> gone;
          for (auto& [k, v] : m.items()) if (!rockMined(lv.info, field, std::atoi(k.c_str()))) gone.push_back(k);
          for (const std::string& k : gone) m.erase(k);
        }
    }
  }
};
}  // namespace

void registerSpacePlaces() {
  registerLevelSystem([](Level&) -> std::shared_ptr<LevelSystem> { return std::make_shared<SpacePlacesSystem>(); });
  registerDerelicts();   // (sim/derelict.h: its stores' rolls and its hazards)
  registerSpaceTraffic();   // (sim/space_traffic.h: the pirates' raids)
  registerShipDamage();     // (sim/ship_damage.h: the shields coming back, the hull mended docked)
}

} // namespace dq
