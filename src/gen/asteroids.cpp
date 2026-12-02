// gen/asteroids.cpp — see asteroids.h
#include "gen/asteroids.h"
#include "common/noise.h"
#include "common/seeds.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <array>

namespace dq {

namespace {
const json& sub(const json& j, const char* k) { static const json none; return j.is_object() && j.contains(k) ? j[k] : none; }
const json& A() { return sub(spacePlacesData(), "asteroids"); }
const json& kindData(int k) { return sub(sub(A(), "kinds"), rockKindName(k)); }
double num(const json& j, const char* k, double d) { return j.is_object() && j.contains(k) && j[k].is_number() ? j[k].get<double>() : d; }
bool digits(const std::string& s, size_t from, size_t to) {
  if (to <= from) return false;
  for (size_t i = from; i < to; i++) if (!std::isdigit((unsigned char)s[i])) return false;
  return true;
}
// a share of [0, 1) at a place for a purpose (stateless)
double at01(u64 seed, i64 x, i64 y, i64 z, u32 salt) { return seeds::atF(seed, (i32)x, (i32)y, (i32)z, salt); }
}  // namespace

const json& spacePlacesData() {
  static const json D = [] { auto j = readJson(dataDir() / "space" / "space_places.json"); return j ? *j : json::object(); }();
  return D;
}

// ---------------------------------------------------------------- keys
bool parseSpacePlace(const std::string& key, SpacePlaceKey& out) {
  size_t e = 0;
  if (key.rfind("home", 0) == 0) e = 4;
  else if (key.size() > 1 && key[0] == 's' && std::isdigit((unsigned char)key[1])) { e = 1; while (e < key.size() && std::isdigit((unsigned char)key[e])) e++; }
  else return false;
  const std::string rest = key.substr(e);
  if (rest == "dr") { out.system = key.substr(0, e); out.kind = 'd'; out.index = 0; return true; }
  if (rest.size() > 2 && rest[0] == 'a' && rest[1] == 'f' && digits(rest, 2, rest.size()) && rest.size() < 6) {
    out.system = key.substr(0, e); out.kind = 'f'; out.index = std::atoi(rest.c_str() + 2); return true;
  }
  return false;
}
bool isSpacePlaceKey(const std::string& key) { SpacePlaceKey k; return parseSpacePlace(key, k); }
std::string spaceFieldKey(const std::string& system, int n) { return (system.empty() ? std::string("home") : system) + "af" + std::to_string(n); }
std::string derelictKey(const std::string& system) { return (system.empty() ? std::string("home") : system) + "dr"; }

// ---------------------------------------------------------------- rocks
const char* rockKindName(int k) {
  static const char* N[RK_COUNT] = {"common", "fuel", "large", "rare"};
  return k >= 0 && k < RK_COUNT ? N[k] : "common";
}

namespace {
// the field noise at a place: two octaves, [0, 1] about a half
struct FieldNoise {
  SimplexNoise noise; int oct;
  explicit FieldNoise(const FieldSpec& f) : noise((u32)(f.seed ^ (f.seed >> 32))), oct(std::max(1, (int)num(A(), "noiseOctaves", 2))) {}
  double operator()(const glm::dvec3& q, double scale) const {
    double v = 0, a = 1, s = 1, sum = 0;
    for (int o = 0; o < oct; o++) { v += a * noise.noise3(q.x / scale * s, q.y / scale * s, q.z / scale * s); sum += a; a *= 0.5; s *= 2; }
    return 0.5 + 0.5 * v / sum;
  }
};
int clusterSize(const FieldSpec& f, int k, SeedStream& s) {
  switch (k) {
    case RK_COMMON: return s.rangeInt(40, 90);
    case RK_FUEL: return f.fuelRich ? s.rangeInt(14, 28) : s.rangeInt(3, 8);
    case RK_RARE: return f.rares >= 2 ? s.rangeInt(14, 30) : s.rangeInt(6, 14);
    default: return s.rangeInt(1, 2);
  }
}
}  // namespace

std::vector<RockCluster> fieldClusters(const FieldSpec& f) {
  std::vector<RockCluster> out;
  const double R = num(A(), "fieldRadius", 12000);
  const FieldNoise raw(f);
  for (int k = 0; k < RK_COUNT; k++) {
    if (k == RK_RARE && f.rares <= 0) continue;
    const json& K = kindData(k);
    const double sp = num(K, "spacing", 3225), scale = num(K, "noiseScale", 50000);
    const json& w = sub(K, "noise");
    double lo = -1e9, hi = 1e9, bias = 0;
    if (w.is_array() && w.size() >= 2) {
      lo = w[0].get<double>(); hi = w[1].get<double>();
      // (the noise moved so the field's own spot reads mid-window: the ship parks in the thick of its common rocks; the
      // landmarks keep the noise as it falls)
      if (k != RK_LARGE) bias = 0.5 * (lo + hi) - raw(f.centre, scale);
    }
    if (k == RK_RARE && f.rares >= 2) { lo -= 0.04; hi += 0.02; }   // (lots of rares: a wider window)
    const ivec3 c0 = ivec3(glm::floor((f.centre - glm::dvec3(R)) / sp)), c1 = ivec3(glm::floor((f.centre + glm::dvec3(R)) / sp));
    for (int cz = c0.z; cz <= c1.z; cz++) for (int cy = c0.y; cy <= c1.y; cy++) for (int cx = c0.x; cx <= c1.x; cx++) {
      const u32 salt = 0xA57E0000u + (u32)k;
      const glm::dvec3 mid = (glm::dvec3(cx, cy, cz) + glm::dvec3(0.5) + (glm::dvec3(at01(f.seed, cx, cy, cz, salt), at01(f.seed, cx, cy, cz, salt + 16), at01(f.seed, cx, cy, cz, salt + 32)) - 0.5) * 0.6) * sp;
      if (lo > -1e8) { const double n = raw(mid, scale) + bias; if (n < lo || n > hi) continue; }
      RockCluster c; c.kind = k; c.at = mid - f.centre; c.cell = ivec3(cx, cy, cz); c.seed = seeds::at(f.seed, cx, cy, cz, salt + 48);
      SeedStream s(c.seed); c.count = clusterSize(f, k, s);
      out.push_back(c);
    }
  }
  return out;
}

std::vector<Rock> fieldRocks(const FieldSpec& f) {
  std::vector<Rock> out;
  const json& D = A();
  const double R = num(D, "fieldRadius", 12000), clear = num(D, "worldClear", 10000), fade = 9000;
  const double parkClear = num(D, "parkClear", 70);
  const double baseR = num(D, "baseRadius", 53), largeR = num(D, "largeBaseRadius", 45);
  const double spreadK = num(D, "clusterSpread", 0.32);
  auto sizeOf = [&](int k, double u) {
    const json& K = kindData(k);
    const json& v = sub(K, "variance");
    const double lo = v.is_array() && v.size() >= 2 ? v[0].get<double>() : 0.25, hi = v.is_array() && v.size() >= 2 ? v[1].get<double>() : 1.6;
    const double e = u * u * u * u * u;   // (the reference's ease-in quint: most rocks small, a few big)
    return (float)((k == RK_LARGE ? largeR : baseR) * num(K, "scale", 0.28) * (lo + (hi - lo) * e));
  };
  auto keep = [&](const glm::dvec3& local, float r) {
    const glm::dvec3 abs = f.centre + local;
    if (glm::length(abs) < f.worldRadius + clear + r) return false;   // (none in a world's clear zone)
    const double d = glm::length(local);
    if (d < parkClear + r) return false;                               // (the parking spot kept clear)
    return d < std::min(R, fade);
  };
  for (const RockCluster& c : fieldClusters(f)) {
    const double sp = num(kindData(c.kind), "spacing", 3225);
    SeedStream s(c.seed); s.next();   // (past its count's roll)
    for (int i = 0; i < c.count; i++) {
      // (a rough bell: the sum of three shares)
      auto bell = [&] { return (s.f() + s.f() + s.f() - 1.5) / 1.5; };
      const glm::dvec3 off(bell() * spreadK * sp, bell() * spreadK * sp * 0.7, bell() * spreadK * sp);
      Rock r; r.kind = (u8)c.kind; r.r = sizeOf(c.kind, s.f()); r.seed = (u32)s.next();
      const glm::dvec3 local = c.at + off;
      if (!keep(local, r.r)) continue;
      r.at = vec3(local);
      out.push_back(r);
    }
  }
  // the parking cluster: a few rocks a short spacewalk off
  {
    SeedStream s(seeds::child(f.seed, 7, Purpose::SpacePlace));
    const json& pn = sub(D, "parkNear");
    const double n0 = pn.is_array() ? pn[0].get<double>() : 90, n1 = pn.is_array() ? pn[1].get<double>() : 260;
    const int n = (int)num(D, "parkRocks", 10);
    for (int i = 0; i < n; i++) {
      glm::dvec3 d(s.f() * 2 - 1, (s.f() * 2 - 1) * 0.6, s.f() * 2 - 1);
      if (glm::length(d) < 1e-3) d = glm::dvec3(1, 0, 0);
      d = glm::normalize(d);
      Rock r; r.kind = (u8)(f.fuelRich && i % 2 ? RK_FUEL : (f.rares > 0 && i == n - 1) ? RK_RARE : RK_COMMON);
      r.r = (float)(i < 12 ? s.range(5, 13) : s.range(3.7, 16)); r.seed = (u32)s.next();
      const double u = s.f();
      r.at = vec3(d * (i < 12 ? n0 + (85 - n0) * u : n0 + (n1 - n0) * u * u));   // (a dozen within a short spacewalk, the rest thinning out)
      out.push_back(r);
    }
  }
  std::sort(out.begin(), out.end(), [](const Rock& a, const Rock& b) { const float da = glm::dot(a.at, a.at), db = glm::dot(b.at, b.at); return da != db ? da < db : a.seed < b.seed; });
  const size_t most = (size_t)num(D, "drawMost", 2600);
  if (out.size() > most) out.resize(most);
  return out;
}

float rockHealth(int kind) { return (float)num(kindData(kind), "health", 1000); }
bool rockMineable(int kind) { const json& K = kindData(kind); return !K.is_object() || K.value("mine", true); }
float rockBeamSeconds(int kind, float toolSpeed) { return rockHealth(kind) / (std::max(0.5f, toolSpeed) * (float)num(A(), "beamPerSpeed", 33)); }

RockYield rockYield(const Rock& r) {
  RockYield y;
  const json& Y = sub(sub(A(), "yields"), rockKindName(r.kind));
  if (!Y.is_object()) return y;
  SeedStream s(seeds::child((u64)r.seed * 2654435761ull + r.kind, 1, Purpose::Loot));
  const json& c = sub(Y, "count");
  const int n = c.is_array() && c.size() >= 2 ? s.rangeInt(c[0].get<int>(), c[1].get<int>()) : 3;
  if (Y.contains("main")) y.items.push_back({Y["main"].get<std::string>(), n});
  if (Y.contains("second") && s.chance(num(Y, "secondOdds", 0))) y.items.push_back({Y["second"].get<std::string>(), n});
  if (Y.contains("fuel") && s.chance(num(Y, "fuelOdds", 0)))
    y.items.push_back({Y["fuel"].get<std::string>(), std::max(1, (int)std::lround(n * num(Y, "fuelMul", 1) / num(Y, "fuelUnit", 1)))});
  if (Y.contains("geode") && s.chance(num(Y, "geodeOdds", 0))) y.goods.push_back(Y["geode"].get<std::string>());
  if (s.chance(num(Y, "locatorOdds", 0))) y.locator = true;
  return y;
}

const RockLook& rockLook(int kind) {
  static const std::vector<RockLook> L = [] {
    std::vector<RockLook> v(RK_COUNT);
    for (int k = 0; k < RK_COUNT; k++) {
      const json& J = sub(sub(A(), "looks"), rockKindName(k));
      if (!J.is_object()) { v[k].body = {"stone"}; continue; }
      for (const json& t : J.value("body", json::array())) v[k].body.push_back(t.get<std::string>());
      for (const json& t : J.value("vein", json::array())) v[k].vein.push_back(t.get<std::string>());
      if (v[k].body.empty()) v[k].body = {"stone"};
      v[k].veins = J.value("veins", 0.f);
      v[k].col = (u32)std::stoul(J.value("col", std::string("6d89ab")), nullptr, 16);
    }
    return v;
  }();
  return L[(size_t)std::clamp(kind, 0, (int)RK_COUNT - 1)];
}

std::vector<RockTri> rockFacets(const Rock& r, int detail) {
  // an icosahedron, its faces split in four once for the near ones; each corner pushed in or out by the rock's seed (shared
  // corners pushed alike, so the facets meet), the whole squashed its own way
  const float t = (1.f + std::sqrt(5.f)) / 2.f;
  std::vector<vec3> V = {{-1, t, 0}, {1, t, 0}, {-1, -t, 0}, {1, -t, 0}, {0, -1, t}, {0, 1, t}, {0, -1, -t}, {0, 1, -t}, {t, 0, -1}, {t, 0, 1}, {-t, 0, -1}, {-t, 0, 1}};
  for (vec3& v : V) v = glm::normalize(v);
  std::vector<std::array<int, 3>> F = {{0, 11, 5}, {0, 5, 1}, {0, 1, 7}, {0, 7, 10}, {0, 10, 11}, {1, 5, 9}, {5, 11, 4}, {11, 10, 2}, {10, 7, 6}, {7, 1, 8},
                                       {3, 9, 4}, {3, 4, 2}, {3, 2, 6}, {3, 6, 8}, {3, 8, 9}, {4, 9, 5}, {2, 4, 11}, {6, 2, 10}, {8, 6, 7}, {9, 8, 1}};
  if (detail > 0) {
    std::map<std::pair<int, int>, int> mids;
    auto mid = [&](int a, int b) {
      const auto key = std::make_pair(std::min(a, b), std::max(a, b));
      auto it = mids.find(key);
      if (it != mids.end()) return it->second;
      V.push_back(glm::normalize(V[a] + V[b]));
      return mids[key] = (int)V.size() - 1;
    };
    std::vector<std::array<int, 3>> G;
    for (auto& f : F) { const int a = mid(f[0], f[1]), b = mid(f[1], f[2]), c = mid(f[2], f[0]); G.push_back({f[0], a, c}); G.push_back({f[1], b, a}); G.push_back({f[2], c, b}); G.push_back({a, b, c}); }
    F = G;
  }
  SeedStream s(r.seed ^ 0x5A7E11u);
  const vec3 squash((float)s.range(0.72, 1.2), (float)s.range(0.62, 1.05), (float)s.range(0.72, 1.2));
  const float rough = (float)s.range(0.16, 0.3);
  std::vector<vec3> P(V.size());
  for (size_t i = 0; i < V.size(); i++) {
    const float k = 1.f + rough * (float)(seeds::atF(r.seed, (i32)i, 3, 7, 0xB0D1u) * 2 - 1) - (i < 12 ? 0.f : 0.06f * (float)seeds::atF(r.seed, (i32)i, 5, 1, 0xB0D2u));
    P[i] = V[i] * k * squash * r.r;
  }
  const RockLook& L = rockLook(r.kind);
  std::vector<RockTri> out;
  out.reserve(F.size());
  for (size_t i = 0; i < F.size(); i++) {
    RockTri T;
    T.p[0] = P[F[i][0]]; T.p[1] = P[F[i][1]]; T.p[2] = P[F[i][2]];
    const double h = seeds::atF(r.seed, (i32)i, 11, 13, 0xFACEu);
    T.vein = !L.vein.empty() && h < L.veins;
    T.pic = (u8)(T.vein ? L.body.size() + (size_t)(seeds::atF(r.seed, (i32)i, 17, 19, 0xFACFu) * L.vein.size()) % L.vein.size()
                        : (size_t)(seeds::atF(r.seed, (i32)i, 23, 29, 0xFAD0u) * L.body.size()) % L.body.size());
    out.push_back(T);
  }
  return out;
}

} // namespace dq
