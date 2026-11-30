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

void shapeQuad(Build& B, const QuadStyle& S) {
  dropDoubles(B);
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
    else if (r.role == "ear" || r.name == "earL" || r.name == "earR") { if (Part* P = B.part(r.name)) generic(*P, {S.earBev, 0.8f, S.earTip}); }
    else if (r.name == "tail") {
      Part* P = B.part(r.name);
      if (!P) continue;
      switch (S.tail) {
        case Tail::Bushy: generic(*P, {0.42f, 1, 0.3f, 0.88f, 0, 1.35f}); break;
        case Tail::Tuft: tuftTail(*P); break;
        case Tail::Hair: generic(*P, {0.4f, 1, 0.55f, 0.88f, 0.2f, 1.15f}); break;
        case Tail::Stub: generic(*P, {0.45f, 1, -1, 0.8f}); break;
        default: generic(*P, {0.35f, 0.9f, S.tailTip}); break;
      }
    }
  }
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
void deer(Build& B) { QuadStyle s = hoofed(0.95f, 0.85f); s.body.bev = 0.3f; s.tail = Tail::Stub; s.earTip = 0.32f; shapeQuad(B, s); }
void goat(Build& B) { QuadStyle s = hoofed(1, 0.88f); s.tail = Tail::Thin; s.tailTip = 0.5f; s.earTip = 0.32f; shapeQuad(B, s); }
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
void rabbit(Build& B) { shapeQuad(B, small(0.45f, Tail::Stub)); }
void mouse(Build& B) { QuadStyle s = small(0.8f, Tail::Thin); s.head.front = 0.7f; s.head.muzzle = 0.75f; s.tailTip = 0.35f; s.leg.kind = Foot::Plain; s.earBev = 0.35f; shapeQuad(B, s); }
void raccoon(Build& B) { QuadStyle s = small(0.45f, Tail::Bushy); s.body.bev = 0.33f; shapeQuad(B, s); }
void kangaroo(Build& B) { QuadStyle s = small(0.4f, Tail::Stub); s.head.front = 0.86f; shapeQuad(B, s); }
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
  out.push_back({"lion", 2300, lion, false, 1.3f, 0.8f, "quad"});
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
  out.push_back({"kangaroo", 1400, kangaroo, false, 1.3f, 0.8f, "quad"});
  out.push_back({"armadillo", 1550, armadillo, false, 1.35f, 0.8f, "quad"});
  out.push_back({"axolotl", 1400, axolotl, true, 1.35f, 0.8f, "quad"});
  out.push_back({"crocodile", 1550, crocodile, false, 1.3f, 0.8f, "quad"});
  out.push_back({"flying_pig", 1400, shapePig, false, 1.35f, 0.75f, "quad"});
  out.push_back({"phyg", 1400, shapePig, false, 1.35f, 0.75f, "quad"});
  out.push_back({"flying_cow", 2000, shapeCow, false, 1.3f, 0.78f, "quad"});
}

} // namespace dq::lpc
