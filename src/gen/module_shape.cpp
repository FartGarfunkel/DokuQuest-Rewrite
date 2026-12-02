// gen/module_shape.cpp — see module_shape.h.
#include "gen/module_shape.h"
#include <algorithm>
#include <cmath>
#include <set>
#include <tuple>

namespace dq::mshape {

namespace {
float num(const json& j, const char* k, float d) { return j.contains(k) && j[k].is_number() ? j[k].get<float>() : d; }
bool outline(const json& j, const Shape& s, std::vector<vec2>& out) {
  if (!j.is_array() || j.size() < 2) return false;
  for (const json& p : j) {
    if (!p.is_array() || p.size() < 2 || !p[0].is_number() || !p[1].is_number()) return false;
    out.push_back(vec2(p[0].get<float>() * s.metre, (p[1].get<float>() - s.floorY) * s.metre));
  }
  return true;
}
} // namespace

bool shapeFrom(const json& p, float z0, Shape& s) {
  s = Shape();
  if (!p.is_object() || !p.contains("stations") || !p["stations"].is_array() || p["stations"].size() < 2) return false;
  s.metre = num(p, "metre", 7.f / 6.f); s.floorY = num(p, "floor", 0.f); s.dir = num(p, "dir", -1.f) < 0 ? -1.f : 1.f;
  s.zFlange = z0 + num(p, "flange", 0.f); s.bulkhead = num(p, "bulkhead", 0.f);
  if (p.contains("door") && p["door"].is_array() && p["door"].size() >= 2) {
    s.door = true; s.doorY = (p["door"][0].get<float>() - s.floorY) * s.metre; s.doorR = p["door"][1].get<float>() * s.metre;
  }
  if (p.contains("open") && p["open"].is_array() && p["open"].size() >= 2) { s.openBack = p["open"][0].get<bool>(); s.openFront = p["open"][1].get<bool>(); }
  s.sealBack = p.value("sealBack", false);
  for (const json& j : p["stations"]) {
    Station t; t.z = s.zFlange + s.dir * num(j, "z", 0.f) * s.metre;
    if (!j.contains("out") || !outline(j["out"], s, t.out)) return false;
    if (j.contains("in") && !outline(j["in"], s, t.in)) return false;
    if (!t.in.empty() && t.in.size() != t.out.size()) return false;
    t.glass.assign(t.out.size() + 1, 0); t.gap.assign(t.out.size() + 1, 0); t.igap.assign(t.out.size() + 1, 0);
    if (j.contains("glass") && j["glass"].is_array()) for (const json& g : j["glass"]) if (g.is_number_integer() && g.get<int>() >= 0 && g.get<int>() < (int)t.glass.size()) t.glass[(size_t)g.get<int>()] = 1;
    for (const char* key : {"gaps", "igaps"}) if (j.contains(key) && j[key].is_array()) for (const json& g : j[key]) if (g.is_array() && g.size() >= 2) {
      std::vector<u8>& into = key[0] == 'g' ? t.gap : t.igap;
      const u8 bit = g[0].get<int>() < 0 ? 1 : 2;
      for (size_t k = 1; k < g.size(); k++) { const int f = g[k].get<int>(); if (f >= 0 && f < (int)into.size()) into[(size_t)f] |= bit; }
    }
    if (!s.st.empty() && t.out.size() != s.st[0].out.size()) return false;
    s.st.push_back(t);
  }
  return true;
}

void openSpan(Shape& s, int side, float za, float zb, const std::vector<int>& facets, bool outer, bool inner) {
  if (s.st.size() < 2) return;
  auto along = [&](float z) { return (z - s.zBack()) * s.dir; };
  for (float z : {za, zb}) {   // (a station there, its sections where the loft has them, its flags its interval's)
    bool have = false;
    for (const Station& t : s.st) have |= std::fabs(t.z - z) < 1e-3f;
    if (have) continue;
    std::vector<vec2> o, in; int iv = -1;
    if (!sectionAt(s, z, false, o, &iv) || iv < 0) continue;
    Station t = s.st[(size_t)iv]; t.z = z; t.out = o;
    if (sectionAt(s, z, true, in) && in.size() == o.size()) t.in = in; else t.in.clear();
    s.st.insert(s.st.begin() + iv + 1, t);
  }
  const u8 bit = side < 0 ? 1 : 2;
  const float a0 = std::min(along(za), along(zb)), a1 = std::max(along(za), along(zb));
  for (size_t i = 0; i + 1 < s.st.size(); i++) {
    const float m = (along(s.st[i].z) + along(s.st[i + 1].z)) * 0.5f;
    if (m < a0 || m > a1) continue;
    for (int f : facets) if (f >= 0 && f < (int)s.st[i].gap.size()) { if (outer) s.st[i].gap[(size_t)f] |= bit; if (inner) s.st[i].igap[(size_t)f] |= bit; }
  }
}

bool sectionAt(const Shape& s, float z, bool inner, std::vector<vec2>& half, int* interval) {
  half.clear();
  if (s.st.size() < 2) return false;
  // (stations run back to nose: z goes the module's dir)
  const float along = (z - s.zBack()) * s.dir, len = (s.zNose() - s.zBack()) * s.dir;
  if (along < -1e-4f || along > len + 1e-4f) return false;
  if (inner && (z - s.zRoom()) * s.dir < -1e-4f) return false;
  for (size_t i = 0; i + 1 < s.st.size(); i++) {
    const Station &a = s.st[i], &b = s.st[i + 1];
    const float ta = (a.z - s.zBack()) * s.dir, tb = (b.z - s.zBack()) * s.dir;
    if (along > tb + 1e-4f && i + 2 < s.st.size()) continue;
    if (interval) *interval = (int)i;
    if (!inner) {
      const float t = std::clamp((along - ta) / std::max(1e-5f, tb - ta), 0.f, 1.f);
      half.resize(a.out.size());
      for (size_t k = 0; k < a.out.size(); k++) half[k] = a.out[k] + (b.out[k] - a.out[k]) * t;
      return true;
    }
    // the room's section: straight between the stations either side that have one
    int lo = -1, hi = -1;
    for (int k = (int)i + 1; k >= 0; k--) if (!s.st[(size_t)k].in.empty() && (s.st[(size_t)k].z - s.zBack()) * s.dir <= along + 1e-4f) { lo = k; break; }
    for (int k = (int)i; k < (int)s.st.size(); k++) if (!s.st[(size_t)k].in.empty() && (s.st[(size_t)k].z - s.zBack()) * s.dir >= along - 1e-4f) { hi = k; break; }
    if (lo < 0 || hi < 0) return false;
    const Station &A = s.st[(size_t)lo], &B = s.st[(size_t)hi];
    const float la = (A.z - s.zBack()) * s.dir, lb = (B.z - s.zBack()) * s.dir;
    const float t = lb - la > 1e-5f ? std::clamp((along - la) / (lb - la), 0.f, 1.f) : 0.f;
    half.resize(A.in.size());
    for (size_t k = 0; k < A.in.size(); k++) half[k] = A.in[k] + (B.in[k] - A.in[k]) * t;
    return true;
  }
  return false;
}

std::vector<vec2> fullSection(const std::vector<vec2>& h) {
  std::vector<vec2> P;
  for (size_t k = h.size(); k-- > 0;) P.push_back(vec2(-h[k].x, h[k].y));
  for (const vec2& q : h) P.push_back(q);
  return P;
}

bool insidePoly(const std::vector<vec2>& P, vec2 q) {
  bool in = false;
  for (size_t i = 0, j = P.size() - 1; i < P.size(); j = i++) {
    const vec2 a = P[i], b = P[j];
    if ((a.y > q.y) != (b.y > q.y) && q.x < (b.x - a.x) * (q.y - a.y) / (b.y - a.y) + a.x) in = !in;
  }
  return in;
}

bool insideOuter(const Shape& s, vec3 p) { std::vector<vec2> h; return sectionAt(s, p.z, false, h) && insidePoly(fullSection(h), vec2(p.x, p.y)); }
bool insideRoom(const Shape& s, vec3 p) { std::vector<vec2> h; return sectionAt(s, p.z, true, h) && insidePoly(fullSection(h), vec2(p.x, p.y)); }
bool insideDoor(const Shape& s, vec3 p) {
  if (!s.door || p.y < 0.f) return false;
  const float a = (p.z - s.zFlange) * s.dir, b = s.bulkhead;
  return a >= -1e-4f && a <= b + 1e-4f && glm::length(vec2(p.x, p.y - s.doorY)) < s.doorR;
}

int nearestFacet(const Shape& s, vec3 p, bool* glass) {
  std::vector<vec2> h; int iv = 0;
  const float zc = s.dir < 0 ? std::clamp(p.z, s.zNose(), s.zBack()) : std::clamp(p.z, s.zBack(), s.zNose());
  if (!sectionAt(s, zc, false, h, &iv)) { if (glass) *glass = false; return -1; }
  const int n = (int)h.size();
  const std::vector<vec2> F = fullSection(h);
  // the full outline's edge k (F[k] to F[k + 1]): the left side top down (facets n - 1 .. 1), the bottom (0), the right
  // side up (1 .. n - 1), the top (n)
  auto facetOf = [&](int k) { return k < n - 1 ? n - 1 - k : k == n - 1 ? 0 : k < 2 * n - 1 ? k - n + 1 : n; };
  float best = 1e9f; int bf = -1;
  for (int k = 0; k < 2 * n; k++) {
    const vec2 a = F[(size_t)k], b = F[(size_t)((k + 1) % (2 * n))], ab = b - a;
    const float L = glm::dot(ab, ab);
    if (L < 1e-8f) continue;
    const float t = std::clamp(glm::dot(vec2(p.x, p.y) - a, ab) / L, 0.f, 1.f);
    const float d = glm::length(vec2(p.x, p.y) - (a + ab * t));
    if (d < best) { best = d; bf = facetOf(k); }
  }
  if (glass) *glass = bf >= 0 && s.st[(size_t)iv].glass[(size_t)bf];
  return bf;
}

Cells cellsOf(const Shape& s) {
  Cells c;
  if (s.st.size() < 2) return c;
  float X = 0, Y = 0, zlo = std::min({s.zBack(), s.zNose(), s.zFlange}), zhi = std::max({s.zBack(), s.zNose(), s.zFlange});
  for (const Station& t : s.st) for (const vec2& q : t.out) { X = std::max(X, q.x); Y = std::max(Y, q.y); }
  const int xr = (int)std::ceil(X + 0.5f), yr = (int)std::ceil(Y), z0 = (int)std::floor(zlo), z1 = (int)std::ceil(zhi) - 1;
  using K = std::tuple<int, int, int>;
  std::set<K> air;
  // the room's air: every corner of the cell less a fifth round its sides (from shin height up) inside (or the doorway's:
  // its middle inside, so a round doorway walks as wide as it looks)
  for (int z = z0; z <= z1; z++) for (int y = 0; y <= yr; y++) for (int x = -xr; x <= xr; x++) {
    bool ok = insideDoor(s, vec3((float)x, (float)y + 0.5f, (float)z + 0.5f));
    if (!ok) {
      ok = true;
      for (float dx : {-0.3f, 0.3f}) for (float dy : {0.3f, 0.95f}) for (float dz : {0.2f, 0.8f}) {
        const vec3 p((float)x + dx, (float)y + dy, (float)z + dz);
        if (ok && !insideRoom(s, p) && !insideDoor(s, p)) ok = false;
      }
    }
    if (ok) { air.insert({x, y, z}); c.air.push_back(ivec3(x, y, z)); }
  }
  std::set<K> solid;
  auto put = [&](int x, int y, int z, bool deck) {
    const K k{x, y, z};
    if (!s.sealBack && ((float)z + 0.5f - s.zFlange) * s.dir < 0) return;   // (past its flange: the next module's cells)
    if (s.openFront && ((float)z + 0.5f - s.zNose()) * s.dir > 0) return;   // (past its open front: the next module's)
    if (air.count(k) || !solid.insert(k).second) return;
    bool g = false;
    if (!deck) nearestFacet(s, vec3((float)x, (float)y + 0.5f, (float)z + 0.5f), &g);
    (g ? c.glass : c.hull).push_back(ivec3(x, y, z));
  };
  // round the air: the solid cells (under it the deck; the rest glass cells where the hull's nearest facet is glass)
  for (const ivec3& a : c.air) {
    put(a.x, a.y - 1, a.z, true);
    for (const ivec3& d : {ivec3(1, 0, 0), ivec3(-1, 0, 0), ivec3(0, 1, 0), ivec3(0, 0, 1), ivec3(0, 0, -1)}) put(a.x + d.x, a.y + d.y, a.z + d.z, false);
  }
  // the bulkhead across the flange's outline (the next module's room closed against it but the doorway)
  if (s.bulkhead > 0) for (int z = z0; z <= z1; z++) {
    const float zc = (float)z + 0.5f, a = (zc - s.zFlange) * s.dir;
    if (a < 0 || a > s.bulkhead) continue;
    std::vector<vec2> h;
    if (!sectionAt(s, s.zBack(), false, h)) continue;
    const std::vector<vec2> F = fullSection(h);
    for (int y = 0; y <= yr; y++) for (int x = -xr; x <= xr; x++) if (insidePoly(F, vec2((float)x, (float)y + 0.5f))) put(x, y, z, true);
  }
  return c;
}

} // namespace dq::mshape
