// assets/prop_rift.cpp — the fragment trail's fitting aboard: the Rift Compass panel (sim/trail.h), on a wall at -z. A
// mounting plate in the ship's dark skin, a round bezel of rift stone, the dial's face of rift crystal behind its glass,
// a ring of ten pip studs, four bolts. Its needle and pips are live (render/trail_layer.cpp draws them over the face).
#include "assets/prop_parts.h"
#include <cmath>

namespace dq::prop {
using namespace lpi;

void riftCompassPanel(Kit& K) {
  const Mat M(K);
  const int stone = tilePaint(K, "rift_pillar_stone", FULL, voxRGBA(70, 48, 98)), crystal = tilePaint(K, "rift_formation", FULL, voxRGBA(170, 110, 240), 0.8f);
  const int glow = K.paint(glowP(voxRGBA(150, 90, 230)));
  upright(K, vec3(0, 0.04f, -0.47f), vec3(0.36f, 0.36f, 0.03f), 0.02f, M.dark);                          // the mounting plate
  K.shaft(vec3(0, 0.04f, -0.45f), vec3(0, 0.04f, -0.39f), 0.34f, 0.32f, stone, 16);                    // the bezel
  K.shaft(vec3(0, 0.04f, -0.39f), vec3(0, 0.04f, -0.375f), 0.3f, 0.29f, crystal, 16);                  // the dial's face
  K.shaft(vec3(0, 0.04f, -0.392f), vec3(0, 0.04f, -0.37f), 0.33f, 0.33f, M.light, 16, false, true, 0.3f, 0.3f);   // its rim
  K.shaft(vec3(0, 0.04f, -0.375f), vec3(0, 0.04f, -0.36f), 0.035f, 0.03f, glow, 8);                    // the socket at its heart
  for (int i = 0; i < 4; i++) {                                                                        // the bolts at its corners
    const float x = i % 2 ? 0.3f : -0.3f, y = 0.04f + (i / 2 ? 0.3f : -0.3f);
    K.shaft(vec3(x, y, -0.44f), vec3(x, y, -0.425f), 0.025f, 0.02f, M.light, 6);
  }
  K.shaft(vec3(0, 0.36f, -0.45f), vec3(0, 0.42f, -0.45f), 0.03f, 0.03f, stone, 6);                    // a hood over it, a little glow under
  upright(K, vec3(0, 0.41f, -0.42f), vec3(0.16f, 0.015f, 0.05f), 0.01f, M.dark);
  upright(K, vec3(0, 0.395f, -0.4f), vec3(0.12f, 0.006f, 0.03f), 0.f, glow);
}

} // namespace dq::prop
