// assets/station_hull.cpp — see station_hull.h. How it's made:
//   body     the body shape's planes (the main faces, then planes across every edge and corner: the chamfers), cut flat at
//            the front where the mouth is; each face found by clipping a wide square on its plane by all the others
//   faces    the face's own plane dark (the seams), raised plates over it in a grid (a plate's edges bevelled), a margin of
//            seam round the face's edge; plates near the middle in the livery band; some plates with a row of lit windows,
//            some with a vent box or a tank; the chamfer faces carry a lit strip down their length
//   mouth    the front face with the tube's opening, a thick frame stood off it (lit round its inner edge, floodlights round
//            its outside), the frame's tunnel to the tube's front; afar, the tube's walls inside with gate rings of light
//   ring     round the long axis at the body's middle: a chamfered section swept round, spokes to the body; or arcs of it
//   top/bottom, nav lights, the approach's beacons
#include "assets/station_hull.h"
#include "gen/station_realm.h"
#include <map>
#include <mutex>

namespace dq::hull {

bool StationShape::inside(vec3 p, float margin) const {
  for (auto& [n, d] : planes) if (glm::dot(n, p - centre) > d - margin) return false;
  return true;
}

namespace {

using Poly = std::vector<vec3>;
const vec3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);
constexpr float PHI = 1.6180340f;

// keep the part of a convex polygon where dot(n, p) <= d
Poly clip(const Poly& P, vec3 n, float d) {
  Poly out;
  const size_t k = P.size();
  for (size_t i = 0; i < k; i++) {
    const vec3 a = P[i], b = P[(i + 1) % k];
    const float da = glm::dot(n, a) - d, db = glm::dot(n, b) - d;
    if (da <= 0) out.push_back(a);
    if ((da < 0 && db > 0) || (da > 0 && db < 0)) out.push_back(a + (b - a) * (da / (da - db)));
  }
  // (drop corners closer than a hair: the planes' meeting lines)
  Poly o2;
  for (const vec3& q : out) if (o2.empty() || glm::distance(o2.back(), q) > 1e-3f) o2.push_back(q);
  while (o2.size() > 1 && glm::distance(o2.front(), o2.back()) < 1e-3f) o2.pop_back();
  return o2;
}
float polyArea(const Poly& P, vec3 n) { vec3 s(0); for (size_t i = 0; i < P.size(); i++) s += glm::cross(P[i], P[(i + 1) % P.size()]); return 0.5f * glm::dot(s, n); }
vec3 centroid(const Poly& P) { vec3 c(0); for (auto& q : P) c += q; return P.empty() ? c : c / (float)P.size(); }

// ---------------------------------------------------------------- the builder
struct B {
  std::vector<Quad>& out;
  float yLo = 0, yHi = 1;
  u8 part = P_BODY;
  vec2 uvOff{0};
  u32 seed = 1;
  explicit B(std::vector<Quad>& o) : out(o) {}
  u32 rnd() { seed = seed * 1664525u + 1013904223u; return seed >> 8; }
  float frand() { return (rnd() & 0xFFFF) / 65536.f; }
  float sh(float y) const { return 0.85f + 0.15f * std::clamp((y - yLo) / std::max(1.f, yHi - yLo), 0.f, 1.f); }

