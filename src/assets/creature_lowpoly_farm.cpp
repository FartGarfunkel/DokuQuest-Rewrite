// assets/creature_lowpoly_farm.cpp — the farm animals in the low-poly look (see creature_lowpoly.h): the pig, the cow,
// the sheep and the chicken, and every look of theirs (a variant shapes the same parts; its own trappings stay voxels).
// Profiles are along each part's box from its low end (t 0) to its high end (t 1): along z a body or head runs from its
// front (0) to its back, along y a leg from its foot (0) up. Sizes in model pixels.
#include "assets/creature_lowpoly_build.h"

namespace dq::lpc {
namespace {

bool isLeg(const RigPart& p, const char* role) { return p.role == role; }

// a leg: a thigh tapering to the knee or a shank to the ankle, a hoof flaring under it
Loft legLoft(float top, float mid, float ankle, float hoof, float hoofT, float bev) {
  Loft L; L.axis = 1; L.bevU = L.bevV = bev; L.round = 0.6f;
  L.keys = {{0, hoof, hoof + 0.04f}, {hoofT, hoof - 0.02f, hoof + 0.02f}, {hoofT + 0.05f, ankle, ankle + 0.04f}};
  if (mid > 0) L.keys.push_back({0.6f, mid, mid + 0.04f});   // (mid < 0: straight from the ankle to the top)
  L.keys.push_back({1, top, top + 0.02f});
  return L;
}
Loft thighLoft(float knee, float top, float bev) {
  Loft L; L.axis = 1; L.bevU = L.bevV = bev; L.round = 0.6f;
  L.keys = {{0, knee, knee + 0.04f}, {0.55f, (knee + top) * 0.5f, (knee + top) * 0.5f + 0.04f}, {1, top, top + 0.02f}};
  return L;
}
// a flat flap (an ear): root -> mid -> tip, its width lying along w
void flap(Part& P, vec3 root, vec3 mid, vec3 tip, vec3 w, float wRoot, float wMid, float thick, u32 col) {
  P.tube({{root, w, wRoot, thick, col}, {mid, w, wMid, thick * 0.9f, shadeCol(col, 0.96f)}, {tip, w, 0.12f, thick * 0.6f, shadeCol(col, 0.96f)}}, 4, true, true);
}
// where a point of the box lies across a face's picture (for picking an add-on's colour off the part it grows from)
vec2 st(const Part& P, int f, vec3 p) {
  const vec3 q = (p - P.mn) / glm::max(P.mx - P.mn, vec3(1e-3f));
  switch (f) {
    case 0: return {1 - q.z, 1 - q.y};
    case 1: return {q.z, 1 - q.y};
    case 2: return {q.x, q.z};
    case 4: return {q.x, 1 - q.y};
    default: return {1 - q.x, 1 - q.y};
  }
}
u32 colAt(const Part& P, int f, vec3 p) { const vec2 s = st(P, f, p); return P.colour(f, clampv(s.x, 0.02f, 0.98f), clampv(s.y, 0.02f, 0.98f)); }

// a look's own coat, fluff or fringe (the shaggy cow's coat, the fluffy chicken's): a puffy rounded shell over its box,
// along its longest side, in its own picture. A look's other trappings (bells, rings, horns, mud) stay voxels.
bool isCoat(const RigPart& p) {
  return p.name.rfind("v_coat", 0) == 0 || p.name.rfind("v_puff", 0) == 0 || p.name.rfind("v_fringe", 0) == 0;
}
void shapeCoats(Build& B) {
  B.each(isCoat, [](Part& P) {
    const vec3 n = P.mx - P.mn;
    Loft L; L.axis = n.z >= n.x && n.z >= n.y ? 2 : n.x >= n.y ? 0 : 1;
    const int u = L.axis == 0 ? 2 : 0, v = L.axis == 1 ? 2 : 1;
    L.bevU = std::min(3.f, n[u] * 0.3f); L.bevV = std::min(3.f, n[v] * 0.3f); L.round = 1;
    L.dome[0] = L.dome[1] = std::min(0.6f, n[L.axis] * 0.08f);
    L.keys = {{0, 0.86f, 0.86f}, {0.18f, 1, 1}, {0.82f, 1, 1}, {1, 0.86f, 0.86f}};
    P.loft(L);
  });
}

// ------------------------------------------------------------------ pig: a barrel on short legs, a round snout, ears
// flopping forward, a curly tail
void shapePig(Build& B) {
  shapeCoats(B);
  if (Part* P = B.part("body")) {
    Loft L; L.bevU = 2.4f; L.bevV = 2.2f; L.round = 0.85f; L.dome[1] = 0.7f; L.puff = 0.35f;
    L.keys = {{0, 0.82f, 0.84f, 0, 0.1f}, {0.12f, 0.97f, 0.98f}, {0.45f, 1.03f, 1.04f, 0, -0.28f, 1, 0.93f}, {0.78f, 1.0f, 1.0f, 0, -0.1f}, {0.93f, 0.94f, 0.94f, 0, 0.05f}, {1, 0.76f, 0.78f, 0, 0.15f}};
    P->loft(L);
  }
  if (Part* P = B.part("head")) {
    Loft L; L.bevU = 1.6f; L.bevV = 1.5f; L.round = 0.7f;
    L.keys = {{0, 0.98f, 0.98f}, {0.14f, 1, 1}, {0.65f, 1.0f, 1.0f, 0, -0.05f, 1, 1.04f}, {1, 0.9f, 0.88f, 0, -0.15f}};
    P->loft(L);
    // the ears: wide flaps from the top of the head, up a little and flopping forward over the brow
    const vec3 n = P->mx - P->mn;
    for (float s : {-1.f, 1.f}) {
      const vec3 root(s * n.x * 0.3f, P->mx.y - 0.1f, P->mn.z + n.z * 0.6f);
      const u32 c = shadeCol(colAt(*P, 2, root), 0.94f);
      flap(*P, root, vec3(s * n.x * 0.36f, P->mx.y + 1.0f, P->mn.z + n.z * 0.36f), vec3(s * n.x * 0.42f, P->mx.y + 0.05f, P->mn.z + n.z * 0.08f),
           vec3(1, -0.3f * s, 0), 1.5f, 1.35f, 0.24f, c);
    }
  }
  if (Part* P = B.part("snout")) {   // a round snout standing out of the face
    Loft L; L.ownBox = true; L.mn = vec3(P->mn.x, P->mn.y, P->mn.z - 0.6f); L.mx = vec3(P->mx.x, P->mx.y, P->mx.z + 0.2f);
    L.bevU = 1.1f; L.bevV = 1.0f; L.round = 1;
    L.keys = {{0, 0.92f, 0.9f}, {0.45f, 1, 1}, {1, 1, 1}};
    P->loft(L);
  }
  B.each([](const RigPart& p) { return isLeg(p, "qleg"); }, [](Part& P) { P.loft(legLoft(1.0f, -1, 0.76f, 0.86f, 0.14f, 1.0f)); });
  if (Part* P = B.part("tail")) {   // a curl, sticking out behind (laid out upright and back from the rump, the rig's rest tilt undone)
    const u32 c = P->mean();
    const vec3 pts[8] = {{0, 0, -0.2f}, {0, 0.5f, 0.9f}, {0.3f, 0.3f, 1.8f}, {0.5f, -0.6f, 2.0f}, {0.4f, -1.1f, 1.3f}, {0.1f, -0.6f, 0.8f}, {-0.1f, 0.1f, 1.2f}, {-0.25f, 0.35f, 1.9f}};
    const mat3 undo = mat3(glm::rotate(mat4(1), -P->rig().rest.x, vec3(1, 0, 0)));
    std::vector<Ring> R;
    for (int i = 0; i < 8; i++) { const float r = 0.46f - 0.03f * i; R.push_back({undo * pts[i], vec3(1, 0, 0), r, r, i & 1 ? shadeCol(c, 0.95f) : c}); }
    P->tube(R, 4, false, true);
  }
}

// ------------------------------------------------------------------ cow: a deep body with a straight back, a muzzle,
// horns, ears out to the sides, legs with knees and hooves, an udder, a tail with a tuft
void shapeCow(Build& B) {
  shapeCoats(B);
  if (Part* P = B.part("body")) {
    Loft L; L.bevU = 2.8f; L.bevV = 2.5f; L.round = 0.7f; L.dome[1] = 0.5f; L.puff = 0.35f;
    L.keys = {{0, 0.86f, 0.9f, 0, 0.2f}, {0.12f, 1, 1, 0, 0, 0.95f}, {0.5f, 0.98f, 1.04f, 0, -0.35f, 0.92f, 0.9f}, {0.82f, 1.02f, 1, 0, 0, 0.95f}, {0.94f, 0.96f, 0.95f}, {1, 0.82f, 0.84f, 0, 0.1f}};
    P->loft(L);
  }
  if (Part* P = B.part("head")) {
    Loft L; L.bevU = 1.3f; L.bevV = 1.3f; L.round = 0.6f;
    L.keys = {{0, 1, 1, 0, 0, 0.96f}, {0.8f, 1, 1, 0, 0, 0.96f}, {1, 0.88f, 0.86f, 0, -0.2f, 0.96f}};
    P->loft(L);
    const vec3 n = P->mx - P->mn;
    for (float s : {-1.f, 1.f}) {   // ears out to the sides, under the horns
      const vec3 root(s * (n.x * 0.5f - 0.1f), P->mn.y + n.y * 0.74f, P->mn.z + n.z * 0.62f);
      flap(*P, root, root + vec3(s * 1.5f, -0.1f, -0.3f), root + vec3(s * 2.7f, -0.6f, -0.5f), vec3(0, 1, 0.3f), 0.8f, 0.9f, 0.24f, colAt(*P, s > 0 ? 0 : 1, root));
    }
  }
  if (Part* P = B.part("snout")) {
    Loft L; L.ownBox = true; L.mn = vec3(P->mn.x, P->mn.y, P->mn.z - 0.8f); L.mx = vec3(P->mx.x, P->mx.y, P->mx.z + 0.2f);
    L.bevU = 1.0f; L.bevV = 1.0f; L.round = 1;
    L.keys = {{0, 0.94f, 0.9f}, {0.5f, 1, 1}, {1, 1, 1}};
    P->loft(L);
  }
  for (const char* h : {"hornR", "hornL"}) if (Part* P = B.part(h)) {   // curving out and up, to a point
    const float s = P->side(); const u32 c = P->mean(), tip = shadeCol(c, 0.72f);
    const float y0 = P->mn.y, H = P->mx.y - P->mn.y;
    P->tube({{vec3(0, y0 - 0.3f, 0), vec3(0, 0, 1), 0.62f, 0.62f, c}, {vec3(s * 0.35f, y0 + H * 0.42f, 0), vec3(0, 0, 1), 0.5f, 0.5f, c},
             {vec3(s * 0.9f, y0 + H * 0.76f, -0.1f), vec3(0, 0, 1), 0.36f, 0.36f, tip}, {vec3(s * 1.0f, y0 + H * 1.03f, -0.35f), vec3(0, 0, 1), 0.08f, 0.08f, tip}}, 6, true, true);
  }
  B.each([](const RigPart& p) { return isLeg(p, "qleg"); }, [](Part& P) { P.loft(thighLoft(0.8f, 1.0f, 1.0f)); });
  B.each([](const RigPart& p) { return isLeg(p, "qshin"); }, [](Part& P) { P.loft(legLoft(0.8f, 0.72f, 0.76f, 0.94f, 0.15f, 1.0f)); });
  if (Part* P = B.part("udder")) {
    Loft L; L.bevU = 0.9f; L.bevV = 0.6f; L.round = 1;
    L.keys = {{0, 0.82f, 0.85f, 0, 0, 1, 0.9f}, {0.3f, 1, 1, 0, 0, 1, 0.9f}, {0.7f, 1, 1, 0, 0, 1, 0.9f}, {1, 0.82f, 0.85f, 0, 0, 1, 0.9f}};
    P->loft(L);
    const u32 c = shadeCol(P->mean(), 0.92f);
    const vec3 n = P->mx - P->mn, ctr = (P->mn + P->mx) * 0.5f;
    for (float sx : {-1.f, 1.f}) for (float sz : {-1.f, 1.f}) {
      const vec3 top(ctr.x + sx * n.x * 0.22f, P->mn.y + 0.2f, ctr.z + sz * n.z * 0.22f);
      P->tube({{top, vec3(1, 0, 0), 0.34f, 0.34f, c}, {top - vec3(0, 1.0f, 0), vec3(1, 0, 0), 0.24f, 0.24f, c}}, 4, false, true);
    }
  }
  if (Part* P = B.part("tail")) {   // a rope ending in a tuft
    Loft L; L.axis = 1; L.bevU = L.bevV = 0.45f; L.round = 1;
    L.keys = {{0, 0.45f, 0.45f}, {0.06f, 0.95f, 0.95f}, {0.18f, 1.0f, 1.0f}, {0.26f, 0.6f, 0.6f}, {1, 0.72f, 0.72f}};
    P->loft(L);
  }
}

// ------------------------------------------------------------------ sheep: a slim body on thin legs under a puffy coat
// of wool (a cap of it on the head, cuffs on the legs); shorn, a short undercoat close over the body
Loft sheepBody(float bev, float puff) {
  Loft L; L.bevU = bev; L.bevV = bev * 0.9f; L.round = 0.85f; L.dome[1] = 0.5f; L.puff = puff;
  L.keys = {{0, 0.84f, 0.86f, 0, 0.1f}, {0.12f, 1, 1}, {0.5f, 1.02f, 1.03f, 0, -0.12f}, {0.86f, 0.98f, 0.98f}, {1, 0.8f, 0.82f}};
  return L;
}
void shapeSheep(Build& B) {
  shapeCoats(B);
  if (Part* P = B.part("body")) P->loft(sheepBody(1.8f, 0));
  if (Part* P = B.part("under")) P->loft(sheepBody(2.0f, 0));
  if (Part* P = B.part("wool")) {
    Loft L; L.bevU = 3.4f; L.bevV = 3.0f; L.round = 1; L.puff = 0.5f; L.dome[0] = 0.3f; L.dome[1] = 0.9f;
    L.keys = {{0, 0.86f, 0.86f, 0, 0.15f}, {0.1f, 1, 1}, {0.5f, 1.04f, 1.04f, 0, -0.15f}, {0.88f, 1, 1}, {1, 0.84f, 0.84f, 0, 0.1f}};
    P->loft(L);
  }
  for (const char* c : {"cap", "underCap"}) if (Part* P = B.part(c)) {
    const bool wool = c[0] == 'c';
    Loft L; L.bevU = wool ? 1.8f : 1.4f; L.bevV = wool ? 1.6f : 1.2f; L.round = 1; L.puff = wool ? 0.3f : 0; L.dome[0] = wool ? 0.3f : 0;
    L.keys = {{0, 0.92f, 0.9f, 0, 0.1f}, {0.2f, 1, 1}, {1, 0.96f, 0.96f}};
    P->loft(L);
  }
  if (Part* P = B.part("head")) {
    Loft L; L.bevU = 1.1f; L.bevV = 1.1f; L.round = 0.7f;
    L.keys = {{0, 0.9f, 0.9f, 0, -0.15f, 1, 0.92f}, {0.2f, 0.96f, 0.96f}, {0.55f, 1, 1}, {1, 0.9f, 0.9f}};
    P->loft(L);
    const vec3 n = P->mx - P->mn;
    for (float s : {-1.f, 1.f}) {   // ears straight out to the sides, out of the wool
      const vec3 root(s * (n.x * 0.5f - 0.3f), P->mn.y + n.y * 0.72f, P->mn.z + n.z * 0.52f);
      const u32 c = P->colour(5, s > 0 ? 0.1f : 0.9f, 0.35f);   // (the face's colour, at its edge)
      flap(*P, root, root + vec3(s * 1.9f, -0.35f, -0.3f), root + vec3(s * 3.4f, -1.0f, -0.4f), vec3(0, 0.3f, 1), 0.8f, 0.9f, 0.24f, c);
    }
  }
  B.each([](const RigPart& p) { return isLeg(p, "qleg"); }, [](Part& P) { P.loft(thighLoft(0.62f, 0.86f, 0.8f)); });
  B.each([](const RigPart& p) { return isLeg(p, "qshin"); }, [](Part& P) { P.loft(legLoft(0.62f, 0.6f, 0.56f, 0.7f, 0.14f, 0.8f)); });
  B.each([](const RigPart& p) { return p.name.rfind("legWool", 0) == 0 || p.name.rfind("legUnder", 0) == 0; }, [](Part& P) {
    const bool wool = P.rig().wool;
    Loft L; L.axis = 1; L.bevU = L.bevV = wool ? 1.6f : 1.2f; L.round = 1; L.puff = wool ? 0.25f : 0; L.dome[0] = wool ? 0.4f : 0;
    L.keys = {{0, 0.82f, 0.82f}, {0.18f, 1.02f, 1.02f}, {0.85f, 1, 1}, {1, 0.94f, 0.94f}};
    P.loft(L);
  });
  if (Part* P = B.part("tail")) {
    Loft L; L.axis = 1; L.bevU = 0.6f; L.bevV = 0.4f; L.round = 1; L.dome[0] = 0.3f;
    L.keys = {{0, 0.7f, 0.8f}, {0.4f, 1, 1}, {1, 0.85f, 0.9f}};
    P->loft(L);
  }
}

// ------------------------------------------------------------------ chicken: a round body rising to a tail, a head on top
// with a beak, a comb and a wattle, folded wings, thin legs on three toes and one behind
void shapeChicken(Build& B) {
  shapeCoats(B);
  if (Part* P = B.part("body")) {
    Loft L; L.bevU = 2.0f; L.bevV = 2.0f; L.round = 1; L.dome[0] = 0.7f; L.dome[1] = 0.35f; L.puff = 0.25f;
    L.keys = {{0, 0.58f, 0.66f, 0, -0.5f}, {0.2f, 0.98f, 1, 0, -0.2f}, {0.55f, 1.02f, 1}, {0.85f, 0.86f, 0.84f, 0, 0.45f}, {1, 0.6f, 0.58f, 0, 0.95f}};
    P->loft(L);
    const vec3 n = P->mx - P->mn;   // the tail: feathers up and back from the rump
    const u32 c = shadeCol(colAt(*P, 4, vec3(0, P->mx.y - 1, P->mx.z)), 0.94f);
    const float z = P->mx.z;
    P->tube({{vec3(0, P->mn.y + n.y * 0.62f, z - 1.0f), vec3(1, 0, 0), n.x * 0.22f, 0.55f, c}, {vec3(0, P->mx.y + 0.6f, z + 0.7f), vec3(1, 0, 0), n.x * 0.2f, 0.4f, c},
             {vec3(0, P->mx.y + 1.7f, z + 1.1f), vec3(1, 0, 0), n.x * 0.06f, 0.18f, c}}, 4, false, true);
  }
  if (Part* P = B.part("head")) {
    Loft L; L.axis = 1; L.bevU = 0.9f; L.bevV = 0.8f; L.round = 0.8f; L.dome[1] = 0.45f;
    L.keys = {{0, 0.78f, 0.8f}, {0.3f, 0.86f, 0.9f}, {0.55f, 1, 1}, {0.9f, 1, 1}, {1, 0.84f, 0.84f}};
    P->loft(L);
    // the comb along the crown, in the wattle's red
    const u32 red = B.meanOf("wattle", rgbCol(200, 40, 40));
    const float y = P->mx.y, z0 = P->mn.z, d = P->mx.z - P->mn.z;
    const float bumps[3][3] = {{0.12f, 0.9f, 1.0f}, {0.42f, 1.3f, 1.05f}, {0.72f, 1.0f, 0.95f}};   // where along, how tall, how wide
    for (auto& b : bumps) {
      const float zc = z0 + d * b[0] + 0.4f, w = b[2] * 0.6f;
      P->plate({{0, y - 0.1f, zc - w}, {0, y + b[1] * 0.7f, zc - w * 0.9f}, {0, y + b[1], zc}, {0, y + b[1] * 0.7f, zc + w * 0.9f}, {0, y - 0.1f, zc + w}}, vec3(1, 0, 0), 0.6f, red);
    }
  }
  if (Part* P = B.part("beak")) {   // a wedge to a point
    Loft L; L.bevU = 0.6f; L.bevV = 0.5f; L.round = 0.4f;
    L.keys = {{0, 0.16f, 0.22f, 0, -0.25f}, {0.45f, 0.45f, 0.55f, 0, -0.1f}, {1, 0.62f, 0.75f}};
    P->loft(L);
  }
  if (Part* P = B.part("wattle")) {   // a drop hanging under the beak
    Loft L; L.axis = 1; L.bevU = 0.45f; L.bevV = 0.3f; L.round = 1; L.dome[0] = 0.2f;
    L.keys = {{0, 0.5f, 0.6f}, {0.15f, 0.85f, 0.9f}, {0.6f, 1, 1}, {1, 0.6f, 0.7f}};
    P->loft(L);
  }
  for (const char* w : {"wingR", "wingL"}) if (Part* P = B.part(w)) {   // folded: rounded at the shoulder, tapering back to the tips
    Loft L; L.bevU = 0.35f; L.bevV = 1.3f; L.round = 1;
    L.keys = {{0, 0.8f, 0.7f, 0, 0.6f}, {0.25f, 1, 1}, {0.65f, 1, 0.92f, 0, 0.15f}, {1, 0.6f, 0.4f, 0, 0.9f}};
    P->loft(L);
  }
  for (const char* l : {"legR", "legL"}) if (Part* P = B.part(l)) {
    Loft L; L.axis = 1; L.bevU = L.bevV = 0.3f; L.round = 0;
    L.keys = {{0, 0.8f, 0.8f}, {0.85f, 0.7f, 0.7f}, {1, 1.1f, 1.1f}};
    P->loft(L);
  }
  for (const char* f : {"footR", "footL"}) if (Part* P = B.part(f)) {   // three toes forward, splayed, and one back
    const u32 c = shadeCol(B.meanOf(f[4] == 'R' ? "legR" : "legL", P->mean()), 0.92f);
    const vec3 o(0, 0.25f, 0);
    const vec3 tips[4] = {{-1.7f, 0.1f, -2.6f}, {0, 0.1f, -3.1f}, {1.7f, 0.1f, -2.6f}, {0, 0.15f, 1.3f}};
    for (const vec3& t : tips) P->tube({{o, vec3(1, 0, 0), 0.36f, 0.24f, c}, {t, vec3(1, 0, 0), 0.14f, 0.12f, c}}, 4, false, true);
  }
}
} // namespace

// budgets: the whole creature, every part built, in every look of it (a look's coat counts: the shaggy cow is the
// biggest cow, the fluffy chicken the biggest chicken), about 10% over what they are now (pig 858, cow 1504 / shaggy
// 1720, sheep 2570, chicken 980 / fluffy 1196). A sheep counts its coat and its undercoat both, though only one shows
// at a time (about 2,000 drawn in its wool, 1,700 shorn). For scale: the low-poly character body is about 2,000 with a
// plain skin (char_lowpoly.h LOWPOLY_TRI_BUDGET 4,200 with a full outer layer).
void farmSpecies(std::vector<Species>& out) {
  out.push_back({"pig", 950, shapePig});
  out.push_back({"cow", 1900, shapeCow});
  out.push_back({"sheep", 2800, shapeSheep});
  out.push_back({"chicken", 1320, shapeChicken});
}

} // namespace dq::lpc
