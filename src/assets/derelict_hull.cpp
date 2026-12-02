// assets/derelict_hull.cpp — see derelict_hull.h. Made of a few faceted masses (chamfered boxes and prisms), each face laid
// with raised plates over its dark seam (as the stations' faces are), a picture a block by position.
#include "assets/derelict_hull.h"
#include "gen/derelict_realm.h"
#include "common/seeds.h"
#include <map>
#include <memory>
#include <mutex>

namespace dq::hull {

namespace {
using Poly = std::vector<vec3>;
const vec3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);
constexpr float D = (float)DERELICT_DECK_Y;

struct B {
  std::vector<Quad>& out;
  SeedStream rnd;
  vec2 uvOff{0};
  B(std::vector<Quad>& o, u64 s) : out(o), rnd(s) {}
  float sh(float y) const { return 0.88f + 0.12f * std::clamp((y - (D - 20)) / 70.f, 0.f, 1.f); }
  void quad(vec3 a, vec3 b, vec3 c, vec3 d, int mat, vec3 face, float k = 1.f) {
    vec3 n = glm::cross(c - a, d - b);
    if (glm::dot(n, n) < 1e-10f) { n = glm::cross(b - a, c - a); if (glm::dot(n, n) < 1e-10f) return; }
    Quad q; q.mat = (u8)mat; q.part = P_BODY;
    if (glm::dot(n, face) < 0) { std::swap(b, d); n = -n; }
    q.p[0] = a; q.p[1] = b; q.p[2] = c; q.p[3] = d;
    if (b == c) { q.p[1] = c; q.p[2] = d; q.p[3] = d; }
    n = glm::normalize(n);
    vec3 V = std::fabs(n.y) < 0.8f ? -Y + n * n.y : Z - n * n.z;
    if (glm::dot(V, V) < 1e-8f) V = X - n * n.x;
    V = glm::normalize(V);
    const vec3 U = glm::cross(n, V);
    for (int i = 0; i < 4; i++) { q.uv[i] = vec2(glm::dot(q.p[i], U), glm::dot(q.p[i], V)) + uvOff; q.shade[i] = sh(q.p[i].y) * k; }
    out.push_back(q);
  }
  void poly(const Poly& P, int mat, vec3 face, float k = 1.f) {
    if (P.size() < 3) return;
    size_t i = 1;
    for (; i + 2 < P.size(); i += 2) quad(P[0], P[i], P[i + 1], P[i + 2], mat, face, k);
    if (i + 1 < P.size()) quad(P[0], P[i], P[i + 1], P[i + 1], mat, face, k);
  }
  // a rectangle on a face (o its corner, U and V its sides' ways and lengths): a raised plate, bevelled
  void plate(vec3 o, vec3 U, vec3 V, vec3 n, int mat, float proud, float bev) {
    const Poly P = {o, o + U, o + U + V, o + V};
    const vec3 c = o + (U + V) * 0.5f;
    Poly T;
    for (const vec3& q : P) { const vec3 to = c - q; const float L = glm::length(to); T.push_back(q + (L > bev * 1.5f ? to / L * bev : to * 0.4f) + n * proud); }
    const vec2 keep = uvOff; uvOff = vec2((float)rnd.f(), (float)rnd.f()) * 4.f;
    poly(T, mat, n);
    for (size_t i = 0; i < 4; i++) { const size_t j = (i + 1) % 4; quad(P[i], P[j], T[j], T[i], mat, ((P[i] + P[j]) * 0.5f - c) + n * 0.5f, 1.08f); }
    uvOff = keep;
  }
  // a face (its corner, two sides) laid with plates in a grid of about `cell`, a few scorched dark, a few gone; holes: no plate
  // over these boxes (a mouth); returns nothing: the face's own seam goes under
  void plated(vec3 o, vec3 U, vec3 V, vec3 n, float cell, int tone, const std::vector<std::pair<vec3, vec3>>& holes = {}) {
    poly({o, o + U, o + U + V, o + V}, M_SEAM, n, 0.9f);
    const float lu = glm::length(U), lv = glm::length(V);
    const int nu = std::max(1, (int)std::round(lu / cell)), nv = std::max(1, (int)std::round(lv / cell));
    const vec3 du = U / (float)nu, dv = V / (float)nv;
    const float gap = 1.2f;
    const vec3 gu = glm::normalize(U) * gap * 0.5f, gv = glm::normalize(V) * gap * 0.5f;
    for (int j = 0; j < nv; j++) for (int i = 0; i < nu;) {
      const int run = std::min(nu - i, rnd.chance(0.35) ? 3 : rnd.chance(0.4) ? 2 : 1);   // (plates of one to three cells along)
      const vec3 p0 = o + du * (float)i + dv * (float)j + gu + gv;
      const vec3 ext = du * (float)run;
      const vec3 pc = p0 + (ext + dv) * 0.5f;
      i += run;
      bool hole = false;
      for (auto& [lo, hi] : holes) hole |= pc.x > lo.x - cell * 1.5f && pc.x < hi.x + cell * 1.5f && pc.y > lo.y - cell * 0.5f && pc.y < hi.y + cell * 0.5f && pc.z > lo.z - cell * 0.5f && pc.z < hi.z + cell * 0.5f;
      if (hole) continue;
      const double r = rnd.f();
      if (r < 0.07) continue;   // (a plate gone: its seam bare)
      const int mat = r < 0.3 ? M_DARK : tone == 0 ? (r < 0.75 ? M_MID_B : r < 0.95 ? M_MID : M_LIGHT) : (r < 0.7 ? M_MID_B : r < 0.9 ? M_DARK : M_STENCIL);
      plate(p0, ext - gu * 2.f, dv - gv * 2.f, n, mat, 0.9f, 0.7f);
      if (run >= 2 && rnd.chance(0.4)) {   // (a plate on the plate: the chunky look)
        const vec3 a = p0 + ext * 0.18f + dv * 0.2f;
        plate(a + n * 0.9f, ext * 0.64f - gu * 2.f, dv * 0.6f - gv * 2.f, n, rnd.chance(0.5) ? M_DARK : M_MID, 0.55f, 0.4f);
      }
      if (rnd.chance(0.05)) {   // (a vent in it)
        const vec3 a = p0 + ext * 0.3f + dv * 0.3f + n * 0.95f;
        poly({a, a + ext * 0.3f, a + ext * 0.3f + dv * 0.35f, a + dv * 0.35f}, M_VENT, n);
      }
    }
  }
  // a chamfered box (an eight-sided prism along W), its four long faces plated, its ends plain or plated
  void hull(vec3 c, vec3 U, vec3 V, vec3 W, vec3 h, float ch, float cell, int tone, bool cap0 = true, bool cap1 = true, const std::vector<std::pair<vec3, vec3>>& holes = {}) {
    ch = std::min({std::max(ch, std::min(h.x, h.y) * 0.32f), h.x * 0.45f, h.y * 0.45f});
    const vec2 s[8] = {{h.x, h.y - ch}, {h.x - ch, h.y}, {-h.x + ch, h.y}, {-h.x, h.y - ch}, {-h.x, -h.y + ch}, {-h.x + ch, -h.y}, {h.x - ch, -h.y}, {h.x, -h.y + ch}};
    Poly A, Bk;
    for (auto& q : s) { A.push_back(c + U * q.x + V * q.y - W * h.z); Bk.push_back(c + U * q.x + V * q.y + W * h.z); }
    for (int i = 0; i < 8; i++) {
      const int j = (i + 1) % 8;
      const vec3 n = glm::normalize(glm::cross(Bk[i] - A[i], A[j] - A[i]));
      const vec3 out = glm::dot(n, (A[i] + A[j]) * 0.5f - (c - W * h.z)) > 0 ? n : -n;
      if (i % 2 == 1) plated(A[i], A[j] - A[i], Bk[i] - A[i], out, cell, tone, holes);   // (the long faces: plated)
      else plated(A[i], A[j] - A[i], Bk[i] - A[i], out, cell * 0.8f, 1);                 // (the chamfers: plated too, darker)
    }
    if (cap0) poly(A, M_MID_B, -W);
    if (cap1) poly(Bk, M_MID_B, W);
  }
  void box(vec3 c, vec3 h, int mat) {
    const vec3 lo = c - h, hi = c + h;
    quad({lo.x, lo.y, lo.z}, {hi.x, lo.y, lo.z}, {hi.x, hi.y, lo.z}, {lo.x, hi.y, lo.z}, mat, -Z);
    quad({lo.x, lo.y, hi.z}, {hi.x, lo.y, hi.z}, {hi.x, hi.y, hi.z}, {lo.x, hi.y, hi.z}, mat, Z);
    quad({lo.x, lo.y, lo.z}, {lo.x, hi.y, lo.z}, {lo.x, hi.y, hi.z}, {lo.x, lo.y, hi.z}, mat, -X);
    quad({hi.x, lo.y, lo.z}, {hi.x, hi.y, lo.z}, {hi.x, hi.y, hi.z}, {hi.x, lo.y, hi.z}, mat, X);
    quad({lo.x, hi.y, lo.z}, {hi.x, hi.y, lo.z}, {hi.x, hi.y, hi.z}, {lo.x, hi.y, hi.z}, mat, Y);
    quad({lo.x, lo.y, lo.z}, {hi.x, lo.y, lo.z}, {hi.x, lo.y, hi.z}, {lo.x, lo.y, hi.z}, mat, -Y);
  }
  void prism(vec3 a, vec3 b, float r0, float r1, int n, int mat, int capMat) {
    const vec3 W = glm::normalize(b - a);
    vec3 U = glm::normalize(glm::cross(W, std::fabs(W.y) < 0.9f ? Y : X));
    const vec3 V = glm::cross(W, U);
    Poly A, Bk;
    for (int i = 0; i < n; i++) { const float t = 6.2831853f * (i + 0.5f) / n; const vec3 d = U * std::cos(t) + V * std::sin(t); A.push_back(a + d * r0); Bk.push_back(b + d * r1); }
    for (int i = 0; i < n; i++) { const int j = (i + 1) % n; quad(A[i], A[j], Bk[j], Bk[i], mat, (A[i] + A[j] + Bk[i] + Bk[j]) * 0.25f - (a + b) * 0.5f); }
    poly(A, capMat, -W); poly(Bk, capMat, W);
  }
  void light(vec3 c, float r, int mat) { box(c, vec3(r), mat); }
};

// its masses (band-local): the hull round the rooms, x along it (the prow at -x), its port flank (-z) holding the mouth
constexpr float ZC = 52, YC = D + 8;   // the rooms' middle across and up

std::unique_ptr<Model> build(u64 seed) {
  auto M = std::make_unique<Model>();
  M->design = "derelict"; M->seed = (i32)seed;
  B b(M->quads, seeds::child(seed, 3, Purpose::Ship));
  // the main section wraps the rooms (x -60..60): centred over them, long aft to the bridge and the engines
  const vec3 mainC(55, YC, ZC), mainH(125, 30, 62);   // x -70..180, y D-22..D+38, z -10..114
  const float mz = mainC.z - mainH.z;                  // its port flank
  const std::vector<std::pair<vec3, vec3>> mouth = {{vec3(-9, D - 1, mz - 1), vec3(9, D + 10, mz + 1)}};
  b.hull(mainC, Z, Y, X, vec3(mainH.z, mainH.y, mainH.x), 12, 14, 0, false, true, mouth);
  // its mouth: a deep dark recess in the port flank, a heavy frame round it, two dead floodlights and a red light over it
  b.box(vec3(0, D + 4.5f, mz + 4), vec3(8.5f, 5.5f, 4), M_DARK);
  b.box(vec3(0, D + 11, mz - 0.6f), vec3(11, 1, 1), M_RIM_DARK); b.box(vec3(0, D - 2, mz - 0.6f), vec3(11, 1, 1), M_RIM_DARK);
  b.box(vec3(-10.5f, D + 4.5f, mz - 0.6f), vec3(1, 7.5f, 1), M_RIM_DARK); b.box(vec3(10.5f, D + 4.5f, mz - 0.6f), vec3(1, 7.5f, 1), M_RIM_DARK);
  b.light(vec3(0, D + 13, mz - 1.2f), 0.8f, M_NAV_RED);
  b.box(vec3(-7, D + 12.5f, mz - 1.2f), vec3(1.2f, 0.6f, 0.6f), M_DRUM); b.box(vec3(7, D + 12.5f, mz - 1.2f), vec3(1.2f, 0.6f, 0.6f), M_DRUM);
  // the broken joint: a gap of bare girders between the main section and the fore one
  const float j0 = mainC.x - mainH.x, j1 = j0 - 22;   // x -70..-92
  b.hull(vec3((j0 + j1) * 0.5f, YC, ZC), Z, Y, X, vec3(20, 12, (j0 - j1) * 0.5f), 4, 10, 1, true, true);
  for (int k = 0; k < 6; k++) {   // (girders reaching across the gap, some bent)
    const float y = YC + (k % 3 - 1) * 18.f, z = ZC + (k < 3 ? -45.f : 45.f);
    b.prism(vec3(j0, y, z), vec3(j1 + (k == 4 ? 8 : 0), y + (k == 1 ? -6 : 0), z + (k == 4 ? 10 : 0)), 1.6f, 1.6f, 4, M_DARK, M_DARK);
  }
  // the fore section and the prow
  const vec3 foreC(j1 - 60, YC, ZC), foreH(60, 26, 56);
  b.hull(foreC, Z, Y, X, vec3(foreH.z, foreH.y, foreH.x), 10, 14, 1, true, false);
  {
    const float x0 = foreC.x - foreH.x, x1 = x0 - 70;
    const vec2 s[8] = {{56, 16}, {46, 26}, {-46, 26}, {-56, 16}, {-56, -16}, {-46, -26}, {46, -26}, {56, -16}};
    const vec3 tip(x1, YC - 6, ZC);
    Poly A;
    for (auto& q : s) A.push_back(vec3(x0, YC + q.y, ZC + q.x));
    for (int i = 0; i < 8; i++) { const int j = (i + 1) % 8; const vec3 tip2 = tip + vec3(0, (A[i].y + A[j].y) * 0.5f > YC ? 4 : -4, (A[i].z + A[j].z - 2 * ZC) * 0.1f);
      b.quad(A[i], A[j], tip2, tip2, i % 2 ? M_BRONZE : M_MID_B, (A[i] + A[j]) * 0.5f - vec3(x0 + 20, YC, ZC)); }
    b.light(tip + vec3(4, 0, 0), 1.0f, M_NAV_RED);
  }
  // the bridge tower aft on its back, its windows dark
  const float top = mainC.y + mainH.y;
  b.hull(vec3(140, top + 16, ZC), Z, Y, X, vec3(26, 16, 30), 6, 10, 1, true, true);
  b.box(vec3(140, top + 22, ZC - 26.6f), vec3(24, 2.2f, 0.4f), M_DARK);
  b.box(vec3(140, top + 22, ZC + 26.6f), vec3(24, 2.2f, 0.4f), M_DARK);
  b.hull(vec3(150, top + 38, ZC), Z, Y, X, vec3(12, 6, 14), 3, 8, 0, true, true);
  b.prism(vec3(150, top + 44, ZC), vec3(150, top + 70, ZC), 0.9f, 0.4f, 6, M_DRUM, M_DARK);   // (its mast)
  b.light(vec3(150, top + 71, ZC), 1.1f, M_NAV_RED);
  // the engine block and its nozzles, cold
  const float ex = mainC.x + mainH.x;
  b.hull(vec3(ex + 16, YC, ZC), Z, Y, X, vec3(48, 24, 16), 8, 12, 1, true, true);
  for (int i = 0; i < 6; i++) {
    const vec3 a(ex + 32, YC + (i % 2 ? 11.f : -11.f), ZC + (i / 2 - 1) * 30.f);
    b.prism(a, a + vec3(16, 0, 0), 8.f, 10.f, 10, M_DRUM, M_DARK);
    b.prism(a + vec3(16, 0, 0), a + vec3(17, 0, 0), 10.f, 7.f, 10, M_RIM_DARK, M_DARK);
  }
  // cargo containers racked along its back, some gone, some knocked askew
  const int CM[5] = {M_BRONZE, M_HAZARD, M_MID_B, M_STENCIL, M_LIGHT};
  for (float x = mainC.x - mainH.x + 14; x < 105; x += 15) for (int row = -2; row <= 2; row++) {
    if (b.rnd.chance(0.22)) continue;
    const float lift = b.rnd.chance(0.12) ? 2.5f : 0;
    const vec3 c(x, top + 6 + lift, ZC + row * 23.f);
    b.hull(c, Z, Y, X, vec3(10, 5.5f, 6.5f), 1.2f, 6, 1, true, true);
    b.box(c + vec3(0, 0, 10.2f), vec3(6, 4, 0.2f), CM[b.rnd.rangeInt(0, 4)]);
    b.box(c + vec3(0, 0, -10.2f), vec3(6, 4, 0.2f), CM[b.rnd.rangeInt(0, 4)]);
  }
  // ribs: bronze framing bands round the main section every forty blocks, standing proud
  for (float x = mainC.x - mainH.x + 20; x < mainC.x + mainH.x - 10; x += 40) {
    const float ch = std::min(mainH.z, mainH.y) * 0.32f + 1.5f;
    const vec2 s[8] = {{mainH.z + 1.5f, mainH.y + 1.5f - ch}, {mainH.z + 1.5f - ch, mainH.y + 1.5f}, {-mainH.z - 1.5f + ch, mainH.y + 1.5f}, {-mainH.z - 1.5f, mainH.y + 1.5f - ch},
                       {-mainH.z - 1.5f, -mainH.y - 1.5f + ch}, {-mainH.z - 1.5f + ch, -mainH.y - 1.5f}, {mainH.z + 1.5f - ch, -mainH.y - 1.5f}, {mainH.z + 1.5f, -mainH.y - 1.5f + ch}};
    for (int i = 0; i < 8; i++) {
      const int j = (i + 1) % 8;
      const vec3 a(x - 1.6f, mainC.y + s[i].y, mainC.z + s[i].x), bb(x - 1.6f, mainC.y + s[j].y, mainC.z + s[j].x);
      const vec3 mid = (a + bb) * 0.5f;
      if (std::fabs(mid.z - mz) < 3 && std::fabs(x) < 16) continue;   // (clear of the mouth)
      b.quad(a, bb, bb + vec3(3.2f, 0, 0), a + vec3(3.2f, 0, 0), M_BRONZE, mid - vec3(x, mainC.y, mainC.z));
      b.quad(a, bb, bb + (vec3(x, mainC.y, mainC.z) - mid) * 0.04f, a + (vec3(x, mainC.y, mainC.z) - mid) * 0.04f, M_RIM_DARK, -X);
    }
  }
  // pipe runs along its flanks, a mast or two
  for (float y : {mainC.y - 10.f, mainC.y + 14.f}) for (float z : {mz - 1.2f, mainC.z + mainH.z + 1.2f}) b.prism(vec3(mainC.x - mainH.x + 6, y, z), vec3(mainC.x + mainH.x - 6, y, z), 0.9f, 0.9f, 6, M_DRUM, M_RIM_DARK);
  b.prism(vec3(-20, top, ZC + 30), vec3(-20, top + 26, ZC + 30), 0.7f, 0.3f, 6, M_DRUM, M_DARK);
  // red lights still blinking down its flanks and under it
  for (float x = -160; x < 220; x += 46) for (float z : {mz - 1.f, ZC + mainH.z + 1}) b.light(vec3(x, top - 3, z), 0.7f, M_NAV_RED);
  // its box
  M->lo = vec3(1e9f); M->hi = vec3(-1e9f);
  for (const Quad& q : M->quads) for (const vec3& p : q.p) { M->lo = glm::min(M->lo, p); M->hi = glm::max(M->hi, p); }
  return M;
}

std::mutex g_mu;
std::map<u64, std::unique_ptr<Model>> g_models;
}  // namespace

