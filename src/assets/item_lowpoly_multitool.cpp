// assets/item_lowpoly_multitool.cpp — the multitool, its battery, the upgrade modules and the upgrade bench, in planes
// painted in the DokuQuest Base pack's hand. Every surface but a light, a glass or the energy's glow is painted from a
// swatch tools/port/multitools.py paints from the pack's own pictures (netherite and iron plate with seams, rivets, wear
// and the pack's glints; copper windings; the pack's leather wrapped round a grip; lapis, emerald, amethyst and gold for
// each class's trim), mapped at the pack's own density (a whole swatch to a block's width, 32 texels), never stretched
// over a face. Each piece is cut with a bevel all round, and as the pack shades its blocks the bevels facing the light
// (up, the picture's left, toward you) take the material's worn lit edge and the others its shade.
//
// A multitool is built from its part pick (core/tech_modules.h multitoolParts; data/parts/multitool.json): a heavy
// receiver of its frame's own outline with a shroud on top and its class's armour plates on each side, the barrel and its
// fittings, the stock, the screen on its back, the clip, a piece of side kit, a scope or sight or fin on top, the grip
// with its finger grooves. Its key "mt:<seed>:<class>:<mk>" is the stack's (core/tool_parts.h partToolModelKey), so its
// icon, its shape in hand, on the ground and on a bench are one tool. Laid like the tools in the picture: the barrel up the
// diagonal (forward in the hand), the grip hanging from the receiver's back half, the screen on top at the back.
#include <algorithm>
#include "assets/item_lowpoly.h"
#include "assets/item_lowpoly_kit.h"
#include "assets/tileset.h"
#include "core/tech_modules.h"
#include "core/multitool_hold.h"
#include "core/registry.h"
#include <cmath>

