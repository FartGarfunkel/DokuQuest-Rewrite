// assets/prop_lowpoly.cpp — the low-poly props' builders (see prop_lowpoly.h). Each is chamfered boxes, tapered shafts and
// faceted balls from the low-poly kit, in flat colours from the ship kit's palette (docs/research/SHIP_KIT_NOTES.md 6.2),
// with glowing parts unlit. Model space: one block across (x, z -0.5..0.5), the floor at y = -0.5, the back toward -z;
// seated or standing at a fitting, you face +z.
//   captain_seat   the helm: a pedestal, a padded seat and a high raked back with its headrest, armrests, the flight
//                  stick under the right hand and the throttle under the left, lit tips, azure trim down the back
//   crew_seat      the same make, a lower back, plain armrests, one line of trim
//   helm_console   a cabinet, a desk raked toward you with a row of lit buttons, three screens standing behind it (the
//                  middle one square on, the side ones turned toward you): green text, amber bars, an azure sweep
//   cargo_crate    a chamfered steel box, orange guards up its corners, a lid seam, handles, a yellow stencil plate
//   bunk           one berth on four posts (two stacked make a bunk pair), its frame, a mattress under a navy blanket,
//                  a pillow at the head and a reading lamp
//   kit_locker     a tall cabinet, two doors with vents and handles, a number plate each, an amber light over them
#include "assets/prop_lowpoly.h"
#include "assets/item_lowpoly_kit.h"
#include <functional>
#include <map>

