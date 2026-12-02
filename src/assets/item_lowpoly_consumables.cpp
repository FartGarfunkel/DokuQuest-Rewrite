// assets/item_lowpoly_consumables.cpp — see item_lowpoly_consumables.h: which items are ours, the picture read as a shape,
// the bodies and pieces most families are made of, a bite taken out, and the model finished.
#include "assets/item_lowpoly_consumables.h"
#include "assets/item_lowpoly.h"
#include "assets/item_models.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <unordered_set>

namespace dq {

namespace lpc {

bool Shape::bounds(vec2& lo, vec2& hi) const {
  lo = vec2(1e9f); hi = vec2(-1e9f);
  for (int j = 0; j < R; j++) for (int i = 0; i < R; i++) if (on(i, j)) { const vec2 p = at(i, j); lo = glm::min(lo, p - px * 0.5f); hi = glm::max(hi, p + px * 0.5f); }
  return hi.x > lo.x;
}

Shape shapeOf(const SpriteInfo& I) {
  Shape S;
  S.R = std::max(1, I.R); S.px = 1.f / S.R;
  S.raw = I.raw; S.m.assign((size_t)S.R * S.R, 0);
  if (S.raw.size() != S.m.size()) S.raw.assign(S.m.size(), 0);
  for (const SpritePx& p : I.px) S.m[(size_t)p.j * S.R + p.i] = 1;
  // the outline: dark pixels reached from outside the picture through dark ones, a pixel or two deep (dark: under the
  // picture's own outline threshold, or well under its middle brightness: a pack draws some outlines in a deep shade)
  const int R = S.R, deep = std::max(1, R / 16);
  S.outline.assign(S.m.size(), 0);
  std::vector<int> dist(S.m.size(), -1), q;
  auto lum = [&](size_t k) { const u32 c = S.raw[k]; return 0.3f * (c & 255) + 0.59f * ((c >> 8) & 255) + 0.11f * ((c >> 16) & 255); };
  std::vector<float> ls; for (size_t k = 0; k < S.m.size(); k++) if (S.m[k]) ls.push_back(lum(k));
  float med = 0;
  if (!ls.empty()) { std::nth_element(ls.begin(), ls.begin() + (long)ls.size() / 2, ls.end()); med = ls[ls.size() / 2]; }
  const float darkBelow = std::max(I.edge, med * 0.6f);
  auto dark = [&](size_t k) { return lum(k) < darkBelow; };
  for (int j = 0; j < R; j++) for (int i = 0; i < R; i++) {
    const size_t k = (size_t)j * R + i;
    if (!S.m[k] || !dark(k)) continue;
    // (outside: within a pixel of the clear, two on a fine picture, so an outline with a glow round it is one too)
    const int near = R >= 32 ? 2 : 1;
    bool edge = false;
    for (int dy = -near; dy <= near && !edge; dy++) for (int dx = -near; dx <= near && !edge; dx++) {
      const int u = i + dx, v = j + dy;
      edge = u < 0 || v < 0 || u >= R || v >= R || !S.m[(size_t)v * R + u];
    }
    if (edge) { dist[k] = 1; q.push_back((int)k); }
  }
  for (size_t h = 0; h < q.size(); h++) {
    const int k = q[h], i = k % R, j = k / R;
    S.outline[(size_t)k] = 1;
    if (dist[(size_t)k] >= deep) continue;
    for (int d = 0; d < 4; d++) {
      const int u = i + (d == 0) - (d == 1), v = j + (d == 2) - (d == 3);
      if (u < 0 || v < 0 || u >= R || v >= R) continue;
      const size_t n = (size_t)v * R + u;
      if (dist[n] >= 0 || !S.m[n] || !dark(n)) continue;
      dist[n] = dist[(size_t)k] + 1; q.push_back((int)n);
    }
  }
  return S;
}

void refill(SpriteInfo& I, const Shape& S) {
  const int R = S.R;
  if (I.fill.size() != S.m.size()) return;
  std::vector<u32> f(S.m.size(), 0);
  std::vector<int> q;
  for (size_t k = 0; k < S.m.size(); k++) if (S.m[k] && !S.outline[k] && S.raw[k]) { f[k] = S.raw[k] | 0xFF000000u; q.push_back((int)k); }
  if (q.empty()) return;
  for (size_t h = 0; h < q.size(); h++) {
    const int k = q[h], i = k % R, j = k / R;
    for (int d = 0; d < 4; d++) {
      const int u = i + (d == 0) - (d == 1), v = j + (d == 2) - (d == 3);
      if (u < 0 || v < 0 || u >= R || v >= R || f[(size_t)v * R + u]) continue;
      f[(size_t)v * R + u] = f[(size_t)k]; q.push_back(v * R + u);
    }
  }
  I.fill = std::move(f);
}

Hsv hsvOf(u32 c) {
  const float r = (c & 255) / 255.f, g = ((c >> 8) & 255) / 255.f, b = ((c >> 16) & 255) / 255.f;
  const float mx = std::max({r, g, b}), mn = std::min({r, g, b});
  float h = 0;
  if (mx > mn) {
    if (mx == r) h = 60.f * std::fmod((g - b) / (mx - mn), 6.f);
    else if (mx == g) h = 60.f * ((b - r) / (mx - mn) + 2);
    else h = 60.f * ((r - g) / (mx - mn) + 4);
    if (h < 0) h += 360;
  }
  return {h, mx > 0 ? (mx - mn) / mx : 0.f, mx};
}
bool leafy(u32 c) { const Hsv q = hsvOf(c); return q.h > 62 && q.h < 175 && q.s > 0.22f && q.v > 0.12f; }
bool stalky(u32 c) { const Hsv q = hsvOf(c); return q.h > 10 && q.h < 48 && q.s > 0.28f && q.v > 0.14f && q.v < 0.62f; }

vec2 axisOf(const Shape& S, const std::vector<u8>* only) {
  vec2 m(0); int n = 0;
  for (int j = 0; j < S.R; j++) for (int i = 0; i < S.R; i++) if (S.on(i, j) && (!only || (*only)[(size_t)j * S.R + i])) { m += S.at(i, j); n++; }
  if (n < 2) return vec2(0, 1);
  m /= (float)n;
  float xx = 0, xy = 0, yy = 0;
  for (int j = 0; j < S.R; j++) for (int i = 0; i < S.R; i++) if (S.on(i, j) && (!only || (*only)[(size_t)j * S.R + i])) { const vec2 d = S.at(i, j) - m; xx += d.x * d.x; xy += d.x * d.y; yy += d.y * d.y; }
  const float a = 0.5f * std::atan2(2 * xy, xx - yy);
  vec2 e(std::cos(a), std::sin(a));
  if (e.y < -1e-3f || (std::fabs(e.y) <= 1e-3f && e.x < 0)) e = -e;
  return e;
}

std::vector<vec2> hull(std::vector<vec2> P, size_t n) {
  std::sort(P.begin(), P.end(), [](vec2 a, vec2 b) { return a.x < b.x || (a.x == b.x && a.y < b.y); });
  P.erase(std::unique(P.begin(), P.end()), P.end());
  if (P.size() < 3) return P;
  auto cr = [](vec2 o, vec2 a, vec2 b) { return (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x); };
  std::vector<vec2> H(2 * P.size());
  size_t k = 0;
  for (size_t i = 0; i < P.size(); i++) { while (k >= 2 && cr(H[k - 2], H[k - 1], P[i]) <= 0) k--; H[k++] = P[i]; }
  for (size_t i = P.size() - 1, t = k + 1; i > 0; i--) { while (k >= t && cr(H[k - 2], H[k - 1], P[i - 1]) <= 0) k--; H[k++] = P[i - 1]; }
  H.resize(k - 1);
  while (H.size() > n) {   // (the point that bends the outline least goes first)
    size_t best = 0; float bend = 1e9f;
    for (size_t i = 0; i < H.size(); i++) {
      const float area = std::fabs(cr(H[(i + H.size() - 1) % H.size()], H[i], H[(i + 1) % H.size()]));
      if (area < bend) { bend = area; best = i; }
    }
    H.erase(H.begin() + (long)best);
  }
  return H;
}

bool body(Kit& K, Shape& S, const Body& b, int paint, std::vector<u8>* covered) {
  const vec2 e = glm::length(b.e) > 1e-6f ? glm::normalize(b.e) : vec2(0, 1), n(e.y, -e.x);
  const float hp = 0.5f * S.px * (std::fabs(e.x) + std::fabs(e.y));   // (a pixel's half extent along the axis, and across it)
  struct P { float t, s; size_t idx; };
  std::vector<P> pts;
  for (int j = 0; j < S.R; j++) for (int i = 0; i < S.R; i++) {
    const size_t idx = (size_t)j * S.R + i;
    if (!S.m[idx] || (b.only && !(*b.only)[idx])) continue;
    const vec2 p = S.at(i, j);
    pts.push_back({glm::dot(p, e), glm::dot(p, n), idx});
  }
  if (pts.size() < 3) return false;
  float t0 = 1e9f, t1 = -1e9f;
  for (const P& p : pts) { t0 = std::min(t0, p.t - hp); t1 = std::max(t1, p.t + hp); }
  const int N = std::max(2, b.stations);
  const float dt = (t1 - t0) / N;
  struct Run { float lo = 1e9f, hi = -1e9f; bool ok() const { return hi > lo; } float w() const { return hi - lo; } };
  auto bandOf = [&](int k, float& a, float& c) { const float tk = t0 + dt * k; a = std::max(t0, tk - dt * 0.5f); c = std::min(t1, tk + dt * 0.5f); };
  std::vector<std::vector<Run>> runs((size_t)N + 1);
  for (int k = 0; k <= N; k++) {
    float a, c; bandOf(k, a, c);
    std::vector<float> s;
    for (const P& p : pts) if (p.t + hp > a + 1e-5f && p.t - hp < c - 1e-5f) s.push_back(p.s);
    std::sort(s.begin(), s.end());
    for (size_t i = 0; i < s.size(); i++) {
      if (runs[(size_t)k].empty() || s[i] - hp > runs[(size_t)k].back().hi + S.px * 0.75f) runs[(size_t)k].push_back(Run{s[i] - hp, s[i] + hp});
      else runs[(size_t)k].back().hi = std::max(runs[(size_t)k].back().hi, s[i] + hp);
    }
  }
  // the widest station's longest run seeds it; outward, each station takes every run that touches the last one's
  int k0 = -1; Run seed;
  for (int k = 0; k <= N; k++) for (const Run& r : runs[(size_t)k]) if (!seed.ok() || r.w() > seed.w()) { seed = r; k0 = k; }
  if (k0 < 0) return false;
  std::vector<Run> pick((size_t)N + 1);
  pick[(size_t)k0] = seed;
  for (int dir : {1, -1}) {
    Run prev = seed;
    for (int k = k0 + dir; k >= 0 && k <= N; k += dir) {
      Run u;
      for (const Run& r : runs[(size_t)k]) if (r.hi >= prev.lo - S.px * 0.5f && r.lo <= prev.hi + S.px * 0.5f) { u.lo = std::min(u.lo, r.lo); u.hi = std::max(u.hi, r.hi); }
      if (!u.ok()) break;
      pick[(size_t)k] = u; prev = u;
    }
  }
  int ka = -1, kb = -1;
  for (int k = 0; k <= N; k++) if (pick[(size_t)k].ok()) { if (ka < 0) ka = k; kb = k; }
  if (ka < 0 || kb - ka < 1) return false;
  // a vessel: one straight axis, where the middles mostly are
  float axisS = 0;
  if (b.straight) {
    std::vector<float> mids; for (int k = ka; k <= kb; k++) mids.push_back((pick[(size_t)k].lo + pick[(size_t)k].hi) * 0.5f);
    std::nth_element(mids.begin(), mids.begin() + (long)mids.size() / 2, mids.end());
    axisS = mids[mids.size() / 2];
  }
  const int sides = b.slab ? 8 : std::max(3, b.sides);
  const float ph = b.phase >= 0 ? b.phase : PI / sides, kc = 1.f / std::cos(PI / sides);   // (a flat face to the front; the flats touch its width)
  std::vector<Sec> secs;
  for (int k = ka; k <= kb; k++) {
    const Run& r = pick[(size_t)k];
    float w = r.w() * 0.5f;
    const float sc = b.straight ? axisS : (r.lo + r.hi) * 0.5f;
    if (k == ka) w *= b.tip0;
    if (k == kb) w *= b.tip1;
    const float d = std::min(w * b.depth, b.depthMax);
    Sec s;
    s.c = vec3(e * (t0 + dt * k) + n * sc, 0);
    s.a = vec3(n, 0); s.d = vec3(0, 0, 1); s.t = (float)(k - ka) / std::max(1, kb - ka);
    if (w < 1e-4f) s.pts.assign((size_t)sides, vec2(0));
    else if (b.slab) {
      const float c = std::min(w, d) * b.chamfer;
      s.pts = {{w, d - c}, {w - c, d}, {-w + c, d}, {-w, d - c}, {-w, -d + c}, {-w + c, -d}, {w - c, -d}, {w, -d + c}};
    } else s.pts = ngon(sides, w * kc, d * kc, ph);
    secs.push_back(std::move(s));
  }
  // (its two end stretches read the picture a pixel and a half back inside it: an end cap lies edge on to the picture and
  // would take the line of it just past the end, a carrot's leaves, an apple's stem)
  std::vector<int> segs((size_t)std::max<int>(1, (int)secs.size() - 1), paint);
  if (paint >= 0 && paint < (int)K.paints.size() && K.paints[(size_t)paint].mode == Paint::Pic && segs.size() >= 2) {
    Paint a = K.paints[(size_t)paint], z = a;
    a.off += e * S.px * 1.5f; z.off -= e * S.px * 1.5f;
    segs.front() = K.paint(a); segs.back() = K.paint(z);
  }
  K.loft(secs, segs, true, true);
  if (covered) {
    covered->resize(S.m.size(), 0);
    for (const P& p : pts) {
      const int k = clampv((int)std::lround((p.t - t0) / dt), 0, N);
      const Run& r = pick[(size_t)k];
      if (r.ok() && p.s >= r.lo - 1e-4f && p.s <= r.hi + 1e-4f) (*covered)[p.idx] = 1;
    }
  }
  return true;
}

void parts(Kit& K, Shape& S, int paint, int minPix) {
  std::vector<int> comp(S.m.size(), -1);
  int nc = 0;
  for (int j = 0; j < S.R; j++) for (int i = 0; i < S.R; i++) {
    if (!S.on(i, j) || comp[(size_t)j * S.R + i] >= 0) continue;
    std::vector<std::pair<int, int>> st{{i, j}};
    comp[(size_t)j * S.R + i] = nc;
    while (!st.empty()) {
      auto [x, y] = st.back(); st.pop_back();
      for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) {
        const int u = x + dx, v = y + dy;
        if (!S.on(u, v) || comp[(size_t)v * S.R + u] >= 0) continue;
        comp[(size_t)v * S.R + u] = nc; st.push_back({u, v});
      }
    }
    nc++;
  }
  for (int c = 0; c < nc; c++) {
    std::vector<u8> only(S.m.size(), 0);
    int inner = 0, all = 0, along = 0;
    for (size_t k = 0; k < comp.size(); k++) {
      if (comp[k] != c) continue;
      all++;
      if (!S.outline[k]) { only[k] = 1; inner++; }
      const int i = (int)k % S.R, j = (int)k / S.R;
      bool by = false;   // (beside what's already built)
      for (int dy = -1; dy <= 1 && !by; dy++) for (int dx = -1; dx <= 1 && !by; dx++) {
        const int u = i + dx, v = j + dy;
        by = u >= 0 && v >= 0 && u < S.R && v < S.R && S.raw[(size_t)v * S.R + u] && !S.m[(size_t)v * S.R + u];
      }
      if (by) along++;
    }
    if (inner < minPix) {
      // all outline: crumbs of it the bodies left (they lie along what's built), or a stem drawn dark (it stands out from it)
      if (all < minPix + 2 || along * 2 > all) continue;
      for (size_t k = 0; k < comp.size(); k++) if (comp[k] == c) only[k] = 1;
    }
    const vec2 e = axisOf(S, &only), n(e.y, -e.x);
    float t0 = 1e9f, t1 = -1e9f, s0 = 1e9f, s1 = -1e9f;
    for (int j = 0; j < S.R; j++) for (int i = 0; i < S.R; i++) if (only[(size_t)j * S.R + i]) {
      const vec2 p = S.at(i, j); t0 = std::min(t0, glm::dot(p, e)); t1 = std::max(t1, glm::dot(p, e)); s0 = std::min(s0, glm::dot(p, n)); s1 = std::max(s1, glm::dot(p, n));
    }
    const float L = t1 - t0 + S.px, W = s1 - s0 + S.px;
    Body b; b.e = e; b.only = &only;
    if (L > W * 2.2f) { b.stations = clampv((int)std::lround(L / S.px / 2.5f), 2, 6); b.sides = 5; b.depth = 1; b.depthMax = 0.035f; b.tip0 = 0.85f; b.tip1 = 0.7f; }   // a stem, a stalk: round
    else { b.stations = clampv((int)std::lround(L / S.px / 2.f), 2, 5); b.slab = true; b.depth = 0.22f; b.depthMax = 0.02f; b.tip0 = b.tip1 = 0.45f; }   // a leaf: flat
    body(K, S, b, paint);
  }
}

namespace {

const json& shapeJson(const ItemDef* d) {
  static const json none;
  if (!d) return none;
  auto it = d->props.find("consumableShape");
  return it == d->props.end() || !it->is_object() ? none : *it;
}
std::string familyOf(const ItemDef* d) {
  const json& s = shapeJson(d);
  if (s.is_object() && s.contains("family") && s["family"].is_string()) return s["family"].get<std::string>();
  // (the eggs the registry makes at load for the creatures without one of their own: core/registry.cpp ensureSpawnEggs)
  return d && d->has("spawnEgg") ? std::string("egg") : std::string();
}
// an egg with no picture of its own: the plain egg in a colour of its creature, as the voxel model has it
void eggTint(SpriteInfo& I, const std::string& creature) {
  u32 hsh = 2166136261u;
  for (unsigned char c : creature) { hsh ^= c; hsh *= 16777619u; }
  const float hue = (hsh % 360) / 360.f * 6.f;
  const int hi = (int)hue;
  const float f = hue - (float)hi, q = 1.f - f;
  float rr = 1, gg = 1, bb = 1;
  if (hi == 0) { gg = f; bb = 0; } else if (hi == 1) { rr = q; bb = 0; } else if (hi == 2) { rr = 0; bb = f; }
  else if (hi == 3) { rr = 0; gg = q; } else if (hi == 4) { rr = f; gg = 0; } else { gg = 0; bb = q; }
  rr = (rr * 0.55f + 0.45f) * 0.95f; gg = (gg * 0.55f + 0.45f) * 0.95f; bb = (bb * 0.55f + 0.45f) * 0.95f;
  auto mul = [&](u32 c) { return c >> 24 ? voxRGBA((int)((c & 255) * rr), (int)(((c >> 8) & 255) * gg), (int)(((c >> 16) & 255) * bb), (u8)(c >> 24)) : c; };
  for (u32& c : I.raw) c = mul(c);
  for (u32& c : I.fill) c = mul(c);
  for (auto& p : I.px) { p.r = (int)(p.r * rr); p.g = (int)(p.g * gg); p.b = (int)(p.b * bb); }
  // its spots, as the drawn eggs have them: four, in a darker second colour of the creature's
  const float h2 = ((hsh >> 11) % 360) / 60.f;
  const int k2 = (int)h2; const float f2 = h2 - (float)k2;
  vec3 s2(1);
  if (k2 == 0) s2 = vec3(1, f2, 0); else if (k2 == 1) s2 = vec3(1 - f2, 1, 0); else if (k2 == 2) s2 = vec3(0, 1, f2);
  else if (k2 == 3) s2 = vec3(0, 1 - f2, 1); else if (k2 == 4) s2 = vec3(f2, 0, 1); else s2 = vec3(1, 0, 1 - f2);
  s2 = (s2 * 0.5f + 0.5f) * 0.5f;
  int i0 = I.R, i1 = -1, j0 = I.R, j1 = -1;
  for (const SpritePx& p : I.px) { i0 = std::min(i0, p.i); i1 = std::max(i1, p.i); j0 = std::min(j0, p.j); j1 = std::max(j1, p.j); }
  if (i1 <= i0 || j1 <= j0) return;
  const vec2 spots[4] = {{0.64f, 0.26f}, {0.3f, 0.48f}, {0.7f, 0.6f}, {0.4f, 0.8f}};
  const float sr = 0.12f * (i1 - i0 + 1);
  for (int j = j0; j <= j1; j++) for (int i = i0; i <= i1; i++) {
    const size_t k = (size_t)j * I.R + i;
    if (!(I.raw[k] >> 24)) continue;
    bool in = false;
    for (const vec2& sp : spots) { const float dx = i + 0.5f - (i0 + sp.x * (i1 - i0 + 1)), dy = j + 0.5f - (j0 + sp.y * (j1 - j0 + 1)); if (dx * dx + dy * dy < sr * sr) in = true; }
    if (!in) continue;
    const u32 c = I.raw[k];
    if (0.3f * (c & 255) + 0.59f * ((c >> 8) & 255) + 0.11f * ((c >> 16) & 255) < I.edge) continue;   // (not on its outline)
    I.raw[k] = I.fill[k] = voxRGBA((int)((c & 255) * s2.x * 1.4f), (int)(((c >> 8) & 255) * s2.y * 1.4f), (int)(((c >> 16) & 255) * s2.z * 1.4f));
  }
}
// "eat<n>:<item>": the item bitten n times (item_models.h eatModelKey)
std::string baseOf(const std::string& key, int& bites) {
  bites = 0;
  if (key.size() > 5 && key.compare(0, 3, "eat") == 0 && key[4] == ':' && key[3] >= '1' && key[3] <= '3') { bites = key[3] - '0'; return key.substr(5); }
  return key;
}
bool foodFamily(const std::string& f) { return f == "round" || f == "long" || f == "slab" || f == "gem" || f == "cluster" || f == "egg"; }
bool vesselFamily(const std::string& f) { return f == "bottle" || f == "bowl" || f == "bucket" || f == "mug"; }

// bites out of the finished food (the voxel model's three, from its top right corner on): what each reaches is pressed back
// along the way to the food's middle until it lies on the bite's rim (teeth marks round it), and those planes take the
// food's paler inside
void bite(Kit& K, const SpriteInfo& I, int n) {
  vec3 lo(1e9f), hi(-1e9f);
  for (const LQuad& q : K.quads) for (const LVert& v : q.v) { lo = glm::min(lo, v.p); hi = glm::max(hi, v.p); }
  const float w = hi.x - lo.x, h = hi.y - lo.y, r = 0.27f * std::max(w, h);
  struct B { vec2 c; float r; };
  const B bites[3] = {{{hi.x - 0.04f * w, hi.y - 0.30f * h}, r}, {{hi.x - 0.36f * w, hi.y - 0.02f * h}, r * 1.05f}, {{hi.x - 0.22f * w, hi.y - 0.52f * h}, r * 1.3f}};
  const vec2 M((lo.x + hi.x) * 0.5f, (lo.y + hi.y) * 0.5f - h * 0.1f);
  vec3 sum(0); int cnt = 0;
  for (u32 c : I.raw) if (c) { sum += vec3(c & 255, (c >> 8) & 255, (c >> 16) & 255); cnt++; }
  const vec3 mean = cnt ? sum / (float)cnt : vec3(200, 170, 120);
  const vec3 flesh = mean + (vec3(238, 226, 196) - mean) * 0.45f;
  const int fp = K.paint(flatP(voxRGBA((int)flesh.x, (int)flesh.y, (int)flesh.z)));
  auto press = [&](vec3& p) {
    bool moved = false;
    for (int i = 0; i < n && i < 3; i++) {
      const vec2 d = vec2(p) - bites[i].c;
      const float a = std::atan2(d.y, d.x), rr = bites[i].r * (1 + 0.1f * std::sin(a * 9 + i));
      if (glm::dot(d, d) >= rr * rr) continue;
      // along p -> M to the rim: |p + s (M - p) - c| = rr, the first s past 0
      const vec2 P0 = vec2(p), D = M - P0, F = P0 - bites[i].c;
      const float A = glm::dot(D, D), Bq = 2 * glm::dot(F, D), Cq = glm::dot(F, F) - rr * rr;
      float s = 1;
      if (A > 1e-10f) { const float disc = Bq * Bq - 4 * A * Cq; if (disc >= 0) s = clampv((-Bq + std::sqrt(disc)) / (2 * A), 0.f, 1.f); }
      p.x = P0.x + D.x * s; p.y = P0.y + D.y * s;
      p.z *= 0.92f;
      moved = true;
    }
    return moved;
  };
  for (LQuad& q : K.quads) {
    int m = 0;
    for (LVert& v : q.v) if (press(v.p)) m++;
    if (m >= 3) q.paint = fp;
  }
}

} // namespace

} // namespace lpc

