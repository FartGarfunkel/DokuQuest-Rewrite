// assets/prop_computers.cpp — the ship's computers, screens, lights and the clutter of a lived-in ship among the low-poly
// props (assets/prop_parts.h), painted from the ship's pictures in the game's own hand (tools/port/ship_skin_paint.py);
// only lights are a colour, and glass. Model space as every prop: one block across, the floor at y = -0.5, the back
// toward -z; you stand at +z to use one.
//   ship_computer        the ship's computer: a steel cabinet under an overhanging lid, two tape reels behind glass, a
//                        row of blinking lamps, a vent and a keypad, a green run lamp (sim/shipcomp.h runs its program)
//   crt_monitor          its monitor: a tube set in an olive casing on a low desk, its keyboard in front of it; the
//                        computer's picture is drawn on its screen (render/monitor_layer.cpp: propScreens kind 5)
//   keyboard_stand       a keyboard on a tray on a post, by a seat (typing to the nearest computer)
//   status_kiosk         a standing terminal: a column, a keypad shelf and a raked head whose screen shows the ship's
//                        status (render/ship_screens_layer.cpp: kind 1)
//   wall_terminal        a counter against a wall, a keyboard on it, a screen housing on the wall over it that scrolls
//                        the ship's log (kind 4)
//   emergency_beacon     a red dome in a cage on a wall plate (lit while the ship runs on emergency power); _off dark
//   hanging_lantern      a caged lantern hung on a chain from the timber overhead, its warm core
//   mugs, datapad, toolbox, cable_coil   the clutter on a ship's crates and counters (each rests on what's under it:
//                        render/prop_layer.cpp)
//   fabricator, breaker, fuel_tank, life_support, nav_table, drive_base/_coil/_cap, mended_panel   the ship's machines,
//                        no cubes: each its machine's look; those that can stand in a wall fill their cell (solid to the
//                        rooms' skin); the fabricator's holo shows what it's doing (kind 8)
//   holo_scan, holo_ship the big holo displays over the consoles: the world below (kind 6), the ship's systems (kind 7)
//   burnt_panel          a repair's burnt-out panel (sim/ship.cpp): the whole cell a scorched housing, its front toward the
//                        room (set in a wall it is the wall's panel; on the deck a gutted cabinet), the hatch hanging open,
//                        cables spilling out, embers glowing in the soot
#include "assets/prop_parts.h"
#include "assets/prop_lowpoly.h"
#include "assets/tileset.h"
#include <vector>

