// sim/station_kind.cpp — see station_kind.h
#include "gen/galaxy.h"
#include "sim/station_kind.h"
#include "sim/system_model.h"
#include "sim/level.h"
#include "gen/space_bodies.h"
#include "world/dims.h"
#include "common/noise.h"
#include <map>
#include <mutex>

namespace dq {

const char* economyName(int e) {
  static const char* N[EC_COUNT] = {"Mining", "Power", "High tech", "Manufacturing", "Trading", "Scientific", "Fusion"};
  return e >= 0 && e < EC_COUNT ? N[e] : "Trading";
}
const char* economySells(int e) {
  static const char* N[EC_COUNT] = {"minerals", "energy", "tech", "components", "commodities", "exotics", "alloys"};
  return e >= 0 && e < EC_COUNT ? N[e] : "commodities";
}
const char* economyWants(int e) {   // (each wants the next one's goods round its loop: the four, then the three)
  static const int W[EC_COUNT] = {EC_POWER, EC_TECH, EC_MAKING, EC_MINING, EC_SCIENCE, EC_FUSION, EC_TRADING};
  return economySells(e >= 0 && e < EC_COUNT ? W[e] : EC_SCIENCE);
}
const char* wealthName(int w) { static const char* N[3] = {"Poor", "Average", "Wealthy"}; return N[std::clamp(w, 0, 2)]; }
const char* conflictName(int c) { static const char* N[4] = {"Calm", "Uneasy", "Unsafe", "Lawless"}; return N[std::clamp(c, 0, 3)]; }

std::string StationKind::variantName() const {
  static const char* B[SB_COUNT] = {"octahedron", "faceted block", "faceted globe", "drum"};
  static const char* T[ST_COUNT] = {"", "a dome", "a tower", "a mast", "pods"};
  static const char* U[SBT_COUNT] = {"", "a wheel", "a spire", "a keel tower", "pods"};
  std::string s = std::string(ring == SR_FULL ? "a ringed " : ring == SR_ARCS ? "an arc-ringed " : body == SB_OCTA || body == SB_ICOSA ? "an " : "a ") + B[body];
  std::vector<std::string> f;
  if (top) f.push_back(std::string(T[top]) + " on top");
  if (bottom) f.push_back(std::string(U[bottom]) + " under it");
  for (size_t i = 0; i < f.size(); i++) s += (i ? " and " : " with ") + f[i];
  return s;
}

namespace {
std::mutex g_mu;
std::map<std::pair<std::string, i32>, std::unique_ptr<StationKind>> g_kinds;

StationKind make(const std::string& key, i32 seed) {
  StationKind k; k.key = key;
  if (key == "waystation") { k.name = "the waystation"; k.systemKey = "home"; k.world = "home"; }
  else if (const StarSystem* st = systemOfStation(key)) { k.name = st->stationName(); k.systemKey = st->key; k.world = st->worlds.empty() ? std::string() : st->worlds[0]; }
  u32 h = hash32(seed, 0x57A7, (int)std::hash<std::string>()(key) & 0x7fffffff, 11);
  k.seed = h | 1;
  {   // where in its system it hangs: off any of the system's worlds (not always the first), and well out from it, 1.5 to 6
      // of its radii (the open-space reference's stations sit out in the system, not over a world's ground)
    const u32 w = hash32(seed, 0x57A8, (int)std::hash<std::string>()(key) & 0x7fffffff, 12);
    if (key != "waystation") if (const StarSystem* st = systemOfStation(key)) if (!st->worlds.empty()) k.world = st->worlds[w % st->worlds.size()];
    k.alt = 1.5 + 4.5 * ((w >> 8) & 1023) / 1023.0;
  }
  auto roll = [&](int n) { h = h * 1664525u + 1013904223u; return (int)((h >> 9) % (u32)n); };
  k.body = (StationBody)roll(SB_COUNT);
  k.scale = 1.f + roll(6) * 0.05f;
  { const int r = roll(10); k.ring = r < 3 ? SR_NONE : r < 6 ? SR_ARCS : SR_FULL; }
  k.arcs = 2 + roll(3);
  k.top = (StationTop)roll(ST_COUNT);
  k.bottom = (StationBottom)roll(SBT_COUNT);
  if (k.top == ST_NONE && k.bottom == SBT_NONE) k.top = ST_DOME;   // (never a bare body: something stands off it)
  k.tone = roll(3); k.band = roll(3); k.lights = roll(2);
  // the structure kit: every station busy with some of it, no two alike
  k.arms = roll(3) * 2; k.arrays = roll(3) * 2; k.arrayKind = roll(2); k.masts = roll(4); k.tanks = roll(3); k.bands = 1 + roll(3);
  if (k.arms + k.arrays + k.masts + k.tanks < 3) { k.arms = std::max(k.arms, 2); k.masts = std::max(k.masts, 2); }
  k.economy = roll(EC_COUNT); k.wealth = roll(3); k.conflict = roll(10) < 6 ? 0 : 1 + roll(3);
  if (key == "waystation") { k.economy = EC_TRADING; k.wealth = 1; k.conflict = 0; }   // (the home system's: a trading post, quiet)
  // where it hangs over the landing ground: up in the sky (40 to 65 degrees), round from the south-east to the west
  const float alt = (40.f + roll(26)) * 0.0174533f, az = (100.f + roll(140)) * 0.0174533f;
  k.skyDir = glm::normalize(vec3(std::sin(az) * std::cos(alt), std::sin(alt), -std::cos(az) * std::cos(alt)));
  return k;
}
}  // namespace

const StationKind* stationKind(const std::string& key, i32 worldSeed) {
  if (key != "waystation" && !systemOfStation(key)) return nullptr;
  std::lock_guard<std::mutex> lk(g_mu);
  auto id = std::make_pair(key, worldSeed);
  auto it = g_kinds.find(id);
  if (it == g_kinds.end()) it = g_kinds.emplace(id, std::make_unique<StationKind>(make(key, worldSeed))).first;
  return it->second.get();
}

std::string stationKeyOfRealm(int realm) {
  if (realm == REALM_STATION) return "waystation";
  if (isGalaxyStationRealm(realm)) {   // (an open star's: the last of its realms, gen/galaxy.h)
    const std::string star = galaxyStarOfRealm(realm);
    const StarSystem* st = star.empty() ? nullptr : starSystem(star);
    return st && st->station ? st->stationKey() : std::string();
  }
  const int i = realm - REALM_FAR_STATION0;
  const auto& SS = starSystems();
  if (isStationRealm(realm) && i >= 0 && i < (int)SS.size() && SS[i].station) return SS[i].stationKey();
  return std::string();
}
int stationRealmOfKey(const std::string& key) {
  if (key == "waystation") return REALM_STATION;
  if (const StarSystem* st = systemOfStation(key)) return starStationRealm(*st);
  return -1;
}
std::vector<std::string> stationsOfSystem(const std::string& systemKey) {
  if (systemKey.empty() || systemKey == "home") return {"waystation"};
  if (const StarSystem* st = starSystem(systemKey)) if (st->station) return {st->stationKey()};
  return {};
}

bool stationPosition(const StationKind& k, const LevelInfo& info, glm::dvec3& pos, glm::dmat3* frame, double ahead) {
  glm::dvec3 c; glm::dmat3 M; double r = 0;
  if (!placeSkyFrame(info, k.world.empty() ? std::string("home") : k.world, c, M, r, ahead)) return false;
  const glm::dmat3 Mt = glm::transpose(M);   // (the sky over the land -> the system's frame)
  pos = c + Mt * (glm::dvec3(0, 1, 0) + glm::dvec3(k.skyDir) * k.alt) * r;   // (the landing ground, then up its sky)
  if (frame) *frame = Mt;                    // (its x, y, z: the land's east, up and south)
  return true;
}
double stationRadiusUnits(const StationKind& k) { return 230.0 * k.scale * STATION_UNITS_PER_BLOCK; }

bool stationSight(const LevelInfo& info, const StationKind& k, const std::string& place, bool orbit, vec3 belowDir, float belowDist, StationSight& out, const SkyTurn* turn) {
  glm::dvec3 at; glm::dmat3 frame;
  if (!stationPosition(k, info, at, &frame)) return false;
  glm::dvec3 eye, c; glm::dmat3 M; double r = 0;
  if (orbit) {
    const SystemSkyView V = systemSkyView(info, place, true, belowDir, belowDist, turn);
    if (!V.sys || V.sys->key != k.systemKey) return false;
    eye = V.eye; M = glm::dmat3(V.eclToSky);
  } else {
    const SystemModel* S = systemOfPlace(place);
    if (!S || S->key != k.systemKey || !placeSkyFrame(info, place, c, M, r)) return false;
    eye = c + glm::transpose(M) * glm::dvec3(0, 1, 0) * r;   // (on the landing ground)
  }
  const glm::dvec3 rel = at - eye;
  out.dist = glm::length(rel);
  if (out.dist < 1e-12) return false;
  const glm::dvec3 dir = rel / out.dist;
  out.dir = vec3(M * dir);
  out.axes = mat3(M * frame);
  out.hidden = false;
  glm::dvec3 wc; glm::dmat3 wm; double wr = 0;
  if (placeSkyFrame(info, k.world.empty() ? std::string("home") : k.world, wc, wm, wr)) {
    const double tc = glm::dot(wc - eye, dir), d2 = glm::dot(wc - eye, wc - eye) - tc * tc;
    out.hidden = tc > 0 && tc < out.dist && d2 < wr * wr * 0.995;
  }
  return true;
}

} // namespace dq