namespace dq {

using namespace lpi;

namespace {

const vec3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);

// the palette (docs/research/SHIP_KIT_NOTES.md 6.2)
struct Pal {
  int pad, padSeam, dark, darkEdge, light, shell, azure, amber, red;
  explicit Pal(Kit& K)
      : pad(K.paint(flatP(voxRGBA(38, 41, 46)))), padSeam(K.paint(flatP(voxRGBA(24, 26, 29)))), dark(K.paint(flatP(voxRGBA(43, 48, 54)))),
        darkEdge(K.paint(flatP(voxRGBA(30, 34, 38)))), light(K.paint(flatP(voxRGBA(150, 157, 164)))), shell(K.paint(flatP(voxRGBA(112, 119, 127)))), azure(K.paint(glowP(voxRGBA(47, 168, 255)))),
        amber(K.paint(glowP(voxRGBA(255, 138, 31)))), red(K.paint(glowP(voxRGBA(255, 59, 48)))) {}
};

// a box raked back about x by `lean` (radians): its up leans toward -z
void rakedBox(Kit& K, vec3 c, float lean, vec3 half, float ch, int paint, int endPaint = -1) {
  const vec3 V = glm::normalize(vec3(0, std::cos(lean), -std::sin(lean))), W = glm::cross(X, V);
  K.box(c, X, V, W, half, ch, paint, endPaint);
}

void captainSeat(Kit& K) {
  const Pal P(K);
  K.box(vec3(0, -0.47f, 0), X, Y, Z, vec3(0.22f, 0.03f, 0.22f), 0.f, P.dark, P.darkEdge);                  // the pedestal's foot
  K.shaft(vec3(0, -0.44f, 0), vec3(0, -0.26f, 0), 0.07f, 0.055f, P.light, 6, false, false);                                 // its column
  // two-tone, as low-poly reads best: a light shell with the dark cushions set in it
  K.box(vec3(0, -0.245f, 0.03f), X, Y, Z, vec3(0.35f, 0.035f, 0.34f), 0.f, P.light, P.shell);                // the seat's shell
  K.box(vec3(0, -0.185f, 0.045f), X, Y, Z, vec3(0.29f, 0.03f, 0.28f), 0.035f, P.pad, P.padSeam);            // its cushion
  const float lean = 0.18f;
  rakedBox(K, vec3(0, 0.1f, -0.355f), lean, vec3(0.34f, 0.29f, 0.035f), 0.f, P.light, P.shell);            // the high back's shell
  rakedBox(K, vec3(0, 0.08f, -0.305f), lean, vec3(0.27f, 0.24f, 0.03f), 0.035f, P.pad, P.padSeam);         // its cushion
  rakedBox(K, vec3(0, 0.41f, -0.33f), lean, vec3(0.17f, 0.06f, 0.04f), 0.f, P.pad, P.padSeam);            // the headrest
  for (float s : {-1.f, 1.f}) {
    rakedBox(K, vec3(0.345f * s, 0.1f, -0.355f), lean, vec3(0.006f, 0.26f, 0.03f), 0.f, P.azure);           // trim down its sides
    K.box(vec3(0.4f * s, -0.07f, 0.03f), X, Y, Z, vec3(0.05f, 0.03f, 0.27f), 0.f, P.dark, P.darkEdge);     // an armrest
    K.shaft(vec3(0.4f * s, -0.16f, -0.12f), vec3(0.4f * s, -0.1f, -0.12f), 0.025f, 0.025f, P.light, 4, false, false);      // its post
  }
  // the flight stick under the right hand (seated facing +z, the right is -x), a red lit button on its grip
  K.shaft(vec3(-0.4f, -0.04f, 0.21f), vec3(-0.41f, 0.1f, 0.25f), 0.022f, 0.026f, P.light, 5, false, false);
  K.ball(vec3(-0.41f, 0.115f, 0.255f), vec3(0.03f), P.red, 2, 5);
  // the throttle under the left: a lever in its gate, an amber grip
  K.box(vec3(0.4f, -0.03f, 0.18f), X, Y, Z, vec3(0.035f, 0.012f, 0.07f), 0.f, P.darkEdge);
  K.shaft(vec3(0.4f, -0.02f, 0.17f), vec3(0.4f, 0.06f, 0.2f), 0.012f, 0.012f, P.light, 4, false, false);
  K.box(vec3(0.4f, 0.07f, 0.205f), X, Y, Z, vec3(0.03f, 0.018f, 0.022f), 0.f, P.amber);
}

// a box turned about y by `yaw` (a screen turned toward the middle)
void yawBox(Kit& K, vec3 c, float yaw, vec3 half, float ch, int paint, int endPaint = -1) {
  const vec3 U(std::cos(yaw), 0, -std::sin(yaw)), W(std::sin(yaw), 0, std::cos(yaw));
  K.box(c, U, Y, W, half, ch, paint, endPaint);
}

void crewSeat(Kit& K) {
  const Pal P(K);
  K.box(vec3(0, -0.47f, 0), X, Y, Z, vec3(0.2f, 0.03f, 0.2f), 0.f, P.dark, P.darkEdge);
  K.shaft(vec3(0, -0.44f, 0), vec3(0, -0.27f, 0), 0.06f, 0.05f, P.light, 6, false, false);
  K.box(vec3(0, -0.245f, 0.03f), X, Y, Z, vec3(0.32f, 0.035f, 0.32f), 0.f, P.light, P.shell);
  K.box(vec3(0, -0.185f, 0.045f), X, Y, Z, vec3(0.27f, 0.03f, 0.26f), 0.035f, P.pad, P.padSeam);
  const float lean = 0.14f;
  rakedBox(K, vec3(0, 0.02f, -0.34f), lean, vec3(0.31f, 0.21f, 0.035f), 0.f, P.light, P.shell);
  rakedBox(K, vec3(0, 0.0f, -0.29f), lean, vec3(0.25f, 0.17f, 0.03f), 0.035f, P.pad, P.padSeam);
  rakedBox(K, vec3(0, 0.2f, -0.31f), lean, vec3(0.25f, 0.006f, 0.03f), 0.f, P.azure);
  for (float s : {-1.f, 1.f}) K.box(vec3(0.36f * s, -0.1f, 0.02f), X, Y, Z, vec3(0.04f, 0.025f, 0.24f), 0.f, P.dark, P.darkEdge);
}

void helmConsole(Kit& K) {
  const Pal P(K);
  const int green = K.paint(glowP(voxRGBA(57, 255, 106))), screenBg = K.paint(glowP(voxRGBA(8, 30, 16))), amberBg = K.paint(glowP(voxRGBA(40, 24, 4)));
  const int azureBg = K.paint(glowP(voxRGBA(10, 34, 60))), ledG = K.paint(glowP(voxRGBA(59, 227, 107)));
  K.box(vec3(0, -0.3f, -0.1f), X, Y, Z, vec3(0.47f, 0.2f, 0.36f), 0.f, P.dark, P.darkEdge);                     // the cabinet
  K.box(vec3(0, -0.32f, 0.27f), X, Y, Z, vec3(0.45f, 0.18f, 0.02f), 0.f, P.shell);                                // its front
  rakedBox(K, vec3(0, -0.07f, 0.1f), -0.3f, vec3(0.48f, 0.03f, 0.32f), 0.02f, P.light, P.shell);                  // the desk, raked toward you
  const vec3 V = glm::normalize(vec3(0, std::cos(0.3f), std::sin(0.3f))), W = glm::cross(X, V);                   // (its up, and its depth)
  const int lit[5] = {P.red, P.amber, ledG, P.azure, P.amber};
  for (int i = 0; i < 5; i++)                                                                                       // a row of lit buttons
    K.box(vec3(-0.28f + i * 0.14f, -0.07f, 0.1f) + V * 0.035f + W * 0.12f, X, V, W, vec3(0.035f, 0.012f, 0.03f), 0.f, lit[i]);
  K.shaft(vec3(0, -0.06f, -0.3f), vec3(0, 0.08f, -0.3f), 0.05f, 0.04f, P.dark, 5, false, false);                  // the screens' post
  struct Scr { vec3 c; float yaw; int bg, fg; };
  const Scr S[3] = {{vec3(0, 0.25f, -0.3f), 0.f, screenBg, green}, {vec3(-0.33f, 0.22f, -0.2f), 0.45f, amberBg, P.amber}, {vec3(0.33f, 0.22f, -0.2f), -0.45f, azureBg, P.azure}};
  for (int k = 0; k < 3; k++) {
    const Scr& sc = S[k];
    const vec3 fwd(std::sin(sc.yaw), 0, std::cos(sc.yaw)), across(std::cos(sc.yaw), 0, -std::sin(sc.yaw));
    yawBox(K, sc.c, sc.yaw, vec3(0.155f, 0.13f, 0.025f), 0.f, P.light, P.shell);                                  // the bezel
    yawBox(K, sc.c + fwd * 0.027f, sc.yaw, vec3(0.135f, 0.11f, 0.003f), 0.f, sc.bg);                               // the screen
    for (int l = 0; l < 4; l++) {                                                                                   // lines of text, bars, a sweep
      const float w = k == 1 ? 0.025f : (0.05f + 0.03f * ((l * 7 + k) % 3));
      const vec3 at = k == 1 ? sc.c + fwd * 0.031f + across * (-0.09f + l * 0.06f) + vec3(0, -0.06f + 0.012f * (l % 3), 0)
                             : sc.c + fwd * 0.031f + across * (-0.11f + w) + vec3(0, 0.07f - l * 0.045f, 0);
      yawBox(K, at, sc.yaw, k == 1 ? vec3(w, 0.03f + 0.012f * (l % 3), 0.002f) : vec3(w, 0.008f, 0.002f), 0.f, sc.fg);
    }
  }
}

void cargoCrate(Kit& K) {
  const Pal P(K);
  const int steel = K.paint(flatP(voxRGBA(62, 68, 76))), orange = K.paint(flatP(voxRGBA(217, 102, 26))), yellow = K.paint(flatP(voxRGBA(242, 194, 0)));
  K.box(vec3(0, -0.07f, 0), X, Y, Z, vec3(0.43f, 0.43f, 0.43f), 0.03f, steel, P.dark);                           // the box
  for (float sx : {-1.f, 1.f}) for (float sz : {-1.f, 1.f})
    K.box(vec3(0.405f * sx, -0.07f, 0.405f * sz), X, Y, Z, vec3(0.05f, 0.44f, 0.05f), 0.f, orange);                // its corner guards
  K.box(vec3(0, 0.22f, 0), X, Y, Z, vec3(0.44f, 0.008f, 0.44f), 0.f, P.darkEdge);                                 // the lid's seam
  for (float sx : {-1.f, 1.f}) K.box(vec3(0.44f * sx, 0.06f, 0), X, Y, Z, vec3(0.012f, 0.03f, 0.13f), 0.f, P.light);   // handles
  K.box(vec3(0, -0.04f, 0.435f), X, Y, Z, vec3(0.16f, 0.09f, 0.006f), 0.f, yellow);                               // the stencil plate
  for (float dx : {-0.06f, 0.06f}) K.box(vec3(dx, -0.04f, 0.442f), X, Y, Z, vec3(0.03f, 0.06f, 0.003f), 0.f, P.darkEdge);   // its number
}

void bunk(Kit& K) {
  const Pal P(K);
  const int mattress = K.paint(flatP(voxRGBA(96, 108, 122))), blanket = K.paint(flatP(voxRGBA(34, 50, 76))), pillow = K.paint(flatP(voxRGBA(208, 212, 218)));
  const int lamp = K.paint(glowP(voxRGBA(255, 226, 176)));
  for (float sx : {-1.f, 1.f}) for (float sz : {-1.f, 1.f})
    K.box(vec3(0.455f * sx, 0, 0.455f * sz), X, Y, Z, vec3(0.035f, 0.5f, 0.035f), 0.f, P.light);                  // the posts
  K.box(vec3(0, -0.15f, 0), X, Y, Z, vec3(0.47f, 0.035f, 0.47f), 0.f, P.dark, P.darkEdge);                        // the frame
  K.box(vec3(0, -0.07f, 0), X, Y, Z, vec3(0.42f, 0.045f, 0.42f), 0.03f, mattress);                                // the mattress
  K.box(vec3(0, -0.015f, 0.1f), X, Y, Z, vec3(0.43f, 0.015f, 0.32f), 0.01f, blanket);                             // the blanket
  K.box(vec3(0, -0.005f, -0.31f), X, Y, Z, vec3(0.24f, 0.035f, 0.08f), 0.03f, pillow);                            // the pillow at the head
  K.box(vec3(0, -0.36f, 0), X, Y, Z, vec3(0.47f, 0.02f, 0.47f), 0.f, P.darkEdge);                                 // a stowage shelf under it
  K.box(vec3(0, 0.36f, -0.475f), X, Y, Z, vec3(0.07f, 0.025f, 0.02f), 0.f, P.dark);                               // the reading lamp
  K.box(vec3(0, 0.345f, -0.455f), X, Y, Z, vec3(0.055f, 0.008f, 0.012f), 0.f, lamp);
}

void kitLocker(Kit& K) {
  const Pal P(K);
  const int door = K.paint(flatP(voxRGBA(84, 92, 101))), plate = K.paint(flatP(voxRGBA(242, 194, 0)));
  K.box(vec3(0, 0, -0.06f), X, Y, Z, vec3(0.46f, 0.5f, 0.4f), 0.f, P.dark, P.darkEdge);                           // the cabinet
  for (float s : {-1.f, 1.f}) {
    K.box(vec3(0.225f * s, 0.0f, 0.345f), X, Y, Z, vec3(0.215f, 0.45f, 0.012f), 0.008f, door);                      // a door
    for (int v = 0; v < 3; v++) K.box(vec3(0.225f * s, 0.28f + v * 0.045f, 0.359f), X, Y, Z, vec3(0.13f, 0.009f, 0.003f), 0.f, P.darkEdge);   // vents
    K.box(vec3(0.05f * s, -0.02f, 0.364f), X, Y, Z, vec3(0.012f, 0.07f, 0.01f), 0.f, P.light);                      // a handle
    K.box(vec3(0.225f * s, -0.3f, 0.36f), X, Y, Z, vec3(0.05f, 0.035f, 0.003f), 0.f, plate);                         // its number plate
  }
  K.box(vec3(0, 0.47f, 0.35f), X, Y, Z, vec3(0.035f, 0.012f, 0.008f), 0.f, P.amber);                               // the light over them
}

struct Builder { void (*fn)(Kit&); size_t budget; };
const std::map<std::string, Builder>& builders() {
  static const std::map<std::string, Builder> B = {
      {"captain_seat", {captainSeat, 600}},
      {"crew_seat", {crewSeat, 600}},
      {"helm_console", {helmConsole, 1200}},
      {"cargo_crate", {cargoCrate, 600}},
      {"bunk", {bunk, 600}},
      {"kit_locker", {kitLocker, 600}},
  };
  return B;
}

} // namespace

const std::vector<std::string>& propNames() {
  static const std::vector<std::string> N = [] { std::vector<std::string> v; for (auto& [k, b] : builders()) v.push_back(k); return v; }();
  return N;
}
bool propKey(const std::string& key) { return key.size() > 5 && key.compare(0, 5, "prop:") == 0 && builders().count(key.substr(5)); }
size_t propBudget(const std::string& name) { auto it = builders().find(name); return it == builders().end() ? 600 : it->second.budget; }
bool buildProp(const std::string& name, const TileSet& ts, VoxelModel& out) {
  auto it = builders().find(name);
  if (it == builders().end()) return false;
  static const SpriteInfo none;
  Kit K(ts, none);
  it->second.fn(K);
  if (K.quads.empty()) return false;
  Kit::Finish f; f.sz = 1; f.kind = VoxelModel::Block;
  K.finish(out, f);
  out.key = "prop:" + name; out.kind = VoxelModel::Block; out.depth = 0.5f;
  return true;
}

} // namespace dq
