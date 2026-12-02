// assets/creature_lowpoly_quads.cpp — every other four-legged animal in the low-poly look (see creature_lowpoly.h): dogs,
// cats great and small, bears, horses and the other hoofed ones, the small ones, the crocodile and the axolotl, and the
// winged pig and cow. Each species is a style over the shared shapes (assets/creature_lowpoly_kit.h): how its body
// rounds and hangs, its head, its legs and feet, its ears and its tail; everything else it has (a mane, horns, antlers,
// tusks, a trunk, a hump, gills, wings, a saddle, a look's own pieces) is shaped from its box by what it is.
#include "assets/creature_lowpoly_kit.h"

namespace dq::lpc {
namespace {

enum class Tail { Thin, Bushy, Tuft, Hair, Stub };
struct QuadStyle {
  BodyStyle body; HeadStyle head; LegStyle leg;
  float earTip = 0.3f, earBev = 0.3f;
  Tail tail = Tail::Thin; float tailTip = 0.45f;
};

// a tail ending in a tuft: a thin rope, the tuft a little before its end, rounding off
void tuftTail(Part& P) {
  const vec3 n = glm::max(P.mx - P.mn, vec3(1e-3f));
  int a = 1; if (n.z > n.y * 1.08f) a = 2;
  const bool far = std::fabs(P.mx[a]) >= std::fabs(P.mn[a]);
  const int u = a == 0 ? 2 : 0, v = a == 1 ? 2 : 1;
  Loft L; L.axis = a; L.bevU = 0.4f * n[u]; L.bevV = 0.4f * n[v]; L.round = 1;
  const float S[5] = {0, 0.6f, 0.72f, 0.82f, 1}, K[5] = {0.65f, 0.45f, 0.75f, 1.1f, 0.45f};
  for (int i = 0; i < 5; i++) L.keys.push_back({far ? S[i] : 1 - S[i], K[i], K[i]});
  std::sort(L.keys.begin(), L.keys.end(), [](const Key& x, const Key& y) { return x.t < y.t; });
  P.loft(L);
}

// a tail of long hair: full from just below the root, swinging a little this way and that, to a point
void hairTail(Part& P) {
  const vec3 n = glm::max(P.mx - P.mn, vec3(1e-3f));
  int a = 1; if (n.z > n.y * 1.08f) a = 2;
  const bool far = std::fabs(P.mx[a]) >= std::fabs(P.mn[a]);
  const int u = a == 0 ? 2 : 0, v = a == 1 ? 2 : 1;
  Loft L; L.axis = a; L.ownBox = true; L.mn = P.mn; L.mx = P.mx; L.mn[u] -= 0.5f; L.mx[u] += 0.5f; L.mn[v] -= 0.4f; L.mx[v] += 0.4f;
  L.bevU = 0.42f * (L.mx[u] - L.mn[u]); L.bevV = 0.42f * (L.mx[v] - L.mn[v]); L.round = 1; L.puff = 0.4f;
  const float S[6] = {0, 0.22f, 0.48f, 0.7f, 0.82f, 1}, K[6] = {0.55f, 1.15f, 1.3f, 1.2f, 0.85f, 0.3f}, O[6] = {0, 0.3f, -0.25f, 0.3f, 0.1f, 0};
  for (int i = 0; i < 6; i++) L.keys.push_back({far ? S[i] : 1 - S[i], K[i], K[i], O[i], 0});
  std::sort(L.keys.begin(), L.keys.end(), [](const Key& x, const Key& y) { return x.t < y.t; });
  P.loft(L);
}
// a mane down a neck: a crest of locks, fuller than the strip it grows from, falling a little to one side
void crestMane(Part& P) {
  Loft L; L.axis = 1; L.ownBox = true; L.mn = P.mn - vec3(0.6f, 0, 0); L.mx = P.mx + vec3(0.6f, 0, 0.7f);
  L.bevU = 0.45f * (L.mx.x - L.mn.x); L.bevV = 0.4f * (L.mx.z - L.mn.z); L.round = 1; L.puff = 0.35f;
  const float S[9] = {0, 0.12f, 0.25f, 0.38f, 0.5f, 0.63f, 0.76f, 0.88f, 1}, K[9] = {0.85f, 1.1f, 0.8f, 1.12f, 0.82f, 1.1f, 0.8f, 1.0f, 0.6f};
  const float O[9] = {0, 0.3f, 0, -0.2f, 0, 0.3f, 0, 0.1f, 0};
  for (int i = 0; i < 9; i++) L.keys.push_back({S[i], K[i], K[i], O[i], 0});
  P.loft(L);
}
// a lion's mane: a full ruff round the face (the head through it), deep back over the neck, and locks all round it standing
// out and back, a second ring of them further back
void ruffMane(Part& P) {
  const vec3 n = P.mx - P.mn, c = (P.mn + P.mx) * 0.5f;
  Loft L; L.axis = 2; L.ownBox = true; L.mn = P.mn - vec3(0, 0, 0.4f); L.mx = P.mx + vec3(0, 0, 2.5f);
  L.bevU = n.x * 0.34f; L.bevV = n.y * 0.34f; L.round = 1; L.puff = 1.0f; L.dome[1] = 1.0f;
  L.keys = {{0, 0.96f, 0.96f}, {0.35f, 1.1f, 1.1f}, {0.7f, 0.95f, 0.95f}, {1, 0.66f, 0.66f}};
  P.loft(L);
  for (int ring = 0; ring < 2; ring++) for (int i = 0; i < 12; i++) {
    const float a = (i + 0.5f * ring + 0.25f) / 12 * 2 * PI;
    const vec3 dir(std::cos(a), std::sin(a) * 0.95f, 0), w(-dir.y, dir.x, 0);
    const float zr = L.mn.z + (L.mx.z - L.mn.z) * (ring ? 0.55f : 0.2f), reach = ring ? 1.8f : 2.6f;
    const vec3 root(c.x + dir.x * n.x * 0.4f, c.y + dir.y * n.y * 0.4f, zr);
    const vec3 tip(c.x + dir.x * (n.x * 0.5f + reach), c.y + dir.y * (n.y * 0.5f + reach) - 0.6f, zr + 2.2f);
    const u32 col = shadeCol(colAt(P, 5, glm::clamp(root, P.mn, P.mx)), (i + ring) & 1 ? 0.86f : 1.0f);
    P.tube({{root, w, 1.4f, 0.9f, col}, {(root + tip) * 0.5f + dir * 0.4f, w, 1.05f, 0.65f, col}, {tip, w, 0.12f, 0.12f, col}}, 4, false, true);
  }
}
// an axolotl's gill: three fronds fanning out from its root, each with barbs along it
// an axolotl's gills: three feathery stalks a side growing out from behind its head and sweeping back (the crown gill the
// top pair, a side gill the other two), each tapering, short filaments along it in its own colour, a little lighter (fanned
// out flat to the sides and above, its fronds had looked like coral, edge on like floating triangles)
void featherGill(Part& P) {
  const vec3 n = glm::max(P.mx - P.mn, vec3(1e-3f));
  const u32 col = P.mean(), fil = shadeCol(col, 1.1f);
  const float z = P.mn.z;   // (the root: at the head's back, where the box stands)
  const bool top = n.x > n.y * 1.5f;
  std::vector<std::pair<vec3, vec3>> stalks;   // root, tip
  if (top) for (float s : {-1.f, 1.f}) stalks.push_back({vec3(s * n.x * 0.28f, P.mn.y + 0.2f, z), vec3(s * (n.x * 0.5f + 0.5f), P.mx.y, z + 2.4f)});
  else {
    const float out = std::fabs(P.mn.x) > std::fabs(P.mx.x) ? -1.f : 1.f, rx = out > 0 ? P.mn.x + 0.25f : P.mx.x - 0.25f;
    stalks.push_back({vec3(rx, P.mn.y + n.y * 0.62f, z), vec3(rx + out * (n.x + 0.4f), P.mn.y + n.y * 0.8f, z + 2.3f)});
    stalks.push_back({vec3(rx, P.mn.y + n.y * 0.25f, z), vec3(rx + out * (n.x + 0.2f), P.mn.y + n.y * 0.05f, z + 2.2f)});
  }
  for (const auto& [root, tip] : stalks) {
    const vec3 d = tip - root, up(0, 1, 0), side = glm::normalize(glm::cross(d, up) + vec3(1e-4f, 0, 0));
    P.tube({{root, side, 0.42f, 0.32f, col}, {root + d * 0.5f, side, 0.32f, 0.25f, col}, {tip, side, 0.12f, 0.1f, col}}, 5, true, true);   // (closed at its root: it stands out of the head's side)
    for (int k = 0; k < 5; k++) {   // filaments, both ways along the stalk's outer two thirds: its feathery fringe
      const vec3 at = root + d * (0.3f + 0.15f * k);
      for (float sg : {-1.f, 1.f}) {
        const vec3 f = at + (side * sg * 0.8f + glm::normalize(d) * 0.35f) * (1.f - 0.12f * k);
        P.tube({{at, side, 0.14f, 0.1f, fil}, {f, side, 0.05f, 0.04f, fil}}, 3, false, true);
      }
    }
  }
}

void shapeQuad(Build& B, const QuadStyle& S) {
  dropDoubles(B);
  for (const RigPart& r : B.M.parts) {   // manes with volume, feathery gills
    if (B.isShaped(B.M.find(r.name))) continue;
    if (r.name == "mane" && r.parent >= 0 && B.M.parts[r.parent].name == "neck") { if (Part* P = B.part(r.name)) crestMane(*P); }
    else if (r.name == "mane" && r.parent >= 0 && B.M.parts[r.parent].role == "qhead") { if (Part* P = B.part(r.name)) ruffMane(*P); }
    else if (r.name.rfind("gill", 0) == 0) { if (Part* P = B.part(r.name)) featherGill(*P); }
  }
  B.each(isCoat, [](Part& P) { coat(P); });
  const float rise = legRise(B.M);
  for (const RigPart& r : B.M.parts) {
    if (B.isShaped(B.M.find(r.name))) continue;
    const bool vox = r.vox.is_object() || r.vox.is_array();
    if (vox) continue;
    if (r.role == "qbody") { if (Part* P = B.part(r.name)) body(*P, S.body); }
    else if (r.role == "qhead") { if (Part* P = B.part(r.name)) head(*P, S.head); }
    else if (r.role == "qleg") {
      if (Part* P = B.part(r.name)) {
        const bool knee = B.M.find("shin" + r.name.substr(3)) >= 0;
        if (knee) thigh(*P, S.leg, r.parent < 0 ? rise : 0); else lowerLeg(*P, S.leg, r.parent < 0 ? rise : 0);
      }
    }
    else if (r.role == "qshin") { if (Part* P = B.part(r.name)) lowerLeg(*P, S.leg, 0); }
    else if (r.role == "ear" || r.name == "earL" || r.name == "earR") { if (Part* P = B.part(r.name)) ear(*P, {S.earBev, 0.8f, S.earTip}); }
    else if (r.name == "tail") {
      Part* P = B.part(r.name);
      if (!P) continue;
      switch (S.tail) {
        case Tail::Bushy: generic(*P, {0.42f, 1, 0.3f, 0.88f, 0, 1.35f}); break;
        case Tail::Tuft: tuftTail(*P); break;
        case Tail::Hair: hairTail(*P); break;
        case Tail::Stub: generic(*P, {0.45f, 1, -1, 0.8f}); break;
        default: generic(*P, {0.35f, 0.9f, S.tailTip}); break;
      }
    }
  }
  fitBands(B, S.leg, rise);
  shapeRest(B);
}

QuadStyle canine(float earTip) {
  QuadStyle s;
  s.body.bev = 0.28f; s.body.chest = 0.9f; s.body.rump = 0.8f; s.body.belly = -0.35f; s.body.wBot = 0.82f;
  s.head.bev = 0.2f; s.head.front = 0.95f; s.head.back = 0.9f;
  s.leg.kind = Foot::Paw; s.leg.top = 0.95f; s.leg.knee = 0.8f; s.leg.ankle = 0.68f; s.leg.foot = 0.9f; s.leg.footT = 0.16f;
  s.earTip = earTip; s.tail = Tail::Bushy;
  return s;
}
QuadStyle feline(bool big) {
  QuadStyle s;
  s.body.bev = big ? 0.26f : 0.3f; s.body.chest = big ? 0.9f : 0.86f; s.body.rump = 0.84f; s.body.belly = big ? 0.1f : -0.25f; s.body.wBot = 0.86f;
  s.head.bev = big ? 0.18f : 0.22f; s.head.front = 0.95f; s.head.back = 0.9f;
  s.leg.kind = Foot::Paw; s.leg.top = 0.95f; s.leg.knee = 0.8f; s.leg.ankle = 0.68f; s.leg.foot = big ? 0.95f : 0.88f; s.leg.footT = 0.15f;
  s.earTip = big ? 0.5f : 0.22f; s.tail = Tail::Thin; s.tailTip = 0.55f;
  return s;
}
QuadStyle bear() {
  QuadStyle s;
  s.body.bev = 0.3f; s.body.chest = 0.9f; s.body.rump = 0.88f; s.body.belly = 0.2f; s.body.puff = 0.4f;
  s.head.bev = 0.25f; s.head.front = 0.93f; s.head.back = 0.9f;
  s.leg.kind = Foot::Paw; s.leg.top = 1; s.leg.knee = 0.9f; s.leg.ankle = 0.82f; s.leg.foot = 1.0f; s.leg.footT = 0.18f;
  s.earTip = 0.7f; s.earBev = 0.38f; s.tail = Tail::Stub;
  return s;
}
QuadStyle hoofed(float slim, float muzzle) {
  QuadStyle s;
  s.body.bev = 0.27f; s.body.chest = 0.86f; s.body.rump = 0.84f; s.body.belly = 0.3f * (2 - slim);
  s.head.bev = 0.18f; s.head.front = muzzle; s.head.back = 0.9f; s.head.muzzle = muzzle;
  s.leg.kind = Foot::Hoof; s.leg.top = 1; s.leg.knee = 0.78f * slim; s.leg.ankle = 0.62f * slim; s.leg.foot = 0.8f * slim; s.leg.footT = 0.13f;
  s.earTip = 0.28f; s.tail = Tail::Hair;
  return s;
}
QuadStyle small(float ear, Tail tail) {
  QuadStyle s;
  s.body.bev = 0.38f; s.body.round = 1; s.body.chest = 0.8f; s.body.rump = 0.82f; s.body.belly = 0.1f; s.body.puff = 0.3f;
  s.head.bev = 0.28f; s.head.front = 0.9f; s.head.back = 0.9f;
  s.leg.kind = Foot::Paw; s.leg.top = 0.95f; s.leg.ankle = 0.75f; s.leg.foot = 0.95f; s.leg.footT = 0.2f; s.leg.bev = 0.3f;
  s.earTip = ear; s.tail = tail;
  return s;
}

void wolf(Build& B) { shapeQuad(B, canine(0.25f)); }
void fox(Build& B) { QuadStyle s = canine(0.2f); s.head.front = 0.92f; shapeQuad(B, s); }
void cat(Build& B) { shapeQuad(B, feline(false)); }
void lion(Build& B) { QuadStyle s = feline(true); s.tail = Tail::Tuft; shapeQuad(B, s); }
void bigCat(Build& B) { shapeQuad(B, feline(true)); }
void snowLeopard(Build& B) { QuadStyle s = feline(true); s.tail = Tail::Bushy; shapeQuad(B, s); }
void bears(Build& B) { shapeQuad(B, bear()); }
void horse(Build& B) { shapeQuad(B, hoofed(1, 0.9f)); }
// (a deer's and a goat's head narrowing to a muzzle: square to the nose, their faces had looked flat)
void deer(Build& B) { QuadStyle s = hoofed(0.95f, 0.8f); s.head.front = 0.58f; s.head.taper = 0.58f; s.head.drop = 0.3f; s.body.bev = 0.3f; s.tail = Tail::Stub; s.earTip = 0.32f; shapeQuad(B, s); }
void goat(Build& B) { QuadStyle s = hoofed(1, 0.82f); s.head.front = 0.62f; s.head.taper = 0.55f; s.head.drop = 0.28f; s.tail = Tail::Thin; s.tailTip = 0.5f; s.earTip = 0.32f; shapeQuad(B, s); }
void llama(Build& B) { QuadStyle s = hoofed(1, 0.9f); s.body.bev = 0.3f; s.body.puff = 0.35f; s.tail = Tail::Thin; s.tailTip = 0.6f; shapeQuad(B, s); }
void camel(Build& B) { QuadStyle s = hoofed(1, 0.88f); s.leg.kind = Foot::Pad; s.leg.foot = 0.95f; s.leg.ankle = 0.62f; s.tail = Tail::Hair; shapeQuad(B, s); }
void bison(Build& B) {
  QuadStyle s = hoofed(1.05f, 0.95f); s.body.bev = 0.3f; s.body.chest = 0.95f; s.body.rump = 0.78f; s.body.puff = 0.4f;
  s.head.bev = 0.24f; s.earTip = 0.45f; s.tail = Tail::Tuft; shapeQuad(B, s);
}
void elephant(Build& B) {
  QuadStyle s; s.body.bev = 0.3f; s.body.chest = 0.9f; s.body.rump = 0.88f; s.body.belly = 0.3f; s.body.puff = 0.4f;
  s.head.bev = 0.24f; s.head.front = 0.95f;
  s.leg.kind = Foot::Pad; s.leg.top = 1; s.leg.knee = 0.95f; s.leg.ankle = 0.88f; s.leg.foot = 1.0f; s.leg.footT = 0.12f;
  s.earTip = 0.85f; s.earBev = 0.35f; s.tail = Tail::Thin; s.tailTip = 0.55f;
  shapeQuad(B, s);
}
void boar(Build& B) { QuadStyle s = hoofed(1, 0.9f); s.body.chest = 0.92f; s.body.rump = 0.78f; s.body.bev = 0.3f; s.tail = Tail::Thin; s.tailTip = 0.45f; shapeQuad(B, s); }
void rabbit(Build& B) { QuadStyle s = small(0.45f, Tail::Stub); s.head.front = 0.72f; s.head.muzzle = 0.85f; s.head.taper = 0.45f; s.head.drop = 0.15f; shapeQuad(B, s); }   // (its eyes and nose: tools/port/face_details.py)
void mouse(Build& B) { QuadStyle s = small(0.8f, Tail::Thin); s.head.front = 0.7f; s.head.muzzle = 0.75f; s.tailTip = 0.35f; s.leg.kind = Foot::Plain; s.earBev = 0.35f; shapeQuad(B, s); }
void raccoon(Build& B) { QuadStyle s = small(0.45f, Tail::Bushy); s.body.bev = 0.33f; shapeQuad(B, s); }
// a kangaroo (its own rig, tools/port/kangaroo_rig.py): stood up, the body a pear over big haunches tapering to the knee,
// long flat feet, a tapering muzzle and tall pointed ears, a long thick tail thinning to its tip
void kangaroo(Build& B) {
  QuadStyle s = small(0.35f, Tail::Thin);
  s.body.bev = 0.36f; s.body.chest = 0.78f; s.body.rump = 0.95f; s.body.belly = 0.15f; s.body.puff = 0.2f;
  s.head.bev = 0.3f; s.head.front = 0.66f; s.head.muzzle = 0.72f; s.head.back = 0.95f;
  s.leg.kind = Foot::Pad; s.leg.top = 1.f; s.leg.knee = 0.62f; s.leg.ankle = 0.55f; s.leg.foot = 0.9f; s.leg.footT = 0.2f; s.leg.bev = 0.34f;
  s.earBev = 0.32f; s.tailTip = 0.3f;
  shapeQuad(B, s);
}
void armadillo(Build& B) { QuadStyle s = small(0.4f, Tail::Thin); s.body.puff = 0.45f; s.head.front = 0.78f; s.head.muzzle = 0.8f; s.tailTip = 0.3f; shapeQuad(B, s); }
void axolotl(Build& B) {
  QuadStyle s = small(0.4f, Tail::Thin); s.body.rump = 0.72f; s.body.belly = 0; s.head.bev = 0.35f; s.head.front = 0.95f;
  s.leg.kind = Foot::Plain; s.leg.ankle = 0.75f; s.leg.foot = 0.9f; s.tailTip = 0.3f; shapeQuad(B, s);
}
void crocodile(Build& B) {
  QuadStyle s; s.body.bev = 0.3f; s.body.chest = 0.88f; s.body.rump = 0.82f; s.body.belly = -0.1f; s.body.puff = 0.3f; s.body.wTop = 0.95f;
  s.head.bev = 0.25f; s.head.front = 0.72f; s.head.muzzle = 0.75f; s.head.back = 0.92f;
  s.leg.kind = Foot::Paw; s.leg.top = 0.95f; s.leg.ankle = 0.75f; s.leg.foot = 1.0f; s.leg.footT = 0.2f;
  s.tailTip = 0.22f; shapeQuad(B, s);
}
// a joey: a bigger head on shorter legs, as the others' young; its tail, lying on the ground as the grown one's, lifted
// by as much as its body was lowered onto those legs, so it doesn't go into the ground
void kangarooBaby(const RigModel& M, std::vector<mat4>& out) {
  const float LEGS = 0.8f;
  babyTransforms(M, 1.3f, LEGS, out);
  const int t = M.find("tail"), b = M.find("body"), leg = M.find("legBR");
  if (t < 0 || b < 0 || leg < 0 || t >= (int)out.size()) return;
  const float drop = M.parts[leg].pivot.y * (1 - LEGS), len = M.parts[t].max.z - M.parts[t].min.z;
  const float net = M.parts[t].rest.x + M.parts[b].rest.x, lifted = std::asin(std::clamp(std::sin(net) - drop / std::max(len, 1e-3f), -1.f, 1.f));
  out[t] = out[t] * glm::rotate(mat4(1), lifted - net, vec3(1, 0, 0));
}
} // namespace

// budgets: the whole creature, every part built, in every look of it (a look's own pieces count). For scale: the
// low-poly character body is about 2,000 with a plain skin. Babies: a bigger head on shorter legs (LowPolyCreature::baby;
// a foal or a fawn keeps longer legs than a pup).
void quadSpecies(std::vector<Species>& out) {
  out.push_back({"wolf", 2250, wolf, false, 1.35f, 0.78f, "quad"});
  out.push_back({"fox", 1400, fox, false, 1.35f, 0.78f, "quad"});
  out.push_back({"snow_fox", 1400, fox, false, 1.35f, 0.78f, "quad"});
  out.push_back({"cat", 1700, cat, true, 1.35f, 0.78f, "quad"});
  out.push_back({"ocelot", 1400, cat, false, 1.35f, 0.78f, "quad"});
  out.push_back({"lion", 2750, lion, false, 1.3f, 0.8f, "quad"});
  out.push_back({"lioness", 2000, lion, false, 1.3f, 0.8f, "quad"});
  out.push_back({"tiger", 1950, bigCat, false, 1.3f, 0.8f, "quad"});
  out.push_back({"panther", 1950, bigCat, false, 1.3f, 0.8f, "quad"});
  out.push_back({"snow_leopard", 1950, snowLeopard, false, 1.3f, 0.8f, "quad"});
  out.push_back({"brown_bear", 2300, bears, false, 1.3f, 0.8f, "quad"});
  out.push_back({"polar_bear", 2100, bears, false, 1.3f, 0.8f, "quad"});
  out.push_back({"panda", 1850, bears, false, 1.3f, 0.8f, "quad"});
  out.push_back({"horse", 3250, horse, true, 1.25f, 0.86f, "quad"});
  out.push_back({"donkey", 2350, horse, false, 1.25f, 0.86f, "quad"});
  out.push_back({"deer", 2800, deer, false, 1.25f, 0.86f, "quad"});
  out.push_back({"gazelle", 2200, deer, false, 1.25f, 0.86f, "quad"});
  out.push_back({"moose", 2650, deer, false, 1.25f, 0.86f, "quad"});
  out.push_back({"goat", 2450, goat, false, 1.3f, 0.82f, "quad"});
  out.push_back({"llama", 2200, llama, true, 1.25f, 0.86f, "quad"});
  out.push_back({"camel", 2150, camel, false, 1.25f, 0.86f, "quad"});
  out.push_back({"bison", 2200, bison, false, 1.3f, 0.8f, "quad"});
  out.push_back({"elephant", 2400, elephant, false, 1.3f, 0.8f, "quad"});
  out.push_back({"boar", 2650, boar, false, 1.35f, 0.78f, "quad"});
  out.push_back({"rabbit", 1950, rabbit, false, 1.35f, 0.8f, "quad"});
  out.push_back({"aerbunny", 1450, rabbit, false, 1.35f, 0.8f, "quad"});
  out.push_back({"mouse", 1250, mouse, false, 1.35f, 0.8f, "quad"});
  out.push_back({"raccoon", 1550, raccoon, false, 1.35f, 0.8f, "quad"});
  out.push_back({"kangaroo", 1800, kangaroo, false, 0, 0, "quad", kangarooBaby});   // (a joey: its own proportions, its tail on the ground)
  out.push_back({"armadillo", 1550, armadillo, false, 1.35f, 0.8f, "quad"});
  out.push_back({"axolotl", 1900, axolotl, true, 1.35f, 0.8f, "quad"});   // (its six feathery gills)
  out.push_back({"crocodile", 1550, crocodile, false, 1.3f, 0.8f, "quad"});
  out.push_back({"flying_pig", 1400, shapePig, false, 1.35f, 0.75f, "quad"});
  out.push_back({"phyg", 1400, shapePig, false, 1.35f, 0.75f, "quad"});
  out.push_back({"flying_cow", 2000, shapeCow, false, 1.3f, 0.78f, "quad"});
}

} // namespace dq::lpc
