// assets/prop_lowpoly.cpp — the low-poly props' builders (see prop_lowpoly.h). Each is chamfered boxes, tapered shafts and
// faceted balls from the low-poly kit, in flat colours from the ship kit's palette (docs/research/SHIP_KIT_NOTES.md 6.2),
// with glowing parts unlit. Model space: one block across (x, z -0.5..0.5), the floor at y = -0.5, the back toward -z;
// seated or standing at a fitting, you face +z.
//   captain_seat   the helm: a pedestal, a padded seat and a high raked back with its headrest, armrests, the flight
//                  stick under the right hand and the throttle under the left, lit tips, azure trim down the back
//   crew_seat      the same make, a lower back, plain armrests, one line of trim
//   helm_console   a cabinet, a desk raked toward you with a row of lit buttons, three screens standing behind it (the
//                  middle one square on, the side ones turned toward you): green text, amber bars, an azure sweep
//   cargo_crate    a chamfered steel box, orange guards up its corners, a lid seam, handles, a yellow stencil plate
//   bunk_*         a bunk bed, two blocks long and two berths high: its four halves (foot and head, lower and upper):
//                  full-height posts at the ends, rails and decks, white mattresses, a blanket at the foot, a pillow and
//                  headboard at the head, guard rails and a reading lamp up top, a ladder up the foot end
//   kit_locker     a tall cabinet, two doors with vents and handles, a number plate each, an amber light over them
#include "assets/prop_lowpoly.h"
#include "assets/item_lowpoly_kit.h"
#include "assets/prop_parts.h"
#include "world/placement.h"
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

// a box turned about y by `yaw` (a screen turned toward the middle)
void yawBox(Kit& K, vec3 c, float yaw, vec3 half, float ch, int paint, int endPaint = -1) {
  const vec3 U(std::cos(yaw), 0, -std::sin(yaw)), W(std::sin(yaw), 0, std::cos(yaw));
  K.box(c, U, Y, W, half, ch, paint, endPaint);
}

void crewSeat(Kit& K) {
  const Pal P(K);
  K.box(vec3(0, -0.47f, 0), X, Y, Z, vec3(0.2f, 0.03f, 0.2f), 0.f, P.dark, P.darkEdge);
  K.shaft(vec3(0, -0.44f, 0), vec3(0, -0.27f, 0), 0.06f, 0.05f, P.light, 6, false, false);
  K.box(vec3(0, -0.245f, 0.03f), X, Y, Z, vec3(0.32f, 0.035f, 0.32f), 0.f, P.light, P.shell);
  K.box(vec3(0, -0.185f, 0.045f), X, Y, Z, vec3(0.27f, 0.03f, 0.26f), 0.035f, P.pad, P.padSeam);
  const float lean = 0.14f;
  rakedBox(K, vec3(0, 0.02f, -0.34f), lean, vec3(0.31f, 0.21f, 0.035f), 0.f, P.light, P.shell);
  rakedBox(K, vec3(0, 0.0f, -0.29f), lean, vec3(0.25f, 0.17f, 0.03f), 0.035f, P.pad, P.padSeam);
  rakedBox(K, vec3(0, 0.2f, -0.31f), lean, vec3(0.25f, 0.006f, 0.03f), 0.f, P.azure);
  for (float s : {-1.f, 1.f}) K.box(vec3(0.36f * s, -0.1f, 0.02f), X, Y, Z, vec3(0.04f, 0.025f, 0.24f), 0.f, P.dark, P.darkEdge);
}

