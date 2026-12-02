// assets/ship_parts/wingsets.cpp — the wing-set family (tools/port/ship_parts/wingsets.py): wings for a spine module's side,
// each mirrored to the side it's on (a pair from one variant match), each with a lit edge (amber or azure, `edge`) and a nav
// light at its tip (red to port, green to starboard, white aft), and a landed state where it fits (a moving part: built
// landed, stowed for flight by the hull layer).
//   wing_pod      a boxy pod on a short pylon: a raked nose with a grille in it, plates and a raised spine down its top,
//                 plates down its outer side, a lit edge down its outer shoulder, a small nozzle aft (its plume burns with
//                 the drive). Landed, an outrigger foot lets down under it ("legs_pod": first, with the gear).
//                 params: y, gap (the flank to the pod), w, h, z0, z1, pylon [z0, z1, thick], nozzle [r, len], foot (its z),
//                 plume, edge
//   wing_delta    a broad delta from a long root: thick at the hull, thin at its truncated tip (a tip pod), plates laid with
//                 its sweep, a dorsal fin near the root. Landed, its outer panel folds up ("fold").
//                 params: y, z0, z1 (the root's chord), span, tz0, tz1 (the tip's), droop, thick, tipThick, fold (where the
//                 hinge is, a share of the span; 0: none), foldAngle (radians), fin (its height), edge
//   wing_blade    a long thin swept blade from a root housing with tanks on it and pipes down it. Landed, its flaps lower
//                 ("flaps"). params: y, z0, z1, out, hh (the housing), tanks, span, bz0, bz1 (the blade's root chord), tz0,
//                 tz1, droop, thick, tipThick, flap [from, to (shares of the span), its share of the chord, angle], edge
//   wing_nacelle  a swept pylon carrying a long engine nacelle: an intake with a glowing ring deep in it, a ribbed body, a
//                 glow ring, four fins round its bell (its plume burns with the drive). params: y, z0, z1, span, rise, tz0,
//                 tz1, thick, tipThick, nacelle [r, z0, z1], plume, edge
#include "assets/ship_parts/families.h"
#include "assets/ship_parts/engine_bits.h"