namespace dq {

using namespace lpi;

namespace {

int tileIdx(const TileSet& ts, const char* a, const char* b) {
  auto it = ts.index.find(a); if (it != ts.index.end()) return it->second;
  it = ts.index.find(b); return it != ts.index.end() ? it->second : 0;
}
float h01(u32 a, u32 b) { u32 h = a * 374761393u + b * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; return ((h ^ (h >> 16)) & 0xFFFF) / 65535.f; }

// a material: its face, its lit worn edge, its shaded edge (paint ids)
struct Mat { int face = 0, hi = 0, lo = 0; };
Mat material(Kit& K, const TileSet& ts, const char* swatch, const char* fallback) {
  const std::string edge = std::string(swatch) + "_edge";
  const int t = tileIdx(ts, swatch, fallback), te = tileIdx(ts, edge.c_str(), swatch);
  Mat m;
  m.face = K.paint(tileP(t, vec4(0, 0, 16, 16)));
  m.hi = K.paint(tileP(te, vec4(0, 0, 8, 8)));
  m.lo = K.paint(tileP(t, vec4(0, 0, 8, 8), 0.62f));
  return m;
}

struct Paints { Mat dark, light, trim, copper, grip, vent, shell, shroud; int glow, glowDim, screen, glass; u32 glowCol; };
Paints paints(Kit& K, const TileSet& ts, int cls, int accent) {
  static const char* TRIM[4] = {"mt_trim_c", "mt_trim_b", "mt_trim_a", "mt_trim_s"};
  static const u32 GLOW[4] = {voxRGBA(110, 200, 255), voxRGBA(120, 240, 150), voxRGBA(210, 150, 255), voxRGBA(255, 200, 90)};
  Paints p;
  p.dark = material(K, ts, "mt_dark", "netherite_block");
  p.light = material(K, ts, "mt_light", "iron_block");
  p.trim = material(K, ts, TRIM[cls & 3], "gold_block");
  p.copper = material(K, ts, "mt_copper", "copper_block");
  p.grip = material(K, ts, "mt_grip", "leather");
  p.vent = material(K, ts, "mt_vent", "netherite_block");
  p.grip.hi = p.grip.face; p.vent.hi = p.dark.hi;
  // its scheme by its accent: dark body under a light shroud, the other way, all dark with copper, all light
  const int a = accent & 3;
  p.shell = a == 1 || a == 3 ? p.light : p.dark;
  p.shroud = a == 0 || a == 3 ? p.light : a == 2 ? p.copper : p.dark;
  p.glowCol = GLOW[cls & 3];
  p.glow = K.paint(glowP(p.glowCol));
  const u32 g = p.glowCol;
  p.glowDim = K.paint(glowP(voxRGBA((g & 255) * 3 / 5, ((g >> 8) & 255) * 3 / 5, ((g >> 16) & 255) * 3 / 5)));
  p.screen = K.paint(glowP(voxRGBA(10, 26, 34)));
  p.glass = K.paint(glassP(voxRGBA(150, 210, 235)));
  return p;
}

// ---- the painted pieces ----------------------------------------------------------------------------------------------
const vec3 LIGHT = glm::normalize(vec3(-1, 1, 0.7f));   // (the pack's light: the picture's top left, toward you)
u32 g_piece = 0;                                      // (each piece's own place on its swatch)

int edgePaint(const Mat& m, vec3 n) { return glm::dot(glm::normalize(n), LIGHT) > 0.15f ? m.hi : m.lo; }

// a frame to cut a piece in: o its middle plane's origin, X Y its outline's plane, Z its thickness
struct Frame { vec3 o, X, Y, Z; vec3 at(vec2 p, float z) const { return o + X * p.x + Y * p.y + Z * z; } };

// a piece cut from an outline (convex; points in X, Y) zh thick each way, bevelled b all round its faces: its faces the
// material's, its sides `side` (the same, if none given), its bevels lit or shaded by where they face
void prism(Kit& K, const Frame& F, std::vector<vec2> pts, float zh, float b, const Mat& m, const Mat* side = nullptr) {
  const size_t n = pts.size();
  if (n < 3) return;
  float area = 0; for (size_t i = 0; i < n; i++) { const vec2 p = pts[i], q = pts[(i + 1) % n]; area += p.x * q.y - q.x * p.y; }
  if (area < 0) std::reverse(pts.begin(), pts.end());
  b = std::min(b, zh * 0.6f);
  std::vector<vec2> nrm(n), in(n);
  for (size_t i = 0; i < n; i++) { const vec2 e = pts[(i + 1) % n] - pts[i]; nrm[i] = glm::normalize(vec2(e.y, -e.x)); }
  for (size_t i = 0; i < n; i++) {
    const vec2 n1 = nrm[(i + n - 1) % n], n2 = nrm[i];
    in[i] = pts[i] - (n1 + n2) * (b / std::max(0.35f, 1 + glm::dot(n1, n2)));
  }
  vec2 c(0); for (auto& p : in) c += p; c /= (float)n;
  const Mat& sm = side ? *side : m;
  for (int s : {1, -1}) {   // the two faces, a fan from the middle
    const vec3 out = F.Z * (float)s;
    const u32 piece = g_piece++;
    vec2 lo(1e9f); for (auto& p : in) lo = glm::min(lo, p);
    const vec2 off = vec2(h01(piece, 3), h01(piece, 4)) * 0.3f - lo;
    for (size_t i = 0; i < n; i++) {
      const vec2 p = in[i], q = in[(i + 1) % n];
      const vec3 A = F.at(c, zh * s), B = F.at(s > 0 ? p : q, zh * s), C = F.at(s > 0 ? q : p, zh * s);
      K.quad(A, B, C, C, m.face, out, c + off, (s > 0 ? p : q) + off, (s > 0 ? q : p) + off, (s > 0 ? q : p) + off);
    }
  }
  float run = h01(g_piece++, 5) * 0.5f;
  for (size_t i = 0; i < n; i++) {   // the sides and the bevels each way
    const size_t k = (i + 1) % n;
    const vec3 o3 = F.X * nrm[i].x + F.Y * nrm[i].y;
    const float L = glm::length(pts[k] - pts[i]);
    K.quad(F.at(pts[i], zh - b), F.at(pts[k], zh - b), F.at(pts[k], -(zh - b)), F.at(pts[i], -(zh - b)), sm.face, o3,
           vec2(run, 0), vec2(run + L, 0), vec2(run + L, 2 * (zh - b)), vec2(run, 2 * (zh - b)));
    for (int s : {1, -1}) {
      const vec3 bn = o3 + F.Z * (float)s;
      K.quad(F.at(pts[i], (zh - b) * s), F.at(pts[k], (zh - b) * s), F.at(in[k], zh * s), F.at(in[i], zh * s), edgePaint(m, bn), bn,
             vec2(run, 0), vec2(run + L, 0), vec2(run + L, b * 1.4f), vec2(run, b * 1.4f));
    }
    run += L; if (run > 0.7f) run -= 0.7f;
  }
}
// a bevelled box: its middle, its axes (half lengths along X, Y; Z its thickness)
void block(Kit& K, vec3 c, vec3 X, vec3 Y, vec3 Z, vec3 h, float b, const Mat& m, const Mat* side = nullptr) {
  prism(K, Frame{c, X, Y, Z}, {vec2(-h.x, -h.y), vec2(h.x, -h.y), vec2(h.x, h.y), vec2(-h.x, h.y)}, h.z, b, m, side);
}
// a round piece from a to b (radii r0, r1), its sides painted round and along at the pack's density, its ends bevelled
void cyl(Kit& K, vec3 a, vec3 b, float r0, float r1, const Mat& m, int n = 8, bool caps = true) {
  const vec3 ax = glm::normalize(b - a);
  vec3 u = glm::normalize(glm::cross(ax, std::fabs(ax.z) < 0.9f ? vec3(0, 0, 1) : vec3(0, 1, 0))), v = glm::cross(ax, u);
  const float L = glm::length(b - a), bev = std::min(0.012f, std::min(r0, r1) * 0.25f);
  const vec3 a2 = a + ax * bev, b2 = b - ax * bev;
  const float circ = TAU * std::max(r0, r1) / n;
  const float s0 = h01(g_piece, 6) * 0.4f, t0 = h01(g_piece, 7) * std::max(0.f, 1 - L); g_piece++;
  for (int i = 0; i < n; i++) {
    const float A0 = TAU * i / n, A1 = TAU * (i + 1) / n;
    const vec3 d0 = u * std::cos(A0) + v * std::sin(A0), d1 = u * std::cos(A1) + v * std::sin(A1), mid = glm::normalize(d0 + d1);
    K.quad(a2 + d0 * r0, a2 + d1 * r0, b2 + d1 * r1, b2 + d0 * r1, m.face, mid,
           vec2(s0 + circ * i, t0), vec2(s0 + circ * (i + 1), t0), vec2(s0 + circ * (i + 1), t0 + L), vec2(s0 + circ * i, t0 + L));
    if (!caps) continue;
    for (int e = 0; e < 2; e++) {   // a bevel at each end, then the end itself
      const vec3 p = e ? b2 : a2, q = e ? b : a; const float r = e ? r1 : r0, ri = std::max(0.001f, r - bev);
      const vec3 bn = mid + ax * (e ? 1.f : -1.f);
      K.quad(p + d0 * r, p + d1 * r, q + d1 * ri, q + d0 * ri, edgePaint(m, bn), bn, vec2(circ * i, 0), vec2(circ * (i + 1), 0), vec2(circ * (i + 1), bev), vec2(circ * i, bev));
      const vec3 ce = q;
      K.quad(ce, q + d0 * ri, q + d1 * ri, q + d1 * ri, glm::dot(ax * (e ? 1.f : -1.f), LIGHT) > 0.1f ? m.hi : m.face, ax * (e ? 1.f : -1.f),
             vec2(0.5f), vec2(0.5f) + vec2(std::cos(A0), std::sin(A0)) * ri, vec2(0.5f) + vec2(std::cos(A1), std::sin(A1)) * ri, vec2(0.5f) + vec2(std::cos(A1), std::sin(A1)) * ri);
    }
  }
}

// ---- the multitool, in its own frame: f along the barrel, u up off its top, z out of the picture ----------------------
const vec3 Fw = DU, Up = DV, Zs = DZ;
inline vec3 P(float f, float u = 0, float z = 0) { return diag(f, u, z); }
inline vec3 dirFU(float a) { return Fw * std::cos(a) + Up * std::sin(a); }
Frame toolFrame(float z = 0) { return Frame{P(0, 0, z), Fw, Up, Zs}; }
// a piece cut from an outline in the tool's side view, zh thick, set z out from the middle
void side(Kit& K, std::vector<vec2> pts, float zh, float b, const Mat& m, float z = 0, const Mat* s = nullptr) { prism(K, toolFrame(z), std::move(pts), zh, b, m, s); }
void tube(Kit& K, float f0, float f1, float u, float r0, float r1, const Mat& m, int n = 8, float z = 0) { cyl(K, P(f0, u, z), P(f1, u, z), r0, r1, m, n); }

void buildTool(Kit& K, const TileSet& ts, u32 seed, int cls, int mk) {
  g_piece = seed * 31u + (u32)cls;
  const PartPick pick = multitoolParts(seed, cls);
  auto id = [&](const char* slot) { const PartChoice* c = pick.bySlot(slot); return c ? c->id : std::string(); };
  auto val = [&](const char* k, float d) { auto it = pick.values.find(k); return it == pick.values.end() ? d : it->second; };
  const Paints C = paints(K, ts, cls, (int)val("accent", 0));
  const float bl = val("barrel", 1.f);
  const std::string frame = id("frame"), barrel = id("barrel"), stock = id("stock"), screen = id("screen"), clip = id("clip"), sidek = id("side"), grip = id("grip"), top = id("top");
  const bool heavy = frame == "frame_heavy", sleek = frame == "frame_sleek" || frame == "frame_royal";
  // ---- the receiver: its frame's outline, a shroud on top, its class's armour plates on each side
  const float zh = heavy ? 0.105f : sleek ? 0.08f : 0.092f;
  const MtLayout lay = multitoolLayout(seed, cls);   // (where its barrel starts and ends: the hold and the beam use it too)
  const float topU = lay.topU, frontF = lay.frontF;
  if (heavy) side(K, {{0.04f, 0.0f}, {0.12f, -0.09f}, {0.62f, -0.09f}, {0.71f, -0.02f}, {0.71f, 0.16f}, {0.63f, 0.22f}, {0.17f, 0.22f}, {0.05f, 0.15f}}, zh, 0.022f, C.shell);
  else if (sleek) side(K, {{0.08f, 0.05f}, {0.2f, -0.05f}, {0.62f, -0.04f}, {0.7f, 0.03f}, {0.67f, 0.12f}, {0.32f, 0.18f}, {0.14f, 0.15f}}, zh, 0.02f, C.shell);
  else side(K, {{0.06f, 0.02f}, {0.14f, -0.07f}, {0.6f, -0.07f}, {0.68f, 0.0f}, {0.68f, 0.14f}, {0.6f, 0.2f}, {0.2f, 0.2f}, {0.08f, 0.15f}}, zh, 0.02f, C.shell);
  // the shroud along its top (the light plate over the dark, or the other way)
  side(K, {{0.2f, topU - 0.03f}, {0.62f, topU - 0.03f}, {0.67f, topU + 0.0f}, {0.62f, topU + 0.05f}, {0.26f, topU + 0.05f}}, zh * 0.72f, 0.014f, C.shroud);
  // its class's plates on each side, standing proud: the class reads from either side
  for (float s : {1.f, -1.f})
    side(K, {{0.24f, -0.03f}, {0.56f, -0.03f}, {0.61f, 0.04f}, {0.57f, 0.13f}, {0.3f, 0.13f}, {0.22f, 0.06f}}, 0.012f, 0.008f, C.trim, s * (zh + 0.008f));
  if (heavy) for (float f : {0.16f, 0.64f}) block(K, P(f, 0.06f), Fw, Up, Zs, vec3(0.02f, 0.15f, zh + 0.012f), 0.008f, C.dark);   // its bands
  if (frame == "frame_royal") {   // a crest along its top and gold rings
    side(K, {{0.26f, topU + 0.04f}, {0.5f, topU + 0.04f}, {0.32f, topU + 0.14f}}, 0.012f, 0.006f, C.trim);
    for (float f : {0.18f, 0.6f}) tube(K, f - 0.015f, f + 0.015f, 0.06f, zh + 0.035f, zh + 0.035f, C.trim, 10);
  }
  // ---- the grip: hanging down and back from the receiver's back half, its finger grooves, its butt
  {
    const std::vector<vec2> G = {{0.17f, -0.05f}, {0.33f, -0.05f}, {0.27f, -0.37f}, {0.12f, -0.37f}};
    side(K, G, 0.058f, 0.016f, grip == "grip_plain" ? C.dark : C.grip, 0, &C.grip);
    if (grip == "grip_wrapped") for (int i = 0; i < 3; i++) { const float t = 0.1f + 0.08f * i; side(K, {{0.18f - t * 0.17f, -0.07f - t}, {0.33f - t * 0.19f, -0.07f - t}, {0.33f - t * 0.19f, -0.05f - t}, {0.18f - t * 0.17f, -0.05f - t}}, 0.062f, 0.006f, C.dark); }
    for (int i = 0; i < 3; i++) { const float t = 0.12f + 0.075f * i; side(K, {{0.3f - t * 0.19f, -0.06f - t}, {0.335f - t * 0.19f, -0.06f - t}, {0.335f - t * 0.19f, -0.035f - t}, {0.3f - t * 0.19f, -0.035f - t}}, 0.05f, 0.006f, C.dark); }   // (its finger grooves)
    side(K, {{0.1f, -0.36f}, {0.29f, -0.36f}, {0.28f, -0.41f}, {0.11f, -0.41f}}, 0.064f, 0.012f, C.dark);   // its butt
    side(K, {{0.34f, -0.07f}, {0.37f, -0.07f}, {0.35f, -0.15f}, {0.33f, -0.15f}}, 0.016f, 0.004f, C.light);   // the trigger
    if (grip == "grip_guard") { side(K, {{0.33f, -0.17f}, {0.46f, -0.15f}, {0.46f, -0.13f}, {0.33f, -0.15f}}, 0.02f, 0.005f, C.dark); side(K, {{0.44f, -0.15f}, {0.47f, -0.15f}, {0.47f, -0.07f}, {0.44f, -0.07f}}, 0.02f, 0.005f, C.dark); }
  }
  // ---- the barrel, from the receiver's front
  const float f0 = lay.f0, f1 = lay.f1;
  if (barrel == "barrel_emitter") {
    tube(K, f0, f1 - 0.08f, 0.07f, 0.07f, 0.064f, C.light, 10);
    tube(K, f0 + 0.03f, f0 + 0.1f, 0.07f, 0.085f, 0.085f, C.copper, 10);                 // a coil at its root
    tube(K, f1 - 0.1f, f1, 0.07f, 0.08f, 0.11f, C.trim, 10);                              // the emitter's flared bell
    K.ball(P(f1 - 0.01f, 0.07f), vec3(0.06f), C.glow, 3, 8, Fw);                        // its lit core
    if (id("fins") == "fins_side") for (float s : {1.f, -1.f}) side(K, {{f1 - 0.2f, 0.07f}, {f1 - 0.04f, 0.07f}, {f1 - 0.08f, 0.17f}}, 0.01f, 0.005f, C.trim, s * 0.09f);
  } else if (barrel == "barrel_rail") {
    for (float u : {0.0f, 0.13f}) side(K, {{f0, u - 0.022f}, {f1 + 0.06f, u - 0.022f}, {f1 + 0.08f, u}, {f1 + 0.06f, u + 0.022f}, {f0, u + 0.022f}}, 0.048f, 0.012f, C.light);
    block(K, P((f0 + f1) / 2, 0.065f), Fw, Up, Zs, vec3((f1 - f0) / 2, 0.014f, 0.018f), 0.f, Mat{C.glow, C.glow, C.glow});   // the lit guide between
    const std::string fl = id("flaps");
    const int nf = fl == "flaps_two" ? 2 : fl == "flaps_three" ? 3 : 0;
    for (int i = 0; i < nf; i++) { const float f = f0 + 0.07f + 0.08f * i; side(K, {{f, 0.15f}, {f + 0.06f, 0.15f}, {f + 0.03f, 0.21f}}, 0.03f, 0.008f, C.trim); }
    const std::string wh = id("wheel");
    if (wh == "wheel_coil") for (int i = 0; i < 3; i++) tube(K, f0 + 0.12f + i * 0.035f, f0 + 0.142f + i * 0.035f, 0.065f, 0.09f, 0.09f, C.copper, 10);
    if (wh == "wheel_ring") tube(K, f0 + 0.18f, f0 + 0.215f, 0.065f, 0.12f, 0.12f, C.trim, 12);
  } else if (barrel == "barrel_block") {
    side(K, {{f0, -0.04f}, {f0 + 0.26f * bl, -0.04f}, {f0 + 0.3f * bl, 0.0f}, {f0 + 0.3f * bl, 0.15f}, {f0 + 0.24f * bl, 0.19f}, {f0, 0.19f}}, 0.085f, 0.02f, C.shell);
    for (float s : {1.f, -1.f}) {   // its cooling slots each side, lit from within
      side(K, {{f0 + 0.04f, 0.0f}, {f0 + 0.22f * bl, 0.0f}, {f0 + 0.22f * bl, 0.13f}, {f0 + 0.04f, 0.13f}}, 0.008f, 0.005f, C.shroud, s * 0.09f);
      for (int i = 0; i < 3; i++) block(K, P(f0 + (0.08f + 0.05f * i) * bl, 0.065f, s * 0.099f), Fw, Up, Zs, vec3(0.008f, 0.045f, 0.002f), 0.f, Mat{C.glowDim, C.glowDim, C.glowDim});
    }
    const std::string cap = id("cap");
    const float fc = f0 + 0.3f * bl;
    if (cap == "cap_flat") block(K, P(fc + 0.015f, 0.075f), Fw, Up, Zs, vec3(0.02f, 0.09f, 0.075f), 0.01f, C.trim);
    if (cap == "cap_vent") { block(K, P(fc + 0.015f, 0.075f), Fw, Up, Zs, vec3(0.02f, 0.09f, 0.075f), 0.01f, C.vent); for (int i = 0; i < 3; i++) block(K, P(fc + 0.037f, 0.035f + 0.04f * i), Fw, Up, Zs, vec3(0.003f, 0.008f, 0.055f), 0.f, Mat{C.glowDim, C.glowDim, C.glowDim}); }
    if (cap == "cap_prong") for (float u : {0.0f, 0.15f}) cyl(K, P(fc - 0.02f, u), P(fc + 0.12f, u + (u > 0.07f ? 0.03f : -0.03f)), 0.026f, 0.01f, C.trim, 6);
    K.ball(P(fc + 0.03f, 0.075f), vec3(0.035f), C.glow, 3, 6, Fw);
  } else if (barrel == "barrel_tube") {
    tube(K, f0, f1 + 0.08f, 0.075f, 0.052f, 0.046f, C.light, 10);
    tube(K, f1 + 0.06f, f1 + 0.11f, 0.075f, 0.064f, 0.07f, C.trim, 10);
    const std::string co = id("coils");
    const int nc = co == "coils_two" ? 2 : co == "coils_three" ? 3 : 6;
    for (int i = 0; i < nc; i++) { const float f = f0 + 0.05f + (f1 - f0) * (i + 0.5f) / nc, r = co == "coils_wrap" ? 0.064f : 0.08f; tube(K, f - 0.016f, f + 0.016f, 0.075f, r, r, C.copper, 10); }
    K.ball(P(f1 + 0.11f, 0.075f), vec3(0.032f), C.glow, 3, 6, Fw);
  } else {   // barrel_prongs: three tapering prongs round a lit core
    tube(K, f0, f0 + 0.07f, 0.07f, 0.09f, 0.08f, C.trim, 10);
    for (int i = 0; i < 3; i++) {
      const float a = TAU * i / 3 + PI / 2;
      const vec3 off = Up * (std::cos(a) * 0.065f) + Zs * (std::sin(a) * 0.065f);
      cyl(K, P(f0 + 0.06f, 0.07f) + off, P(f1 + 0.05f, 0.07f) + off * 1.6f, 0.026f, 0.009f, C.dark, 6);
    }
    if (id("core") == "core_spike") cyl(K, P(f0 + 0.06f, 0.07f), P(f1, 0.07f), 0.032f, 0.004f, Mat{C.glow, C.glow, C.glow}, 6, false);
    else K.ball(P(f1 - 0.06f, 0.07f), vec3(0.05f), C.glow, 3, 8, Fw);
  }
  // ---- the stock, behind
  if (stock == "stock_stub") side(K, {{0.0f, 0.01f}, {0.08f, 0.0f}, {0.08f, 0.15f}, {0.02f, 0.13f}}, 0.07f, 0.018f, C.dark);
  else if (stock == "stock_block") side(K, {{-0.08f, -0.03f}, {0.08f, -0.01f}, {0.08f, 0.16f}, {-0.08f, 0.15f}}, 0.072f, 0.02f, C.dark, 0, &C.trim);
  else if (stock == "stock_angled") side(K, {{-0.12f, -0.12f}, {-0.04f, -0.14f}, {0.08f, 0.0f}, {0.08f, 0.12f}, {-0.02f, 0.05f}}, 0.055f, 0.016f, C.light);
  else if (stock == "stock_rail") { for (float u : {0.03f, 0.11f}) side(K, {{-0.14f, u - 0.014f}, {0.08f, u - 0.014f}, {0.08f, u + 0.014f}, {-0.14f, u + 0.014f}}, 0.02f, 0.006f, C.light); side(K, {{-0.18f, -0.02f}, {-0.13f, -0.02f}, {-0.13f, 0.16f}, {-0.18f, 0.16f}}, 0.05f, 0.012f, C.dark); }
  else if (stock == "stock_frame") { side(K, {{-0.14f, 0.1f}, {0.08f, 0.1f}, {0.08f, 0.13f}, {-0.14f, 0.13f}}, 0.03f, 0.008f, C.dark); side(K, {{-0.14f, -0.1f}, {-0.1f, -0.1f}, {0.08f, 0.0f}, {0.08f, 0.03f}}, 0.03f, 0.008f, C.dark); side(K, {{-0.17f, -0.11f}, {-0.12f, -0.11f}, {-0.12f, 0.14f}, {-0.17f, 0.14f}}, 0.042f, 0.01f, C.trim); }
  else if (stock == "stock_hook") side(K, {{-0.02f, 0.13f}, {0.08f, 0.12f}, {0.08f, 0.02f}, {-0.06f, -0.12f}, {-0.12f, -0.1f}, {-0.1f, 0.06f}}, 0.04f, 0.012f, C.trim);
  // ---- the screen on its back, where its holder sees it: a dark bezel, the lit glass inset
  {
    const float a = screen == "screen_flat" ? PI * 0.5f : screen == "screen_angled" ? PI * 0.72f : PI * 0.62f;
    const float hgt = screen == "screen_tall" ? 0.075f : 0.055f;
    const vec3 cN = dirFU(a), cA = dirFU(a + PI / 2), c = P(0.17f, topU + 0.03f) + cN * 0.012f + cA * 0.0f;
    block(K, c, cA, Zs, cN, vec3(hgt, 0.055f, 0.014f), 0.006f, C.dark);
    K.quad(c + cN * 0.0155f + cA * (hgt - 0.012f) + Zs * 0.045f, c + cN * 0.0155f - cA * (hgt - 0.012f) + Zs * 0.045f,
           c + cN * 0.0155f - cA * (hgt - 0.012f) - Zs * 0.045f, c + cN * 0.0155f + cA * (hgt - 0.012f) - Zs * 0.045f, C.glowDim, cN);
  }
  // ---- the clip under it, before the grip
  if (clip == "clip_under") side(K, {{0.4f, -0.07f}, {0.54f, -0.07f}, {0.52f, -0.17f}, {0.42f, -0.17f}}, 0.06f, 0.014f, C.trim, 0, &C.dark);
  else if (clip == "clip_long") side(K, {{0.4f, -0.07f}, {0.52f, -0.07f}, {0.47f, -0.27f}, {0.37f, -0.27f}}, 0.055f, 0.014f, C.dark, 0, &C.trim);
  else { tube(K, 0.38f, 0.58f, -0.06f, 0.045f, 0.045f, C.dark, 10); tube(K, 0.43f, 0.53f, -0.06f, 0.048f, 0.048f, Mat{C.glow, C.glow, C.glow}, 10); }
  // ---- the side kit
  if (sidek == "side_canister") { tube(K, 0.26f, 0.5f, 0.05f, 0.04f, 0.04f, C.copper, 10, zh + 0.045f); tube(K, 0.31f, 0.45f, 0.05f, 0.043f, 0.043f, Mat{C.glowDim, C.glowDim, C.glowDim}, 10, zh + 0.045f); }
  else if (sidek == "side_coil") for (int i = 0; i < 4; i++) tube(K, 0.44f + i * 0.035f, 0.462f + i * 0.035f, 0.06f, zh + 0.04f, zh + 0.04f, C.copper, 10);
  else if (sidek == "side_vent") side(K, {{0.3f, 0.0f}, {0.5f, 0.0f}, {0.5f, 0.1f}, {0.3f, 0.1f}}, 0.006f, 0.004f, C.vent, zh + 0.022f);
  else if (sidek == "side_aerial") { cyl(K, P(0.5f, topU + 0.03f), P(0.4f, topU + 0.22f), 0.013f, 0.009f, C.dark, 5); K.ball(P(0.4f, topU + 0.225f), vec3(0.02f), C.glow, 2, 6); }
  else if (sidek == "side_fin") side(K, {{0.2f, 0.0f}, {0.42f, 0.04f}, {0.3f, 0.12f}}, 0.009f, 0.005f, C.trim, zh + 0.03f);
  // ---- on top: a scope, a sight or a fin
  if (top == "top_scope") {
    for (float f : {0.34f, 0.52f}) block(K, P(f, topU + 0.075f), Fw, Up, Zs, vec3(0.016f, 0.03f, 0.022f), 0.005f, C.dark);
    tube(K, 0.28f, 0.6f, topU + 0.12f, 0.042f, 0.046f, C.dark, 10);
    for (float f : {0.3f, 0.58f}) tube(K, f - 0.015f, f + 0.015f, topU + 0.12f, 0.052f, 0.052f, C.trim, 10);
    K.ball(P(0.605f, topU + 0.12f), vec3(0.035f, 0.035f, 0.035f), C.glass, 2, 8, Fw);
  } else if (top == "top_sight") side(K, {{0.5f, topU + 0.04f}, {0.6f, topU + 0.04f}, {0.6f, topU + 0.08f}, {0.56f, topU + 0.1f}, {0.52f, topU + 0.1f}}, 0.022f, 0.006f, C.dark);
  else if (top == "top_fin") side(K, {{0.28f, topU + 0.04f}, {0.56f, topU + 0.04f}, {0.34f, topU + 0.16f}}, 0.01f, 0.005f, C.trim);
  // ---- its mark's lights along the shroud (Mk1-5)
  for (int i = 0; i < mk; i++) block(K, P(0.46f + i * 0.026f, topU + 0.05f), Fw, Up, Zs, vec3(0.007f, 0.005f, 0.012f), 0.f, Mat{C.glow, C.glow, C.glow});
}

// a battery: a dark cell with copper ends, a lit band and a light label; its stronger tiers (data "batteryClass" 1-3:
// tools/port/items_space.py) in the classes' colours, a little stouter, a second lit band each tier up
void buildBattery(Kit& K, const TileSet& ts, int cls = 0) {
  g_piece = 77 + (u32)cls;
  const Paints C = paints(K, ts, cls, 0);
  const vec3 Y(0, 1, 0);
  cyl(K, vec3(0, -0.3f, 0), vec3(0, 0.26f, 0), 0.16f, 0.16f, C.dark, 10);
  cyl(K, vec3(0, -0.04f, 0), vec3(0, 0.1f, 0), 0.165f, 0.165f, Mat{C.glow, C.glow, C.glow}, 10, false);
  for (int i = 0; i < cls; i++) cyl(K, vec3(0, 0.14f + 0.05f * i, 0), vec3(0, 0.165f + 0.05f * i, 0), 0.165f, 0.165f, Mat{C.glow, C.glow, C.glow}, 10, false);
  cyl(K, vec3(0, -0.37f, 0), vec3(0, -0.3f, 0), 0.15f, 0.165f, C.copper, 10);
  cyl(K, vec3(0, 0.26f, 0), vec3(0, 0.33f, 0), 0.165f, 0.14f, C.copper, 10);
  cyl(K, vec3(0, 0.33f, 0), vec3(0, 0.41f, 0), 0.06f, 0.06f, C.light, 8);   // its terminal
  block(K, vec3(0, -0.18f, 0.16f), vec3(1, 0, 0), Y, vec3(0, 0, 1), vec3(0.08f, 0.07f, 0.012f), 0.006f, C.light);   // its label
  (void)Y;
}

// an upgrade module in its class's colours: a cartridge for the multitool, a rounded pod for the suit, a long block for
// the ship; gold contacts at its end, a lit lens of the class's light
void buildModule(Kit& K, const TileSet& ts, const std::string& kind, int cls) {
  g_piece = 91 + (u32)cls;
  const Paints C = paints(K, ts, cls, 0);
  const Mat gold = material(K, ts, "mt_trim_s", "gold_block");
  const vec3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);
  const Frame F{vec3(0), X, Y, Z};
  if (kind == "suit") {
    prism(K, F, {{-0.2f, -0.28f}, {0.2f, -0.28f}, {0.26f, -0.1f}, {0.26f, 0.12f}, {0.16f, 0.3f}, {-0.16f, 0.3f}, {-0.26f, 0.12f}, {-0.26f, -0.1f}}, 0.1f, 0.03f, C.dark);
    prism(K, Frame{vec3(0, 0.02f, 0.105f), X, Y, Z}, {{-0.15f, -0.18f}, {0.15f, -0.18f}, {0.19f, 0.05f}, {0.1f, 0.2f}, {-0.1f, 0.2f}, {-0.19f, 0.05f}}, 0.012f, 0.008f, C.trim);
    K.ball(vec3(0, 0.03f, 0.125f), vec3(0.07f, 0.07f, 0.03f), C.glow, 3, 8, Z);
  } else if (kind == "ship") {
    block(K, vec3(0), X, Y, Z, vec3(0.17f, 0.36f, 0.09f), 0.03f, C.dark);
    block(K, vec3(0, 0.05f, 0.095f), X, Y, Z, vec3(0.12f, 0.22f, 0.01f), 0.006f, C.trim);
    for (int i = 0; i < 3; i++) block(K, vec3(0, -0.1f + i * 0.1f, 0.108f), X, Y, Z, vec3(0.08f, 0.012f, 0.004f), 0.f, Mat{C.glow, C.glow, C.glow});
  } else {
    block(K, vec3(0), X, Y, Z, vec3(0.26f, 0.3f, 0.065f), 0.035f, C.dark);
    block(K, vec3(0, 0.03f, 0.07f), X, Y, Z, vec3(0.2f, 0.22f, 0.01f), 0.008f, C.trim);
    cyl(K, vec3(0, 0.05f, 0.07f), vec3(0, 0.05f, 0.1f), 0.1f, 0.1f, C.copper, 10);
    K.ball(vec3(0, 0.05f, 0.1f), vec3(0.08f, 0.08f, 0.03f), C.glow, 3, 10, Z);
  }
  const float yb = kind == "ship" ? -0.39f : kind == "suit" ? -0.31f : -0.33f;
  for (int i = 0; i < 4; i++) block(K, vec3(-0.15f + i * 0.1f, yb, 0), X, Y, Z, vec3(0.03f, 0.04f, 0.04f), 0.008f, gold);   // its contacts
}

} // namespace

