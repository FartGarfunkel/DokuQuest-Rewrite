// assets/prop_station.cpp — the stations' fittings among the low-poly props (assets/prop_parts.h; the table in
// docs/research/SHIPS_AND_STATIONS_NOTES.md 6d), painted from the ships' pictures in the game's own hand; only lights
// are a colour, and glass. Model space as every prop: one block across, the floor at y = -0.5, the back toward -z; you
// stand at +z to use one.
//   railing          a deck's edge: a post, two rails and a kick plate along x at the front of its cell (the drop side)
//   shop_counter     a stall's counter: a cabinet with a stepped front, an overhanging top, a lit strip under its lip
//   kiosk_terminal   the trade terminal: a column on a foot, a keypad shelf and a raked screen head with lit edges
//   job_board        the job board: a framed screen on the wall, rows of postings lit on it, a header bar
//   shipyard_console the shipyard: a desk, its screen, and a holo disc beside it throwing a hull's outline up
//   fuel_pump        the fuel depot's pump: a cabinet with a hose on a hook, a gauge, a hazard-banded foot
//   med_pod          the med bay: a capsule standing on a plinth, its glass front, a green scan ring round it
//   floodlight       a pad's floodlight hung from the ceiling: a stalk, a yoke and a housing with a warm lens
//   pad_post         a pad's post: a short pillar where the ramp lands, its screen and a lamp on top
//   plant_pot        a pot with low leaves, at a room's wall midpoints
//   bench            a seat of slats on chamfered legs
//   standing_lamp    a shaft and a shade over a warm glow
#include "assets/prop_parts.h"
#include "assets/prop_lowpoly.h"
#include "assets/tileset.h"