namespace dq::hull {
namespace {
using namespace bits;

int edgeGlow(const PartCtx& c) { return c.p.is_object() && c.p.value("edge", std::string("amber")) == "azure" ? M_GLOW_AZURE : M_GLOW_AMBER; }
float flankAt(const Outline& o, float y) {   // the host's half width at height y (its chine under the flank's foot)
  if (y <= o.yKeel) return o.xb;
  if (y <= o.yFoot) return o.xb + (o.x - o.xb) * (y - o.yKeel) / std::max(1e-3f, o.yFoot - o.yKeel);
  if (y <= o.yTop) return o.x;
  return o.x + (o.xr - o.x) * std::min(1.f, (y - o.yTop) / std::max(1e-3f, o.yRoof - o.yTop));
}

// ---------------------------------------------------------------- a planform and its pieces
// a wing's plan: root front, root back, tip back, tip front (the chords along z, so each piece is flat), its thickness at
// the root and at the tip
struct Plan {
  vec3 rf, rb, tb, tf; float th0, th1; int side;
  vec3 at(float a, float t) const { return glm::mix(glm::mix(rf, rb, t), glm::mix(tf, tb, t), a); }   // a: out along the span, t: back along the chord
  float h(float a) const { return glm::mix(th0, th1, a) * 0.5f; }
  vec3 up() const { vec3 n = glm::cross(tb - rf, tf - rb); n = glm::normalize(n); return n.y >= 0 ? n : -n; }
};

// a piece of the wing over a0..a1 out and t0..t1 back: its top in plates (strips a block wide following the sweep), its
// bottom dark (plated too when `under`: a panel that folds up shows it), the leading edge (t0 = 0) light with its running light, the trailing edge dark, its ends (the tip, or a cut)
void piece(Builder& b, const Plan& P, float a0, float a1, float t0, float t1, int edge, bool under = false) {
  const vec3 up = P.up();
  auto T = [&](float a, float t) { return P.at(a, t) + up * P.h(a); };
  auto B = [&](float a, float t) { return P.at(a, t) - up * P.h(a); };
  const vec3 m = (P.at(a0, t0) + P.at(a1, t1)) * 0.5f;
  b.poly({T(a0, t0), T(a0, t1), T(a1, t1), T(a1, t0)}, b.detail ? M_SEAM : M_MID, up);
  b.poly({B(a0, t0), B(a0, t1), B(a1, t1), B(a1, t0)}, under && b.detail ? M_SEAM : M_DARK, -up, 0.85f);
  b.quad(T(a0, t0), T(a1, t0), B(a1, t0), B(a0, t0), t0 < 1e-3f ? M_RIM_LIGHT : M_SEAM, (T(a0, t0) + T(a1, t0)) * 0.5f - m, 1.05f);
  b.quad(T(a0, t1), T(a1, t1), B(a1, t1), B(a0, t1), M_DARK, (T(a0, t1) + T(a1, t1)) * 0.5f - m);
  b.quad(T(a0, t0), T(a0, t1), B(a0, t1), B(a0, t0), M_SEAM, (T(a0, t0) + T(a0, t1)) * 0.5f - m);
  b.quad(T(a1, t0), T(a1, t1), B(a1, t1), B(a1, t0), a1 > 0.999f ? M_RIM_MID : M_SEAM, (T(a1, t0) + T(a1, t1)) * 0.5f - m);
  if (!b.detail) return;
  // the top's plates: cells about a block square, in strips out along the span (following the sweep), each a cell picture
  // standing a little proud, a lip of rim round it, dark grooves between
  const float Ls = std::max(0.2f, glm::length(P.at(1, 0.5f) - P.at(0, 0.5f))), da = 0.035f / Ls;
  const int n = std::max(1, (int)std::lround(Ls * (a1 - a0)));
  for (int side = 0; side < (under ? 2 : 1); side++)
  for (int k = 0; k < n; k++) {
    const vec3 nu = side ? -up : up;   // (the face plated: the top, or the underside)
    auto S = [&](float a, float t) { return side ? B(a, t) : T(a, t); };
    const float s0 = a0 + (a1 - a0) * ((float)k / n), s1 = a0 + (a1 - a0) * ((float)(k + 1) / n), am = (s0 + s1) * 0.5f;
    const float chord = std::max(0.2f, glm::length(P.at(am, t1) - P.at(am, t0))), dt = 0.035f / chord;
    const int m = std::max(1, (int)std::lround(chord));
    for (int j = 0; j < m; j++) {
      const float c0 = t0 + (t1 - t0) * ((float)j / m), c1 = t0 + (t1 - t0) * ((float)(j + 1) / m);
      const int q = (k * 7 + j * 3) % 11;
      const int mm = side ? (q % 3 == 1 ? M_PLATE_B : q % 4 == 2 ? M_PLATE_C : M_PLATE_D) : q == 2 || q == 7 ? M_PLATE_B : q == 4 ? M_PLATE_D : q == 9 ? M_LIGHT : q == 5 ? M_PLATE_E : M_PLATE;
      const float pr = std::clamp(glm::mix(P.th0, P.th1, am) * 0.16f, 0.018f, 0.07f) * (0.65f + 0.35f * (float)((k + j) & 1));   // (thin wings, thin plates)
      const vec3 A = S(s0 + da, c0 + dt) + nu * pr, Bq = S(s1 - da, c0 + dt) + nu * pr, C = S(s1 - da, c1 - dt) + nu * pr, D = S(s0 + da, c1 - dt) + nu * pr;
      if (glm::dot(glm::cross(Bq - A, D - A), nu) > 0) b.cell(D, C, Bq, A, mm); else b.cell(C, D, A, Bq, mm);
      const vec3 mid = (A + C) * 0.5f;
      for (auto [p, e] : {std::pair{A, Bq}, std::pair{Bq, C}, std::pair{C, D}, std::pair{D, A}})
        b.quad(p, e, e - nu * pr, p - nu * pr, M_RIM_MID, (p + e) * 0.5f - mid);
    }
  }
  if (t0 < 1e-3f) {   // the running light along the leading edge
    const vec3 le = glm::normalize((T(a0, 0) + T(a1, 0)) * 0.5f - m) * 0.012f;
    auto mid = [&](float a, float k) { return glm::mix(T(a, 0), B(a, 0), k) + le; };
    const float e0 = a0 + (a1 - a0) * 0.06f, e1 = a1 - (a1 - a0) * 0.06f;
    b.quad(mid(e0, 0.3f), mid(e1, 0.3f), mid(e1, 0.7f), mid(e0, 0.7f), edge, le);
  }
}

// a thin fin standing up off a surface: its foot from f0 (front) to f1 (back), `h` high along up, raked back, `th` thick
void fin(Builder& b, vec3 f0, vec3 f1, vec3 up, float h, float th, int mat = M_MID) {
  const vec3 along = f1 - f0, sideN = glm::normalize(glm::cross(along, up));
  std::vector<vec3> L = {f0, f1, f1 + along * 0.18f + up * h, f0 + along * 0.62f + up * h};
  std::vector<vec3> R = L;
  for (vec3& p : L) p -= sideN * th;
  for (vec3& p : R) p += sideN * th;
  b.poly(L, mat, -sideN); b.poly(R, mat, sideN);
  b.bands(L, R, M_RIM_MID, (L[0] + L[2] + R[0] + R[2]) * 0.25f, true);
}

// build `fn` into its own planes, then turn them (about the line through `pivot` along `axis`, by `angle`) into the
// builder's, on the moving part `part`: a part built in its flight pose and set in its landed one
template <class F> void turned(Builder& b, u8 part, vec3 pivot, vec3 axis, float angle, F fn) {
  std::vector<Quad> tmp;
  Builder t(tmp);
  t.detail = b.detail; t.seed = b.seed; t.yLo = b.yLo; t.yHi = b.yHi; t.part = part;
  fn(t);
  const mat4 R = glm::translate(mat4(1), pivot) * glm::rotate(mat4(1), angle, glm::normalize(axis)) * glm::translate(mat4(1), -pivot);
  for (Quad& q : tmp) { for (vec3& p : q.p) p = vec3(R * vec4(p, 1.f)); q.part = part; b.out.push_back(q); }
}
// which way (+1 or -1) to turn about the axis through pivot so that point p rises
float risingWay(vec3 pivot, vec3 axis, vec3 p, float angle) {
  const mat4 R = glm::rotate(mat4(1), angle, glm::normalize(axis));
  return vec3(R * vec4(p - pivot, 0.f)).y >= 0.f ? 1.f : -1.f;
}

// ---------------------------------------------------------------- the pod
void wingPod(Builder& b, PartCtx& c) {
  const int side = c.side ? c.side : -1;
  const float s = (float)side;
  const Outline& o = c.host().o;
  const float y = c.num("y", -0.95f), gap = c.num("gap", 0.85f), w = c.num("w", 1.9f), h = c.num("h", 1.3f), z0 = c.z0 + c.num("z0", -1.2f), z1 = c.z0 + c.num("z1", 5.6f);
  const auto py = c.nums("pylon"), nz = c.nums("nozzle");
  const float pz0 = c.z0 + (py.size() >= 3 ? py[0] : 0.4f), pz1 = c.z0 + (py.size() >= 3 ? py[1] : 4.2f), pt = py.size() >= 3 ? py[2] : 0.55f;
  const float nr = nz.size() >= 2 ? nz[0] : 0.42f, nl = nz.size() >= 2 ? nz[1] : 0.6f, pl = c.num("plume", 2.4f);
  const int edge = edgeGlow(c);
  const float xr = flankAt(o, y), xi = xr + gap, xc = xi + w * 0.5f, hw = w * 0.5f, hh = h * 0.5f, ch = std::min(0.38f, hh * 0.6f);
  const vec3 X = AX * s, p(xc * s, y, 0);
  // the pylon from the flank out to the pod
  b.cbox(vec3((xr + gap * 0.5f) * s, y + 0.05f, (pz0 + pz1) * 0.5f), AX, AY, AZ, vec3(gap * 0.5f + 0.2f, pt * 0.5f, (pz1 - pz0) * 0.5f), 0.12f, M_MID_B, M_DARK, true);
  // the pod: its nose raked in, full down its length, drawn in at the back round the nozzle
  loft(b, {oct(p + AZ * z0, X, AY, hw - 0.28f, hh - 0.32f, ch * 0.6f), oct(p + AZ * (z0 + 0.75f), X, AY, hw, hh, ch), oct(p + AZ * (z1 - 0.9f), X, AY, hw, hh, ch),
           oct(p + AZ * (z1 - 0.3f), X, AY, hw - 0.1f, hh - 0.08f, ch), oct(p + AZ * z1, X, AY, hw - 0.22f, hh - 0.2f, ch * 0.8f)},
       {M_MID_B, M_MID, M_MID_B, M_DARK}, M_DARK, M_DARK);
  nozzle(b, p + AZ * z1, AZ, AY, nr, nl, pl, 10);
  if (b.detail) {
    // the nose's grille (its face looks forward: U x V = -z)
    const float vx = hw - 0.28f - 0.08f, vy = hh - 0.32f - ch * 0.6f - 0.04f;
    vent(b, vec3(xc * s + vx, y - vy, z0 - 0.005f), -AX, AY, -AZ, 2 * vx, 2 * vy, M_VENT);
    // the top: a raised block down its middle (plates on it), plates either side of it
    const float yt = y + hh, sz0 = z0 + 0.9f, sz1 = z1 - 1.0f, bw = std::min(0.5f, (hw - ch) * 0.45f);
    b.cbox(vec3(xc * s, yt + 0.09f, (sz0 + sz1) * 0.5f), AX, AY, AZ, vec3(bw, 0.09f, (sz1 - sz0) * 0.5f), 0.05f, M_MID, M_RIM_MID, true);
    {
      const int rows = std::max(1, (int)std::lround(sz1 - sz0 - 0.2f));
      const float rl = (sz1 - sz0 - 0.2f) / (float)rows;
      for (int i = 0; i < rows; i++) {
        const float za = sz0 + 0.1f + rl * (float)i + 0.03f, zb = za + rl - 0.06f;
        b.plate1(vec3(xc * s - bw + 0.08f, yt + 0.18f, zb), AX, -AZ, AY, 2 * bw - 0.16f, zb - za, i % 3 == 1 ? M_PLATE_E : i % 2 ? M_PLATE_B : M_PLATE_D, 0.04f);
      }
    }
    for (float k : {-1.f, 1.f}) {
      const float x0 = k < 0 ? xc * s - (hw - ch) + 0.04f : xc * s + bw + 0.06f, x1 = k < 0 ? xc * s - bw - 0.06f : xc * s + (hw - ch) - 0.04f;
      if (x1 - x0 < 0.3f) continue;
      const int cols = std::max(1, (int)std::lround(sz1 - sz0));
      const float cl = (sz1 - sz0) / (float)cols;
      for (int i = 0; i < cols; i++) {
        const float za = sz0 + cl * (float)i + 0.03f, zb = za + cl - 0.06f;
        const int mats[4] = {M_PLATE, M_PLATE_B, M_PLATE_D, M_LIGHT};
        b.plate1(vec3(x0, yt, zb), AX, -AZ, AY, x1 - x0, zb - za, mats[(i + (k > 0)) % 4], 0.05f);
      }
    }
    // its outer side: columns of plates a block wide, louvred at the back
    const float za = z0 + 0.8f, zb = z1 - 0.35f, ya = y - hh + ch + 0.04f, yb = y + hh - ch - 0.04f;
    const int cols = std::max(1, (int)std::lround(zb - za));
    const float cl = (zb - za) / (float)cols;
    for (int i = 0; i < cols; i++) {
      const float c0 = za + cl * (float)i + 0.03f, c1 = c0 + cl - 0.06f;
      const int m = i == cols - 1 ? M_PLATE_C : i % 3 == 1 ? M_PLATE_E : i % 2 ? M_PLATE_B : M_PLATE;
      b.plate1(vec3((xc + hw) * s, ya, side < 0 ? c0 : c1), side < 0 ? AZ : -AZ, AY, X, c1 - c0, yb - ya, m, 0.05f + 0.03f * (float)(i & 1));
    }
    // the stepped outer side: a raised block over its middle (the pod's widest), chamfered at its ends, plates on it
    {
      const float mz0 = z0 + (z1 - z0) * 0.32f, mz1 = z0 + (z1 - z0) * 0.68f, bo = 0.22f, bh = hh - ch * 0.6f;
      b.cbox(vec3((xc + hw + bo * 0.5f - 0.02f) * s, y, (mz0 + mz1) * 0.5f), AZ, AY, AX * s, vec3((mz1 - mz0) * 0.5f, bh, bo * 0.5f + 0.02f), 0.f, M_MID_B, M_MID, false);
      const int cols = std::max(1, (int)std::lround(mz1 - mz0));
      const float cl = (mz1 - mz0) / (float)cols;
      for (int i = 0; i < cols; i++) {
        const float c0 = mz0 + cl * (float)i + 0.04f, c1 = c0 + cl - 0.08f;
        b.plate1(vec3((xc + hw + bo) * s, y - bh + 0.05f, side < 0 ? c0 : c1), side < 0 ? AZ : -AZ, AY, X, c1 - c0, 2 * bh - 0.1f, i & 1 ? M_PLATE_D : M_LIGHT, 0.04f);
      }
    }
    // the lit edge down its outer shoulder
    const vec3 en = glm::normalize(vec3(s, 1, 0)), ea = glm::normalize(vec3(-s, 1, 0)) * (ch * 0.22f);
    const vec3 e0((xc + hw - ch * 0.5f) * s, y + hh - ch * 0.5f, z0 + 0.9f), e1((xc + hw - ch * 0.5f) * s, y + hh - ch * 0.5f, z1 - 0.6f);
    b.quad(e0 + en * 0.012f - ea, e1 + en * 0.012f - ea, e1 + en * 0.012f + ea, e0 + en * 0.012f + ea, edge, en);
    // the nav light at its outer front corner, white aft on its top
    navLight(b, vec3((xc + hw - 0.1f) * s, y + 0.05f, z0 + 0.45f), X, side < 0 ? M_NAV_RED : M_NAV_GREEN);
    navLight(b, vec3(xc * s, yt, z1 - 0.45f), AY, M_NAV_WHITE);
  }
  // landed: the outrigger foot lets down from its belly to the ground (with the gear); in flight drawn up into the pod
  if (!b.detail) return;
  const float ground = c.num("ground", c.ground), yb = y - hh, fz = c.z0 + c.num("foot", 2.6f);
  if (yb - ground < 0.3f) return;
  const float lift = yb - ground - 0.2f;
  Mover mv; mv.name = "legs_pod"; mv.stow = vec3(0, lift, 0); mv.t0 = 0.f; mv.t1 = 0.35f; mv.hasProbe = true; mv.probe = vec3(xc * s, ground, fz);
  const u8 keep = b.part;
  b.part = c.mover(mv);
  b.cbox(vec3(xc * s, (yb + 0.15f + ground + 0.1f) * 0.5f, fz), AX, AZ, AY, vec3(0.17f, 0.17f, (yb + 0.15f - ground - 0.1f) * 0.5f), 0.05f, M_MID, M_MID, false);   // the strut
  b.cbox(vec3(xc * s + 0.22f * s, (yb + ground) * 0.5f + 0.1f, fz + 0.18f), AX, AZ, AY, vec3(0.05f, 0.05f, (yb - ground) * 0.35f), 0.015f, M_RIM_LIGHT, M_RIM_LIGHT, false);   // its piston
  b.cbox(vec3(xc * s, ground + 0.06f, fz), AX, AZ, AY, vec3(0.5f, 0.42f, 0.06f), 0.16f, M_DARK, M_RIM_DARK, true);   // the pad
  b.stud(vec3(xc * s, ground + 0.1f, fz - 0.42f), -AZ, AX, 0.1f, 0.025f, 0.02f, M_GLOW_AMBER);
  b.part = keep;
  // the foot's well in the belly
  b.quad(vec3((xc - 0.25f) * s, yb - 0.01f, fz - 0.25f), vec3((xc + 0.25f) * s, yb - 0.01f, fz - 0.25f), vec3((xc + 0.25f) * s, yb - 0.01f, fz + 0.25f), vec3((xc - 0.25f) * s, yb - 0.01f, fz + 0.25f), M_SEAM, -AY);
}

// ---------------------------------------------------------------- the delta
void wingDelta(Builder& b, PartCtx& c) {
  const int side = c.side ? c.side : -1;
  const float s = (float)side;
  const Outline& o = c.host().o;
  const float y = c.num("y", -1.05f), span = c.num("span", 4.8f), droop = c.num("droop", 0.15f), fold = c.num("fold", 0.52f), fa = c.num("foldAngle", 1.7f), fh = c.num("fin", 0.85f);
  const float z0 = c.z0 + c.num("z0", -2.8f), z1 = c.z0 + c.num("z1", 5.6f), tz0 = c.z0 + c.num("tz0", 4.4f), tz1 = c.z0 + c.num("tz1", 5.7f);
  const int edge = edgeGlow(c);
  const float xr = flankAt(o, y) - 0.08f;
  Plan P{vec3(xr * s, y, z0), vec3(xr * s, y, z1), vec3((xr + span) * s, y - droop, tz1), vec3((xr + span) * s, y - droop, tz0), c.num("thick", 0.6f), c.num("tipThick", 0.18f), side};
  const vec3 up = P.up();
  const float f = fold > 0.05f && fold < 0.95f && b.detail ? fold : 1.f;
  piece(b, P, 0.f, f, 0.f, 1.f, edge);
  // the root's fairing along the hull
  b.cbox(vec3((xr + 0.05f) * s, y, (z0 + z1) * 0.5f + 0.4f), AX, AY, AZ, vec3(0.4f, P.th0 * 0.5f + 0.12f, (z1 - z0) * 0.5f - 0.5f), 0.12f, M_MID_B, M_DARK, true);
  if (b.detail && fh > 0.05f) fin(b, P.at(0.16f, 0.5f) + up * P.h(0.16f), P.at(0.16f, 0.96f) + up * P.h(0.16f), up, fh, 0.06f);
  if (b.detail && fh > 0.05f) fin(b, P.at(0.3f, 0.55f) - up * P.h(0.3f), P.at(0.3f, 0.92f) - up * P.h(0.3f), -up, fh * 0.45f, 0.05f, M_MID_B);   // (a ventral fin)
  // the tip: a pod along the tip's chord, its nav light forward and a white light aft
  auto tip = [&](Builder& t) {
    const vec3 pc = (P.tf + P.tb) * 0.5f + AX * (0.1f * s);
    const float hl = (tz1 - tz0) * 0.5f + 0.2f;
    t.cbox(pc, AX, AY, AZ, vec3(0.18f, 0.17f, hl), 0.06f, M_MID, M_DARK, true);
    if (!t.detail) return;
    t.quad(pc + vec3(0.19f * s, 0.05f, -hl * 0.8f), pc + vec3(0.19f * s, 0.05f, hl * 0.8f), pc + vec3(0.19f * s, -0.05f, hl * 0.8f), pc + vec3(0.19f * s, -0.05f, -hl * 0.8f), edge, AX * s);
    navLight(t, pc - AZ * hl, -AZ, side < 0 ? M_NAV_RED : M_NAV_GREEN);
    navLight(t, pc + AZ * hl, AZ, M_NAV_WHITE);
  };
  if (f >= 1.f) { tip(b); return; }
  // the outer panel: folded up when landed (built in its flight pose, turned up about the hinge)
  const vec3 h0 = P.at(f, 0.f), h1 = P.at(f, 1.f), axis = glm::normalize(h1 - h0);
  const float way = risingWay(h0, axis, P.at(1.f, 0.5f), fa);
  Mover mv; mv.name = "fold"; mv.pivot = h0; mv.axis = axis; mv.angle = -fa * way; mv.t0 = 0.35f; mv.t1 = 1.f;
  const u8 id = c.mover(mv);
  turned(b, id, h0, axis, fa * way, [&](Builder& t) { piece(t, P, f, 1.f, 0.f, 1.f, edge, true); tip(t); });   // (plated under: folded, it shows)
  // the hinge: a dark knuckle along the fold, and its lamp
  b.cbox((h0 + h1) * 0.5f, up, glm::normalize(glm::cross(axis, up)), axis, vec3(P.h(f) + 0.05f, 0.09f, glm::length(h1 - h0) * 0.5f - 0.25f), 0.04f, M_RIM_DARK, M_DARK, true);
}

// ---------------------------------------------------------------- the blade
void wingBlade(Builder& b, PartCtx& c) {
  const int side = c.side ? c.side : -1;
  const float s = (float)side;
  const Outline& o = c.host().o;
  const float y = c.num("y", 1.f), z0 = c.z0 + c.num("z0", 0.2f), z1 = c.z0 + c.num("z1", 4.6f), out = c.num("out", 0.8f), hh = c.num("hh", 0.65f);
  const float span = c.num("span", 5.4f), droop = c.num("droop", 0.35f);
  const float bz0 = c.z0 + c.num("bz0", 0.7f), bz1 = c.z0 + c.num("bz1", 4.3f), tz0 = c.z0 + c.num("tz0", 6.6f), tz1 = c.z0 + c.num("tz1", 7.5f);
  const int tanks = (int)c.num("tanks", 3.f), edge = edgeGlow(c);
  const auto fl = c.nums("flap");
  const float xr = flankAt(o, y), xo = xr + out;
  // the root housing on the flank: plates down its outer face, tanks on its top, pipes along it
  b.cbox(vec3((xr + out * 0.5f - 0.05f) * s, y, (z0 + z1) * 0.5f), AX, AY, AZ, vec3(out * 0.5f + 0.05f, hh, (z1 - z0) * 0.5f), 0.2f, M_MID_B, M_DARK, true);
  Plan P{vec3(xo * s, y, bz0), vec3(xo * s, y, bz1), vec3((xo + span) * s, y - droop, tz1), vec3((xo + span) * s, y - droop, tz0), c.num("thick", 0.34f), c.num("tipThick", 0.1f), side};
  const bool flaps = fl.size() >= 4 && b.detail;
  const float f0 = flaps ? fl[0] : 0.f, f1 = flaps ? fl[1] : 0.f, cf = flaps ? fl[2] : 0.f, fang = flaps ? fl[3] : 0.f;
  if (flaps) {
    piece(b, P, 0.f, f0, 0.f, 1.f, edge);
    piece(b, P, f0, f1, 0.f, 1.f - cf, edge);
    piece(b, P, f1, 1.f, 0.f, 1.f, edge);
  } else piece(b, P, 0.f, 1.f, 0.f, 1.f, edge);
  // the tip: a short pod, its nav light forward, white aft
  {
    const vec3 pc = (P.tf + P.tb) * 0.5f + AX * (0.08f * s);
    const float hl = (tz1 - tz0) * 0.5f + 0.25f;
    b.cbox(pc, AX, AY, AZ, vec3(0.14f, 0.13f, hl), 0.05f, M_MID, M_DARK, true);
    if (b.detail) {
      navLight(b, pc - AZ * hl, -AZ, side < 0 ? M_NAV_RED : M_NAV_GREEN);
      navLight(b, pc + AZ * hl, AZ, M_NAV_WHITE);
      b.quad(pc + vec3(0.15f * s, 0.04f, -hl * 0.8f), pc + vec3(0.15f * s, 0.04f, hl * 0.8f), pc + vec3(0.15f * s, -0.04f, hl * 0.8f), pc + vec3(0.15f * s, -0.04f, -hl * 0.8f), edge, AX * s);
    }
  }
  if (!b.detail) return;
  {   // the housing's outer face in plates, louvred at the back
    const float za = z0 + 0.25f, zb = z1 - 0.25f, ya = y - hh + 0.22f, yb = y - P.th0 * 0.5f - 0.06f;
    const int cols = std::max(1, (int)std::lround(zb - za));
    const float cl = (zb - za) / (float)cols;
    if (yb - ya > 0.3f) for (int i = 0; i < cols; i++) {
      const float c0 = za + cl * (float)i + 0.03f, c1 = c0 + cl - 0.06f;
      b.plate1(vec3(xo * s, ya, side < 0 ? c0 : c1), side < 0 ? AZ : -AZ, AY, AX * s, c1 - c0, yb - ya, i == cols - 1 ? M_PLATE_C : i & 1 ? M_PLATE_B : M_PLATE, 0.05f);
    }
  }
  for (int i = 0; i < tanks; i++) {   // the tanks: squat drums with domed tops, a band round each
    const float tz = z0 + (z1 - z0) * ((float)i + 0.5f) / (float)std::max(1, tanks);
    const float tr = std::min(0.34f, (z1 - z0) / (float)std::max(1, tanks) * 0.38f);
    b.drum(vec3((xr + out * 0.5f) * s, y + hh, tz), AY, AZ, 8, {{0.f, tr * 0.9f, M_DARK}, {0.36f, tr, M_DRUM}, {0.36f, tr * 1.06f, M_RIM_DARK}, {0.46f, tr * 1.06f, M_RIM_DARK},
                                                               {0.46f, tr, M_DRUM}, {0.62f, tr * 0.8f, M_MID}, {0.72f, tr * 0.35f, M_RIM_LIGHT}}, -1, M_RIM_LIGHT, PI / 8);
  }
  pipes(b, vec3((xr + 0.02f) * s, y - hh * 0.55f, z0 - 0.4f), vec3((xr + 0.02f) * s, y - hh * 0.55f, z1 + 0.4f), AX * s, 2, 0.08f);
  // the flaps: run out aft and lowered when landed (built flush, turned down about the hinge and slid back); in flight
  // slid forward into the blade's notch and turned up flush
  if (!flaps) return;
  const vec3 h0 = P.at(f0, 1.f - cf), h1 = P.at(f1, 1.f - cf), axis = glm::normalize(h1 - h0);
  const float way = -risingWay(h0, axis, P.at((f0 + f1) * 0.5f, 1.f), fang);   // (the trailing edge goes down)
  const vec3 slide = glm::normalize(P.at((f0 + f1) * 0.5f, 1.f) - P.at((f0 + f1) * 0.5f, 1.f - cf)) * 0.3f;
  Mover mv; mv.name = "flaps"; mv.pivot = h0 + slide; mv.axis = axis; mv.angle = -fang * way; mv.stow = -slide; mv.t0 = 0.35f; mv.t1 = 1.f;
  const u8 id = c.mover(mv);
  turned(b, id, h0, axis, fang * way, [&](Builder& t) { piece(t, P, f0, f1, 1.f - cf, 1.f, edge); });
  for (size_t i = b.out.size(); i-- > 0 && b.out[i].part == id;) for (vec3& p : b.out[i].p) p += slide;
}

// ---------------------------------------------------------------- the nacelle wing
void wingNacelle(Builder& b, PartCtx& c) {
  const int side = c.side ? c.side : -1;
  const float s = (float)side;
  const Outline& o = c.host().o;
  const float y = c.num("y", -0.4f), z0 = c.z0 + c.num("z0", 0.6f), z1 = c.z0 + c.num("z1", 4.4f), span = c.num("span", 3.3f), rise = c.num("rise", 0.5f);
  const float tz0 = c.z0 + c.num("tz0", 2.6f), tz1 = c.z0 + c.num("tz1", 4.6f), pl = c.num("plume", 4.f);
  const auto nc = c.nums("nacelle");
  const float r = nc.size() >= 3 ? nc[0] : 0.82f, nz0 = c.z0 + (nc.size() >= 3 ? nc[1] : -0.4f), nz1 = c.z0 + (nc.size() >= 3 ? nc[2] : 6.4f);
  const int edge = edgeGlow(c);
  const float xr = flankAt(o, y) - 0.08f, xn = xr + span, yn = y + rise;
  // the pylon: a swept plate from the flank into the nacelle's side, its lit leading edge
  Plan P{vec3(xr * s, y, z0), vec3(xr * s, y, z1), vec3(xn * s, yn, tz1), vec3(xn * s, yn, tz0), c.num("thick", 0.42f), c.num("tipThick", 0.26f), side};
  piece(b, P, 0.f, 0.86f, 0.f, 1.f, edge);
  b.cbox(vec3((xr + 0.05f) * s, y, (z0 + z1) * 0.5f), AX, AY, AZ, vec3(0.3f, P.th0 * 0.5f + 0.1f, (z1 - z0) * 0.5f + 0.1f), 0.1f, M_MID_B, M_DARK, true);
  // the nacelle: an intake (its lip, a glowing ring deep in it), a ribbed body, a glow ring, then the bell
  const vec3 nc0(xn * s, yn, nz0);
  const float L = nz1 - nz0 - 0.85f;
  if (b.detail) {
    std::vector<Builder::St> S = {{0.6f, r * 0.5f, M_DARK}, {0.45f, r * 0.6f, M_GLOW_AZURE}, {0.14f, r * 0.7f, M_DARK}, {0.f, r * 0.8f, M_RIM_MID}, {0.f, r, M_RIM_LIGHT},
                                  {0.3f, r, M_MID}, {0.3f, r * 0.96f, M_MID_B}};
    for (float t = 0.9f; t + 0.5f < L - 0.9f; t += 1.1f) {   // ribs a block apart
      S.push_back({t, r * 0.96f, M_DRUM}); S.push_back({t, r * 1.03f, M_RIM_DARK}); S.push_back({t + 0.16f, r * 1.03f, M_RIM_DARK}); S.push_back({t + 0.16f, r * 0.96f, M_DRUM});
    }
    S.push_back({L - 0.7f, r * 0.96f, M_DRUM}); S.push_back({L - 0.7f, r * 1.01f, M_GLOW_AZURE}); S.push_back({L - 0.5f, r * 1.01f, M_GLOW_AZURE});
    S.push_back({L - 0.5f, r * 0.96f, M_MID}); S.push_back({L, r * 0.88f, M_MID_B});
    b.drum(nc0, AZ, AY, 12, S, M_DARK, -1, PI / 12);
  } else b.drum(nc0, AZ, AY, 6, {{0.f, r, M_MID}, {L, r * 0.9f, M_MID}}, M_DARK, -1, PI / 6);
  nozzle(b, nc0 + AZ * L, AZ, AY, r * 0.86f, 0.85f, pl, 12);
  if (!b.detail) return;
  for (int i = 0; i < 8; i++) {   // flutes down its body between the ribs (raised strips)
    const float a = PI / 8.f + PI * 0.25f * (float)i;
    const vec3 rad(std::cos(a), std::sin(a), 0), tan(-std::sin(a), std::cos(a), 0);
    b.cbox(nc0 + AZ * (L * 0.5f + 0.1f) + rad * (r * 0.98f), tan, rad, AZ, vec3(0.06f, 0.05f, (L - 2.f) * 0.5f), 0.f, M_RIM_MID, M_RIM_DARK, true);
  }
  for (int i = 0; i < 4; i++) {   // four small fins round its intake
    const float a = PI * 0.25f + PI * 0.5f * (float)i;
    const vec3 rad(std::cos(a), std::sin(a), 0);
    fin(b, nc0 + AZ * 0.35f + rad * (r * 0.97f), nc0 + AZ * 1.25f + rad * (r * 0.95f), rad, 0.26f, 0.035f, M_MID_B);
  }
  for (int i = 0; i < 4; i++) {   // four fins round its back
    const float a = PI * 0.25f + PI * 0.5f * (float)i;
    const vec3 rad(std::cos(a), std::sin(a), 0), tan(-std::sin(a), std::cos(a), 0);
    fin(b, nc0 + AZ * (L - 1.5f) + rad * (r * 0.95f), nc0 + AZ * (L - 0.2f) + rad * (r * 0.92f), rad, 0.42f, 0.04f, M_MID);
    (void)tan;
  }
  navLight(b, nc0 + AZ * 0.7f + AX * ((r + 0.02f) * s), AX * s, side < 0 ? M_NAV_RED : M_NAV_GREEN);
  navLight(b, nc0 + AZ * (L - 0.3f) + AY * (r * 1.01f), AY, M_NAV_WHITE);
  // a strip of the lit edge along the nacelle's outer side
  const vec3 e0 = nc0 + AZ * 1.2f + AX * ((r * 0.985f) * s), e1 = nc0 + AZ * (L - 1.6f) + AX * ((r * 0.985f) * s);
  b.quad(e0 + AY * 0.07f, e1 + AY * 0.07f, e1 - AY * 0.07f, e0 - AY * 0.07f, edge, AX * s);
}

} // namespace

void registerWingSetParts() {
  registerPartBuilder("wing_pod", wingPod);
  registerPartBuilder("wing_delta", wingDelta);
  registerPartBuilder("wing_blade", wingBlade);
  registerPartBuilder("wing_nacelle", wingNacelle);
}

} // namespace dq::hull
