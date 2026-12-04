// assets/prop_ship_fittings.cpp — the ship's other interior fittings among the low-poly props, after the open-space
// reference's corvette rooms (each a wall's fitting there: drawn here as a piece you set on the deck against a wall), painted
// from the ship kit's pictures (tools/port/ship_skin_paint.py, the game's own hand), their lights unlit colours:
//   medi_pod       a treatment couch raked back under a scanner hood on two posts, its azure scan bar, a red cross lamp,
//                  a monitor on an arm (lie in it: it mends you, sim/station.cpp medBay)
//   waste_unit     a cistern box against the wall, the bowl on its pedestal, its seat and raised lid, a grab rail, a flush
//                  plate and a small amber lamp (sit on it)
//   living_wall    a trough on short legs, a timber trellis up the wall hung with leaves, a grow lamp bar over it
//   cargo_rack     a steel cargo cabinet under a frame: its two doors banded in the cargo colours (behind them a page of
//                  the ship's hold on three shelves, sim/ship_hold.h, opened by hand where it stands as a kit locker is), two
//                  canisters banded in the cargo colours standing in the frame over it, piped to a manifold at the back,
//                  a readout box on the frame's front rail
//   maint_bench    a heavy steel bench, a shelf under it, a vice at its front corner, a pegboard of tools up the wall, a task
//                  lamp on its arm (a crafting table)
//   nutrition_unit a galley cooker: a cabinet, a hob of two lit rings, a dispenser hood with its nozzle and a green screen
//   refiner_unit   a squat furnace drum with a hopper funnel on top, its glowing window, pipes down the back, a panel (it
//                  refines as the refinery does)
//   mission_radar  hung on the wall: a framed round screen, its range rings and sweep in green, contacts in amber; live, it
//                  shows the system map (render/ship_screens_layer.cpp: the sun, the worlds on their orbits, the ship, its course)
//   mini_portal    a short transit tube: a lit floor ring on a plinth, three posts and a crown ring, glass between them
//   paint_rack     the build pad's paint rack (sim/ship_paint.h): a frame of shelves, paint drums banded in the schemes'
//                  colours, a spray hose coiled on its hook, a lit swatch strip
//   holo_shelf     the build pad's shelf of parts (sim/ship_build_hands.h): a pedestal, three raked holo trays one over
//                  another, a part's lit outline floating over each
#include "assets/prop_parts.h"
#include "assets/prop_lowpoly.h"
#include "assets/tileset.h"
#include "sim/worktable.h"
#include <cmath>

