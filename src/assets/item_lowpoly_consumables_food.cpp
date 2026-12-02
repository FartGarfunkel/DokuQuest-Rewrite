// assets/item_lowpoly_consumables_food.cpp — the foods and spawn eggs in the low-poly look (see item_lowpoly_consumables.h):
// round, long, slab, gem, cluster and egg, each built on its own picture and painted from it texel for texel.
#include "assets/item_lowpoly_consumables.h"
#include <algorithm>
#include <cmath>

namespace dq::lpc {

namespace {

// the picture less what the family cuts off its body to build apart (a leaf's green, a stem's brown): "cut": "leaf",
// "stem", "both"
std::vector<u8> bodyPixels(const Item& C) {
  const Shape& S = C.S;
  const std::string cut = C.str("cut");
  std::vector<u8> only(S.m.size(), 1);
  if (cut.empty() && !C.shape.contains("cutHue") && !C.flag("cutPale")) return only;
  int kept = 0, total = 0;
  // (or by the hue the hand table gives: "cutHue": [lo, hi]; "cutPale": the near whites)
  float h0 = -1, h1 = -1;
  if (C.shape.is_object() && C.shape.contains("cutHue") && C.shape["cutHue"].is_array() && C.shape["cutHue"].size() == 2) { h0 = C.shape["cutHue"][0].get<float>(); h1 = C.shape["cutHue"][1].get<float>(); }
  const bool pale = C.flag("cutPale");
  for (size_t k = 0; k < S.m.size(); k++) {
    if (!S.m[k]) continue;
    total++;
    const u32 c = S.raw[k];
    const Hsv q = hsvOf(c);
    if (((cut == "leaf" || cut == "both") && leafy(c)) || ((cut == "stem" || cut == "both") && stalky(c)) ||
        (h1 > h0 && q.s > 0.2f && q.h >= h0 && q.h <= h1) || (pale && q.s < 0.15f && q.v > 0.7f)) only[k] = 0;
    else kept++;
  }
  if (kept < total / 3) { std::fill(only.begin(), only.end(), 1); return only; }   // (most of it that colour: it is the body)
  // the body's own outline only: an outline pixel stays if it borders what's left of the body inside it (a leaf's own
  // outline goes with the leaf)
  std::vector<u8> out(only.size(), 0);
  const int R = S.R;
  for (int j = 0; j < R; j++) for (int i = 0; i < R; i++) {
    const size_t k = (size_t)j * R + i;
    if (!S.m[k] || !only[k]) continue;
    if (!S.outline[k]) { out[k] = 1; continue; }
    for (int dy = -1; dy <= 1 && !out[k]; dy++) for (int dx = -1; dx <= 1; dx++) {
      const int u = i + dx, v = j + dy;
      if (u < 0 || v < 0 || u >= R || v >= R) continue;
      const size_t n = (size_t)v * R + u;
      if (S.m[n] && only[n] && !S.outline[n]) { out[k] = 1; break; }
    }
  }
  // opened (shrunk a pixel and grown back): the odd pixels left among what was cut (a sprig's dark lines) are no body
  auto at = [&](const std::vector<u8>& v, int i, int j) { return i >= 0 && j >= 0 && i < R && j < R && v[(size_t)j * R + i]; };
  std::vector<u8> er(out.size(), 0), op(out.size(), 0);
  for (int j = 0; j < R; j++) for (int i = 0; i < R; i++) {
    bool all = at(out, i, j);
    for (int dy = -1; dy <= 1 && all; dy++) for (int dx = -1; dx <= 1 && all; dx++) all = at(out, i + dx, j + dy);
    er[(size_t)j * R + i] = all;
  }
  int left = 0;
  for (int j = 0; j < R; j++) for (int i = 0; i < R; i++) {
    if (!at(out, i, j)) continue;
    bool any = false;
    for (int dy = -1; dy <= 1 && !any; dy++) for (int dx = -1; dx <= 1 && !any; dx++) any = at(er, i + dx, j + dy);
    if (any) { op[(size_t)j * R + i] = 1; left++; }
  }
  return left >= 6 ? op : out;
}
vec2 axisFor(const Item& C, const std::vector<u8>& only, vec2 dflt) {
  const float a = C.num("axis", NAN);
  if (!std::isnan(a)) return vec2(std::cos(a * PI / 180.f), std::sin(a * PI / 180.f));
  if (C.flag("pca")) return axisOf(C.S, &only);
  return dflt;
}
// its length along e (pixels)
float lengthPx(const Shape& S, const std::vector<u8>& only, vec2 e) {
  float t0 = 1e9f, t1 = -1e9f;
  for (int j = 0; j < S.R; j++) for (int i = 0; i < S.R; i++) if (S.on(i, j) && only[(size_t)j * S.R + i]) { const float t = glm::dot(S.at(i, j), e); t0 = std::min(t0, t); t1 = std::max(t1, t); }
  return t1 > t0 ? (t1 - t0) / S.px + 1 : 1;
}
void clearCovered(Shape& S, const std::vector<u8>& cov) { for (size_t k = 0; k < S.m.size() && k < cov.size(); k++) if (cov[k]) S.m[k] = 0; }

// turned on its own axis (round) or along its long one (long), the rest in pieces
bool turned(Item& C, bool lng) {
  Kit& K = C.K; Shape& S = C.S;
  const int face = K.paint(pic());
  const std::vector<u8> only = bodyPixels(C);
  Body b;
  b.e = axisFor(C, only, lng ? axisOf(S, &only) : vec2(0, 1));
  const float L = lengthPx(S, only, b.e);
  b.stations = clampv((int)std::lround(L / (lng ? 2.2f : 2.6f)), lng ? 6 : 5, (int)C.num("stations", lng ? 12.f : 9.f));
  b.sides = (int)C.num("sides", lng ? 6.f : 8.f);
  b.depth = C.num("depth", lng ? 0.8f : 0.92f);
  b.depthMax = C.num("depthMax", 1.f);
  b.tip0 = C.num("tip0", lng ? 0.35f : 0.55f);
  b.tip1 = C.num("tip1", lng ? 0.35f : 0.55f);
  b.slab = C.flag("slab");
  b.only = &only;
  std::vector<u8> cov;
  if (!body(K, S, b, face, &cov)) return false;
  clearCovered(S, cov);
  parts(K, S, face, (int)C.num("minPart", 4.f));
  return true;
}

// a thick piece of the picture's outline: flat faced, chamfered all round
bool slab(Item& C) {
  Kit& K = C.K; Shape& S = C.S;
  const int face = K.paint(pic());
  const std::vector<u8> only = bodyPixels(C);
  Body b;
  b.e = axisFor(C, only, axisOf(S, &only));
  const float L = lengthPx(S, only, b.e);
  b.stations = clampv((int)std::lround(L / 2.4f), 5, (int)C.num("stations", 10.f));
  b.slab = true;
  b.chamfer = C.num("chamfer", 0.5f);
  b.depth = C.num("depth", 0.6f);
  b.depthMax = C.num("t", 0.075f);
  b.tip0 = C.num("tip0", 0.7f); b.tip1 = C.num("tip1", 0.7f);
  b.only = &only;
  std::vector<u8> cov;
  if (!body(K, S, b, face, &cov)) return false;
  clearCovered(S, cov);
  parts(K, S, face, (int)C.num("minPart", 5.f));
  return true;
}

// a cut stone: the outline's hull, its faces bevelled down to a sharp rim
bool gem(Item& C) {
  Kit& K = C.K; Shape& S = C.S;
  std::vector<vec2> pts;
  for (int j = 0; j < S.R; j++) for (int i = 0; i < S.R; i++) if (S.on(i, j)) { const vec2 p = S.at(i, j); for (float dx : {-0.5f, 0.5f}) for (float dy : {-0.5f, 0.5f}) pts.push_back(p + vec2(dx, dy) * S.px); }
  const std::vector<vec2> H = hull(pts, 10);
  if (H.size() < 3) return false;
  vec2 lo(1e9f), hi(-1e9f), m(0);
  for (const vec2& p : H) { lo = glm::min(lo, p); hi = glm::max(hi, p); m += p; }
  m /= (float)H.size();
  const float size = std::max(hi.x - lo.x, hi.y - lo.y) * 0.5f, t = C.num("t", 0.1f);
  std::vector<Kit::PlatePt> P;
  for (const vec2& p : H) P.push_back({p, t, 0.f, size * 0.42f});
  K.plate(vec3(0), vec3(1, 0, 0), vec3(0, 1, 0), m, t + 0.03f, P, K.paint(pic(1.06f)), K.paint(pic(0.86f)), K.paint(pic(0.72f)));
  return true;
}

// balls where the picture's blobs are: a small blob one ball; a big one filled ball by ball, the deepest place first
bool cluster(Item& C) {
  Kit& K = C.K; Shape& S = C.S;
  const int face = K.paint(pic());
  const std::vector<u8> only = bodyPixels(C);
  const int R = S.R;
  std::vector<u8> B(S.m.size(), 0);
  for (size_t k = 0; k < B.size(); k++) B[k] = S.m[k] && only[k];
  const float depth = C.num("depth", 0.95f);
  const int maxBalls = (int)C.num("balls", 10.f);
  int balls = 0;
  std::vector<u8> cov(S.m.size(), 0);
  auto ball = [&](vec2 c, float r) {
    const int rings = r > S.px * 3 ? 4 : 3, segs = r > S.px * 3 ? 8 : 6;
    K.ball(vec3(c, 0), vec3(r, r, r * depth), face, rings, segs);
    balls++;
    for (int j = 0; j < R; j++) for (int i = 0; i < R; i++) if (glm::length(S.at(i, j) - c) < r + S.px * 0.6f) cov[(size_t)j * R + i] = 1;
  };
  // the blobs
  std::vector<int> comp(B.size(), -1);
  int nc = 0;
  for (int j = 0; j < R; j++) for (int i = 0; i < R; i++) {
    if (!B[(size_t)j * R + i] || comp[(size_t)j * R + i] >= 0) continue;
    std::vector<std::pair<int, int>> st{{i, j}};
    comp[(size_t)j * R + i] = nc;
    while (!st.empty()) {
      auto [x, y] = st.back(); st.pop_back();
      static const int D[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
      for (const auto& dd : D) {
        const int u = x + dd[0], v = y + dd[1];
        if (u < 0 || v < 0 || u >= R || v >= R || !B[(size_t)v * R + u] || comp[(size_t)v * R + u] >= 0) continue;
        comp[(size_t)v * R + u] = nc; st.push_back({u, v});
      }
    }
    nc++;
  }
  // biggest first (so the budget goes to what shows)
  std::vector<std::pair<int, int>> order;
  for (int c = 0; c < nc; c++) { int n = 0; for (int k : comp) n += k == c; order.push_back({n, c}); }
  std::sort(order.rbegin(), order.rend());
  const int small = std::max(4, R * R / 80);
  for (auto [n, c] : order) {
    if (balls >= maxBalls) break;
    if (n < 2) continue;
    if (n <= small) {   // one berry
      vec2 m(0); for (int j = 0; j < R; j++) for (int i = 0; i < R; i++) if (comp[(size_t)j * R + i] == c) m += S.at(i, j);
      ball(m / (float)n, std::sqrt((float)n / PI) * S.px * 1.08f);
      continue;
    }
    // a big blob: how deep inside it each pixel lies (to the nearest pixel not of it), balls at the deepest uncovered
    std::vector<float> d((size_t)R * R, 0);
    for (int j = 0; j < R; j++) for (int i = 0; i < R; i++) {
      if (comp[(size_t)j * R + i] != c) continue;
      float best = 1e9f;
      for (int v = -1; v <= R; v++) for (int u = -1; u <= R; u++) {
        const bool in = u >= 0 && v >= 0 && u < R && v < R && comp[(size_t)v * R + u] == c;
        if (!in) best = std::min(best, (float)((u - i) * (u - i) + (v - j) * (v - j)));
      }
      d[(size_t)j * R + i] = std::sqrt(best) - 0.5f;
    }
    float first = 0;
    for (int guard = 0; guard < 12 && balls < maxBalls; guard++) {
      int bi = -1; float bd = 0;
      for (int j = 0; j < R; j++) for (int i = 0; i < R; i++) { const size_t k = (size_t)j * R + i; if (comp[k] == c && !cov[k] && d[k] > bd) { bd = d[k]; bi = (int)k; } }
      if (bi < 0) break;
      if (first == 0) first = bd;
      else if (bd < first * 0.45f || bd < 0.9f) break;
      ball(S.at(bi % R, bi / R), bd * S.px + S.px * 0.25f);
    }
  }
  if (!balls) return false;
  // (the berries' crumbs: what of them lies just past the balls; what reaches on from them, a stalk, is a piece)
  std::vector<u8> near = cov;
  for (int j = 0; j < R; j++) for (int i = 0; i < R; i++) {
    if (!B[(size_t)j * R + i] || cov[(size_t)j * R + i]) continue;
    for (int dy = -2; dy <= 2; dy++) for (int dx = -2; dx <= 2; dx++) {
      const int u = i + dx, v = j + dy;
      if (u >= 0 && v >= 0 && u < R && v < R && cov[(size_t)v * R + u]) near[(size_t)j * R + i] = 1;
    }
  }
  clearCovered(S, near);
  parts(K, S, face, (int)C.num("minPart", 3.f));
  return true;
}

// a spawn egg: turned, a little pointed at the top
bool egg(Item& C) {
  Kit& K = C.K; Shape& S = C.S;
  const std::vector<u8> only(S.m.size(), 1);
  Body b;
  b.e = vec2(0, 1);
  b.stations = clampv((int)std::lround(lengthPx(S, only, b.e) / 2.6f), 6, 10);
  b.sides = 10; b.depth = C.num("depth", 0.94f);
  b.tip0 = 0.55f; b.tip1 = 0.4f;
  b.straight = true;
  return body(K, S, b, K.paint(pic()));
}

} // namespace

bool buildFood(const std::string& f, Item& C) {
  if (f == "round") return turned(C, false);
  if (f == "long") return turned(C, true);
  if (f == "slab") return slab(C);
  if (f == "gem") return gem(C);
  if (f == "cluster") return cluster(C);
  if (f == "egg") return egg(C);
  return false;
}

} // namespace dq::lpc
