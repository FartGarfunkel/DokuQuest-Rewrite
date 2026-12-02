// assets/prop_air.cpp — the air line's props (sim/air_lines.h; tools/port/oxygen_tethers.py), low-poly and painted from the
// DokuQuest Base pack's own blocks (its iron, copper, grates and bars, a patch of each sized to the part it covers, so the
// texel density stays the pack's); only the lights are a colour, and the glass. Model space as every prop: one block across,
// the floor at y = -0.5, the back toward -z (you stand at +z to use one).
//   tether_post      a stake on three splayed feet, a slim copper mast, a steel collar with the line's cord wound round it,
//                    and its lamp at the top in a little cage under a cap: the lens is glass, lit by the air line's layer
//                    (render/air_line_layer.cpp: steady blue while it carries air, a slow red blink when it's cut)
//   oxygenator       a steel cabinet on a stone plinth, a fan behind a grille on its face, a gauge and two lamps; two
//                    copper tanks standing on it, piped to it; between them the outlet the posts' cords take the air from,
//                    with its hand wheel. Idle: its lamps dark glass
//   oxygenator_on    the same running: its lamps lit green and blue, a lit band under the gauge
#include "assets/prop_parts.h"
#include "assets/prop_lowpoly.h"
#include "assets/tileset.h"
#include <cmath>

