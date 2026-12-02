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
#include "assets/creature_lowpoly_small.h"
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
// on face f (0 +x, 1 -x, 2 top, 3 bottom, 4 back, 5 front) at a point of the part's box
u32 colAt3(const Part& P, int f, vec3 p) {
  const vec3 q = glm::clamp((p - P.mn) / glm::max(P.mx - P.mn, vec3(1e-3f)), vec3(0.02f), vec3(0.98f));
  switch (f) {
    case 0: return P.colour(0, 1 - q.z, 1 - q.y);
    case 1: return P.colour(1, q.z, 1 - q.y);
    case 2: return P.colour(2, q.x, q.z);
    case 3: return P.colour(3, 1 - q.x, q.z);
    case 4: return P.colour(4, q.x, 1 - q.y);
    default: return P.colour(5, 1 - q.x, 1 - q.y);
  }
}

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
  tubeOf(P, pts, w, sides, true, false, X);   // (its root closed: open, its ring showed where the part it grows from curves away)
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
// One torso: the body's loft over the whole of the chest, the waist and the haunches (the chest, haunch and belly parts
// are shaped as nothing of their own, so there is one surface and no seam where their boxes met; its underside is
// painted from the belly's picture as the body's is). Deep and rounded at the chest, rising at the front to the neck,
// slimmer and tucked up at the waist, wide over the hind legs, rising again into the tail.
void shapeTorso(Build& B) {
  Part* P = B.part("body");
  Part* C = B.part("chest");
  Part* H = B.part("haunch");
  B.part("belly");
  if (!P) return;
  vec3 lo = P->mn, hi = P->mx;
  for (const Part* q : {C, H}) if (q) { lo = glm::min(lo, q->mn); hi = glm::max(hi, q->mx); }
  lo.z -= 0.6f; hi.z += 0.5f;
  Loft L; L.ownBox = true; L.mn = lo; L.mx = hi;
  L.bevU = 3.6f; L.bevV = 3.4f; L.round = 1; L.puff = 0.3f; L.dome[0] = 1.2f; L.dome[1] = 0.6f;
  const float hx = (hi.x - lo.x) * 0.5f, hy = (hi.y - lo.y) * 0.5f, cy = (hi.y + lo.y) * 0.5f, len = hi.z - lo.z;
  // (z, half width, half height, middle's height, the back's and the belly's width) along it, from the neck to the tail
  struct Sec { float z, w, h, y, top, bot; };
  const Sec S[] = {{-17.6f, 4.4f, 4.1f, 2.6f, 0.85f, 0.7f}, {-14, 7.4f, 6.6f, 0.9f, 0.88f, 0.76f}, {-9, 8.7f, 7.45f, 0.35f, 0.88f, 0.78f}, {-4, 7.9f, 6.9f, 0.6f, 0.88f, 0.84f},
                   {0, 6.4f, 6.0f, 1.0f, 0.9f, 0.88f}, {4.5f, 7.1f, 6.3f, 0.85f, 0.88f, 0.86f}, {8.5f, 7.8f, 6.6f, 0.7f, 0.86f, 0.82f}, {12.6f, 5.6f, 4.6f, 1.4f, 0.85f, 0.8f},
                   {14.2f, 3.6f, 3.4f, 2.0f, 0.85f, 0.8f}};
  for (const Sec& s : S) L.keys.push_back({clampv((s.z - lo.z) / len, 0.f, 1.f), s.w / hx, s.h / hy, 0, s.y - cy, s.top, s.bot});
  P->loft(L);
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
  if (Part* P = B.part("head")) {   // a domed skull narrowing to the snout, rounded at the back, cheekbones under the eyes
    Loft L; L.bevU = 2.6f; L.bevV = 2.4f; L.round = 1; L.dome[1] = 0.9f;
    L.keys = {{0, 0.62f, 0.74f, 0, -0.4f, 0.72f, 0.9f}, {0.47f, 0.84f, 0.95f, 0, 0, 0.7f, 0.96f}, {0.8f, 0.98f, 1, 0, 0, 0.72f, 1}, {1, 0.88f, 0.9f, 0, 0, 0.75f, 1}};
    P->loft(L);
    const u32 cheek = shadeCol(P->colour(0, 0.5f, 0.6f), 0.94f);
    for (float s : {-1.f, 1.f})   // a cheekbone: a ridge from under the eye back to the jaw's hinge
      tubeOf(*P, {{{s * 4.0f, -0.5f, -6.4f}, 0.55f, 0.35f, cheek}, {{s * 4.95f, -0.85f, -3.6f}, 0.75f, 0.55f, cheek}, {{s * 5.0f, -1.25f, -0.9f}, 0.65f, 0.5f, cheek},
                  {{s * 4.5f, -1.5f, 0.6f}, 0.3f, 0.3f, cheek}}, vec3(0, 1, 0), 4, true, true);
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
  if (Part* P = B.part("snout")) {   // a wedge of a muzzle: deep where it leaves the skull, its ridge sloping down to a rounded nose
    Loft L; L.bevU = 1.4f; L.bevV = 1.0f; L.round = 0.8f; L.dome[0] = 0.5f;
    L.keys = {{0, 0.66f, 0.64f, 0, -0.55f, 0.62f}, {0.12f, 0.76f, 0.74f, 0, -0.4f, 0.62f}, {0.55f, 0.86f, 0.92f, 0, 0, 0.66f}, {1, 1.08f, 1.22f, 0, 0.35f, 0.8f}};
    P->loft(L);
  }
  if (Part* P = B.part("jaw")) {   // the lower jaw: a V under it, narrowing to the chin, deeper at its hinge, its top up to the snout's
    Loft L; L.ownBox = true; L.mn = P->mn; L.mx = P->mx; L.mx.y += 0.35f;
    L.bevU = 1.2f; L.bevV = 0.8f; L.round = 0.8f; L.dome[0] = 0.4f;
    L.keys = {{0, 0.5f, 0.6f, 0, 0.15f, 1, 0.6f}, {0.2f, 0.84f, 0.92f, 0, 0, 1, 0.66f}, {0.7f, 1, 1, 0, 0, 1, 0.72f}, {1, 1, 1.2f, 0, -0.25f, 1, 0.75f}};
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
    const u32 web = B.meanOf(s > 0 ? "wingRm" : "wingLm", c), rib = shadeCol(web, 0.72f);   // (a webbed frill: its wings' skin)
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
        P->plate({{0, 0, 0}, {0, -1.3f, 0.6f}, {0, -1.9f, 2.0f}, {0, -1.4f, 4.2f}, {0, 0.3f, 6.2f}, {0, 1.8f, 4.0f}, {0, 2.0f, 1.8f}, {0, 1.3f, 0.5f}}, N, 0.24f, web);
        pointed(*P, {{0, 0, 0.2f}, {0, 0.1f, 3.0f}, {0, 0.3f, 5.6f}}, vec3(1, 0, 0), 0.22f, 0.22f, rib, rib, 4, 0, mat3(1), 0.6f);
        break;
      case SAND:   // a wide rounded fan, ribbed
        P->plate({{0, 0, 0}, {0, -2.2f, 0.4f}, {0, -3.0f, 2.4f}, {0, -1.8f, 4.4f}, {0, 0, 5.0f}, {0, 1.8f, 4.4f}, {0, 3.0f, 2.4f}, {0, 2.2f, 0.4f}}, N, 0.24f, web);
        for (float a : {-0.9f, 0.0f, 0.9f}) pointed(*P, {{0, 0, 0}, {0, std::sin(a) * 4.8f, std::cos(a) * 4.8f}}, vec3(1, 0, 0), 0.24f, 0.24f, dk, dk, 4, 0, mat3(1), 0.7f);
        break;
      case STORM:   // jagged prongs
        for (int i = 0; i < 2; i++) { const float y = -1.0f + i * 2.0f, v = i ? 1.f : -1.f;
          pointed(*P, {{0, y * 0.5f, 0}, {0, y + v * 0.4f, 2.0f}, {0, y - v * 0.6f, 3.4f}, {0, y + v * 1.3f, 5.4f}}, W, 0.5f, 0.32f, c, lt, 4, K.glow ? glowCol(K.glow) : 0); }
        break;
      case TIDE:   // a webbed fin, tall and swept back, its rays standing out past the web
        P->plate({{0, -0.4f, 0}, {0, -2.4f, 1.2f}, {0, -2.8f, 3.6f}, {0, -1.0f, 5.6f}, {0, 1.6f, 5.8f}, {0, 3.2f, 3.8f}, {0, 2.4f, 0.6f}}, N, 0.2f, web);
        for (float a : {-1.0f, -0.35f, 0.3f, 0.95f}) pointed(*P, {{0, 0, 0}, {0, std::sin(a) * 6.0f, std::cos(a) * 6.0f}}, vec3(1, 0, 0), 0.22f, 0.22f, rib, rib, 4, 0, mat3(1), 0.5f);
        break;
      default:   // the End's: three sharp spikes, a dark web between
        P->plate({{0, -1.8f, 0}, {0, -2.0f, 2.4f}, {0, 0, 3.0f}, {0, 2.0f, 2.4f}, {0, 1.8f, 0}}, N, 0.2f, shadeCol(web, 0.8f));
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
  // the tip stands upright, a fin at the end of the tail, so it reads from the side: outlines given as (across, along) are
  // laid up and down (y) and along (z)
  const float y = 0.2f, up = 0.75f;
  const vec3 Nx(1, 0, 0);
  auto flat = [&](std::vector<vec2> az, float thick, u32 col) { std::vector<vec3> o; for (vec2 p : az) o.push_back({0, y + p.x * up, p.y}); P->plate(o, Nx, thick, col); };
  switch (K.el) {
    case FROST:   // a spray of crystals
      pointed(*P, {{0, y, -0.4f}, {0, y + 0.2f, 5}, {0, y + 0.3f, 8.8f}}, vec3(0, 1, 0), 1.0f, 0.8f, lt, mixCol(lt, c, 0.3f), 4, 0, mat3(1), 0.8f);
      for (float s : {-1.f, 1.f}) pointed(*P, {{0, y + s * 0.4f, 0.2f}, {0, y + s * 2.4f, 3.6f}, {0, y + s * 4.2f, 6.2f}}, vec3(1, 0, 0), 0.7f, 0.6f, lt, mixCol(lt, c, 0.4f), 4, 0, mat3(1), 0.8f);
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
      pointed(*P, {{0, y, -0.2f}, {0, y, 5}, {0, y, 9.4f}}, vec3(0, 1, 0), 0.35f, 0.4f, dk, dk, 4, 0, mat3(1), 0.6f);
      break;
    case SAND:   // a flat rounded paddle
      flat({{0, -0.3f}, {4.2f, 2.0f}, {6.2f, 4.2f}, {3.2f, 7.2f}, {0, 8.6f}, {-3.2f, 7.2f}, {-6.2f, 4.2f}, {-4.2f, 2.0f}}, 1.1f, c);
      break;
    case STORM:   // a forked bolt, its prongs crackling
      pointed(*P, {{0, y, -0.3f}, {0, y + 0.9f, 3.0f}, {0, y - 0.6f, 5.6f}, {0, y + 0.4f, 9.0f}}, vec3(1, 0, 0), 0.9f, 0.6f, c, lt, 4, K.glow ? glowCol(K.glow) : 0, mat3(1), 0.35f);
      for (float s : {-1.f, 1.f}) pointed(*P, {{0, y + s * 0.4f, 1.0f}, {0, y + s * 2.4f, 2.4f}, {0, y + s * 1.9f, 4.6f}, {0, y + s * 4.6f, 7.0f}}, vec3(1, 0, 0), 0.7f, 0.5f, c, lt, 4, K.glow ? glowCol(K.glow) : 0, mat3(1), 0.35f);
      break;
    case TIDE: {   // a fish's fluke, upright, its lower lobe shorter, down only as far as the tail's underside (as tall as the
                   // upper one, it had gone a pixel and a half into the ground the tail lies on)
      const float low = clampv((y - P->mn.y) / (6.6f * up), 0.15f, 1.f);
      std::vector<vec3> o;
      for (vec2 p : std::vector<vec2>{{0, -0.3f}, {1.4f, 1.2f}, {5.0f, 4.0f}, {6.6f, 7.6f}, {3.6f, 6.6f}, {0, 4.8f}, {-3.6f, 6.6f}, {-6.6f, 7.6f}, {-5.0f, 4.0f}, {-1.4f, 1.2f}})
        o.push_back({0, y + p.x * up * (p.x < 0 ? low : 1.f), p.y});
      P->plate(o, Nx, 0.7f, c);
      break;
    }
    default:   // the End's arrowhead, barbed
      flat({{0, 8.4f}, {6.2f, 1.4f}, {1.5f, 2.6f}, {0.9f, -0.3f}, {-0.9f, -0.3f}, {-1.5f, 2.6f}, {-6.2f, 1.4f}}, 1.0f, c);
      if (K.glow) flat({{0, 6.4f}, {1.2f, 3.4f}, {0, 2.0f}, {-1.2f, 3.4f}}, 1.2f, glowCol(K.glow));
  }
}

// ------------------------------------------------------------------ legs: bent at the knee and the hock, on digitigrade feet
// The rig's legs are straight columns of boxes; each segment is laid along a slant of its own so the leg reads bent: a
// hind leg's thigh forward and down to the knee, its shin back to a raised hock and forward again to the ankle, its foot
// the long toes it stands on, the heel up off the ground; a foreleg's upper arm back to the elbow, its forearm forward to
// the wrist, its forefoot the same. ov: where each cross-section's middle lies front to back (z, -: forward).
void shapeLegs(Build& B) {
  auto is = [](const char* pre) { return [pre](const RigPart& p) { return p.name.rfind(pre, 0) == 0 && p.name.size() == std::string(pre).size() + 2; }; };
  auto hind = [](const Part& P) { return P.rig().name.find('B') != std::string::npos; };
  B.each(is("leg"), [&](Part& P) {   // the thigh (a hind leg's, forward to the knee) or the upper arm (back to the elbow)
    Loft L; L.axis = 1; L.bevU = L.bevV = 1.4f; L.round = 1; L.dome[0] = 0.6f;
    if (hind(P)) L.keys = {{0, 0.74f, 0.8f, 0, -1.8f}, {0.12f, 0.72f, 0.78f, 0, -1.6f}, {0.55f, 0.86f, 0.95f, 0, -0.6f}, {1, 1, 1.15f}};
    else L.keys = {{0, 0.74f, 0.8f, 0, 1.5f}, {0.12f, 0.72f, 0.78f, 0, 1.4f}, {0.5f, 0.82f, 0.9f, 0, 0.6f}, {1, 1, 1.1f}};
    P.loft(L);
  });
  B.each(is("thigh"), [&](Part& P) {   // the muscle over it, following its slant
    const float k = hind(P) ? -1.f : 1.f;
    Loft L; L.axis = 1; L.bevU = L.bevV = 2.0f; L.round = 1; L.dome[1] = 0.8f;
    L.keys = {{0, 0.5f, 0.55f, 0, k * 0.9f}, {0.4f, 0.95f, 1.0f, 0, k * 0.4f}, {0.75f, 1.05f, 1.05f}, {1, 0.95f, 0.95f}};
    P.loft(L);
  });
  B.each(is("shin"), [&](Part& P) {   // a hind shin back to the hock and down to the ankle; a forearm forward to the wrist
    const float c = -(P.mn.z + P.mx.z) * 0.5f;   // (offsets from the box's middle line, which is off the knee's)
    Loft L; L.axis = 1; L.bevU = L.bevV = 1.1f; L.round = 1;
    if (hind(P)) L.keys = {{0, 0.55f, 0.58f, 0, c + 0.5f}, {0.42f, 0.66f, 0.7f, 0, c + 1.6f}, {0.5f, 0.6f, 0.62f, 0, c + 1.6f}, {1, 0.78f, 0.8f, 0, c - 1.8f}};
    else L.keys = {{0, 0.62f, 0.66f, 0, c - 0.4f}, {0.15f, 0.6f, 0.62f, 0, c - 0.3f}, {0.5f, 0.66f, 0.7f, 0, c + 0.6f}, {1, 0.78f, 0.8f, 0, c + 1.5f}};
    P.loft(L);
  });
  B.each(is("foot"), [](Part& P) {   // the foot: long toes on the ground, the heel raised behind the ankle; digits out to the claws
    Loft L; L.bevU = 0.8f; L.bevV = 0.5f; L.round = 0.8f; L.dome[0] = 0.3f; L.dome[1] = 0.4f;
    L.keys = {{0, 0.95f, 0.5f, 0, -0.35f, 0.7f}, {0.3f, 0.8f, 0.6f, 0, -0.15f, 0.72f}, {0.62f, 0.62f, 0.7f, 0, 0.25f, 0.75f}, {1, 0.5f, 0.5f, 0, 0.6f, 0.8f}};
    P.loft(L);
    const u32 c = shadeCol(colAt3(P, 2, vec3(0, P.mx.y, P.mn.z + 1)), 0.95f);
    // (the toes lie on the ground, the foot's underside: laid lower, their undersides had stood a pixel into it)
    const float up = std::max(0.f, P.mn.y + 0.05f - (-0.6f - 0.32f * 1.42f));
    for (float x : {-1.55f, 0.f, 1.55f})
      tubeOf(P, {{{x * 0.45f, -0.25f + up, -1.4f}, 0.5f, 0.38f, c}, {{x * 0.85f, -0.5f + up, -3.4f}, 0.48f, 0.36f, c}, {{x, -0.6f + up, -4.75f}, 0.38f, 0.32f, c}}, vec3(1, 0, 0), 4, true, true);   // (closed at the root: it stands out of the foot's narrow front)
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
    if (Part* P = B.part(w + "m")) membrane(*P, {{0, 1}, {0.5f, 0.76f}, {1, 0.6f}});
    if (Part* P = B.part(w + "2m")) membrane(*P, {{0, 1}, {0.5f, 0.78f}, {1, 0.7f}});
    if (Part* P = B.part(w + "f0m")) membrane(*P, {{0, 0.12f}, {0.5f, 0.46f}, {0.86f, 0.82f}, {1, 0.56f}});
    if (Part* P = B.part(w + "f1m")) membrane(*P, {{0, 0.1f}, {0.5f, 0.36f}, {0.84f, 0.62f}, {1, 0.36f}});
    if (Part* P = B.part(w + "f2m")) membrane(*P, {{0, 0.72f}, {0.5f, 0.6f}, {1, 0.74f}});
  }
}

// ------------------------------------------------------------------ a drake's saddle and girth
void shapeSaddle(Build& B) {
  if (Part* P = B.part("saddle")) {   // a seat dipping between a pommel and a cantle, on the torso's back; flaps down the sides
    Loft L; L.ownBox = true; L.mn = P->mn + vec3(0, 1.1f, 0); L.mx = P->mx + vec3(0, 1.1f, 0);
    L.bevU = 1.2f; L.bevV = 0.5f; L.round = 1;
    L.keys = {{0, 0.62f, 1.6f, 0, 1.0f, 0.8f}, {0.2f, 0.9f, 1.0f, 0, 0.55f, 0.8f}, {0.55f, 1, 0.8f, 0, 0.0f, 0.8f}, {0.85f, 0.95f, 1.1f, 0, -0.1f, 0.8f}, {1, 0.8f, 1.7f, 0, 0.2f, 0.8f}};
    P->loft(L);
    const u32 c = shadeCol(P->colour(0, 0.5f, 0.5f), 0.92f);
    for (float s : {-1.f, 1.f}) {   // (leaning out as the torso widens under them)
      auto at = [&](float y, float z) { return vec3(s * (6.2f + (7.6f - y) * 0.47f), y, z); };
      P->plate({at(7.6f, -4.4f), at(7.6f, 0.6f), at(4.2f, 0.0f), at(4.0f, -3.8f)}, glm::normalize(vec3(s, 0.47f, 0)), 0.3f, c);
    }
  }
  if (Part* P = B.part("girth")) {   // the strap round the waist, close over the torso
    Loft L; L.axis = 1; L.ownBox = true; L.mn = vec3(-8.4f, -6.6f, P->mn.z); L.mx = vec3(8.4f, 7.8f, P->mx.z);
    L.bevU = 0.6f; L.bevV = 0.4f; L.round = 1;
    L.keys = {{0, 0.55f, 1}, {0.12f, 0.85f, 1}, {0.45f, 1, 1}, {0.8f, 0.95f, 1}, {1, 0.62f, 1}};
    P->loft(L);
  }
}

// a scarred one's arrows (its look's "v_g" shafts, each with two "v_f" flights crossed at its back): a thin round shaft
// along its box, pointed at its front end, and each flight a flat vane, broad at the back
void shapeArrows(Build& B) {
  for (const RigPart& r : B.M.parts) {
    const bool shaft = r.name.rfind("v_g", 0) == 0, flight = r.name.rfind("v_f", 0) == 0;
    if (!shaft && !flight) continue;
    Part* P = B.part(r.name);
    if (!P) continue;
    const vec3 n = P->mx - P->mn, c = (P->mn + P->mx) * 0.5f;
    const int L = n.x >= n.y && n.x >= n.z ? 0 : n.y >= n.z ? 1 : 2, thin = n.x <= n.y && n.x <= n.z ? 0 : n.y <= n.z ? 1 : 2;
    vec3 a = c, b = c, nrm(0); a[L] = P->mn[L]; b[L] = P->mx[L]; nrm[thin] = 1;
    const u32 col = P->mean();
    if (shaft) {
      const vec3 w = L == 0 ? vec3(0, 1, 0) : vec3(1, 0, 0), d = glm::normalize(b - a);
      const float rad = std::max(0.16f, std::min(n[(L + 1) % 3], n[(L + 2) % 3]) * 0.24f);
      P->tube({{a + d * 0.9f, w, rad, rad, col}, {b, w, rad, rad, col}}, 6, false, true);
      P->tube({{a, w, 0.02f, 0.02f, shadeCol(col, 0.7f)}, {a + d * 0.9f, w, rad * 1.5f, rad * 1.5f, shadeCol(col, 0.7f)}}, 6, false, true);   // (its head)
    } else sm::leaf(*P, b, a, nrm, n[3 - L - thin] * 0.48f, std::max(0.12f, n[thin] * 0.5f), col, 0.3f);
  }
}

void shapeDragon(Build& B) {
  B.calm = 0.45f;   // (the scales' pictures are a busy checker up close: eased toward each part's own colour)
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
  shapeArrows(B);
}
// A hatchling's proportions (LowPolyCreature::baby; creatureBase makes the whole of it small): a big head on a short neck,
// stubby wings, a shorter tail, short thick legs (the body lowered onto them so its feet stay on the ground), nubs of
// horns and spines. Per part, in its own space (blocks): its "shape" changes only its own pieces and moves where its
// children hang from it; its "grow" is carried down to everything that hangs from it (a head's horns grow with it).
void dragonBaby(const RigModel& M, std::vector<mat4>& out) {
  constexpr float LEGS = 0.78f;
  auto legSeg = [](const std::string& n, const char* pre) { return n.rfind(pre, 0) == 0 && n.size() == std::string(pre).size() + 2; };
  auto shapeOf = [&](const RigPart& p) -> vec3 {
    const std::string& n = p.name;
    if (n == "neck1" || n == "neck2") return vec3(0.86f, 0.86f, 0.62f);
    if (legSeg(n, "leg") || legSeg(n, "shin") || legSeg(n, "thigh")) return vec3(1.12f, LEGS, 1.12f);
    if (legSeg(n, "foot")) return vec3(1.1f, 1, 1.1f);
    if (n.rfind("spine", 0) == 0 || n == "hornL" || n == "hornR") return vec3(0.55f);
    if (n.rfind("frill", 0) == 0) return vec3(0.8f);
    return vec3(1);
  };
  auto growOf = [](const RigPart& p) {
    const std::string& n = p.name;
    return n == "head" ? 1.5f : n == "wingR" || n == "wingL" ? 0.62f : n == "tail1" ? 0.85f : 1.f;
  };
  auto restOf = [](const RigPart& p) {
    mat4 R(1);
    if (p.rest.y) R = glm::rotate(R, p.rest.y, vec3(0, 1, 0));
    if (p.rest.x) R = glm::rotate(R, p.rest.x, vec3(1, 0, 0));
    if (p.rest.z) R = glm::rotate(R, p.rest.z, vec3(0, 0, 1));
    return R;
  };
  const size_t n = M.parts.size();
  const float drop = 12.f * (1 - LEGS) / 16;   // (a thigh and a shin, 6 px each, shortened)
  std::vector<mat4> carry(n, mat4(1));
  out.assign(n, mat4(1));
  for (size_t i = 0; i < n; i++) {
    const RigPart& p = M.parts[i];
    mat4 C;
    if (p.parent < 0 || p.parent >= (int)i) C = glm::translate(mat4(1), vec3(0, -drop, 0));
    else {
      const mat4 R = restOf(p), A = glm::translate(mat4(1), p.pivot) * R;
      C = glm::inverse(A) * carry[p.parent] * A;
      const vec3 d = p.pivot * (shapeOf(M.parts[p.parent]) - vec3(1));   // (the parent's shape moves where it hangs)
      if (glm::dot(d, d) > 1e-12f) C = C * glm::translate(mat4(1), vec3(glm::inverse(R) * vec4(d, 0)));
    }
    C = C * glm::scale(mat4(1), vec3(growOf(p)));
    carry[i] = C;
    out[i] = C * glm::scale(mat4(1), shapeOf(p));
  }
}

} // namespace

// budgets: the whole creature, every part built (a drake counts its saddle and girth, a scarred one its arrows),
// about 10% over the most any of them is now (dragons 5,300 - 5,800, drakes 5,550 - 6,020). Big bosses, so about three
// times a farm animal; for scale, the voxel dragon is many times that.
void dragonSpecies(std::vector<Species>& out) {
  static const char* const KEYS[16] = {"frost_dragon", "frost_drake", "ember_dragon", "ember_drake", "ender_dragon", "ender_drake", "bog_dragon", "bog_drake",
                                       "verdant_dragon", "verdant_drake", "sand_dragon", "sand_drake", "storm_dragon", "storm_drake", "tide_dragon", "tide_drake"};
  for (int i = 0; i < 16; i++) {
    Species sp{KEYS[i], i & 1 ? 6600u : 6400u, shapeDragon};
    sp.baby = dragonBaby;   // (a drake hatches; a dragon never is a baby, but the same proportions would do)
    out.push_back(sp);
  }
}

} // namespace dq::lpc
