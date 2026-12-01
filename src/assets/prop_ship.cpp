// assets/prop_ship.cpp — the ship's fittings among the low-poly props (assets/prop_parts.h), painted from the ship's
// pictures (tools/port/ship_skin_paint.py, in the game's own hand), never flat (only their lights are a colour):
//   captain_seat   upright, sized to the body: the seat at 0.5, the back to 1.5 with head wings, leather on a light steel
//                  shell, thick armrests, the flight stick under the right hand and the throttle under the left, a
//                  pedestal on a floor ring
//   crew_seat      the same make, its back to 1.2, no controls
//   helm_console   the hero: a cabinet and a desk raked toward you, a keyboard, two rows of chunky lit buttons, three
//                  monitors on arms (their screens live: render/ship_screens_layer.cpp draws what the ship is doing on
//                  them, propScreens), and a holo card tilted back over its projector
//   cargo_crate    a steel crate, ochre corner guards; wood_crate the pack's spruce in a braced crate; container_* a
//                  dyed cargo container (teal, red, ochre) with its X brace
//   bunk_*         a wooden alcove bunk, two blocks long, two berths: thick posts, side boards, a mattress at a bed's
//                  height, a blanket folded at the foot, a pillow, a headboard and an amber reading lamp in each berth, a
//                  ladder of thick rungs up the foot
//   kit_locker     a steel locker, two doors, handles, an amber light; wall_lantern a caged lantern on a bracket, its
//                  warm light; tool_rack a board on the wall with tools on it
#include "assets/prop_parts.h"
#include "assets/prop_lowpoly.h"
#include "assets/tileset.h"
#include <vector>