namespace dq::prop {

using namespace lpi;

namespace {

// the pack's paints for the air line: each a patch of a pack block (16-pixel units)
struct AirMat {
  int iron, ironSmall, copper, copperSmall, rod, grate, stone, bars, dark, cord, wheel;
  explicit AirMat(Kit& K)
      : iron(tilePaint(K, "iron_block", FULL, voxRGBA(170, 174, 180))),
        ironSmall(tilePaint(K, "iron_block", vec4(4, 4, 12, 12), voxRGBA(150, 156, 164))),
        copper(tilePaint(K, "copper_block", vec4(2, 2, 14, 14), voxRGBA(196, 110, 70))),
        copperSmall(tilePaint(K, "cut_copper", vec4(1, 1, 7, 7), voxRGBA(196, 110, 70))),
        rod(tilePaint(K, "lightning_rod", vec4(0, 0, 1.5f, 16), voxRGBA(214, 130, 70))),
        grate(tilePaint(K, "iron_trapdoor", FULL, voxRGBA(60, 64, 70))),
        stone(tilePaint(K, "smooth_stone", FULL, voxRGBA(150, 150, 150))),
        bars(tilePaint(K, "iron_bars", vec4(1, 0, 3, 16), voxRGBA(60, 62, 66))),
        dark(tilePaint(K, "anvil", vec4(2, 2, 14, 14), voxRGBA(60, 62, 66))),
        cord(tilePaint(K, "light_gray_wool", vec4(0, 0, 8, 8), voxRGBA(170, 170, 170))),
        wheel(tilePaint(K, "red_concrete", vec4(0, 0, 6, 6), voxRGBA(160, 40, 36))) {}
};

void tetherPost(Kit& K) {
  const AirMat M(K);
  const int lens = K.paint(glassP(voxRGBA(150, 210, 240)));
  // three splayed feet driven into the ground, and the stake's hub over them
  for (int i = 0; i < 3; i++) {
    const float a = i * 2.0944f + 0.5f;
    K.shaft(vec3(0, -0.36f, 0), vec3(std::cos(a) * 0.25f, -0.48f, std::sin(a) * 0.25f), 0.028f, 0.018f, M.ironSmall, 4, false, true);
  }
  K.shaft(vec3(0, -0.42f, 0), vec3(0, -0.32f, 0), 0.06f, 0.05f, M.copperSmall, 6);
  // the mast
  K.shaft(vec3(0, -0.32f, 0), vec3(0, 0.27f, 0), 0.032f, 0.026f, M.rod, 6, false, false);
  // the collar, the line's cord wound round it, a cleat each side
  K.shaft(vec3(0, -0.06f, 0), vec3(0, 0.06f, 0), 0.07f, 0.07f, M.ironSmall, 6);
  for (int t = 0; t < 2; t++) K.shaft(vec3(0, -0.04f + t * 0.05f, 0), vec3(0, 0.f + t * 0.05f, 0), 0.085f, 0.085f, M.cord, 6, false, false);
  for (float s : {-1.f, 1.f}) upright(K, vec3(0.1f * s, 0.08f, 0), vec3(0.035f, 0.012f, 0.012f), 0.f, M.copperSmall);
  // the lamp: its base, the glass lens, four bars of a cage round it, the cap
  K.shaft(vec3(0, 0.27f, 0), vec3(0, 0.31f, 0), 0.07f, 0.07f, M.copperSmall, 6);
  K.shaft(vec3(0, 0.31f, 0), vec3(0, 0.43f, 0), 0.05f, 0.05f, lens, 6, false, false);
  for (int i = 0; i < 4; i++) {
    const float a = i * 1.5708f + 0.785f;
    const vec3 o(std::cos(a) * 0.062f, 0, std::sin(a) * 0.062f);
    K.shaft(o + vec3(0, 0.31f, 0), o + vec3(0, 0.44f, 0), 0.008f, 0.008f, M.bars, 3, false, false);
  }
  K.shaft(vec3(0, 0.43f, 0), vec3(0, 0.47f, 0), 0.075f, 0.06f, M.ironSmall, 6);
  K.shaft(vec3(0, 0.47f, 0), vec3(0, 0.5f, 0), 0.02f, 0.012f, M.ironSmall, 4);
}

void oxygenator(Kit& K, bool on) {
  const AirMat M(K);
  const int green = on ? K.paint(glowP(voxRGBA(107, 255, 138))) : K.paint(glassP(voxRGBA(30, 70, 40)));
  const int blue = on ? K.paint(glowP(voxRGBA(143, 214, 255))) : K.paint(glassP(voxRGBA(30, 50, 70)));
  const int dial = K.paint(glassP(voxRGBA(220, 230, 236)));
  upright(K, vec3(0, -0.47f, 0), vec3(0.47f, 0.03f, 0.47f), 0.01f, M.stone);                            // the plinth
  pbox(K, vec3(0, -0.17f, 0.02f), X, Y, Z, vec3(0.42f, 0.27f, 0.36f), M.iron, M.iron, M.iron);            // the cabinet (front 0.38, top 0.1)
  // the fan behind a grille on its face, its hub
  upright(K, vec3(-0.12f, -0.2f, 0.385f), vec3(0.2f, 0.2f, 0.008f), 0.004f, M.grate);
  K.shaft(vec3(-0.12f, -0.2f, 0.39f), vec3(-0.12f, -0.2f, 0.405f), 0.04f, 0.035f, M.ironSmall, 8);
  // the gauge, its two lamps and (running) the lit band under it
  K.shaft(vec3(0.27f, -0.02f, 0.38f), vec3(0.27f, -0.02f, 0.4f), 0.07f, 0.07f, M.dark, 10);
  K.shaft(vec3(0.27f, -0.02f, 0.4f), vec3(0.27f, -0.02f, 0.405f), 0.055f, 0.055f, dial, 10, false, true);
  upright(K, vec3(0.27f, -0.01f, 0.41f), vec3(0.004f, 0.04f, 0.003f), 0.f, M.dark);                      // the needle
  for (int i = 0; i < 2; i++) K.shaft(vec3(0.22f + i * 0.1f, -0.17f, 0.38f), vec3(0.22f + i * 0.1f, -0.17f, 0.4f), 0.022f, 0.022f, i ? blue : green, 6);
  upright(K, vec3(0.27f, -0.27f, 0.385f), vec3(0.09f, 0.015f, 0.006f), 0.f, on ? blue : M.dark);
  // the two tanks on top, domed, a band round each; the pipes from them into the cabinet
  for (float x : {-0.22f, 0.22f}) {
    K.shaft(vec3(x, 0.1f, -0.1f), vec3(x, 0.36f, -0.1f), 0.15f, 0.15f, M.copper, 10, false, false);
    K.ball(vec3(x, 0.36f, -0.1f), vec3(0.15f, 0.08f, 0.15f), M.copper, 2, 10);
    K.shaft(vec3(x, 0.17f, -0.1f), vec3(x, 0.21f, -0.1f), 0.155f, 0.155f, M.ironSmall, 10, false, false);
    K.shaft(vec3(x, 0.44f, -0.1f), vec3(x * 0.4f, 0.4f, 0.02f), 0.02f, 0.02f, M.rod, 5);
  }
  // the outlet the line takes its air from, its hand wheel
  K.shaft(vec3(0, 0.1f, 0.02f), vec3(0, 0.45f, 0.02f), 0.035f, 0.03f, M.rod, 6);
  K.shaft(vec3(0, 0.4f, 0.02f), vec3(0, 0.42f, 0.02f), 0.075f, 0.075f, M.wheel, 8);
  K.shaft(vec3(0, 0.45f, 0.02f), vec3(0, 0.49f, 0.02f), 0.045f, 0.035f, M.ironSmall, 6);
}

} // namespace

void tetherPostP(Kit& K) { tetherPost(K); }
void oxygenatorP(Kit& K) { oxygenator(K, false); }
void oxygenatorOnP(Kit& K) { oxygenator(K, true); }

} // namespace dq::prop
