// assets/item_lowpoly_space.cpp — the space kit's things in hand, in planes like the low-poly tools (assets/item_lowpoly.h):
// built from their shapes and colours alone, no picture under them, so they look the same in either look. An item with
// "spaceModel" in its definition (tools/port/space_ship.py) is built here:
//   beacon    a hand transmitter: a chamfered grey body, a lit screen and two buttons on its face, an aerial with a lit tip
//   coupling  a copper housing: a drum between two bolted flanges
//   lens      the teleporter's focus: a pale glowing lens in a brass ring
//   seal      a pressure seal: a black gasket ring round a steel collar
//   coil      the cargo beam's coil: copper windings on an iron core, its leads out of one end
//   core      the drive core: a glowing heart in a cage of four bars between two plates
//   valve     the fuel tank's valve: a pipe stub, a red hand wheel on four spokes
//   scrap     torn plating: two bent plates, a rusted edge
//   module    a ship part (sim/ship_builder.h): a short ribbed hull section on its bolted mounting flange, a hazard band, its
//             status light lit, its fore end capped
#include "assets/item_lowpoly.h"
#include "assets/item_lowpoly_kit.h"
#include "core/registry.h"

namespace dq {

using namespace lpi;

namespace {

std::string spaceKind(const std::string& key) {
  const ItemDef* d = reg().item(key);
  return d && d->props.contains("spaceModel") && d->props["spaceModel"].is_string() ? d->props["spaceModel"].get<std::string>() : std::string();
}

// a ring round the z axis (or any axis frame): n stations round a circle of radius R, each a small section r
void ring(Kit& K, vec3 c, vec3 A, vec3 B, float R, float ra, float rd, int paint, int n = 12, int sides = 6) {
  std::vector<Sec> S; std::vector<int> seg;
  for (int i = 0; i <= n; i++) {
    const float a = TAU * i / n;
    const vec3 rad = A * std::cos(a) + B * std::sin(a), tan = -A * std::sin(a) + B * std::cos(a);
    Sec s; s.c = c + rad * R; s.a = rad; s.d = glm::normalize(glm::cross(A, B)); s.pts = ngon(sides, ra, rd, PI / sides); s.t = (float)i / n;
    (void)tan;
    S.push_back(s); seg.push_back(paint);
  }
  seg.pop_back();
  K.loft(S, seg, false, false);
}

void beacon(Kit& K) {
  const int body = K.paint(flatP(voxRGBA(150, 156, 164))), edge = K.paint(flatP(voxRGBA(96, 102, 112))), dark = K.paint(flatP(voxRGBA(40, 44, 50)));
  const int screen = K.paint(glowP(voxRGBA(90, 220, 235))), red = K.paint(flatP(voxRGBA(200, 50, 40))), green = K.paint(flatP(voxRGBA(60, 190, 80)));
  const int tip = K.paint(glowP(voxRGBA(255, 190, 70)));
  K.box(diag(0.42f), DU, DV, DZ, vec3(0.3f, 0.12f, 0.065f), 0.03f, body, edge);
  K.box(diag(0.5f, 0, 0.066f), DU, DV, DZ, vec3(0.13f, 0.08f, 0.008f), 0.01f, screen);           // the screen
  K.box(diag(0.25f, -0.04f, 0.066f), DU, DV, DZ, vec3(0.025f, 0.025f, 0.012f), 0.008f, red);     // its buttons
  K.box(diag(0.25f, 0.04f, 0.066f), DU, DV, DZ, vec3(0.025f, 0.025f, 0.012f), 0.008f, green);
  K.box(diag(0.14f), DU, DV, DZ, vec3(0.03f, 0.1f, 0.055f), 0.015f, dark);                      // the grip's end
  K.shaft(diag(0.7f, 0.07f), diag(1.0f, 0.07f), 0.016f, 0.01f, dark, 5);                         // the aerial
  K.ball(diag(1.01f, 0.07f), vec3(0.03f), tip, 3, 6);
}

void coupling(Kit& K) {
  const int cu = K.paint(flatP(voxRGBA(196, 110, 70))), cuD = K.paint(flatP(voxRGBA(150, 80, 52))), bolt = K.paint(flatP(voxRGBA(170, 172, 176)));
  K.shaft(diag(0.22f), diag(0.78f), 0.15f, 0.15f, cu, 10);
  for (float u : {0.22f, 0.78f}) {
    K.shaft(diag(u - 0.04f), diag(u + 0.04f), 0.21f, 0.21f, cuD, 10);
    for (int i = 0; i < 6; i++) {   // the bolts round the flange
      const float a = TAU * i / 6;
      const vec3 at = diag(u, std::cos(a) * 0.17f, std::sin(a) * 0.17f);
      K.box(at, DU, DV, DZ, vec3(0.05f, 0.022f, 0.022f), 0.006f, bolt);
    }
  }
}

void lens(Kit& K) {
  const int brass = K.paint(flatP(voxRGBA(200, 160, 70))), brassD = K.paint(flatP(voxRGBA(150, 112, 44))), glass = K.paint(glowP(voxRGBA(170, 235, 250)));
  ring(K, vec3(0), vec3(1, 0, 0), vec3(0, 1, 0), 0.3f, 0.05f, 0.07f, brass, 16, 6);
  K.ball(vec3(0), vec3(0.27f, 0.27f, 0.06f), glass, 4, 12, vec3(0, 0, 1));
  K.box(vec3(0, -0.36f, 0), vec3(1, 0, 0), vec3(0, 1, 0), vec3(0, 0, 1), vec3(0.06f, 0.05f, 0.05f), 0.012f, brassD);   // its mount
}

void seal(Kit& K) {
  const int rubber = K.paint(flatP(voxRGBA(34, 34, 38))), steel = K.paint(flatP(voxRGBA(168, 174, 182))), steelD = K.paint(flatP(voxRGBA(120, 126, 134)));
  ring(K, vec3(0), vec3(1, 0, 0), vec3(0, 1, 0), 0.3f, 0.07f, 0.07f, rubber, 16, 6);
  ring(K, vec3(0), vec3(1, 0, 0), vec3(0, 1, 0), 0.19f, 0.04f, 0.06f, steel, 14, 4);
  for (int i = 0; i < 4; i++) {   // the clamps
    const float a = TAU * i / 4 + PI / 4;
    K.box(vec3(std::cos(a) * 0.3f, std::sin(a) * 0.3f, 0), vec3(std::cos(a), std::sin(a), 0), vec3(-std::sin(a), std::cos(a), 0), vec3(0, 0, 1),
          vec3(0.06f, 0.035f, 0.09f), 0.01f, steelD);
  }
}

void coil(Kit& K) {
  const int iron = K.paint(flatP(voxRGBA(110, 114, 120))), cu = K.paint(flatP(voxRGBA(206, 118, 72))), cuL = K.paint(flatP(voxRGBA(232, 150, 96)));
  K.shaft(diag(0.12f), diag(0.88f), 0.075f, 0.075f, iron, 8);
  for (int i = 0; i < 8; i++) {
    const float u = 0.22f + i * 0.08f;
    K.shaft(diag(u - 0.032f), diag(u + 0.032f), 0.14f, 0.14f, i % 2 ? cu : cuL, 10);
  }
  K.shaft(diag(0.88f, 0.05f), diag(1.0f, 0.1f), 0.014f, 0.014f, cu, 4);
  K.shaft(diag(0.88f, -0.05f), diag(1.0f, -0.1f), 0.014f, 0.014f, cu, 4);
}

void core(Kit& K) {
  const int heart = K.paint(glowP(voxRGBA(150, 120, 255))), plate = K.paint(flatP(voxRGBA(80, 84, 96))), bar = K.paint(flatP(voxRGBA(150, 156, 168)));
  K.ball(vec3(0), vec3(0.17f), heart, 4, 8);
  K.shaft(vec3(0, -0.33f, 0), vec3(0, -0.25f, 0), 0.26f, 0.26f, plate, 8);
  K.shaft(vec3(0, 0.25f, 0), vec3(0, 0.33f, 0), 0.26f, 0.26f, plate, 8);
  for (int i = 0; i < 4; i++) {
    const float a = TAU * i / 4 + PI / 4;
    K.shaft(vec3(std::cos(a) * 0.2f, -0.25f, std::sin(a) * 0.2f), vec3(std::cos(a) * 0.2f, 0.25f, std::sin(a) * 0.2f), 0.025f, 0.025f, bar, 5);
  }
}

void valve(Kit& K) {
  const int pipe = K.paint(flatP(voxRGBA(130, 134, 140))), pipeD = K.paint(flatP(voxRGBA(92, 96, 104))), wheel = K.paint(flatP(voxRGBA(190, 40, 36)));
  K.shaft(vec3(0, -0.4f, 0), vec3(0, 0.1f, 0), 0.1f, 0.1f, pipe, 8);
  K.shaft(vec3(0, -0.44f, 0), vec3(0, -0.36f, 0), 0.15f, 0.15f, pipeD, 8);
  K.shaft(vec3(0, 0.1f, 0), vec3(0, 0.22f, 0), 0.04f, 0.04f, pipeD, 6);
  ring(K, vec3(0, 0.24f, 0), vec3(1, 0, 0), vec3(0, 0, 1), 0.25f, 0.035f, 0.035f, wheel, 14, 5);
  for (int i = 0; i < 4; i++) {
    const float a = TAU * i / 4;
    K.shaft(vec3(0, 0.24f, 0), vec3(std::cos(a) * 0.24f, 0.24f, std::sin(a) * 0.24f), 0.02f, 0.02f, wheel, 4);
  }
}

void scrap(Kit& K) {
  const int plate = K.paint(flatP(voxRGBA(150, 154, 160))), plateD = K.paint(flatP(voxRGBA(108, 112, 118))), rust = K.paint(flatP(voxRGBA(146, 84, 46)));
  K.box(vec3(-0.12f, -0.05f, 0), glm::normalize(vec3(1, 0.25f, 0)), glm::normalize(vec3(-0.25f, 1, 0)), vec3(0, 0, 1), vec3(0.22f, 0.2f, 0.02f), 0.01f, plate, plateD);
  K.box(vec3(0.16f, 0.12f, 0.04f), glm::normalize(vec3(1, -0.4f, 0.5f)), glm::normalize(vec3(0.4f, 1, 0)), glm::normalize(vec3(-0.5f, 0, 1)), vec3(0.16f, 0.15f, 0.02f), 0.01f, plate, rust);
  K.box(vec3(-0.3f, -0.2f, 0.02f), vec3(1, 0, 0), vec3(0, 1, 0), vec3(0, 0, 1), vec3(0.05f, 0.08f, 0.025f), 0.01f, rust);
}

// a ship part, as it comes from the workshop or a wreck: a short hull section along the diagonal, eight-sided, ribbed, on a
// dark mounting flange bolted round, the hull's hazard band about it and its status light lit; its fore end capped
void module(Kit& K) {
  const int plate = K.paint(flatP(voxRGBA(150, 154, 160))), plateD = K.paint(flatP(voxRGBA(108, 112, 118))), dark = K.paint(flatP(voxRGBA(58, 60, 66)));
  const int band = K.paint(flatP(voxRGBA(222, 118, 40))), bolt = K.paint(flatP(voxRGBA(170, 172, 176))), lit = K.paint(glowP(voxRGBA(110, 220, 255)));
  const float ph = PI / 8;
  K.shaft(diag(0.16f), diag(0.7f), 0.2f, 0.2f, plate, 8, true, true, 0, 0, ph);                 // the section
  for (float u : {0.3f, 0.5f}) K.shaft(diag(u - 0.022f), diag(u + 0.022f), 0.22f, 0.22f, plateD, 8, true, true, 0, 0, ph);   // its ribs
  K.shaft(diag(0.38f), diag(0.42f), 0.208f, 0.208f, band, 8, true, true, 0, 0, ph);              // the hazard band
  K.shaft(diag(0.06f), diag(0.16f), 0.13f, 0.2f, plateD, 8, true, true, 0, 0, ph);               // the fore cap
  K.shaft(diag(0.7f), diag(0.78f), 0.26f, 0.26f, dark, 8, true, true, 0, 0, ph);                 // the mounting flange
  for (int i = 0; i < 8; i++) {                                                                  // its bolts
    const float a = TAU * (i + 0.5f) / 8;
    K.box(diag(0.79f, std::cos(a) * 0.22f, std::sin(a) * 0.22f), DU, DV, DZ, vec3(0.018f, 0.022f, 0.022f), 0.006f, bolt);
  }
  K.box(diag(0.6f, 0, 0.205f), DU, DV, DZ, vec3(0.035f, 0.035f, 0.012f), 0.006f, lit);            // the status light
}

// the packs' nozzles (packNozzles): the jetpack's two under its tanks, blowing down; the thruster pack's four at its
// corners, turned out
constexpr float JET_X = 0.15f, JET_Z = 0.1f, JET_TOP = -0.26f, JET_MOUTH = -0.42f, JET_R = 0.09f;
constexpr float THR_X = 0.3f, THR_Y = 0.32f, THR_Z = 0.05f, THR_LEN = 0.14f, THR_R = 0.065f;
vec3 thrusterOut(float x, float y) { return glm::normalize(vec3(x, y, 0.25f)); }

// the jetpack: two tanks side by side on a back plate, their nozzles below, a lit gauge between them (its front, +z,
// faces away from the back it's worn on)
void jetpack(Kit& K) {
  // (the suits' own colours: pale plate tanks with a hazard-orange band, not two red cans)
  const int tank = K.paint(flatP(voxRGBA(182, 186, 192))), tankL = K.paint(flatP(voxRGBA(206, 210, 216))), plate = K.paint(flatP(voxRGBA(96, 100, 110)));
  const int nozzle = K.paint(flatP(voxRGBA(58, 60, 66))), band = K.paint(flatP(voxRGBA(222, 118, 40))), gauge = K.paint(glowP(voxRGBA(120, 255, 150)));
  K.box(vec3(0, 0, -0.04f), vec3(1, 0, 0), vec3(0, 1, 0), vec3(0, 0, 1), vec3(0.3f, 0.36f, 0.04f), 0.02f, plate);
  for (float x : {-JET_X, JET_X}) {
    K.shaft(vec3(x, JET_TOP, JET_Z), vec3(x, 0.28f, JET_Z), 0.12f, 0.12f, tank, 10);
    K.ball(vec3(x, 0.28f, JET_Z), vec3(0.12f, 0.06f, 0.12f), tankL, 3, 10);
    K.shaft(vec3(x, 0.14f, JET_Z), vec3(x, 0.18f, JET_Z), 0.125f, 0.125f, band, 10);
    K.shaft(vec3(x, JET_TOP, JET_Z), vec3(x, JET_MOUTH, JET_Z), 0.06f, JET_R, nozzle, 8);   // the nozzle, flaring
  }
  K.box(vec3(0, 0.02f, 0.2f), vec3(1, 0, 0), vec3(0, 1, 0), vec3(0, 0, 1), vec3(0.04f, 0.06f, 0.02f), 0.008f, gauge);
}
// the thruster pack: a flat back plate, a small thruster at each corner turned out, a fuel drum across the middle
void thrusters(Kit& K) {
  const int plate = K.paint(flatP(voxRGBA(210, 214, 222))), edge = K.paint(flatP(voxRGBA(120, 126, 136))), drum = K.paint(flatP(voxRGBA(54, 140, 190)));
  const int nozzle = K.paint(flatP(voxRGBA(50, 52, 58))), lit = K.paint(glowP(voxRGBA(110, 220, 255)));
  K.box(vec3(0, 0, 0), vec3(1, 0, 0), vec3(0, 1, 0), vec3(0, 0, 1), vec3(0.32f, 0.38f, 0.05f), 0.03f, plate, edge);
  K.shaft(vec3(-0.22f, 0, 0.12f), vec3(0.22f, 0, 0.12f), 0.08f, 0.08f, drum, 10);
  for (float x : {-THR_X, THR_X}) for (float y : {-THR_Y, THR_Y}) {
    const vec3 at(x, y, THR_Z), out = thrusterOut(x, y);
    K.shaft(at, at + out * THR_LEN, 0.045f, THR_R, nozzle, 6);
    K.ball(at + out * 0.02f, vec3(0.04f), lit, 2, 6);
  }
}
// a pack canister: a short steel bottle, a yellow stripe round it, its valve cap
void canister(Kit& K) {
  const int steel = K.paint(flatP(voxRGBA(170, 176, 186))), stripe = K.paint(flatP(voxRGBA(236, 190, 50))), cap = K.paint(flatP(voxRGBA(70, 74, 82)));
  K.shaft(vec3(0, -0.3f, 0), vec3(0, 0.2f, 0), 0.16f, 0.16f, steel, 10);
  K.ball(vec3(0, 0.2f, 0), vec3(0.16f, 0.08f, 0.16f), steel, 3, 10);
  K.shaft(vec3(0, -0.06f, 0), vec3(0, 0.02f, 0), 0.165f, 0.165f, stripe, 10);
  K.shaft(vec3(0, 0.26f, 0), vec3(0, 0.36f, 0), 0.05f, 0.05f, cap, 6);
}

}  // namespace

bool buildPlanetGadget(const std::string& k, const TileSet& ts, lpi::Kit& K);   // assets/item_lowpoly_planet.cpp

bool spaceItemKey(const std::string& key) { return !spaceKind(key).empty(); }

const std::vector<PackNozzle>& packNozzles(const std::string& key) {
  static const std::vector<PackNozzle> none, jet = [] {
    std::vector<PackNozzle> v;
    for (float x : {-JET_X, JET_X}) v.push_back({vec3(x, JET_MOUTH, JET_Z), glm::normalize(vec3(0.06f * x / JET_X, -1, 0.3f)), JET_R});   // (down, a little back off the legs and apart)
    return v;
  }(), thr = [] {
    std::vector<PackNozzle> v;
    for (float x : {-THR_X, THR_X}) for (float y : {-THR_Y, THR_Y}) { const vec3 o = thrusterOut(x, y); v.push_back({vec3(x, y, THR_Z) + o * THR_LEN, o, THR_R}); }
    return v;
  }();
  const std::string k = spaceKind(key);
  return k == "jetpack" ? jet : k == "thrusters" ? thr : none;
}

bool buildSpaceItem(const std::string& key, const TileSet& ts, VoxelModel& out) {
  const std::string k = spaceKind(key);
  if (k.empty()) return false;
  if (materialShapeKind(k)) return buildMaterialItem(key, k, ts, out);   // (a material: on its own picture)
  if (k == "multitool" || k == "battery" || k == "techmod") return buildMultitoolItem(key, ts, out);   // (assets/item_lowpoly_multitool.cpp)
  static const SpriteInfo none;
  Kit K(ts, none);
  if (k == "beacon") beacon(K);
  else if (k == "coupling") coupling(K);
  else if (k == "lens") lens(K);
  else if (k == "seal") seal(K);
  else if (k == "coil") coil(K);
  else if (k == "core") core(K);
  else if (k == "valve") valve(K);
  else if (k == "scrap") scrap(K);
  else if (k == "module") module(K);
  else if (k == "jetpack") jetpack(K);
  else if (k == "thrusters") thrusters(K);
  else if (k == "canister") canister(K);
  else if (buildPlanetGadget(k, ts, K)) {}   // (the other worlds' gadgets: assets/item_lowpoly_planet.cpp)
  else return false;
  if (K.quads.empty()) return false;
  Kit::Finish f; f.sz = 1;
  K.finish(out, f);
  out.key = key;
  return true;
}

} // namespace dq