namespace dq::prop {

using namespace lpi;

namespace {

const vec3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);
const vec4 FULL(0, 0, 16, 16);

struct Mat {   // the paints, by material
  int dark, light, leather, wood, cloth, blanket, twill, screen, amber, azure, red, white, green, ochre, teal, redc;
  explicit Mat(Kit& K)
      : dark(tilePaint(K, "sk_skin_dark", FULL, voxRGBA(43, 48, 54))), light(tilePaint(K, "sk_skin_light", FULL, voxRGBA(150, 157, 164))),
        leather(tilePaint(K, "sk_leather", FULL, voxRGBA(107, 74, 50))), wood(tilePaint(K, "sk_ship_wood", FULL, voxRGBA(122, 86, 48))),
        cloth(tilePaint(K, "sk_mattress", FULL, voxRGBA(214, 218, 222), 1.1f)), blanket(tilePaint(K, "sk_blanket", FULL, voxRGBA(52, 72, 102))),
        twill(tilePaint(K, "sk_skin_twill", FULL, voxRGBA(30, 33, 37))), screen(K.paint(glowP(voxRGBA(6, 16, 22)))),
        amber(K.paint(glowP(voxRGBA(255, 180, 92)))), azure(K.paint(glowP(voxRGBA(143, 214, 255)))), red(K.paint(glowP(voxRGBA(255, 70, 56)))),
        white(K.paint(glowP(voxRGBA(236, 240, 244)))), green(K.paint(glowP(voxRGBA(107, 255, 138)))),
        ochre(tilePaint(K, "sk_container_ochre", vec4(2, 2, 6, 14), voxRGBA(199, 154, 46))), teal(tilePaint(K, "sk_container_teal", vec4(2, 2, 6, 14), voxRGBA(46, 124, 134))),
        redc(tilePaint(K, "sk_container_red", vec4(2, 2, 6, 14), voxRGBA(168, 64, 46))) {}
};

// a plane with the whole picture on it (a, b, c, d round it from its bottom left; its face toward hint)
void face(Kit& K, vec3 a, vec3 b, vec3 c, vec3 d, int paint, vec3 hint) { K.quad(a, b, c, d, paint, hint, vec2(0, 1), vec2(1, 1), vec2(1, 0), vec2(0, 0)); }
// a box with a picture on each face, whole (sides, top and bottom), along U, V (up), W
void pbox(Kit& K, vec3 c, vec3 U, vec3 V, vec3 W, vec3 h, int side, int top, int front = -1) {
  auto P = [&](float a, float b, float e) { return c + U * (a * h.x) + V * (b * h.y) + W * (e * h.z); };
  face(K, P(-1, -1, 1), P(1, -1, 1), P(1, 1, 1), P(-1, 1, 1), front >= 0 ? front : side, W);
  face(K, P(1, -1, -1), P(-1, -1, -1), P(-1, 1, -1), P(1, 1, -1), side, -W);
  face(K, P(1, -1, 1), P(1, -1, -1), P(1, 1, -1), P(1, 1, 1), side, U);
  face(K, P(-1, -1, -1), P(-1, -1, 1), P(-1, 1, 1), P(-1, 1, -1), side, -U);
  face(K, P(-1, 1, 1), P(1, 1, 1), P(1, 1, -1), P(-1, 1, -1), top, V);
  face(K, P(-1, -1, -1), P(1, -1, -1), P(1, -1, 1), P(-1, -1, 1), side, -V);
}
void raked(Kit& K, vec3 c, float lean, vec3 half, float ch, int paint) {   // a box leaning back about x (its up toward -z)
  const vec3 V = glm::normalize(vec3(0, std::cos(lean), -std::sin(lean))), W = glm::cross(X, V);
  K.box(c, X, W, V, vec3(half.x, half.z, half.y), ch, paint);
}
void upright(Kit& K, vec3 c, vec3 half, float ch, int paint) { K.box(c, X, Z, Y, vec3(half.x, half.z, half.y), ch, paint); }   // (the kit box runs along its third axis)
void yawed(Kit& K, vec3 c, float yaw, vec3 half, float ch, int paint) {
  const vec3 U(std::cos(yaw), 0, -std::sin(yaw)), W(std::sin(yaw), 0, std::cos(yaw));
  K.box(c, U, Y, W, half, ch, paint);
}

void seat(Kit& K, bool captain) {
  const Mat M(K);
  K.shaft(vec3(0, -0.5f, 0), vec3(0, -0.47f, 0), 0.3f, 0.3f, M.dark, 8);                       // the floor ring
  K.shaft(vec3(0, -0.47f, 0), vec3(0, -0.13f, 0), 0.17f, 0.12f, M.light, 8);                   // the pedestal
  upright(K, vec3(0, -0.08f, 0.02f), vec3(0.36f, 0.06f, 0.34f), 0.04f, M.light);               // the seat's shell
  upright(K, vec3(0, 0.0f, 0.05f), vec3(0.3f, 0.05f, 0.29f), 0.04f, M.leather);                // its cushion (0.5 up)
  const float top = captain ? 0.98f : 0.7f, mid = (top - 0.02f) * 0.5f;
  raked(K, vec3(0, mid, -0.34f), 0.1f, vec3(0.35f, mid + 0.02f, 0.05f), 0.04f, M.light);      // the back's shell
  raked(K, vec3(0, mid + 0.02f, -0.28f), 0.1f, vec3(0.28f, mid - 0.06f, 0.05f), 0.04f, M.leather);
  if (captain) for (float s : {-1.f, 1.f}) {   // head wings
    yawed(K, vec3(0.3f * s, top - 0.16f, -0.26f), -0.45f * s, vec3(0.05f, 0.15f, 0.12f), 0.03f, M.leather);
  }
  for (float s : {-1.f, 1.f}) {   // armrests 0.15 thick, a leather pad on each, a strut under
    upright(K, vec3(0.4f * s, 0.16f, 0.0f), vec3(0.075f, 0.04f, 0.27f), 0.025f, M.dark);
    upright(K, vec3(0.4f * s, 0.21f, 0.0f), vec3(0.06f, 0.015f, 0.24f), 0.012f, M.leather);
    K.shaft(vec3(0.4f * s, -0.06f, -0.12f), vec3(0.4f * s, 0.12f, -0.12f), 0.035f, 0.035f, M.light, 6);
    K.box(vec3(0.355f * s, mid + 0.05f, -0.36f), X, Z, glm::normalize(vec3(0, 1, -0.1f)), vec3(0.008f, 0.03f, mid - 0.05f), 0.f, captain || s > 0 ? M.azure : M.amber);   // trim down the back's side
  }
  if (!captain) return;
  // the flight stick under the right hand (facing +z, the right is -x), a red button on its grip; the throttle under the left
  K.shaft(vec3(-0.4f, 0.22f, 0.18f), vec3(-0.42f, 0.44f, 0.22f), 0.03f, 0.035f, M.dark, 6);
  K.ball(vec3(-0.42f, 0.46f, 0.225f), vec3(0.04f), M.red, 2, 5);
  upright(K, vec3(0.4f, 0.24f, 0.16f), vec3(0.04f, 0.015f, 0.08f), 0.f, M.twill);
  K.shaft(vec3(0.4f, 0.25f, 0.14f), vec3(0.4f, 0.36f, 0.19f), 0.016f, 0.016f, M.light, 5);
  upright(K, vec3(0.4f, 0.37f, 0.195f), vec3(0.035f, 0.022f, 0.026f), 0.f, M.amber);
}

// the helm's three monitors: the middle one big (the system map), the sides turned in (the status, the power)
struct Mon { vec3 c; float yaw, lean; vec2 half; int kind; };
const Mon MONS[3] = {{vec3(0, 0.5f, -0.24f), 0.f, 0.17f, vec2(0.27f, 0.18f), 3},
                     {vec3(-0.36f, 0.4f, -0.16f), 0.5f, 0.12f, vec2(0.13f, 0.11f), 1},
                     {vec3(0.36f, 0.4f, -0.16f), -0.5f, 0.12f, vec2(0.13f, 0.11f), 2}};
void monFrame(const Mon& m, vec3& F, vec3& R, vec3& U) {
  F = glm::normalize(vec3(std::sin(m.yaw), std::sin(m.lean), std::cos(m.yaw)));   // (its face's way)
  R = glm::normalize(glm::cross(Y, F)); U = glm::cross(F, R);
}
void helm(Kit& K) {
  const Mat M(K);
  const int front = tilePaint(K, "sk_skin_lower_m", FULL, voxRGBA(58, 64, 72));
  pbox(K, vec3(0, -0.22f, -0.06f), X, Y, Z, vec3(0.48f, 0.28f, 0.4f), M.dark, M.dark, front);       // the cabinet, its vented front
  const float tilt = 0.21f;                                                                            // (the desk raked 12 degrees toward you)
  const vec3 DV = glm::normalize(vec3(0, std::cos(tilt), std::sin(tilt))), DW = glm::cross(X, DV);
  K.box(vec3(0, 0.08f, 0.04f), X, DV, DW, vec3(0.5f, 0.035f, 0.44f), 0.025f, M.light);               // the desk top
  const vec3 on = vec3(0, 0.08f, 0.04f) + DV * 0.04f;
  K.box(on + DW * 0.2f, X, DV, DW, vec3(0.2f, 0.012f, 0.07f), 0.01f, M.twill);                         // the keyboard
  const int lit[6] = {M.amber, M.azure, M.red, M.white, M.amber, M.azure};
  for (int r = 0; r < 2; r++) for (int i = 0; i < 3; i++) for (float s : {-1.f, 1.f})                  // two rows of chunky buttons each side
    K.box(on + X * (s * (0.28f + i * 0.065f)) + DW * (0.1f + r * 0.09f) + DV * 0.012f, X, DV, DW, vec3(0.026f, 0.02f, 0.026f), 0.006f, lit[(i + r * 3 + (s > 0)) % 6]);
  // three monitors on arms: the middle one big, the sides turned in; each a bezel and its screen (live: propScreens)
  for (const Mon& m : MONS) {
    vec3 F, R, U; monFrame(m, F, R, U);
    K.shaft(vec3(m.c.x, 0.12f, m.c.z - 0.02f), m.c - F * 0.05f, 0.03f, 0.025f, M.dark, 5);              // its arm
    K.box(m.c, R, U, F, vec3(m.half.x + 0.025f, m.half.y + 0.025f, 0.03f), 0.012f, M.dark);              // its bezel
    K.quad(m.c + F * 0.032f - R * m.half.x - U * m.half.y, m.c + F * 0.032f + R * m.half.x - U * m.half.y, m.c + F * 0.032f + R * m.half.x + U * m.half.y,
           m.c + F * 0.032f - R * m.half.x + U * m.half.y, M.screen, F);                                // its dark screen
  }
  // the holo card: a projector puck, the card tilted back over it, an outline and lines of light
  const vec3 puck(0.34f, 0.12f, 0.3f);   // (to the right, near the desk's edge: the card stays under the screens from the seat)
  K.shaft(puck, puck + vec3(0, 0.03f, 0), 0.06f, 0.05f, M.dark, 8);
  K.shaft(puck + vec3(0, 0.03f, 0), puck + vec3(0, 0.036f, 0), 0.04f, 0.04f, M.azure, 8);
  const vec3 cc = puck + vec3(0, 0.12f, -0.03f), cr(std::cos(-0.3f), 0, -std::sin(-0.3f)), cu = glm::normalize(vec3(0, std::cos(0.95f), -std::sin(0.95f)));   // (low, laid well back)
  const vec3 cn = glm::normalize(glm::cross(cr, cu));
  const int holo = K.paint(glassP(voxRGBA(70, 150, 230)));
  K.quad(cc - cr * 0.14f - cu * 0.09f, cc + cr * 0.14f - cu * 0.09f, cc + cr * 0.14f + cu * 0.09f, cc - cr * 0.14f + cu * 0.09f, holo, cn);
  K.quad(cc - cr * 0.14f - cu * 0.09f, cc + cr * 0.14f - cu * 0.09f, cc + cr * 0.14f + cu * 0.09f, cc - cr * 0.14f + cu * 0.09f, holo, -cn);
  for (float s : {-1.f, 1.f}) {
    K.box(cc + cu * (0.09f * s), cr, cu, cn, vec3(0.14f, 0.006f, 0.004f), 0.f, M.azure);
    K.box(cc + cr * (0.14f * s), cr, cu, cn, vec3(0.006f, 0.09f, 0.004f), 0.f, M.azure);
  }
  for (int l = 0; l < 3; l++) K.box(cc + cr * (-0.05f + l * 0.02f) + cu * (0.04f - l * 0.035f), cr, cu, cn, vec3(0.06f - l * 0.015f, 0.005f, 0.003f), 0.f, l == 1 ? M.white : M.azure);
}

void crate(Kit& K) {
  const Mat M(K);
  pbox(K, vec3(0, -0.07f, 0), X, Y, Z, vec3(0.43f, 0.43f, 0.43f), M.dark, M.light);
  for (float sx : {-1.f, 1.f}) for (float sz : {-1.f, 1.f}) upright(K, vec3(0.41f * sx, -0.07f, 0.41f * sz), vec3(0.055f, 0.44f, 0.055f), 0.015f, M.ochre);
  upright(K, vec3(0, 0.22f, 0), vec3(0.44f, 0.012f, 0.44f), 0.f, M.dark);
  for (float sx : {-1.f, 1.f}) upright(K, vec3(0.445f * sx, 0.06f, 0), vec3(0.015f, 0.035f, 0.14f), 0.005f, M.light);
}
void woodCrate(Kit& K) {
  const Mat M(K);
  const int side = tilePaint(K, "sk_wood_crate", FULL, voxRGBA(122, 86, 48));
  pbox(K, vec3(0, -0.06f, 0), X, Y, Z, vec3(0.44f, 0.44f, 0.44f), side, side);
}
void containerOf(Kit& K, const char* tile, u32 fb) {
  const Mat M(K);
  const int side = tilePaint(K, tile, FULL, fb);
  pbox(K, vec3(0, -0.02f, 0), X, Y, Z, vec3(0.46f, 0.48f, 0.46f), side, side);
  for (float sx : {-1.f, 1.f}) for (float sz : {-1.f, 1.f}) upright(K, vec3(0.455f * sx, -0.02f, 0.455f * sz), vec3(0.03f, 0.485f, 0.03f), 0.f, M.dark);
}
void containerTeal(Kit& K) { containerOf(K, "sk_container_teal", voxRGBA(46, 124, 134)); }
void containerRed(Kit& K) { containerOf(K, "sk_container_red", voxRGBA(168, 64, 46)); }
void containerOchre(Kit& K) { containerOf(K, "sk_container_ochre", voxRGBA(199, 154, 46)); }

// a berth's half (head toward -z): posts at its outer end, side boards, the deck, the mattress at a bed's height
constexpr float DECK = 0.0625f - 0.11f;
void berth(Kit& K, const Mat& M, bool head, bool upper) {
  const float end = head ? -1.f : 1.f;
  for (float sx : {-1.f, 1.f}) upright(K, vec3(0.42f * sx, 0, 0.425f * end), vec3(0.075f, 0.5f, 0.075f), 0.015f, M.wood);   // thick posts, full height
  for (float sx : {-1.f, 1.f}) upright(K, vec3(0.43f * sx, DECK + 0.02f, -0.0f), vec3(0.04f, 0.07f, 0.5f), 0.01f, M.wood);    // side boards
  upright(K, vec3(0, DECK - 0.03f, 0), vec3(0.4f, 0.025f, 0.5f), 0.f, M.wood);                                                // the deck
  upright(K, vec3(0, DECK + 0.06f, 0), vec3(0.37f, 0.05f, 0.5f), 0.02f, M.cloth);                                             // the mattress
  if (head) {
    upright(K, vec3(0, DECK + 0.14f, -0.3f), vec3(0.24f, 0.04f, 0.1f), 0.03f, M.cloth);                                       // the pillow
    upright(K, vec3(0, DECK + 0.16f, -0.465f), vec3(0.4f, 0.17f, 0.03f), 0.01f, M.wood);                                       // the headboard
    upright(K, vec3(0.22f, upper ? 0.34f : 0.4f, -0.44f), vec3(0.06f, 0.035f, 0.03f), 0.01f, M.dark);                         // a reading lamp
    upright(K, vec3(0.22f, (upper ? 0.34f : 0.4f) - 0.034f, -0.43f), vec3(0.045f, 0.008f, 0.02f), 0.f, M.amber);
  } else upright(K, vec3(0, DECK + 0.112f, 0.15f), vec3(0.38f, 0.008f, 0.33f), 0.f, M.blanket);                          // the blanket over the foot
  if (upper) for (float sx : {-1.f, 1.f}) upright(K, vec3(0.43f * sx, DECK + 0.24f, head ? -0.1f : 0.1f), vec3(0.06f, 0.06f, 0.4f), 0.012f, M.wood);   // a guard rail
}
void ladder(Kit& K, const Mat& M, float y0, float y1) {
  for (float sx : {-0.16f, 0.16f}) upright(K, vec3(sx, (y0 + y1) * 0.5f, 0.465f), vec3(0.03f, (y1 - y0) * 0.5f, 0.03f), 0.008f, M.wood);
  for (float y = y0 + 0.16f; y < y1 - 0.05f; y += 0.28f) K.shaft(vec3(-0.16f, y, 0.465f), vec3(0.16f, y, 0.465f), 0.03f, 0.03f, M.wood, 6);
}
void bunkFoot(Kit& K) { const Mat M(K); berth(K, M, false, false); ladder(K, M, -0.5f, 0.5f); }
void bunkHead(Kit& K) { const Mat M(K); berth(K, M, true, false); }
void bunkTopFoot(Kit& K) { const Mat M(K); berth(K, M, false, true); ladder(K, M, -0.5f, DECK + 0.11f); }
void bunkTopHead(Kit& K) { const Mat M(K); berth(K, M, true, true); }

void locker(Kit& K) {
  const Mat M(K);
  const int doors = tilePaint(K, "sk_skin_upper_m", FULL, voxRGBA(58, 64, 72));
  pbox(K, vec3(0, 0, -0.06f), X, Y, Z, vec3(0.46f, 0.5f, 0.4f), M.dark, M.dark, doors);
  for (float s : {-1.f, 1.f}) {
    upright(K, vec3(0.06f * s, -0.02f, 0.355f), vec3(0.014f, 0.08f, 0.012f), 0.004f, M.light);
    upright(K, vec3(0.24f * s, -0.32f, 0.345f), vec3(0.06f, 0.035f, 0.004f), 0.f, M.ochre);
  }
  upright(K, vec3(0, 0.47f, 0.35f), vec3(0.05f, 0.015f, 0.01f), 0.f, M.amber);
}
void lantern(Kit& K) {   // on a wall at -z: a back plate, a bracket out, the lantern hung from it
  const Mat M(K);
  upright(K, vec3(0, 0.2f, -0.47f), vec3(0.09f, 0.14f, 0.03f), 0.012f, M.dark);
  K.shaft(vec3(0, 0.3f, -0.45f), vec3(0, 0.3f, -0.18f), 0.025f, 0.022f, M.dark, 5);
  K.shaft(vec3(0, 0.3f, -0.18f), vec3(0, 0.22f, -0.18f), 0.012f, 0.012f, M.light, 4);
  K.shaft(vec3(0, 0.2f, -0.18f), vec3(0, 0.23f, -0.18f), 0.09f, 0.07f, M.ochre, 6);         // its cap
  K.shaft(vec3(0, -0.02f, -0.18f), vec3(0, 0.2f, -0.18f), 0.065f, 0.065f, M.amber, 6);      // the warm light inside
  for (int i = 0; i < 4; i++) {                                                               // the cage's bars
    const float a = i * 1.5708f + 0.785f;
    upright(K, vec3(std::cos(a) * 0.085f, 0.09f, -0.18f + std::sin(a) * 0.085f), vec3(0.01f, 0.12f, 0.01f), 0.f, M.dark);
  }
  K.shaft(vec3(0, -0.05f, -0.18f), vec3(0, -0.02f, -0.18f), 0.07f, 0.09f, M.ochre, 6);      // its base
}
void toolRack(Kit& K) {   // on a wall at -z
  const Mat M(K);
  upright(K, vec3(0, 0.05f, -0.47f), vec3(0.45f, 0.3f, 0.025f), 0.01f, M.dark);
  for (float x : {-0.4f, 0.4f}) upright(K, vec3(x, 0.05f, -0.44f), vec3(0.03f, 0.3f, 0.02f), 0.f, M.light);
  const int handles[5] = {M.redc, M.ochre, M.teal, M.redc, M.ochre};
  for (int i = 0; i < 5; i++) {   // tools on pegs: a handle, a steel head
    const float x = -0.3f + i * 0.15f, len = 0.18f + 0.05f * (i % 3);
    K.shaft(vec3(x, 0.25f, -0.43f), vec3(x, 0.25f - len, -0.43f), 0.022f, 0.02f, handles[i], 5);
    upright(K, vec3(x, 0.25f - len - 0.04f, -0.43f), vec3(i % 2 ? 0.05f : 0.025f, 0.035f, 0.02f), 0.006f, M.light);
  }
}

} // namespace

