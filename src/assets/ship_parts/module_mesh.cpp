// assets/ship_parts/module_mesh.cpp — see module_mesh.h.
#include "assets/ship_parts/module_mesh.h"
#include <algorithm>
#include <cmath>

namespace dq::hull {
using namespace mshape;

namespace {

int pick(const std::vector<int>& v, int f, int d) { return v.empty() ? d : v[(size_t)std::min<int>(f, (int)v.size() - 1)]; }
vec3 at(vec2 p, float z) { return vec3(p.x, p.y, z); }

// facet f's two edge points on a half outline, on a side (+1 right, -1 left; the bottom and top run across)
void facetEdge(const std::vector<vec2>& h, int f, int side, vec2& a, vec2& b) {
  const int n = (int)h.size();
  if (f == 0) { a = vec2(-h[0].x, h[0].y); b = h[0]; }
  else if (f == n) { a = h[(size_t)n - 1]; b = vec2(-h[(size_t)n - 1].x, h[(size_t)n - 1].y); }
  else { a = h[(size_t)f - 1]; b = h[(size_t)f]; if (side < 0) { a.x = -a.x; b.x = -b.x; } }
}
vec2 middleOf(const std::vector<vec2>& h) { return vec2(0.f, (h.front().y + h.back().y) * 0.5f); }

// where a ray from c along d meets the outline P (closed)
vec2 rayHit(const std::vector<vec2>& P, vec2 c, vec2 d) {
  float best = 1e9f;
  for (size_t i = 0; i < P.size(); i++) {
    const vec2 a = P[i], e = P[(i + 1) % P.size()] - a;
    const float den = d.x * e.y - d.y * e.x;
    if (std::fabs(den) < 1e-7f) continue;
    const vec2 w = a - c;
    const float t = (w.x * e.y - w.y * e.x) / den, u = (w.x * d.y - w.y * d.x) / den;
    if (t > 1e-5f && u >= -1e-4f && u <= 1.0001f) best = std::min(best, t);
  }
  return best < 1e8f ? c + d * best : c;
}

// a face at z across an outline with a round hole (or none: r 0), facing `face`
// a round doorway's sill: the room's own floor at its bulkhead (a measured room's floor may stand a hair over the deck), so
// the doorway's foot, its tunnel and the faces round it meet the floors either side with no crack
float doorSill(const Shape& s) {
  std::vector<vec2> h;
  if (!sectionAt(s, s.zRoom(), true, h) || h.empty()) return 0.f;
  float y = 1e9f; for (const vec2& q : h) y = std::min(y, q.y);
  return std::clamp(y, 0.f, 0.1f);
}
void holedFace(Builder& b, const std::vector<vec2>& P, vec2 c, float r, float z, int mat, vec3 face, int segs = 16, float sill = 0.f) {
  if (r <= 0.f) { std::vector<vec3> V; for (const vec2& p : P) V.push_back(at(p, z)); b.poly(V, mat, face); return; }
  std::vector<vec3> O, I;
  for (int k = 0; k < segs; k++) {
    const float a = TAU * ((float)k + 0.5f) / (float)segs;
    const vec2 d(std::cos(a), std::sin(a));
    vec2 h = c + d * r; h.y = std::max(h.y, sill);   // (the doorway's sill flat on the room's floor)
    O.push_back(at(rayHit(P, c, d), z)); I.push_back(at(h, z));
  }
  // each sector from the doorway's rim out to the outline, the outline's own corners in it kept (a straight run from one
  // ray's hit to the next cut across a corner: the owner saw the sky through the slivers left where the walls meet it)
  const float span = TAU / (float)segs;
  for (int k = 0; k < segs; k++) {
    const int j = (k + 1) % segs;
    const float a0 = TAU * ((float)k + 0.5f) / (float)segs;
    std::vector<std::pair<float, vec3>> corners;
    for (const vec2& q : P) {
      const vec2 v = q - c;
      if (glm::dot(v, v) < 1e-8f) continue;
      const float rel = std::fmod(std::atan2(v.y, v.x) - a0 + 2.f * TAU, TAU);
      if (rel > 1e-4f && rel < span - 1e-4f) corners.push_back({rel, at(q, z)});
    }
    if (corners.empty()) { b.quad(I[(size_t)k], I[(size_t)j], O[(size_t)j], O[(size_t)k], mat, face); continue; }
    std::sort(corners.begin(), corners.end(), [](const auto& x, const auto& y) { return x.first < y.first; });
    std::vector<vec3> chain{O[(size_t)k]};
    for (const auto& cv : corners) chain.push_back(cv.second);
    chain.push_back(O[(size_t)j]);
    // (the first ray's rim corner fanned over the run out along the outline to halfway, the second's over the rest)
    const size_t half = chain.size() / 2;
    for (size_t m = 0; m < half; m++) b.tri(I[(size_t)k], chain[m], chain[m + 1], mat, face);
    for (size_t m = half; m + 1 < chain.size(); m++) b.tri(I[(size_t)j], chain[m], chain[m + 1], mat, face);
    b.tri(I[(size_t)k], chain[half], I[(size_t)j], mat, face);
  }
}

// a frame bar along p..q, its face out along `out`, `w` wide, standing from `in` deep inside to a little proud
void bar(Builder& b, vec3 p, vec3 q, vec3 out, float w, float in, int mat) {
  const vec3 W = q - p; const float L = glm::length(W);
  if (L < 0.02f) return;
  const vec3 Wn = W / L;
  vec3 V = out - Wn * glm::dot(out, Wn); if (glm::dot(V, V) < 1e-8f) return;
  V = glm::normalize(V);
  const vec3 U = glm::cross(V, Wn);
  const float proud = 0.035f;
  b.cbox((p + q) * 0.5f + V * ((proud - in) * 0.5f), U, V, Wn, vec3(w * 0.5f, (proud + in) * 0.5f, L * 0.5f + w * 0.3f), 0.f, mat);
}

struct Ring { float z = 0; std::vector<vec2> out, in; };

// the ring between the outer and the room's sections at an open end (the next module's bulkhead or room meets it)
void endRing(Builder& b, const Shape& s, float z, vec3 face, int mat) {
  std::vector<vec2> ho, hi;
  if (!sectionAt(s, z, false, ho)) return;
  if (!sectionAt(s, z, true, hi)) { std::vector<vec3> V; for (const vec2& p : fullSection(ho)) V.push_back(at(p, z)); b.poly(V, mat, face); return; }
  const std::vector<vec2> O = fullSection(ho), I = fullSection(hi);
  for (size_t k = 0; k < O.size(); k++) { const size_t j = (k + 1) % O.size(); b.quad(at(O[k], z), at(O[j], z), at(I[j], z), at(I[k], z), mat, face); }
}

// an open polyline's or a closed outline's band: the outline grown by `grow` (out; in when negative) at z - w/2 .. z + w/2,
// its face (toward where it grows) and its sides
void band(Builder& b, const std::vector<vec2>& P, bool closed, float z, float w, float grow, int mat, int sideMat) {
  if (P.size() < 2) return;
  const std::vector<vec2> G = grownOutline(P, grow, closed);
  const float z0 = z - w * 0.5f, z1 = z + w * 0.5f;
  vec2 c(0); for (const vec2& p : P) c += p / (float)P.size();
  const size_t n = P.size();
  for (size_t i = 0; i < (closed ? n : n - 1); i++) {
    const size_t j = (i + 1) % n;
    const vec2 m = (G[i] + G[j]) * 0.5f, o = (P[i] + P[j]) * 0.5f;
    const vec2 d = m - o;
    b.quad(at(G[i], z0), at(G[j], z0), at(G[j], z1), at(G[i], z1), mat, vec3(d.x, d.y, 0.f));   // (its face, toward where it grows)
    b.quad(at(P[i], z0), at(P[j], z0), at(G[j], z0), at(G[i], z0), sideMat, -AZ);
    b.quad(at(P[i], z1), at(P[j], z1), at(G[j], z1), at(G[i], z1), sideMat, AZ);
  }
  if (!closed) for (size_t e : {(size_t)0, n - 1}) {   // (an open band's two ends)
    const size_t k = e == 0 ? 1 : n - 2;
    const vec2 t = glm::normalize(P[e] - P[k]);
    b.quad(at(P[e], z0), at(G[e], z0), at(G[e], z1), at(P[e], z1), sideMat, vec3(t.x, t.y, 0.f));
  }
}

} // namespace

std::vector<vec2> grownOutline(const std::vector<vec2>& P, float d, bool closed) {
  const size_t n = P.size();
  std::vector<vec2> G(n);
  if (n < 2) return P;
  float area = 0; for (size_t i = 0; i < n; i++) { const vec2 a = P[i], c = P[(i + 1) % n]; area += a.x * c.y - c.x * a.y; }
  const float o = area >= 0 ? 1.f : -1.f;   // (counter-clockwise: the outward normal of a -> c is (dy, -dx))
  auto nrm = [&](size_t i, size_t j) { const vec2 e = P[j] - P[i]; const float L = glm::length(e); return L < 1e-6f ? vec2(0) : vec2(e.y, -e.x) * (o / L); };
  for (size_t k = 0; k < n; k++) {
    const bool first = !closed && k == 0, last = !closed && k + 1 == n;
    vec2 n1 = first ? vec2(0) : nrm((k + n - 1) % n, k), n2 = last ? vec2(0) : nrm(k, (k + 1) % n);
    if (glm::dot(n1, n1) < 1e-8f) n1 = n2;
    if (glm::dot(n2, n2) < 1e-8f) n2 = n1;
    vec2 m = n1 + n2; const float ml = glm::length(m);
    m = ml > 1e-6f ? m / ml : n1;
    G[k] = P[k] + m * (d / std::max(0.5f, glm::dot(m, n1)));
  }
  return G;
}
void ringBand(Builder& b, const std::vector<vec2>& P, float z, float w, float grow, int mat, int sideMat) { band(b, P, true, z, w, grow, mat, sideMat); }

ModuleLook roomCoreLook() {
  const RoomPics& R = roomPics();
  ModuleLook L;
  L.outer = {M_PLATE_D, M_PLATE_B, M_PLATE, M_PLATE_C, M_PLATE_B, M_PLATE};
  L.inner = {R.deck, R.skirt, R.wall, R.timber, R.timber, R.ceiling};
  L.glass = R.glass; L.bulkhead = R.bulkhead; L.tunnel = R.bulkhead; L.flange = M_MID_B;
  L.ceilingGlow = M_GLOW_AMBER; L.ceilingW = 0.26f; L.barGlow = M_GLOW_AMBER; L.barPoint = 2;
  return L;
}

RingSpec ringSpecOf(const json& p, const Shape& S) {
  RingSpec r;
  r.zFore = std::min(S.zBack(), S.zNose()); r.zBack = std::max(S.zBack(), S.zNose());
  auto nums = [&](const char* k) { std::vector<float> v; if (p.contains(k) && p[k].is_array()) for (const json& x : p[k]) if (x.is_number()) v.push_back(x.get<float>()); return v; };
  auto zs = [&](const char* k) { std::vector<float> v; for (float m : nums(k)) v.push_back(S.hull(vec3(0, 0, m)).z); return v; };
  r.frames = zs("frames"); r.grooves = zs("grooves"); r.hatches = zs("hatches");
  const auto rl = nums("rails");
  if (rl.size() >= 3) { r.railX = rl[0] * S.metre; r.railW = rl[1] * S.metre; r.railY = S.hull(vec3(0, rl[2], 0)).y; }
  r.seed = (u32)p.value("flankSeed", 7);
  r.frameProud = p.value("frameProud", r.frameProud);
  r.screens = p.value("screens", r.screens);
  r.kitFlanks = p.value("kitFlanks", r.kitFlanks);
  return r;
}

void ringOutside(Builder& b, const Shape& S, const RingSpec& r) {
  std::vector<vec2> h;
  if (!sectionAt(S, (r.zFore + r.zBack) * 0.5f, false, h) || h.size() < 5) return;
  // (the section's points: the keel's corner 0, the flank's foot 1, its waist 2, its top 3, the roof's corner 4)
  const float x = h[1].x, y0 = h[1].y, y1 = h[3].y, len = r.zBack - r.zFore;
  for (int side : {-1, 1}) {
    if (!r.kitFlanks) break;
    FlankSpec f; f.side = side; f.x = x; f.xIn = x - 0.4f; f.z0 = r.zFore; f.z1 = r.zBack; f.y0 = y0; f.y1 = y1;
    f.seed = r.seed * 2u + (side > 0 ? 1u : 0u); f.lightCols = r.lightCols; f.louvreCols = r.louvreCols; f.screens = r.screens;
    for (const auto& [s, hole] : r.holes) if (s == side) f.holes.push_back(hole);
    flank(b, f);
    ShoulderSpec sh; sh.side = side; sh.x = x; sh.yTop = y1; sh.xr = h[4].x; sh.yRoof = h[4].y; sh.z0 = r.zFore; sh.z1 = r.zBack;
    sh.seed = r.seed + 3u + (side > 0 ? 1u : 0u); sh.hatches = false;
    shoulder(b, sh);
  }
  // the frame rings: raised bands round the whole section (inside the span at its ends)
  for (float z : r.frames) {
    const float zc = std::clamp(z, r.zFore + r.frameW * 0.5f, r.zBack - r.frameW * 0.5f);
    std::vector<vec2> hz; if (!sectionAt(S, zc, false, hz) || hz.size() < 5) continue;
    std::vector<vec2> P;   // (from one flank's foot up over the roof and down to the other's: the keel and its chamfers left smooth)
    for (size_t k = 1; k < hz.size(); k++) P.push_back(hz[k]);
    for (size_t k = hz.size(); k-- > 1;) P.push_back(vec2(-hz[k].x, hz[k].y));
    band(b, P, false, zc, r.frameW, r.frameProud, M_MID_B, M_RIM_DARK);
    if (!b.detail) continue;
    for (float s : {-1.f, 1.f}) for (float yb : {y0 + 0.35f, y1 - 0.35f})   // (bolt heads on the band at the flank's foot and top)
      b.stud(vec3((hz[1].x + r.frameProud) * s, yb, zc), AX * s, AZ, 0.07f, 0.07f, 0.03f, M_RIM_LIGHT, 0.02f);   // (on the band where it is)
  }
  if (!b.detail) return;
  // V grooves across the roof, the keel and the keel's chamfers: a dark seam with a lit lip on its aft side
  for (float z : r.grooves) {
    if (z <= r.zFore + 0.2f || z >= r.zBack - 0.2f) continue;
    std::vector<vec2> hz; if (!sectionAt(S, z, false, hz)) continue;
    auto seam = [&](vec2 a, vec2 c) {   // across a facet a..c, faced out
      const vec2 d = c - a, nn = glm::normalize(vec2(-d.y, d.x)), mid = (a + c) * 0.5f;
      const vec2 out = glm::dot(nn, mid - vec2(0.f, (hz.front().y + hz.back().y) * 0.5f)) >= 0 ? nn : -nn, oo = out * 0.012f;
      b.quad(at(a + oo, z - 0.05f), at(c + oo, z - 0.05f), at(c + oo, z + 0.05f), at(a + oo, z + 0.05f), M_SEAM, vec3(out.x, out.y, 0));
      b.quad(at(a + oo, z + 0.05f), at(c + oo, z + 0.05f), at(c + oo, z + 0.08f), at(a + oo, z + 0.08f), M_RIM_LIGHT, vec3(out.x, out.y, 0), 1.05f);
    };
    seam(vec2(-hz[4].x, hz[4].y), hz[4]);                        // the roof
    seam(vec2(-hz[0].x, hz[0].y), hz[0]);                        // the keel
    for (float s : {-1.f, 1.f}) seam(vec2(hz[0].x * s, hz[0].y), vec2(hz[1].x * s, hz[1].y));   // its chamfers
  }
  // hatch plates on the roof, a pair of light squares either side of each
  for (float z : r.hatches) {
    std::vector<vec2> hz; if (!sectionAt(S, z, false, hz)) continue;
    const float yr = hz[4].y;
    const int hm[2] = {M_PLATE_E, M_STENCIL};
    b.plate(vec3(-0.8f, yr, z + 0.65f), AX, -AZ, AY, 1.6f, 1.3f, 2, 1, hm, 2, 0.07f);
    b.stud(vec3(0.f, yr + 0.07f, z), AY, AX, 0.18f, 0.32f, 0.05f, M_RIM_MID, 0.03f);   // (its handle)
    for (float s : {-1.f, 1.f}) b.plate1(vec3(s < 0 ? -hz[4].x + 0.25f : hz[4].x - 0.85f, yr, z + 0.3f), AX, -AZ, AY, 0.6f, 0.6f, M_LIGHT, 0.05f);
  }
  // the rails along under the keel
  if (r.railW > 0.f) for (float s : {-1.f, 1.f}) {
    const float yk = h[0].y + 0.02f;
    b.cbox(vec3(r.railX * s, (yk + r.railY) * 0.5f, (r.zFore + r.zBack) * 0.5f), AX, AY, AZ, vec3(r.railW, (yk - r.railY) * 0.5f, len * 0.5f - 0.15f), 0.05f, M_DARK, M_RIM_DARK);
  }
  // inside: a timber rib round the room's walls and ceiling at each frame, beams across the ceiling at the grooves
  const RoomPics& R = roomPics();
  static const int timber = registerHullMaterial("sk_skin_wood_m", 0x6A4A2E, MK_FILL);   // (the rooms' timber laid by position along a beam)
  auto room = [&](float z, bool ceilingOnly) {
    std::vector<vec2> hi; if (!sectionAt(S, z, true, hi) || hi.size() < 5) return std::vector<vec2>();
    std::vector<vec2> P;   // (up the right from the floor's corner, across the ceiling, down the left: the floor left clear)
    const int k0 = ceilingOnly ? 3 : 0;
    for (int k = k0; k < (int)hi.size(); k++) P.push_back(hi[(size_t)k]);
    for (int k = (int)hi.size() - 1; k >= k0; k--) P.push_back(vec2(-hi[(size_t)k].x, hi[(size_t)k].y));
    return P;
  };
  for (float z : r.frames) {
    const float zc = std::clamp(z, r.zFore + 0.2f, r.zBack - 0.2f);
    const auto P = room(zc, false);
    if (P.size() >= 2) band(b, P, false, zc, 0.3f, -0.1f, timber, R.bulkhead);
  }
  for (float z : r.grooves) {
    if (z <= r.zFore + 0.3f || z >= r.zBack - 0.3f) continue;
    const auto P = room(z, true);
    if (P.size() >= 2) band(b, P, false, z, 0.22f, -0.07f, timber, R.bulkhead);
  }
}

const RoomPics& roomPics() {
  static const RoomPics P{registerHullMaterial("sk_window_glass", 0xD8C4A0, MK_GLASS), registerHullMaterial("sk_carbon_deck", 0x2E2B2A, MK_PLATE),
                          registerHullMaterial("sk_skin_lower_m", 0x5C5650, MK_PLATE), registerHullMaterial("sk_skin_upper_m", 0x6E6862, MK_PLATE),
                          registerHullMaterial("sk_skin_wood_m", 0x2E4A6A, MK_PLATE), registerHullMaterial("sk_skin_upper_m", 0x6E6862, MK_PLATE),
                          registerHullMaterial("sk_skin_ceil_ma", 0x5E5852, MK_PLATE), registerHullMaterial("sk_skin_dark", 0x4A4642, MK_FILL)};
  return P;
}
float shapeRoofAt(const Shape& s, float z) { std::vector<vec2> h; return sectionAt(s, z, false, h) ? h.back().y : 0.f; }
float shapeKeelAt(const Shape& s, float z) { std::vector<vec2> h; return sectionAt(s, z, false, h) ? h.front().y : 0.f; }
void rod(Builder& b, vec3 p, vec3 q, float h, int mat) {
  const vec3 W = glm::normalize(q - p), U = glm::normalize(glm::cross(std::fabs(W.y) < 0.9f ? AY : AX, W)), V = glm::cross(W, U);
  b.cbox((p + q) * 0.5f, U, V, W, vec3(h, h, glm::length(q - p) * 0.5f), h * 0.4f, mat);
}

void platePatch(Builder& b, vec3 p00, vec3 p10, vec3 p11, vec3 p01, int mat, vec3 out, float cell) {
  const float lu = std::max(glm::length(p10 - p00), glm::length(p11 - p01)), lv = std::max(glm::length(p01 - p00), glm::length(p11 - p10));
  if (lu < 1e-3f || lv < 1e-3f) {   // (a sliver: a fill, unless it has no area at all)
    const vec3 n = glm::cross(p11 - p00, p01 - p10);
    if (glm::dot(n, n) > 1e-12f) b.quad(p00, p10, p11, p01, matPlate(mat) ? M_MID : mat, out);
    return;
  }
  if (!b.detail || !matPlate(mat)) { b.quad(p00, p10, p11, p01, matPlate(mat) ? M_MID : mat, out); return; }
  const int nu = std::max(1, (int)std::lround(lu / cell)), nv = std::max(1, (int)std::lround(lv / cell));
  auto P = [&](int i, int j) { const float u = (float)i / (float)nu, v = (float)j / (float)nv; return glm::mix(glm::mix(p00, p10, u), glm::mix(p01, p11, u), v); };
  for (int j = 0; j < nv; j++) for (int i = 0; i < nu; i++) {
    const vec3 q00 = P(i, j), q10 = P(i + 1, j), q11 = P(i + 1, j + 1), q01 = P(i, j + 1);
    const vec3 n = glm::cross(q11 - q00, q01 - q10);   // (twice its area)
    if (glm::dot(n, n) < 1e-8f) { if (glm::dot(n, n) > 1e-13f) b.quad(q00, q10, q11, q01, M_MID, out); continue; }   // (a sliver: a fill; none at all: nothing)
    // (Builder::cell takes the corners as seen from outside: top left, top right, bottom right, bottom left)
    if (glm::dot(glm::cross(q01 - q00, q11 - q00), out) >= 0.f) b.cell(q00, q10, q11, q01, mat);
    else b.cell(q10, q00, q01, q11, mat);
  }
}

std::vector<vec2> pieceSection(const float* h, int n) {
  std::vector<vec2> out;
  for (int k = 0; k < n; k++) {
    const float a1 = (float)k * TAU / (float)n, a2 = (float)(k + 1) * TAU / (float)n;
    const float c1 = std::cos(a1), s1 = std::sin(a1), c2 = std::cos(a2), s2 = std::sin(a2), det = c1 * s2 - s1 * c2;
    const float h1 = h[k], h2 = h[(k + 1) % n];
    out.push_back(vec2((h1 * s2 - h2 * s1) / det, (c1 * h2 - c2 * h1) / det));
  }
  return out;
}

void measuredPieces(Builder& b, const Shape& S, const json& pieces) {
  // (the shape's own frame: x by the metre, y from its floor, z from its flange toward its nose)
  const mat4 M = glm::translate(mat4(1), vec3(0, -S.floorY * S.metre, S.zFlange)) * glm::scale(mat4(1), vec3(S.metre, S.metre, S.dir * S.metre));
  measuredPiecesAt(b, M, pieces);
}

void measuredPiecesAt(Builder& b, const mat4& M, const json& pieces) {
  if (!pieces.is_array()) return;
  const mat3 N = glm::transpose(glm::inverse(mat3(M)));   // (a direction's way in hull space: the faces' outward ways)
  for (const json& pc : pieces) {
    if (!pc.is_object() || !pc.contains("st") || !pc["st"].is_array()) continue;
    const std::string m = pc.value("mat", std::string("plate"));
    const int mat = m == "dark" ? M_DARK : m == "mid" ? M_MID_B : M_PLATE, capMat = m == "plate" ? M_MID_B : mat;
    std::vector<std::pair<float, std::vector<vec2>>> secs;
    int n = 0;
    for (const json& r : pc["st"]) {
      if (!r.is_array() || r.size() < 9) continue;
      if (n == 0) n = (int)r.size() - 1;
      if ((int)r.size() - 1 != n) continue;
      std::vector<float> h; for (int k = 0; k < n; k++) h.push_back(r[(size_t)k + 1].get<float>());
      secs.push_back({r[0].get<float>(), pieceSection(h.data(), n)});
    }
    if (secs.size() < 2) continue;
    const bool mirror = pc.value("mirror", true);
    // its axis: "z" along the module (a section across it: x, y), "y" up (a section across: x, z), "x" across (z, y)
    const std::string ax = pc.value("axis", std::string("z"));
    const int iu = ax == "x" ? 2 : 0, iv = ax == "y" ? 2 : 1, ia = ax == "x" ? 0 : ax == "y" ? 1 : 2;
    for (float side : mirror ? std::vector<float>{1.f, -1.f} : std::vector<float>{1.f}) {
      auto H = [&](vec2 p, float z) { vec3 r(0); r[iu] = p.x; r[iv] = p.y; r[ia] = z; r.x *= side; return vec3(M * vec4(r, 1.f)); };
      auto Dir = [&](vec3 d) { d.x *= side; return glm::normalize(N * d); };
      for (size_t i = 0; i + 1 < secs.size(); i++) {
        const auto &A = secs[i].second, &B = secs[i + 1].second;
        const float za = secs[i].first, zb = secs[i + 1].first;
        for (int k = 0; k < n; k++) {
          const int j = (k + 1) % n;
          const float an = (float)j * TAU / (float)n;   // (the facet between corners k and k+1 lies on line k+1: it faces that way)
          vec3 o(0); o[iu] = std::cos(an); o[iv] = std::sin(an);
          const vec3 out = Dir(o);
          platePatch(b, H(A[(size_t)k], za), H(A[(size_t)j], za), H(B[(size_t)j], zb), H(B[(size_t)k], zb), out.y < -0.5f ? M_PLATE_D : mat, out);
        }
      }
      for (int e = 0; e < 2; e++) {   // its ends
        const auto& E = e == 0 ? secs.front() : secs.back();
        std::vector<vec3> P; for (const vec2& q : E.second) P.push_back(H(q, E.first));
        vec3 f(0); f[ia] = e == 0 ? -1.f : 1.f;
        b.poly(P, capMat, Dir(f));
      }
    }
  }
}

void moduleMesh(Builder& b, const Shape& s, const ModuleLook& L) {
  if (s.st.size() < 2) return;
  const int n = s.points(), F = n + 1, last = (int)s.st.size() - 1;
  const vec3 fwd(0, 0, s.dir);   // toward the nose
  auto glassAt = [&](int i, int f) { return i >= 0 && i < last && s.st[(size_t)i].glass[(size_t)f] != 0; };
  auto patchOut = [&](vec3 p00, vec3 p10, vec3 p11, vec3 p01, const std::vector<vec2>& sec) {
    const vec3 mid = (p00 + p10 + p11 + p01) * 0.25f, c(0.f, middleOf(sec).y, mid.z);
    return mid - c;
  };
  // ---- the outside: each facet between stations, plates or glass; frames round the glass
  for (int i = 0; i < last; i++) {
    const Station &A = s.st[(size_t)i], &B = s.st[(size_t)i + 1];
    for (int f = 0; f < F; f++) for (int side : {1, -1}) {
      if ((f == 0 || f == n) && side < 0) continue;
      if (s.gapAt(i, f, side)) continue;   // (left open: a part fills it)
      vec2 a0, a1, b0, b1; facetEdge(A.out, f, side, a0, a1); facetEdge(B.out, f, side, b0, b1);
      const vec3 p00 = at(a0, A.z), p10 = at(a1, A.z), p11 = at(b1, B.z), p01 = at(b0, B.z);
      const vec3 out = patchOut(p00, p10, p11, p01, A.out);
      if (!glassAt(i, f)) { platePatch(b, p00, p10, p11, p01, pick(L.outer, f, M_PLATE), out); continue; }
      b.quad(p00, p10, p11, p01, b.detail ? L.glass : M_DARK, out);
      if (!b.detail) continue;
      // frames: along its edges where plate meets it (its lower edge always: between two glass facets, a corner bar), across
      // where the glass starts and ends and at the stations named
      const vec3 o = glm::normalize(out);
      const int fb = f == n ? n - 1 : f + 1;
      bar(b, p00, p01, o, L.frameW, 0.2f, L.frame);
      if (!glassAt(i, fb) || f == 0 || f == n) bar(b, p10, p11, o, L.frameW, 0.2f, L.frame);
      const bool crossA = i == 0 || !glassAt(i - 1, f) || std::find(L.crossAt.begin(), L.crossAt.end(), i) != L.crossAt.end();
      if (crossA) bar(b, p00, p10, o, L.frameW, 0.2f, L.frame);
      if (i + 1 == last || !glassAt(i + 1, f)) bar(b, p01, p11, o, L.frameW, 0.2f, L.frame);
      if (f == n) for (float m : L.mullions) for (float sx : {-1.f, 1.f})   // (the top's panes)
        if (m < std::min(a0.x, b0.x) - 0.05f) bar(b, vec3(m * sx, A.out.back().y, A.z), vec3(m * sx, B.out.back().y, B.z), o, L.frameW * 0.8f, 0.15f, L.frame);
    }
  }
  // ---- the nose's face, and the flange's (the next module's face against it), a doorway through it
  {
    std::vector<vec2> P = fullSection(s.st.back().out);
    std::vector<vec3> V; for (const vec2& p : P) V.push_back(at(p, s.st.back().z));
    if (!s.openFront) b.poly(V, matPlate(L.nose) ? M_MID_B : L.nose, fwd);   // (a free polygon: a fill, its picture by position)
    else endRing(b, s, s.zNose(), fwd, matPlate(L.flange) ? M_MID_B : L.flange);
    if (!s.openBack) holedFace(b, fullSection(s.st.front().out), vec2(0.f, s.doorY), s.door && b.detail ? s.doorR : 0.f, s.zBack(), L.flange, -fwd, 16, doorSill(s));
    else endRing(b, s, s.zBack(), -fwd, matPlate(L.flange) ? M_MID_B : L.flange);
  }
  if (!b.detail) return;
  // ---- the inside: rings from the bulkhead's face to the nose (each station's sections, the first where the room starts)
  std::vector<Ring> R;
  auto ring = [&](float z) { Ring r; r.z = z; if (sectionAt(s, z, false, r.out) && sectionAt(s, z, true, r.in)) R.push_back(r); };
  ring(s.zRoom());
  for (const Station& t : s.st) if ((t.z - s.zRoom()) * s.dir > 1e-3f && !t.in.empty()) ring(t.z);
  if (R.size() < 2) return;
  std::vector<int> iv(R.size() - 1);
  for (size_t j = 0; j + 1 < R.size(); j++) { std::vector<vec2> h; int k = 0; sectionAt(s, (R[j].z + R[j + 1].z) * 0.5f, false, h, &k); iv[j] = k; }
  auto gl = [&](int j, int f) { return j >= 0 && j < (int)iv.size() && s.st[(size_t)iv[(size_t)j]].glass[(size_t)f] != 0; };
  const int wallFill = L.bulkhead >= 0 ? L.bulkhead : M_MID_B;
  for (size_t j = 0; j + 1 < R.size(); j++) {
    const Ring &A = R[j], &B = R[j + 1];
    for (int f = 0; f < F; f++) for (int side : {1, -1}) {
      if ((f == 0 || f == n) && side < 0) continue;
      if (s.gapAt(iv[j], f, side, true)) continue;   // (left open: a part fills it)
      vec2 a0, a1, b0, b1; facetEdge(A.in, f, side, a0, a1); facetEdge(B.in, f, side, b0, b1);
      const vec3 q00 = at(a0, A.z), q10 = at(a1, A.z), q11 = at(b1, B.z), q01 = at(b0, B.z);
      const vec3 in = -patchOut(q00, q10, q11, q01, A.in);
      if (!gl((int)j, f)) {
        platePatch(b, q00, q10, q11, q01, pick(L.inner, f, M_MID), in);
        if (L.barGlow >= 0 && f == L.barPoint + 1 && f > 0 && f < n) {   // the cool light bar along the wall at its point (this facet's foot)
          const vec3 up = glm::normalize(q00 - q10) * 0.05f, inn = glm::normalize(in) * 0.025f, lo = -up;
          b.quad(q00 + inn + lo, q01 + inn + lo, q01 + inn + up, q00 + inn + up, L.barGlow, in);
        }
        if (f == n && L.ceilingGlow >= 0) {   // the light run down the ceiling's middle
          const float hw = std::min(L.ceilingW * 0.5f, std::min(a0.x, b0.x) * 0.5f);
          if (hw > 0.04f) b.quad(vec3(-hw, a0.y - 0.02f, A.z), vec3(hw, a0.y - 0.02f, A.z), vec3(hw, b0.y - 0.02f, B.z), vec3(-hw, b0.y - 0.02f, B.z), L.ceilingGlow, -AY);
        }
        continue;
      }
      // a window: the wall's thickness round it (its reveal) where plate meets it, along and across
      vec2 o0, o1, r0, r1; facetEdge(A.out, f, side, o0, o1); facetEdge(B.out, f, side, r0, r1);
      const vec3 p00 = at(o0, A.z), p10 = at(o1, A.z), p11 = at(r1, B.z), p01 = at(r0, B.z), gm = (p00 + p10 + p11 + p01) * 0.25f;
      auto reveal = [&](vec3 a, vec3 c, vec3 d, vec3 e) { b.quad(a, c, d, e, L.reveal, gm - (a + c + d + e) * 0.25f); };
      const int fa = f == 0 ? 1 : f - 1, fb = f == n ? n - 1 : f + 1;
      if (!gl((int)j, fa) || f == 0 || f == n) reveal(p00, p01, q01, q00);
      if (!gl((int)j, fb) || f == 0 || f == n) reveal(p10, p11, q11, q10);
      if (!gl((int)j - 1, f)) reveal(p00, p10, q10, q00);
      if (!gl((int)j + 1, f)) reveal(p01, p11, q11, q01);
      // the cool light run along a side window's foot, inside
      if (L.sillGlow >= 0 && f > 0 && f < n && !gl((int)j, f - 1)) {
        const vec3 up = glm::normalize(q10 - q00) * 0.07f, inn = glm::normalize(in) * 0.02f;
        b.quad(q00 + inn, q01 + inn, q01 + inn + up, q00 + inn + up, L.sillGlow, in);
      }
    }
  }
  // ---- the bulkhead's face toward the room, its doorway a short tunnel through to the flange, a lit ring round it
  const vec2 dc(0.f, s.doorY);
  const float sill = doorSill(s);
  if (!s.openBack) holedFace(b, fullSection(R.front().in), dc, s.door ? s.doorR : 0.f, R.front().z, wallFill, fwd, 16, sill);
  if (s.door && !s.openBack) {
    const int segs = 16;
    std::vector<vec3> P0, P1, G0, G1;
    for (int k = 0; k < segs; k++) {
      const float a = TAU * ((float)k + 0.5f) / (float)segs;
      vec2 h = dc + vec2(std::cos(a), std::sin(a)) * s.doorR; h.y = std::max(h.y, sill);
      vec2 g = dc + vec2(std::cos(a), std::sin(a)) * (s.doorR + 0.09f); g.y = std::max(g.y, sill);
      P0.push_back(at(h, s.zBack())); P1.push_back(at(h, R.front().z));
      G0.push_back(at(h, R.front().z + s.dir * 0.015f)); G1.push_back(at(g, R.front().z + s.dir * 0.015f));
    }
    for (int k = 0; k < segs; k++) {
      const int j = (k + 1) % segs;
      const vec3 m = (P0[(size_t)k] + P0[(size_t)j]) * 0.5f;
      b.quad(P0[(size_t)k], P0[(size_t)j], P1[(size_t)j], P1[(size_t)k], L.tunnel, vec3(0.f, s.doorY, m.z) - m);   // (facing in to the doorway's middle)
      if (L.doorGlow >= 0 && G0[(size_t)k].y > 0.01f && G0[(size_t)j].y > 0.01f) b.quad(G0[(size_t)k], G0[(size_t)j], G1[(size_t)j], G1[(size_t)k], L.doorGlow, fwd);
    }
  }
  // ---- the room's front closed (inside the nose; an open front: the next module's)
  if (!s.openFront) {
    std::vector<vec3> V; for (const vec2& p : fullSection(R.back().in)) V.push_back(at(p, R.back().z));
    b.poly(V, wallFill, -fwd);
  }
}

} // namespace dq::hull