namespace dq::prop {

using namespace lpi;

namespace {
struct Glow { int amber, azure, green, white, red, warm; };
Glow glows(Kit& K) {
  return {K.paint(glowP(voxRGBA(255, 180, 92))), K.paint(glowP(voxRGBA(143, 214, 255))), K.paint(glowP(voxRGBA(107, 255, 138))),
          K.paint(glowP(voxRGBA(236, 240, 244))), K.paint(glowP(voxRGBA(255, 70, 56))), K.paint(glowP(voxRGBA(255, 212, 145)))};
}
}  // namespace

void railingP(Kit& K) {
  const Mat M(K); const Glow G = glows(K);
  const float z = 0.36f;
  K.shaft(vec3(-0.44f, -0.5f, z), vec3(-0.44f, 0.58f, z), 0.045f, 0.04f, M.light, 6);   // the post
  K.box(vec3(0, 0.56f, z), X, Y, Z, vec3(0.5f, 0.035f, 0.045f), 0.015f, M.light);        // the top rail
  K.box(vec3(0, 0.12f, z), X, Y, Z, vec3(0.5f, 0.025f, 0.03f), 0.01f, M.dark);           // the middle one
  K.box(vec3(0, -0.42f, z), X, Y, Z, vec3(0.5f, 0.08f, 0.02f), 0.01f, M.dark);           // the kick plate
  K.box(vec3(0, 0.505f, z + 0.03f), X, Y, Z, vec3(0.46f, 0.008f, 0.012f), 0.002f, G.azure);   // a lit strip under the rail
}

void shopCounterP(Kit& K) {
  const Mat M(K); const Glow G = glows(K);
  const int front = tilePaint(K, "sk_skin_lower_m", FULL, voxRGBA(70, 78, 88));
  pbox(K, vec3(0, -0.06f, -0.05f), X, Y, Z, vec3(0.5f, 0.44f, 0.38f), M.dark, M.dark, front);   // the cabinet
  K.box(vec3(0, -0.46f, 0.33f), X, Y, Z, vec3(0.5f, 0.04f, 0.03f), 0.01f, M.twill);              // the kick step
  pbox(K, vec3(0, 0.41f, 0.02f), X, Y, Z, vec3(0.5f, 0.035f, 0.47f), M.light, M.light);          // the top, overhanging
  K.box(vec3(0, 0.355f, 0.47f), X, Y, Z, vec3(0.48f, 0.012f, 0.012f), 0.003f, G.amber);          // the lit strip under its lip
  K.box(vec3(0, 0.05f, 0.34f), X, Y, Z, vec3(0.42f, 0.015f, 0.01f), 0.004f, M.light);            // a trim line across the front
}

// a flat mark on a face (a screen's line of text, a key): c its middle, r and u its half sides, facing n
void mark(Kit& K, vec3 c, vec3 r, vec3 u, vec3 n, int paint) { K.quad(c - r - u, c + r - u, c + r + u, c - r + u, paint, n); }

void kioskTerminalP(Kit& K) {
  const Mat M(K); const Glow G = glows(K);
  upright(K, vec3(0, -0.47f, 0), vec3(0.3f, 0.03f, 0.26f), 0.012f, M.dark);                     // the foot
  K.box(vec3(0, -0.12f, -0.04f), X, Y, Z, vec3(0.13f, 0.33f, 0.1f), 0.03f, M.light, M.dark);     // the column
  raked(K, vec3(0, 0.14f, 0.12f), 0.5f, vec3(0.25f, 0.02f, 0.11f), 0.008f, M.dark);              // the keypad shelf
  const float ca = std::cos(0.5f), sa = std::sin(0.5f);
  const vec3 kn(0, ca, sa), ku(0, -sa, ca);   // (the shelf's face and its up, raked back)
  for (int i = 0; i < 6; i++) mark(K, vec3(-0.15f + 0.06f * i, 0.162f, 0.12f) + kn * 0.002f, X * 0.022f, ku * 0.02f, kn, i % 3 ? M.light : G.amber);
  raked(K, vec3(0, 0.42f, -0.02f), 0.35f, vec3(0.3f, 0.2f, 0.05f), 0.015f, M.dark);              // the screen head
  const float cb = std::cos(0.35f), sb = std::sin(0.35f);
  const vec3 sn(0, sb, cb), su(0, cb, -sb);   // (the screen's face, raked back)
  const vec3 sc = vec3(0, 0.42f, -0.02f) + sn * 0.052f;
  mark(K, sc, X * 0.25f, su * 0.16f, sn, M.screen);                                              // its screen
  mark(K, sc + su * 0.08f + sn * 0.002f, X * 0.2f, su * 0.012f, sn, G.green);                    // text on it
  mark(K, sc + su * 0.03f + sn * 0.002f, X * 0.16f, su * 0.012f, sn, G.green);
  mark(K, sc - su * 0.02f + sn * 0.002f, X * 0.2f, su * 0.012f, sn, G.amber);
  for (float x : {-0.31f, 0.31f}) raked(K, vec3(x, 0.42f, 0.0f), 0.35f, vec3(0.008f, 0.19f, 0.03f), 0.002f, G.azure);   // lit edges
}

void jobBoardP(Kit& K) {
  const Mat M(K); const Glow G = glows(K);
  upright(K, vec3(0, 0.05f, -0.45f), vec3(0.48f, 0.42f, 0.05f), 0.02f, M.dark);                  // the frame on the wall
  const vec3 f(0, 0, -0.395f);
  mark(K, f + vec3(0, 0.02f, 0), X * 0.42f, Y * 0.34f, Z, M.screen);                              // the screen
  mark(K, f + vec3(0, 0.33f, 0.002f), X * 0.42f, Y * 0.035f, Z, G.amber);                         // its header bar
  for (int r = 0; r < 4; r++) {   // the postings
    const float y = 0.2f - r * 0.13f;
    mark(K, f + vec3(-0.3f, y, 0.003f), X * 0.04f, Y * 0.035f, Z, r == 0 ? G.green : G.azure);
    mark(K, f + vec3(0.05f, y + 0.015f, 0.003f), X * 0.27f, Y * 0.01f, Z, G.white);
    mark(K, f + vec3(-0.02f, y - 0.02f, 0.003f), X * 0.2f, Y * 0.008f, Z, G.azure);
  }
  upright(K, vec3(0, -0.4f, -0.43f), vec3(0.3f, 0.03f, 0.07f), 0.01f, M.light);                  // a ledge under it
}

void shipyardConsoleP(Kit& K) {
  const Mat M(K); const Glow G = glows(K);
  pbox(K, vec3(-0.1f, -0.15f, -0.1f), X, Y, Z, vec3(0.38f, 0.35f, 0.3f), M.dark, M.light, tilePaint(K, "sk_skin_lower_m", FULL, voxRGBA(70, 78, 88)));
  raked(K, vec3(-0.1f, 0.24f, 0.08f), 0.6f, vec3(0.36f, 0.02f, 0.14f), 0.008f, M.light);         // the desk's raked top
  raked(K, vec3(-0.1f, 0.255f, 0.08f), 0.6f, vec3(0.3f, 0.004f, 0.1f), 0.002f, M.screen);
  raked(K, vec3(-0.1f, 0.262f, 0.05f), 0.6f, vec3(0.22f, 0.003f, 0.01f), 0.001f, G.azure);
  upright(K, vec3(-0.1f, 0.48f, -0.32f), vec3(0.34f, 0.2f, 0.03f), 0.01f, M.dark);               // its screen behind
  upright(K, vec3(-0.1f, 0.48f, -0.285f), vec3(0.3f, 0.16f, 0.004f), 0.002f, M.screen);
  upright(K, vec3(-0.1f, 0.48f, -0.28f), vec3(0.26f, 0.01f, 0.003f), 0.001f, G.amber);
  // the holo disc beside it and the hull's outline over it
  K.shaft(vec3(0.38f, -0.5f, 0.2f), vec3(0.38f, -0.42f, 0.2f), 0.11f, 0.1f, M.dark, 8);
  K.shaft(vec3(0.38f, -0.42f, 0.2f), vec3(0.38f, -0.41f, 0.2f), 0.08f, 0.08f, G.azure, 8);
  const vec3 h(0.38f, 0.05f, 0.2f);
  K.box(h, X, Y, Z, vec3(0.03f, 0.03f, 0.16f), 0.01f, G.azure);
  K.box(h + vec3(0, 0, 0.02f), X, Y, Z, vec3(0.12f, 0.006f, 0.04f), 0.002f, G.azure);
  K.box(h + vec3(0, 0.04f, 0.1f), X, Y, Z, vec3(0.005f, 0.04f, 0.03f), 0.001f, G.azure);
}

void fuelPumpP(Kit& K) {
  const Mat M(K); const Glow G = glows(K);
  const int hazard = tilePaint(K, "sk_hazard_panel", FULL, voxRGBA(199, 154, 46));
  K.box(vec3(0, -0.43f, -0.05f), X, Y, Z, vec3(0.4f, 0.07f, 0.32f), 0.02f, hazard, M.dark);      // the banded foot
  pbox(K, vec3(0, 0.02f, -0.05f), X, Y, Z, vec3(0.34f, 0.38f, 0.28f), M.dark, M.light, M.light);  // the cabinet
  upright(K, vec3(0, 0.44f, -0.05f), vec3(0.36f, 0.04f, 0.3f), 0.012f, M.dark);                   // its cap
  K.shaft(vec3(0.1f, 0.18f, 0.24f), vec3(0.1f, 0.18f, 0.25f), 0.09f, 0.09f, M.screen, 10);       // the gauge
  K.box(vec3(0.1f, 0.2f, 0.255f), X, Y, Z, vec3(0.05f, 0.008f, 0.002f), 0.001f, G.amber);
  K.box(vec3(-0.18f, 0.25f, 0.25f), X, Y, Z, vec3(0.05f, 0.03f, 0.01f), 0.005f, G.green);         // ready lamp
  // the hose from its side down to the nozzle on a hook
  K.shaft(vec3(0.34f, 0.1f, 0.05f), vec3(0.42f, -0.15f, 0.12f), 0.03f, 0.03f, M.twill, 6);
  K.shaft(vec3(0.42f, -0.15f, 0.12f), vec3(0.4f, -0.05f, 0.24f), 0.03f, 0.03f, M.twill, 6);
  K.box(vec3(0.38f, 0.0f, 0.26f), X, Y, Z, vec3(0.03f, 0.06f, 0.04f), 0.01f, M.light);
}

void medPodP(Kit& K) {
  const Mat M(K); const Glow G = glows(K);
  K.shaft(vec3(0, -0.5f, -0.05f), vec3(0, -0.4f, -0.05f), 0.44f, 0.42f, M.dark, 10);             // the plinth
  K.shaft(vec3(0, -0.4f, -0.08f), vec3(0, 0.46f, -0.08f), 0.36f, 0.33f, M.light, 10, false, true); // the capsule's back
  K.shaft(vec3(0, 0.46f, -0.08f), vec3(0, 0.52f, -0.08f), 0.33f, 0.2f, M.light, 10);              // its crown
  const int glass = K.paint(glassP(voxRGBA(150, 210, 190)));
  K.box(vec3(0, 0.02f, 0.22f), X, Y, Z, vec3(0.24f, 0.36f, 0.03f), 0.06f, glass);                  // the glass front
  for (float y : {-0.22f, 0.3f}) K.shaft(vec3(0, y, -0.08f), vec3(0, y + 0.035f, -0.08f), 0.38f, 0.38f, G.green, 12);   // the scan rings
  K.box(vec3(0, 0.46f, 0.2f), X, Y, Z, vec3(0.08f, 0.02f, 0.02f), 0.005f, G.white);                // a lamp over it
}

void floodlightP(Kit& K) {
  const Mat M(K); const Glow G = glows(K);
  K.shaft(vec3(0, 0.5f, 0), vec3(0, 0.1f, 0), 0.04f, 0.04f, M.dark, 6);                           // the stalk from the ceiling
  K.box(vec3(0, 0.08f, 0), X, Y, Z, vec3(0.2f, 0.03f, 0.05f), 0.01f, M.dark);                      // the yoke
  for (float x : {-0.19f, 0.19f}) K.box(vec3(x, -0.02f, 0), X, Y, Z, vec3(0.02f, 0.1f, 0.04f), 0.006f, M.dark);
  K.shaft(vec3(0, -0.02f, 0), vec3(0, -0.22f, 0), 0.17f, 0.2f, M.light, 8, true, false);            // the housing, open below
  K.shaft(vec3(0, -0.215f, 0), vec3(0, -0.225f, 0), 0.18f, 0.18f, G.warm, 8);                      // its lens
}

void padPostP(Kit& K) {
  const Mat M(K); const Glow G = glows(K);
  const int hazard = tilePaint(K, "sk_hazard_panel", FULL, voxRGBA(199, 154, 46));
  K.box(vec3(0, -0.45f, 0), X, Y, Z, vec3(0.22f, 0.05f, 0.22f), 0.03f, hazard, M.dark);
  K.box(vec3(0, -0.05f, 0), X, Y, Z, vec3(0.14f, 0.36f, 0.14f), 0.04f, M.light, M.dark);
  upright(K, vec3(0, 0.08f, 0.145f), vec3(0.1f, 0.09f, 0.004f), 0.002f, M.screen);
  upright(K, vec3(0, 0.12f, 0.15f), vec3(0.07f, 0.01f, 0.003f), 0.001f, G.green);
  upright(K, vec3(0, 0.06f, 0.15f), vec3(0.05f, 0.01f, 0.003f), 0.001f, G.amber);
  K.ball(vec3(0, 0.36f, 0), vec3(0.08f), G.amber, 3, 6);                                           // its lamp
}

void plantPotP(Kit& K) {
  const Mat M(K);
  const int leaf = tilePaint(K, "moss_block", FULL, voxRGBA(72, 120, 58)), soil = tilePaint(K, "dirt", FULL, voxRGBA(96, 70, 48));   // (leaves in the moss's solid green: no holes in a leaf)
  K.shaft(vec3(0, -0.5f, 0), vec3(0, -0.05f, 0), 0.2f, 0.26f, M.light, 8, true, false);           // the pot
  K.shaft(vec3(0, -0.07f, 0), vec3(0, -0.06f, 0), 0.24f, 0.24f, soil, 8);
  for (int i = 0; i < 7; i++) {   // leaves fanning out of it
    const float a = i * 0.9f, r = 0.16f + 0.05f * (i % 3), h = 0.15f + 0.12f * (i % 2);
    const vec3 base(0, -0.06f, 0), tip(std::cos(a) * r * 1.6f, h + 0.1f, std::sin(a) * r * 1.6f);
    const vec3 side = glm::normalize(glm::cross(tip - base, Y)) * 0.06f;
    K.quad(base, base + (tip - base) * 0.5f + side, tip, base + (tip - base) * 0.5f - side, leaf, Y);
    K.quad(base, base + (tip - base) * 0.5f - side, tip, base + (tip - base) * 0.5f + side, leaf, -Y);
  }
}

void benchP(Kit& K) {
  const Mat M(K);
  for (float x : {-0.36f, 0.36f}) K.box(vec3(x, -0.3f, 0), X, Y, Z, vec3(0.05f, 0.2f, 0.2f), 0.02f, M.dark);   // the legs
  for (int i = 0; i < 4; i++) K.box(vec3(0, -0.06f, -0.15f + 0.1f * i), X, Y, Z, vec3(0.48f, 0.025f, 0.04f), 0.01f, i % 2 ? M.light : M.wood);   // the slats
  K.box(vec3(0, -0.12f, 0), X, Y, Z, vec3(0.42f, 0.02f, 0.02f), 0.005f, M.dark);
}

// a stair step: a cell of a flight, two treads (the front half low, the back half a step up), risers, hazard nosing and the
// stringers each side; it climbs toward -z
void stairStepP(Kit& K) {
  const Mat M(K);
  const int tread = tilePaint(K, "sk_grating", FULL, voxRGBA(80, 86, 92)), hazard = tilePaint(K, "sk_hazard_panel", FULL, voxRGBA(199, 154, 46));
  pbox(K, vec3(0, -0.27f, 0.25f), X, Y, Z, vec3(0.46f, 0.23f, 0.25f), M.dark, tread);    // the low tread's block
  pbox(K, vec3(0, -0.02f, -0.25f), X, Y, Z, vec3(0.46f, 0.48f, 0.25f), M.dark, tread);   // the high one's
  K.box(vec3(0, -0.035f, 0.47f), X, Y, Z, vec3(0.44f, 0.02f, 0.03f), 0.005f, hazard);    // the nosing
  K.box(vec3(0, 0.465f, -0.03f), X, Y, Z, vec3(0.44f, 0.02f, 0.03f), 0.005f, hazard);
  for (float x : {-0.48f, 0.48f}) {   // the stringers, sloping up the flight
    K.quad(vec3(x, -0.5f, 0.5f), vec3(x, -0.5f, -0.5f), vec3(x, 0.5f, -0.5f), vec3(x, 0.02f, 0.5f), M.light, vec3(x, 0, 0));
  }
}

void standingLampP(Kit& K) {
  const Mat M(K); const Glow G = glows(K);
  K.shaft(vec3(0, -0.5f, 0), vec3(0, -0.45f, 0), 0.16f, 0.15f, M.dark, 8);
  K.shaft(vec3(0, -0.45f, 0), vec3(0, 0.62f, 0), 0.025f, 0.025f, M.light, 6);
  K.shaft(vec3(0, 0.55f, 0), vec3(0, 0.78f, 0), 0.2f, 0.12f, M.cloth, 8, false, true);
  K.ball(vec3(0, 0.58f, 0), vec3(0.07f), G.warm, 3, 6);
}

} // namespace dq::prop