void captainSeat(Kit& K) { seat(K, true); }
void crewSeat(Kit& K) { seat(K, false); }
void helmConsole(Kit& K) { helm(K); }
void cargoCrate(Kit& K) { crate(K); }
void woodCrateP(Kit& K) { woodCrate(K); }
void containerTealP(Kit& K) { containerTeal(K); }
void containerRedP(Kit& K) { containerRed(K); }
void containerOchreP(Kit& K) { containerOchre(K); }
void bunkFootP(Kit& K) { bunkFoot(K); }
void bunkHeadP(Kit& K) { bunkHead(K); }
void bunkTopFootP(Kit& K) { bunkTopFoot(K); }
void bunkTopHeadP(Kit& K) { bunkTopHead(K); }
void kitLocker(Kit& K) { locker(K); }
void wallLantern(Kit& K) { lantern(K); }
void toolRackP(Kit& K) { toolRack(K); }
const std::vector<dq::PropScreen>& helmScreens() {
  static const std::vector<dq::PropScreen> S = [] {
    std::vector<dq::PropScreen> v;
    for (const Mon& m : MONS) { vec3 F, R, U; monFrame(m, F, R, U); v.push_back({m.c + F * 0.036f, R * m.half.x, U * m.half.y, m.kind}); }
    return v;
  }();
  return S;
}

} // namespace dq::prop
