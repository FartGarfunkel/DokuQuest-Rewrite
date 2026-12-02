// gen/galaxy.cpp — see galaxy.h. The star field: a cell's stars are rolled from the world's seed and the cell alone, so
// any piece of the galaxy is made the same whichever way it's asked for.
#include "gen/asteroids.h"
#include "gen/galaxy.h"
#include "gen/space_bodies.h"
#include "gen/planet_record.h"
#include "common/noise.h"
#include "world/dims.h"
#include <algorithm>
#include <cmath>
#include <mutex>

namespace dq {

namespace {

constexpr int SX_BITS = 11, SY_BITS = 5, IX_BITS = 3;
constexpr int SX_OFF = 1 << (SX_BITS - 1), SY_OFF = 1 << (SY_BITS - 1);
constexpr int CENTRE_IX = 7;   // (a cell never holds more than four of its own: the place after them is the Centre's)

const json& G() {
  static const json J = [] { auto j = readJson(dataDir() / "space" / "galaxy.json"); return j && j->is_object() ? *j : json::object(); }();
  return J;
}
double num(const json& o, const char* k, double d) { return o.is_object() && o.contains(k) && o[k].is_number() ? o[k].get<double>() : d; }

u32 pack(int sx, int sy, int sz, int ix) {
  return (u32)(sx + SX_OFF) << (SX_BITS + SY_BITS + IX_BITS) | (u32)(sz + SX_OFF) << (SY_BITS + IX_BITS) | (u32)(sy + SY_OFF) << IX_BITS | (u32)ix;
}
void unpack(u32 p, int& sx, int& sy, int& sz, int& ix) {
  ix = (int)(p & ((1u << IX_BITS) - 1));
  sy = (int)((p >> IX_BITS) & ((1u << SY_BITS) - 1)) - SY_OFF;
  sz = (int)((p >> (SY_BITS + IX_BITS)) & ((1u << SX_BITS) - 1)) - SX_OFF;
  sx = (int)((p >> (SX_BITS + SY_BITS + IX_BITS)) & ((1u << SX_BITS) - 1)) - SX_OFF;
}

double sectorLy() { return num(G(), "sectorLy", 50); }
double radiusLy() { return num(G(), "radiusLy", 50000); }
double halfThick(double r) {
  const json t = G().value("thickness", json::object());
  const double b = num(t, "bulgeLy", 7000);
  return num(t, "rim", 250) + num(t, "bulge", 500) * std::exp(-(r / b) * (r / b));
}
// a smooth value noise over the disc (the arms' wobble)
double vnoise(i32 seed, double x, double z) {
  const double fx = std::floor(x), fz = std::floor(z), tx = x - fx, tz = z - fz;
  auto h = [&](int i, int k) { return hashFloat(seed, (i32)fx + i, (i32)fz + k, 0x6A1A); };
  const double sx = tx * tx * (3 - 2 * tx), sz = tz * tz * (3 - 2 * tz);
  return (h(0, 0) * (1 - sx) + h(1, 0) * sx) * (1 - sz) + (h(0, 1) * (1 - sx) + h(1, 1) * sx) * sz;
}
// the field's odds of a further star in a cell at c: the spiral arms and the core
double fieldOdds(i32 seed, const glm::dvec3& c) {
  const json e = G().value("extra", json::object());
  const double r = std::max(1.0, std::hypot(c.x, c.z)), th = std::atan2(c.z, c.x);
  const double phase = num(e, "armCount", 2) * (th - num(e, "armTwist", 1.7) * std::log(r / 1000.0));
  const double arm = std::pow(0.5 + 0.5 * std::cos(phase), num(e, "armSharp", 3)) * (0.6 + 0.8 * vnoise(seed, c.x / 3000.0, c.z / 3000.0));
  const double core = std::exp(-std::pow(r / num(e, "coreLy", 9000), 2));
  return std::clamp(num(e, "base", 0.18) + num(e, "arms", 0.42) * arm + num(e, "core", 0.35) * core, 0.0, 0.95);
}

std::string pickClass(u32 h) {
  const json& C = G().value("classes", json::object());
  double total = 0; for (auto& [k, c] : C.items()) total += num(c, "weight", 0);
  double roll = (h & 0xffffff) / (double)0x1000000 * (total > 0 ? total : 1);
  for (auto& [k, c] : C.items()) { roll -= num(c, "weight", 0); if (roll < 0) return k; }
  return "amber";
}
float classSize(const std::string& cls, u32 h) {
  const json s = G().value("classes", json::object()).value(cls, json::object()).value("size", json::array({1.0, 2.0}));
  const double a = s.is_array() && s.size() == 2 ? s[0].get<double>() : 1, b = s.is_array() && s.size() == 2 ? s[1].get<double>() : 2;
  return (float)(a + (b - a) * ((h >> 8) & 0xffff) / 65535.0);
}

// the six near stars' places: ring k at k * ringLy from home, toward the core (within spreadDeg either side of the
// way in, the two of a ring on either side of it), a little above or below the plane
glm::dvec3 nearPosOf(i32 seed, int i) {
  const json n = G().value("near", json::object());
  const int ring = 1 + i / 2;
  const double spread = num(n, "spreadDeg", 70) * PI / 180, tilt = num(n, "tiltDeg", 8) * PI / 180;
  const double u = hashFloat(seed, i, 0x4EA2, 1), v = hashFloat(seed, i, 0x4EA2, 2);
  const double a = (i % 2 ? 1 : -1) * (0.15 + 0.85 * u) * spread, t = (v * 2 - 1) * tilt;
  const double d = num(n, "ringLy", 32) * ring;
  return galaxyHomePos() + d * glm::dvec3(std::sin(a) * std::cos(t), std::sin(t), -std::cos(a) * std::cos(t));
}
std::string nearClass(int i) {
  const auto& S = starSystems();
  if (i < 0 || i >= (int)S.size()) return "amber";
  return planetKinds().value("starClasses", json::object()).value(S[(size_t)i].star, std::string("amber"));
}

bool tooNearFixed(i32 seed, const glm::dvec3& p) {
  const double clear = num(G(), "keepClearLy", 6), cc = num(G().value("centre", json::object()), "keepClearLy", 30);
  if (glm::length(p) < cc) return true;
  if (glm::distance(p, galaxyHomePos()) > 200) return false;   // (the near stars all stand within 100 of home)
  if (glm::distance(p, galaxyHomePos()) < clear) return true;
  for (int i = 0; i < FAR_SYSTEMS; i++) if (glm::distance(p, nearPosOf(seed, i)) < clear) return true;
  return false;
}

// a cell's own stars (none outside the disc): the first kept in from its sides, the field's further ones anywhere in it
void cellStars(i32 seed, int sx, int sy, int sz, std::vector<GalaxyStar>& out) {
  if (sx < -SX_OFF || sx >= SX_OFF || sz < -SX_OFF || sz >= SX_OFF || sy < -SY_OFF || sy >= SY_OFF) return;
  const double S = sectorLy();
  const glm::dvec3 lo(sx * S, sy * S, sz * S), c = lo + glm::dvec3(S * 0.5);
  const double r = std::hypot(c.x, c.z);
  if (r > radiusLy() || std::fabs(c.y) > halfThick(r)) return;
  const json fb = G().value("firstBox", json::array({0.1, 0.9}));
  const double b0 = fb.is_array() && fb.size() == 2 ? fb[0].get<double>() : 0.1, b1 = fb.is_array() && fb.size() == 2 ? fb[1].get<double>() : 0.9;
  const json e = G().value("extra", json::object());
  const json fall = e.value("falloff", json::array({0.55, 0.3}));
  const int maxExtra = std::clamp((int)num(e, "max", 3), 0, 3);
  const double p = fieldOdds(seed, c);
  int n = 1;
  for (int k = 0; k < maxExtra; k++) {
    const double odds = p * (k == 0 ? 1.0 : k - 1 < (int)fall.size() ? fall[(size_t)(k - 1)].get<double>() : 0.2);
    if (hashFloat(seed, sx * 7 + k, sy * 131 + sz, 0x5EC7 + k) < odds) n++; else break;
  }
  for (int ix = 0; ix < n; ix++) {
    GalaxyStar s;
    s.packed = pack(sx, sy, sz, ix);
    const u32 h1 = hash32(seed, (i32)s.packed, 0x57A2, 1), h2 = hash32(seed, (i32)s.packed, 0x57A2, 2), h3 = hash32(seed, (i32)s.packed, 0x57A2, 3);
    const glm::dvec3 u(h1 / 4294967296.0, h2 / 4294967296.0, h3 / 4294967296.0);
    s.pos = ix == 0 ? lo + S * (glm::dvec3(b0) + (b1 - b0) * u) : lo + S * u;
    if (tooNearFixed(seed, s.pos)) continue;
    s.key = galaxyKeyOf(s.packed);
    const u32 hc = hash32(seed, (i32)s.packed, 0xC1A55, 4);
    s.cls = pickClass(hc);
    s.size = classSize(s.cls, hc);
    out.push_back(s);
  }
}

GalaxyStar homeStar() { GalaxyStar s; s.key = "home"; s.pos = galaxyHomePos(); s.cls = "amber"; s.size = 1.4f; s.home = true; return s; }
GalaxyStar nearStar(i32 seed, int i) {
  GalaxyStar s; s.key = "s" + std::to_string(i); s.pos = nearPosOf(seed, i); s.cls = nearClass(i); s.nearStar = true;
  s.size = classSize(s.cls, hash32(seed, i, 0xC1A55, 5));
  return s;
}
GalaxyStar centreStar() {
  GalaxyStar s; s.packed = pack(0, 0, 0, CENTRE_IX); s.key = galaxyKeyOf(s.packed); s.pos = glm::dvec3(0); s.centre = true;
  s.cls = G().value("centre", json::object()).value("class", std::string("violet")); s.size = 6;
  return s;
}

// ---- the realm allocator's table, as this game knows it ----
std::mutex g_mu;
std::map<std::string, int> g_base;
std::map<int, std::string> g_star;

}  // namespace

const json& galaxyData() { return G(); }
glm::dvec3 galaxyNearPos(i32 seed, int i) { return nearPosOf(seed, i); }
glm::dvec3 galaxyHomePos() { return glm::dvec3(0, 0, num(G(), "homeCoreLy", 45000)); }
int galaxyBand(double coreLy) {
  const json b = G().value("bands", json::object());
  const double home = num(G(), "homeCoreLy", 45000), w = num(b, "width", 5000);
  const int n = (int)num(b, "count", 9);
  if (coreLy >= home) return 0;
  return std::clamp((int)std::ceil((home - coreLy) / w), 1, n);
}
std::string galaxyCentreKey() { return centreStar().key; }
std::string galaxyKeyOf(u32 packed) { return "s" + std::to_string((u64)GALAXY_KEY0 + packed); }
bool galaxyPackedOf(const std::string& k, u32& packed) {
  if (k.size() < 5 || k[0] != 's') return false;
  for (size_t i = 1; i < k.size(); i++) if (!std::isdigit((unsigned char)k[i])) return false;
  const u64 n = std::strtoull(k.c_str() + 1, nullptr, 10);
  if (n < (u64)GALAXY_KEY0 || n - GALAXY_KEY0 > 0xffffffffull) return false;
  packed = (u32)(n - GALAXY_KEY0);
  return true;
}

namespace {
// the last few asked for (the screens and the holo ask every frame for the same piece)
struct NearQ { i32 seed; glm::dvec3 at; double R; std::vector<GalaxyStar> stars; };
std::mutex g_qmu;
std::vector<NearQ> g_recent;
std::vector<GalaxyStar> starsNear(i32 seed, const glm::dvec3& at, double R);
}  // namespace
std::vector<GalaxyStar> galaxyStarsNear(i32 seed, const glm::dvec3& at, double R) {
  {
    std::lock_guard<std::mutex> lk(g_qmu);
    for (const NearQ& q : g_recent) if (q.seed == seed && q.at == at && q.R == R) return q.stars;
  }
  std::vector<GalaxyStar> out = starsNear(seed, at, R);
  std::lock_guard<std::mutex> lk(g_qmu);
  if (g_recent.size() >= 6) g_recent.erase(g_recent.begin());
  g_recent.push_back({seed, at, R, out});
  return out;
}
namespace {
std::vector<GalaxyStar> starsNear(i32 seed, const glm::dvec3& at, double R) {
  std::vector<GalaxyStar> out;
  const double S = sectorLy();
  const int x0 = (int)std::floor((at.x - R) / S), x1 = (int)std::floor((at.x + R) / S);
  const int y0 = std::max(-SY_OFF, (int)std::floor((at.y - R) / S)), y1 = std::min(SY_OFF - 1, (int)std::floor((at.y + R) / S));
  const int z0 = (int)std::floor((at.z - R) / S), z1 = (int)std::floor((at.z + R) / S);
  std::vector<GalaxyStar> cell;
  for (int sx = x0; sx <= x1; sx++) for (int sz = z0; sz <= z1; sz++) {
    // (a column of cells wholly out of reach: skipped)
    const double dx = std::max({0.0, sx * S - at.x, at.x - (sx + 1) * S}), dz = std::max({0.0, sz * S - at.z, at.z - (sz + 1) * S});
    if (dx * dx + dz * dz > R * R) continue;
    for (int sy = y0; sy <= y1; sy++) {
      cell.clear();
      cellStars(seed, sx, sy, sz, cell);
      for (GalaxyStar& s : cell) if (glm::distance(s.pos, at) <= R) out.push_back(std::move(s));
    }
  }
  auto fixed = [&](GalaxyStar s) { if (glm::distance(s.pos, at) <= R) out.push_back(std::move(s)); };
  fixed(homeStar());
  for (int i = 0; i < FAR_SYSTEMS; i++) fixed(nearStar(seed, i));
  fixed(centreStar());
  std::sort(out.begin(), out.end(), [&](const GalaxyStar& a, const GalaxyStar& b) {
    const double da = glm::distance(a.pos, at), db = glm::distance(b.pos, at);
    return da != db ? da < db : a.key < b.key;
  });
  return out;
}
}  // namespace

bool galaxyStar(i32 seed, const std::string& key, GalaxyStar& out) {
  if (key == "home") { out = homeStar(); return true; }
  if (key.size() >= 2 && key.size() <= 3 && key[0] == 's' && std::isdigit((unsigned char)key[1])) {
    const int i = std::atoi(key.c_str() + 1);
    if (i < 0 || i >= FAR_SYSTEMS || key != "s" + std::to_string(i)) return false;
    out = nearStar(seed, i); return true;
  }
  u32 p;
  if (!galaxyPackedOf(key, p)) return false;
  int sx, sy, sz, ix; unpack(p, sx, sy, sz, ix);
  if (galaxyKeyOf(pack(sx, sy, sz, ix)) != key) return false;   // (bits past the address)
  if (ix == CENTRE_IX) { if (sx || sy || sz) return false; out = centreStar(); return true; }
  std::vector<GalaxyStar> cell;
  cellStars(seed, sx, sy, sz, cell);
  for (GalaxyStar& s : cell) if (s.packed == p) { out = std::move(s); return true; }
  return false;
}

std::string galaxySystemKeyOf(const std::string& k) {
  if (k.empty()) return "";
  { SpacePlaceKey pk; if (parseSpacePlace(k, pk)) return pk.system; }   // (an asteroid field, a derelict: gen/asteroids.h)
  if (k == "home" || k == "waystation") return "home";
  if (k[0] != 's' || k.size() < 2 || !std::isdigit((unsigned char)k[1])) {
    const BodyCard* c = bodyCard(k);
    return c && c->system.empty() ? "home" : "";   // (the home system's own worlds)
  }
  size_t e = 1;
  while (e < k.size() && std::isdigit((unsigned char)k[e])) e++;
  if (e == 1) return "";
  const std::string rest = k.substr(e);
  bool ok = rest.empty() || rest == "st";
  if (!ok && rest[0] == 'p' && rest.size() > 1) { ok = true; for (size_t i = 1; i < rest.size(); i++) ok &= std::isdigit((unsigned char)rest[i]) != 0; }
  return ok ? k.substr(0, e) : std::string();
}

double galaxyCurve(const json& pts, double x) {
  if (!pts.is_array() || pts.empty()) return 0;
  auto px = [&](size_t i) { return pts[i][0].get<double>(); };
  auto py = [&](size_t i) { return pts[i][1].get<double>(); };
  if (x <= px(0)) return py(0);
  for (size_t i = 1; i < pts.size(); i++) if (x <= px(i)) { const double t = (x - px(i - 1)) / std::max(1e-9, px(i) - px(i - 1)); return py(i - 1) + (py(i) - py(i - 1)) * t; }
  return py(pts.size() - 1);
}
int galaxyJumpFuel(double ly) { return (int)std::lround(galaxyCurve(G().value("jump", json::object()).value("fuel", json::array()), ly)); }
float galaxyJumpSeconds(double ly) { return (float)std::round(galaxyCurve(G().value("jump", json::object()).value("seconds", json::array()), ly)); }

double galaxyJumpRange(const std::map<std::string, float>& stats) {
  auto st = [&](const char* k) { auto it = stats.find(k); return it == stats.end() ? 0.0 : (double)it->second; };
  const double pts = st("jump");
  if (pts <= 0) return 0;
  const json h = G().value("hyperdrive", json::object());
  const double r = num(h, "baseLy", 100) + num(h, "perJumpPoint", 50) * std::max(0.0, pts - 1) + st("jumpLy");
  return std::max(0.0, r * (1 + st("jumpPct") / 100.0));
}

void setGalaxyRealms(const json& rec) {
  std::lock_guard<std::mutex> lk(g_mu);
  g_base.clear(); g_star.clear();
  if (rec.is_object() && rec.contains("realms") && rec["realms"].is_object())
    for (auto& [k, v] : rec["realms"].items()) if (v.is_number_integer()) { g_base[k] = v.get<int>(); g_star[v.get<int>()] = k; }
}
int galaxyAllocate(json& rec, const std::string& starKey) {
  u32 p;
  if (!galaxyPackedOf(starKey, p)) return -1;   // (home and the near stars keep their own realms)
  if (!rec.is_object()) rec = json::object();
  json& R = rec["realms"];
  if (!R.is_object()) R = json::object();
  if (R.contains(starKey) && R[starKey].is_number_integer()) return R[starKey].get<int>();
  int next = std::max(REALM_GALAXY0, rec.value("next", REALM_GALAXY0));
  for (auto& [k, v] : R.items()) if (v.is_number_integer()) next = std::max(next, v.get<int>() + GALAXY_REALMS);
  R[starKey] = next; rec["next"] = next + GALAXY_REALMS;
  std::lock_guard<std::mutex> lk(g_mu);
  g_base[starKey] = next; g_star[next] = starKey;
  return next;
}
int galaxyRealmBase(const std::string& starKey) {
  std::lock_guard<std::mutex> lk(g_mu);
  auto it = g_base.find(starKey);
  return it == g_base.end() ? -1 : it->second;
}
std::string galaxyStarOfRealm(int realm) {
  if (realm < REALM_GALAXY0) return "";
  const int base = REALM_GALAXY0 + (realm - REALM_GALAXY0) / GALAXY_REALMS * GALAXY_REALMS;
  std::lock_guard<std::mutex> lk(g_mu);
  auto it = g_star.find(base);
  return it == g_star.end() ? std::string() : it->second;
}
bool galaxyVisited(const json& rec, const std::string& starKey) {
  if (starKey == "home") return true;
  return rec.is_object() && rec.contains("visited") && rec["visited"].is_object() && rec["visited"].contains(starKey);
}
void galaxyMarkVisited(json& rec, const std::string& starKey, i64 day) {
  if (starKey.empty()) return;
  if (!rec.is_object()) rec = json::object();
  json& V = rec["visited"];
  if (!V.is_object()) V = json::object();
  if (!V.contains(starKey)) V[starKey] = day;
}

} // namespace dq