// the upgrade bench, painted as the multitool is (assets/prop_tool_bench.cpp asks for it): a low workbench of dark plate
// on four legs with a shelf under, a rubber mat on its top where the multitool lies, a vice, five lit sockets along its
// front, a pegboard riser at its back with a small lit screen and a lamp on an arm leaning out over the mat
void buildToolBenchPainted(Kit& K) {
  const TileSet& ts = K.ts;
  g_piece = 501;
  const Paints C = paints(K, ts, 0, 0);
  const Mat mat{K.paint(tileP(tileIdx(ts, "mt_vent", "netherite_block"), vec4(0, 0, 16, 16), 0.7f)), C.dark.lo, C.dark.lo};
  const vec3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);
  auto box = [&](vec3 c, vec3 h, float b, const Mat& m) { block(K, c, X, Z, Y, vec3(h.x, h.z, h.y), b, m); };   // (x, up y, z half lengths)
  box(vec3(0, 0.335f, 0), vec3(0.48f, 0.035f, 0.44f), 0.015f, C.dark);           // the top
  box(vec3(0, 0.374f, 0.04f), vec3(0.36f, 0.005f, 0.28f), 0.f, mat);              // the mat
  for (float x : {-0.42f, 0.42f}) for (float z : {-0.37f, 0.37f}) box(vec3(x, -0.1f, z), vec3(0.04f, 0.4f, 0.04f), 0.01f, C.dark);   // the legs
  box(vec3(0, -0.32f, 0), vec3(0.42f, 0.02f, 0.37f), 0.008f, C.light);           // the shelf under
  box(vec3(0, 0.22f, 0.36f), vec3(0.3f, 0.07f, 0.05f), 0.012f, C.light);          // the drawer
  box(vec3(0, 0.22f, 0.415f), vec3(0.08f, 0.012f, 0.012f), 0.004f, C.copper);     // its handle
  for (int i = 0; i < 5; i++) {   // the sockets along the front edge, lit
    const float x = -0.24f + 0.12f * i;
    box(vec3(x, 0.374f, 0.38f), vec3(0.04f, 0.006f, 0.025f), 0.f, mat);
    box(vec3(x, 0.381f, 0.38f), vec3(0.012f, 0.002f, 0.008f), 0.f, Mat{C.glow, C.glow, C.glow});
  }
  for (float x : {-0.09f, 0.09f}) box(vec3(x, 0.415f, -0.24f), vec3(0.035f, 0.04f, 0.03f), 0.008f, C.light);   // the vice's jaws
  box(vec3(0, 0.39f, -0.3f), vec3(0.14f, 0.014f, 0.03f), 0.004f, C.dark);       // its screw bar
  box(vec3(0, 0.62f, -0.41f), vec3(0.46f, 0.22f, 0.025f), 0.012f, C.dark);       // the pegboard riser
  for (float x : {-0.3f, -0.18f, 0.08f}) box(vec3(x, 0.66f, -0.37f), vec3(0.012f, 0.06f, 0.012f), 0.f, C.light);   // tools hung on it
  box(vec3(0.28f, 0.66f, -0.375f), vec3(0.12f, 0.08f, 0.012f), 0.006f, C.light);   // the screen's bezel
  K.quad(vec3(0.18f, 0.6f, -0.362f), vec3(0.38f, 0.6f, -0.362f), vec3(0.38f, 0.72f, -0.362f), vec3(0.18f, 0.72f, -0.362f), C.screen, Z);
  K.quad(vec3(0.2f, 0.67f, -0.361f), vec3(0.34f, 0.67f, -0.361f), vec3(0.34f, 0.685f, -0.361f), vec3(0.2f, 0.685f, -0.361f), C.glow, Z);
  cyl(K, vec3(-0.38f, 0.8f, -0.38f), vec3(-0.3f, 0.86f, -0.1f), 0.016f, 0.016f, C.dark, 6);   // the lamp's arm
  cyl(K, vec3(-0.3f, 0.86f, -0.1f), vec3(-0.26f, 0.8f, 0.02f), 0.016f, 0.016f, C.dark, 6);
  cyl(K, vec3(-0.26f, 0.82f, 0.02f), vec3(-0.24f, 0.75f, 0.05f), 0.05f, 0.075f, C.light, 10);   // its shade
  K.ball(vec3(-0.24f, 0.745f, 0.05f), vec3(0.045f, 0.015f, 0.045f), K.paint(glowP(voxRGBA(255, 196, 120))), 2, 8);   // its light
}

