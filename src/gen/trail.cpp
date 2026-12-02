// gen/trail.cpp — see trail.h. The plan is a walk: from where a band is entered, hop after hop of a base jump inward,
// each onto a star whose colour is open by then, the last onto a star of the step's own colour; then the well's far mouth,
// a star at the next band's outer edge straight in from the fragment. All of it from hashes of the seed, so the same seed
// walks the same way on every machine.
#include "gen/trail.h"
#include "gen/space_bodies.h"
#include "common/noise.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <mutex>
#include <set>

namespace dq {

namespace {

const char* const STEP_CLS[11] = {"amber", "amber", "amber", "red", "red", "green", "green", "blue", "blue", "violet", "violet"};
const char* const OPENS[11] = {"", "", "ember", "", "verdant", "", "azure", "", "violet", "heart", ""};
const char* const GUARD[11] = {"", "dune_maw", "hollow_mother", "forge_titan", "swarm_mother", "bloom_queen", "geode_choir",
                               "pale_colossus", "lantern_stalker", "starheart_engine", "rift_crowned"};

u32 keyHash(const std::string& s) { u32 h = 2166136261u; for (unsigned char c : s) { h ^= c; h *= 16777619u; } return h; }
double num(const json& o, const char* k, double d) { return o.is_object() && o.contains(k) && o[k].is_number() ? o[k].get<double>() : d; }
double baseLy() { return num(galaxyData().value("hyperdrive", json::object()), "baseLy", 100); }
double homeCoreLy() { return num(galaxyData(), "homeCoreLy", 45000); }
double bandWidth() { return num(galaxyData().value("bands", json::object()), "width", 5000); }

// one band's walk: from `entry`, hop by hop (within `hop` light-years, onto stars open at step k, never onto a star of
// `used`), ending on an open star of the step's colour in band k after at least `minHops` hops. Empty: no way found
std::vector<GalaxyStar> walk(i32 seed, int k, const GalaxyStar& entry, const std::set<std::string>& used, int minHops, int salt) {
  const double hop = baseLy() - 2;   // (a little short of a base jump: the jump's own check never sees a rounding past it)
  std::vector<GalaxyStar> route{entry};
  std::set<std::string> in{entry.key};
  GalaxyStar cur = entry;
  for (int i = 1; i <= minHops + 4; i++) {
    const GalaxyStar* best = nullptr; double bestScore = -1e9;
    const GalaxyStar* fin = nullptr; double finScore = -1e9;
    const auto near = galaxyStarsNear(seed, cur.pos, hop);
    for (const GalaxyStar& c : near) {
      if (c.home || c.centre || in.count(c.key) || used.count(c.key)) continue;
      const double d = glm::distance(c.pos, cur.pos);
      if (d < 25 || d > hop) continue;
      if (galaxyBand(c.coreLy()) != k) continue;
      const bool open = c.nearStar || trailColourStep(c.cls) <= k;   // (the near six: the charts cover them, whatever their colour)
      if (!open) continue;
      const double jitter = hashFloat(seed, (i32)(c.packed ? c.packed : keyHash(c.key)), k * 131 + i, 0x7A11 + salt);
      const double score = (cur.coreLy() - c.coreLy()) / hop + 0.9 * jitter;   // (inward, mostly, wandering a little)
      if (c.packed && c.cls == STEP_CLS[k] && score > finScore) { fin = &c; finScore = score; }
      if (score > bestScore) { best = &c; bestScore = score; }
    }
    if (i >= minHops && fin) { route.push_back(*fin); return route; }
    if (!best) return {};
    route.push_back(*best); in.insert(best->key); cur = *best;
  }
  return {};
}

// the well's far mouth: an open star of a colour open at step k, in band k, near the band's outer edge straight in from
// `from` (from 120 to 400 light-years inside it), the nearest to that spot
bool arrivalFor(i32 seed, int k, const GalaxyStar& from, const std::set<std::string>& used, GalaxyStar& out) {
  const double edge = homeCoreLy() - bandWidth() * (k - 1);
  const double into = 120 + 280 * hashFloat(seed, k, 0xA22, 1);
  glm::dvec3 dir(from.pos.x, 0, from.pos.z);
  dir = glm::length(dir) > 1e-6 ? glm::normalize(dir) : glm::dvec3(0, 0, 1);
  const glm::dvec3 at = dir * (edge - into) + glm::dvec3(0, from.pos.y * 0.5, 0);
  for (double R : {120.0, 250.0, 500.0}) {
    const GalaxyStar* best = nullptr; double bd = 1e18;
    const auto near = galaxyStarsNear(seed, at, R);
    for (const GalaxyStar& c : near) {
      if (!c.packed || c.centre || c.nearStar || used.count(c.key) || galaxyBand(c.coreLy()) != k || trailColourStep(c.cls) > k) continue;
      const double d = glm::distance(c.pos, at);
      if (d < bd) { bd = d; best = &c; }
    }
    if (best) { out = *best; return true; }
  }
  return false;
}

std::mutex g_mu;
std::unique_ptr<TrailPlan> g_pinned;
std::vector<std::unique_ptr<TrailPlan>> g_old;   // (plans pinned before: kept, so a reference handed out never dangles)
std::map<i32, std::unique_ptr<TrailPlan>> g_made;

}  // namespace

const char* trailStepColour(int k) { return STEP_CLS[std::clamp(k, 0, 10)]; }
std::string trailDriveOf(const std::string& cls) { return cls == "red" ? "ember" : cls == "green" ? "verdant" : cls == "blue" ? "azure" : cls == "violet" ? "violet" : ""; }
int trailColourStep(const std::string& cls) { return cls == "red" ? 3 : cls == "green" ? 5 : cls == "blue" ? 7 : cls == "violet" ? 9 : 1; }
const char* trailGuardianOf(int k) { return GUARD[std::clamp(k, 0, 10)]; }
const char* trailOpensOf(int k) { return OPENS[std::clamp(k, 0, 10)]; }
std::string trailDriveName(const std::string& d) {
  return d == "ember" ? "the Ember Drive" : d == "verdant" ? "the Verdant Drive" : d == "azure" ? "the Azure Drive" : d == "violet" ? "the Violet Drive" : d == "heart" ? "the Heart Drive" : "";
}
std::string trailDriveItem(const std::string& d) { return d.empty() ? std::string() : d + "_drive"; }

int TrailPlan::stepOf(const std::string& key) const {
  if (key.empty()) return 0;
  for (const TrailStep& s : steps) if (s.star == key) return s.k;
  return 0;
}
int TrailPlan::arrivalOf(const std::string& key) const {
  if (key.empty()) return 0;
  for (const TrailStep& s : steps) if (s.arrival == key) return s.k;
  return 0;
}
json TrailPlan::toJson() const {
  json o = {{"seed", seed}, {"v", 1}, {"steps", json::array()}};
  for (const TrailStep& s : steps)
    o["steps"].push_back({{"k", s.k}, {"star", s.star}, {"cls", s.cls}, {"band", s.band}, {"entry", s.entry}, {"route", s.route},
                          {"arrival", s.arrival}, {"guardian", s.guardian}, {"opens", s.opens}});
  return o;
}
TrailPlan TrailPlan::fromJson(const json& j) {
  TrailPlan p;
  if (!j.is_object() || !j.contains("steps") || !j["steps"].is_array()) return p;
  p.seed = j.value("seed", 0);
  for (const json& e : j["steps"]) {
    if (!e.is_object()) return TrailPlan();
    TrailStep s;
    s.k = e.value("k", 0); s.star = e.value("star", std::string()); s.cls = e.value("cls", std::string("amber")); s.band = e.value("band", 0);
    s.entry = e.value("entry", std::string()); s.arrival = e.value("arrival", std::string());
    s.guardian = e.value("guardian", std::string()); s.opens = e.value("opens", std::string());
    if (e.contains("route") && e["route"].is_array()) for (const json& r : e["route"]) if (r.is_string()) s.route.push_back(r.get<std::string>());
    if (s.k != (int)p.steps.size() + 1 || s.star.empty()) return TrailPlan();
    p.steps.push_back(std::move(s));
  }
  if (!p.ok()) return TrailPlan();
  return p;
}

TrailPlan trailPlanMake(i32 seed) {
  TrailPlan P; P.seed = seed;
  std::set<std::string> used;
  GalaxyStar entry;
  galaxyStar(seed, "home", entry);
  for (int k = 1; k <= TRAIL_SYSTEMS; k++) {
    const u32 h = hash32(seed, k, 0x7A1, 3);
    const int minHops = k == 1 ? 3 + (int)(h % 2) : 4 + (int)(h % 3);
    std::vector<GalaxyStar> route;
    for (int salt = 0; salt < 24 && route.empty(); salt++) route = walk(seed, k, entry, used, minHops, salt);
    if (route.empty()) return TrailPlan();   // (never seen: the test walks hundreds of seeds)
    TrailStep s;
    s.k = k; s.star = route.back().key; s.cls = route.back().cls; s.band = galaxyBand(route.back().coreLy()); s.entry = entry.key;
    for (const GalaxyStar& g : route) { s.route.push_back(g.key); used.insert(g.key); }
    s.guardian = GUARD[k]; s.opens = OPENS[k];
    if (k < TRAIL_SYSTEMS) {
      GalaxyStar a;
      if (!arrivalFor(seed, k + 1, route.back(), used, a)) return TrailPlan();
      s.arrival = a.key; used.insert(a.key);
      entry = a;
    }
    P.steps.push_back(std::move(s));
  }
  TrailStep c;
  c.k = TRAIL_CENTRE; c.star = galaxyCentreKey(); c.cls = STEP_CLS[TRAIL_CENTRE]; c.band = galaxyBand(0); c.entry = P.steps.back().star;
  c.guardian = GUARD[TRAIL_CENTRE]; c.opens = OPENS[TRAIL_CENTRE];
  P.steps.push_back(std::move(c));
  return P;
}

const TrailPlan& trailPlan(i32 seed) {
  std::lock_guard<std::mutex> lk(g_mu);
  if (g_pinned && g_pinned->seed == seed && g_pinned->ok()) return *g_pinned;
  auto it = g_made.find(seed);
  if (it != g_made.end()) return *it->second;
  return *g_made.emplace(seed, std::make_unique<TrailPlan>(trailPlanMake(seed))).first->second;
}
bool trailPlanPinned(i32 seed) { std::lock_guard<std::mutex> lk(g_mu); return g_pinned && g_pinned->seed == seed && g_pinned->ok(); }
void setTrailPlan(const json& plan) {
  TrailPlan p = TrailPlan::fromJson(plan);
  std::lock_guard<std::mutex> lk(g_mu);
  if (!p.ok()) { if (g_pinned) g_old.push_back(std::move(g_pinned)); return; }
  if (g_pinned && g_pinned->toJson() == p.toJson()) return;   // (the same: references handed out stay good)
  if (g_pinned) g_old.push_back(std::move(g_pinned));
  g_pinned = std::make_unique<TrailPlan>(std::move(p));
}

bool trailArenaOf(i32 seed, const std::string& starKey, int nWorlds, TrailArena& out) {
  if (nWorlds <= 0) return false;
  const TrailPlan& P = trailPlan(seed);
  const int k = P.stepOf(starKey);
  if (!k) return false;
  out = TrailArena();
  out.step = k; out.guardian = GUARD[k];
  out.world = (int)(hash32(seed, k, 0xA7E4A, 1) % (u32)nWorlds);
  const double a = hashFloat(seed, k, 0xA7E4A, 2) * TAU, d = 220 + 200 * hashFloat(seed, k, 0xA7E4A, 3);
  out.x = (int)std::lround(std::cos(a) * d); out.z = (int)std::lround(std::sin(a) * d);
  out.r = k == TRAIL_CENTRE ? 26 : 22;
  return true;
}
json trailWorldForce(int k) {
  static const char* F[11][3] = {{"", "", ""}, {"arid", "dunes", "dunes"}, {"frozen", "glacier", "alpine"}, {"volcanic", "lava", "craters"},
                                 {"toxic", "eggs", "ravines"}, {"fungal", "mushrooms", "arches"}, {"crystal", "spikes", "strange"},
                                 {"dead", "standard", "craters"}, {"lush", "jungle", "ravines"}, {"exotic", "shards", "strange"}, {"exotic", "bone_spires", "mesas"}};
  if (k < 1 || k > TRAIL_CENTRE) return json();
  return {{"biome", F[k][0]}, {"subType", F[k][1]}, {"terrain", F[k][2]}, {"sea", "none"}};
}
int trailPlanetsOf(const StarSystem& S) {
  int n = 0;
  for (size_t i = 0; i < S.worlds.size(); i++) if (i >= S.moonOf.size() || S.moonOf[i] < 0) n++;
  return n;
}
json trailArenaPlace(const TrailArena& a) {
  return {{"kind", "arena"}, {"x", a.x}, {"z", a.z}, {"r", a.r}, {"step", a.step}, {"guardian", a.guardian}};
}

} // namespace dq