void helmConsole(Kit& K) {
  const Pal P(K);
  const int green = K.paint(glowP(voxRGBA(57, 255, 106))), screenBg = K.paint(glowP(voxRGBA(8, 30, 16))), amberBg = K.paint(glowP(voxRGBA(40, 24, 4)));
  const int azureBg = K.paint(glowP(voxRGBA(10, 34, 60))), ledG = K.paint(glowP(voxRGBA(59, 227, 107)));
  K.box(vec3(0, -0.3f, -0.1f), X, Y, Z, vec3(0.47f, 0.2f, 0.36f), 0.f, P.dark, P.darkEdge);                     // the cabinet
  K.box(vec3(0, -0.32f, 0.27f), X, Y, Z, vec3(0.45f, 0.18f, 0.02f), 0.f, P.shell);                                // its front
  rakedBox(K, vec3(0, -0.07f, 0.1f), -0.3f, vec3(0.48f, 0.03f, 0.32f), 0.02f, P.light, P.shell);                  // the desk, raked toward you
  const vec3 V = glm::normalize(vec3(0, std::cos(0.3f), std::sin(0.3f))), W = glm::cross(X, V);                   // (its up, and its depth)
  const int lit[5] = {P.red, P.amber, ledG, P.azure, P.amber};
  for (int i = 0; i < 5; i++)                                                                                       // a row of lit buttons
    K.box(vec3(-0.28f + i * 0.14f, -0.07f, 0.1f) + V * 0.035f + W * 0.12f, X, V, W, vec3(0.035f, 0.012f, 0.03f), 0.f, lit[i]);
  K.shaft(vec3(0, -0.06f, -0.3f), vec3(0, 0.08f, -0.3f), 0.05f, 0.04f, P.dark, 5, false, false);                  // the screens' post
  struct Scr { vec3 c; float yaw; int bg, fg; };
  const Scr S[3] = {{vec3(0, 0.25f, -0.3f), 0.f, screenBg, green}, {vec3(-0.33f, 0.22f, -0.2f), 0.45f, amberBg, P.amber}, {vec3(0.33f, 0.22f, -0.2f), -0.45f, azureBg, P.azure}};
  for (int k = 0; k < 3; k++) {
    const Scr& sc = S[k];
    const vec3 fwd(std::sin(sc.yaw), 0, std::cos(sc.yaw)), across(std::cos(sc.yaw), 0, -std::sin(sc.yaw));
    yawBox(K, sc.c, sc.yaw, vec3(0.155f, 0.13f, 0.025f), 0.f, P.light, P.shell);                                  // the bezel
    yawBox(K, sc.c + fwd * 0.027f, sc.yaw, vec3(0.135f, 0.11f, 0.003f), 0.f, sc.bg);                               // the screen
    for (int l = 0; l < 4; l++) {                                                                                   // lines of text, bars, a sweep
      const float w = k == 1 ? 0.025f : (0.05f + 0.03f * ((l * 7 + k) % 3));
      const vec3 at = k == 1 ? sc.c + fwd * 0.031f + across * (-0.09f + l * 0.06f) + vec3(0, -0.06f + 0.012f * (l % 3), 0)
                             : sc.c + fwd * 0.031f + across * (-0.11f + w) + vec3(0, 0.07f - l * 0.045f, 0);
      yawBox(K, at, sc.yaw, k == 1 ? vec3(w, 0.03f + 0.012f * (l % 3), 0.002f) : vec3(w, 0.008f, 0.002f), 0.f, sc.fg);
    }
  }
}

void cargoCrate(Kit& K) {
  const Pal P(K);
  const int steel = K.paint(flatP(voxRGBA(62, 68, 76))), orange = K.paint(flatP(voxRGBA(217, 102, 26))), yellow = K.paint(flatP(voxRGBA(242, 194, 0)));
  K.box(vec3(0, -0.07f, 0), X, Y, Z, vec3(0.43f, 0.43f, 0.43f), 0.03f, steel, P.dark);                           // the box
  for (float sx : {-1.f, 1.f}) for (float sz : {-1.f, 1.f})
    K.box(vec3(0.405f * sx, -0.07f, 0.405f * sz), X, Y, Z, vec3(0.05f, 0.44f, 0.05f), 0.f, orange);                // its corner guards
  K.box(vec3(0, 0.22f, 0), X, Y, Z, vec3(0.44f, 0.008f, 0.44f), 0.f, P.darkEdge);                                 // the lid's seam
  for (float sx : {-1.f, 1.f}) K.box(vec3(0.44f * sx, 0.06f, 0), X, Y, Z, vec3(0.012f, 0.03f, 0.13f), 0.f, P.light);   // handles
  K.box(vec3(0, -0.04f, 0.435f), X, Y, Z, vec3(0.16f, 0.09f, 0.006f), 0.f, yellow);                               // the stencil plate
  for (float dx : {-0.06f, 0.06f}) K.box(vec3(dx, -0.04f, 0.442f), X, Y, Z, vec3(0.03f, 0.06f, 0.003f), 0.f, P.darkEdge);   // its number
}