  void quad(vec3 a, vec3 b, vec3 c, vec3 d, int mat, vec3 face, float k = 1.f) {
    vec3 n = glm::cross(c - a, d - b);
    if (glm::dot(n, n) < 1e-10f) { n = glm::cross(b - a, c - a); if (glm::dot(n, n) < 1e-10f) return; }
    Quad q; q.mat = (u8)mat; q.part = part;
    if (glm::dot(n, face) < 0) { std::swap(b, d); n = -n; }
    q.p[0] = a; q.p[1] = b; q.p[2] = c; q.p[3] = d;
    if (b == c) { q.p[1] = c; q.p[2] = d; q.p[3] = d; }
    else if (a == b) { q.p[0] = b; q.p[1] = c; q.p[2] = d; q.p[3] = d; }
    n = glm::normalize(n);
    vec3 V = std::fabs(n.y) < 0.8f ? -Y + n * n.y : Z - n * n.z;
    if (glm::dot(V, V) < 1e-8f) V = X - n * n.x;
    V = glm::normalize(V);
    const vec3 U = glm::cross(n, V);
    for (int i = 0; i < 4; i++) { q.uv[i] = vec2(glm::dot(q.p[i], U), glm::dot(q.p[i], V)) + uvOff; q.shade[i] = sh(q.p[i].y) * k; }
    out.push_back(q);
  }
  void tri(vec3 a, vec3 b, vec3 c, int mat, vec3 face, float k = 1.f) { quad(a, b, c, c, mat, face, k); }
  void poly(const Poly& P, int mat, vec3 face, float k = 1.f) {
    if (P.size() < 3) return;
    size_t i = 1;
    for (; i + 2 < P.size(); i += 2) quad(P[0], P[i], P[i + 1], P[i + 2], mat, face, k);
    if (i + 1 < P.size()) tri(P[0], P[i], P[i + 1], mat, face, k);
  }
  // a raised plate: the outline P on a surface of normal n, stood `proud` off it, its top shrunk by bev (the bevel)
  void plate(const Poly& P, vec3 n, int mat, float proud, float bev) {
    if (P.size() < 3) return;
    const vec3 c = centroid(P);
    Poly T;
    for (const vec3& q : P) { const vec3 to = c - q; const float L = glm::length(to); T.push_back(q + (L > bev * 1.5f ? to / L * bev : to * 0.4f) + n * proud); }
    const vec2 keep = uvOff; uvOff = vec2(frand(), frand()) * 4.f;
    poly(T, mat, n);
    for (size_t i = 0; i < P.size(); i++) {
      const size_t j = (i + 1) % P.size();
      const vec3 m = (P[i] + P[j]) * 0.5f;
      quad(P[i], P[j], T[j], T[i], mat, (m - c) + n * 0.5f, 1.08f);
    }
    uvOff = keep;
  }
  // a box chamfered round W, both ends capped (an eight-sided prism)
  void cbox(vec3 c, vec3 U, vec3 V, vec3 W, vec3 h, float ch, int mat, int endMat = -1) {
    ch = std::min({ch, h.x * 0.45f, h.y * 0.45f});
    const vec2 s[8] = {{h.x, h.y - ch}, {h.x - ch, h.y}, {-h.x + ch, h.y}, {-h.x, h.y - ch}, {-h.x, -h.y + ch}, {-h.x + ch, -h.y}, {h.x - ch, -h.y}, {h.x, -h.y + ch}};
    Poly A, Bk;
    for (auto& q : s) { A.push_back(c + U * q.x + V * q.y - W * h.z); Bk.push_back(c + U * q.x + V * q.y + W * h.z); }
    for (int i = 0; i < 8; i++) { const int j = (i + 1) % 8; quad(A[i], A[j], Bk[j], Bk[i], mat, (A[i] + A[j]) * 0.5f - (c - W * h.z)); }
    const int e = endMat < 0 ? mat : endMat;
    poly(A, e, -W); poly(Bk, e, W);
  }
  // an n-sided prism (a shaft) from a to b, radii r0 -> r1, capped
  void prism(vec3 a, vec3 b, float r0, float r1, int n, int mat, bool cap0 = true, bool cap1 = true, int capMat = -1) {
    const vec3 W = glm::normalize(b - a);
    vec3 U = glm::cross(W, std::fabs(W.y) < 0.9f ? Y : X); U = glm::normalize(U);
    const vec3 V = glm::cross(W, U);
    Poly A, Bk;
    for (int i = 0; i < n; i++) { const float t = 6.2831853f * (i + 0.5f) / n; const vec3 d = U * std::cos(t) + V * std::sin(t); A.push_back(a + d * r0); Bk.push_back(b + d * r1); }
    for (int i = 0; i < n; i++) { const int j = (i + 1) % n; quad(A[i], A[j], Bk[j], Bk[i], mat, (A[i] + A[j] + Bk[i] + Bk[j]) * 0.25f - (a + b) * 0.5f); }
    const int cm = capMat < 0 ? mat : capMat;
    if (cap0 && r0 > 0.01f) poly(A, cm, -W);
    if (cap1 && r1 > 0.01f) poly(Bk, cm, W);
  }
  void light(vec3 c, float r, int mat) { cbox(c, X, Y, Z, vec3(r), r * 0.4f, mat); }
};

int toneMat(int tone, int k) {   // the ships' dark plated values: warm charcoal mostly, a step off, light squares as accents
  static const int T[3][3] = {{M_DARK, M_MID_B, M_LIGHT}, {M_DARK, M_DARK, M_MID}, {M_DARK, M_SEAM, M_MID_B}};

  return T[std::clamp(tone, 0, 2)][k % 3];
}
int bandMat(int band) { return band == 1 ? M_HAZARD : band == 2 ? M_STENCIL : M_BRONZE; }
int lightMat(int l) { return l == 1 ? M_GLOW_AMBER : M_GLOW_AZURE; }

// the room's centre and the body's planes for its shape (inside: dot(n, p - centre) <= d)
StationShape shapeOf(const StationKind& k) {
  StationShape S;
  S.centre = stationBodyCentre();
  const float s = k.scale;
  auto add = [&](vec3 n, float d) { const float L = glm::length(n); S.planes.push_back({n / L, d / L}); };
  switch (k.body) {
    case SB_OCTA: {
      const vec3 a(185 * s, 118 * s, 205 * s);
      for (int sx : {-1, 1}) for (int sy : {-1, 1}) for (int sz : {-1, 1}) add(vec3(sx / a.x, sy / a.y, sz / a.z), 1);
      for (int s1 : {-1, 1}) for (int s2 : {-1, 1}) {   // the edges' chamfers
        add(vec3(s1 / a.x, s2 / a.y, 0), 0.9f); add(vec3(s1 / a.x, 0, s2 / a.z), 0.9f); add(vec3(0, s1 / a.y, s2 / a.z), 0.9f);
      }
      for (int sg : {-1, 1}) { add(vec3(sg / a.x, 0, 0), 0.8f); add(vec3(0, sg / a.y, 0), 0.8f); add(vec3(0, 0, sg / a.z), 0.8f); }   // the corners'
      break;
    }
    case SB_CUBE: {
      const vec3 h(76 * s, 50 * s, 96 * s);
      for (int sg : {-1, 1}) { add(vec3(sg / h.x, 0, 0), 1); add(vec3(0, sg / h.y, 0), 1); add(vec3(0, 0, sg / h.z), 1); }
      for (int s1 : {-1, 1}) for (int s2 : {-1, 1}) {
        add(vec3(s1 / h.x, s2 / h.y, 0), 1.72f); add(vec3(s1 / h.x, 0, s2 / h.z), 1.72f); add(vec3(0, s1 / h.y, s2 / h.z), 1.72f);
      }
      for (int sx : {-1, 1}) for (int sy : {-1, 1}) for (int sz : {-1, 1}) add(vec3(sx / h.x, sy / h.y, sz / h.z), 2.45f);
      break;
    }
    case SB_ICOSA: {
      const vec3 sc(1.18f, 0.78f, 1.32f);   // (an ellipsoid's stretch: long along its axis, low)
      const float r = 112 * s;
      std::vector<vec3> N;
      for (int sx : {-1, 1}) for (int sy : {-1, 1}) for (int sz : {-1, 1}) N.push_back(vec3((float)sx, (float)sy, (float)sz));   // the faces'
      for (int a : {-1, 1}) for (int b : {-1, 1}) { N.push_back(vec3(0, a / PHI, b * PHI)); N.push_back(vec3(a / PHI, b * PHI, 0)); N.push_back(vec3(a * PHI, 0, b / PHI)); }
      for (int a : {-1, 1}) for (int b : {-1, 1}) { N.push_back(vec3(0, a, b * PHI) * 0.62f); N.push_back(vec3(a, b * PHI, 0) * 0.62f); N.push_back(vec3(a * PHI, 0, b) * 0.62f); }   // the corners' (cut a little)
      for (vec3 n : N) { const float L = glm::length(n); vec3 u = n / L; const vec3 m = u / sc; add(m, r * (L < 1.2f ? 1.03f : 1.f)); }
      break;
    }
    case SB_DRUM: {
      const float rx = 84 * s, ry = 62 * s, zb = 92 * s, zf = 100 * s;
      for (int i = 0; i < 8; i++) {
        const float t = 6.2831853f * (i + 0.5f) / 8; const vec2 d(std::cos(t), std::sin(t));
        add(vec3(d.x / rx, d.y / ry, 0), 1);
        add(vec3(d.x / rx, d.y / ry, 0.9f / zb), 1.25f);    // the back's bevel
        add(vec3(d.x / rx, d.y / ry, -0.9f / zf), 1.25f);   // the front's
      }
      add(vec3(0, 0, 1), zb); add(vec3(0, 0, -1), zf);
      break;
    }
    default: break;
  }
  // the front cut flat where the mouth is: a block in front of the tube's field
  add(vec3(0, 0, -1), S.centre.z - (float)(ST_MOUTH_Z - 2));
  return S;
}

// how far from c along dir to the body's surface
float toSurface(const StationShape& S, vec3 c, vec3 dir) {
  float t = 1e9f;
  for (auto& [n, d] : S.planes) { const float a = glm::dot(n, dir); if (a > 1e-5f) t = std::min(t, (d - glm::dot(n, c - S.centre)) / a); }
  return t;
}

// the body's faces: a wide square on each plane, cut by every other
std::vector<std::pair<Poly, vec3>> facesOf(const StationShape& S) {
  std::vector<std::pair<Poly, vec3>> F;
  for (size_t i = 0; i < S.planes.size(); i++) {
    const vec3 n = S.planes[i].first;
    const vec3 o = S.centre + n * S.planes[i].second;
    vec3 U = glm::normalize(glm::cross(n, std::fabs(n.y) < 0.9f ? Y : X));
    const vec3 V = glm::cross(n, U);
    const float R = 2000;
    Poly P = {o - U * R - V * R, o + U * R - V * R, o + U * R + V * R, o - U * R + V * R};
    if (glm::dot(glm::cross(P[1] - P[0], P[2] - P[0]), n) < 0) std::reverse(P.begin(), P.end());
    for (size_t j = 0; j < S.planes.size() && P.size() >= 3; j++) {
      if (j == i) continue;
      const vec3 m = S.planes[j].first;
      P = clip(P, m, S.planes[j].second + glm::dot(m, S.centre));
    }
    if (P.size() >= 3 && polyArea(P, n) > 4.f) F.push_back({P, n});
  }
  return F;
}

// the plates of a face: a grid of cells (size cell) over it, each cut to the face less its margin, gaps between
void panelFace(B& b, const Poly& F, vec3 n, const StationKind& k, float cell, bool small, float yMid) {
  const vec3 c = centroid(F);
  vec3 U = Y - n * glm::dot(Y, n);
  if (glm::length(U) < 0.3f) U = Z - n * glm::dot(Z, n);
  U = glm::normalize(U);
  const vec3 V = glm::cross(n, U);
  // the face less its margin (the seam round its edge)
  Poly inner = F;
  const float margin = small ? 1.2f : 2.2f;
  for (size_t i = 0; i < F.size(); i++) {
    const vec3 a = F[i], e = glm::normalize(F[(i + 1) % F.size()] - a);
    const vec3 w = glm::cross(n, e);   // (in toward the middle, the outline running counter-clockwise)
    inner = clip(inner, -w, -glm::dot(w, a) - margin);
    if (inner.size() < 3) return;
  }
  float u0 = 1e9f, u1 = -1e9f, v0 = 1e9f, v1 = -1e9f;
  for (auto& q : inner) { const float u = glm::dot(q - c, U), v = glm::dot(q - c, V); u0 = std::min(u0, u); u1 = std::max(u1, u); v0 = std::min(v0, v); v1 = std::max(v1, v); }
  const float gap = small ? 0.8f : 1.4f;
  const int nu = std::max(1, (int)std::round((u1 - u0) / cell)), nv = std::max(1, (int)std::round((v1 - v0) / cell));
  const float du = (u1 - u0) / nu, dv = (v1 - v0) / nv;
  const int bm = bandMat(k.band), lm = lightMat(k.lights);
  for (int i = 0; i < nu; i++) for (int j = 0; j < nv; j++) {
    Poly P = inner;
    const float ua = u0 + i * du + gap * 0.5f, ub = u0 + (i + 1) * du - gap * 0.5f, va = v0 + j * dv + gap * 0.5f, vb = v0 + (j + 1) * dv - gap * 0.5f;
    P = clip(P, -U, -(glm::dot(U, c) + ua)); P = clip(P, U, glm::dot(U, c) + ub);
    P = clip(P, -V, -(glm::dot(V, c) + va)); P = clip(P, V, glm::dot(V, c) + vb);
    if (P.size() < 3 || polyArea(P, n) < 3.f) continue;
    const vec3 pc = centroid(P);
    const u32 h = (u32)(i * 73856093) ^ (u32)(j * 19349663) ^ k.seed ^ (u32)(std::fabs(pc.x) * 7 + std::fabs(pc.z) * 13);
    const bool band = !small && std::fabs(pc.y - yMid) < dv * 0.5f + 1.f;
    const int mat = small ? M_BRONZE : band ? bm : toneMat(k.tone, (int)(h % 6 == 1 ? 2 : h % 4 == 0 ? 1 : 0));   // (the chamfers: rust-brown framing)
    b.plate(P, n, mat, small ? 0.5f : 0.9f, small ? 0.35f : 0.7f);
    if (small) continue;
    vec3 top = pc + n * 0.92f;
    const float pw = ub - ua, ph = vb - va;
    if (!band && pw > 14 && ph > 11 && h % 5 != 0) {   // a plate on the plate (the chunky look): a step in from its edges, a step up
      const float in = std::min(pw, ph) * (h % 2 ? 0.18f : 0.26f);
      Poly Q = clip(clip(clip(clip(P, -U, -(glm::dot(U, c) + ua + in)), U, glm::dot(U, c) + ub - in), -V, -(glm::dot(V, c) + va + in)), V, glm::dot(V, c) + vb - in);
      if (Q.size() >= 3) {
        for (vec3& q : Q) q += n * 0.9f;
        b.plate(Q, n, toneMat(k.tone, (int)((h >> 3) % 3)), 0.55f, 0.4f);
        top += n * 0.55f;
      }
    }
    if (h % 3 == 1 && pw > 10 && ph > 6) {   // a row of lit windows across it
      const int win = (h >> 4) % 3 == 0 ? M_GLOW_HOT : (h >> 4) % 3 == 1 ? M_GLOW_AMBER : lm;
      const int nw = std::min(10, (int)(pw / 4.5f));
      for (int w = 0; w < nw; w++) {
        const vec3 wc = top + U * ((w - (nw - 1) * 0.5f) * 4.2f);
        if (!b.out.empty()) {}
        b.quad(wc - U * 1.3f - V * 0.7f, wc + U * 1.3f - V * 0.7f, wc + U * 1.3f + V * 0.7f, wc - U * 1.3f + V * 0.7f, win, n);
      }
    } else if (h % 7 == 2 && pw > 9 && ph > 9) {   // a vent box
      b.cbox(top + n * 1.2f, U, V, n, vec3(std::min(pw, ph) * 0.22f, std::min(pw, ph) * 0.16f, 1.2f), 0.5f, M_DARK, M_VENT);
    } else if (h % 7 == 3 && pw > 9 && ph > 9) {   // a tank lying on it
      const float r = std::min(pw, ph) * 0.14f;
      b.prism(top + n * r - U * pw * 0.3f, top + n * r + U * pw * 0.3f, r, r, 8, M_MID, true, true, M_DARK);
    }
  }
}

void buildBody(B& b, const StationShape& S, const StationKind& k, Poly& front) {
  const auto F = facesOf(S);
  for (auto& [P, n] : F) {
    if (n.z < -0.999f) { front = P; continue; }   // (the front face is built round the mouth)
    const float area = polyArea(P, n);
    const bool chamfer = area < 2600.f;
    b.poly(P, M_SEAM, n);
    panelFace(b, P, n, k, chamfer ? 18.f : 34.f, chamfer, S.centre.y);
    if (chamfer) {   // a lit strip down a chamfer's length
      const vec3 c = centroid(P);
      vec3 lo = P[0], hi = P[0]; float best = 0;
      for (auto& q : P) for (auto& r : P) { const float d = glm::distance(q, r); if (d > best) { best = d; lo = q; hi = r; } }
      const vec3 e = glm::normalize(hi - lo), w = glm::normalize(glm::cross(n, e));
      const vec3 a = c - e * best * 0.36f + n * 0.6f, z = c + e * best * 0.36f + n * 0.6f;
      b.quad(a - w * 0.45f, z - w * 0.45f, z + w * 0.45f, a + w * 0.45f, lightMat(k.lights), n);
    }
  }
}

// the front face round the mouth, the mouth's frame, its tunnel and (afar) the tube's walls
void buildMouth(B& b, const StationShape& S, const StationKind& k, const Poly& front) {
  const float D = (float)STATION_DECK_Y, zf = (float)(ST_MOUTH_Z - 2), zfield = (float)(ST_MOUTH_Z - 1);
  const float hx = (float)ST_TUBE_HX, y0 = D, y1 = D + ST_TUBE_H;
  const vec3 n(0, 0, -1);
  const int lm = lightMat(k.lights);
  // the frame's outline: the opening with a 6-block frame, its corners cut
  const float fx = hx + 6, fy0 = y0 - 6, fy1 = y1 + 6, ch = 4;
  const Poly outer = {{fx - ch, fy0, zf}, {fx, fy0 + ch, zf}, {fx, fy1 - ch, zf}, {fx - ch, fy1, zf}, {-fx + ch, fy1, zf}, {-fx, fy1 - ch, zf}, {-fx, fy0 + ch, zf}, {-fx + ch, fy0, zf}};
  // the front face less the frame's outline: the parts above, below, left and right of it
  if (front.size() >= 3) {   // (its dark base and its plates, round the frame: never across the opening)
    const StationKind& kk = k;
    auto part = [&](const Poly& P) { if (P.size() >= 3 && polyArea(P, n) > 4) { b.poly(P, M_SEAM, n); panelFace(b, P, n, kk, 30.f, false, -1e6f); } };
    part(clip(front, -Y, -fy1)); part(clip(front, Y, fy0));
    const Poly mid = clip(clip(front, Y, fy1), -Y, -fy0);
    part(clip(mid, X, -fx)); part(clip(mid, -X, -fx));
  }
  // the frame stood 4 off the face: its front, its outside, its tunnel back to the field
  const float zt = zf - 4;
  auto at = [&](const Poly& P, float z) { Poly o; for (auto q : P) o.push_back(vec3(q.x, q.y, z)); return o; };
  const Poly ofront = at(outer, zt);
  for (size_t i = 0; i < outer.size(); i++) { const size_t j = (i + 1) % outer.size(); b.quad(outer[i], outer[j], ofront[j], ofront[i], M_MID, (outer[i] + outer[j]) * 0.5f - vec3(0, (y0 + y1) * 0.5f, zf)); }
  // its front: four pieces round the opening
  const int fm = toneMat(k.tone, 1);
  {
    const Poly top = clip(ofront, -Y, -y1), bot = clip(ofront, Y, y0);
    const Poly mid = clip(clip(ofront, Y, y1), -Y, -y0);
    b.poly(top, fm, n); b.poly(bot, fm, n); b.poly(clip(mid, X, -hx), fm, n); b.poly(clip(mid, -X, -hx), fm, n);
  }
  // the tunnel: the opening's four sides from the frame's front back to the field
  const vec3 c0(-hx, y0, zt), c1(hx, y0, zt), c2(hx, y1, zt), c3(-hx, y1, zt);
  auto back = [&](vec3 q) { return vec3(q.x, q.y, zfield); };
  const vec3 mid((0), (y0 + y1) * 0.5f, zt);
  b.quad(c0, c1, back(c1), back(c0), M_DARK, Y); b.quad(c2, c3, back(c3), back(c2), M_DARK, -Y);
  b.quad(c1, c2, back(c2), back(c1), M_DARK, -X); b.quad(c3, c0, back(c0), back(c3), M_DARK, X);
  (void)mid;
  // light round the opening's edge on the frame's front, floodlights round the outside
  const float e = 1.2f, w = 0.9f, zz = zt - 0.05f;
  b.quad({-hx - e - w, y0 - e - w, zz}, {hx + e + w, y0 - e - w, zz}, {hx + e + w, y0 - e, zz}, {-hx - e - w, y0 - e, zz}, lm, n);
  b.quad({-hx - e - w, y1 + e, zz}, {hx + e + w, y1 + e, zz}, {hx + e + w, y1 + e + w, zz}, {-hx - e - w, y1 + e + w, zz}, lm, n);
  b.quad({-hx - e - w, y0 - e, zz}, {-hx - e, y0 - e, zz}, {-hx - e, y1 + e, zz}, {-hx - e - w, y1 + e, zz}, lm, n);
  b.quad({hx + e, y0 - e, zz}, {hx + e + w, y0 - e, zz}, {hx + e + w, y1 + e, zz}, {hx + e, y1 + e, zz}, lm, n);
  for (int i = 0; i < 18; i++) {   // eighteen lamps round the frame
    const float t = (i + 0.5f) / 18.f * 2 * (2 * fx + (fy1 - fy0));
    vec3 p;
    const float W = 2 * fx, H = fy1 - fy0;
    if (t < W) p = vec3(-fx + t, fy0 + 2, zt - 0.6f);
    else if (t < W + H) p = vec3(fx - 2, fy0 + (t - W), zt - 0.6f);
    else if (t < 2 * W + H) p = vec3(fx - (t - W - H), fy1 - 2, zt - 0.6f);
    else p = vec3(-fx + 2, fy1 - (t - 2 * W - H), zt - 0.6f);
    b.light(p, 0.7f, M_GLOW_HOT);
  }
  // the mouth reads from far off: two halos of light stepping out round the frame on the face, in the station's light,
  // and rows of landing lights down either side of it
  for (int r = 0; r < 2; r++) {
    const float gx = fx + 3 + r * 4, gy0 = fy0 - 3 - r * 4, gy1 = fy1 + 3 + r * 4, w2 = 0.8f, zz2 = zf - 0.4f;
    const int m2 = r == 0 ? lm : M_GLOW_HOT;
    b.quad({-gx, gy0, zz2}, {gx, gy0, zz2}, {gx, gy0 + w2, zz2}, {-gx, gy0 + w2, zz2}, m2, n);
    b.quad({-gx, gy1 - w2, zz2}, {gx, gy1 - w2, zz2}, {gx, gy1, zz2}, {-gx, gy1, zz2}, m2, n);
    b.quad({-gx, gy0, zz2}, {-gx + w2, gy0, zz2}, {-gx + w2, gy1, zz2}, {-gx, gy1, zz2}, m2, n);
    b.quad({gx - w2, gy0, zz2}, {gx, gy0, zz2}, {gx, gy1, zz2}, {gx - w2, gy1, zz2}, m2, n);
  }
  for (int i = 0; i < 6; i++) for (float sx : {-1.f, 1.f}) b.light(vec3(sx * (fx + 13), fy0 + 2 + i * (fy1 - fy0 - 4) / 5.f, zf - 1.2f), 1.0f, i % 2 ? M_GLOW_AMBER : M_GLOW_HOT);
  // afar: the tube's walls inside, gate rings of light, the hangar's glow at its end
  const u8 keep = b.part; b.part = P_SHELL;
  const float z1 = (float)ST_TUBE_Z1 + 1;
  const vec3 a0(-hx, y0, zfield), a1(hx, y0, zfield), a2(hx, y1, zfield), a3(-hx, y1, zfield);
  auto zb = [&](vec3 q) { return vec3(q.x, q.y, z1); };
  b.quad(a0, a1, zb(a1), zb(a0), M_DARK, Y); b.quad(a2, a3, zb(a3), zb(a2), M_MID, -Y);
  b.quad(a1, a2, zb(a2), zb(a1), M_MID, -X); b.quad(a3, a0, zb(a0), zb(a3), M_MID, X);
  for (float z : {zfield + 4, zfield + 12, zfield + 20, zfield + 28, zfield + 36}) {
    b.quad({-hx + 0.05f, y0, z}, {-hx + 0.05f, y1, z}, {-hx + 0.05f, y1, z + 1}, {-hx + 0.05f, y0, z + 1}, lm, X);
    b.quad({hx - 0.05f, y0, z}, {hx - 0.05f, y1, z}, {hx - 0.05f, y1, z + 1}, {hx - 0.05f, y0, z + 1}, lm, -X);
    b.quad({-hx, y1 - 0.05f, z}, {hx, y1 - 0.05f, z}, {hx, y1 - 0.05f, z + 1}, {-hx, y1 - 0.05f, z + 1}, lm, -Y);
  }
  for (int i = 0; i < 8; i++) b.light(vec3((i - 3.5f) * 4.f, y0 + 0.3f, z1 - 1.5f), 0.6f, M_GLOW_AMBER);
  b.part = keep;
  // the approach's beacons: pairs out in front of the mouth, every 24 blocks to 200 out
  for (int i = 1; i <= 8; i++) {
    const float z = zt - 24.f * i;
    for (float x : {-hx - 10, hx + 10}) {
      const vec3 p(x, (y0 + y1) * 0.5f, z);
      b.cbox(p, X, Y, Z, vec3(1.0f, 1.0f, 1.0f), 0.45f, i % 2 ? M_GLOW_AZURE : lm);
    }
  }
  (void)S;
}

// the hangar seen from outside its rooms (part P_SHELL: through the mouth from afar, or round your ship docked on its build
// pad, render/station_layer.cpp): its floor with the four pads set in it, the side decks, ribbed walls lit at deck height,
// the ceiling's light runs and the pads' floodlights, the lit concourse through the back, the tube's mouth in the front wall
void buildHangarShell(B& b, const StationKind& k) {
  const u8 keep = b.part; b.part = P_SHELL;
  const float D = (float)STATION_DECK_Y, H = D + ST_HANGAR_H, x0 = -(float)ST_HANGAR_HX, x1 = (float)ST_HANGAR_HX, z0 = (float)ST_HANGAR_Z0, z1 = (float)ST_HANGAR_Z1 + 1;
  const float th = (float)ST_TUBE_HX, deck = D + ST_DECK_UP, dw = (float)ST_DECK_W;
  const int lm = lightMat(k.lights);
  // the floor in plates, the pads over it
  for (float z = z0; z < z1; z += 10.f) for (float x = x0; x < x1; x += 12.f) {
    const float xb = std::min(x + 12.f, x1), zbb = std::min(z + 10.f, z1);
    b.quad({x, D, z}, {xb, D, z}, {xb, D, zbb}, {x, D, zbb}, ((int)(x + z) / 2) % 3 ? M_DARK : M_MID_B, Y);
  }
  for (int i = 0; i < 4; i++) {
    const ivec3 c = stationPadCentre(i);
    const float px0 = c.x - ST_PAD_W / 2.f, px1 = c.x + ST_PAD_W / 2.f, pz0 = c.z - ST_PAD_L / 2.f, pz1 = c.z + ST_PAD_L / 2.f, y = D + 0.05f;
    b.quad({px0, y, pz0}, {px1, y, pz0}, {px1, y, pz1}, {px0, y, pz1}, M_DARK, Y);
    const float e = 1.f, y2 = D + 0.08f;
    b.quad({px0, y2, pz0}, {px1, y2, pz0}, {px1, y2, pz0 + e}, {px0, y2, pz0 + e}, M_HAZARD, Y);
    b.quad({px0, y2, pz1 - e}, {px1, y2, pz1 - e}, {px1, y2, pz1}, {px0, y2, pz1}, M_HAZARD, Y);
    b.quad({px0, y2, pz0}, {px0 + e, y2, pz0}, {px0 + e, y2, pz1}, {px0, y2, pz1}, M_HAZARD, Y);
    b.quad({px1 - e, y2, pz0}, {px1, y2, pz0}, {px1, y2, pz1}, {px1 - e, y2, pz1}, M_HAZARD, Y);
    for (int j = 0; j < 10; j++) {   // its ring of lights
      const float t = j / 10.f * 2 * (ST_PAD_W + ST_PAD_L) - 0.01f, w = ST_PAD_W - 4.f, l = ST_PAD_L - 4.f;
      vec3 p = t < w ? vec3(px0 + 2 + t, y2, pz0 + 2) : t < w + l ? vec3(px1 - 2, y2, pz0 + 2 + (t - w)) : t < 2 * w + l ? vec3(px1 - 2 - (t - w - l), y2, pz1 - 2) : vec3(px0 + 2, y2, pz1 - 2 - (t - 2 * w - l));
      b.quad(p + vec3(-0.4f, 0.02f, -0.4f), p + vec3(0.4f, 0.02f, -0.4f), p + vec3(0.4f, 0.02f, 0.4f), p + vec3(-0.4f, 0.02f, 0.4f), M_GLOW_AZURE, Y);
    }
    for (int j = -1; j <= 1; j++) {   // its floodlights overhead
      const vec3 f((float)c.x, H - 0.05f, c.z + j * 9.f);
      b.quad(f + vec3(-1.f, 0, -1.f), f + vec3(1.f, 0, -1.f), f + vec3(1.f, 0, 1.f), f + vec3(-1.f, 0, 1.f), M_GLOW_HOT, -Y);
    }
  }
  // the ceiling, its light runs every twelve
  b.quad({x0, H, z0}, {x1, H, z0}, {x1, H, z1}, {x0, H, z1}, M_DARK, -Y);
  for (float z = z0 + 6; z < z1; z += 12.f) b.quad({x0 + dw, H - 0.05f, z}, {x1 - dw, H - 0.05f, z}, {x1 - dw, H - 0.05f, z + 1}, {x0 + dw, H - 0.05f, z + 1}, M_GLOW_HOT, -Y);
  // the long walls: ribbed, a lit strip at the decks, the decks themselves with their edges and undersides
  for (float sx : {-1.f, 1.f}) {
    const float wx = sx < 0 ? x0 : x1, in = -sx;
    b.quad({wx, D, z0}, {wx, D, z1}, {wx, H, z1}, {wx, H, z0}, M_MID_B, vec3(in, 0, 0));
    b.quad({wx + in * 0.05f, deck + 1.6f, z0}, {wx + in * 0.05f, deck + 1.6f, z1}, {wx + in * 0.05f, deck + 2.2f, z1}, {wx + in * 0.05f, deck + 2.2f, z0}, lm, vec3(in, 0, 0));
    for (float z = z0 + 12; z < z1; z += 12.f) b.cbox(vec3(wx + in * 0.4f, (D + H) * 0.5f, z), Y, X, Z, vec3(ST_HANGAR_H * 0.5f, 0.4f, 0.6f), 0.15f, M_BRONZE);
    const float de = wx + in * dw;
    b.quad({wx, deck, z0}, {de, deck, z0}, {de, deck, z1}, {wx, deck, z1}, M_MID, Y);                    // its top
    b.quad({wx, deck - 1, z0}, {de, deck - 1, z0}, {de, deck - 1, z1}, {wx, deck - 1, z1}, M_SEAM, -Y);  // its underside
    b.quad({de, deck - 1, z0}, {de, deck - 1, z1}, {de, deck, z1}, {de, deck, z0}, M_DARK, vec3(in, 0, 0));   // its edge
    b.quad({de + in * 0.05f, deck + 1.0f, z0}, {de + in * 0.05f, deck + 1.0f, z1}, {de + in * 0.05f, deck + 1.15f, z1}, {de + in * 0.05f, deck + 1.15f, z0}, M_GLOW_AZURE, vec3(in, 0, 0));   // its railing's light
  }
  // the back: the lit concourse under the wall; the front: the wall round the tube's mouth
  {   // the concourse behind it, a room of its own: its floor, its lit ceiling, its back wall with the core's window glowing
    const float cz = (float)ST_CONC_Z1 - 1, cy = D + ST_CONC_H;
    b.quad({x0, D, z1}, {x1, D, z1}, {x1, D, cz}, {x0, D, cz}, M_MID_B, Y);
    b.quad({x0, cy, z1}, {x1, cy, z1}, {x1, cy, cz}, {x0, cy, cz}, M_DARK, -Y);
    for (float z = z1 + 4; z < cz; z += 6.f) b.quad({x0 + 4, cy - 0.05f, z}, {x1 - 4, cy - 0.05f, z}, {x1 - 4, cy - 0.05f, z + 1}, {x0 + 4, cy - 0.05f, z + 1}, M_GLOW_HOT, -Y);
    b.quad({x0, D, cz}, {x1, D, cz}, {x1, cy, cz}, {x0, cy, cz}, M_MID_B, -Z);
    b.quad({-6, D + 1, cz - 0.05f}, {6, D + 1, cz - 0.05f}, {6, D + 10, cz - 0.05f}, {-6, D + 10, cz - 0.05f}, M_GLOW_AMBER, -Z);   // (the core's glow)
    for (float sx : {-1.f, 1.f}) b.quad({sx * x1, D, z1}, {sx * x1, D, cz}, {sx * x1, cy, cz}, {sx * x1, cy, z1}, M_MID_B, vec3(-sx, 0, 0));
    b.quad({x0, D + ST_DECK_UP, cz - 9}, {x1, D + ST_DECK_UP, cz - 9}, {x1, D + ST_DECK_UP, cz}, {x0, D + ST_DECK_UP, cz}, M_MID, Y);   // (its mezzanine)
    b.quad({x0, D + ST_DECK_UP - 1, cz - 9}, {x1, D + ST_DECK_UP - 1, cz - 9}, {x1, D + ST_DECK_UP, cz - 9}, {x0, D + ST_DECK_UP, cz - 9}, M_DARK, -Z);
  }
  b.quad({x0, D + ST_CONC_H, z1}, {x1, D + ST_CONC_H, z1}, {x1, H, z1}, {x0, H, z1}, M_MID_B, -Z);
  b.quad({x0, D, z0}, {-th, D, z0}, {-th, H, z0}, {x0, H, z0}, M_MID_B, Z);
  b.quad({th, D, z0}, {x1, D, z0}, {x1, H, z0}, {th, H, z0}, M_MID_B, Z);
  b.part = keep;
}

// the core in its well behind the concourse's window (inside the body: hidden by the hull from outside, seen through the
// window from the concourse and the pads): a faceted glowing sphere, two tilted rings round it, its cradle's arms
void buildCore(B& b, const StationKind& k) {
  const vec3 c(0, (float)STATION_DECK_Y + 5.f, (float)(ST_CORE_Z0 + ST_CORE_Z1) * 0.5f);
  const float r = 6.5f;
  const int rings = 6, segs = 12;
  for (int i = 0; i < rings; i++) for (int j = 0; j < segs; j++) {
    auto P = [&](int ri, int sj) { const float la = 3.14159f * (-0.5f + (float)ri / rings), lo = 6.2831853f * sj / segs; return c + vec3(std::cos(la) * std::cos(lo), std::sin(la), std::cos(la) * std::sin(lo)) * r; };
    const vec3 a = P(i, j), bb = P(i, j + 1), cc = P(i + 1, j + 1), d = P(i + 1, j);
    b.quad(a, bb, cc, d, (i + j) % 3 == 0 ? M_GLOW_HOT : lightMat(k.lights) == M_GLOW_AZURE ? M_GLOW_AZURE : M_GLOW_AMBER, (a + cc) * 0.5f - c);
  }
  for (int t = 0; t < 2; t++) {   // two rings round it, tilted
    const float tilt = t ? 0.5f : -0.5f;
    for (int j = 0; j < 20; j++) {
      const float a0 = 6.2831853f * j / 20, a1 = 6.2831853f * (j + 1) / 20, R = r + 2.2f;
      auto at = [&](float a) { return c + vec3(std::cos(a) * R, std::sin(a) * R * std::sin(tilt), std::sin(a) * R * std::cos(tilt)); };
      b.prism(at(a0), at(a1), 0.45f, 0.45f, 6, M_MID, false, false);
    }
  }
  for (float sx : {-1.f, 1.f}) b.cbox(c + vec3(sx * (r + 3.f), -2.f, 0), X, Y, Z, vec3(1.f, 6.f, 1.f), 0.3f, M_BRONZE, M_DARK);   // its cradle
}

// the structure kit (sim/station_kind.h), each piece as the station's seed has it: bands of lit windows round the body,
// docking arms out of its flanks with a lit collar and a pad at their ends, panel arrays on trusses (solar: ribbed dark
// panes; radiators: vented fins), antenna masts with dishes on its back, clusters of tanks banded in rust at its stern
void buildKit(B& b, const StationShape& S, const StationKind& k) {
  const vec3 c = S.centre;
  const int lm = lightMat(k.lights);
  u32 hs = k.seed * 2654435761u + 17;
  auto rnd = [&]() { hs = hs * 1664525u + 1013904223u; return (float)((hs >> 8) & 0xFFFF) / 65536.f; };
  float reach = 0;
  for (int i = 0; i < 8; i++) { const float t = 6.2831853f * i / 8; reach = std::max(reach, toSurface(S, c, vec3(std::cos(t), std::sin(t), 0))); }
  // windows: a row on every side face each band's level crosses, stood off the plates
  const auto F = facesOf(S);
  for (int i = 0; i < k.bands; i++) {
    const float y = c.y + 9.f + i * 11.f * (i % 2 ? -1.f : 1.f) * ((i + 1) / 2);
    for (auto& [P, n] : F) {
      if (std::fabs(n.y) > 0.8f || n.z < -0.999f) continue;
      Poly st = clip(clip(P, Y, y + 0.9f), -Y, -(y - 0.9f));
      if (st.size() < 3) continue;
      vec3 U = glm::cross(Y, n); if (glm::length(U) < 0.2f) continue; U = glm::normalize(U);
      float u0 = 1e9f, u1 = -1e9f; for (auto& q : st) { u0 = std::min(u0, glm::dot(q, U)); u1 = std::max(u1, glm::dot(q, U)); }
      for (float u = u0 + 3.f; u + 2.6f < u1 - 3.f; u += 4.f) {
        Poly w = clip(clip(st, -U, -u), U, u + 2.6f);
        if (w.size() < 3) continue;
        for (vec3& q : w) q += n * 2.4f;
        const int m = ((int)(u * 7.3f) % 5 == 0) ? M_GLOW_HOT : ((int)(u * 3.1f) % 3 == 0) ? lm : M_GLOW_AMBER;
        b.poly(w, m, n);
      }
    }
  }
  // docking arms
  for (int a = 0; a < k.arms; a++) {
    const float s = a % 2 ? 1.f : -1.f, za = c.z + (k.arms > 2 ? (a < 2 ? -38.f : 28.f) : -12.f);
    const vec3 dir = glm::normalize(vec3(s, -0.12f, 0));
    const vec3 st = vec3(c.x, c.y - 4, za) + dir * (toSurface(S, vec3(c.x, c.y - 4, za), dir) - 2.f);
    const float L = 55.f + 15.f * rnd();
    const vec3 en = st + dir * L;
    const vec3 V = glm::normalize(glm::cross(dir, Z)), W = Z;
    b.cbox((st + en) * 0.5f, dir, V, W, vec3(L * 0.5f, 3.f, 4.f), 1.2f, M_MID_B, M_DARK);
    for (int r = 1; r < 4; r++) b.cbox(st + dir * (L * r / 4.f), dir, V, W, vec3(0.8f, 3.6f, 4.6f), 0.4f, M_BRONZE);   // its collars along it
    // the docking collar at its end, its ring lit, a pad under it with lamps at its corners
    b.prism(en - dir * 2.5f, en + dir * 2.5f, 8.f, 8.f, 10, M_DARK, true, true, M_MID);
    b.prism(en + dir * 2.5f, en + dir * 2.8f, 6.2f, 6.2f, 10, lm, false, true);
    const vec3 pc = en - Y * 9.f;
    b.cbox(pc, X, Y, Z, vec3(9.f, 0.8f, 9.f), 0.6f, M_DARK, M_HAZARD);
    b.prism(en - Y * 8.f, en - Y * 1.f, 1.2f, 1.2f, 6, M_MID, false, false);
    for (float dx : {-8.f, 8.f}) for (float dz : {-8.f, 8.f}) b.light(pc + vec3(dx, 1.f, dz), 0.6f, M_GLOW_HOT);
  }
  // panel arrays
  for (int a = 0; a < k.arrays; a++) {
    const float s = a % 2 ? 1.f : -1.f, yo = (a < 2 ? 1.f : -1.f) * (14.f + 6.f * rnd());
    const float za = c.z + 42.f;
    const vec3 st = vec3(c.x, c.y + yo, za), dir = vec3(s, 0, 0);
    const float x0 = toSurface(S, st, dir) - 2.f, x1 = reach + 22.f, len = 70.f + 25.f * rnd();
    b.cbox(st + dir * ((x0 + x1 + len) * 0.5f), X, Y, Z, vec3((x1 + len - x0) * 0.5f, 1.2f, 1.2f), 0.4f, M_MID, M_DARK);   // the truss
    const int pane = k.arrayKind ? M_VENT : M_LOUVRE;
    for (float x = x1; x < x1 + len - 4; x += 12.f) {
      const float xa = x, xb = std::min(x + 11.f, x1 + len);
      for (float sgn : {1.f, -1.f}) {   // (both faces)
        const float yy = c.y + yo + sgn * 0.5f;
        auto P = [&](float px, float pz) { return vec3(s * px + c.x, yy, za + pz); };
        b.quad(P(xa, -13), P(xb, -13), P(xb, 13), P(xa, 13), pane, Y * sgn);
      }
      b.cbox(vec3(c.x + s * (xa - 0.3f), c.y + yo, za), X, Y, Z, vec3(0.4f, 0.8f, 13.6f), 0.2f, M_MID);   // its frame between panes
    }
    b.light(vec3(c.x + s * (x1 + len), c.y + yo, za), 0.9f, s < 0 ? M_NAV_RED : M_NAV_GREEN);
  }
  // masts with dishes on its back
  for (int m = 0; m < k.masts; m++) {
    const float ang = 1.1f + m * 1.9f, dx = std::cos(ang) * (18.f + 14.f * rnd()), dz = 30.f + std::sin(ang) * 22.f;
    const vec3 p0(c.x + dx, c.y, c.z + dz);
    const float t = toSurface(S, p0, Y);
    if (t > 400) continue;
    const vec3 base = p0 + Y * (t - 0.5f);
    const float hgt = 22.f + 24.f * rnd();
    b.prism(base, base + Y * hgt, 1.3f, 0.8f, 6, M_MID, false, true);
    b.cbox(base + Y * (hgt * 0.6f), X, Y, Z, vec3(7.f, 0.5f, 0.5f), 0.2f, M_DARK);
    const vec3 dd = glm::normalize(vec3(std::cos(ang * 2.f), 0.6f, std::sin(ang * 2.f)));
    const vec3 dc = base + Y * (hgt * 0.75f);
    b.prism(dc, dc + dd * 3.f, 1.f, 6.f + 3.f * rnd(), 10, M_LIGHT, true, false);   // the dish
    b.light(base + Y * (hgt + 0.6f), 0.7f, M_NAV_RED);
  }
  // tank clusters at the stern (and under it)
  for (int tk = 0; tk < k.tanks; tk++) {
    const vec3 dir = tk == 0 ? Z : glm::normalize(vec3(0, -0.6f, 0.8f));
    const vec3 s0 = c + dir * (toSurface(S, c, dir) - 3.f);
    for (int i = 0; i < 3; i++) {
      const vec3 off = vec3((i - 1) * 13.f, (i % 2) * 9.f - 4.f, 0);
      const vec3 a = s0 + off, e = s0 + off + dir * 24.f;
      b.prism(a, e, 5.5f, 5.5f, 12, M_MID_B, true, true, M_DARK);
      for (float f : {0.25f, 0.75f}) b.prism(a + (e - a) * f - dir * 0.6f, a + (e - a) * f + dir * 0.6f, 5.9f, 5.9f, 12, M_BRONZE);
      b.light(e + dir * 0.6f, 0.6f, i == 1 ? lm : M_GLOW_AMBER);
    }
    b.prism(s0 - X * 13.f + dir * 12.f, s0 + X * 13.f + dir * 12.f, 1.2f, 1.2f, 6, M_DARK, false, false);   // the pipe across them
  }
}

// the ring round the long axis at the body's middle (or arcs of it), on spokes
void buildRing(B& b, const StationShape& S, const StationKind& k) {
  if (k.ring == SR_NONE) return;
  const vec3 c = S.centre;
  float reach = 0;
  for (int i = 0; i < 8; i++) { const float t = 6.2831853f * i / 8; reach = std::max(reach, toSurface(S, c, vec3(std::cos(t), std::sin(t), 0))); }
  const float R = reach + 34.f, hw = 9.f, ht = 5.5f;   // its radius; its half width (along the axis), half thickness
  const int segs = 40;
  const int lm = lightMat(k.lights), tm = toneMat(k.tone, 0);
  auto inArc = [&](float t) {
    if (k.ring == SR_FULL) return true;
    const float span = 6.2831853f / k.arcs, f = std::fmod(t + 6.2831853f, span) / span;
    return f > 0.15f && f < 0.85f;
  };
  auto ptAt = [&](float t, float rr, float zz) { return c + vec3(std::cos(t) * rr, std::sin(t) * rr, zz); };
  for (int i = 0; i < segs; i++) {
    const float t0 = 6.2831853f * i / segs, t1 = 6.2831853f * (i + 1) / segs, tm2 = (t0 + t1) * 0.5f;
    if (!inArc(tm2)) continue;
    // the section: an octagon, (radial, along z)
    const vec2 sec[8] = {{ht, hw - 2}, {ht - 2, hw}, {-ht + 2, hw}, {-ht, hw - 2}, {-ht, -hw + 2}, {-ht + 2, -hw}, {ht - 2, -hw}, {ht, -hw + 2}};
    for (int s = 0; s < 8; s++) {
      const int s2 = (s + 1) % 8;
      const vec3 a = ptAt(t0, R + sec[s].x, sec[s].y), bq = ptAt(t1, R + sec[s].x, sec[s].y), cq = ptAt(t1, R + sec[s2].x, sec[s2].y), d = ptAt(t0, R + sec[s2].x, sec[s2].y);
      const vec3 mid = ptAt(tm2, R, 0);
      const bool outerFace = s == 7 || s == 0;   // (the outer rim)
      b.quad(a, bq, cq, d, outerFace ? tm : (s == 1 || s == 5) ? M_MID : M_DARK, (a + bq + cq + d) * 0.25f - mid);
    }
    if (i % 2 == 0) {   // a lit window on each side of the rim
      for (float zz : {hw + 0.05f, -hw - 0.05f}) {
        const vec3 p = ptAt(tm2, R, zz), u = vec3(-std::sin(tm2), std::cos(tm2), 0), r = vec3(std::cos(tm2), std::sin(tm2), 0);
        b.quad(p - u * 2.2f - r * 1.1f, p + u * 2.2f - r * 1.1f, p + u * 2.2f + r * 1.1f, p - u * 2.2f + r * 1.1f, i % 4 ? M_GLOW_AMBER : lm, vec3(0, 0, zz));
      }
    }
    // the arc's ends capped
    auto cap = [&](float t, float sgn) {
      Poly P; for (auto& q : sec) P.push_back(ptAt(t, R + q.x, q.y));
      b.poly(P, M_DARK, vec3(-std::sin(t), std::cos(t), 0) * sgn);
    };
    if (!inArc(t0 - 0.01f)) cap(t0, -1);
    if (!inArc(t1 + 0.01f)) cap(t1, 1);
  }
  // spokes: four on a full ring, one at each arc's middle
  std::vector<float> sp;
  if (k.ring == SR_FULL) for (int i = 0; i < 4; i++) sp.push_back(6.2831853f * (i + 0.5f) / 4);
  else for (int i = 0; i < k.arcs; i++) sp.push_back(6.2831853f * (i + 0.5f) / k.arcs);
  for (float t : sp) {
    const vec3 dir(std::cos(t), std::sin(t), 0);
    const float s0 = toSurface(S, c, dir) - 2.f;
    const vec3 a = c + dir * s0, e = c + dir * (R - ht + 0.5f);
    const vec3 W = dir, U = glm::normalize(glm::cross(W, Z)), V = glm::cross(W, U);
    b.cbox((a + e) * 0.5f, U, Z, W, vec3(3.5f, 5.f, glm::length(e - a) * 0.5f), 1.2f, M_MID, M_DARK);
    b.light(e - dir * 3.f + Z * 5.3f, 0.6f, lm); b.light(e - dir * 3.f - Z * 5.3f, 0.6f, lm);
    (void)V;
  }
}

// the feature on top and the one underneath
void buildFeatures(B& b, const StationShape& S, const StationKind& k) {
  const vec3 c = S.centre;
  const float sTop = toSurface(S, c, Y), sBot = toSurface(S, c, -Y);
  const vec3 top = c + Y * (sTop - 1.f), bot = c - Y * (sBot - 1.f);
  const int tm = toneMat(k.tone, 0), lm = lightMat(k.lights);
  switch (k.top) {
    case ST_DOME: {
      const float r = 30.f * k.scale;
      b.prism(top - Y * 2.f, top + Y * 6.f, r + 2, r + 2, 16, M_MID, false, false);   // its collar
      const int rings = 4, segs = 16;
      for (int i = 0; i < rings; i++) for (int j = 0; j < segs; j++) {
        auto P = [&](int ri, int sj) { const float la = 1.5707963f * ri / rings, lo = 6.2831853f * sj / segs; return top + Y * 6.f + vec3(std::cos(la) * std::cos(lo) * r, std::sin(la) * r * 0.75f, std::cos(la) * std::sin(lo) * r); };
        const vec3 a = P(i, j), bb = P(i, j + 1), cc = P(i + 1, j + 1), d = P(i + 1, j);
        const int mat = ((i + j) % 5 == 0 && i < 3) ? M_GLOW_AMBER : (j % 4 == 0 ? M_MID : M_SEAM);
        b.quad(a, bb, cc, d, mat, (a + cc) * 0.5f - (top + Y * 6.f));
      }
      break;
    }
    case ST_TOWER: {
      const float r = 15.f * k.scale;
      b.prism(top - Y * 2.f, top + Y * 42.f, r, r * 0.9f, 8, tm, false, true, M_DARK);
      b.prism(top + Y * 42.f, top + Y * 46.f, r * 1.6f, r * 1.5f, 8, M_DARK);
      b.prism(top + Y * 46.f, top + Y * 76.f, r * 0.6f, r * 0.5f, 8, M_MID, false, true, M_DARK);
      for (int i = 0; i < 8; i++) { const float t = 6.2831853f * (i + 0.5f) / 8; b.quad(top + vec3(std::cos(t) * (r + 0.1f), 30, std::sin(t) * (r + 0.1f)) + vec3(-std::sin(t), 0, std::cos(t)) * 3.f, top + vec3(std::cos(t) * (r + 0.1f), 30, std::sin(t) * (r + 0.1f)) - vec3(-std::sin(t), 0, std::cos(t)) * 3.f, top + vec3(std::cos(t) * (r + 0.1f), 32, std::sin(t) * (r + 0.1f)) - vec3(-std::sin(t), 0, std::cos(t)) * 3.f, top + vec3(std::cos(t) * (r + 0.1f), 32, std::sin(t) * (r + 0.1f)) + vec3(-std::sin(t), 0, std::cos(t)) * 3.f, i % 2 ? M_GLOW_AMBER : lm, vec3(std::cos(t), 0, std::sin(t))); }
      b.light(top + Y * 78.f, 1.4f, M_NAV_RED);
      break;
    }
    case ST_MAST: {
      b.prism(top - Y * 2.f, top + Y * 120.f, 2.2f, 1.2f, 6, M_MID, false, true);
      for (float h : {40.f, 80.f}) b.cbox(top + Y * h, X, Y, Z, vec3(18.f, 0.9f, 0.9f), 0.3f, M_DARK);
      b.prism(top + Y * 60.f + Z * 2.f, top + Y * 60.f + Z * 12.f, 2.f, 16.f, 12, M_LIGHT, true, false);   // the dish
      b.light(top + Y * 121.f, 1.2f, M_NAV_RED);
      break;
    }
    case ST_PODS: {
      for (int i = 0; i < 5; i++) {
        const float t = 6.2831853f * i / 5 + 0.3f;
        const vec3 p = top + vec3(std::cos(t) * 22.f, 6.f + (i % 2) * 4.f, std::sin(t) * 22.f);
        b.prism(top, p, 2.5f, 2.5f, 6, M_DARK, false, false);
        b.cbox(p + Y * 5.f, X, Y, Z, vec3(9.f, 5.f, 9.f) * (0.8f + 0.1f * (i % 3)), 2.f, tm, M_DARK);
        b.quad(p + vec3(-4, 5, 9.4f), p + vec3(4, 5, 9.4f), p + vec3(4, 6.4f, 9.4f), p + vec3(-4, 6.4f, 9.4f), M_GLOW_AMBER, Z);
      }
      b.light(top + Y * 3.f, 1.f, M_NAV_WHITE);
      break;
    }
    default: break;
  }
  switch (k.bottom) {
    case SBT_WHEEL: {
      b.prism(bot + Y * 2.f, bot - Y * 34.f, 7.f, 6.f, 8, M_MID, false, true, M_DARK);
      const float R = 52.f * k.scale;
      const vec3 wc = bot - Y * 26.f;
      const int segs = 28;
      for (int i = 0; i < segs; i++) {
        const float t0 = 6.2831853f * i / segs, t1 = 6.2831853f * (i + 1) / segs;
        b.prism(wc + vec3(std::cos(t0) * R, 0, std::sin(t0) * R), wc + vec3(std::cos(t1) * R, 0, std::sin(t1) * R), 4.5f, 4.5f, 6, i % 2 ? tm : M_MID, false, false);
        if (i % 3 == 0) b.light(wc + vec3(std::cos(t0) * (R + 4.6f), 0, std::sin(t0) * (R + 4.6f)), 0.7f, i % 2 ? M_GLOW_AMBER : lm);
      }
      for (int i = 0; i < 6; i++) { const float t = 6.2831853f * i / 6; b.prism(wc, wc + vec3(std::cos(t) * R, 0, std::sin(t) * R), 1.6f, 1.6f, 6, M_DARK, false, false); }
      break;
    }
    case SBT_SPIRE: {
      b.prism(bot + Y * 2.f, bot - Y * 150.f, 9.f, 0.8f, 8, M_MID, false, false);
      for (int i = 1; i <= 4; i++) { const float f = i / 5.f; b.prism(bot - Y * (150.f * f - 1.5f), bot - Y * (150.f * f + 1.5f), 9.f * (1 - f) + 1.8f, 9.f * (1 - f) + 1.6f, 8, bandMat(k.band)); }
      b.light(bot - Y * 151.f, 1.0f, M_NAV_RED);
      break;
    }
    case SBT_TOWER: {
      const float r = 13.f * k.scale;
      b.prism(bot + Y * 2.f, bot - Y * 46.f, r, r * 0.8f, 8, tm, false, true, M_DARK);
      b.prism(bot - Y * 20.f, bot - Y * 24.f, r * 1.5f, r * 1.4f, 8, M_DARK);
      for (int i = 0; i < 8; i += 2) { const float t = 6.2831853f * (i + 0.5f) / 8; b.light(bot - Y * 30.f + vec3(std::cos(t) * r, 0, std::sin(t) * r), 0.8f, M_GLOW_AMBER); }
      b.light(bot - Y * 47.f, 1.2f, M_NAV_RED);
      break;
    }
    case SBT_PODS: {
      for (int i = 0; i < 4; i++) {
        const float t = 6.2831853f * i / 4 + 0.8f;
        const vec3 p = bot + vec3(std::cos(t) * 20.f, -10.f, std::sin(t) * 20.f);
        b.prism(bot, p, 2.f, 2.f, 6, M_DARK, false, false);
        b.cbox(p - Y * 4.f, X, Y, Z, vec3(8.f, 6.f, 8.f), 2.f, M_MID, M_DARK);
        b.light(p - Y * 10.5f, 0.8f, lm);
      }
      break;
    }
    default: break;
  }
  // nav lights: red to port (-x), green to starboard, white top, bottom and stern
  const vec3 l = c - X * (toSurface(S, c, -X) + 0.8f), r = c + X * (toSurface(S, c, X) + 0.8f);
  b.light(l, 1.4f, M_NAV_RED); b.light(r, 1.4f, M_NAV_GREEN);
  b.light(c + Y * (sTop + 0.5f) + Z * 20.f, 1.f, M_NAV_WHITE); b.light(c - Y * (sBot + 0.5f) + Z * 20.f, 1.f, M_NAV_WHITE);
  b.light(c + Z * (toSurface(S, c, Z) + 0.8f), 1.4f, M_NAV_WHITE);
}

std::mutex g_mu;
std::map<std::pair<std::string, u32>, std::unique_ptr<Model>> g_models;

}  // namespace