namespace dq::prop {

using namespace lpi;

namespace {

void ring(Kit& K, vec3 c, float r, float y0, float y1, int paint, int n = 12) { K.shaft(vec3(c.x, y0, c.z), vec3(c.x, y1, c.z), r, r, paint, n); }

void mediPod(Kit& K) {
  const Mat M(K);
  upright(K, vec3(0, -0.43f, 0.02f), vec3(0.4f, 0.07f, 0.46f), 0.03f, M.dark);                        // the plinth
  upright(K, vec3(0, -0.33f, 0.1f), vec3(0.32f, 0.04f, 0.36f), 0.03f, M.light);                       // the couch's shell
  upright(K, vec3(0, -0.27f, 0.12f), vec3(0.27f, 0.035f, 0.32f), 0.03f, M.leather);                  // its cushion
  raked(K, vec3(0, -0.12f, -0.3f), 0.85f, vec3(0.3f, 0.2f, 0.04f), 0.03f, M.light);                  // the raised back
  raked(K, vec3(0, -0.1f, -0.26f), 0.85f, vec3(0.25f, 0.17f, 0.035f), 0.03f, M.leather);
  upright(K, vec3(0, 0.02f, -0.34f), vec3(0.12f, 0.035f, 0.05f), 0.02f, M.cloth);                    // a headrest
  for (float s : {-1.f, 1.f}) upright(K, vec3(0.4f * s, 0.12f, -0.4f), vec3(0.05f, 0.6f, 0.06f), 0.015f, M.light);   // the hood's posts
  raked(K, vec3(0, 0.66f, -0.08f), -1.25f, vec3(0.44f, 0.36f, 0.04f), 0.03f, M.light);              // the hood over the couch
  upright(K, vec3(0, 0.6f, -0.05f), vec3(0.34f, 0.012f, 0.03f), 0.f, M.azure);                       // its scan bar
  upright(K, vec3(0, 0.6f, 0.18f), vec3(0.34f, 0.012f, 0.03f), 0.f, M.azure);
  upright(K, vec3(0, 0.74f, 0.26f), vec3(0.08f, 0.02f, 0.01f), 0.f, M.red);                          // the red cross on its brow
  upright(K, vec3(0, 0.74f, 0.26f), vec3(0.02f, 0.07f, 0.01f), 0.f, M.red);
  K.shaft(vec3(0.42f, 0.2f, -0.36f), vec3(0.42f, 0.2f, 0.02f), 0.02f, 0.02f, M.dark, 5);             // the monitor's arm
  yawed(K, vec3(0.42f, 0.24f, 0.06f), -0.5f, vec3(0.08f, 0.07f, 0.015f), 0.01f, M.dark);
  yawed(K, vec3(0.425f, 0.24f, 0.075f), -0.5f, vec3(0.06f, 0.05f, 0.004f), 0.f, M.green);           // its readout
}

void wasteUnit(Kit& K) {
  const Mat M(K);
  upright(K, vec3(0, -0.05f, -0.4f), vec3(0.26f, 0.32f, 0.08f), 0.03f, M.light);                    // the cistern box on the wall
  upright(K, vec3(0, 0.1f, -0.315f), vec3(0.08f, 0.05f, 0.006f), 0.f, M.dark);                      // its flush plate
  upright(K, vec3(0.05f, 0.1f, -0.31f), vec3(0.02f, 0.02f, 0.004f), 0.f, M.amber);
  K.shaft(vec3(0, -0.5f, -0.1f), vec3(0, -0.22f, -0.08f), 0.11f, 0.16f, M.light, 10);               // the pedestal
  K.shaft(vec3(0, -0.22f, -0.06f), vec3(0, -0.1f, -0.06f), 0.2f, 0.22f, M.light, 12, true, false);  // the bowl
  K.shaft(vec3(0, -0.1f, -0.06f), vec3(0, -0.08f, -0.06f), 0.22f, 0.22f, M.dark, 12);               // its seat ring
  raked(K, vec3(0, 0.08f, -0.28f), 0.12f, vec3(0.2f, 0.17f, 0.02f), 0.02f, M.dark);                 // the lid, raised against the cistern
  K.shaft(vec3(0.38f, -0.5f, -0.3f), vec3(0.38f, 0.05f, -0.3f), 0.025f, 0.025f, M.dark, 6);         // the grab rail
  K.shaft(vec3(0.38f, 0.05f, -0.3f), vec3(0.38f, 0.05f, 0.15f), 0.025f, 0.025f, M.dark, 6);
  K.shaft(vec3(0.38f, 0.05f, 0.15f), vec3(0.38f, -0.15f, 0.15f), 0.025f, 0.025f, M.dark, 6);
  upright(K, vec3(0, 0.3f, -0.44f), vec3(0.04f, 0.02f, 0.04f), 0.f, M.amber);                       // its little lamp
}

void livingWall(Kit& K) {
  const Mat M(K);
  const int leaf = tilePaint(K, "moss_block", FULL, voxRGBA(72, 120, 58)), soil = tilePaint(K, "dirt", FULL, voxRGBA(96, 70, 48));
  for (float x : {-0.4f, 0.4f}) upright(K, vec3(x, -0.4f, -0.28f), vec3(0.03f, 0.1f, 0.03f), 0.01f, M.dark);   // its legs
  upright(K, vec3(0, -0.2f, -0.28f), vec3(0.46f, 0.1f, 0.18f), 0.03f, M.light);                     // the trough
  upright(K, vec3(0, -0.095f, -0.28f), vec3(0.42f, 0.01f, 0.14f), 0.f, soil);                       // its soil
  for (float x : {-0.42f, 0.f, 0.42f}) upright(K, vec3(x, 0.4f, -0.46f), vec3(0.025f, 0.5f, 0.025f), 0.008f, M.wood);   // the trellis
  for (float y : {0.1f, 0.4f, 0.7f}) upright(K, vec3(0, y, -0.46f), vec3(0.44f, 0.02f, 0.02f), 0.006f, M.wood);
  for (int i = 0; i < 14; i++) {   // leaves up the trellis and over the trough's lip, each a pointed blade
    const float x = -0.36f + 0.72f * (float)((i * 5) % 14) / 13.f, y = -0.08f + 0.06f * (float)i, z = -0.4f + 0.04f * (float)(i % 3);
    const vec3 base(x, std::min(y, 0.8f), z), tip = base + vec3(0.12f * std::sin((float)i * 1.7f), 0.16f, 0.12f + 0.05f * (float)(i % 2));
    const vec3 side = glm::normalize(glm::cross(tip - base, Y)) * 0.06f;
    K.quad(base, base + (tip - base) * 0.5f + side, tip, base + (tip - base) * 0.5f - side, leaf, Z);
    K.quad(base, base + (tip - base) * 0.5f - side, tip, base + (tip - base) * 0.5f + side, leaf, -Z);
  }
  upright(K, vec3(0, 0.92f, -0.36f), vec3(0.42f, 0.03f, 0.06f), 0.01f, M.dark);                     // the grow lamp bar
  upright(K, vec3(0, 0.885f, -0.34f), vec3(0.38f, 0.006f, 0.04f), 0.f, M.white);
}

void cargoRack(Kit& K) {
  // (its doors are cut from its front under y 0.44 and its shelves laid in behind them, as the kit locker's: assets/
  // prop_lowpoly.cpp openings(), sim/prop_store.cpp. Nothing else of it stands in front of z 0.3 down there)
  const Mat M(K);
  const int doors = tilePaint(K, "sk_skin_upper_m", FULL, voxRGBA(58, 64, 72));
  pbox(K, vec3(0, -0.03f, -0.06f), X, Y, Z, vec3(0.46f, 0.47f, 0.4f), M.light, M.dark, doors);          // the cabinet
  for (float s : {-1.f, 1.f}) {
    upright(K, vec3(0.06f * s, -0.02f, 0.355f), vec3(0.014f, 0.08f, 0.012f), 0.004f, M.light);        // the doors' handles
    for (float y : {-0.36f, 0.3f}) upright(K, vec3(0.24f * s, y, 0.345f), vec3(0.17f, 0.03f, 0.004f), 0.f, s < 0 ? M.ochre : M.teal);   // their cargo bands
  }
  for (float x : {-0.42f, 0.42f}) for (float z : {-0.4f, 0.26f}) upright(K, vec3(x, 0.66f, z), vec3(0.03f, 0.22f, 0.03f), 0.01f, M.light);   // the frame's posts over it
  upright(K, vec3(0, 0.87f, -0.07f), vec3(0.46f, 0.03f, 0.37f), 0.012f, M.dark);                      // its head plate
  const int bands[2] = {M.ochre, M.teal};
  for (int i = 0; i < 2; i++) {   // two canisters standing in the frame, banded
    const float x = i ? 0.2f : -0.2f;
    K.shaft(vec3(x, 0.44f, -0.1f), vec3(x, 0.76f, -0.1f), 0.15f, 0.15f, M.light, 10);
    K.shaft(vec3(x, 0.76f, -0.1f), vec3(x, 0.82f, -0.1f), 0.15f, 0.07f, M.dark, 10);
    K.shaft(vec3(x, 0.56f, -0.1f), vec3(x, 0.64f, -0.1f), 0.158f, 0.158f, bands[i], 10);
    K.shaft(vec3(x, 0.82f, -0.1f), vec3(x, 0.82f, -0.36f), 0.03f, 0.03f, M.dark, 6);                   // its pipe back to the manifold
  }
  upright(K, vec3(0, 0.82f, -0.38f), vec3(0.4f, 0.035f, 0.035f), 0.01f, M.dark);                      // the manifold along the back
  upright(K, vec3(0, 0.5f, 0.26f), vec3(0.42f, 0.02f, 0.02f), 0.005f, M.light);                       // the frame's front rail
  upright(K, vec3(0.3f, 0.58f, 0.26f), vec3(0.07f, 0.06f, 0.03f), 0.01f, M.dark);                     // the readout box on it
  upright(K, vec3(0.3f, 0.6f, 0.292f), vec3(0.045f, 0.025f, 0.004f), 0.f, M.green);
  upright(K, vec3(0.3f, 0.55f, 0.292f), vec3(0.02f, 0.008f, 0.004f), 0.f, M.amber);
}

// the bench at a standing worker's height (the owner, 2026-12-02: its top at a metre, 1.17 blocks at 7/6), its crafting grid
// inlaid in its top where the crafting scene sets things down (sim/worktable.h WorkTop: the same numbers): nine dark rubber
// mats sunk in a worn steel frame, a lit tick at each of the frame's corners, so it reads as a crafting bench at a glance
void maintBench(Kit& K) {
  const Mat M(K);
  const WorkTop& T = *worktopOfProp("maint_bench");
  const float top = T.y - 0.006f;   // (the steel top's face; the mats a hair over it, the frame proud of them)
  const int board = tilePaint(K, "sk_pegboard", FULL, voxRGBA(64, 70, 78)), mat = tilePaint(K, "sk_skin_twill", vec4(0, 0, 6, 6), voxRGBA(30, 33, 37));
  upright(K, vec3(0, top - 0.04f, 0.0f), vec3(T.hx, 0.04f, T.hz), 0.02f, M.light);                  // the bench top (aimed at as it's drawn: sim/worktable.h worktopAim)
  for (float x : {-0.42f, 0.42f}) for (float z : {-0.34f, 0.34f}) upright(K, vec3(x, (top - 0.08f - 0.5f) * 0.5f, z), vec3(0.035f, (top - 0.08f + 0.5f) * 0.5f, 0.035f), 0.f, M.dark);   // its legs
  upright(K, vec3(0, -0.3f, 0.0f), vec3(0.44f, 0.02f, 0.36f), 0.01f, M.dark);                       // the shelf under it
  upright(K, vec3(-0.2f, -0.23f, 0.05f), vec3(0.12f, 0.05f, 0.1f), 0.015f, M.redc);                 // a toolbox on it
  // the grid: a mat in each square, the steel frame round and between them, a lit tick at each outer corner
  const float cw = (T.x1 - T.x0) / 3, cd = (T.z1 - T.z0) / 3, bar = 0.012f;
  for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) {
    const float x0 = T.x0 + c * cw + bar, x1 = T.x0 + (c + 1) * cw - bar, z0 = T.z0 + r * cd + bar, z1 = T.z0 + (r + 1) * cd - bar;
    K.quad(vec3(x0, T.y, z1), vec3(x1, T.y, z1), vec3(x1, T.y, z0), vec3(x0, T.y, z0), mat, Y);
  }
  for (int k = 0; k <= 3; k++) {
    const float x = T.x0 + k * cw, z = T.z0 + k * cd;
    upright(K, vec3(x, T.y + 0.002f, 0.5f * (T.z0 + T.z1)), vec3(bar, 0.008f, 0.5f * (T.z1 - T.z0) + bar), 0.f, M.light);   // (across)
    upright(K, vec3(0.5f * (T.x0 + T.x1), T.y + 0.002f, z), vec3(0.5f * (T.x1 - T.x0) + bar, 0.008f, bar), 0.f, M.light);   // (along)
  }
  for (float x : {T.x0, T.x1}) for (float z : {T.z0, T.z1}) K.quad(vec3(x - 0.016f, T.y + 0.0105f, z + 0.016f), vec3(x + 0.016f, T.y + 0.0105f, z + 0.016f), vec3(x + 0.016f, T.y + 0.0105f, z - 0.016f), vec3(x - 0.016f, T.y + 0.0105f, z - 0.016f), M.amber, Y);   // (lit ticks on the frame's corners)
  upright(K, vec3(0, top + 0.31f, -0.46f), vec3(0.46f, 0.3f, 0.02f), 0.008f, board);                // the pegboard up the wall (under a lamp over it)
  const int handles[4] = {M.redc, M.ochre, M.teal, M.redc};
  for (int i = 0; i < 4; i++) {   // tools on it
    const float x = -0.3f + 0.2f * (float)i, len = 0.16f + 0.04f * (float)(i % 2);
    K.shaft(vec3(x, top + 0.53f, -0.43f), vec3(x, top + 0.53f - len, -0.43f), 0.02f, 0.018f, handles[i], 5);
    upright(K, vec3(x, top + 0.49f - len, -0.43f), vec3(i % 2 ? 0.045f : 0.022f, 0.03f, 0.016f), 0.005f, M.light);
  }
  upright(K, vec3(0.39f, top + 0.04f, 0.28f), vec3(0.07f, 0.04f, 0.06f), 0.012f, M.dark);           // the vice at its front corner, right of the grid
  upright(K, vec3(0.39f, top + 0.04f, 0.36f), vec3(0.055f, 0.035f, 0.02f), 0.008f, M.light);
  K.shaft(vec3(0.39f, top + 0.04f, 0.38f), vec3(0.39f, top + 0.04f, 0.46f), 0.012f, 0.012f, M.dark, 5);
  K.shaft(vec3(-0.4f, top, -0.33f), vec3(-0.4f, top + 0.46f, -0.33f), 0.018f, 0.018f, M.dark, 5);    // the task lamp's arm, at the back
  K.shaft(vec3(-0.4f, top + 0.46f, -0.33f), vec3(-0.26f, top + 0.42f, -0.16f), 0.016f, 0.016f, M.dark, 5);
  K.shaft(vec3(-0.26f, top + 0.42f, -0.16f), vec3(-0.26f, top + 0.34f, -0.14f), 0.06f, 0.08f, M.light, 8, true, false);
  K.shaft(vec3(-0.26f, top + 0.341f, -0.14f), vec3(-0.26f, top + 0.335f, -0.14f), 0.07f, 0.07f, M.amber, 8);
}

void nutritionUnit(Kit& K) {
  const Mat M(K);
  upright(K, vec3(0, -0.26f, 0.0f), vec3(0.46f, 0.24f, 0.42f), 0.02f, M.light);                    // the cabinet
  for (float x : {-0.22f, 0.22f}) upright(K, vec3(x, -0.28f, 0.425f), vec3(0.2f, 0.18f, 0.006f), 0.004f, M.dark);   // its doors
  upright(K, vec3(0, 0.0f, 0.0f), vec3(0.47f, 0.025f, 0.43f), 0.01f, M.dark);                      // the worktop
  for (float x : {-0.2f, 0.2f}) {   // the hob's two rings, lit
    ring(K, vec3(x, 0, 0.12f), 0.12f, 0.025f, 0.035f, M.dark, 10);
    ring(K, vec3(x, 0, 0.12f), 0.08f, 0.035f, 0.04f, x < 0 ? M.amber : M.red, 10);
  }
  upright(K, vec3(0, 0.42f, -0.34f), vec3(0.42f, 0.4f, 0.1f), 0.02f, M.light);                     // the dispenser's back unit
  raked(K, vec3(0, 0.6f, -0.14f), -0.6f, vec3(0.38f, 0.14f, 0.03f), 0.02f, M.dark);                // its hood
  upright(K, vec3(0, 0.56f, -0.05f), vec3(0.3f, 0.008f, 0.03f), 0.f, M.white);                     // its light under the hood
  K.shaft(vec3(0.28f, 0.34f, -0.24f), vec3(0.28f, 0.2f, -0.2f), 0.035f, 0.02f, M.dark, 6);          // the nozzle
  upright(K, vec3(-0.18f, 0.3f, -0.235f), vec3(0.12f, 0.08f, 0.006f), 0.f, M.green);              // its screen
  upright(K, vec3(0.28f, 0.03f, -0.18f), vec3(0.08f, 0.01f, 0.06f), 0.005f, M.light);              // the tray under the nozzle
}

void refinerUnit(Kit& K) {
  const Mat M(K);
  upright(K, vec3(0, -0.45f, 0), vec3(0.42f, 0.05f, 0.42f), 0.02f, M.dark);                        // the plinth
  K.shaft(vec3(0, -0.4f, 0), vec3(0, 0.22f, 0), 0.34f, 0.32f, M.light, 12);                       // the furnace drum
  for (float y : {-0.3f, 0.12f}) K.shaft(vec3(0, y, 0), vec3(0, y + 0.06f, 0), 0.355f, 0.355f, M.dark, 12);   // its hoops
  K.shaft(vec3(0, 0.22f, 0), vec3(0, 0.3f, 0), 0.32f, 0.12f, M.dark, 12);                          // its crown
  K.shaft(vec3(0, 0.3f, 0), vec3(0, 0.5f, 0), 0.1f, 0.24f, M.light, 8, false, true);                // the hopper funnel
  upright(K, vec3(0, -0.12f, 0.31f), vec3(0.14f, 0.1f, 0.04f), 0.02f, M.dark);                    // the window's frame
  upright(K, vec3(0, -0.12f, 0.345f), vec3(0.1f, 0.07f, 0.006f), 0.f, M.amber);                   // the melt glowing through it
  for (float x : {-0.18f, 0.18f}) K.shaft(vec3(x, 0.15f, -0.3f), vec3(x, -0.48f, -0.42f), 0.04f, 0.04f, M.dark, 6);   // pipes down the back
  upright(K, vec3(0.34f, 0.0f, 0.18f), vec3(0.05f, 0.12f, 0.08f), 0.01f, M.dark);                 // the panel on its side
  upright(K, vec3(0.392f, 0.04f, 0.18f), vec3(0.004f, 0.04f, 0.05f), 0.f, M.green);
}

void missionRadar(Kit& K) {   // on a wall at -z
  const Mat M(K);
  upright(K, vec3(0, 0.1f, -0.46f), vec3(0.38f, 0.36f, 0.04f), 0.02f, M.dark);                    // the housing
  K.shaft(vec3(0, 0.12f, -0.42f), vec3(0, 0.12f, -0.4f), 0.28f, 0.28f, M.light, 16);              // the screen's bezel (lying along z)
  K.shaft(vec3(0, 0.12f, -0.4f), vec3(0, 0.12f, -0.395f), 0.25f, 0.25f, M.screen, 16);           // the dark screen
  for (float r : {0.08f, 0.16f, 0.24f}) {   // its range rings: thin lit bands round the middle
    for (int k = 0; k < 16; k++) {
      const float a0 = (float)k / 16.f * 6.2832f, a1 = (float)(k + 1) / 16.f * 6.2832f;
      const vec3 p0(std::cos(a0) * r, 0.12f + std::sin(a0) * r, -0.392f), p1(std::cos(a1) * r, 0.12f + std::sin(a1) * r, -0.392f);
      const vec3 q0(std::cos(a0) * (r - 0.008f), 0.12f + std::sin(a0) * (r - 0.008f), -0.392f), q1(std::cos(a1) * (r - 0.008f), 0.12f + std::sin(a1) * (r - 0.008f), -0.392f);
      K.quad(q0, q1, p1, p0, M.green, Z);
    }
  }
  K.quad(vec3(0, 0.12f, -0.391f), vec3(0.2f, 0.25f, -0.391f), vec3(0.23f, 0.2f, -0.391f), vec3(0.01f, 0.115f, -0.391f), M.green, Z);   // the sweep
  for (const vec2 c : {vec2(-0.12f, 0.2f), vec2(0.1f, 0.02f), vec2(0.15f, 0.22f)}) upright(K, vec3(c.x, c.y, -0.39f), vec3(0.012f, 0.012f, 0.002f), 0.f, M.amber);   // contacts
  for (int i = 0; i < 4; i++) upright(K, vec3(-0.27f + 0.18f * (float)i, -0.2f, -0.415f), vec3(0.05f, 0.025f, 0.012f), 0.005f, i == 1 ? M.amber : M.light);   // its keys
}

void miniPortal(Kit& K) {
  const Mat M(K);
  K.shaft(vec3(0, -0.5f, 0), vec3(0, -0.42f, 0), 0.47f, 0.45f, M.dark, 12);                       // the plinth
  K.shaft(vec3(0, -0.42f, 0), vec3(0, -0.4f, 0), 0.38f, 0.38f, M.azure, 12);                      // the lit floor ring
  K.shaft(vec3(0, -0.4f, 0), vec3(0, -0.395f, 0), 0.3f, 0.3f, M.light, 12);                       // the pad inside it
  for (int i = 0; i < 3; i++) {   // three posts
    const float a = (float)i * 2.0944f + 0.5236f;
    K.shaft(vec3(std::cos(a) * 0.41f, -0.42f, std::sin(a) * 0.41f), vec3(std::cos(a) * 0.41f, 1.0f, std::sin(a) * 0.41f), 0.045f, 0.04f, M.light, 6);
  }
  K.shaft(vec3(0, 1.0f, 0), vec3(0, 1.08f, 0), 0.47f, 0.47f, M.dark, 12);                          // the crown ring
  K.shaft(vec3(0, 0.98f, 0), vec3(0, 1.0f, 0), 0.38f, 0.38f, M.azure, 12);                        // its light
  const int glass = K.paint(glassP(voxRGBA(150, 200, 230)));
  K.shaft(vec3(0, -0.39f, 0), vec3(0, 0.98f, 0), 0.39f, 0.39f, glass, 12, false, false);          // the glass tube
}

void holoShelf(Kit& K) {
  const Mat M(K);
  upright(K, vec3(0, -0.45f, 0), vec3(0.42f, 0.05f, 0.34f), 0.02f, M.dark);                       // the foot
  for (float x : {-0.36f, 0.36f}) upright(K, vec3(x, 0.15f, -0.22f), vec3(0.04f, 0.58f, 0.05f), 0.012f, M.light);   // its uprights
  for (int i = 0; i < 3; i++) {   // three trays raked toward you, a lit edge and a part's outline floating over each
    const float y = -0.25f + 0.34f * (float)i;
    raked(K, vec3(0, y, 0.0f), -1.2f, vec3(0.4f, 0.16f, 0.02f), 0.01f, M.dark);
    upright(K, vec3(0, y - 0.04f, 0.16f), vec3(0.38f, 0.01f, 0.012f), 0.f, M.azure);
    for (int k = 0; k < 3; k++) {
      const float x = -0.24f + 0.24f * (float)k, h = 0.045f + 0.015f * (float)((i + k) % 3);
      for (float sx : {-1.f, 1.f}) upright(K, vec3(x + sx * h, y + 0.1f, 0.0f), vec3(0.004f, h, 0.004f), 0.f, M.azure);
      for (float sy : {-1.f, 1.f}) upright(K, vec3(x, y + 0.1f + sy * h, 0.0f), vec3(h, 0.004f, 0.004f), 0.f, M.azure);
    }
  }
  upright(K, vec3(0, 0.76f, -0.2f), vec3(0.4f, 0.03f, 0.06f), 0.01f, M.dark);                    // its crown
  upright(K, vec3(0, 0.74f, -0.14f), vec3(0.3f, 0.008f, 0.01f), 0.f, M.amber);
}

void paintRack(Kit& K) {
  const Mat M(K);
  for (float x : {-0.42f, 0.42f}) upright(K, vec3(x, 0.15f, -0.3f), vec3(0.035f, 0.65f, 0.035f), 0.01f, M.light);   // its uprights
  for (float y : {-0.46f, 0.02f, 0.5f}) upright(K, vec3(0, y, -0.18f), vec3(0.46f, 0.025f, 0.26f), 0.01f, M.dark);  // three shelves
  const int bands[6] = {M.redc, M.ochre, M.teal, M.redc, M.teal, M.ochre};
  for (int i = 0; i < 6; i++) {   // paint drums, two shelves of three, each banded in its colour
    const float x = -0.28f + 0.28f * (float)(i % 3), y = i < 3 ? -0.435f : 0.045f;
    K.shaft(vec3(x, y, -0.16f), vec3(x, y + 0.3f, -0.16f), 0.11f, 0.11f, M.light, 8);
    K.shaft(vec3(x, y + 0.1f, -0.16f), vec3(x, y + 0.2f, -0.16f), 0.115f, 0.115f, bands[i], 8);
    K.shaft(vec3(x, y + 0.3f, -0.16f), vec3(x, y + 0.32f, -0.16f), 0.08f, 0.08f, M.dark, 8);
  }
  K.shaft(vec3(0.42f, 0.7f, -0.2f), vec3(0.42f, 0.7f, 0.05f), 0.02f, 0.02f, M.dark, 5);                    // the hose's hook
  for (int k = 0; k < 6; k++) {   // its coiled hose
    const float a0 = (float)k / 6.f * 6.2832f, a1 = (float)(k + 1) / 6.f * 6.2832f;
    K.shaft(vec3(0.42f, 0.55f + std::sin(a0) * 0.12f, -0.05f + std::cos(a0) * 0.12f), vec3(0.42f, 0.55f + std::sin(a1) * 0.12f, -0.05f + std::cos(a1) * 0.12f), 0.018f, 0.018f, M.twill, 4);
  }
  const int sw[4] = {M.red, M.amber, M.azure, M.green};
  for (int i = 0; i < 4; i++) upright(K, vec3(-0.27f + 0.18f * (float)i, 0.62f, 0.09f), vec3(0.07f, 0.05f, 0.006f), 0.f, sw[i]);   // a lit swatch strip
  upright(K, vec3(0, 0.62f, 0.075f), vec3(0.4f, 0.075f, 0.01f), 0.005f, M.dark);
}

} // namespace

void paintRackP(Kit& K) { paintRack(K); }
void holoShelfP(Kit& K) { holoShelf(K); }
// the mission radar's screen: the system map (kind 3) over its round screen's face
const std::vector<dq::PropScreen>& radarScreens() {
  static const std::vector<dq::PropScreen> S = {{vec3(0, 0.12f, -0.388f), X * 0.2f, Y * 0.2f, 3}};
  return S;
}
void mediPodP(Kit& K) { mediPod(K); }
void wasteUnitP(Kit& K) { wasteUnit(K); }
void livingWallP(Kit& K) { livingWall(K); }
void cargoRackP(Kit& K) { cargoRack(K); }
void maintBenchP(Kit& K) { maintBench(K); }
void nutritionUnitP(Kit& K) { nutritionUnit(K); }
void refinerUnitP(Kit& K) { refinerUnit(K); }
void missionRadarP(Kit& K) { missionRadar(K); }
void miniPortalP(Kit& K) { miniPortal(K); }

} // namespace dq::prop
