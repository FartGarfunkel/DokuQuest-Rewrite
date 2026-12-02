// assets/creature_lowpoly_spirits.cpp — the drifting dead and the strange plants in the low-poly look (see
// creature_lowpoly_monsters.h): the wraith (a robe widening to a ragged hem, sloping shoulders, a hood with its face sunk
// in it and its eyes glowing there, long sleeves ending in bony fingers), the ghost on the wraith's rig (a sheet over a
// round head, flaring to pointed tatters, dark holes of eyes and a mouth), the pumpkin creature (a ribbed glowing
// pumpkin on a body of twisted vines, its legs and arms tendrils) and the aechor plant (a bulb with its mouth on a stalk,
// leaves spread round its foot, petals over its head). Profiles run along each part's box from its low end (t 0) to
// its high end (t 1). A look's own trappings ("v_": rags) are set on the shaped surface.
#include "assets/creature_lowpoly_monsters.h"
#include "assets/creature_lowpoly_kit.h"
#include <cmath>
#include <algorithm>

namespace dq::lpc::mon {
namespace {

// tatters hanging from the bottom edge of a cloth: points round its rim, each a long thin triangle, alternately longer
void tatters(Part& P, float rimY, vec3 h, int n, float len, u32 col) {
  for (int i = 0; i < n; i++) {
    const float a0 = 2 * PI * i / n, a1 = 2 * PI * (i + 0.8f) / n, am = (a0 + a1) * 0.5f;
    auto rim = [&](float a) { return vec3(std::sin(a) * h.x, rimY + 0.15f, std::cos(a) * h.z); };
    const float l = len * (i & 1 ? 0.65f : 1.f) * (0.85f + 0.15f * ((i * 5) % 3));
    const vec3 tip = rim(am) * vec3(1.06f, 1, 1.06f) - vec3(0, l, 0);
    const vec3 nrm(std::sin(am), 0, std::cos(am));
    P.plate({rim(a0), rim(a1), tip}, nrm, 0.12f, (i & 1) ? shadeCol(col, 0.9f) : col);
  }
}

// ------------------------------------------------------------------ the wraith
void wraithHood(Part& P, float recess) {   // its face sunk into the hood: the front's middle pushed back
  const vec3 h = half(P);
  Loft L = sm::loftOf(2, {{0, 0.98f, 0.98f, 0, 0, 0.9f}, {0.3f, 1.03f, 1.03f, 0, 0, 0.88f}, {0.75f, 0.97f, 0.97f, 0, 0, 0.86f}, {1, 0.8f, 0.85f, 0, 0, 0.86f}}, h.x * 0.36f, h.y * 0.36f);
  L.dome[0] = -recess; L.dome[1] = h.z * 0.25f;
  P.loft(L);
  // the hood drawn up to a point at the back of the crown
  const u32 c = shadeCol(P.mean(), 0.92f);
  P.tube({{vec3(0, P.mx.y - 1.0f, P.mx.z - 3.6f), vec3(1, 0, 0), h.x * 0.42f, 0.9f, c}, {vec3(0, P.mx.y - 0.1f, P.mx.z - 1.2f), vec3(1, 0, 0), h.x * 0.22f, 0.55f, c},
          {vec3(0, P.mx.y - 0.4f, P.mx.z + 0.9f), vec3(1, 0, 0), 0.08f, 0.08f, c}}, 5, true, true);
}
void sleeve(Part& P) {   // a sleeve to the wrist, a bony hand with long fingers
  const vec3 h = half(P);
  Loft L = sm::loftOf(1, {{0, 0.5f, 0.5f}, {0.1f, 0.6f, 0.6f}, {0.17f, 1.12f, 1.12f}, {0.55f, 0.97f, 0.97f}, {1, 1.0f, 1.0f}}, h.x * 0.42f, h.z * 0.42f);
  L.dome[1] = 0.3f;
  P.loft(L);
  const u32 c = shadeCol(sm::colAt(P, 5, vec3(0, P.mn.y + 0.6f, P.mn.z)), 0.95f);
  for (int i = 0; i < 3; i++) {
    const float x = (i - 1) * h.x * 0.38f;
    sm::limb(P, {{x, P.mn.y + 0.4f, 0}, {x * 1.3f, P.mn.y - 1.0f, -0.35f}, {x * 1.4f, P.mn.y - 2.0f, -0.1f}}, 0.24f, 0.07f, c, 4);
  }
}
void shapeWraith(Build& B) {
  if (B.M.find("skirt") >= 0) {   // the ghost: a sheet on the same rig
    if (Part* P = B.part("body")) { Lump s; s.axis = 1; s.bev = 0.45f; s.ends = 0.96f; s.dome = 0; lump(*P, s); }
    if (Part* P = B.part("skirt")) {
      const vec3 h = half(*P);
      Loft L = sm::loftOf(1, {{0, 1.08f, 1.08f}, {1, 0.9f, 0.9f}}, h.x * 0.45f, h.z * 0.45f);
      L.cap[0] = L.cap[1] = false;
      P->loft(L);
    }
    if (Part* P = B.part("hem")) {
      const vec3 h = half(*P);
      Loft L = sm::loftOf(1, {{0, 1.1f, 1.1f}, {1, 0.94f, 0.94f}}, h.x * 0.45f, h.z * 0.45f);
      L.cap[0] = L.cap[1] = false;
      P->loft(L);
    }
    // (the tatters grow out of the hem's rounded rim: their roots up inside it, not standing on its cut-away corners)
    for (const char* t : {"tailFL", "tailFR", "tailBL", "tailBR", "tailM"}) if (Part* P = B.part(t)) { Gen g; g.bev = 0.4f; g.tip = 0.08f; g.axis = 1; rooted(*P, g); }
    if (Part* P = B.part("head")) {
      const vec3 h = half(*P);
      Loft L = sm::loftOf(1, {{0, 1, 1}, {0.6f, 1, 1}, {1, 0.9f, 0.9f}}, h.x * 0.42f, h.z * 0.42f);
      L.dome[1] = 0.4f;
      P->loft(L);
    }
    for (const char* d : {"dome", "crown"}) if (Part* P = B.part(d)) { Lump s; s.axis = 1; s.bev = 0.5f; s.ends = 0.8f; s.dome = 0.4f; s.flat[0] = true; lump(*P, s); }
    for (const char* e : {"eyeL", "eyeR", "mouth"}) if (Part* P = B.part(e)) tile(*P, vec3(0, 0, -1), 0.5f);
    for (const char* a : {"armR", "armL"}) if (Part* P = B.part(a)) { Lump s; s.axis = 1; s.bev = 0.5f; s.ends = 0.7f; s.dome = 0.3f; lump(*P, s); }
    growths(B);
    return;
  }
  if (Part* P = B.part("body")) {   // a robe: wider to its foot, sloping shoulders
    const vec3 h = half(*P);
    Loft L = sm::loftOf(1, {{0, 1.1f, 1.15f}, {0.45f, 1.0f, 1.0f}, {0.82f, 0.96f, 0.98f}, {0.93f, 0.85f, 0.9f}, {1, 0.62f, 0.75f}}, h.x * 0.35f, h.z * 0.42f);
    L.puff = 0.3f; L.dome[1] = 0.3f;
    P->loft(L);
  }
  const float recess = 1.6f;
  if (Part* P = B.part("head")) wraithHood(*P, recess);
  if (Part* P = B.part("eyes")) {   // glowing, on the face sunk in the hood
    const Part* hd = B.part("head");
    Loft L; L.axis = 2; L.ownBox = true; L.mn = P->mn; L.mx = P->mx; L.sheer = 1;
    L.mn.z = (hd ? hd->mn.z : P->mn.z) + recess * 0.62f; L.mx.z = L.mn.z + 0.12f;
    L.keys = {{0, 0.9f, 0.9f}, {1, 0.9f, 0.9f}};
    L.bevU = L.bevV = 0.4f; L.round = 0.5f;
    P->loft(L);
  }
  for (const char* a : {"armR", "armL"}) if (Part* P = B.part(a)) sleeve(*P);
  if (Part* P = B.part("hem")) {    // the robe's hem flaring out, open beneath, ragged at its edge
    const vec3 h = half(*P);
    Loft L = sm::loftOf(1, {{0, 1.14f, 1.14f}, {0.5f, 1.04f, 1.04f}, {1, 0.94f, 0.96f}}, h.x * 0.35f, h.z * 0.42f);
    L.cap[0] = L.cap[1] = false;
    P->loft(L);
    tatters(*P, P->mn.y, h * vec3(1.08f, 1, 1.12f), 11, 2.6f, P->mean());
  }
  growths(B);
}

// ------------------------------------------------------------------ the pumpkin creature
void shapePumpkin(Build& B) {
  if (Part* P = B.part("head")) {   // a ribbed pumpkin, squat, a dip round its stalk
    const vec3 h = half(*P);
    Loft L = sm::loftOf(1, {{0, 0.82f, 0.82f}, {0.2f, 0.98f, 0.98f}, {0.6f, 1.0f, 1.0f}, {0.88f, 0.9f, 0.9f}, {1, 0.76f, 0.76f}}, h.x * 0.38f, h.z * 0.38f);
    L.puff = h.x * 0.1f; L.dome[0] = 0.8f; L.dome[1] = -0.5f;
    P->loft(L);
  }
  if (Part* P = B.part("stem")) { Gen g; g.bev = 0.45f; g.tip = 0.6f; g.curve = vec2(0.8f, 0); generic(*P, g); }
  if (Part* P = B.part("core")) {   // twisted vines, thinning down
    const vec3 h = half(*P);
    Loft L = sm::loftOf(1, {{0, 0.55f, 0.55f, 0.3f, 0}, {0.5f, 0.82f, 0.82f, -0.3f, 0.2f}, {1, 1, 1}}, h.x * 0.45f, h.z * 0.45f);
    L.dome[0] = 0.5f;
    P->loft(L);
  }
  for (const char* t : {"twistA", "twistB"}) if (Part* P = B.part(t)) { Lump s; s.axis = 0; s.bev = 0.5f; s.ends = 0.55f; s.dome = 0.2f; lump(*P, s); }
  B.each([](const RigPart& p) { return starts(p.name, "leg") || starts(p.name, "arm"); }, [&](Part& P) {
    const vec3 h = half(P);
    Loft L = sm::loftOf(1, {{0, 0.75f, 0.75f}, {0.5f, 0.9f, 0.9f, 0.2f}, {1, 1, 1}}, h.x * 0.45f, h.z * 0.45f);
    L.dome[0] = 0.3f;
    P.loft(L);
  });
  B.each([](const RigPart& p) { return starts(p.name, "shin"); }, [&](Part& P) {   // a tendril tapering to its tip
    const vec3 h = half(P);
    Loft L = sm::loftOf(1, {{0, 0.4f, 0.4f, -0.3f}, {0.5f, 0.75f, 0.75f, 0.2f}, {1, 1, 1}}, h.x * 0.45f, h.z * 0.45f);
    L.dome[0] = 0.3f;
    P.loft(L);
  });
}

// ------------------------------------------------------------------ the aechor plant
void shapeAechor(Build& B) {
  B.each([](const RigPart& p) { return starts(p.name, "leaf"); }, [&](Part& P) {   // a leaf from its root out to a curled-up tip
    const vec3 h = half(P);
    Loft L = sm::loftOf(0, {{0, 0.35f, 1}, {0.3f, 1, 1}, {0.7f, 0.8f, 0.9f, 0, 0.3f}, {1, 0.1f, 0.6f, 0, 0.9f}}, h.z * 0.3f, h.y * 0.3f);
    P.loft(L);
  });
  if (Part* P = B.part("stem")) {
    const vec3 h = half(*P);
    P->loft(sm::loftOf(1, {{0, 1.1f, 1.1f}, {0.5f, 0.85f, 0.85f}, {1, 0.95f, 0.95f}}, h.x * 0.45f, h.z * 0.45f));
  }
  if (Part* P = B.part("head")) faceLump(*P, 0.45f, 0.85f, 0.8f, 0.4f);
  B.each([](const RigPart& p) { return starts(p.name, "pet"); }, [&](Part& P) { spike(P, 0.2f); });
}

} // namespace

void spiritSpecies(std::vector<Species>& out) {
  using sm::on;
  out.push_back(on("wraith", "wraith", 1050, shapeWraith));
  out.push_back(on("wraith", "ghost", 1400, shapeWraith));
  out.push_back(on("hw_pumpkin", "pumpkin_creature", 1500, shapePumpkin));
  out.push_back(on("aechor", "aechor_plant", 1190, shapeAechor));
}

} // namespace dq::lpc::mon
