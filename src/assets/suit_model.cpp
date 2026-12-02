// assets/suit_model.cpp — the space suit's hard parts (see suit_model.h), built in planes with the low-poly items' kit
// (assets/item_lowpoly_kit.h) and painted from the hull plates' own pictures in each suit's colours.
#include "assets/suit_model.h"
#include "assets/item_lowpoly_kit.h"
#include "assets/tileset.h"
#include <map>
#include <mutex>

namespace dq {

using namespace lpi;

namespace {
struct Look {
  const char* key;
  const char* shell[2]; const char* accent[2]; const char* dark[2];   // the pictures (a name, else another)
  u32 shellC, accentC, darkC, glass, light;                          // their colours where there's no picture
};
constexpr u32 RGB(int r, int g, int b) { return voxRGBA(r, g, b); }
const Look LOOKS[] = {
  {"patchwork", {"hull_plate_white", "white_concrete"}, {"hull_plate_orange", "orange_concrete"}, {"hull_plate_gray", "gray_concrete"},
   RGB(222, 218, 206), RGB(222, 118, 40), RGB(84, 88, 96), RGB(150, 205, 225), RGB(120, 255, 150)},
  {"voidwalker", {"hull_plate_light_gray", "light_gray_concrete"}, {"hull_plate_cyan", "cyan_concrete"}, {"hull_plate_black", "black_concrete"},
   RGB(150, 156, 166), RGB(40, 196, 190), RGB(40, 42, 48), RGB(110, 210, 225), RGB(80, 240, 255)},
  {"pathfinder", {"hull_plate_light_gray", "sandstone"}, {"hull_plate_yellow", "yellow_concrete"}, {"hull_plate_brown", "brown_concrete"},
   RGB(196, 180, 140), RGB(214, 168, 60), RGB(90, 70, 50), RGB(240, 210, 130), RGB(255, 200, 80)},
  {"deepfarer", {"hull_plate_blue", "blue_concrete"}, {"hull_plate_red", "red_concrete"}, {"hull_plate_black", "black_concrete"},
   RGB(44, 58, 96), RGB(214, 58, 52), RGB(26, 30, 44), RGB(150, 170, 230), RGB(255, 90, 80)},
  {"starborn", {"hull_plate_white", "white_concrete"}, {"hull_plate_purple", "purple_concrete"}, {"hull_plate_magenta", "magenta_concrete"},
   RGB(238, 236, 244), RGB(150, 120, 200), RGB(70, 60, 96), RGB(200, 160, 255), RGB(210, 150, 255)},
};
const Look* lookOf(const std::string& k) { for (const Look& L : LOOKS) if (k == L.key) return &L; return nullptr; }

struct Paints { int shell, shellD, accent, dark, metal, glass, streak, glowA, glowB, glowC, lamp, rubber, pad; };
Paints paintsFor(Kit& K, const Look& L, const TileSet& ts) {
  auto tile = [&](const char* const n[2], u32 c, vec4 rect, float k) {
    for (int i = 0; i < 2; i++) { auto it = ts.index.find(n[i]); if (it != ts.index.end()) return K.paint(tileP(it->second, rect, k)); }
    return K.paint(flatP(c, k));
  };
  Paints P;
  P.shell = tile(L.shell, L.shellC, vec4(1, 1, 7, 7), 1.0f);
  P.shellD = tile(L.shell, L.shellC, vec4(1, 1, 7, 7), 0.86f);
  P.accent = tile(L.accent, L.accentC, vec4(2, 2, 6, 6), 1.0f);
  P.dark = tile(L.dark, L.darkC, vec4(0, 0, 6, 6), 1.0f);
  P.metal = K.paint(flatP(RGB(168, 172, 178)));
  P.rubber = K.paint(flatP(RGB(46, 48, 54)));
  // the visor: clear glass faintly tinted (drawn see-through after the rest: the face shows inside)
  P.glass = K.paint(flatP((L.glass & 0xFFFFFFu) | (u32)VOXEL_GLASS << 24));
  P.streak = K.paint(flatP(RGB(236, 244, 250)));
  P.glowA = K.paint(glowP(RGB(70, 180, 255)));    // azure: power
  P.glowB = K.paint(glowP(RGB(255, 180, 70)));    // amber: air
  P.glowC = K.paint(glowP(RGB(255, 70, 60)));     // red: warning
  P.lamp = K.paint(glowP(RGB(255, 244, 210)));
  // the helmet's inside: quilted padding, darker than anything outside (the pack's grey wool, in shadow)
  { static const char* const pad[2] = {"gray_wool", "black_wool"}; P.pad = tile(pad, RGB(58, 60, 66), vec4(0, 0, 6, 6), 0.62f); }
  return P;
}

// a band of panels round the y axis between rings (y, rx, rz): segment i's paint from pick(i, band). Segment 0 faces -z.
void bowl(Kit& K, const std::vector<vec3>& rings, int n, const std::function<int(int, int)>& pick, bool tip) {
  auto at = [&](int r, int j) {
    const float a = -PI / 2 + ((float)j - 0.5f) * TAU / n;
    return vec3(std::cos(a) * rings[(size_t)r].y, rings[(size_t)r].x, std::sin(a) * rings[(size_t)r].z);
  };
  for (int r = 0; r + 1 < (int)rings.size(); r++) {
    const vec3 mid(0, (rings[(size_t)r].x + rings[(size_t)r + 1].x) * 0.5f, 0);
    for (int i = 0; i < n; i++) {
      const vec3 a = at(r, i), b = at(r, i + 1), c = at(r + 1, i + 1), d = at(r + 1, i);
      const vec3 hint = (a + b + c + d) * 0.25f - mid;
      K.quad(a, b, c, d, pick(i, r), hint, vec2(0, 1), vec2(1, 1), vec2(1, 0), vec2(0, 0));
    }
  }
  if (tip) {   // the crown closed to a point
    const int r = (int)rings.size() - 1;
    const vec3 top(0, rings[(size_t)r].x + 0.6f, 0);
    for (int i = 0; i < n; i++) K.quad(at(r, i), at(r, i + 1), top, top, pick(i, r), vec3(0, 1, 0), vec2(0, 1), vec2(1, 1), vec2(0.5f, 0), vec2(0.5f, 0));
  }
}
// the same band of panels seen from inside: each facing in (pick < 0: left open)
void bowlInside(Kit& K, const std::vector<vec3>& rings, int n, const std::function<int(int, int)>& pick, bool tip) {
  auto at = [&](int r, int j) {
    const float a = -PI / 2 + ((float)j - 0.5f) * TAU / n;
    return vec3(std::cos(a) * rings[(size_t)r].y, rings[(size_t)r].x, std::sin(a) * rings[(size_t)r].z);
  };
  for (int r = 0; r + 1 < (int)rings.size(); r++) {
    const vec3 mid(0, (rings[(size_t)r].x + rings[(size_t)r + 1].x) * 0.5f, 0);
    for (int i = 0; i < n; i++) {
      const int pt = pick(i, r);
      if (pt < 0) continue;
      const vec3 a = at(r, i), b = at(r, i + 1), c = at(r + 1, i + 1), d = at(r + 1, i);
      K.quad(a, b, c, d, pt, mid - (a + b + c + d) * 0.25f, vec2(0, 1), vec2(1, 1), vec2(1, 0), vec2(0, 0));
    }
  }
  if (tip) {
    const int r = (int)rings.size() - 1;
    const vec3 top(0, rings[(size_t)r].x + 0.45f, 0);
    for (int i = 0; i < n; i++) if (const int pt = pick(i, r); pt >= 0) K.quad(at(r, i), at(r, i + 1), top, top, pt, vec3(0, -1, 0), vec2(0, 1), vec2(1, 1), vec2(0.5f, 0), vec2(0.5f, 0));
  }
}
// a ring (a band with an inside and a top) round the y axis: from y0 to y1, its outside rx, rz and its inside thinner by t
void ringBand(Kit& K, float y0, float y1, float rx, float rz, float t, int paint, int n = 12) {
  std::vector<vec3> out = {{y0, rx - 0.25f, rz - 0.25f}, {y0 + 0.3f, rx, rz}, {y1 - 0.3f, rx, rz}, {y1, rx - 0.25f, rz - 0.25f}};
  bowl(K, out, n, [&](int, int) { return paint; }, false);
  // its top and bottom lips, and the inside
  auto at = [&](float y, float ax, float az, int j) { const float a = -PI / 2 + ((float)j - 0.5f) * TAU / n; return vec3(std::cos(a) * ax, y, std::sin(a) * az); };
  for (int j = 0; j < n; j++) {
    K.quad(at(y1, rx - 0.25f, rz - 0.25f, j), at(y1, rx - 0.25f, rz - 0.25f, j + 1), at(y1, rx - t, rz - t, j + 1), at(y1, rx - t, rz - t, j), paint, vec3(0, 1, 0));
    K.quad(at(y0, rx - 0.25f, rz - 0.25f, j), at(y0, rx - 0.25f, rz - 0.25f, j + 1), at(y0, rx - t, rz - t, j + 1), at(y0, rx - t, rz - t, j), paint, vec3(0, -1, 0));
    const vec3 c(0, (y0 + y1) * 0.5f, 0);
    const vec3 a = at(y0, rx - t, rz - t, j), b = at(y0, rx - t, rz - t, j + 1), cc = at(y1, rx - t, rz - t, j + 1), d = at(y1, rx - t, rz - t, j);
    K.quad(a, b, cc, d, paint, c - (a + b + cc + d) * 0.25f);
  }
}
void boxAt(Kit& K, vec3 c, vec3 half, float ch, int paint, int endPaint = -1, vec3 U = vec3(1, 0, 0), vec3 V = vec3(0, 1, 0), vec3 W = vec3(0, 0, 1)) {
  K.box(c, U, V, W, half, ch, paint, endPaint);
}

// a plain box (six planes) for the small details: lights, grilles, straps, buckles
void flatBox(Kit& K, vec3 c, vec3 h, int paint) {
  const vec3 X(h.x, 0, 0), Y(0, h.y, 0), Z(0, 0, h.z);
  auto f = [&](vec3 n, vec3 u, vec3 v) { const vec3 o = c + n; K.quad(o - u - v, o + u - v, o + u + v, o - u + v, paint, n, vec2(0, 1), vec2(1, 1), vec2(1, 0), vec2(0, 0)); };
  f(X, Z, Y); f(-X, Z, Y); f(Y, X, Z); f(-Y, X, Z); f(Z, X, Y); f(-Z, X, Y);
}

// ---- the pieces
void helmet(Kit& K, const Paints& P) {
  const int n = 12;
  // the bowl: rings (y, rx, rz) from the neck seal up over the crown; the visor the three panels across the front, from
  // the jaw to the brow; the panels round it the frame
  const std::vector<vec3> R = {{-1.2f, 4.8f, 4.8f}, {0.1f, 5.45f, 5.45f}, {2.4f, 5.85f, 5.85f}, {5.8f, 5.85f, 5.85f}, {8.3f, 5.2f, 5.2f}, {9.8f, 3.6f, 3.6f}, {10.5f, 1.3f, 1.3f}};
  bowl(K, R, n, [&](int i, int band) {
    const bool front = i == 0 || i == 1 || i == n - 1;
    if (front && band >= 1 && band <= 3) return P.glass;
    if ((i == 2 || i == n - 2) && band >= 1 && band <= 3) return P.dark;   // the visor's frame at its sides
    if (front && band == 4) return P.accent;                               // ... over its top
    if (band == 0) return P.dark;                                          // the seal ring at the neck
    return band >= 4 ? P.shell : P.shellD;
  }, true);
  // its inside: padding behind and round the head, facing in, a little within the shell (the bowl's own faces only face
  // out: through the visor the world showed through the helmet's back); the visor's glass has no lining
  {
    std::vector<vec3> In = R;
    for (auto& r : In) { r.y = std::max(0.2f, r.y - 0.3f); r.z = std::max(0.2f, r.z - 0.3f); }
    bowlInside(K, In, n, [&](int i, int band) {
      const bool front = i == 0 || i == 1 || i == n - 1;
      return front && band >= 1 && band <= 3 ? -1 : P.pad;
    }, true);
  }
  // a reflection streak across the glass, standing just off it
  {
    const float a0 = PI * 1.5f - 0.5f, a1 = PI * 1.5f - 0.2f;   // (high on the visor, to one side: it shouldn't cross the eyes)
    auto rAt = [&](float y) { for (size_t i = 1; i < R.size(); i++) if (y <= R[i].x) { const float k = (y - R[i - 1].x) / (R[i].x - R[i - 1].x); return R[i - 1].y + (R[i].y - R[i - 1].y) * k; } return R.back().y; };
    const float r0 = rAt(7.7f) * 0.975f + 0.07f, r1 = rAt(6.5f) * 0.975f + 0.07f;   // (just off the glass)
    const vec3 p0(std::cos(a0) * r0, 7.7f, std::sin(a0) * r0), p1(std::cos(a1) * r1, 6.5f, std::sin(a1) * r1);
    const vec3 w(0.14f, 0.14f, 0);
    K.quad(p0 - w, p0 + w, p1 + w, p1 - w, P.streak, vec3(0, 0, -1));
  }
  // the ridge over the crown, front to back
  boxAt(K, vec3(0, 9.55f, 0.3f), vec3(0.7f, 0.5f, 4.3f), 0.28f, P.accent);
  // ear pieces: round housings, a lamp on the right one, an aerial stub on the left
  for (float s : {1.f, -1.f}) {
    K.shaft(vec3(s * 5.6f, 4.4f, 0.8f), vec3(s * 6.4f, 4.4f, 0.8f), 1.4f, 1.2f, P.dark, 8, true, true, 0, 0, PI / 8);
    K.shaft(vec3(s * 6.35f, 4.4f, 0.8f), vec3(s * 6.6f, 4.4f, 0.8f), 0.75f, 0.55f, P.metal, 8);
  }
  boxAt(K, vec3(6.0f, 6.6f, -1.9f), vec3(0.5f, 0.45f, 0.7f), 0.15f, P.dark);
  flatBox(K, vec3(6.0f, 6.6f, -2.65f), vec3(0.36f, 0.32f, 0.1f), P.lamp);
  K.shaft(vec3(-6.3f, 5.4f, 1.6f), vec3(-6.6f, 9.2f, 2.4f), 0.22f, 0.16f, P.metal, 5);
  K.ball(vec3(-6.6f, 9.3f, 2.4f), vec3(0.35f), P.glowC, 2, 6);
}

// the O2 light bar on the helmet's back (sim/visor.h o2Bar): a dark strip on the back facet of the bowl, and its five cells
// (k 0..4 left to right as seen from behind; c: o dark, g green, a amber, r red, the lit ones glowing), each its own model so
// the body draws the ones the wearer's air lights (render/char_layer.cpp)
void o2Housing(Kit& K, const Paints& P) { flatBox(K, vec3(0, 4.1f, 5.7f), vec3(1.5f, 0.9f, 0.07f), P.dark); }
void o2Cell(Kit& K, const Paints& P, int k, char c) {
  const int paint = c == 'g' ? K.paint(glowP(RGB(96, 236, 124))) : c == 'a' ? P.glowB : c == 'r' ? P.glowC : K.paint(flatP(RGB(34, 38, 44)));
  flatBox(K, vec3(-1.12f + k * 0.56f, 4.1f, 5.8f), vec3(0.24f, 0.62f, 0.05f), paint);   // (filling from the left as you see it from behind)
}

void collar(Kit& K, const Paints& P) {
  ringBand(K, 10.9f, 12.9f, 5.0f, 3.6f, 0.9f, P.dark);
  ringBand(K, 12.3f, 13.1f, 5.25f, 3.85f, 0.6f, P.metal);
}

void chest(Kit& K, const Paints& P) {
  const float z = -3.55f;
  boxAt(K, vec3(0, 8.1f, z - 0.35f), vec3(2.25f, 1.7f, 0.45f), 0.35f, P.dark, P.shellD);
  const int L[3] = {P.glowA, P.glowB, P.glowC};
  for (int i = 0; i < 3; i++) flatBox(K, vec3(-1.25f + 1.25f * i, 8.75f, z - 0.86f), vec3(0.38f, 0.32f, 0.12f), L[i]);
  for (int i = 0; i < 3; i++) flatBox(K, vec3(-1.1f + 1.1f * i, 7.25f, z - 0.82f), vec3(0.42f, 0.36f, 0.08f), P.metal);
  // the straps of the pack over the shoulders, down to the chest unit
  for (float s : {1.f, -1.f}) {
    flatBox(K, vec3(s * 2.55f, 10.4f, z + 0.05f), vec3(0.6f, 1.9f, 0.18f), P.rubber);
    flatBox(K, vec3(s * 2.75f, 12.35f, 0.0f), vec3(0.65f, 0.25f, 3.3f), P.rubber);
  }
}

void pack(Kit& K, const Paints& P) {
  const float z = 3.45f;
  boxAt(K, vec3(0, 6.6f, z + 1.35f), vec3(3.2f, 4.5f, 1.35f), 0.55f, P.shell, P.shellD);   // the case
  flatBox(K, vec3(0, 6.6f, z + 2.75f), vec3(2.4f, 3.4f, 0.12f), P.shellD);           // its lid
  for (int i = 0; i < 4; i++) flatBox(K, vec3(0, 8.6f - i * 0.75f, z + 2.92f), vec3(1.6f, 0.18f, 0.06f), P.dark);   // a vent
  flatBox(K, vec3(0, 3.6f, z + 2.9f), vec3(0.9f, 0.45f, 0.1f), P.accent);
  flatBox(K, vec3(1.4f, 3.6f, z + 2.95f), vec3(0.22f, 0.22f, 0.06f), P.glowA);
  for (float s : {1.f, -1.f}) {   // two tanks upright at its sides
    K.shaft(vec3(s * 3.55f, 3.2f, z + 1.3f), vec3(s * 3.55f, 9.6f, z + 1.3f), 0.95f, 0.95f, P.accent, 6, false, false);
    K.ball(vec3(s * 3.55f, 9.6f, z + 1.3f), vec3(0.95f, 0.55f, 0.95f), P.accent, 2, 6);
    K.ball(vec3(s * 3.55f, 3.2f, z + 1.3f), vec3(0.95f, 0.45f, 0.95f), P.dark, 2, 6);
    K.shaft(vec3(s * 3.55f, 6.8f, z + 1.3f), vec3(s * 3.55f, 7.3f, z + 1.3f), 1.02f, 1.02f, P.metal, 6, false, false);
  }
  // the hose from the pack's top to the collar
  K.shaft(vec3(-2.2f, 10.9f, z + 1.2f), vec3(-3.1f, 12.6f, z + 0.4f), 0.45f, 0.45f, P.rubber, 6);
  K.shaft(vec3(-3.1f, 12.6f, z + 0.4f), vec3(-3.9f, 12.9f, 1.6f), 0.45f, 0.42f, P.rubber, 6);
}

void belt(Kit& K, const Paints& P) {
  boxAt(K, vec3(0, 1.05f, 0), vec3(4.95f, 0.65f, 3.25f), 0.35f, P.dark);
  flatBox(K, vec3(0, 1.05f, -3.3f), vec3(1.0f, 0.62f, 0.2f), P.accent);
  boxAt(K, vec3(3.3f, 0.6f, -2.9f), vec3(0.9f, 1.0f, 0.45f), 0.2f, P.shellD);   // a pouch
}

void shoulder(Kit& K, const Paints& P, float aw) {
  // a rounded plate over the shoulder's top and outside, its edge trimmed
  const vec3 c(0.45f, 1.35f, 0);
  const float t = 0.28f;   // tilted out
  const vec3 U(std::cos(t), -std::sin(t), 0), V(std::sin(t), std::cos(t), 0), W(0, 0, 1);
  boxAt(K, c, vec3(aw * 0.5f + 1.25f, 1.25f, 3.05f), 0.75f, P.shell, P.shellD, U, V, W);
  boxAt(K, c + V * 1.0f + U * 0.2f, vec3(aw * 0.5f + 0.9f, 0.35f, 2.6f), 0.0f, P.accent, -1, U, V, W);
  boxAt(K, c - V * 1.15f + U * 0.5f, vec3(aw * 0.5f + 1.05f, 0.25f, 2.95f), 0.0f, P.dark, -1, U, V, W);
}

void elbow(Kit& K, const Paints& P, float aw) {
  boxAt(K, vec3(0, 0.3f, 2.7f), vec3(aw * 0.42f, 1.25f, 0.5f), 0.3f, P.shell, P.dark);
  flatBox(K, vec3(0, 0.3f, 2.55f), vec3(aw * 0.5f + 0.25f, 0.4f, 0.45f), P.dark);
}

void cuff(Kit& K, const Paints& P, float aw) {
  boxAt(K, vec3(0, -3.55f, 0), vec3(aw * 0.5f + 0.95f, 0.6f, 2.95f), 0.3f, P.dark);
  flatBox(K, vec3(0, -3.0f, 0), vec3(aw * 0.5f + 0.85f, 0.18f, 2.85f), P.accent);
  flatBox(K, vec3(0, -3.55f, -3.0f), vec3(0.45f, 0.3f, 0.1f), P.glowA);   // the cuff's little display
}

void knee(Kit& K, const Paints& P) {
  boxAt(K, vec3(0, -0.55f, -2.75f), vec3(1.75f, 1.55f, 0.5f), 0.45f, P.shell, P.dark);
  flatBox(K, vec3(0, -0.55f, -3.2f), vec3(0.8f, 0.6f, 0.12f), P.accent);
}

void bootCuff(Kit& K, const Paints& P) {
  boxAt(K, vec3(0, -2.25f, -0.25f), vec3(2.75f, 0.55f, 2.9f), 0.3f, P.dark);
  flatBox(K, vec3(0, -1.75f, -0.25f), vec3(2.6f, 0.15f, 2.75f), P.accent);
}

struct Cache {
  std::mutex mu;
  std::map<std::string, std::unique_ptr<VoxelModel>> m;
};
Cache& cache() { static auto* c = new Cache(); return *c; }
}  // namespace

bool suitModelLook(const std::string& look) { return lookOf(look) != nullptr; }

bool buildSuitPiece(const std::string& look, const std::string& piece, float aw, const TileSet& ts, VoxelModel& out, bool asItem) {
  const Look* L = lookOf(look);
  if (!L) return false;
  static const SpriteInfo none;
  Kit K(ts, none);
  const Paints P = paintsFor(K, *L, ts);
  if (piece == "helmet") helmet(K, P);
  else if (piece == "collar") collar(K, P);
  else if (piece == "chest") chest(K, P);
  else if (piece == "pack") pack(K, P);
  else if (piece == "belt") belt(K, P);
  else if (piece == "shoulder") shoulder(K, P, aw);
  else if (piece == "elbow") elbow(K, P, aw);
  else if (piece == "cuff") cuff(K, P, aw);
  else if (piece == "knee") knee(K, P);
  else if (piece == "bootcuff") bootCuff(K, P);
  else if (piece == "o2bar") o2Housing(K, P);
  else if (piece.size() == 8 && piece.compare(0, 6, "o2cell") == 0 && piece[6] >= '0' && piece[6] < '5') o2Cell(K, P, piece[6] - '0', piece[7]);
  else return false;
  if (K.quads.empty()) return false;
  Kit::Finish f; f.sz = 1;
  if (asItem) {   // centred, turned round to face +z (an item's front), 0.7 of a block across
    vec3 lo(1e9f), hi(-1e9f);
    for (auto& q : K.quads) for (auto& v : q.v) { lo = glm::min(lo, v.p); hi = glm::max(hi, v.p); }
    const vec3 c = (lo + hi) * 0.5f;
    for (auto& q : K.quads) for (auto& v : q.v) v.p = vec3(-(v.p.x - c.x), v.p.y - c.y, -(v.p.z - c.z));
    f.sz = 0.7f / std::max({hi.x - lo.x, hi.y - lo.y, 1e-3f});
  }
  K.finish(out, f);
  out.key = "suit:" + look + ":" + piece;
  return true;
}

const VoxelModel* suitPiece(const std::string& look, const std::string& piece, float aw, const TileSet& ts) {
  const std::string key = look + ":" + piece + ":" + std::to_string((int)aw);
  Cache& C = cache();
  {
    std::lock_guard<std::mutex> lk(C.mu);
    auto it = C.m.find(key);
    if (it != C.m.end()) return it->second && it->second->ready() ? it->second.get() : nullptr;
  }
  auto m = std::make_unique<VoxelModel>();
  if (buildSuitPiece(look, piece, aw, ts, *m)) { m->gl.upload(m->data); m->data.verts.clear(); }
  else m.reset();
  std::lock_guard<std::mutex> lk(C.mu);
  auto& slot = C.m[key];
  slot = std::move(m);
  return slot && slot->ready() ? slot.get() : nullptr;
}

void suitModelsReset() {
  Cache& C = cache();
  std::lock_guard<std::mutex> lk(C.mu);
  C.m.clear();
}

} // namespace dq