bool lowPolyConsumableKey(const std::string& key) {   // (asked every draw: a lookup)
  static const std::unordered_set<std::string> ours = [] {
    std::unordered_set<std::string> s;
    for (const ItemDef& d : reg().items) if (!d.props.contains("spaceModel") && !lpc::familyOf(&d).empty()) s.insert(d.key);
    return s;
  }();
  if (key.size() > 5 && key[0] == 'e' && key.compare(0, 3, "eat") == 0 && key[4] == ':') { int n; return ours.count(lpc::baseOf(key, n)) > 0; }
  return ours.count(key) > 0;
}

bool buildLowPolyConsumable(const std::string& key, const TileSet& ts, VoxelModel& out) {
  using namespace lpc;
  int bites;
  const std::string base = baseOf(key, bites);
  const ItemDef* def = reg().item(base);
  if (!def || def->props.contains("spaceModel")) return false;
  const std::string fam = familyOf(def);
  if (!foodFamily(fam) && !vesselFamily(fam)) return false;
  auto it = ts.index.find(def->icon);
  const bool plainEgg = def->has("spawnEgg") && (def->icon == "egg" || it == ts.index.end());
  if (plainEgg) it = ts.index.find("egg");
  SpriteInfo I = SpriteInfo::of(ts, it == ts.index.end() ? -1 : it->second);
  if (I.empty()) return false;
  if (plainEgg) eggTint(I, def->str("spawnEgg"));
  Shape S = shapeOf(I);
  refill(I, S);
  Kit K(ts, I);
  Item C{K, S, I, def, shapeJson(def), base, {}};
  C.fin.sz = itemSize(base);
  const bool ok = foodFamily(fam) ? buildFood(fam, C) : buildVessel(fam, C);
  if (!ok || K.quads.empty()) return false;
  if (bites > 0) bite(K, I, bites);
  K.finish(out, C.fin);
  out.key = key;
  return true;
}

} // namespace dq