const Model* derelictHazardModel(const std::string& kind) {
  static std::map<std::string, std::unique_ptr<Model>> models;
  std::lock_guard<std::mutex> lk(g_mu);
  auto& m = models[kind];
  if (m) return m.get();
  m = std::make_unique<Model>(); m->design = "hazard:" + kind;
  B b(m->quads, 7);
  if (kind == "floaters") {
    b.prism(vec3(0, -0.42f, 0), vec3(0, 0.42f, 0), 0.36f, 0.36f, 8, M_DARK, M_MID_B);
    b.prism(vec3(0, -0.07f, 0), vec3(0, 0.07f, 0), 0.43f, 0.43f, 8, M_NAV_RED, M_NAV_RED);
    const vec3 dirs[8] = {{1, 1, 1}, {-1, 1, 1}, {1, -1, 1}, {-1, -1, 1}, {1, 1, -1}, {-1, 1, -1}, {1, -1, -1}, {-1, -1, -1}};
    for (const vec3& d0 : dirs) { const vec3 d = glm::normalize(d0); b.prism(d * 0.3f, d * 0.72f, 0.07f, 0.015f, 4, M_RIM_DARK, M_RIM_DARK); }
    b.prism(vec3(0, 0.42f, 0), vec3(0, 0.75f, 0), 0.06f, 0.015f, 4, M_RIM_DARK, M_RIM_DARK);
    b.prism(vec3(0, -0.42f, 0), vec3(0, -0.75f, 0), 0.06f, 0.015f, 4, M_RIM_DARK, M_RIM_DARK);
  } else if (kind == "turrets") {
    b.box(vec3(0, -0.06f, 0), vec3(0.42f, 0.06f, 0.42f), M_MID_B);
    b.prism(vec3(0, -0.12f, 0), vec3(0, -0.62f, 0), 0.4f, 0.3f, 8, M_MID, M_DARK);
    for (float x : {-0.11f, 0.11f}) b.prism(vec3(x, -0.42f, -0.2f), vec3(x, -0.42f, -0.95f), 0.06f, 0.05f, 6, M_DARK, M_RIM_DARK);
    b.light(vec3(0, -0.5f, -0.31f), 0.07f, M_NAV_RED);
  } else {   // a pool of slime: an uneven disc flat on the floor, a few bubbles
    Poly P;
    for (int i = 0; i < 12; i++) { const float t = 6.2831853f * i / 12, r = 1.6f * (0.78f + 0.22f * std::sin(i * 2.3f)); P.push_back(vec3(std::cos(t) * r, 0.03f, std::sin(t) * r)); }
    b.poly(P, M_GLOW_GREEN, Y);
    for (int i = 0; i < 4; i++) b.light(vec3(std::cos(i * 1.9f) * 0.8f, 0.1f, std::sin(i * 1.9f) * 0.7f), 0.08f + 0.03f * i, M_GLOW_GREEN);
  }
  m->lo = vec3(1e9f); m->hi = vec3(-1e9f);
  for (const Quad& q : m->quads) for (const vec3& p : q.p) { m->lo = glm::min(m->lo, p); m->hi = glm::max(m->hi, p); }
  return m.get();
}

const Model* derelictHull(u64 seed) {
  std::lock_guard<std::mutex> lk(g_mu);
  auto& m = g_models[seed];
  if (!m) m = build(seed);
  return m.get();
}
vec3 derelictHullCentre() { return vec3(-10, YC + 10, ZC); }
float derelictHullRadius() { return 300.f; }
vec3 derelictParkSpot() { return vec3(0, D + 6, ZC - 62 - 260); }

} // namespace dq::hull
