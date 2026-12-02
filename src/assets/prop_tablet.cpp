// assets/prop_tablet.cpp — the tablet the menus are held up on (docs/superpowers/specs/2026-12-01-tablet-inventory-design.md),
// "prop:menu_tablet": a chunky handheld in the game's low-poly look, painted from the game's own pictures (the ship's skin
// panels, tools/port/ship_skin_paint.py, in the Base pack's hand), never flat but for its lights:
//   a light steel case with chamfered edges, a dark lip round the screen, thick grips down both sides where your hands
//   hold it, a camera eye at the top left lit cyan, an amber status lamp at the top right, two buttons on its top edge.
// Its screen is not in the model: the glass (render/tablet_glass.h) is drawn over the hole the lip frames, with the menus
// on it and the world through it. Model space: the screen toward +z, x across, y up; the case 1.0 wide, 0.66 tall;
// the screen inside the lip ±TABLET_SCREEN_W/2 by ±TABLET_SCREEN_H/2 at z = TABLET_SCREEN_Z.
#include "assets/prop_parts.h"
#include "assets/tablet_model.h"

namespace dq::prop {

using namespace lpi;

void menuTablet(Kit& K) {
  const vec3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);
  const vec4 FULL(0, 0, 16, 16);
  const int light = tilePaint(K, "sk_skin_light", FULL, voxRGBA(150, 157, 164)), lightE = tilePaint(K, "sk_skin_light", vec4(0, 0, 8, 8), voxRGBA(150, 157, 164), 0.9f);
  const int dark = tilePaint(K, "sk_skin_dark", FULL, voxRGBA(43, 48, 54)), grip = tilePaint(K, "sk_skin_twill", FULL, voxRGBA(30, 33, 37));
  const int metal = tilePaint(K, "sk_metal_dark", FULL, voxRGBA(60, 66, 72));
  const int amber = K.paint(glowP(voxRGBA(255, 178, 80)));
  const float hw = TABLET_CASE_W * 0.5f, hh = TABLET_CASE_H * 0.5f, sw = TABLET_SCREEN_W * 0.5f, sh = TABLET_SCREEN_H * 0.5f;
  // the case: a slab, its edges chamfered
  K.box(vec3(0, 0, -0.005f), X, Y, Z, vec3(hw - 0.02f, hh, 0.032f), 0.035f, light, lightE);
  // the lip round the screen: four dark bars standing proud of the face
  const float lip = 0.022f, lz = 0.036f, lt = 0.011f;
  K.box(vec3(0, sh + lip * 0.5f, lz), X, Y, Z, vec3(sw + lip, lip * 0.5f, lt), 0.006f, dark);
  K.box(vec3(0, -sh - lip * 0.5f, lz), X, Y, Z, vec3(sw + lip, lip * 0.5f, lt), 0.006f, dark);
  K.box(vec3(-sw - lip * 0.5f, 0, lz), X, Y, Z, vec3(lip * 0.5f, sh, lt), 0.006f, dark);
  K.box(vec3(sw + lip * 0.5f, 0, lz), X, Y, Z, vec3(lip * 0.5f, sh, lt), 0.006f, dark);
  // the grips: thick, down both sides, rounder than the case (where the hands close round it)
  for (float s : {-1.f, 1.f}) {
    K.box(vec3(s * (hw - 0.035f), 0, 0), X, Y, Z, vec3(0.05f, hh * 0.78f, 0.05f), 0.03f, grip, grip);
    K.box(vec3(s * (hw - 0.035f), hh * 0.8f, -0.004f), X, Y, Z, vec3(0.042f, 0.05f, 0.04f), 0.02f, metal);   // its steel caps
    K.box(vec3(s * (hw - 0.035f), -hh * 0.8f, -0.004f), X, Y, Z, vec3(0.042f, 0.05f, 0.04f), 0.02f, metal);
  }
  // the camera eye at the top left, the status lamp at the top right (lights: the only flat colours)
  K.box(vec3(-sw + 0.03f, sh + lip + 0.018f, 0.034f), X, Y, Z, vec3(0.026f, 0.018f, 0.008f), 0.008f, dark);
  K.cabochon(vec3(-sw + 0.03f, sh + lip + 0.018f, 0.042f), Z, 0.013f, 0.006f, voxRGBA(110, 225, 255), true);
  K.box(vec3(sw - 0.03f, sh + lip + 0.018f, 0.04f), X, Y, Z, vec3(0.014f, 0.007f, 0.005f), 0.003f, amber);
  // two buttons on the top edge
  for (float x : {0.12f, 0.2f}) K.box(vec3(x, hh + 0.006f, 0), X, Y, Z, vec3(0.03f, 0.01f, 0.014f), 0.006f, metal);
}

} // namespace dq::prop
