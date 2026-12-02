// assets/item_lowpoly_planet.cpp — the gadgets for the other worlds (tools/port/planet_life.py, sim/planet_tools.cpp), in
// planes like the space kit's things in hand (assets/item_lowpoly_space.cpp; an item's "spaceModel" names its shape), each
// painted from the DokuQuest Base pack's own pictures of what it's made of (iron, copper, glass, leather), lit parts aglow:
//   surveyor  the survey scanner: a grip under a body of iron, a round glass eye on its face ringed with copper, a lit strip
//   shaper    the terrain shaper: a chunky iron body on a leather-wrapped grip, copper coils round its barrel, a glowing
//             emitter at its mouth
//   tap       the vent tap: an iron canister with a copper collar, a valve and a nozzle on its top
#include "assets/item_lowpoly.h"
#include "assets/item_lowpoly_kit.h"
#include "assets/tileset.h"

namespace dq {

using namespace lpi;

namespace {
int tileOr(const TileSet& ts, const char* a, const char* b) {
  auto it = ts.index.find(a); if (it != ts.index.end()) return it->second;
  it = ts.index.find(b); return it != ts.index.end() ? it->second : 0;
}
}

// (assets/item_lowpoly_space.cpp asks for the shapes it doesn't know)
bool buildPlanetGadget(const std::string& k, const TileSet& ts, Kit& K) {
  const int iron = K.paint(tileP(tileOr(ts, "iron_block", "stone"), vec4(4, 4, 28, 28)));
  const int ironD = K.paint(tileP(tileOr(ts, "iron_block", "stone"), vec4(4, 4, 28, 28), 0.7f));
  const int copper = K.paint(tileP(tileOr(ts, "copper_block", "cut_copper"), vec4(6, 6, 26, 26)));
  const int leather = K.paint(tileP(tileOr(ts, "leather", "brown_wool"), vec4(5, 5, 9, 9)));
  if (k == "surveyor") {
    const int glass = K.paint(glassP(voxRGBA(150, 210, 235))), lit = K.paint(glowP(voxRGBA(110, 235, 210)));
    K.box(diag(0.2f), DU, DV, DZ, vec3(0.16f, 0.06f, 0.05f), 0.02f, leather, ironD);                 // the grip
    K.box(diag(0.52f), DU, DV, DZ, vec3(0.2f, 0.15f, 0.08f), 0.035f, iron, ironD);                  // the body
    K.shaft(diag(0.58f, 0, 0.07f), diag(0.58f, 0, 0.12f), 0.11f, 0.11f, copper, 10);                // the eye's ring
    K.ball(diag(0.58f, 0, 0.12f), vec3(0.085f, 0.085f, 0.04f), glass, 3, 10, vec3(0, 0, 1));        // the glass eye
    K.box(diag(0.36f, 0.1f, 0.081f), DU, DV, DZ, vec3(0.05f, 0.012f, 0.006f), 0.004f, lit);         // the lit strip
    K.shaft(diag(0.72f, 0.12f), diag(0.86f, 0.12f), 0.014f, 0.01f, ironD, 5);                       // its aerial
    return true;
  }
  if (k == "shaper") {
    const int glow = K.paint(glowP(voxRGBA(255, 170, 70)));
    K.box(diag(0.16f, 0.08f), DU, DV, DZ, vec3(0.14f, 0.055f, 0.05f), 0.02f, leather, ironD);       // the grip
    K.box(diag(0.42f), DU, DV, DZ, vec3(0.16f, 0.11f, 0.075f), 0.03f, iron, ironD);                  // the body
    K.shaft(diag(0.5f), diag(0.86f), 0.065f, 0.055f, ironD, 8);                                      // the barrel
    for (float u : {0.6f, 0.68f, 0.76f}) K.shaft(diag(u - 0.025f), diag(u + 0.025f), 0.085f, 0.085f, copper, 8);   // its coils
    K.shaft(diag(0.86f), diag(0.92f), 0.07f, 0.08f, copper, 8);                                      // the mouth
    K.ball(diag(0.92f), vec3(0.055f), glow, 3, 8);                                                   // the emitter
    return true;
  }
  if (k == "tap") {
    K.shaft(vec3(0, -0.34f, 0), vec3(0, 0.16f, 0), 0.15f, 0.15f, iron, 10);
    K.ball(vec3(0, 0.16f, 0), vec3(0.15f, 0.08f, 0.15f), iron, 3, 10);
    K.shaft(vec3(0, 0.0f, 0), vec3(0, 0.07f, 0), 0.155f, 0.155f, copper, 10);                       // the collar
    K.shaft(vec3(0, 0.22f, 0), vec3(0, 0.34f, 0), 0.04f, 0.04f, ironD, 6);                          // the valve's stem
    K.shaft(vec3(-0.09f, 0.3f, 0), vec3(0.09f, 0.3f, 0), 0.02f, 0.02f, copper, 5);                  // its handle
    K.shaft(vec3(0, 0.34f, 0), vec3(0.12f, 0.42f, 0), 0.025f, 0.018f, ironD, 6);                    // the nozzle
    return true;
  }
  return false;
}

} // namespace dq
