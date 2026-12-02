// assets/prop_tool_bench.cpp — the upgrade bench (sim/tool_bench.h): a low workbench of the ship kit's dark plate on four
// legs with a shelf under, a rubber mat on its top where the multitool is laid (render/prop_layer.cpp draws what lies on
// it), a vice at the mat's back, five sockets lit along its front edge, a pegboard riser at its back with a small lit
// screen and a lamp on an arm leaning out over the mat. Painted from the ship kit's own pictures, like the fabricator.
#include "assets/prop_parts.h"

namespace dq::prop {

using namespace lpi;

void toolBenchP(Kit& K) {
  const Mat M(K);
  const int pegs = tilePaint(K, "sk_skin_upper_m", FULL, voxRGBA(70, 78, 88), 0.85f);
  pbox(K, vec3(0, 0.335f, 0), X, Y, Z, vec3(0.48f, 0.035f, 0.44f), M.dark, M.light);                // the top
  upright(K, vec3(0, 0.374f, 0.04f), vec3(0.36f, 0.004f, 0.28f), 0.f, M.twill);                      // the mat
  for (float x : {-0.42f, 0.42f}) for (float z : {-0.37f, 0.37f})
    upright(K, vec3(x, -0.1f, z), vec3(0.04f, 0.4f, 0.04f), 0.f, M.dark);                         // the legs
  upright(K, vec3(0, -0.32f, 0), vec3(0.42f, 0.02f, 0.37f), 0.f, M.light);                        // the shelf under
  pbox(K, vec3(0, 0.22f, 0.36f), X, Y, Z, vec3(0.3f, 0.07f, 0.05f), M.dark, M.dark, M.light);        // the drawer
  upright(K, vec3(0, 0.22f, 0.415f), vec3(0.08f, 0.012f, 0.012f), 0.004f, M.ochre);                   // its handle
  for (int i = 0; i < 5; i++) {   // the sockets along the front edge, lit
    const float x = -0.24f + 0.12f * i;
    upright(K, vec3(x, 0.372f, 0.38f), vec3(0.04f, 0.006f, 0.025f), 0.f, M.twill);
    upright(K, vec3(x, 0.379f, 0.38f), vec3(0.012f, 0.002f, 0.008f), 0.f, M.azure);
  }
  for (float x : {-0.09f, 0.09f}) upright(K, vec3(x, 0.415f, -0.24f), vec3(0.035f, 0.04f, 0.03f), 0.f, M.light);   // the vice's jaws
  upright(K, vec3(0, 0.39f, -0.3f), vec3(0.14f, 0.014f, 0.03f), 0.004f, M.dark);                      // its screw bar
  pbox(K, vec3(0, 0.62f, -0.41f), X, Y, Z, vec3(0.46f, 0.22f, 0.025f), M.dark, M.dark, pegs);         // the pegboard riser
  for (float x : {-0.3f, -0.18f, 0.08f}) upright(K, vec3(x, 0.66f, -0.37f), vec3(0.012f, 0.06f, 0.012f), 0.f, M.light);   // tools hung on it
  upright(K, vec3(0.28f, 0.66f, -0.38f), vec3(0.12f, 0.08f, 0.012f), 0.f, M.dark);                  // the screen
  upright(K, vec3(0.28f, 0.66f, -0.366f), vec3(0.1f, 0.06f, 0.002f), 0.f, M.screen);
  upright(K, vec3(0.28f, 0.68f, -0.364f), vec3(0.07f, 0.008f, 0.001f), 0.f, M.azure);
  upright(K, vec3(0.25f, 0.64f, -0.364f), vec3(0.04f, 0.008f, 0.001f), 0.f, M.green);
  K.shaft(vec3(-0.38f, 0.8f, -0.38f), vec3(-0.3f, 0.86f, -0.1f), 0.015f, 0.015f, M.dark, 5);           // the lamp's arm
  K.shaft(vec3(-0.3f, 0.86f, -0.1f), vec3(-0.26f, 0.78f, 0.02f), 0.015f, 0.015f, M.dark, 5);
  K.shaft(vec3(-0.26f, 0.8f, 0.02f), vec3(-0.24f, 0.74f, 0.05f), 0.05f, 0.07f, M.light, 8);            // its shade
  K.ball(vec3(-0.24f, 0.735f, 0.05f), vec3(0.04f, 0.015f, 0.04f), M.amber, 2, 8);                     // its light
}

} // namespace dq::prop