bool buildMultitoolItem(const std::string& key, const TileSet& ts, VoxelModel& out) {
  static const SpriteInfo none;
  Kit K(ts, none);
  if (key.rfind("mt:", 0) == 0) {
    u32 seed; int cls, mk;
    if (!parseMultitoolModelKey(key, seed, cls, mk)) return false;
    buildTool(K, ts, seed, cls, mk);
  } else if (key.rfind("tm:", 0) == 0 && key.size() >= 8) {   // "tm:<tool|suit|ship>:<class>"
    const size_t c = key.find(':', 3);
    if (c == std::string::npos || c + 1 >= key.size()) return false;
    buildModule(K, ts, key.substr(3, c - 3), std::max(0, techClassOf(key[c + 1])));
  } else {
    const ItemDef* d = reg().item(key);
    const std::string k = d ? d->str("spaceModel") : std::string();
    if (k == "multitool") buildTool(K, ts, 0, CLS_C, 1);
    else if (k == "battery") buildBattery(K, ts, std::clamp(d->props.value("batteryClass", 0), 0, 3));
    else if (k == "techmod") buildModule(K, ts, d->str("techModule", "tool"), CLS_C);
    else return false;
  }
  if (K.quads.empty()) return false;
  Kit::Finish f; f.sz = 1;
  K.finish(out, f);
  out.key = key;
  return true;
}

} // namespace dq
