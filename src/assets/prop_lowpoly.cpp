// assets/prop_lowpoly.cpp — the low-poly props' builders (see prop_lowpoly.h). Each is chamfered boxes, tapered shafts and
// faceted balls from the low-poly kit, in flat colours from the ship kit's palette (docs/research/SHIP_KIT_NOTES.md 6.2),
// with glowing parts unlit. Model space: one block across (x, z -0.5..0.5), the floor at y = -0.5, the back toward -z;
// seated or standing at a fitting, you face +z.
//   captain_seat   the helm: a pedestal, a padded seat and a high raked back with its headrest, armrests, the flight
//                  stick under the right hand and the throttle under the left, lit tips, azure trim down the back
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

struct Builder { void (*fn)(Kit&); size_t budget; };
const std::map<std::string, Builder>& builders() {
  static const std::map<std::string, Builder> B = {
      {"captain_seat", {captainSeat, 600}},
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