StationShape stationShape(const StationKind& k) {
  StationShape S = shapeOf(k);
  float r = 0;
  for (vec3 d : {X, -X, Y, -Y, Z, -Z}) r = std::max(r, toSurface(S, S.centre, d));
  float extra = 0;
  if (k.ring != SR_NONE) extra = std::max(extra, 50.f);
  if (k.top == ST_MAST || k.bottom == SBT_SPIRE) extra = std::max(extra, k.top == ST_MAST ? 125.f : 155.f);
  else if (k.top || k.bottom) extra = std::max(extra, 80.f);
  S.radius = r + extra;
  return S;
}

const Model* stationHull(const StationKind& k) {
  std::lock_guard<std::mutex> lk(g_mu);
  auto id = std::make_pair(k.key, k.seed);
  auto it = g_models.find(id);
  if (it != g_models.end()) return it->second.get();
  auto M = std::make_unique<Model>();
  M->design = "station:" + k.key;
  const StationShape S = stationShape(k);
  B b(M->quads);
  b.seed = k.seed;
  b.yLo = S.centre.y - 120; b.yHi = S.centre.y + 120;
  Poly front;
  buildBody(b, S, k, front);
  buildMouth(b, S, k, front);
  buildRing(b, S, k);
  buildFeatures(b, S, k);
  buildKit(b, S, k);
  buildHangarShell(b, k);
  buildCore(b, k);
  M->lo = vec3(1e9f); M->hi = vec3(-1e9f);
  for (const Quad& q : M->quads) for (const vec3& p : q.p) { M->lo = glm::min(M->lo, p); M->hi = glm::max(M->hi, p); }
  const Model* out = M.get();
  g_models.emplace(id, std::move(M));
  return out;
}

} // namespace dq::hull