// a bunk bed is two blocks long like a bed and two berths high: four halves, each its own cell, the head toward -z (the
// lower head and foot halves, and the upper ones placed over them: sim/build.cpp). The posts at each end run the full
// height, so the halves line up into one frame; the mattresses and rails run across the halves' meeting edge.
struct BunkPal {
  int frame, frameDark, mattress, blanket, pillow, lamp;
  explicit BunkPal(Kit& K)
      : frame(K.paint(flatP(voxRGBA(150, 157, 164)))), frameDark(K.paint(flatP(voxRGBA(96, 104, 112)))), mattress(K.paint(flatP(voxRGBA(214, 218, 222)))),
        blanket(K.paint(flatP(voxRGBA(52, 72, 102)))), pillow(K.paint(flatP(voxRGBA(238, 240, 242)))), lamp(K.paint(glowP(voxRGBA(255, 226, 176)))) {}
};
// one berth's half: posts at its outer end (z = end * 0.455), the side rails and its deck at deckY, the mattress, then the
// blanket (foot) or the pillow and headboard (head)
void berth(Kit& K, const BunkPal& B, bool head, float deckY, bool rails) {
  const float end = head ? -1.f : 1.f;
  for (float sx : {-1.f, 1.f}) K.box(vec3(0.455f * sx, 0, 0.455f * end), X, Y, Z, vec3(0.035f, 0.5f, 0.035f), 0.f, B.frame);   // the posts, full height
  for (float sx : {-1.f, 1.f}) K.box(vec3(0.455f * sx, deckY, 0), X, Y, Z, vec3(0.03f, 0.04f, 0.5f), 0.f, B.frame);          // the side rails
  K.box(vec3(0, deckY - 0.01f, 0), X, Y, Z, vec3(0.43f, 0.02f, 0.5f), 0.f, B.frameDark);                                       // the deck
  K.box(vec3(0, deckY + 0.06f, 0), X, Y, Z, vec3(0.41f, 0.05f, 0.5f), 0.f, B.mattress);                                        // the mattress
  if (head) {
    K.box(vec3(0, deckY + 0.13f, -0.3f), X, Y, Z, vec3(0.26f, 0.035f, 0.09f), 0.025f, B.pillow);                               // the pillow
    K.box(vec3(0, deckY + 0.12f, -0.47f), X, Y, Z, vec3(0.42f, 0.14f, 0.015f), 0.f, B.frameDark);                               // the headboard
  } else K.box(vec3(0, deckY + 0.115f, 0.05f), X, Y, Z, vec3(0.42f, 0.012f, 0.45f), 0.f, B.blanket);                          // the blanket
  if (rails) for (float sx : {-1.f, 1.f}) K.box(vec3(0.455f * sx, deckY + 0.24f, 0), X, Y, Z, vec3(0.012f, 0.012f, 0.5f), 0.f, B.frame);   // a guard rail up top
}
// the ladder up the foot end: two rails and rungs, from y0 to y1 in this cell
void bunkLadder(Kit& K, const BunkPal& B, float y0, float y1) {
  for (float sx : {-0.14f, 0.14f}) K.box(vec3(sx, (y0 + y1) * 0.5f, 0.49f), X, Y, Z, vec3(0.018f, (y1 - y0) * 0.5f, 0.012f), 0.f, B.frame);
  for (float y = y0 + 0.12f; y < y1 - 0.04f; y += 0.24f) K.box(vec3(0, y, 0.49f), X, Y, Z, vec3(0.14f, 0.012f, 0.012f), 0.f, B.frame);
}
// each berth's deck so its mattress's top is where you lie and stand on it: a bed's height, nine sixteenths over its floor
// (the bed's own box: world/shapes.cpp; sim/blockfx.cpp parkOnBed), the deck under it
constexpr float BERTH_DECK = 0.0625f - 0.11f;
void bunkFoot(Kit& K) { const BunkPal B(K); berth(K, B, false, BERTH_DECK, false); bunkLadder(K, B, -0.5f, 0.5f); }
void bunkHead(Kit& K) { const BunkPal B(K); berth(K, B, true, BERTH_DECK, false); }
void bunkTopFoot(Kit& K) { const BunkPal B(K); berth(K, B, false, BERTH_DECK, true); bunkLadder(K, B, -0.5f, BERTH_DECK + 0.11f); }
void bunkTopHead(Kit& K) {
  const BunkPal B(K); berth(K, B, true, BERTH_DECK, true);
  K.box(vec3(0.25f, 0.25f, -0.47f), X, Y, Z, vec3(0.06f, 0.03f, 0.02f), 0.f, B.frameDark);                                     // a reading lamp
  K.box(vec3(0.25f, 0.235f, -0.45f), X, Y, Z, vec3(0.045f, 0.008f, 0.01f), 0.f, B.lamp);
  for (float sx : {-1.f, 1.f}) K.box(vec3(0.455f * sx, 0.5f - 0.02f, -0.455f), X, Y, Z, vec3(0.045f, 0.02f, 0.045f), 0.f, B.frameDark);   // post caps
}

// the bunk bed whole, for its item in a slot or a hand: its four halves where they stand (head toward -z, the upper berth
// over the lower), shrunk by half into one cell
void bunkItem(Kit& K) {
  struct Part { void (*fn)(Kit&); vec3 at; };
  const Part parts[4] = {{bunkHead, vec3(0, 0, -0.5f)}, {bunkFoot, vec3(0, 0, 0.5f)}, {bunkTopHead, vec3(0, 1, -0.5f)}, {bunkTopFoot, vec3(0, 1, 0.5f)}};
  for (const Part& pt : parts) {
    const size_t q0 = K.quads.size();
    pt.fn(K);
    for (size_t i = q0; i < K.quads.size(); i++) for (auto& v : K.quads[i].v) v.p += pt.at;
  }
  for (auto& q : K.quads) for (auto& v : q.v) v.p = vec3(v.p.x * 0.5f, -0.5f + (v.p.y + 0.5f) * 0.5f, v.p.z * 0.5f);
}