namespace dq::prop {

using namespace lpi;

namespace {

// a patch of a picture sized to the face it goes on (x0, y0, w, h in blocks of the picture: 32 texels a block), so it
// keeps the game's texel density instead of stretching the whole picture over a small face
int patch(Kit& K, const char* tile, float x0, float y0, float w, float h, u32 fb, float k = 1.f) {
  return tilePaint(K, tile, vec4(x0 * 16, y0 * 16, std::min(16.f, (x0 + w) * 16), std::min(16.f, (y0 + h) * 16)), fb, k);
}
// a flat screen rectangle (c its middle, r and u its half sides) a hair proud along n
void screenQuad(Kit& K, vec3 c, vec3 r, vec3 u, vec3 n, int paint) { K.quad(c - r - u, c + r - u, c + r + u, c - r + u, paint, n); }

struct Lights { int amber, green, red, azure, white, dimGreen; };
Lights lights(Kit& K) {
  return {K.paint(glowP(voxRGBA(255, 180, 92))), K.paint(glowP(voxRGBA(107, 255, 138))), K.paint(glowP(voxRGBA(255, 70, 56))),
          K.paint(glowP(voxRGBA(143, 214, 255))), K.paint(glowP(voxRGBA(236, 240, 244))), K.paint(glowP(voxRGBA(10, 40, 18)))};
}

void shipComputer(Kit& K) {   // a standing cabinet (the owner, 2026-12-02: at working height): its keypad at a hand's height,
  // its tape window over it at the eyes'
  const Mat M(K); const Lights L = lights(K);
  const int plates = tilePaint(K, "sk_skin_upper_m", FULL, voxRGBA(70, 78, 88)), vent = patch(K, "sk_skin_lower_m", 0.15f, 0.55f, 0.7f, 0.35f, voxRGBA(58, 64, 72));
  upright(K, vec3(0, -0.47f, -0.04f), vec3(0.44f, 0.03f, 0.36f), 0.01f, M.dark);                         // the plinth
  pbox(K, vec3(0, 0.24f, -0.06f), X, Y, Z, vec3(0.43f, 0.68f, 0.32f), M.dark, M.light, plates);           // the cabinet (front at z 0.26, top 0.92)
  upright(K, vec3(0, 0.945f, -0.05f), vec3(0.46f, 0.025f, 0.35f), 0.012f, M.light);                       // the lid, overhanging (1.47 blocks up)
  // the tape window: a dark recess, two reels turning behind glass
  const float fz = 0.26f, wy = 0.775f;
  upright(K, vec3(0, wy, fz + 0.005f), vec3(0.35f, 0.15f, 0.01f), 0.006f, M.twill);
  for (float x : {-0.17f, 0.17f}) {
    K.shaft(vec3(x, wy, fz + 0.01f), vec3(x, wy, fz + 0.03f), 0.115f, 0.115f, M.light, 8);
    K.shaft(vec3(x, wy, fz + 0.03f), vec3(x, wy, fz + 0.04f), 0.045f, 0.045f, M.dark, 6);
    for (int s = 0; s < 3; s++) { const float a = s * 2.094f + 0.3f; pbox(K, vec3(x + std::cos(a) * 0.07f, wy + std::sin(a) * 0.07f, fz + 0.035f), X, Y, Z, vec3(0.012f, 0.012f, 0.006f), M.dark, M.dark); }
  }
  const int glass = K.paint(glassP(voxRGBA(120, 160, 170)));
  screenQuad(K, vec3(0, wy, fz + 0.05f), vec3(0.34f, 0, 0), vec3(0, 0.14f, 0), Z, glass);
  // a row of lamps under the window, the keypad on its shelf at a hand's height, a vent low down, the run lamp on the lid's lip
  const int row[8] = {L.amber, L.green, L.green, L.red, L.amber, L.azure, L.green, L.amber};
  for (int i = 0; i < 8; i++) pbox(K, vec3(-0.3f + i * 0.0857f, 0.47f, fz + 0.012f), X, Y, Z, vec3(0.018f, 0.014f, 0.01f), row[i], row[i]);
  pbox(K, vec3(-0.18f, -0.22f, fz + 0.005f), X, Y, Z, vec3(0.2f, 0.12f, 0.012f), M.dark, M.dark, vent);
  const float t = 0.35f;   // (the shelf raked toward you)
  const vec3 SV = glm::normalize(vec3(0, std::cos(t), std::sin(t))), SW = glm::cross(X, SV);
  const vec3 shelf(0.12f, 0.625f, fz + 0.09f);   // (its keys at about 1.15 blocks)
  K.box(shelf, X, SW, SV, vec3(0.26f, 0.09f, 0.02f), 0.008f, M.light);
  const int keys = patch(K, "sk_keys", 0.f, 0.f, 0.4f, 0.3f, voxRGBA(60, 64, 70));
  screenQuad(K, shelf + SV * 0.021f, X * 0.22f, SW * 0.075f, SV, keys);
  upright(K, vec3(0.36f, 0.9f, 0.31f), vec3(0.025f, 0.012f, 0.012f), 0.f, L.green);
  for (float x : {-0.43f, 0.43f}) upright(K, vec3(x, 0.24f, 0.255f), vec3(0.02f, 0.67f, 0.02f), 0.006f, M.light);   // its front's corner posts
}

// the tube's screen: in its casing's front, a rectangle the monitor's picture is drawn on (assets/prop_lowpoly.h). A standing
// desk (the owner, 2026-12-02: computers at working height): its top at WORK_Y (1.17 blocks, a metre at 7/6), the set on a
// riser so the tube's middle is near a standing player's eyes
constexpr float WORK_Y = 0.67f;   // (model space: the floor at -0.5)
constexpr float CRT_Y = WORK_Y + 0.35f, CRT_FZ = 0.115f;
const vec2 CRT_HALF(0.205f, 0.157f);   // (the picture's 136 x 104 dots)
void crtMonitor(Kit& K) {
  const Mat M(K); const Lights L = lights(K);
  const int casing = tilePaint(K, "sk_crt_casing", FULL, voxRGBA(110, 122, 72)), casingSide = patch(K, "sk_crt_casing", 0.1f, 0.1f, 0.6f, 0.5f, voxRGBA(110, 122, 72));
  const int front = tilePaint(K, "sk_skin_lower_m", FULL, voxRGBA(58, 64, 72));
  pbox(K, vec3(0, (WORK_Y - 0.015f - 0.5f) * 0.5f, -0.04f), X, Y, Z, vec3(0.45f, (WORK_Y - 0.015f + 0.5f) * 0.5f, 0.4f), M.dark, M.light, front);   // the desk
  upright(K, vec3(0, WORK_Y - 0.015f, -0.02f), vec3(0.47f, 0.015f, 0.43f), 0.008f, M.light);               // its top's lip
  // the set: a riser, a swivel foot, the casing, the tube's back tapering away
  upright(K, vec3(0, WORK_Y + 0.045f, -0.08f), vec3(0.17f, 0.045f, 0.15f), 0.01f, M.dark);
  K.shaft(vec3(0, WORK_Y + 0.09f, -0.08f), vec3(0, WORK_Y + 0.13f, -0.08f), 0.15f, 0.12f, M.dark, 8);
  pbox(K, vec3(0, CRT_Y, -0.06f), X, Y, Z, vec3(0.27f, 0.21f, 0.175f), casingSide, casingSide, casing);
  pbox(K, vec3(0, CRT_Y + 0.01f, -0.32f), X, Y, Z, vec3(0.2f, 0.15f, 0.09f), casingSide, casingSide, casingSide);
  for (int i = 0; i < 4; i++) upright(K, vec3(-0.12f + i * 0.08f, CRT_Y + 0.215f, -0.15f), vec3(0.025f, 0.006f, 0.06f), 0.f, M.twill);   // vent slots on top
  // the bezel round the tube, the tube's dark glass (the picture goes over it), a power lamp and a drive slot
  upright(K, vec3(0, CRT_Y, CRT_FZ - 0.006f), vec3(CRT_HALF.x + 0.03f, CRT_HALF.y + 0.03f, 0.008f), 0.008f, M.dark);
  screenQuad(K, vec3(0, CRT_Y, CRT_FZ + 0.004f), vec3(CRT_HALF.x, 0, 0), vec3(0, CRT_HALF.y, 0), Z, L.dimGreen);
  upright(K, vec3(0.22f, CRT_Y - 0.185f, CRT_FZ + 0.004f), vec3(0.012f, 0.008f, 0.006f), 0.f, L.green);
  upright(K, vec3(-0.12f, CRT_Y - 0.185f, CRT_FZ + 0.002f), vec3(0.09f, 0.008f, 0.006f), 0.f, M.twill);
  // the keyboard on the desk in front of it, raked a little toward you
  const int keys = patch(K, "sk_keys", 0.f, 0.f, 1.f, 0.4f, voxRGBA(60, 64, 70));
  const float t = 0.12f;
  const vec3 V = glm::normalize(vec3(0, std::cos(t), std::sin(t))), W = glm::cross(X, V);
  K.box(vec3(0, WORK_Y + 0.02f, 0.26f), X, W, V, vec3(0.27f, 0.1f, 0.02f), 0.01f, M.dark);
  screenQuad(K, vec3(0, WORK_Y + 0.02f, 0.26f) + V * 0.0215f, X * 0.25f, W * 0.085f, V, keys);
}

void keyboardStand(Kit& K) {
  const Mat M(K); const Lights L = lights(K);
  K.shaft(vec3(0, -0.5f, 0), vec3(0, -0.475f, 0), 0.2f, 0.2f, M.dark, 8);                                 // the foot
  K.shaft(vec3(0, -0.475f, 0), vec3(0, 0.12f, 0), 0.045f, 0.04f, M.light, 6);                              // the post
  upright(K, vec3(0, 0.13f, 0), vec3(0.08f, 0.03f, 0.06f), 0.01f, M.dark);                                  // its head
  const float t = 0.3f;
  const vec3 V = glm::normalize(vec3(0, std::cos(t), std::sin(t))), W = glm::cross(X, V);
  const vec3 c(0, 0.18f, 0.03f);
  K.box(c, X, W, V, vec3(0.32f, 0.16f, 0.025f), 0.012f, M.dark);                                         // the tray
  const int keys = patch(K, "sk_keys", 0.f, 0.f, 1.f, 0.55f, voxRGBA(60, 64, 70));
  screenQuad(K, c + V * 0.027f + X * -0.04f, X * 0.24f, W * 0.12f, V, keys);
  K.ball(c + V * 0.045f + X * 0.25f, vec3(0.035f), M.light, 3, 6);                                          // a trackball
  upright(K, c + V * 0.03f + X * 0.25f + W * 0.1f, vec3(0.012f, 0.006f, 0.012f), 0.f, L.amber);
  K.shaft(c - W * 0.15f - V * 0.02f, vec3(0.03f, -0.3f, -0.05f), 0.012f, 0.012f, M.twill, 5);             // its lead down the post
}

// the kiosk's head, raked back; its screen on its front at a standing player's eyes, its keypad shelf at a hand's height
constexpr float KIOSK_LEAN = 0.35f;
const vec3 KIOSK_HEAD(0, 1.16f, -0.04f), KIOSK_HALF(0.29f, 0.24f, 0.11f);
const vec2 KIOSK_SCR(0.235f, 0.147f);   // (the status picture's 64 x 40)
void kioskFrame(vec3& V, vec3& W) { V = glm::normalize(vec3(0, std::cos(KIOSK_LEAN), -std::sin(KIOSK_LEAN))); W = glm::cross(X, V); }
void statusKiosk(Kit& K) {
  const Mat M(K); const Lights L = lights(K);
  const int front = tilePaint(K, "sk_skin_lower_m", FULL, voxRGBA(58, 64, 72));
  upright(K, vec3(0, -0.475f, -0.02f), vec3(0.32f, 0.025f, 0.27f), 0.01f, M.dark);                      // the foot plate
  pbox(K, vec3(0, 0.21f, -0.06f), X, Y, Z, vec3(0.25f, 0.68f, 0.19f), M.dark, M.light, front);          // the column (front at 0.13)
  for (float x : {-0.25f, 0.25f}) upright(K, vec3(x, 0.21f, 0.125f), vec3(0.025f, 0.68f, 0.02f), 0.006f, M.light);
  vec3 V, W; kioskFrame(V, W);
  K.box(KIOSK_HEAD, X, W, V, vec3(KIOSK_HALF.x, KIOSK_HALF.z, KIOSK_HALF.y), 0.02f, M.dark);              // the head
  K.box(KIOSK_HEAD + V * (KIOSK_HALF.y + 0.02f) + W * 0.04f, X, W, V, vec3(KIOSK_HALF.x + 0.02f, 0.07f, 0.02f), 0.01f, M.light);   // its hood
  const vec3 sc = KIOSK_HEAD + W * (KIOSK_HALF.z + 0.004f);
  screenQuad(K, sc, X * KIOSK_SCR.x, V * KIOSK_SCR.y, W, M.screen);
  // the keypad shelf under the head, a card slot, a lamp on the hood
  const float t = 0.5f;
  const vec3 SV = glm::normalize(vec3(0, std::cos(t), std::sin(t))), SW = glm::cross(X, SV);
  const vec3 shelf(0, 0.66f, 0.18f);
  K.box(shelf, X, SW, SV, vec3(0.24f, 0.09f, 0.025f), 0.01f, M.light);
  const int keys = patch(K, "sk_keys", 0.f, 0.f, 0.5f, 0.35f, voxRGBA(60, 64, 70));
  screenQuad(K, shelf + SV * 0.027f - X * 0.06f, X * 0.14f, SW * 0.07f, SV, keys);
  upright(K, shelf + SV * 0.03f + X * 0.16f, vec3(0.04f, 0.006f, 0.012f), 0.f, M.twill);
  upright(K, shelf + SV * 0.03f + X * 0.16f + SW * 0.04f, vec3(0.012f, 0.006f, 0.008f), 0.f, L.green);
  upright(K, KIOSK_HEAD + V * (KIOSK_HALF.y + 0.1f) + W * 0.06f, vec3(0.03f, 0.015f, 0.02f), 0.f, L.amber);
}

// the terminal's screen housing on the wall over its counter: the counter at a hand's height, the screen at the eyes
const vec3 TERM_HOUSE(0, 1.17f, -0.35f), TERM_HALF(0.34f, 0.28f, 0.12f);
const vec2 TERM_SCR(0.26f, 0.163f);   // (the log's 64 x 40)
void wallTerminal(Kit& K) {
  const Mat M(K); const Lights L = lights(K);
  const int front = tilePaint(K, "sk_skin_lower_m", FULL, voxRGBA(58, 64, 72)), plates = tilePaint(K, "sk_skin_upper_m", FULL, voxRGBA(70, 78, 88));
  pbox(K, vec3(0, (WORK_Y - 0.02f - 0.5f) * 0.5f, -0.2f), X, Y, Z, vec3(0.4f, (WORK_Y - 0.02f + 0.5f) * 0.5f, 0.28f), M.dark, M.dark, front);   // the counter's cabinet (front 0.08)
  upright(K, vec3(0, WORK_Y - 0.02f, -0.15f), vec3(0.43f, 0.02f, 0.34f), 0.008f, M.light);                // its top (to 0.19)
  const float t = 0.14f;
  const vec3 V = glm::normalize(vec3(0, std::cos(t), std::sin(t))), W = glm::cross(X, V);
  K.box(vec3(0, WORK_Y + 0.015f, 0.05f), X, W, V, vec3(0.25f, 0.09f, 0.018f), 0.008f, M.dark);           // the keyboard
  const int keys = patch(K, "sk_keys", 0.f, 0.f, 1.f, 0.4f, voxRGBA(60, 64, 70));
  screenQuad(K, vec3(0, WORK_Y + 0.015f, 0.05f) + V * 0.0195f, X * 0.23f, W * 0.075f, V, keys);
  pbox(K, TERM_HOUSE, X, Y, Z, TERM_HALF, M.dark, M.light, plates);                                      // the housing on the wall
  upright(K, TERM_HOUSE + vec3(0, TERM_HALF.y + 0.02f, 0.03f), vec3(TERM_HALF.x + 0.02f, 0.02f, TERM_HALF.z + 0.04f), 0.008f, M.light);   // its hood
  const vec3 sc = TERM_HOUSE + vec3(0, 0.03f, TERM_HALF.z + 0.004f);
  upright(K, sc - vec3(0, 0, 0.006f), vec3(TERM_SCR.x + 0.025f, TERM_SCR.y + 0.025f, 0.006f), 0.006f, M.twill);   // the bezel
  screenQuad(K, sc + vec3(0, 0, 0.002f), X * TERM_SCR.x, Y * TERM_SCR.y, Z, M.screen);
  for (int i = 0; i < 4; i++) upright(K, TERM_HOUSE + vec3(-0.25f + i * 0.04f, -0.22f, TERM_HALF.z + 0.006f), vec3(0.012f, 0.01f, 0.006f), 0.f, i == 2 ? L.amber : L.green);
  for (float x : {-0.3f, 0.3f}) K.shaft(TERM_HOUSE + vec3(x, -TERM_HALF.y, 0), vec3(x, WORK_Y, -0.4f), 0.018f, 0.018f, M.twill, 5);   // its leads into the counter
}

void beacon(Kit& K, bool lit) {   // on a wall at -z, its dome at about two thirds of its cell
  const Mat M(K);
  const int hazard = patch(K, "sk_skin_hazard", 0.f, 0.f, 0.3f, 0.1f, voxRGBA(242, 194, 0));
  const int dome = lit ? K.paint(glowP(voxRGBA(255, 70, 56))) : K.paint(glassP(voxRGBA(110, 28, 24)));
  const float y = 0.12f;
  upright(K, vec3(0, y - 0.02f, -0.46f), vec3(0.13f, 0.18f, 0.04f), 0.012f, M.dark);                       // the wall plate
  K.shaft(vec3(0, y, -0.42f), vec3(0, y, -0.36f), 0.1f, 0.1f, M.light, 8);                                 // the mount
  K.ball(vec3(0, y, -0.34f), vec3(0.085f, 0.085f, 0.075f), dome, 3, 8, vec3(0, 0, 1));                     // the dome
  K.shaft(vec3(0, y, -0.36f), vec3(0, y, -0.33f), 0.095f, 0.095f, M.dark, 8, false, false);                // its cage's band
  for (int i = 0; i < 2; i++) {   // the cage's bars over it
    const vec3 a = i ? X : Y;
    K.box(vec3(0, y, -0.27f), a, glm::cross(Z, a), Z, vec3(0.095f, 0.008f, 0.008f), 0.f, M.dark);
  }
  upright(K, vec3(0, y - 0.155f, -0.415f), vec3(0.1f, 0.025f, 0.008f), 0.f, hazard);                      // a hazard plate under it
}

// the ramp's button (sim/ship.cpp: lets the airlock's ramp down landed, takes it up again): on a wall at -z, at a hand's
// height; a plate in a hazard frame, a big amber push button in its collar, a lit arrow under it pointing down the ramp
void rampButton(Kit& K) {
  const Mat M(K); const Lights L = lights(K);
  const int hazard = patch(K, "sk_skin_hazard", 0.f, 0.f, 0.4f, 0.5f, voxRGBA(242, 194, 0));
  const float y = 0.05f;
  upright(K, vec3(0, y, -0.465f), vec3(0.17f, 0.23f, 0.035f), 0.012f, M.dark);                             // the wall plate
  upright(K, vec3(0, y, -0.425f), vec3(0.14f, 0.2f, 0.006f), 0.f, hazard);                                 // its hazard frame
  upright(K, vec3(0, y, -0.417f), vec3(0.11f, 0.17f, 0.006f), 0.004f, M.light);                            // the face
  K.shaft(vec3(0, y + 0.06f, -0.415f), vec3(0, y + 0.06f, -0.385f), 0.075f, 0.075f, M.dark, 12);          // the button's collar
  K.shaft(vec3(0, y + 0.06f, -0.39f), vec3(0, y + 0.06f, -0.345f), 0.058f, 0.054f, L.amber, 12);          // the button, lit
  for (float s : {-1.f, 1.f}) {   // the arrow under it, pointing down
    const vec3 a = glm::normalize(vec3(1.f, s, 0.f));
    K.box(vec3(0.028f * s, y - 0.1f, -0.408f), a, glm::cross(Z, a), Z, vec3(0.04f, 0.009f, 0.006f), 0.f, L.green);
  }
  upright(K, vec3(0, y - 0.155f, -0.41f), vec3(0.06f, 0.008f, 0.005f), 0.f, L.green);                      // (its stroke)
}

void hangingLantern(Kit& K) {   // from the ceiling over its cell (its top at the cell's top)
  const Mat M(K); const Lights L = lights(K);
  const int core = K.paint(glowP(voxRGBA(255, 184, 88))), iron = tilePaint(K, "sk_skin_dark", vec4(0, 0, 4, 4), voxRGBA(43, 48, 54));
  upright(K, vec3(0, 0.485f, 0), vec3(0.08f, 0.015f, 0.08f), 0.006f, M.dark);                               // the ceiling plate
  for (int i = 0; i < 5; i++) {   // the chain: links turned each to the next
    const float yy = 0.44f - i * 0.065f;
    const vec3 a = (i & 1) ? X : Z;
    K.box(vec3(0, yy, 0), a, glm::cross(Y, a), Y, vec3(0.022f, 0.007f, 0.03f), 0.f, iron);
  }
  K.shaft(vec3(0, 0.1f, 0), vec3(0, 0.15f, 0), 0.115f, 0.05f, M.dark, 6);                                   // the cap
  K.shaft(vec3(0, 0.15f, 0), vec3(0, 0.17f, 0), 0.03f, 0.03f, iron, 6);
  K.shaft(vec3(0, -0.16f, 0), vec3(0, 0.1f, 0), 0.085f, 0.085f, core, 6);                                   // the warm core
  for (int i = 0; i < 6; i++) {                                                                               // the cage's bars
    const float a = i * 1.0472f;
    upright(K, vec3(std::cos(a) * 0.095f, -0.03f, std::sin(a) * 0.095f), vec3(0.01f, 0.13f, 0.01f), 0.f, M.dark);
  }
  K.shaft(vec3(0, -0.2f, 0), vec3(0, -0.16f, 0), 0.085f, 0.11f, M.dark, 6);                                // the base
  upright(K, vec3(0, -0.215f, 0), vec3(0.03f, 0.015f, 0.03f), 0.f, L.amber);
}

// ---- the clutter: small things set on crates and counters (each foot on its cell's floor; drawn resting on what's under it)
void mug(Kit& K, vec3 at, int body, int coffee, int rim) {
  K.shaft(at, at + vec3(0, 0.1f, 0), 0.045f, 0.05f, body, 8);
  K.shaft(at + vec3(0, 0.1f, 0), at + vec3(0, 0.106f, 0), 0.05f, 0.05f, rim, 8, false, true);
  K.shaft(at + vec3(0, 0.09f, 0), at + vec3(0, 0.095f, 0), 0.042f, 0.042f, coffee, 8, false, true);
  upright(K, at + vec3(0.06f, 0.05f, 0), vec3(0.012f, 0.032f, 0.008f), 0.004f, body);   // its handle
}
void mugs(Kit& K) {
  const Mat M(K);
  const int enamel = patch(K, "sk_container_teal", 0.1f, 0.1f, 0.3f, 0.3f, voxRGBA(46, 124, 134)), red = patch(K, "sk_container_red", 0.1f, 0.1f, 0.3f, 0.3f, voxRGBA(168, 64, 46));
  const int coffee = tilePaint(K, "sk_leather", vec4(0, 0, 3, 3), voxRGBA(60, 40, 28), 0.55f), rim = patch(K, "sk_skin_light", 0.2f, 0.2f, 0.2f, 0.2f, voxRGBA(150, 157, 164));
  upright(K, vec3(-0.02f, -0.493f, 0.02f), vec3(0.2f, 0.007f, 0.14f), 0.003f, tilePaint(K, "sk_ship_wood", vec4(0, 0, 6, 5), voxRGBA(122, 86, 48)));   // a tray
  mug(K, vec3(-0.1f, -0.486f, 0.0f), enamel, coffee, rim);
  mug(K, vec3(0.08f, -0.486f, 0.06f), red, coffee, rim);
}
void datapad(Kit& K) {
  const Mat M(K); const Lights L = lights(K);
  const int screen = K.paint(glowP(voxRGBA(70, 150, 230)));
  yawed(K, vec3(0.02f, -0.49f, 0.02f), 0.35f, vec3(0.13f, 0.01f, 0.09f), 0.006f, M.dark);
  const float c = std::cos(0.35f), s = std::sin(0.35f);
  const vec3 U(c, 0, -s), W(s, 0, c);
  screenQuad(K, vec3(0.02f, -0.478f, 0.02f), U * 0.11f, W * 0.07f, Y, screen);
  for (int l = 0; l < 3; l++) K.box(vec3(0.02f, -0.476f, 0.02f) + U * (-0.03f + l * 0.01f) + W * (0.035f - l * 0.03f), U, Y, W, vec3(0.06f - l * 0.012f, 0.002f, 0.004f), 0.f, l == 1 ? L.white : L.azure);
  K.shaft(vec3(-0.18f, -0.492f, 0.12f), vec3(-0.02f, -0.492f, 0.17f), 0.008f, 0.008f, M.light, 5);        // a stylus
}
void toolbox(Kit& K) {
  const Mat M(K);
  const int box = patch(K, "sk_container_red", 0.f, 0.f, 0.45f, 0.25f, voxRGBA(168, 64, 46));
  pbox(K, vec3(-0.06f, -0.41f, -0.04f), X, Y, Z, vec3(0.2f, 0.09f, 0.11f), box, box);
  upright(K, vec3(-0.06f, -0.315f, -0.04f), vec3(0.205f, 0.008f, 0.115f), 0.004f, M.dark);                 // its lid's seam
  K.shaft(vec3(-0.17f, -0.3f, -0.04f), vec3(0.05f, -0.3f, -0.04f), 0.014f, 0.014f, M.dark, 5);             // the handle
  for (float x : {-0.17f, 0.05f}) upright(K, vec3(x, -0.31f, -0.04f), vec3(0.01f, 0.02f, 0.01f), 0.f, M.dark);
  // a spanner beside it, a screwdriver
  K.shaft(vec3(0.12f, -0.49f, 0.2f), vec3(0.32f, -0.49f, 0.08f), 0.014f, 0.014f, M.light, 5);
  upright(K, vec3(0.34f, -0.49f, 0.07f), vec3(0.035f, 0.01f, 0.03f), 0.004f, M.light);
  K.shaft(vec3(-0.25f, -0.488f, 0.2f), vec3(-0.12f, -0.488f, 0.24f), 0.018f, 0.018f, M.ochre, 6);
  K.shaft(vec3(-0.12f, -0.488f, 0.24f), vec3(-0.02f, -0.488f, 0.27f), 0.006f, 0.006f, M.light, 4);
}
void cableCoil(Kit& K) {
  const Mat M(K);
  const int rubber = tilePaint(K, "sk_skin_twill", vec4(0, 0, 4, 4), voxRGBA(30, 33, 37)), red = patch(K, "sk_container_red", 0.1f, 0.1f, 0.2f, 0.2f, voxRGBA(168, 64, 46));
  for (int ring = 0; ring < 3; ring++) {   // three turns lying one on another, each a ring of short pieces
    const float r = 0.17f - ring * 0.012f, y = -0.47f + ring * 0.035f; const int n = 10;
    for (int i = 0; i < n; i++) {
      const float a0 = i * 6.2832f / n + ring * 0.3f, a1 = (i + 1) * 6.2832f / n + ring * 0.3f;
      K.shaft(vec3(std::cos(a0) * r, y, std::sin(a0) * r), vec3(std::cos(a1) * r, y, std::sin(a1) * r), 0.024f, 0.024f, ring == 1 ? red : rubber, 5, false, false);
    }
  }
  K.shaft(vec3(0.17f, -0.4f, 0), vec3(0.34f, -0.47f, 0.2f), 0.022f, 0.022f, rubber, 5);                    // its loose end
  upright(K, vec3(0.35f, -0.47f, 0.21f), vec3(0.03f, 0.02f, 0.04f), 0.006f, M.ochre);                       // a plug
}

const vec2 BURNT_SCR(0.29f, -0.2f), BURNT_HALF(0.105f, 0.07f);   // (its readout: the middle and half its size on the front)
const float BURNT_FZ = 0.455f;
void burntPanel(Kit& K) {
  const Mat M(K); const Lights L = lights(K);
  const int front = tilePaint(K, "sk_skin_lower_m", FULL, voxRGBA(58, 64, 72), 0.62f), side = tilePaint(K, "sk_skin_upper_m", FULL, voxRGBA(70, 78, 88), 0.7f);
  const int soot = tilePaint(K, "sk_skin_dark", vec4(0, 0, 8, 8), voxRGBA(20, 22, 24), 0.35f), hole = tilePaint(K, "sk_skin_twill", vec4(0, 0, 8, 8), voxRGBA(20, 22, 24), 0.6f);
  pbox(K, vec3(0, 0, 0.245f), X, Y, Z, vec3(0.495f, 0.495f, 0.21f), side, side, front);                   // the housing, the cell's front half
  // (set in a wall it's brought out flush with the room's wall, gen/ship_designs.cpp: shallow, so it stays in the hull's thickness)
  const float fz = 0.455f;
  upright(K, vec3(-0.06f, 0.06f, fz + 0.005f), vec3(0.26f, 0.22f, 0.012f), 0.f, hole);                   // the open bay behind the hatch
  upright(K, vec3(0.06f, 0.36f, fz + 0.008f), vec3(0.3f, 0.09f, 0.006f), 0.f, soot);                     // soot licking up from it
  upright(K, vec3(0.2f, 0.42f, fz + 0.01f), vec3(0.16f, 0.05f, 0.006f), 0.f, soot);
  upright(K, vec3(0.05f, 0.5f, 0.27f), vec3(0.3f, 0.006f, 0.18f), 0.f, soot);                             // scorched across its top
  // the hatch hanging open on its left hinge, turned out into the room
  const float a = 1.1f;
  const vec3 hinge(-0.32f, 0.06f, fz + 0.01f), U(std::cos(a), 0, std::sin(a)), W(-std::sin(a), 0, std::cos(a));
  K.box(hinge + U * 0.23f, U, Y, W, vec3(0.23f, 0.21f, 0.012f), 0.006f, front);
  // cables spilling out of the bay and hanging down
  const int col[4] = {M.redc, M.teal, M.ochre, side};
  for (int i = 0; i < 4; i++) {
    const vec3 p0(-0.18f + i * 0.09f, 0.12f - (i % 2) * 0.05f, fz - 0.02f), p1 = p0 + vec3(0.03f * (i - 1.5f), -0.18f, 0.12f), p2 = p1 + vec3(0.02f, -0.22f + i * 0.03f, 0.03f);
    K.shaft(p0, p1, 0.018f, 0.018f, col[i], 5); K.shaft(p1, p2, 0.018f, 0.016f, col[i], 5);
  }
  // embers in the soot, a dead gauge
  upright(K, vec3(-0.12f, -0.08f, fz + 0.012f), vec3(0.03f, 0.012f, 0.006f), 0.f, L.amber);
  upright(K, vec3(0.04f, 0.02f, fz + 0.012f), vec3(0.018f, 0.018f, 0.006f), 0.f, L.red);
  upright(K, vec3(-0.02f, 0.2f, fz + 0.012f), vec3(0.012f, 0.012f, 0.006f), 0.f, L.amber);
  // its diagnostic readout, dark till you point at it (then live with the repair it wants: ui/screen_apps.h, kind 6)
  upright(K, vec3(BURNT_SCR.x, BURNT_SCR.y, fz + 0.01f), vec3(BURNT_HALF.x + 0.02f, BURNT_HALF.y + 0.02f, 0.008f), 0.004f, M.dark);
  upright(K, vec3(BURNT_SCR.x, BURNT_SCR.y, fz + 0.02f), vec3(BURNT_HALF.x, BURNT_HALF.y, 0.002f), 0.f, M.screen);
}


// ---- the ship's machines (no cubes aboard): the fabricator, the breaker, the fuel tank, life support, the nav table, the
// drive core's three courses, a mended panel; and the big holo displays over the consoles

// a full cell's housing: corner posts and rails round its edges (they line up with the next cell's: a row of them reads as
// one machine), its front recessed; the rest of the machine sits inside it
void housing(Kit& K, const Mat& M, int body, int front) {
  pbox(K, vec3(0, 0, -0.03f), X, Y, Z, vec3(0.495f, 0.495f, 0.465f), body, body, front);
  for (float sx : {-1.f, 1.f}) for (float sy : {-1.f, 1.f}) upright(K, vec3(0.465f * sx, 0.465f * sy, 0.44f), vec3(0.03f, 0.03f, 0.03f), 0.f, M.light);
  for (float sy : {-1.f, 1.f}) upright(K, vec3(0, 0.47f * sy, 0.45f), vec3(0.5f, 0.025f, 0.02f), 0.f, M.light);   // (rails top and foot, across the whole cell)
}

// the fabricator: a cabinet, its bed under a gantry with the print head and its azure nozzle, a part half made on the bed,
// and over the back of it a holo display of what it's doing (live: render/ship_screens_layer.cpp kind 8)
const vec3 FAB_HOLO(0, 0.74f, -0.2f); const vec2 FAB_HALF(0.36f, 0.225f); constexpr float FAB_LEAN = 0.3f;
void fabFrame(vec3& V, vec3& W) { V = glm::normalize(vec3(0, std::cos(FAB_LEAN), -std::sin(FAB_LEAN))); W = glm::cross(X, V); }
void fabricator(Kit& K) {
  const Mat M(K); const Lights L = lights(K);
  const int front = tilePaint(K, "sk_skin_lower_m", FULL, voxRGBA(58, 64, 72));
  pbox(K, vec3(0, -0.22f, -0.04f), X, Y, Z, vec3(0.46f, 0.28f, 0.42f), M.dark, M.light, front);           // the cabinet (top 0.06)
  upright(K, vec3(0, 0.075f, 0.02f), vec3(0.36f, 0.015f, 0.3f), 0.f, M.twill);                            // the bed
  for (float x : {-0.42f, 0.42f}) upright(K, vec3(x, 0.33f, -0.3f), vec3(0.03f, 0.27f, 0.04f), 0.01f, M.light);   // the gantry's posts
  upright(K, vec3(0, 0.58f, -0.3f), vec3(0.45f, 0.03f, 0.045f), 0.01f, M.light);                          // its beam
  K.shaft(vec3(0, 0.58f, -0.26f), vec3(0, 0.58f, 0.0f), 0.025f, 0.025f, M.dark, 6);                       // the arm out over the bed
  upright(K, vec3(0, 0.5f, 0.0f), vec3(0.05f, 0.07f, 0.05f), 0.01f, M.dark);                               // the print head
  K.shaft(vec3(0, 0.43f, 0.0f), vec3(0, 0.36f, 0.0f), 0.025f, 0.008f, L.azure, 6);                         // its nozzle, lit
  const int part = tilePaint(K, "sk_skin_light", vec4(0, 0, 6, 4), voxRGBA(150, 157, 164));
  upright(K, vec3(0.02f, 0.12f, 0.03f), vec3(0.14f, 0.035f, 0.09f), 0.01f, part);                         // a part half made
  upright(K, vec3(0.02f, 0.157f, 0.03f), vec3(0.1f, 0.004f, 0.06f), 0.f, L.azure);                        // (the layer being laid)
  for (int i = 0; i < 3; i++) upright(K, vec3(0.2f + i * 0.07f, -0.04f, 0.385f), vec3(0.018f, 0.014f, 0.008f), 0.f, i == 0 ? L.green : i == 1 ? L.amber : L.azure);
  // the holo display over its back: a projector bar, the glass, its outline lit
  vec3 V, W; fabFrame(V, W);
  upright(K, vec3(0, 0.08f, -0.38f), vec3(0.4f, 0.02f, 0.04f), 0.006f, M.dark);
  upright(K, vec3(0, 0.1f, -0.38f), vec3(0.34f, 0.004f, 0.015f), 0.f, L.azure);
  const int glass = K.paint(glassP(voxRGBA(70, 150, 230)));
  screenQuad(K, FAB_HOLO, X * FAB_HALF.x, V * FAB_HALF.y, W, glass); screenQuad(K, FAB_HOLO, X * FAB_HALF.x, V * FAB_HALF.y, -W, glass);
  for (float s : {-1.f, 1.f}) {
    K.box(FAB_HOLO + V * (FAB_HALF.y * s), X, V, W, vec3(FAB_HALF.x, 0.006f, 0.004f), 0.f, L.azure);
    K.box(FAB_HOLO + X * (FAB_HALF.x * s), X, V, W, vec3(0.006f, FAB_HALF.y, 0.004f), 0.f, L.azure);
  }
}

// the breaker: set in a wall, the whole cell its box; a big lever on a hazard plate, two rows of small breakers, the
// main lamp over them
void breaker(Kit& K) {
  const Mat M(K); const Lights L = lights(K);
  const int body = tilePaint(K, "sk_skin_upper_m", FULL, voxRGBA(70, 78, 88), 0.85f), front = tilePaint(K, "sk_skin_dark", FULL, voxRGBA(43, 48, 54));
  const int hazard = patch(K, "sk_skin_hazard", 0.f, 0.f, 0.5f, 0.6f, voxRGBA(242, 194, 0));
  housing(K, M, body, front);
  const float fz = 0.44f;
  upright(K, vec3(-0.16f, -0.02f, fz), vec3(0.2f, 0.3f, 0.02f), 0.006f, hazard);                         // the lever's plate
  K.shaft(vec3(-0.16f, -0.02f, fz + 0.02f), vec3(-0.16f, -0.02f, fz + 0.08f), 0.06f, 0.06f, M.dark, 8);   // its pivot
  K.shaft(vec3(-0.16f, -0.02f, fz + 0.08f), vec3(-0.16f, 0.22f, fz + 0.16f), 0.025f, 0.025f, M.light, 6);  // the lever, thrown up
  K.ball(vec3(-0.16f, 0.24f, fz + 0.17f), vec3(0.045f), M.redc, 3, 6);
  for (int r = 0; r < 2; r++) for (int i = 0; i < 3; i++)                                                  // the small breakers
    pbox(K, vec3(0.16f + i * 0.09f, 0.12f - r * 0.2f, fz + 0.02f), X, Y, Z, vec3(0.03f, 0.06f, 0.02f), M.light, M.light, M.dark);
  for (int i = 0; i < 3; i++) upright(K, vec3(0.16f + i * 0.09f, -0.3f, fz + 0.012f), vec3(0.014f, 0.012f, 0.006f), 0.f, i == 1 ? L.amber : L.green);
  upright(K, vec3(0.25f, 0.33f, fz + 0.01f), vec3(0.11f, 0.03f, 0.01f), 0.f, L.amber);                     // MAIN
}

// the fuel tank: a big upright tank in a frame filling its cell, banded, its gauge lit, a pipe from its top
void fuelTank(Kit& K) {
  const Mat M(K); const Lights L = lights(K);
  const int tank = tilePaint(K, "sk_container_ochre", vec4(0, 0, 12, 16), voxRGBA(199, 154, 46));
  for (float sx : {-1.f, 1.f}) for (float sz : {-1.f, 1.f}) upright(K, vec3(0.45f * sx, 0, 0.45f * sz), vec3(0.045f, 0.5f, 0.045f), 0.01f, M.dark);
  for (float sy : {-1.f, 1.f}) upright(K, vec3(0, 0.47f * sy, 0), vec3(0.5f, 0.03f, 0.5f), 0.01f, M.dark);   // its top and foot plates
  K.shaft(vec3(0, -0.44f, 0), vec3(0, 0.44f, 0), 0.38f, 0.38f, tank, 10);                                  // the tank
  for (float y : {-0.25f, 0.25f}) K.shaft(vec3(0, y - 0.03f, 0), vec3(0, y + 0.03f, 0), 0.395f, 0.395f, M.dark, 10, false, false);   // its bands
  upright(K, vec3(0, 0.05f, 0.39f), vec3(0.08f, 0.08f, 0.015f), 0.008f, M.dark);                           // the gauge
  upright(K, vec3(0, 0.05f, 0.405f), vec3(0.055f, 0.055f, 0.002f), 0.f, L.amber);
  upright(K, vec3(0.012f, 0.06f, 0.41f), vec3(0.008f, 0.04f, 0.002f), 0.f, M.dark);                        // (its needle)
  K.shaft(vec3(0.2f, 0.44f, 0.1f), vec3(0.2f, 0.5f, 0.1f), 0.05f, 0.05f, M.light, 6);                      // the filler pipe
  upright(K, vec3(-0.2f, -0.3f, 0.385f), vec3(0.12f, 0.03f, 0.01f), 0.f, patch(K, "sk_skin_hazard", 0.f, 0.f, 0.3f, 0.1f, voxRGBA(242, 194, 0)));
}

// life support: a cabinet, two fans behind round guards, a filter grille, a green lamp, pipes up its back
void lifeSupport(Kit& K) {
  const Mat M(K); const Lights L = lights(K);
  const int front = tilePaint(K, "sk_skin_lower_m", FULL, voxRGBA(58, 64, 72));
  pbox(K, vec3(0, -0.04f, -0.08f), X, Y, Z, vec3(0.46f, 0.46f, 0.38f), M.dark, M.light, front);          // the cabinet (front 0.3)
  for (float x : {-0.2f, 0.2f}) {
    K.shaft(vec3(x, 0.2f, 0.3f), vec3(x, 0.2f, 0.34f), 0.16f, 0.16f, M.light, 10);                          // a fan's guard
    K.shaft(vec3(x, 0.2f, 0.34f), vec3(x, 0.2f, 0.345f), 0.12f, 0.12f, M.twill, 10, false, true);
    for (int b = 0; b < 3; b++) { const float a = b * 2.094f + (x > 0 ? 0.5f : 0.f); K.box(vec3(x, 0.2f, 0.35f), vec3(std::cos(a), std::sin(a), 0), vec3(-std::sin(a), std::cos(a), 0), Z, vec3(0.11f, 0.025f, 0.004f), 0.f, M.dark); }
    K.shaft(vec3(x, 0.2f, 0.35f), vec3(x, 0.2f, 0.36f), 0.03f, 0.03f, M.light, 6);
  }
  upright(K, vec3(0.3f, -0.3f, 0.305f), vec3(0.05f, 0.02f, 0.006f), 0.f, L.green);
  upright(K, vec3(0.3f, -0.36f, 0.305f), vec3(0.05f, 0.01f, 0.006f), 0.f, L.azure);
  for (float x : {-0.3f, -0.15f}) K.shaft(vec3(x, 0.42f, -0.4f), vec3(x, 0.5f, -0.4f), 0.04f, 0.04f, M.light, 6);   // its pipes up the wall
}

// the navigation table: a pedestal, a round top with an azure ring, the projector in its middle (the system's globe turns
// over it: render/holo_layer.cpp, "holo": "globe")
void navTable(Kit& K) {
  const Mat M(K); const Lights L = lights(K);
  K.shaft(vec3(0, -0.5f, 0), vec3(0, -0.46f, 0), 0.34f, 0.34f, M.dark, 10);
  K.shaft(vec3(0, -0.46f, 0), vec3(0, -0.05f, 0), 0.16f, 0.12f, M.light, 8);
  K.shaft(vec3(0, -0.05f, 0), vec3(0, 0.02f, 0), 0.47f, 0.47f, M.dark, 12);                              // the top
  K.shaft(vec3(0, 0.02f, 0), vec3(0, 0.03f, 0), 0.43f, 0.43f, M.twill, 12, false, true);
  K.shaft(vec3(0, 0.024f, 0), vec3(0, 0.034f, 0), 0.44f, 0.44f, L.azure, 12, false, false);              // its ring
  K.shaft(vec3(0, 0.03f, 0), vec3(0, 0.07f, 0), 0.08f, 0.06f, M.dark, 8);                                // the projector
  K.shaft(vec3(0, 0.07f, 0), vec3(0, 0.08f, 0), 0.05f, 0.05f, L.azure, 8);
}

// the drive core's three courses, each a cell's machine that runs on into the next across (pipes, coils, cables end at
// the cell's sides): the manifold at the foot, the coil ring in the middle (its light azure), the cable trays on top
void driveBase(Kit& K) {
  const Mat M(K); const Lights L = lights(K);
  housing(K, M, tilePaint(K, "sk_skin_dark", FULL, voxRGBA(43, 48, 54)), tilePaint(K, "sk_skin_twill", FULL, voxRGBA(30, 33, 37)));
  for (int i = 0; i < 3; i++) {
    const float y = -0.28f + i * 0.2f;
    K.shaft(vec3(-0.5f, y, 0.42f), vec3(0.5f, y, 0.42f), 0.065f, 0.065f, i == 1 ? M.ochre : M.light, 8, false, false);
    for (float x : {-0.3f, 0.3f}) K.shaft(vec3(x - 0.03f, y, 0.42f), vec3(x + 0.03f, y, 0.42f), 0.085f, 0.085f, M.dark, 8);   // flanges
  }
  K.shaft(vec3(0, 0.32f, 0.44f), vec3(0, 0.32f, 0.5f), 0.1f, 0.1f, M.redc, 8);                           // a valve wheel
  upright(K, vec3(0.32f, 0.33f, 0.455f), vec3(0.03f, 0.015f, 0.006f), 0.f, L.amber);
}
void driveCoil(Kit& K) {
  const Mat M(K); const Lights L = lights(K);
  housing(K, M, tilePaint(K, "sk_skin_dark", FULL, voxRGBA(43, 48, 54)), tilePaint(K, "sk_skin_twill", FULL, voxRGBA(30, 33, 37)));
  const int n = 10; const float r = 0.33f;
  for (int i = 0; i < n; i++) {   // the coil: a ring of copper-bright segments round a lit core
    const float a0 = i * 6.2832f / n, a1 = (i + 1) * 6.2832f / n;
    K.shaft(vec3(std::cos(a0) * r, std::sin(a0) * r, 0.43f), vec3(std::cos(a1) * r, std::sin(a1) * r, 0.43f), 0.06f, 0.06f, M.ochre, 6, false, false);
  }
  K.shaft(vec3(0, 0, 0.4f), vec3(0, 0, 0.44f), 0.25f, 0.25f, M.azure, 10);                               // its lit core
  K.shaft(vec3(0, 0, 0.44f), vec3(0, 0, 0.47f), 0.09f, 0.09f, M.white, 8);
  for (float s : {-1.f, 1.f}) K.shaft(vec3(0.5f * s, 0, 0.43f), vec3(0.38f * s, 0, 0.43f), 0.05f, 0.05f, M.light, 6, false, true);   // the conduits on to the next
}
void driveCap(Kit& K) {
  const Mat M(K); const Lights L = lights(K);
  housing(K, M, tilePaint(K, "sk_skin_dark", FULL, voxRGBA(43, 48, 54)), tilePaint(K, "sk_skin_twill", FULL, voxRGBA(30, 33, 37)));
  for (float y : {-0.2f, 0.18f}) upright(K, vec3(0, y - 0.09f, 0.4f), vec3(0.5f, 0.012f, 0.06f), 0.f, M.light);   // the trays
  const int cols[5] = {M.redc, M.teal, M.dark, M.ochre, M.dark};
  for (int t = 0; t < 2; t++) for (int i = 0; i < 5; i++) {
    const float y = (t ? 0.18f : -0.2f) - 0.06f + (i % 2) * 0.035f, z = 0.37f + i * 0.02f;
    K.shaft(vec3(-0.5f, y, z), vec3(0.5f, y + 0.01f * ((i + t) % 3 - 1), z), 0.017f, 0.017f, cols[i], 5, false, false);
  }
  for (float x : {-0.3f, 0.3f}) upright(K, vec3(x, 0, 0.44f), vec3(0.025f, 0.45f, 0.02f), 0.f, M.dark);   // brackets
  upright(K, vec3(0, 0.38f, 0.455f), vec3(0.06f, 0.012f, 0.006f), 0.f, L.azure);
}

// a mended panel: a burnt one put right, the whole cell a clean housing, its hatch shut, the system's lamps lit, its screen
// at work, a stencilled plate
void mendedPanel(Kit& K) {   // (shallow as the burnt one it replaces: set flush in a wall, it stays in the hull's thickness)
  const Mat M(K); const Lights L = lights(K);
  const int body = tilePaint(K, "sk_skin_upper_m", FULL, voxRGBA(70, 78, 88)), front = tilePaint(K, "sk_skin_lower_m", FULL, voxRGBA(58, 64, 72));
  pbox(K, vec3(0, 0, 0.225f), X, Y, Z, vec3(0.495f, 0.495f, 0.21f), body, body, front);
  for (float sx : {-1.f, 1.f}) for (float sy : {-1.f, 1.f}) upright(K, vec3(0.465f * sx, 0.465f * sy, 0.44f), vec3(0.03f, 0.03f, 0.03f), 0.f, M.light);
  for (float sy : {-1.f, 1.f}) upright(K, vec3(0, 0.47f * sy, 0.45f), vec3(0.5f, 0.025f, 0.02f), 0.f, M.light);
  const float fz = 0.44f;
  upright(K, vec3(-0.08f, 0.04f, fz + 0.01f), vec3(0.28f, 0.26f, 0.012f), 0.006f, body);                  // the hatch, shut
  for (float sx : {-1.f, 1.f}) for (float sy : {-1.f, 1.f}) upright(K, vec3(-0.08f + 0.24f * sx, 0.04f + 0.22f * sy, fz + 0.025f), vec3(0.015f, 0.015f, 0.006f), 0.f, M.light);
  upright(K, vec3(0.3f, 0.12f, fz + 0.01f), vec3(0.1f, 0.12f, 0.01f), 0.006f, M.dark);                    // its screen
  upright(K, vec3(0.3f, 0.12f, fz + 0.022f), vec3(0.08f, 0.1f, 0.002f), 0.f, L.dimGreen);
  for (int l = 0; l < 3; l++) upright(K, vec3(0.28f, 0.18f - l * 0.05f, fz + 0.026f), vec3(0.05f - l * 0.01f, 0.006f, 0.002f), 0.f, L.green);
  for (int i = 0; i < 3; i++) upright(K, vec3(0.24f + i * 0.06f, -0.12f, fz + 0.014f), vec3(0.016f, 0.012f, 0.006f), 0.f, i == 2 ? L.azure : L.green);
  upright(K, vec3(-0.08f, -0.36f, fz + 0.014f), vec3(0.2f, 0.04f, 0.006f), 0.f, M.ochre);                  // the plate
}

// a big holo display, standing over a console: a projector bar along its foot, the glass raked back, outlined in its
// colour, its picture live (render/ship_screens_layer.cpp: kind 6 the world below, kind 7 the ship's systems)
const vec3 HOLO_C(0, 0.5f, -0.1f); const vec2 HOLO_HALF(0.42f, 0.27f); constexpr float HOLO_LEAN = 0.32f;
void holoFrame(vec3& V, vec3& W) { V = glm::normalize(vec3(0, std::cos(HOLO_LEAN), -std::sin(HOLO_LEAN))); W = glm::cross(X, V); }
void holoDisplay(Kit& K, bool violet) {
  const Mat M(K); const Lights L = lights(K);
  const int edge = violet ? K.paint(glowP(voxRGBA(196, 120, 255))) : L.azure;
  const int glass = K.paint(glassP(violet ? voxRGBA(130, 80, 220) : voxRGBA(70, 150, 230)));
  const int front = tilePaint(K, "sk_skin_lower_m", FULL, voxRGBA(58, 64, 72));
  pbox(K, vec3(0, -0.26f, -0.04f), X, Y, Z, vec3(0.3f, 0.24f, 0.22f), M.dark, M.light, front);           // its console (top -0.02)
  upright(K, vec3(0, 0.0f, -0.04f), vec3(0.42f, 0.025f, 0.12f), 0.01f, M.dark);                            // the projector bar
  upright(K, vec3(0, 0.03f, -0.04f), vec3(0.36f, 0.005f, 0.06f), 0.f, edge);
  for (float x : {-0.38f, 0.38f}) K.shaft(vec3(x, 0.02f, -0.04f), vec3(x, 0.25f, -0.06f), 0.016f, 0.012f, M.light, 5);   // its arms
  vec3 V, W; holoFrame(V, W);
  screenQuad(K, HOLO_C, X * HOLO_HALF.x, V * HOLO_HALF.y, W, glass); screenQuad(K, HOLO_C, X * HOLO_HALF.x, V * HOLO_HALF.y, -W, glass);
  for (float s : {-1.f, 1.f}) {
    K.box(HOLO_C + V * (HOLO_HALF.y * s), X, V, W, vec3(HOLO_HALF.x + 0.008f, 0.008f, 0.004f), 0.f, edge);
    K.box(HOLO_C + X * (HOLO_HALF.x * s), X, V, W, vec3(0.008f, HOLO_HALF.y, 0.004f), 0.f, edge);
  }
}
void holoScan(Kit& K) { holoDisplay(K, false); }
void holoShip(Kit& K) { holoDisplay(K, true); }

} // namespace

void fabricatorP(Kit& K) { fabricator(K); }
void breakerP(Kit& K) { breaker(K); }
void fuelTankP(Kit& K) { fuelTank(K); }
void lifeSupportP(Kit& K) { lifeSupport(K); }
void navTableP(Kit& K) { navTable(K); }
void driveBaseP(Kit& K) { driveBase(K); }
void driveCoilP(Kit& K) { driveCoil(K); }
void driveCapP(Kit& K) { driveCap(K); }
void mendedPanelP(Kit& K) { mendedPanel(K); }
void holoScanP(Kit& K) { holoScan(K); }
void holoShipP(Kit& K) { holoShip(K); }
const std::vector<dq::PropScreen>& fabricatorScreens() {
  static const std::vector<dq::PropScreen> S = [] { vec3 V, W; fabFrame(V, W); return std::vector<dq::PropScreen>{{FAB_HOLO + W * 0.006f, X * (FAB_HALF.x - 0.02f), V * (FAB_HALF.y - 0.02f), 8}}; }();
  return S;
}
const std::vector<dq::PropScreen>& holoScanScreens() {
  static const std::vector<dq::PropScreen> S = [] { vec3 V, W; holoFrame(V, W); return std::vector<dq::PropScreen>{{HOLO_C + W * 0.006f, X * (HOLO_HALF.x - 0.02f), V * (HOLO_HALF.y - 0.02f), 6}}; }();
  return S;
}
// the nav table's top (kind 10, ui/screen_apps.h StarMap): a sheet of light floating just over it, above the projector,
// its top toward the table's back (the galaxy's holo stands over it: render/holo_layer.cpp)
const std::vector<dq::PropScreen>& navTableScreens() {
  static const std::vector<dq::PropScreen> S{{vec3(0, 0.09f, 0), X * 0.3f, vec3(0, 0, -0.3f), 10}};
  return S;
}
const std::vector<dq::PropScreen>& holoShipScreens() {
  static const std::vector<dq::PropScreen> S = [] { vec3 V, W; holoFrame(V, W); return std::vector<dq::PropScreen>{{HOLO_C + W * 0.006f, X * (HOLO_HALF.x - 0.02f), V * (HOLO_HALF.y - 0.02f), 7}}; }();
  return S;
}

void burntPanelP(Kit& K) { burntPanel(K); }
void shipComputerP(Kit& K) { shipComputer(K); }
void crtMonitorP(Kit& K) { crtMonitor(K); }
void keyboardStandP(Kit& K) { keyboardStand(K); }
void statusKioskP(Kit& K) { statusKiosk(K); }
void wallTerminalP(Kit& K) { wallTerminal(K); }
void beaconOnP(Kit& K) { beacon(K, true); }
void beaconOffP(Kit& K) { beacon(K, false); }
void rampButtonP(Kit& K) { rampButton(K); }
void hangingLanternP(Kit& K) { hangingLantern(K); }
void mugsP(Kit& K) { mugs(K); }
void datapadP(Kit& K) { datapad(K); }
void toolboxP(Kit& K) { toolbox(K); }
void cableCoilP(Kit& K) { cableCoil(K); }

const std::vector<dq::PropScreen>& crtScreens() {
  static const std::vector<dq::PropScreen> S = {{vec3(0, CRT_Y, CRT_FZ + 0.006f), vec3(CRT_HALF.x, 0, 0), vec3(0, CRT_HALF.y, 0), 5}};
  return S;
}
const std::vector<dq::PropScreen>& kioskScreens() {
  static const std::vector<dq::PropScreen> S = [] {
    vec3 V, W; kioskFrame(V, W);
    return std::vector<dq::PropScreen>{{KIOSK_HEAD + W * (KIOSK_HALF.z + 0.008f), X * KIOSK_SCR.x, V * KIOSK_SCR.y, 1}};
  }();
  return S;
}
const std::vector<dq::PropScreen>& burntScreens() {
  static const std::vector<dq::PropScreen> S = {{vec3(BURNT_SCR.x, BURNT_SCR.y, BURNT_FZ + 0.024f), X * BURNT_HALF.x, Y * BURNT_HALF.y, 9}};
  return S;
}
const std::vector<dq::PropScreen>& terminalScreens() {
  static const std::vector<dq::PropScreen> S = {{TERM_HOUSE + vec3(0, 0.03f, TERM_HALF.z + 0.008f), X * TERM_SCR.x, Y * TERM_SCR.y, 4}};
  return S;
}

} // namespace dq::prop
