// assets/creature_lowpoly_dragons.cpp — the dragons and drakes in the low-poly look (see creature_lowpoly.h): every
// model on the dragon rig (the eight dragons, their drakes and hatchlings, every look of theirs; a look's own trappings
// stay voxels). One body plan: a neck and a tail tapering in segments that flow into each other, a head with a brow, a
// snout, a jaw, teeth and glowing eyes, a deep chest and strong haunches either side of a slimmer waist, thighs, shins
// and feet with hooked claws, wings of finger bones with thin membranes cut in between their tips. Each element has its
// own horns, frills, spines and tail tip (frost crystals, ember flames that glow, the End's violet-tipped spikes, bog
// knobs and weed, verdant leaves and antlers, sand sails and curling horns, storm zigzags that glow, tide fins).
// Profiles run along each part's box from its low end (t 0) to its high end (t 1): along z a neck, head or snout from
// its front (0) back, a tail from the body (0) out; along y a leg from its foot (0) up; along x a wing bone from the box's
// low end (laid out from the root whichever side it is on: outward()). Sizes in model pixels.
#include "assets/creature_lowpoly_build.h"
#include <cmath>
#include <algorithm>

namespace dq::lpc {
namespace {

enum El { FROST, EMBER, ENDER, BOG, VERDANT, SAND, STORM, TIDE };
int elementOf(const RigModel& M) {
  static const char* N[8] = {"frost", "ember", "ender", "bog", "verdant", "sand", "storm", "tide"};
  const std::string& k = M.packBase.empty() ? M.key : M.packBase;
  for (int i = 0; i < 8; i++) if (k.rfind(N[i], 0) == 0) return i;
  return ENDER;
}

// ------------------------------------------------------------------ colours, from a part's own pictures
float lumOf(u32 c) { return (c & 255) * 0.299f + ((c >> 8) & 255) * 0.587f + ((c >> 16) & 255) * 0.114f; }
float vividOf(u32 c) {
  const int r = c & 255, g = (c >> 8) & 255, b = (c >> 16) & 255;
  return (float)(std::max({r, g, b}) - std::min({r, g, b})) + 0.3f * std::max({r, g, b});
}
template <class F> u32 bestCol(const Part& P, F score) {
  u32 best = P.mean(); float bs = -1e9f;
  for (int f = 0; f < 6; f++) for (int j = 0; j < 8; j++) for (int i = 0; i < 8; i++) {
    const u32 c = P.colour(f, (i + 0.5f) / 8, (j + 0.5f) / 8);
    const float s = score(c);
    if (s > bs) { bs = s; best = c; }
  }
  return best;
}
u32 lightest(const Part& P) { return bestCol(P, [](u32 c) { return lumOf(c); }); }
u32 darkest(const Part& P) { return bestCol(P, [](u32 c) { return -lumOf(c); }); }
u32 vividest(const Part& P) { return bestCol(P, vividOf); }
// down a part's side picture (t 0 its top, 1 its bottom): a horn's gradient
u32 sideAt(const Part& P, float t) { return P.colour(0, 0.5f, t); }

// the creature's look: its element, and the colour its glowing pieces take (0: none glow but its eyes)
struct Look { int el = ENDER; u32 glow = 0; };

// ------------------------------------------------------------------ pieces
// a tube's rings from points (centre, half-width across w, half-thickness, colour), each moved by X (a rest undone)
struct Pt { vec3 c; float rw, rt; u32 col; };
void tubeOf(Part& P, const std::vector<Pt>& pts, vec3 w, int sides, bool capStart, bool capEnd, const mat3& X = mat3(1)) {
  std::vector<Ring> R;
  for (const Pt& p : pts) R.push_back({X * p.c, X * w, p.rw, p.rt, p.col});
  P.tube(R, sides, capStart, capEnd);
}
// a point along a path: its rings' sizes falling from (rw, rt) at the root to a point, colours from c0 to c1 (the last
// segment `tip` when it is not 0: a glowing tip)
void pointed(Part& P, const std::vector<vec3>& path, vec3 w, float rw, float rt, u32 c0, u32 c1, int sides, u32 tip = 0, const mat3& X = mat3(1), float keep = 0.15f) {
  std::vector<Pt> pts;
  const size_t n = path.size();
  for (size_t i = 0; i < n; i++) {
    const float t = (float)i / (n - 1);
    const float k = i + 1 == n ? 0.04f / std::max(rw, 0.05f) : 1 - (1 - keep) * t * t * 0.6f - (1 - keep) * t * 0.4f;
    u32 c = mixCol(c0, c1, t);
    if (tip && i + 2 == n) c = tip;
    pts.push_back({path[i], rw * k, rt * k, c});
  }
  tubeOf(P, pts, w, sides, false, false, X);
}
// the part's rest turn undone: pieces laid out in the parent's frame (a spine swept back from the back it stands on)
mat3 undoRest(const Part& P) {
  const vec3 r = P.rig().rest;
  mat4 m(1);
  if (r.z) m = glm::rotate(m, -r.z, vec3(0, 0, 1));
  if (r.x) m = glm::rotate(m, -r.x, vec3(1, 0, 0));
  if (r.y) m = glm::rotate(m, -r.y, vec3(0, 1, 0));
  return mat3(m);
}
// keys from a wing bone's root (x 0) out to its end, laid on the box whichever side it is on
Loft outward(const Part& P, std::vector<Key> keys, float bev, float domeRoot, float domeTip, float round = 1) {
  Loft L; L.axis = 0; L.bevU = L.bevV = bev; L.round = round;
  if (P.mx.x <= 0.01f) {   // the left wing: its root at the box's high end
    for (auto& k : keys) k.t = 1 - k.t;
    std::reverse(keys.begin(), keys.end());
    std::swap(domeRoot, domeTip);
  }
  L.keys = keys; L.dome[0] = domeRoot; L.dome[1] = domeTip;
  return L;
}
// a wing's skin: a thin slab trailing back (+z) from its bone, as deep as the box at d 1, its leading edge on the bone
void membrane(Part& P, std::initializer_list<std::pair<float, float>> depth) {
  const float hz = (P.mx.z - P.mn.z) * 0.5f;
  std::vector<Key> K;
  for (auto [t, d] : depth) K.push_back({t, d, 1, hz * (d - 1), 0});
  P.loft(outward(P, K, 0, 0, 0, 0));
}
// a segment of a neck or tail along z: tapering from a front (t 0) to a back, rounded, its ends domed to cover a bend
Loft segment(float f, float b, float top, float bev, float dome0, float dome1) {
  Loft L; L.axis = 2; L.bevU = L.bevV = bev; L.round = 1; L.dome[0] = dome0; L.dome[1] = dome1;
  L.keys = {{0, f, f, 0, 0, top, 0.92f}, {0.5f, (f + b) * 0.5f, (f + b) * 0.5f, 0, 0, top, 0.92f}, {1, b, b, 0, 0, top, 0.92f}};
  return L;
}

// ------------------------------------------------------------------ the body
void shapeTorso(Build& B) {
  if (Part* P = B.part("body")) {   // the middle: a slimmer waist between the chest and the haunches, which hide its ends
    Loft L; L.bevU = 3.0f; L.bevV = 2.8f; L.round = 1; L.puff = 0.3f; L.dome[0] = L.dome[1] = 0.6f;
    L.keys = {{0, 0.8f, 0.85f}, {0.32f, 0.96f, 1}, {0.5f, 0.86f, 0.93f, 0, -0.3f, 0.9f, 0.9f}, {0.7f, 0.96f, 1}, {1, 0.8f, 0.85f}};
    P->loft(L);
  }
  if (Part* P = B.part("chest")) {   // deep, rounded, rising at the front to the neck, narrowing under to the keel
    Loft L; L.bevU = 3.6f; L.bevV = 3.4f; L.round = 1; L.puff = 0.35f; L.dome[0] = 1.6f; L.dome[1] = 1.0f;
    L.keys = {{0, 0.6f, 0.64f, 0, 1.3f, 0.85f, 0.7f}, {0.3f, 0.95f, 1, 0, 0.2f, 0.9f, 0.8f}, {0.62f, 1, 1, 0, 0, 0.9f, 0.78f}, {1, 0.8f, 0.84f, 0, 0.1f, 0.9f, 0.85f}};
    P->loft(L);
  }
  if (Part* P = B.part("haunch")) {   // the hips: widest over the thighs, tapering back and up into the tail
    Loft L; L.bevU = 3.2f; L.bevV = 3.0f; L.round = 1; L.puff = 0.3f; L.dome[0] = 0.9f; L.dome[1] = 1.2f;
    L.keys = {{0, 0.8f, 0.84f}, {0.45f, 1, 1, 0, 0, 0.86f, 0.82f}, {0.8f, 0.88f, 0.9f, 0, 0.35f, 0.85f, 0.8f}, {1, 0.6f, 0.64f, 0, 1.1f, 0.85f, 0.8f}};
    P->loft(L);
  }
  if (Part* P = B.part("belly")) {   // the plated underside
    Loft L; L.bevU = 2.2f; L.bevV = 1.0f; L.round = 1; L.dome[0] = L.dome[1] = 0.4f;
    L.keys = {{0, 0.72f, 0.6f, 0, 0.35f}, {0.22f, 1, 1, 0, 0, 1, 0.88f}, {0.78f, 1, 1, 0, 0, 1, 0.88f}, {1, 0.72f, 0.6f, 0, 0.35f}};
    P->loft(L);
  }
  if (Part* P = B.part("keel")) {   // the breastbone: a ridge under the chest
    Loft L; L.bevU = 1.3f; L.bevV = 1.3f; L.round = 0.7f; L.dome[0] = L.dome[1] = 0.6f;
    L.keys = {{0, 0.55f, 0.5f, 0, 0.9f, 1, 0.35f}, {0.4f, 1, 1, 0, 0, 1, 0.3f}, {1, 0.45f, 0.4f, 0, 1.1f, 1, 0.3f}};
    P->loft(L);
  }
}

// ------------------------------------------------------------------ the neck, the head and its face
void shapeHead(Build& B, const Look& K) {
  if (Part* P = B.part("neck1")) P->loft(segment(0.86f, 1.0f, 0.84f, 2.4f, 1.0f, 0.5f));
  if (Part* P = B.part("neck2")) P->loft(segment(0.86f, 1.0f, 0.84f, 2.1f, 1.0f, 1.0f));
  if (Part* P = B.part("head")) {   // a skull narrowing to the snout, a ridge over the eyes, rounded at the back
    Loft L; L.bevU = 2.2f; L.bevV = 2.0f; L.round = 1; L.dome[1] = 0.8f;
    L.keys = {{0, 0.6f, 0.72f, 0, -0.5f, 0.8f, 0.95f}, {0.47f, 0.86f, 0.95f, 0, 0, 0.8f, 1}, {0.8f, 1, 1, 0, 0, 0.82f, 1}, {1, 0.9f, 0.92f, 0, 0, 0.85f, 1}};
    P->loft(L);
    if (K.el == BOG) {   // weed hanging from a bog dragon's jowls
      const u32 c = darkest(*P), c2 = mixCol(c, P->mean(), 0.5f);
      for (float s : {-1.f, 1.f}) for (int i = 0; i < 2; i++) {
        const float x = s * (3.9f - i * 0.6f), z = -2.2f - i * 2.6f, y = -2.6f;
        pointed(*P, {{x, y, z}, {x + s * 0.4f, y - 1.6f, z + 0.5f}, {x + s * 0.1f, y - 3.0f, z + 1.1f}, {x + s * 0.4f, y - 4.4f - i, z + 1.3f}}, vec3(1, 0, 0), 0.5f, 0.32f, c, c2, 4);
      }
    }
  }
  if (Part* P = B.part("brow")) {   // a heavy ridge over each eye, sloping down to it, pinched between them
    Loft L; L.axis = 0; L.bevU = 0.5f; L.bevV = 0.45f; L.round = 1;
    L.keys = {{0, 0.35f, 0.4f, 0.4f, -1.5f}, {0.22f, 1, 1, 0, -0.55f}, {0.5f, 0.25f, 0.2f, 0, -0.9f}, {0.78f, 1, 1, 0, -0.55f}, {1, 0.35f, 0.4f, 0.4f, -1.5f}};
    P->loft(L);
  }
  if (Part* P = B.part("snout")) {   // a long muzzle with a ridge along its top, its nose domed
    Loft L; L.bevU = 1.4f; L.bevV = 1.0f; L.round = 0.8f; L.dome[0] = 0.5f;
    L.keys = {{0, 0.74f, 0.72f, 0, -0.3f, 0.64f}, {0.15f, 0.86f, 0.86f, 0, -0.15f, 0.64f}, {0.6f, 0.9f, 0.95f, 0, 0, 0.68f}, {1, 1.1f, 1.1f, 0, 0.2f, 0.8f}};
    P->loft(L);
  }
  if (Part* P = B.part("jaw")) {   // the lower jaw: a V under it, narrowing to the chin, deeper at its hinge
    Loft L; L.bevU = 1.2f; L.bevV = 0.8f; L.round = 0.8f; L.dome[0] = 0.4f;
    L.keys = {{0, 0.58f, 0.62f, 0, 0.15f, 1, 0.6f}, {0.2f, 0.84f, 0.92f, 0, 0, 1, 0.66f}, {0.7f, 1, 1, 0, 0, 1, 0.72f}, {1, 1, 1.2f, 0, -0.25f, 1, 0.75f}};
    P->loft(L);
    if (K.el == FROST) {   // icicles under a frost dragon's jaw
      const u32 c = lightest(*P), c2 = shadeCol(c, 0.92f);
      const float zs[3] = {-5.5f, -8.5f, -11.0f};
      for (int i = 0; i < 3; i++) for (float s : {-1.f, 1.f})
        pointed(*P, {{s * 1.1f, -2.0f, zs[i]}, {s * 1.1f, -3.2f + i * 0.25f, zs[i] + 0.1f}, {s * 1.1f, -4.0f + i * 0.4f, zs[i] + 0.15f}}, vec3(1, 0, 0), 0.4f, 0.4f, c, c2, 4);
    }
  }
  for (const char* n : {"eyeL", "eyeR"}) if (Part* P = B.part(n)) {   // a glowing almond on the side of the head, a slit across it
    const float s = P->side();
    const u32 iris = vividest(*P), pupil = darkest(*P);
    const float x = -0.26f * s;
    P->plate({{x, -0.15f, -1.0f}, {x, 0.42f, -0.48f}, {x, 0.58f, 0.32f}, {x, 0.34f, 1.0f}, {x, -0.3f, 0.45f}, {x, -0.46f, -0.38f}}, vec3(1, 0, 0), 0.42f, glowCol(iris));
    const float xs = -0.01f * s;
    P->plate({{xs, -0.4f, -0.1f}, {xs, -0.4f, 0.12f}, {xs, 0.48f, 0.16f}, {xs, 0.48f, -0.06f}}, vec3(1, 0, 0), 0.08f, pupil);
  }
  for (const char* n : {"nostrilL", "nostrilR"}) if (Part* P = B.part(n)) {   // a flared mound with a dark (an ember dragon's: glowing) hole
    const float dx = -0.45f * P->side();   // (sunk into the snout's top edge)
    Loft L; L.ownBox = true; L.mn = vec3(dx - 0.5f, -0.45f, -0.85f); L.mx = vec3(dx + 0.5f, 0.3f, 0.85f);
    L.bevU = 0.3f; L.bevV = 0.2f; L.round = 1; L.dome[0] = 0.15f;
    L.keys = {{0, 0.7f, 0.6f}, {0.4f, 1, 1}, {1, 0.75f, 0.7f}};
    P->loft(L);
    const float y = L.mx.y + 0.02f;
    P->plate({{dx - 0.22f, y, -0.55f}, {dx + 0.22f, y, -0.55f}, {dx + 0.28f, y, 0.05f}, {dx - 0.28f, y, 0.05f}}, vec3(0, 1, 0), 0.06f, K.el == EMBER && K.glow ? glowCol(K.glow) : darkest(*P));
  }
  B.each([](const RigPart& p) { return p.name.rfind("tooth", 0) == 0; }, [](Part& P) {   // teeth up from the jaw
    const u32 c = shadeCol(P.mean(), 1.08f);
    pointed(P, {{0, -0.1f, 0}, {0, 0.45f, 0}, {0, 0.95f, 0.05f}}, vec3(1, 0, 0), 0.28f, 0.36f, c, c, 4, 0, mat3(1), 0.6f);
  });
  B.each([](const RigPart& p) { return p.name.rfind("fang", 0) == 0; }, [](Part& P) {   // fangs down from the upper jaw
    const u32 c = shadeCol(P.mean(), 1.08f);
    pointed(P, {{0, 0.1f, 0}, {0, -0.5f, 0.05f}, {0, -1.05f, 0.18f}}, vec3(1, 0, 0), 0.3f, 0.3f, c, c, 4, 0, mat3(1), 0.6f);
  });
}

// ------------------------------------------------------------------ horns: each element its own (in the horn's space: z back
// from the skull, y up, x out; the rig's rest tilts it up and out)
void shapeHorns(Build& B, const Look& K) {
  for (const char* n : {"hornL", "hornR"}) if (Part* P = B.part(n)) {
    const float s = P->side();
    const u32 a = sideAt(*P, 0.1f), b = sideAt(*P, 0.9f);   // the picture's top and bottom
    const float y = (P->mn.y + P->mx.y) * 0.5f, rw = (P->mx.x - P->mn.x) * 0.5f, rt = (P->mx.y - P->mn.y) * 0.5f;
    const vec3 W(1, 0, 0);
    switch (K.el) {
      case FROST:   // a straight faceted crystal, pale at the tip
        pointed(*P, {{0, y, 0}, {0, y + 0.3f, 4}, {0, y + 0.7f, 8.5f}, {0, y + 1.0f, 12.5f}}, W, rw * 0.75f, rt * 0.7f, a, lightest(*P), 6, 0, mat3(1), 0.55f);
        break;
      case EMBER:   // back, then hooking up and forward like a flame's lick, its tip glowing
        pointed(*P, {{0, y, 0}, {s * 0.3f, y + 0.5f, 3.6f}, {s * 0.7f, y + 2.0f, 6.6f}, {s * 0.8f, y + 4.4f, 8.0f}, {s * 0.7f, y + 6.6f, 7.4f}}, W, rw, rt, b, a, 6, K.glow ? glowCol(K.glow) : 0);
        break;
      case BOG:   // gnarled, curving out and down and forward again
        pointed(*P, {{0, y, 0}, {s * 0.9f, y + 0.3f, 2.6f}, {s * 2.0f, y - 0.2f, 4.6f}, {s * 2.6f, y - 1.4f, 5.6f}, {s * 2.7f, y - 2.9f, 5.0f}}, W, rw * 0.85f, rt * 0.7f, a, b, 5, 0, mat3(1), 0.3f);
        break;
      case VERDANT: {   // antlers: a beam back and up with two tines
        pointed(*P, {{0, y, 0}, {s * 0.4f, y + 0.9f, 4}, {s * 1.0f, y + 2.2f, 8}, {s * 1.3f, y + 4.0f, 11.2f}}, W, rw * 0.9f, rt * 0.7f, a, b, 5, 0, mat3(1), 0.35f);
        pointed(*P, {{s * 0.3f, y + 0.7f, 3.4f}, {s * 0.1f, y + 2.6f, 4.2f}, {s * -0.1f, y + 4.4f, 4.6f}}, W, rw * 0.55f, rt * 0.5f, a, b, 4);
        pointed(*P, {{s * 0.9f, y + 2.0f, 7.4f}, {s * 1.6f, y + 3.6f, 7.8f}, {s * 2.1f, y + 5.0f, 7.6f}}, W, rw * 0.45f, rt * 0.4f, a, b, 4);
        break;
      }
      case SAND:   // curling back, out and down round the ear
        pointed(*P, {{0, y, 0}, {s * 0.5f, y + 1.4f, 3.8f}, {s * 1.2f, y + 1.1f, 7.6f}, {s * 1.9f, y - 1.0f, 9.8f}, {s * 2.3f, y - 3.0f, 9.0f}, {s * 2.3f, y - 3.8f, 7.2f}}, W, rw, rt, a, b, 6, 0, mat3(1), 0.3f);
        break;
      case STORM:   // jagged, kinked like a bolt
        pointed(*P, {{0, y, 0}, {s * 0.9f, y + 0.4f, 3.2f}, {s * -0.3f, y + 0.9f, 6.2f}, {s * 1.1f, y + 1.6f, 9.2f}, {s * 0.4f, y + 2.4f, 12.4f}}, W, rw, rt, a, b, 4, K.glow ? glowCol(K.glow) : 0, mat3(1), 0.3f);
        break;
      case TIDE:   // a flat fin-like blade, swept back
        pointed(*P, {{0, y, 0}, {s * 0.2f, y + 0.4f, 5}, {s * 0.4f, y + 0.9f, 9.5f}, {s * 0.5f, y + 1.3f, 12.6f}}, W, rw * 0.55f, rt * 1.1f, a, b, 4, 0, mat3(1), 0.5f);
        break;
      default:   // the End's: long, sweeping back and turning up at the tips
        pointed(*P, {{0, y, 0}, {s * 0.2f, y + 0.2f, 3.5f}, {s * 0.6f, y + 0.8f, 7}, {s * 1.0f, y + 1.9f, 10}, {s * 1.2f, y + 3.1f, 12.2f}}, W, rw, rt, b, a, 6, K.glow ? glowCol(K.glow) : 0);
    }
  }
}

// ------------------------------------------------------------------ frills back from the jaw's hinge (frill space: z back,
// y up, x out): each element its own
void shapeFrills(Build& B, const Look& K) {
  for (const char* n : {"frillL", "frillR"}) if (Part* P = B.part(n)) {
    const float s = P->side();
    const u32 c = P->mean(), lt = lightest(*P), dk = darkest(*P);
    const vec3 N(1, 0, 0), W(0, 1, 0);
    switch (K.el) {
      case FROST:   // three crystal shards
        for (int i = 0; i < 3; i++) { const float y = -1.6f + i * 1.6f, len = 4.6f + (i == 1) * 1.2f;
          pointed(*P, {{0, y * 0.6f, 0}, {0, y * 0.9f, len * 0.6f}, {0, y * 1.25f, len}}, W, 0.55f, 0.4f, lt, mixCol(lt, c, 0.4f), 4, 0, mat3(1), 0.7f); }
        break;
      case EMBER:   // flames licking back and up, glowing from their middles out
        for (int i = 0; i < 3; i++) { const float y = -1.6f + i * 1.5f, len = 4.0f + (i == 1) * 1.0f;
          const u32 g = K.glow ? glowCol(K.glow) : lt;
          tubeOf(*P, {{{0, y, 0}, 0.6f, 0.3f, lt}, {{s * 0.15f, y + 0.4f, len * 0.45f}, 0.45f, 0.24f, g}, {{0, y + 1.0f, len * 0.75f}, 0.25f, 0.14f, g}, {{0, y + 1.7f, len}, 0.03f, 0.03f, g}}, W, 4, false, false); }
        break;
      case BOG:   // fleshy barbels hanging back and down
        for (int i = 0; i < 2; i++) { const float y = -0.8f - i * 1.2f;
          pointed(*P, {{0, y, 0}, {s * 0.3f, y - 1.2f, 1.8f}, {s * 0.4f, y - 2.8f, 2.6f}, {s * 0.3f, y - 4.0f, 2.4f}}, vec3(1, 0, 0), 0.55f, 0.45f, c, dk, 4, 0, mat3(1), 0.4f); }
        break;
      case VERDANT:   // a leaf, with its midrib
        P->plate({{0, 0, 0}, {0, -1.3f, 0.6f}, {0, -1.9f, 2.0f}, {0, -1.4f, 4.2f}, {0, 0.3f, 6.2f}, {0, 1.8f, 4.0f}, {0, 2.0f, 1.8f}, {0, 1.3f, 0.5f}}, N, 0.24f, c);
        pointed(*P, {{0, 0, 0.2f}, {0, 0.1f, 3.0f}, {0, 0.3f, 5.6f}}, vec3(1, 0, 0), 0.22f, 0.22f, dk, dk, 4, 0, mat3(1), 0.6f);
        break;
      case SAND:   // a wide rounded fan, ribbed
        P->plate({{0, 0, 0}, {0, -2.2f, 0.4f}, {0, -3.0f, 2.4f}, {0, -1.8f, 4.4f}, {0, 0, 5.0f}, {0, 1.8f, 4.4f}, {0, 3.0f, 2.4f}, {0, 2.2f, 0.4f}}, N, 0.24f, c);
        for (float a : {-0.9f, 0.0f, 0.9f}) pointed(*P, {{0, 0, 0}, {0, std::sin(a) * 4.8f, std::cos(a) * 4.8f}}, vec3(1, 0, 0), 0.24f, 0.24f, dk, dk, 4, 0, mat3(1), 0.7f);
        break;
      case STORM:   // jagged prongs
        for (int i = 0; i < 2; i++) { const float y = -1.0f + i * 2.0f, v = i ? 1.f : -1.f;
          pointed(*P, {{0, y * 0.5f, 0}, {0, y + v * 0.4f, 2.0f}, {0, y - v * 0.6f, 3.4f}, {0, y + v * 1.3f, 5.4f}}, W, 0.5f, 0.32f, c, lt, 4, K.glow ? glowCol(K.glow) : 0); }
        break;
      case TIDE:   // a webbed fin, tall and swept back, its rays standing out past the web
        P->plate({{0, -0.4f, 0}, {0, -2.4f, 1.2f}, {0, -2.8f, 3.6f}, {0, -1.0f, 5.6f}, {0, 1.6f, 5.8f}, {0, 3.2f, 3.8f}, {0, 2.4f, 0.6f}}, N, 0.2f, c);
        for (float a : {-1.0f, -0.35f, 0.3f, 0.95f}) pointed(*P, {{0, 0, 0}, {0, std::sin(a) * 6.0f, std::cos(a) * 6.0f}}, vec3(1, 0, 0), 0.22f, 0.22f, dk, dk, 4, 0, mat3(1), 0.5f);
        break;
      default:   // the End's: three sharp spikes, a dark web between
        P->plate({{0, -1.8f, 0}, {0, -2.0f, 2.4f}, {0, 0, 3.0f}, {0, 2.0f, 2.4f}, {0, 1.8f, 0}}, N, 0.2f, dk);
        for (int i = 0; i < 3; i++) { const float y = -1.6f + i * 1.6f, len = 4.2f + (i == 1) * 0.9f;
          pointed(*P, {{0, y * 0.7f, 0}, {0, y * 1.1f, len * 0.6f}, {0, y * 1.5f, len}}, W, 0.6f, 0.3f, c, shadeCol(c, 0.8f), 4, K.glow ? glowCol(K.glow) : 0); }
    }
  }
}

// ------------------------------------------------------------------ spines along the back and tail (laid out in the frame of
// the back they stand on: y up, z back; the rig leans them)
void shapeSpines(Build& B, const Look& K) {
  B.each([](const RigPart& p) { return p.name.rfind("spine", 0) == 0; }, [&K](Part& P) {
    const mat3 X = undoRest(P);
    const float H = P.mx.y, zc = (P.mn.z + P.mx.z) * 0.5f, L = P.mx.z - P.mn.z, T = (P.mx.x - P.mn.x) * 0.5f;
    const u32 c = P.mean(), lt = lightest(P), dk = darkest(P);
    const vec3 Wz(0, 0, 1), N = X * vec3(1, 0, 0);
    const u32 tip = K.glow ? glowCol(K.glow) : 0;
    auto at = [&](float y, float z) { return X * vec3(0, y, zc + z); };
    switch (K.el) {
      case FROST:   // a cluster of two ice crystals
        pointed(P, {{0, -0.6f, zc}, {0, H * 0.62f, zc + H * 0.2f}, {0, H * 1.0f, zc + H * 0.34f}}, Wz, L * 0.34f, T * 0.9f, lt, mixCol(lt, c, 0.3f), 4, 0, X, 0.85f);
        pointed(P, {{0, -0.4f, zc + L * 0.3f}, {0, H * 0.32f, zc + L * 0.3f + H * 0.3f}, {0, H * 0.55f, zc + L * 0.3f + H * 0.5f}}, Wz, L * 0.22f, T * 0.7f, mixCol(lt, c, 0.3f), c, 4, 0, X, 0.85f);
        break;
      case BOG: {   // a low mossy knob and a smaller one behind it
        const u32 moss = shadeCol(dk, 1.05f);
        pointed(P, {{0, -0.6f, zc}, {0, H * 0.2f, zc + H * 0.05f}, {0, H * 0.36f, zc + H * 0.1f}, {0, H * 0.42f, zc + H * 0.12f}}, Wz, L * 0.6f, T * 1.7f, c, moss, 5, 0, X, 0.5f);
        pointed(P, {{0, -0.4f, zc + L * 0.6f}, {0, H * 0.14f, zc + L * 0.65f}, {0, H * 0.22f, zc + L * 0.68f}}, Wz, L * 0.35f, T * 1.1f, moss, moss, 5, 0, X, 0.5f);
        break;
      }
      case VERDANT:   // a leafy frond with its midrib
        P.plate({at(-0.5f, -L * 0.1f), at(H * 0.25f, -L * 0.55f), at(H * 0.65f, -L * 0.35f + H * 0.15f), at(H * 1.02f, H * 0.42f), at(H * 0.62f, L * 0.45f + H * 0.18f), at(H * 0.22f, L * 0.55f)}, N, T * 0.8f, c);
        pointed(P, {{0, -0.4f, zc}, {0, H * 0.5f, zc + H * 0.2f}, {0, H * 0.92f, zc + H * 0.38f}}, vec3(1, 0, 0), T * 0.7f, T * 0.7f, dk, dk, 4, 0, X, 0.6f);
        break;
      case SAND:   // a broad sail, the next one's overlapping it
        P.plate({at(-0.5f, -L * 0.55f), at(H * 0.55f, -L * 0.35f), at(H * 1.0f, H * 0.3f), at(H * 0.62f, L * 0.5f + H * 0.4f), at(-0.5f, L * 0.5f + H * 0.4f)}, N, T * 0.9f, c);
        break;
      case STORM:   // a jagged bolt, its tip crackling
        pointed(P, {{0, -0.6f, zc}, {0, H * 0.36f, zc + L * 0.5f}, {0, H * 0.56f, zc - L * 0.1f}, {0, H * 1.02f, zc + L * 0.55f}}, Wz, L * 0.46f, T, c, lt, 4, tip, X, 0.3f);
        break;
      case TIDE:   // a dorsal fin swept back
        P.plate({at(-0.5f, -L * 0.5f), at(H * 0.55f, -L * 0.3f + H * 0.12f), at(H * 0.95f, H * 0.58f), at(H * 0.72f, L * 0.3f + H * 0.42f), at(H * 0.36f, L * 0.5f + H * 0.24f), at(-0.5f, L * 0.5f + H * 0.12f)}, N, T * 0.7f, c);
        break;
      case EMBER:   // a hooked spike, glowing at its tip
        pointed(P, {{0, -0.6f, zc}, {0, H * 0.5f, zc + H * 0.18f}, {0, H * 0.84f, zc + H * 0.42f}, {0, H * 0.98f, zc + H * 0.68f}}, Wz, L * 0.5f, T, c, dk, 4, tip, X, 0.25f);
        break;
      default:   // the End's: tall slender spikes, tipped with light
        pointed(P, {{0, -0.6f, zc}, {0, H * 0.55f, zc + H * 0.2f}, {0, H * 1.08f, zc + H * 0.42f}}, Wz, L * 0.45f, T, c, shadeCol(c, 0.8f), 4, tip, X, 0.2f);
    }
  });
}

// ------------------------------------------------------------------ the tail and its tip
void shapeTail(Build& B, const Look& K) {
  const char* seg[4] = {"tail1", "tail2", "tail3", "tail4"};
  const float f[4] = {1.05f, 1.06f, 1.1f, 1.1f}, b[4] = {0.78f, 0.7f, 0.7f, 0.42f};
  for (int i = 0; i < 4; i++) if (Part* P = B.part(seg[i])) {
    const float h = (P->mx.x - P->mn.x) * 0.5f;
    P->loft(segment(f[i], b[i], 0.8f, h * 0.45f, 0.3f, i == 3 ? 0.5f : 0.6f));
  }
  Part* P = B.part("spade");
  if (!P) return;
  const u32 c = P->mean(), lt = lightest(*P), dk = darkest(*P);
  const float y = 0.2f;
  const vec3 Ny(0, 1, 0);
  auto flat = [&](std::vector<vec2> xz, float thick, u32 col) { std::vector<vec3> o; for (vec2 p : xz) o.push_back({p.x, y, p.y}); P->plate(o, Ny, thick, col); };
  // a ridge along the middle of a flat tip (so it reads from the side too)
  auto ridge = [&](float len) { pointed(*P, {{0, y, -0.4f}, {0, y, len * 0.45f}, {0, y, len * 0.85f}}, vec3(1, 0, 0), 0.8f, 0.7f, shadeCol(c, 0.9f), c, 4, 0, mat3(1), 0.6f); };
  if (K.el == EMBER || K.el == SAND || K.el == TIDE || K.el == ENDER) ridge(K.el == TIDE ? 5.5f : 8.0f);
  switch (K.el) {
    case FROST:   // a spray of crystals
      pointed(*P, {{0, y, -0.4f}, {0, y + 0.2f, 5}, {0, y + 0.3f, 8.8f}}, vec3(1, 0, 0), 1.0f, 0.8f, lt, mixCol(lt, c, 0.3f), 4, 0, mat3(1), 0.8f);
      for (float s : {-1.f, 1.f}) pointed(*P, {{s * 0.4f, y, 0.2f}, {s * 2.8f, y + 0.2f, 3.6f}, {s * 5.0f, y + 0.3f, 6.2f}}, vec3(0, 1, 0), 0.7f, 0.6f, lt, mixCol(lt, c, 0.4f), 4, 0, mat3(1), 0.8f);
      break;
    case EMBER:   // a flame, its heart glowing through it
      flat({{0, -0.3f}, {1.0f, 0.2f}, {3.6f, 2.6f}, {4.8f, 6.6f}, {2.0f, 5.2f}, {0, 9.2f}, {-2.0f, 5.2f}, {-4.8f, 6.6f}, {-3.6f, 2.6f}, {-1.0f, 0.2f}}, 0.8f, c);
      flat({{0, 0.6f}, {1.4f, 2.4f}, {1.8f, 4.6f}, {0, 7.0f}, {-1.8f, 4.6f}, {-1.4f, 2.4f}}, 1.0f, K.glow ? glowCol(K.glow) : lt);
      break;
    case BOG: {   // a knobbed club
      Loft L; L.ownBox = true; L.mn = vec3(-2.6f, y - 1.9f, -0.2f); L.mx = vec3(2.6f, y + 1.9f, 6.2f);
      L.bevU = L.bevV = 1.4f; L.round = 1; L.dome[0] = 0.4f; L.dome[1] = 1.0f;
      L.keys = {{0, 0.5f, 0.5f}, {0.45f, 1, 1}, {1, 0.75f, 0.75f}};
      P->loft(L);
      const vec3 knobs[4] = {{2.4f, 0, 3.0f}, {-2.4f, 0, 3.0f}, {0, 1.9f, 3.4f}, {0, 0.4f, 6.4f}};
      for (const vec3& k : knobs) { const vec3 o = vec3(0, y, 3.0f), d = glm::normalize(k - vec3(0, 0, 3.0f));
        pointed(*P, {o + d * 1.6f, o + (k - vec3(0, 0, 3.0f)) + d * 1.2f}, std::fabs(d.y) > 0.5f ? vec3(1, 0, 0) : vec3(0, 1, 0), 0.7f, 0.7f, dk, dk, 4); }
      break;
    }
    case VERDANT:   // a broad leaf, with its midrib
      flat({{0, -0.3f}, {2.4f, 1.0f}, {4.6f, 3.6f}, {4.8f, 6.0f}, {2.6f, 8.4f}, {0, 10.0f}, {-2.6f, 8.4f}, {-4.8f, 6.0f}, {-4.6f, 3.6f}, {-2.4f, 1.0f}}, 0.5f, c);
      pointed(*P, {{0, y, -0.2f}, {0, y, 5}, {0, y, 9.4f}}, vec3(1, 0, 0), 0.4f, 0.35f, dk, dk, 4, 0, mat3(1), 0.6f);
      break;
    case SAND:   // a flat rounded paddle
      flat({{0, -0.3f}, {4.2f, 2.0f}, {6.2f, 4.2f}, {3.2f, 7.2f}, {0, 8.6f}, {-3.2f, 7.2f}, {-6.2f, 4.2f}, {-4.2f, 2.0f}}, 1.1f, c);
      break;
    case STORM:   // a forked bolt, its prongs crackling
      pointed(*P, {{0, y, -0.3f}, {0.9f, y, 3.0f}, {-0.6f, y, 5.6f}, {0.4f, y, 9.0f}}, vec3(0, 1, 0), 0.9f, 0.6f, c, lt, 4, K.glow ? glowCol(K.glow) : 0, mat3(1), 0.35f);
      for (float s : {-1.f, 1.f}) pointed(*P, {{s * 0.4f, y, 1.0f}, {s * 3.0f, y, 2.4f}, {s * 2.4f, y, 4.6f}, {s * 6.0f, y, 7.0f}}, vec3(0, 1, 0), 0.7f, 0.5f, c, lt, 4, K.glow ? glowCol(K.glow) : 0, mat3(1), 0.35f);
      break;
    case TIDE:   // a fish's fluke
      flat({{0, -0.3f}, {1.4f, 1.2f}, {5.0f, 4.0f}, {6.6f, 7.6f}, {3.6f, 6.6f}, {0, 4.8f}, {-3.6f, 6.6f}, {-6.6f, 7.6f}, {-5.0f, 4.0f}, {-1.4f, 1.2f}}, 0.7f, c);
      break;
    default:   // the End's arrowhead, barbed
      flat({{0, 8.4f}, {6.2f, 1.4f}, {1.5f, 2.6f}, {0.9f, -0.3f}, {-0.9f, -0.3f}, {-1.5f, 2.6f}, {-6.2f, 1.4f}}, 1.0f, c);
      if (K.glow) flat({{0, 6.4f}, {1.2f, 3.4f}, {0, 2.0f}, {-1.2f, 3.4f}}, 1.2f, glowCol(K.glow));
  }
}

// ------------------------------------------------------------------ legs: thighs, shins, feet and hooked claws
void shapeLegs(Build& B) {
  auto is = [](const char* pre) { return [pre](const RigPart& p) { return p.name.rfind(pre, 0) == 0 && p.name.size() == std::string(pre).size() + 2; }; };
  B.each(is("leg"), [](Part& P) {   // the upper leg: tapering to the knee
    Loft L; L.axis = 1; L.bevU = L.bevV = 1.3f; L.round = 1; L.dome[0] = 0.6f;
    L.keys = {{0, 0.8f, 0.84f, 0, -0.45f}, {0.25f, 0.72f, 0.78f, 0, -0.3f}, {0.7f, 0.9f, 0.94f}, {1, 1, 1}};
    P.loft(L);
  });
  B.each(is("thigh"), [](Part& P) {   // the muscle over it
    Loft L; L.axis = 1; L.bevU = L.bevV = 2.0f; L.round = 1; L.dome[1] = 0.8f;
    L.keys = {{0, 0.48f, 0.5f, 0, 0.2f}, {0.3f, 0.86f, 0.9f}, {0.62f, 1.06f, 1.06f}, {1, 1, 1}};
    P.loft(L);
  });
  B.each(is("shin"), [](Part& P) {   // the shin: from the knee down to a slim ankle
    Loft L; L.axis = 1; L.bevU = L.bevV = 1.1f; L.round = 1;
    L.keys = {{0, 0.6f, 0.68f, 0, 0.85f}, {0.3f, 0.68f, 0.76f, 0, 0.5f}, {0.75f, 0.84f, 0.88f, 0, -0.2f}, {1, 0.8f, 0.84f, 0, -0.4f}};
    P.loft(L);
  });
  B.each(is("foot"), [](Part& P) {   // the foot: low and broad at the toes, a heel behind
    Loft L; L.bevU = 0.9f; L.bevV = 0.6f; L.round = 0.8f; L.dome[0] = 0.4f; L.dome[1] = 0.5f;
    L.keys = {{0, 1.05f, 0.7f, 0, -0.25f, 0.7f}, {0.35f, 0.95f, 0.9f, 0, 0, 0.72f}, {0.75f, 0.8f, 1, 0, 0, 0.75f}, {1, 0.6f, 0.75f, 0, 0.1f, 0.8f}};
    P.loft(L);
  });
  B.each([](const RigPart& p) { return p.name.rfind("claw", 0) == 0; }, [](Part& P) {   // a talon hooking down to a point
    const u32 c = P.mean(), tip = shadeCol(c, 0.72f);
    pointed(P, {{0, 0, 0.1f}, {0, -0.05f, -0.8f}, {0, -0.45f, -1.55f}, {0, -1.0f, -1.95f}}, vec3(1, 0, 0), 0.38f, 0.5f, c, tip, 4, 0, mat3(1), 0.45f);
  });
}

// ------------------------------------------------------------------ wings: bones tapering out, membranes cut in between
void shapeWings(Build& B) {
  for (const char* S : {"R", "L"}) {
    const std::string w = std::string("wing") + S;
    if (Part* P = B.part(w)) P->loft(outward(*P, {{0, 1, 1}, {0.5f, 0.6f, 0.6f}, {0.88f, 0.82f, 0.82f}, {1, 0.66f, 0.66f}}, 0.6f, 0.5f, 0.4f));
    if (Part* P = B.part(w + "2")) P->loft(outward(*P, {{0, 0.9f, 0.9f}, {0.5f, 0.56f, 0.56f}, {0.92f, 0.82f, 0.82f}, {1, 0.6f, 0.6f}}, 0.45f, 0.4f, 0.3f));
    for (const char* f : {"f0", "f1", "f2"}) if (Part* P = B.part(w + f))   // a finger: tapering to a point
      P->loft(outward(*P, {{0, 0.9f, 0.9f}, {0.15f, 0.8f, 0.8f}, {0.9f, 0.4f, 0.4f}, {1, 0.08f, 0.08f}}, 0, 0.2f, 0, 0));
    if (Part* P = B.part(w + "c")) {   // the thumb's hooked claw at the wrist
      const u32 c = P->mean();
      pointed(*P, {{0, 0, 0.2f}, {0, 0.15f, -1.4f}, {0, -0.25f, -2.6f}, {0, -0.7f, -3.2f}}, vec3(1, 0, 0), 0.55f, 0.5f, c, shadeCol(c, 0.75f), 4, 0, mat3(1), 0.4f);
    }
    // the skins, from the root (t 0) out: as deep as the box (1) where they reach the next bone, cut in between
    if (Part* P = B.part(w + "m")) membrane(*P, {{0, 1}, {0.55f, 0.76f}, {1, 0.86f}});
    if (Part* P = B.part(w + "2m")) membrane(*P, {{0, 1}, {0.5f, 0.78f}, {1, 0.7f}});
    if (Part* P = B.part(w + "f0m")) membrane(*P, {{0, 0.12f}, {0.5f, 0.46f}, {0.86f, 0.82f}, {1, 0.56f}});
    if (Part* P = B.part(w + "f1m")) membrane(*P, {{0, 0.1f}, {0.5f, 0.36f}, {0.84f, 0.62f}, {1, 0.36f}});
    if (Part* P = B.part(w + "f2m")) membrane(*P, {{0, 0.72f}, {0.5f, 0.6f}, {1, 0.74f}});
  }
}

// ------------------------------------------------------------------ a drake's saddle and girth
void shapeSaddle(Build& B) {
  if (Part* P = B.part("saddle")) {   // a seat dipping between a pommel and a cantle, flaps down the sides
    Loft L; L.bevU = 1.2f; L.bevV = 0.5f; L.round = 1;
    L.keys = {{0, 0.62f, 1.6f, 0, 0.6f, 0.8f}, {0.2f, 0.9f, 1.0f, 0, 0.25f, 0.8f}, {0.55f, 1, 0.8f, 0, -0.1f, 0.8f}, {0.85f, 0.95f, 1.1f, 0, 0.05f, 0.8f}, {1, 0.8f, 1.7f, 0, 0.45f, 0.8f}};
    P->loft(L);
    const u32 c = shadeCol(P->colour(0, 0.5f, 0.5f), 0.92f);
    for (float s : {-1.f, 1.f}) {
      const float x = s * 6.4f;
      P->plate({{x, P->mn.y + 0.3f, -4.2f}, {x, P->mn.y + 0.3f, 0.6f}, {x, P->mn.y - 3.2f, 0.0f}, {x, P->mn.y - 3.4f, -3.6f}}, vec3(1, 0, 0), 0.3f, c);
    }
  }
  if (Part* P = B.part("girth")) {   // the strap round the waist
    Loft L; L.axis = 1; L.bevU = 0.6f; L.bevV = 0.4f; L.round = 1;
    L.keys = {{0, 0.62f, 1}, {0.2f, 0.9f, 1}, {0.6f, 0.98f, 1}, {1, 0.9f, 1}};
    P->loft(L);
  }
}

void shapeDragon(Build& B) {
  Look K; K.el = elementOf(B.M);
  if (K.el == EMBER) { if (Part* e = B.part("eyeL")) K.glow = vividest(*e); }
  else if (K.el == STORM) { if (Part* e = B.part("eyeL")) K.glow = lightest(*e); }
  else if (K.el == ENDER) { if (Part* h = B.part("hornL")) K.glow = vividest(*h); }
  shapeTorso(B);
  shapeHead(B, K);
  shapeHorns(B, K);
  shapeFrills(B, K);
  shapeSpines(B, K);
  shapeTail(B, K);
  shapeLegs(B);
  shapeWings(B);
  shapeSaddle(B);
}
} // namespace

// budgets: the whole creature, every part built (a drake counts its saddle and girth; a scarred one's arrows are voxels),
// about 10% over the most any of them is now (dragons 5,300 - 5,800, drakes 5,550 - 6,020). Big bosses, so about three
// times a farm animal; for scale, the voxel dragon is many times that.
void dragonSpecies(std::vector<Species>& out) {
  static const char* const KEYS[16] = {"frost_dragon", "frost_drake", "ember_dragon", "ember_drake", "ender_dragon", "ender_drake", "bog_dragon", "bog_drake",
                                       "verdant_dragon", "verdant_drake", "sand_dragon", "sand_drake", "storm_dragon", "storm_drake", "tide_dragon", "tide_drake"};
  for (int i = 0; i < 16; i++) out.push_back({KEYS[i], i & 1 ? 6600u : 6400u, shapeDragon});
}

} // namespace dq::lpc
