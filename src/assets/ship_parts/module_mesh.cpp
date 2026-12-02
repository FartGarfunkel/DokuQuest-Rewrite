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
void holedFace(Builder& b, const std::vector<vec2>& P, vec2 c, float r, float z, int mat, vec3 face, int segs = 16) {
  if (r <= 0.f) { std::vector<vec3> V; for (const vec2& p : P) V.push_back(at(p, z)); b.poly(V, mat, face); return; }
  std::vector<vec3> O, I;
  for (int k = 0; k < segs; k++) {
    const float a = TAU * ((float)k + 0.5f) / (float)segs;
    const vec2 d(std::cos(a), std::sin(a));
    vec2 h = c + d * r; h.y = std::max(h.y, 0.f);   // (the doorway's sill flat on the floor)
    O.push_back(at(rayHit(P, c, d), z)); I.push_back(at(h, z));
  }
  for (int k = 0; k < segs; k++) { const int j = (k + 1) % segs; b.quad(I[(size_t)k], I[(size_t)j], O[(size_t)j], O[(size_t)k], mat, face); }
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

} // namespace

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
  if (lu < 1e-3f || lv < 1e-3f) { if (lu + lv > 1e-3f) b.quad(p00, p10, p11, p01, matPlate(mat) ? M_MID : mat, out); return; }
  if (!b.detail || !matPlate(mat)) { b.quad(p00, p10, p11, p01, matPlate(mat) ? M_MID : mat, out); return; }
  const int nu = std::max(1, (int)std::lround(lu / cell)), nv = std::max(1, (int)std::lround(lv / cell));
  auto P = [&](int i, int j) { const float u = (float)i / (float)nu, v = (float)j / (float)nv; return glm::mix(glm::mix(p00, p10, u), glm::mix(p01, p11, u), v); };
  for (int j = 0; j < nv; j++) for (int i = 0; i < nu; i++) {
    const vec3 q00 = P(i, j), q10 = P(i + 1, j), q11 = P(i + 1, j + 1), q01 = P(i, j + 1);
    const vec3 n = glm::cross(q11 - q00, q01 - q10);   // (twice its area)
    if (glm::dot(n, n) < 1e-8f) { b.quad(q00, q10, q11, q01, M_MID, out); continue; }   // (a sliver: a fill)
    // (Builder::cell takes the corners as seen from outside: top left, top right, bottom right, bottom left)
    if (glm::dot(glm::cross(q01 - q00, q11 - q00), out) >= 0.f) b.cell(q00, q10, q11, q01, mat);
    else b.cell(q10, q00, q01, q11, mat);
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
    if (!s.openBack) holedFace(b, fullSection(s.st.front().out), vec2(0.f, s.doorY), s.door && b.detail ? s.doorR : 0.f, s.zBack(), L.flange, -fwd);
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
  if (!s.openBack) holedFace(b, fullSection(R.front().in), dc, s.door ? s.doorR : 0.f, R.front().z, wallFill, fwd);
  if (s.door && !s.openBack) {
    const int segs = 16;
    std::vector<vec3> P0, P1, G0, G1;
    for (int k = 0; k < segs; k++) {
      const float a = TAU * ((float)k + 0.5f) / (float)segs;
      vec2 h = dc + vec2(std::cos(a), std::sin(a)) * s.doorR; h.y = std::max(h.y, 0.f);
      vec2 g = dc + vec2(std::cos(a), std::sin(a)) * (s.doorR + 0.09f); g.y = std::max(g.y, 0.f);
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
