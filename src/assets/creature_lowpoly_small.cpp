// assets/creature_lowpoly_small.cpp — the birds, the bees and the bats in the low-poly look (see creature_lowpoly.h), the
// helpers the small animals share (creature_lowpoly_small.h), and the list of every small animal shaped (smallSpecies:
// with the fish and the rest of the sea in creature_lowpoly_sea.cpp, the crawlers in creature_lowpoly_crawl.cpp).
// Profiles run along each part's box from its low end (t 0) to its high end (t 1): along z from the front, along y from
// the bottom, along x from the left. A variant shapes as its base; its own trappings ("v_") stay voxels.
#include "assets/creature_lowpoly_small.h"
#include <cmath>
#include <algorithm>

namespace dq::lpc {
namespace sm {

std::string kindOf(const Build& B) { return !B.M.lowPolyAs.empty() ? B.M.lowPolyAs : B.M.packBase.empty() ? B.M.key : B.M.packBase; }
vec2 stOf(const Part& P, int f, vec3 p) {
  const vec3 q = (p - P.mn) / glm::max(P.mx - P.mn, vec3(1e-3f));
  switch (f) {
    case 0: return {1 - q.z, 1 - q.y};
    case 1: return {q.z, 1 - q.y};
    case 2: return {q.x, q.z};
    case 3: return {1 - q.x, q.z};
    case 4: return {q.x, 1 - q.y};
    default: return {1 - q.x, 1 - q.y};
  }
}
u32 colAt(const Part& P, int f, vec3 p) { const vec2 s = stOf(P, f, p); return P.colour(f, clampv(s.x, 0.02f, 0.98f), clampv(s.y, 0.02f, 0.98f)); }
Loft loftOf(int axis, std::vector<Key> keys, float bevU, float bevV, float round) {
  Loft L; L.axis = axis; L.keys = std::move(keys); L.bevU = bevU; L.bevV = bevV; L.round = round;
  return L;
}
std::vector<Key> flipped(std::vector<Key> K) {
  for (Key& k : K) k.t = 1 - k.t;
  std::reverse(K.begin(), K.end());
  return K;
}
Key keyAt(const std::vector<Key>& K, float t) {
  if (K.empty()) return Key{t};
  if (t <= K.front().t) return K.front();
  if (t >= K.back().t) return K.back();
  for (size_t i = 1; i < K.size(); i++) if (t <= K[i].t) {
    const Key& a = K[i - 1]; const Key& b = K[i];
    const float k = (t - a.t) / std::max(1e-5f, b.t - a.t);
    auto L = [&](float x, float y) { return x + (y - x) * k; };
    return {t, L(a.su, b.su), L(a.sv, b.sv), L(a.ou, b.ou), L(a.ov, b.ov), L(a.wTop, b.wTop), L(a.wBot, b.wBot)};
  }
  return K.back();
}
void limb(Part& P, const std::vector<vec3>& pts, float r0, float r1, u32 col, int sides) {
  if (pts.size() < 2) return;
  std::vector<Ring> R;
  for (size_t i = 0; i < pts.size(); i++) {
    const float k = (float)i / (pts.size() - 1), r = r0 + (r1 - r0) * k;
    R.push_back({pts[i], vec3(0), r, r, i & 1 ? shadeCol(col, 0.95f) : col});
  }
  P.tube(R, sides, true, true);
}
void leaf(Part& P, vec3 root, vec3 tip, vec3 n, float w, float thick, u32 col, float at) {
  const vec3 d = tip - root;
  vec3 s = glm::cross(n, d);
  if (glm::dot(s, s) < 1e-8f) return;
  s = glm::normalize(s);
  const float b = std::min(0.95f, at + (1 - at) * 0.55f);
  P.plate({root + s * (w * 0.35f), root + d * at + s * w, root + d * b + s * (w * 0.55f), tip, root + d * b - s * (w * 0.55f), root + d * at - s * w, root - s * (w * 0.35f)},
          n, thick, col);
}
void toes(Part& P, vec3 from, const std::vector<vec3>& tips, float r, u32 col) {
  for (const vec3& t : tips) P.tube({{from, vec3(1, 0, 0), r, r * 0.7f, col}, {t, vec3(1, 0, 0), r * 0.45f, r * 0.4f, col}}, 4, false, true);
}

namespace {
// a part's box half-sizes
vec3 half(const Part& P) { return (P.mx - P.mn) * 0.5f; }

// ------------------------------------------------------------------ birds
// The perching birds (a parrot's rig: an upright body, wings hanging at its sides, a tail hanging behind), the duck,
// the turkey and the moa (a level body, wings folded along it). Every bird: a rounded head, its own beak, thin legs on
// toes.
bool hooked(const std::string& k) { return k.rfind("parrot", 0) == 0 || k == "bald_eagle"; }

void birdBeak(Part& P, const std::string& k) {
  const vec3 h = half(P);
  std::vector<Key> K;
  if (k == "toucan") K = {{0, 0.24f, 0.26f, 0, -0.55f * h.y, 0.8f}, {0.3f, 0.7f, 0.68f, 0, -0.12f * h.y, 0.85f}, {0.7f, 0.92f, 0.95f, 0, 0, 0.9f}, {1, 1, 1}};
  else if (k == "hummingbird") K = {{0, 0.3f, 0.3f}, {0.75f, 0.75f, 0.75f}, {1, 1, 1}};
  else if (hooked(k)) K = {{0, 0.3f, 0.28f, 0, -0.62f * h.y, 0.7f}, {0.3f, 0.72f, 0.62f, 0, -0.2f * h.y, 0.75f}, {0.7f, 0.95f, 0.95f, 0, 0, 0.85f}, {1, 1, 1}};
  else if (k == "seagull") K = {{0, 0.3f, 0.32f, 0, -0.32f * h.y, 0.8f}, {0.16f, 0.45f, 0.62f, 0, 0.0f, 0.8f}, {0.5f, 0.7f, 0.7f, 0, 0.05f * h.y, 0.85f}, {1, 1, 1}};
  else if (k == "turkey" || k == "moa") K = {{0, 0.32f, 0.36f, 0, -0.3f * h.y, 0.75f}, {0.45f, 0.75f, 0.75f, 0, -0.06f * h.y, 0.8f}, {1, 1, 1}};
  else K = {{0, 0.24f, 0.32f, 0, -0.12f * h.y, 0.8f}, {0.5f, 0.68f, 0.72f, 0, 0, 0.85f}, {1, 1, 1}};   // a crow's, a roadrunner's: straight to a point
  P.loft(loftOf(2, K, std::min(0.35f, h.x * 0.5f), std::min(0.45f, h.y * 0.4f), 0.6f));
}
// a duck's bill: broad and flat, rounded at its tip
void duckBill(Part& P) {
  const vec3 h = half(P);
  Loft L = loftOf(2, {{0, 0.95f, 0.55f, 0, -0.18f * h.y}, {0.3f, 0.84f, 0.68f, 0, -0.08f * h.y}, {0.85f, 0.86f, 0.9f}, {1, 1, 1}}, h.x * 0.55f, h.y * 0.35f, 1);
  L.dome[0] = 0.25f;
  P.loft(L);
}
// a rounded head, a little narrower at the neck
void birdHead(Part& P, bool tall) {
  const vec3 h = half(P);
  Loft L = tall ? loftOf(1, {{0, 0.78f, 0.85f}, {0.3f, 1, 1}, {0.75f, 1, 0.95f}, {1, 0.75f, 0.75f}}, h.x * 0.66f, h.z * 0.6f)
                : loftOf(1, {{0, 0.82f, 0.8f}, {0.4f, 1, 1}, {0.8f, 0.97f, 0.97f}, {1, 0.72f, 0.76f}}, h.x * 0.6f, h.z * 0.66f);
  L.dome[1] = 0.45f;
  P.loft(L);
}
// a wing: hanging at the side (taller than deep: the tips at its bottom, swept back) or folded along the body (the tips
// at its back, lifted)
void birdWing(Part& P) {
  const vec3 h = half(P);
  if (h.y >= h.z) {
    P.loft(loftOf(1, {{0, 0.4f, 0.28f, 0, 0.62f * h.z}, {0.3f, 0.85f, 0.8f, 0, 0.22f * h.z}, {0.72f, 1, 1}, {1, 0.7f, 0.78f, 0, -0.08f * h.z}}, h.x * 0.45f, h.z * 0.55f, 0.8f));
  } else {
    P.loft(loftOf(2, {{0, 0.8f, 0.7f, 0, 0.3f * h.y}, {0.25f, 1, 1}, {0.65f, 1, 0.92f, 0, 0.08f * h.y}, {1, 0.6f, 0.4f, 0, 0.45f * h.y}}, h.x * 0.35f, h.y * 0.6f, 1));
  }
}
void birdLeg(Part& P, bool drumstick) {
  const vec3 h = half(P);
  if (drumstick) P.loft(loftOf(1, {{0, 0.7f, 0.7f}, {0.05f, 0.6f, 0.6f}, {0.42f, 0.52f, 0.55f}, {0.48f, 0.76f, 0.78f}, {0.55f, 0.6f, 0.62f}, {0.72f, 1.05f, 1.08f}, {0.9f, 1.35f, 1.4f}, {1, 1.25f, 1.3f}}, h.x * 0.5f, h.z * 0.5f));
  else P.loft(loftOf(1, {{0, 0.75f, 0.75f}, {0.75f, 0.8f, 0.8f}, {1, 1.05f, 1.05f}}, h.x * 0.45f, h.z * 0.45f, 0.5f));
}
// the toes, in the leg's colour: three forward and one back (a parrot's two and two), splayed; a duck's webbed
void birdFoot(Build& B, Part& P, const std::string& k, const char* leg) {
  const u32 c = shadeCol(B.meanOf(leg, P.mean()), 0.92f);
  const vec3 h = half(P);
  const float fz = P.mn.z * 0.66f, bz = P.mx.z * 0.8f, sx = h.x * 0.42f, r = std::max(0.22f, h.x * 0.085f), y = 0.1f;
  const vec3 o(0, 0.25f, 0);
  if (k.rfind("parrot", 0) == 0 || k == "toucan") { toes(P, o, {{-sx * 0.55f, y, fz * 0.9f}, {sx * 0.55f, y, fz * 0.9f}, {-sx * 0.5f, y, bz}, {sx * 0.5f, y, bz}}, r, c); return; }
  toes(P, o, {{-sx, y, fz * 0.8f}, {0, y, fz}, {sx, y, fz * 0.8f}, {0, y + 0.05f, bz}}, r, c);
  if (k == "duck" || k == "mallard") {   // the web between the front toes
    P.plate({{0, 0.12f, -0.2f}, {-sx * 0.95f, 0.12f, fz * 0.78f}, {-sx * 0.45f, 0.12f, fz * 0.97f}, {0, 0.12f, fz * 0.92f}, {sx * 0.45f, 0.12f, fz * 0.97f}, {sx * 0.95f, 0.12f, fz * 0.78f}},
            vec3(0, 1, 0), 0.16f, shadeCol(c, 0.96f));
  }
}

// a perching bird's upright body: a full breast, the back narrowing down to the tail
void perchBody(Part& P) {
  const vec3 h = half(P);
  Loft L = loftOf(1, {{0, 0.62f, 0.7f, 0, 0.35f * h.z, 0.88f}, {0.3f, 1, 1, 0, -0.12f * h.z, 0.88f}, {0.72f, 0.95f, 0.92f, 0, 0, 0.9f}, {1, 0.72f, 0.72f, 0, 0.1f * h.z}},
                  h.x * 0.7f, h.z * 0.6f);
  L.dome[0] = L.dome[1] = 0.4f; L.puff = 0.15f;
  P.loft(L);
}
// feathers fanning out from the root (the top) to the tips (the bottom), a crease down the middle
void perchTail(Part& P) {
  const vec3 h = half(P);
  Loft L = loftOf(1, {{0, 0.95f, 0.38f}, {0.2f, 1, 0.45f}, {0.6f, 0.78f, 0.6f}, {1, 0.45f, 0.75f}}, h.x * 0.4f, h.z * 0.3f, 0.6f);
  L.puff = std::min(0.15f, h.z * 0.4f);
  P.loft(L);
}
// a crest: feathers swept back off the crown (a toucan's and a hummingbird's barely a tuft)
void crest(Part& P, float tall) {
  const vec3 h = half(P);
  Loft L = loftOf(1, {{0, 0.7f, 0.8f}, {0.45f, 0.6f, 0.65f, 0, 0.25f * h.z}, {1, 0.2f, 0.22f, 0, 0.75f * h.z}}, h.x * 0.4f, h.z * 0.4f, 0.6f);
  if (tall < 1) { L.ownBox = true; L.mn = P.mn; L.mx = vec3(P.mx.x, P.mn.y + (P.mx.y - P.mn.y) * tall, P.mx.z); }
  P.loft(L);
}

void shapeBird(Build& B) {
  const std::string k = kindOf(B);
  const bool perch = B.M.find("tailP") >= 0;
  const bool duck = k == "duck" || k == "mallard";
  if (Part* P = B.part("body")) {
    const vec3 h = half(*P);
    if (perch) perchBody(*P);
    else if (duck) {   // a boat: a round breast, a flat keel, rising to the tail
      Loft L = loftOf(2, {{0, 0.7f, 0.75f, 0, 0.05f * h.y, 0.92f, 1.05f}, {0.2f, 0.97f, 0.98f, 0, 0, 0.92f, 1.05f}, {0.6f, 1, 1, 0, -0.04f * h.y, 0.92f, 1.05f}, {0.88f, 0.85f, 0.8f, 0, 0.2f * h.y}, {1, 0.55f, 0.5f, 0, 0.45f * h.y}},
                      h.x * 0.66f, h.y * 0.62f);
      L.dome[0] = 0.6f; L.dome[1] = 0.3f; L.puff = 0.2f;
      P->loft(L);
    } else if (k == "turkey") {   // a great round body, the breast deep
      Loft L = loftOf(2, {{0, 0.75f, 0.8f, 0, -0.08f * h.y}, {0.25f, 1, 1.02f, 0, -0.04f * h.y}, {0.6f, 1, 1}, {0.9f, 0.85f, 0.85f, 0, 0.08f * h.y}, {1, 0.6f, 0.6f, 0, 0.15f * h.y}}, h.x * 0.75f, h.y * 0.75f);
      L.dome[0] = 0.8f; L.dome[1] = 0.5f; L.puff = 0.3f;
      P->loft(L);
    } else {   // the moa: a big shaggy body, high at the shoulders
      Loft L = loftOf(2, {{0, 0.7f, 0.75f, 0, 0.06f * h.y}, {0.25f, 0.98f, 1}, {0.6f, 1, 1, 0, -0.03f * h.y}, {0.88f, 0.85f, 0.85f, 0, 0.03f * h.y}, {1, 0.6f, 0.6f, 0, 0.06f * h.y}}, h.x * 0.7f, h.y * 0.7f);
      L.dome[0] = 0.9f; L.dome[1] = 0.6f; L.puff = 0.4f;
      P->loft(L);
    }
  }
  if (Part* P = B.part("head")) {
    const vec3 h = half(*P);
    if (k == "moa") {   // a long head, the face narrowing to the beak
      Loft L = loftOf(2, {{0, 0.62f, 0.55f, 0, -0.3f * h.y, 0.85f}, {0.35f, 0.9f, 0.85f, 0, -0.05f * h.y, 0.85f}, {0.75f, 0.92f, 0.9f, 0, 0, 0.9f}, {1, 0.7f, 0.7f}}, h.x * 0.72f, h.y * 0.7f);
      L.dome[0] = 0.4f; L.dome[1] = 0.8f;
      P->loft(L);
    } else if (k == "turkey") {   // a bare head up a thin neck
      Loft L = loftOf(1, {{0, 0.75f, 0.7f, 0, 0.2f * h.z}, {0.35f, 0.6f, 0.6f, 0, 0.15f * h.z}, {0.55f, 0.85f, 0.95f}, {0.85f, 0.85f, 0.95f}, {1, 0.6f, 0.7f}}, h.x * 0.6f, h.z * 0.6f);
      L.dome[1] = 0.35f;
      P->loft(L);
    } else birdHead(*P, duck);
  }
  if (Part* P = B.part("neck")) {   // the moa's: thick where it leaves the body, narrowing up to the head
    const vec3 h = half(*P);
    P->loft(loftOf(1, {{0, 1.15f, 1.15f}, {0.3f, 0.85f, 0.85f}, {1, 0.7f, 0.72f}}, h.x * 0.6f, h.z * 0.6f));
  }
  if (Part* P = B.part("beak")) birdBeak(*P, k);
  if (Part* P = B.part("bill")) duckBill(*P);
  for (const char* w : {"wingR", "wingL"}) if (Part* P = B.part(w)) birdWing(*P);
  for (const char* l : {"legR", "legL"}) if (Part* P = B.part(l)) birdLeg(*P, k == "moa");
  if (Part* P = B.part("footR")) birdFoot(B, *P, k, "legR");
  if (Part* P = B.part("footL")) birdFoot(B, *P, k, "legL");
  if (Part* P = B.part("tailP")) perchTail(*P);
  if (Part* P = B.part("crest")) crest(*P, k.rfind("parrot", 0) == 0 ? 1.f : 0.5f);
  if (Part* P = B.part("crest2")) crest(*P, 1);
  if (Part* P = B.part("tailF")) {   // a duck's: a short tuft, pointed
    const vec3 h = half(*P);
    P->loft(loftOf(2, {{0, 0.85f, 0.9f}, {0.5f, 0.75f, 0.7f}, {1, 0.35f, 0.4f, 0, 0.2f * h.y}}, h.x * 0.5f, h.y * 0.5f));
  }
  if (Part* P = B.part("tailM")) {   // the moa's: a shaggy drooping plume
    const vec3 h = half(*P);
    Loft L = loftOf(2, {{0, 0.8f, 0.8f}, {0.5f, 1, 0.85f, 0, -0.1f * h.y}, {1, 0.6f, 0.5f, 0, -0.4f * h.y}}, h.x * 0.45f, h.y * 0.5f);
    L.puff = 0.25f;
    P->loft(L);
  }
  if (Part* P = B.part("fan")) {   // the turkey's: a round fan of feathers from a narrow root, pale tips round its edge
    const vec3 h = half(*P);
    P->loft(loftOf(1, {{0, 0.13f, 0.9f}, {0.25f, 0.5f, 0.85f}, {0.5f, 0.8f, 0.8f}, {0.7f, 0.95f, 0.75f}, {0.85f, 0.93f, 0.7f}, {1, 0.68f, 0.6f}}, h.x * 0.12f, h.z * 0.4f, 0.5f));
    const float H = P->mx.y - P->mn.y;
    for (int i = -3; i <= 3; i++) {   // the tips, round the edge
      const float a = i / 3.f * 0.95f, r = H * (i == 0 ? 1.0f : 0.97f - 0.05f * std::fabs((float)i));
      const vec3 root(std::sin(a) * r * 0.62f, P->mn.y + std::cos(a) * r * 0.86f, 0), tip(std::sin(a) * (r * 0.62f + 1.2f), P->mn.y + std::cos(a) * r * 0.86f + 1.3f, 0);
      const u32 c = colAt(*P, 5, vec3(root.x, P->mx.y - 0.3f, 0));
      leaf(*P, root, tip, vec3(0, 0, 1), 0.75f, 0.3f, c, 0.4f);
    }
  }
  if (Part* P = B.part("wattle")) {   // the turkey's: a fleshy drop hanging from the beak
    const vec3 h = half(*P);
    Loft L = loftOf(1, {{0, 0.6f, 0.8f}, {0.18f, 1, 1}, {0.55f, 0.7f, 0.8f}, {1, 0.9f, 0.9f}}, h.x * 0.6f, h.z * 0.3f);
    L.dome[0] = 0.25f;
    P->loft(L);
  }
  if (Part* P = B.part("saddle")) {   // a moa's riding saddle: a rounded pad on its back
    const vec3 h = half(*P);
    P->loft(loftOf(2, {{0, 0.9f, 0.8f}, {0.25f, 1, 1}, {0.75f, 1, 1}, {1, 0.9f, 0.8f}}, std::min(1.2f, h.x * 0.3f), h.y * 0.5f));
  }
  if (Part* P = B.part("girth")) {   // its strap, round the body as the body is round
    const vec3 h = half(*P);
    P->loft(loftOf(2, {{0, 0.97f, 0.97f}, {0.5f, 1, 1}, {1, 0.97f, 0.97f}}, h.x * 0.68f, h.y * 0.68f));
  }
  shapeTrappings(B);
}

// ------------------------------------------------------------------ bees, dragonflies, fireflies
// The bee's rig: a body, feelers, six legs under it (one part), a pair of wings, a sting. A bee is a fuzzy round body;
// a dragonfly a big-eyed thorax with a long slender tail and two wings a side; a firefly a beetle with domed wing cases.
// see-through: the wing's membrane cut away from its picture (its edge and the picture's own veins kept, Loft::sheer),
// and veins of its own: thin ribs from the root out across it (the leading edge, the middle, toward the trailing edge)
void wingVeins(Part& P, const std::vector<Key>& K, float zc, float hz) {
  const bool R = P.side() > 0;
  const float x0 = R ? P.mn.x : P.mx.x, span = P.mx.x - P.mn.x, y = (P.mn.y + P.mx.y) * 0.5f;
  const u32 c = shadeCol(P.mean(), 0.7f);
  auto at = [&](float t, float across) { const Key k = keyAt(K, t); return vec3(x0 + (R ? 1 : -1) * span * t, y, zc + k.ou + across * k.su * hz); };
  const vec3 root = at(0.04f, 0);
  P.tube({{root, vec3(0, 1, 0), 0.13f, 0.13f, c}, {at(0.5f, -0.85f), vec3(0, 1, 0), 0.11f, 0.11f, c}, {at(0.96f, -0.3f), vec3(0, 1, 0), 0.08f, 0.08f, c}}, 4, false, false);
  P.tube({{root, vec3(0, 1, 0), 0.11f, 0.11f, c}, {at(0.85f, 0.15f), vec3(0, 1, 0), 0.08f, 0.08f, c}}, 4, false, false);
  P.tube({{root, vec3(0, 1, 0), 0.1f, 0.1f, c}, {at(0.6f, 0.75f), vec3(0, 1, 0), 0.07f, 0.07f, c}}, 4, false, false);
}
void insectWing(Part& P, bool pairOf, float chord = 1) {
  const vec3 h = half(P);
  const bool R = P.side() > 0;
  if (!pairOf) {
    std::vector<Key> K = {{0, 0.35f, 0.8f, -0.3f * h.z}, {0.25f, 0.85f, 1, -0.1f * h.z}, {0.6f, 1, 1}, {0.88f, 0.8f, 1, 0.15f * h.z}, {1, 0.35f, 0.8f, 0.2f * h.z}};
    for (Key& q : K) { q.su *= chord; q.ou += (1 - chord) * 0.5f * h.z; }   // (a narrower wing kept to the back)
    Loft L = loftOf(0, R ? K : flipped(K), h.z * 0.4f, h.y * 0.45f, 0.4f);
    L.sheer = 2;
    P.loft(L);
    wingVeins(P, K, (P.mn.z + P.mx.z) * 0.5f, h.z);
    return;
  }
  // two long narrow wings, the front one a little forward, the hind one a little back
  for (int w = 0; w < 2; w++) {
    Loft L = loftOf(0, {}, 0, 0);   // (thin: no bevel)
    L.ownBox = true;
    L.mn = vec3(P.mn.x, P.mn.y, w ? 0.25f : P.mn.z + 0.4f); L.mx = vec3(P.mx.x, P.mx.y, w ? P.mx.z - 0.2f : -0.25f);
    const float c = (L.mx.z - L.mn.z) * 0.5f;
    std::vector<Key> K = {{0, 0.4f, 0.8f, (w ? 0.2f : -0.1f) * c}, {0.15f, 0.85f, 1}, {0.7f, 1, 1, (w ? 0.15f : -0.05f) * c}, {0.9f, 0.75f, 1, (w ? 0.3f : 0.0f) * c}, {1, 0.3f, 0.8f, (w ? 0.35f : 0.05f) * c}};
    L.keys = R ? K : flipped(K);
    L.sheer = 2;
    P.loft(L);
    wingVeins(P, K, (L.mn.z + L.mx.z) * 0.5f, c);
  }
}
void shapeInsect(Build& B) {
  const std::string k = kindOf(B);
  if (Part* P = B.part("body")) {
    const vec3 h = half(*P);
    if (k == "dragonfly") {   // a big-eyed head, a tall thorax under the wings, a long slender tail out behind
      Loft L = loftOf(2, {}, h.x * 0.85f, h.y * 0.85f);
      L.ownBox = true; L.mn = P->mn; L.mx = vec3(P->mx.x, P->mx.y, P->mx.z + 5.5f);
      L.keys = {{0, 0.62f, 0.58f}, {0.06f, 0.78f, 0.7f}, {0.13f, 0.42f, 0.42f, 0, 0.1f * h.y}, {0.2f, 0.6f, 0.85f, 0, 0.13f * h.y}, {0.33f, 0.55f, 0.75f, 0, 0.14f * h.y},
                {0.4f, 0.24f, 0.26f, 0, 0.12f * h.y}, {0.95f, 0.2f, 0.2f, 0, 0.12f * h.y}, {1, 0.1f, 0.12f, 0, 0.12f * h.y}};
      L.dome[0] = 0.6f; L.dome[1] = 0.2f;
      P->loft(L);
    } else if (k == "firefly") {   // a beetle: a small head under a shield, domed wing cases parted down the back
      Loft L = loftOf(2, {{0, 0.48f, 0.42f, 0, -0.2f * h.y, 0.9f}, {0.12f, 0.6f, 0.55f, 0, -0.05f * h.y, 0.85f}, {0.2f, 0.72f, 0.75f, 0, 0.06f * h.y, 0.85f}, {0.32f, 0.76f, 0.8f, 0, 0.08f * h.y, 0.85f},
                         {0.8f, 0.78f, 0.75f, 0, 0.04f * h.y, 0.85f}, {1, 0.5f, 0.45f, 0, -0.05f * h.y}}, h.x * 0.6f, h.y * 0.55f);
      L.ownBox = true; L.mn = P->mn; L.mx = vec3(P->mx.x, P->mx.y, P->mx.z + 1.5f);
      L.dome[0] = 0.4f; L.dome[1] = 0.6f; L.puff = 0.3f;
      P->loft(L);
    } else {   // a bee: fuzzy and round, the tail end tucked down
      Loft L = loftOf(2, {{0, 0.82f, 0.82f}, {0.18f, 0.97f, 0.97f}, {0.5f, 1, 1}, {0.85f, 0.92f, 0.9f}, {1, 0.6f, 0.6f, 0, -0.08f * h.y}}, h.x * 0.75f, h.y * 0.75f);
      L.dome[0] = 0.5f; L.dome[1] = 0.9f; L.puff = 0.35f;
      P->loft(L);
    }
  }
  if (Part* P = B.part("sting")) {
    const vec3 h = half(*P);
    P->loft(loftOf(2, {{0, 0.9f, 0.9f}, {0.4f, 0.6f, 0.6f}, {1, 0.12f, 0.12f}}, h.x * 0.4f, h.y * 0.4f));
  }
  for (const char* a : {"antL", "antR"}) if (Part* P = B.part(a)) {   // thin, crooked, a club at the tip (a dragonfly's barely there)
    const vec3 h = half(*P);
    const float club = k == "dragonfly" ? 0.8f : 1.5f;
    P->loft(loftOf(2, {{0, club, club * 0.9f}, {0.2f, 0.7f, 0.7f}, {0.55f, 0.6f, 0.6f, 0, 0.5f * h.y}, {1, 0.7f, 0.7f}}, h.x * 0.4f, h.y * 0.4f));
  }
  if (Part* P = B.part("legs")) {   // six thin legs, bent at the knee, from under the body out to the feet
    const u32 c = shadeCol(P->mean(), 0.95f);
    const vec3 h = half(*P);
    for (int i = 0; i < 3; i++) for (float s : {-1.f, 1.f}) {
      const float z = (i - 1) * h.z * 0.7f - (k == "dragonfly" ? 0.9f : 0.f), sp = k == "dragonfly" ? 0.8f : 1.f;
      limb(*P, {{s * h.x * 0.3f, P->mx.y + (k == "bee" ? -0.1f : 0.9f), z * 0.6f}, {s * h.x * 0.8f * sp, P->mx.y - h.y * 0.35f, z * 0.85f + 0.2f}, {s * h.x * 0.92f * sp, P->mn.y + 0.05f, z + 0.5f}}, 0.3f, 0.14f, c);
    }
  }
  for (const char* w : {"wingR", "wingL"}) if (Part* P = B.part(w)) insectWing(*P, k == "dragonfly", k == "firefly" ? 0.6f : 1.f);
}

// ------------------------------------------------------------------ bats and the silk moth
// The bat's rig: a body hanging under the head, ears, each wing in two sections (arm and hand). A bat: a furry body, a
// snouted head, tall pointed ears, membranes scalloped between the fingers; the moth: a plump furry body, feathery
// feelers, broad rounded wings.
void shapeBat(Build& B) {
  const bool moth = kindOf(B) == "silk_moth";
  if (Part* P = B.part("body")) {
    const vec3 h = half(*P);
    Loft L = loftOf(1, {{0, 0.5f, 0.75f}, {0.25f, 0.85f, 1.15f}, {0.6f, 1, 1.25f}, {0.9f, 0.88f, 1.1f}, {1, 0.72f, 0.9f}}, h.x * 0.7f, h.z * 0.7f);
    L.dome[0] = 0.6f; L.dome[1] = 0.3f; L.puff = moth ? 0.45f : 0.3f;
    P->loft(L);
  }
  if (Part* P = B.part("head")) {
    const vec3 h = half(*P);
    Loft L = moth ? loftOf(2, {{0, 0.7f, 0.72f}, {0.3f, 0.95f, 0.95f}, {0.7f, 1, 1}, {1, 0.85f, 0.85f}}, h.x * 0.65f, h.y * 0.65f)
                  : loftOf(2, {{0, 0.6f, 0.55f, 0, -0.1f * h.y}, {0.25f, 0.85f, 0.85f}, {0.6f, 1, 1}, {1, 0.85f, 0.85f}}, h.x * 0.6f, h.y * 0.6f);
    L.dome[0] = 0.5f; L.dome[1] = 0.4f;
    P->loft(L);
  }
  for (const char* e : {"earL", "earR"}) if (Part* P = B.part(e)) {
    const vec3 h = half(*P);
    const float out = (e[3] == 'L' ? -1.f : 1.f);
    if (moth) {   // a feathery feeler: a long comb (its edge notched between the barbs), sweeping out to the side
      Loft L = loftOf(1, {}, 0, 0);   // (thin: no bevel)
      L.ownBox = true; L.mn = P->mn; L.mx = vec3(P->mx.x, P->mx.y + 1.5f, P->mx.z);
      const float T[9] = {0, 0.14f, 0.25f, 0.37f, 0.49f, 0.61f, 0.73f, 0.86f, 1}, S[9] = {0.2f, 0.75f, 0.45f, 0.95f, 0.55f, 0.85f, 0.45f, 0.6f, 0.1f};
      for (int i = 0; i < 9; i++) L.keys.push_back({T[i], S[i], 0.3f, out * 4.4f * T[i] * T[i] + out * 0.6f * T[i]});
      P->loft(L);
    } else P->loft(loftOf(1, {{0, 0.9f, 0.9f}, {0.5f, 0.75f, 0.7f, out * 0.1f}, {1, 0.12f, 0.25f, out * 0.45f}}, h.x * 0.4f, h.z * 0.4f, 0.5f));
  }
  // the membranes: thin, the top edge (the arm) straight, the trailing edge scalloped between the fingers (a moth's
  // rounded); along x from the body out
  auto wing = [&](const char* name, bool outer) {
    Part* P = B.part(name);
    if (!P) return;
    const vec3 h = half(*P);
    auto k = [&](float t, float sv) { return Key{t, 1, sv, 0, h.y * (1 - sv)}; };   // (the top edge kept straight)
    std::vector<Key> K;
    if (moth) K = outer ? std::vector<Key>{k(0, 0.98f), k(0.5f, 0.85f), k(0.85f, 0.6f), k(1, 0.3f)} : std::vector<Key>{k(0, 0.85f), k(0.4f, 1), k(0.8f, 0.95f), k(1, 0.85f)};
    else K = outer ? std::vector<Key>{k(0, 0.98f), k(0.4f, 0.72f), k(0.7f, 0.78f), k(1, 0.12f)} : std::vector<Key>{k(0, 0.98f), k(0.35f, 0.76f), k(0.65f, 0.9f), k(1, 0.83f)};
    Loft L = loftOf(0, P->side() > 0 ? K : flipped(K), h.z * 0.4f, moth ? h.y * 0.25f : h.y * 0.08f, moth ? 1.f : 0.3f);
    L.sheer = moth ? 2 : 0;   // (a moth's wing: its pattern's veins, clear between; a bat's membrane is skin)
    P->loft(L);
    if (moth) return;
    // a bat's fingers: bones from the wrist across the membrane to the trailing edge between its scallops (the arm's
    // section: the last finger and the leg's edge)
    const bool R = P->side() > 0;
    const float x0 = R ? P->mn.x : P->mx.x, span = P->mx.x - P->mn.x, top = P->mx.y - 0.35f;
    auto edgeAt = [&](float t) { const Key q = keyAt(K, t); return vec3(x0 + (R ? 1 : -1) * span * t, P->mx.y - h.y * 2 * q.sv + 0.35f, 0); };   // (K runs from the body out)
    const u32 c = shadeCol(P->mean(), 0.7f);
    const std::vector<float> ends = outer ? std::vector<float>{0.4f, 0.72f, 0.98f} : std::vector<float>{0.66f, 0.99f};
    for (float t : ends) {
      const vec3 from = outer ? vec3(x0 + (R ? 1 : -1) * 0.3f, top, 0) : vec3(x0 + (R ? 1 : -1) * span * (t - 0.08f), top, 0);
      P->tube({{from, vec3(0, 0, 1), 0.2f, 0.2f, c}, {edgeAt(t), vec3(0, 0, 1), 0.12f, 0.12f, c}}, 4, false, true);
    }
    P->tube({{vec3(x0, top, 0), vec3(0, 0, 1), 0.22f, 0.22f, c}, {vec3(x0 + (R ? 1 : -1) * (span - 0.15f), top, 0), vec3(0, 0, 1), 0.2f, 0.2f, c}}, 4, false, false);   // (the arm along its top)
  };
  wing("wingR", false); wing("wingL", false); wing("wingR2", true); wing("wingL2", true);
}
} // namespace

void birdSpecies(std::vector<Species>& out) {
  // budgets: the whole creature, every part built (a variant's own trappings are voxels: not counted), about 10% over
  // what it is now (a parrot 974, a crow 878, a duck 924, the turkey 1234, the moa 1364 with its saddle; a bee 816, a
  // dragonfly 748, a firefly 848; a bat 828, the silk moth 828). For scale: the chicken is 980, the low-poly character
  // body about 2,000.
  for (const char* k : {"parrot_red", "parrot_green", "parrot_blue", "parrot_gray", "crow", "toucan", "hummingbird", "roadrunner", "bald_eagle", "seagull"}) out.push_back(on("bird", k, 1070, shapeBird, 1.3f, 0.75f));
  for (const char* k : {"duck", "mallard"}) out.push_back(on("bird", k, 1020, shapeBird, 1.3f, 0.75f));
  out.push_back(on("bird", "turkey", 1360, shapeBird, 1.3f, 0.75f));
  out.push_back(on("bird", "moa", 1500, shapeBird, 1.3f, 0.75f));
  out.push_back(on("bee", "bee", 980, shapeInsect));
  out.push_back(on("bee", "dragonfly", 960, shapeInsect));
  out.push_back(on("bee", "firefly", 1010, shapeInsect));
  out.push_back(on("bat", "bat", 1060, shapeBat, 1.3f));
  out.push_back(on("bat", "silk_moth", 910, shapeBat, 1.3f));
  out.push_back(on("bat", "dune_skimmer", 1060, shapeBat, 1.3f));   // (Rust's glider: tools/port/starting_system.py)
}

} // namespace sm

void smallSpecies(std::vector<Species>& out) {
  sm::birdSpecies(out);
  sm::seaSpecies(out);
  sm::crawlSpecies(out);
}

} // namespace dq::lpc