void kitLocker(Kit& K) {
  const Pal P(K);
  const int door = K.paint(flatP(voxRGBA(84, 92, 101))), plate = K.paint(flatP(voxRGBA(242, 194, 0)));
  K.box(vec3(0, 0, -0.06f), X, Y, Z, vec3(0.46f, 0.5f, 0.4f), 0.f, P.dark, P.darkEdge);                           // the cabinet
  for (float s : {-1.f, 1.f}) {
    K.box(vec3(0.225f * s, 0.0f, 0.345f), X, Y, Z, vec3(0.215f, 0.45f, 0.012f), 0.008f, door);                      // a door
    for (int v = 0; v < 3; v++) K.box(vec3(0.225f * s, 0.28f + v * 0.045f, 0.359f), X, Y, Z, vec3(0.13f, 0.009f, 0.003f), 0.f, P.darkEdge);   // vents
    K.box(vec3(0.05f * s, -0.02f, 0.364f), X, Y, Z, vec3(0.012f, 0.07f, 0.01f), 0.f, P.light);                      // a handle
    K.box(vec3(0.225f * s, -0.3f, 0.36f), X, Y, Z, vec3(0.05f, 0.035f, 0.003f), 0.f, plate);                         // its number plate
  }
  K.box(vec3(0, 0.47f, 0.35f), X, Y, Z, vec3(0.035f, 0.012f, 0.008f), 0.f, P.amber);                               // the light over them
}

// a builder, its triangle budget, and what it spans past its own cell (a hull piece reaches over the cells round it)
struct Builder { void (*fn)(Kit&); size_t budget; vec3 lo = vec3(-0.5f), hi = vec3(0.5f); };
const std::map<std::string, Builder>& builders() {
  static const std::map<std::string, Builder> B = {
      {"captain_seat", {captainSeat, 600}},
      {"crew_seat", {crewSeat, 600}},
      {"helm_console", {helmConsole, 1200}},
      {"cargo_crate", {cargoCrate, 600}},
      {"bunk_foot", {bunkFoot, 600}},
      {"bunk_head", {bunkHead, 600}},
      {"bunk_top_foot", {bunkTopFoot, 600}},
      {"bunk_top_head", {bunkTopHead, 600}},
      {"bunk_item", {bunkItem, 1400}},
      {"canopy_bay", {prop::canopyBay, 2400, vec3(-3.75f, -0.5f, -0.3f), vec3(3.75f, 3.3f, 3.65f)}},
      {"kit_locker", {kitLocker, 600}},
  };
  return B;
}

} // namespace

u64 propModelsStamp(const TileSet& ts) {
  u64 h = 1469598103934665603ull;
  auto mix = [&](const void* p, size_t k) { const u8* b = (const u8*)p; for (size_t q = 0; q < k; q++) { h ^= b[q]; h *= 1099511628211ull; } };
  for (const std::string& n : propNames()) {
    VoxelModel m;
    mix(n.data(), n.size());
    if (!buildProp(n, ts, m)) continue;
    mix(m.data.verts.data(), m.data.verts.size() * sizeof(VoxelVertex));
    if (m.data.tex) mix(m.data.tex->px.data(), m.data.tex->px.size());
  }
  return h;
}

mat4 propCellMatrix(const PlaceRec* placed, int sinkPx, u8 meta) {
  static const float TURN[4] = {0.f, -PI / 2, PI, PI / 2};
  // square in its cell: the model's middle over the cell's, its foot on the floor (or the slab under it), turned
  const mat4 square = glm::rotate(glm::translate(mat4(1), vec3(0.5f, 0.5f + sinkPx / 16.f, 0.5f)), TURN[meta & 3], vec3(0, 1, 0));
  // then as it was set down: the mesher moves a model's points by placeRecPoint, which is this matrix over the cell
  return placed ? placeRecMatrix(*placed) * square : square;
}

const std::vector<std::string>& propNames() {
  static const std::vector<std::string> N = [] { std::vector<std::string> v; for (auto& [k, b] : builders()) v.push_back(k); return v; }();
  return N;
}
bool propKey(const std::string& key) { return key.size() > 5 && key.compare(0, 5, "prop:") == 0 && builders().count(key.substr(5)); }
size_t propBudget(const std::string& name) { auto it = builders().find(name); return it == builders().end() ? 600 : it->second.budget; }
bool propBounds(const std::string& name, vec3& lo, vec3& hi) {
  auto it = builders().find(name);
  if (it == builders().end()) { lo = vec3(-0.5f); hi = vec3(0.5f); return false; }
  lo = it->second.lo; hi = it->second.hi; return true;
}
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
