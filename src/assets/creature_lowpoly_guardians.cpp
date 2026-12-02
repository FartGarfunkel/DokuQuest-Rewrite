// assets/creature_lowpoly_guardians.cpp — the fragment guardians sculpted (see creature_lowpoly_guardians.h; their rigs
// and materials from tools/port/guardian_bodies.py; their poses over their walks, sim/guardian_pose.cpp). Each is built
// of tapered, bevelled lofts in its own materials laid a picture a block, and sculpted pieces in colours taken from those
// pictures: horns, teeth, claws, crystals, seams of lava, glowing eyes set in their sockets. Every rig part is shaped;
// the bodies are low-poly in both looks (Species::always: they never had a voxel body worth drawing).
#include "assets/creature_lowpoly_guardians.h"
#include <cmath>
#include <algorithm>

namespace dq::lpc {
namespace gd {

float blockPx(const Build& B) { return 16.f / std::max(0.25f, B.M.scale); }
// a shade of a colour that keeps its glow (a glowing crystal's darker facet glows too)
static u32 shadeKeep(u32 c, float k) { return (shadeCol(c, k) & 0xFFFFFFu) | (c & 0xFF000000u); }

// a picture every block and a half: the pack's own texel a little enlarged, as its big creatures' skins are (a hide, not a
// wall of blocks)
constexpr float TILE_BLOCKS = 2.f;
Loft loft(const Build& B, int a, std::vector<Key> keys, float bev, float round, float puff) {
  Loft L; L.axis = a; L.keys = std::move(keys); L.bevU = L.bevV = bev; L.round = round; L.puff = puff; L.tile = blockPx(B) * TILE_BLOCKS;
  return L;
}
Loft loftIn(const Build& B, int a, vec3 lo, vec3 hi, std::vector<Key> keys, float bev, float round, float puff) {
  Loft L = loft(B, a, std::move(keys), bev, round, puff);
  L.ownBox = true; L.keepPicture = true; L.mn = lo; L.mx = hi;
  return L;
}

void spike(Part& P, vec3 root, vec3 tip, float r, u32 col, int sides, vec3 side, float bend) {
  const vec3 d = tip - root;
  const vec3 w = std::fabs(glm::normalize(d).y) < 0.9f ? vec3(0, 1, 0) : vec3(1, 0, 0);
  const vec3 off = glm::length(side) > 1e-4f ? glm::normalize(side) * bend : vec3(0);
  const u32 dark = shadeKeep(col, 0.82f);
  P.tube({{root - d * 0.06f, w, r, r, col}, {root + d * 0.4f + off * 0.55f, w, r * 0.62f, r * 0.62f, col}, {root + d * 0.75f + off * 0.9f, w, r * 0.3f, r * 0.3f, dark},
          {tip + off, w, r * 0.05f, r * 0.05f, dark}}, sides, true, true);
}

void gem(Part& P, vec3 c, vec3 ax, float r, float len, u32 col, int sides) {
  const vec3 a = glm::normalize(ax);
  const vec3 w = std::fabs(a.y) < 0.9f ? vec3(0, 1, 0) : vec3(1, 0, 0);
  const u32 lite = shadeKeep(col, 1.08f), dim = shadeKeep(col, 0.86f);
  P.tube({{c - a * (len * 0.38f), w, r * 0.06f, r * 0.06f, dim}, {c - a * (len * 0.12f), w, r, r, col}, {c + a * (len * 0.22f), w, r * 0.86f, r * 0.86f, lite},
          {c + a * (len * 0.62f), w, r * 0.05f, r * 0.05f, lite}}, sides, true, true);
}

void lump(Part& P, vec3 c, vec3 rad, u32 col, int sides, float lop) {
  const u32 a = col, b = shadeKeep(col, 0.9f);
  P.tube({{c + vec3(0, -rad.y, 0), vec3(1, 0, 0), rad.x * 0.25f, rad.z * 0.25f, b},
          {c + vec3(lop * rad.x * 0.2f, -rad.y * 0.62f, 0), vec3(1, 0, 0), rad.x * 0.86f, rad.z * 0.86f, a},
          {c + vec3(-lop * rad.x * 0.15f, rad.y * 0.05f, lop * rad.z * 0.1f), vec3(1, 0, 0), rad.x, rad.z, a},
          {c + vec3(lop * rad.x * 0.1f, rad.y * 0.62f, 0), vec3(1, 0, 0), rad.x * 0.78f, rad.z * 0.78f, b},
          {c + vec3(0, rad.y, 0), vec3(1, 0, 0), rad.x * 0.2f, rad.z * 0.2f, b}}, sides, true, true);
}

void seam(Part& P, const std::vector<vec3>& pts, vec3 out, float w, u32 col, float thick) {
  if (pts.size() < 2) return;
  std::vector<Ring> R;
  for (size_t i = 0; i < pts.size(); i++) R.push_back({pts[i], glm::normalize(out), thick, w * (i == 0 || i + 1 == pts.size() ? 0.45f : 1.f), col});
  P.tube(R, 4, true, true);
}

void band(Part& P, vec3 c, vec3 ax, float r, float h, u32 col, int sides) {
  const vec3 a = glm::normalize(ax);
  const vec3 w = std::fabs(a.y) < 0.9f ? vec3(0, 1, 0) : vec3(1, 0, 0);
  P.tube({{c - a * (h * 0.5f), w, r * 0.94f, r * 0.94f, col}, {c, w, r, r, col}, {c + a * (h * 0.5f), w, r * 0.94f, r * 0.94f, col}}, sides, true, true);
}

// ------------------------------------------------------------------ 3: the Forge Titan, a colossus of basalt with lava in its
// seams: hunched over a great chest, its small head sunk between boulder shoulders, arms to its knuckles, two vents on its
// back. Its heart glows behind two chest plates that swing open while it stands open; its vents' lids lift.
void shapeForgeTitan(Build& B) {
  const u32 lava = glowCol(B.meanOf("core", rgbCol(255, 170, 60))), hot = glowCol(rgbCol(255, 132, 34));
  const u32 obs = shadeCol(B.meanOf("pad", rgbCol(40, 34, 34)), 0.62f);
  if (Part* P = B.part("body")) {   // a waist under a chest that bulges forward, a hump of back over it
    P->loft(loft(B, 1, {{0, 0.52f, 0.66f, 0, 0.5f}, {0.3f, 0.74f, 0.84f, 0, 0.2f}, {0.62f, 1.0f, 1.0f, 0, -0.3f}, {0.84f, 1.0f, 0.95f, 0, 0.3f}, {1, 0.64f, 0.62f, 0, 0.9f}}, 3.4f, 0.85f, 0.6f));
    // a ridge of obsidian spikes down the hump, raking back
    for (int i = 0; i < 4; i++) {
      const float y = 11.2f - i * 2.6f, z = P->mx.z - 0.2f - i * 0.1f;
      spike(*P, vec3(0, y, z - 1.0f), vec3(0, y + 1.6f - i * 0.2f, z + 2.6f - i * 0.3f), 0.9f - i * 0.12f, obs, 5);
    }
    // stones heaped on the shoulders' tops (between the pads and the head)
    for (float s : {-1.f, 1.f}) lump(*P, vec3(s * 3.4f, 12.3f, 1.0f), vec3(1.8f, 1.1f, 1.9f), shadeCol(P->mean(), 0.92f), 6, s * 0.6f);
    // lava running in two cracks down the belly to the waist
    for (float s : {-1.f, 1.f}) seam(*P, {vec3(s * 2.8f, 3.4f, P->mn.z + 0.55f), vec3(s * 1.6f, 1.6f, P->mn.z + 1.0f), vec3(s * 2.2f, -0.6f, P->mn.z + 1.6f)}, vec3(0, 0, -1), 0.5f, hot);
  }
  if (Part* P = B.part("pelvis")) {
    P->loft(loft(B, 1, {{0, 0.78f, 0.8f}, {0.5f, 1, 1}, {1, 0.94f, 0.94f}}, 1.4f, 0.8f, 0.3f));
    band(*P, vec3(0, 1.1f, 0), vec3(0, 1, 0), 4.0f, 0.5f, hot, 8);   // (lava where the waist meets the chest)
  }
  if (Part* P = B.part("head")) {   // a heavy brow over a short face, burning eyes under it, horns curling forward
    P->loft(loft(B, 2, {{0, 0.72f, 0.66f, 0, -0.4f, 0.86f}, {0.28f, 0.96f, 0.94f, 0, 0, 0.9f}, {0.7f, 1, 1, 0, 0.2f}, {1, 0.84f, 0.8f, 0, 0.3f}}, 2.0f, 0.8f, 0.3f));
    const u32 brow = shadeCol(P->mean(), 0.9f);
    const float zf = P->mn.z + 1.0f, X = P->mx.x;
    slab(*P, {{-X, 2.1f, zf}, {-1.3f, 3.2f, zf - 0.8f}, {0, 2.7f, zf - 1.0f}, {1.3f, 3.2f, zf - 0.8f}, {X, 2.1f, zf}, {X - 0.3f, 1.2f, zf - 0.2f}, {0, 1.5f, zf - 0.9f}, {-X + 0.3f, 1.2f, zf - 0.2f}}, vec3(0, 0.4f, -1), 1.3f, brow);
    for (float s : {-1.f, 1.f}) {
      lump(*P, vec3(s * 1.45f, 0.6f, zf - 0.35f), vec3(1.05f, 0.65f, 0.5f), shadeCol(brow, 0.45f), 6);   // (its socket)
      gem(*P, vec3(s * 1.45f, 0.62f, zf - 0.75f), vec3(s * 0.25f, 0.05f, -1), 0.62f, 0.9f, lava, 6);   // (a coal of an eye in it)
      P->tube({{vec3(s * 2.7f, 2.3f, zf + 0.9f), vec3(0, 1, 0), 0.85f, 0.85f, obs}, {vec3(s * 4.0f, 3.0f, zf + 0.6f), vec3(0, 1, 0), 0.65f, 0.65f, obs},
               {vec3(s * 4.7f, 4.2f, zf - 0.5f), vec3(0, 1, 0), 0.4f, 0.4f, shadeCol(obs, 0.85f)}, {vec3(s * 4.4f, 5.4f, zf - 1.7f), vec3(0, 1, 0), 0.05f, 0.05f, shadeCol(obs, 0.85f)}}, 5, true, true);
    }
    // a seam of lava across the brow, and the furnace in its throat, seen when the jaw drops
    seam(*P, {vec3(-2.2f, 3.3f, zf + 0.2f), vec3(-0.7f, 3.9f, zf + 0.8f), vec3(0.8f, 3.6f, zf + 0.9f), vec3(2.1f, 4.0f, zf + 1.4f)}, vec3(0, 1, -0.4f), 0.45f, hot);
    slab(*P, {{-1.8f, -1.6f, P->mn.z + 1.8f}, {1.8f, -1.6f, P->mn.z + 1.8f}, {1.6f, 0.0f, P->mn.z + 2.2f}, {-1.6f, 0.0f, P->mn.z + 2.2f}}, vec3(0, 0, -1), 0.3f, lava);
  }
  if (Part* P = B.part("jaw")) {   // an underslung jaw, tusks at its corners and teeth along its rim
    P->loft(loft(B, 2, {{0, 0.78f, 0.86f, 0, 0.3f}, {0.45f, 1, 1}, {1, 0.92f, 0.9f}}, 0.9f, 0.6f));
    const float y = P->mx.y - 0.1f, z0 = P->mn.z + 0.5f;
    for (float s : {-1.f, 1.f}) spike(*P, vec3(s * 2.0f, y - 0.4f, z0 + 0.2f), vec3(s * 2.3f, y + 2.2f, z0 - 0.4f), 0.5f, rgbCol(214, 200, 176), 5);
    for (int i = -1; i <= 1; i++) spike(*P, vec3(i * 0.8f, y - 0.2f, z0), vec3(i * 0.8f, y + 0.9f, z0 - 0.1f), 0.28f, rgbCol(200, 186, 160), 4);
  }
  // the arms: a boulder of a shoulder, a long upper arm, a forearm swelling to a fist that drags near the ground
  B.each([](const RigPart& p) { return p.role == "armR" || p.role == "armL"; }, [&](Part& P) {
    P.loft(loft(B, 1, {{0, 0.8f, 0.8f}, {0.22f, 0.95f, 0.95f}, {0.68f, 1.06f, 1.04f}, {1, 0.9f, 0.9f}}, 1.5f, 0.7f, 0.4f));
    band(P, vec3(0, P.mn.y + 0.5f, 0), vec3(0, 1, 0), 2.1f, 0.7f, hot, 7);   // (the elbow's lava)
  });
  B.each([](const RigPart& p) { return p.role == "foreR" || p.role == "foreL"; }, [&](Part& P) {
    P.loft(loftIn(B, 1, vec3(-2.5f, -6.8f, -2.6f), vec3(2.5f, P.mx.y, 2.6f), {{0, 1.08f, 1.08f}, {0.5f, 0.98f, 0.98f}, {1, 0.84f, 0.84f}}, 1.3f, 0.6f, 0.35f));
    P.loft(loftIn(B, 1, vec3(P.mn.x, P.mn.y, P.mn.z), vec3(P.mx.x, -5.8f, P.mx.z), {{0, 0.82f, 0.86f, 0, -0.2f}, {0.35f, 1, 1}, {0.8f, 0.96f, 0.96f}, {1, 0.8f, 0.8f}}, 1.8f, 0.5f, 0.35f));
    band(P, vec3(0, -6.2f, 0), vec3(0, 1, 0), 2.8f, 0.7f, hot, 8);   // (the wrist's lava)
    for (int i = 0; i < 4; i++) {   // knuckles: four studs of obsidian along the fist's front
      const float x = -2.4f + i * 1.6f;
      spike(P, vec3(x, -8.4f, P.mn.z + 0.6f), vec3(x * 1.05f, -8.8f, P.mn.z - 1.1f), 0.62f, obs, 5);
    }
  });
  B.each([](const RigPart& p) { return p.name == "padR" || p.name == "padL"; }, [&](Part& P) {   // a boulder of a shoulder
    Loft L = loft(B, 1, {{0, 0.7f, 0.72f}, {0.35f, 1, 1}, {0.7f, 0.94f, 0.92f, 0.3f * P.side()}, {1, 0.5f, 0.52f, 0.6f * P.side()}}, 2.6f, 1.f, 0.6f);
    L.dome[0] = 0.4f; L.dome[1] = 0.9f;
    P.loft(L);
    const float s = P.side();
    lump(P, vec3(s * 2.2f, 0.6f, 1.6f), vec3(1.3f, 1.1f, 1.2f), shadeCol(P.mean(), 1.08f), 6, 0.5f);
    for (int i = 0; i < 3; i++) {
      const float z = -1.8f + i * 1.8f;
      spike(P, vec3(s * 1.0f, P.mx.y - 0.6f, z), vec3(s * (2.6f + 0.3f * i), P.mx.y + 2.0f - 0.4f * i, z + 0.4f), 0.7f, obs, 5);
    }
  });
  // the legs: thick pillars, a ring of lava at the knee, a stone foot with three claws
  B.each([](const RigPart& p) { return p.role == "legR" || p.role == "legL"; }, [&](Part& P) {
    P.loft(loft(B, 1, {{0, 0.88f, 0.88f}, {0.5f, 1, 1}, {1, 1.04f, 1.04f}}, 1.3f, 0.7f, 0.35f));
    band(P, vec3(0, P.mn.y + 0.3f, 0), vec3(0, 1, 0), 2.05f, 0.6f, hot, 7);
  });
  B.each([](const RigPart& p) { return p.role == "shinR" || p.role == "shinL"; }, [&](Part& P) {
    P.loft(loftIn(B, 1, vec3(P.mn.x + 0.25f, -3.6f, -2.5f), vec3(P.mx.x - 0.25f, P.mx.y, 2.5f), {{0, 1.08f, 1.08f}, {0.5f, 0.92f, 0.92f}, {1, 1, 1}}, 1.3f, 0.6f, 0.3f));
    P.loft(loftIn(B, 2, vec3(P.mn.x, P.mn.y, P.mn.z), vec3(P.mx.x, -3.2f, P.mx.z), {{0, 0.8f, 1, 0, 0, 0.7f}, {0.3f, 1, 1}, {1, 0.9f, 1}}, 1.1f, 0.5f));
    for (int i = -1; i <= 1; i++) spike(P, vec3(i * 1.4f, P.mn.y + 0.6f, P.mn.z + 0.6f), vec3(i * 1.6f, P.mn.y + 0.15f, P.mn.z - 1.2f), 0.55f, obs, 4);
  });
  // the back's vents: chimneys of basalt, lava glowing at their mouths, a lid each
  B.each([](const RigPart& p) { return p.name == "ventR" || p.name == "ventL"; }, [&](Part& P) {
    P.loft(loft(B, 1, {{0, 1, 1}, {0.45f, 0.8f, 0.8f}, {0.85f, 0.7f, 0.7f}, {1, 0.86f, 0.86f}}, 0.9f, 0.8f, 0.2f));
    lump(P, vec3(0, P.mx.y + 0.02f, 0), vec3(1.05f, 0.12f, 1.05f), lava, 8);
  });
  B.each([](const RigPart& p) { return p.name == "lidR" || p.name == "lidL"; }, [&](Part& P) {
    Loft L = loft(B, 2, {{0, 0.9f, 0.9f}, {0.5f, 1, 1}, {1, 0.92f, 0.9f}}, 0.45f, 0.8f);
    L.dome[0] = L.dome[1] = 0.2f;
    P.loft(L);
    spike(P, vec3(0, P.mx.y - 0.1f, 1.7f), vec3(0, P.mx.y + 1.1f, 2.4f), 0.4f, obs, 4);
  });
  if (Part* P = B.part("core")) {   // a cluster of burning crystal
    P->loft(loft(B, 2, {{0, 0.7f, 0.7f}, {0.5f, 1, 1}, {1, 0.9f, 0.9f}}, 1.0f, 1.f));
    const u32 c = glowCol(B.meanOf("core", rgbCol(255, 200, 80)));
    gem(*P, vec3(0, 0.2f, P->mn.z + 0.2f), vec3(0, 0.3f, -1), 1.3f, 2.8f, c, 6);
    gem(*P, vec3(-1.2f, -1.2f, P->mn.z + 0.4f), vec3(-0.6f, -0.4f, -1), 0.8f, 1.8f, c, 5);
    gem(*P, vec3(1.3f, 1.4f, P->mn.z + 0.4f), vec3(0.6f, 0.5f, -1), 0.8f, 1.8f, c, 5);
  }
  B.each([](const RigPart& p) { return p.name == "chestR" || p.name == "chestL"; }, [&](Part& P) {   // the heart's two doors
    P.loft(loft(B, 1, {{0, 0.82f, 0.9f}, {0.25f, 1, 1}, {0.75f, 1, 1}, {1, 0.82f, 0.9f}}, 0.7f, 0.7f, 0.3f));
    const float s = P.side();
    for (int i = 0; i < 2; i++) spike(P, vec3(s * -2.0f, -1.6f + i * 3.2f, P.mn.z + 0.3f), vec3(s * -2.4f, -1.8f + i * 3.6f, P.mn.z - 0.9f), 0.45f, obs, 4);
  });
}

// ------------------------------------------------------------------ 1: the Dune Maw, a great worm of the dunes: an
// armoured dome of a head with a crest and swept horns, rows of small glowing eyes, four jaws that close to a beak and
// open on a ring of teeth round a glowing gullet; ringed segments, each plated and spined, down to a spiked tail
void shapeDuneMaw(Build& B) {
  const u32 bone = rgbCol(226, 214, 186), boneD = rgbCol(186, 170, 140);
  const u32 eye = glowCol(B.meanOf("throat", rgbCol(90, 214, 194)));
  const u32 rimC = shadeCol(B.meanOf("jawT", rgbCol(150, 70, 44)), 0.72f);
  if (Part* P = B.part("head")) {
    Loft H = loft(B, 2, {{0, 0.7f, 0.72f, 0, -0.3f}, {0.18f, 0.9f, 0.92f}, {0.5f, 1.0f, 1.0f, 0, 0.3f}, {0.85f, 0.96f, 0.94f}, {1, 0.8f, 0.82f, 0, -0.3f}}, 5.4f, 1.f, 0.7f);
    H.dome[0] = 0.8f; H.dome[1] = 1.4f;
    P->loft(H);
    // the crest: a keel of armour from brow to nape
    slab(*P, {{0, 11.2f, -7.6f}, {0, 14.2f, -4.4f}, {0, 15.6f, -0.6f}, {0, 14.2f, 2.6f}, {0, 11.6f, 3.2f}}, vec3(1, 0, 0), 1.7f, rimC);
    // horns sweeping back off the crown
    for (float s : {-1.f, 1.f})
      P->tube({{vec3(s * 4.4f, 10.2f, -3.0f), vec3(0, 1, 0), 1.0f, 1.0f, bone}, {vec3(s * 6.0f, 12.0f, 0.5f), vec3(0, 1, 0), 0.8f, 0.8f, bone},
               {vec3(s * 6.9f, 12.9f, 4.4f), vec3(0, 1, 0), 0.46f, 0.46f, boneD}, {vec3(s * 6.6f, 13.2f, 7.8f), vec3(0, 1, 0), 0.06f, 0.06f, boneD}}, 6, true, true);
    // three small eyes a side, sunk behind the jaws
    for (float s : {-1.f, 1.f}) for (int i = 0; i < 3; i++) {
      const vec3 c(s * (6.3f - i * 0.25f), 8.6f - i * 1.0f, -6.6f + i * 1.7f);
      lump(*P, c - vec3(s * 0.3f, 0, 0), vec3(0.95f, 0.8f, 0.95f), shadeCol(rimC, 0.6f), 6);   // (its socket)
      gem(*P, c + vec3(s * 0.2f, 0, 0), vec3(s, 0, -0.3f), 0.62f - i * 0.08f, 1.0f, eye, 5);
    }
    // the collar round the mouth, and a ring of teeth inside it round the gullet
    band(*P, vec3(0, 6.0f, -8.7f), vec3(0, 0, 1), 6.1f, 1.4f, rimC, 10);
    for (int i = 0; i < 10; i++) {
      const float a = TAU * i / 10 + 0.31f, r = 4.6f;
      const vec3 root(std::cos(a) * r, 6.0f + std::sin(a) * r, -8.4f);
      spike(*P, root, vec3(std::cos(a) * 1.8f, 6.0f + std::sin(a) * 1.8f, -7.6f), 0.55f, bone, 4);
    }
  }
  if (Part* P = B.part("throat")) {
    Loft L = loft(B, 2, {{0, 0.82f, 0.82f}, {1, 1, 1}}, 2.6f, 1.f);
    L.dome[1] = 0.6f;
    P->loft(L);
  }
  // the jaws: curved blades, their teeth on the inside
  auto jaw = [&](Part& P, int across, float sgn) {   // across: the axis it curls on (1: top and bottom jaws, 0: side jaws); sgn: which way is in
    Loft L = loft(B, 2, {}, 1.0f, 0.8f);
    auto K = [&](float t, float s, float curl) { Key k{t}; if (across == 1) { k.su = s; k.sv = std::min(1.f, s + 0.25f); k.ov = curl * sgn; } else { k.sv = s; k.su = std::min(1.f, s + 0.25f); k.ou = curl * sgn; } return k; };
    L.keys = {K(0, 0.12f, 1.2f), K(0.35f, 0.55f, 0.55f), K(0.75f, 0.9f, 0.1f), K(1, 1, 0)};
    if (across == 1) { if (sgn < 0) L.keys[0].wBot = L.keys[1].wBot = 0.7f; else L.keys[0].wTop = L.keys[1].wTop = 0.7f; }
    P.loft(L);
    const vec3 in = across == 1 ? vec3(0, sgn, 0) : vec3(sgn, 0, 0), wide = across == 1 ? vec3(1, 0, 0) : vec3(0, 1, 0);
    const float half = across == 1 ? 4.2f : 3.0f;
    for (int row = 0; row < 2; row++) for (int i = 0; i < 4 - row; i++) {
      const float z = -6.2f + row * 3.2f, x = (i - (3 - row) * 0.5f) * (half * 2 / 4.f) * (1 - row * 0.15f) * (row ? 1.f : 0.75f);
      const vec3 root = wide * x + in * 0.6f + vec3(0, 0, z);
      spike(P, root, root + in * (2.4f - row * 0.5f) + vec3(0, 0, 1.0f), 0.48f - row * 0.06f, i % 2 ? boneD : bone, 4);
    }
  };
  if (Part* P = B.part("jawT")) jaw(*P, 1, -1);
  if (Part* P = B.part("jawB")) jaw(*P, 1, 1);
  if (Part* P = B.part("jawR")) jaw(*P, 0, -1);
  if (Part* P = B.part("jawL")) jaw(*P, 0, 1);
  // the segments: rings that overlap, a keel of plate and two spines on each, its belly on the ground
  int n = 0; while (B.M.find("seg" + std::to_string(n + 1)) >= 0) n++;
  for (int i = 1; i <= n; i++) if (Part* P = B.part("seg" + std::to_string(i))) {
    const vec3 lo = P->mn, hi = P->mx;
    const float w = hi.x, hh = hi.y - lo.y, ln = hi.z, y0 = lo.y, last = i == n;
    // (scaled about its middle, its belly kept on the ground at its rings and arched a little between them)
    auto K = [&](float t, float s, float arch = 0) { return Key{t, s, s, 0, (s - 1) * hh * 0.5f + arch}; };
    std::vector<Key> keys = last ? std::vector<Key>{K(0, 1), K(0.1f, 1.02f), K(0.16f, 0.9f, 0.3f), K(0.5f, 0.72f, 0.5f), K(1, 0.14f, 0.9f)}
                                 : std::vector<Key>{K(0, 1), K(0.1f, 1.03f), K(0.17f, 0.9f, 0.25f), K(0.55f, 0.97f, 0.45f), K(1, 0.86f, 0.1f)};
    Loft L = loft(B, 2, keys, std::min(w, hh * 0.5f) * 0.62f, 1.f, 0.4f);
    L.dome[0] = L.dome[1] = std::min(1.2f, w * 0.2f);
    P->loft(L);
    const float zk = last ? ln * 0.45f : ln - 0.6f, top = y0 + (last ? hh * 0.78f : hh);
    slab(*P, {{0, top - 0.4f, 0.4f}, {0, top + 1.4f, 1.6f}, {0, top + 1.9f, zk * 0.6f}, {0, top - 0.3f, zk}}, vec3(1, 0, 0), std::max(0.8f, w * 0.3f), rimC);
    for (float s : {-1.f, 1.f}) spike(*P, vec3(s * w * 0.5f, y0 + (top - y0) * 0.86f, ln * 0.3f), vec3(s * w * 0.85f, top + 2.2f - 0.6f * (i / (float)n), ln * 0.72f), std::max(0.4f, w * 0.13f), i % 2 ? boneD : bone, 5);
    if (last) for (int k = -1; k <= 1; k++)   // the tail's spikes
      spike(*P, vec3(k * 0.4f, y0 + hh * 0.3f, ln - 1.2f), vec3(k * 1.8f, y0 + hh * 0.45f + (k == 0 ? 1.6f : 0.6f), ln + 2.4f), 0.55f, bone, 5);
  }
}

// ------------------------------------------------------------------ 2: the Hollow Mother, a brood-mother of the ice: a dark
// carapace and long jointed legs to ice-claw points, a great shell of packed ice on her back crowned with blue crystal and
// cracked where her brood glows through, egg sacs clustered on her flanks, a belly sac that glows, eight eyes and fangs
void shapeHollowMother(Build& B) {
  const u32 glow = glowCol(B.meanOf("sac", rgbCol(170, 255, 240)));
  const u32 ice = B.meanOf("thorax", rgbCol(80, 110, 140));
  const u32 blue = shadeCol(rgbCol(120, 190, 240), 1.0f), rime = rgbCol(214, 236, 250), fangC = rgbCol(220, 232, 240);
  if (Part* P = B.part("thorax")) {
    Loft L = loft(B, 2, {{0, 0.8f, 0.8f}, {0.5f, 1, 1}, {1, 0.86f, 0.86f}}, 2.6f, 1.f, 0.4f);
    L.dome[0] = L.dome[1] = 0.4f;
    P->loft(L);
    for (int i = -1; i <= 1; i++) gem(*P, vec3(i * 1.6f, P->mx.y - 0.2f, i * 0.8f), vec3(i * 0.3f, 1, 0.4f), 0.7f, 2.6f - std::abs(i) * 0.6f, blue, 5);
  }
  if (Part* P = B.part("abdomen")) {   // the shell: an egg of packed ice, a ridge of blue crystal down it, cracks of light
    Loft L = loft(B, 2, {{0, 0.55f, 0.55f, 0, -0.5f}, {0.15f, 0.86f, 0.86f}, {0.5f, 1, 1, 0, 0.4f}, {0.85f, 0.88f, 0.9f, 0, 0.6f}, {1, 0.42f, 0.48f, 0, 0.4f}}, 5.2f, 1.f, 0.8f);
    L.dome[1] = 1.0f;
    P->loft(L);
    const float y = P->mx.y;
    for (int i = 0; i < 6; i++) {   // the ridge: two rows of crystals raking back
      const float z = 1.5f + i * 2.9f, k = 1 - std::fabs(i - 2.2f) / 4.f;
      for (float s : {-1.f, 1.f}) gem(*P, vec3(s * (2.0f + 0.3f * i), y - 0.8f - std::pow(i / 5.f, 2.f) * 3.0f, z), vec3(s * 0.5f, 1, 0.55f), 0.9f + k * 0.5f, 3.2f + k * 2.6f, i % 2 ? blue : rime, 5);
    }
    for (int i = 0; i < 3; i++) {   // the cracks the brood shows through
      const float z = 4.0f + i * 4.6f;
      seam(*P, {vec3(-5.6f, y - 3.6f - i * 0.4f, z), vec3(-3.0f, y - 0.6f, z + 1.2f), vec3(0, y + 0.05f, z + 0.4f), vec3(3.2f, y - 0.8f, z + 1.6f), vec3(5.8f, y - 3.8f, z + 1.0f)}, vec3(0, 1, 0), 0.55f, glow, 0.25f);
    }
    for (float s : {-1.f, 1.f}) for (int i = 0; i < 4; i++) {   // egg sacs clustered on her flanks, near the back
      const vec3 c(s * (7.0f - (i % 2) * 0.6f), -0.6f + (i / 2) * 2.4f - (i % 2) * 1.0f, 10.5f + i * 2.0f);
      lump(*P, c, vec3(1.7f, 1.5f, 1.7f), glow, 6, (i % 2) * 0.5f);
    }
  }
  if (Part* P = B.part("sac")) {
    Loft L = loft(B, 2, {{0, 0.6f, 0.7f}, {0.4f, 1, 1}, {1, 0.7f, 0.8f}}, 2.0f, 1.f, 0.4f);
    L.dome[0] = L.dome[1] = 0.8f;
    P->loft(L);
  }
  if (Part* P = B.part("head")) {   // a wedge of a head, eight eyes over the fangs, a crown of icicles
    P->loft(loft(B, 2, {{0, 0.74f, 0.66f, 0, -0.5f}, {0.35f, 0.96f, 0.95f}, {1, 0.9f, 0.9f}}, 2.0f, 0.9f, 0.3f));
    const float zf = P->mn.z + 0.7f;
    for (float s : {-1.f, 1.f}) {
      const u32 sock = shadeCol(P->mean(), 0.5f);
      lump(*P, vec3(s * 1.5f, 1.6f, zf + 0.2f), vec3(1.3f, 1.2f, 0.7f), sock, 6);
      gem(*P, vec3(s * 1.5f, 1.6f, zf - 0.25f), vec3(s * 0.25f, 0.2f, -1), 1.05f, 1.6f, glow, 6);
      gem(*P, vec3(s * 2.9f, 2.5f, zf + 1.3f), vec3(s * 0.6f, 0.3f, -1), 0.7f, 1.2f, glow, 5);
      gem(*P, vec3(s * 0.8f, 3.2f, zf + 1.4f), vec3(s * 0.2f, 0.8f, -0.6f), 0.6f, 1.1f, glow, 5);
      gem(*P, vec3(s * 3.4f, 0.6f, zf + 2.3f), vec3(s, 0, -0.5f), 0.6f, 1.1f, glow, 5);
    }
    for (int i = -2; i <= 2; i++) spike(*P, vec3(i * 1.5f, P->mx.y - 0.4f, -1.4f + std::abs(i) * 0.5f), vec3(i * 2.2f, P->mx.y + 3.2f - std::abs(i) * 0.7f, 1.6f + std::abs(i) * 0.4f), 0.55f, i % 2 ? rime : blue, 5);
  }
  B.each([](const RigPart& p) { return p.name == "fangR" || p.name == "fangL"; }, [&](Part& P) {
    P.loft(loft(B, 1, {{0, 0.3f, 0.35f, 0, 0.5f}, {0.4f, 0.72f, 0.78f, 0, 0.2f}, {1, 1, 1}}, 0.7f, 0.8f));
    spike(P, vec3(0, P.mn.y + 1.2f, 0.1f), vec3(-P.side() * 0.4f, P.mn.y - 1.4f, 1.0f), 0.55f, fangC, 5);
  });
  B.each([](const RigPart& p) { return p.name == "palpR" || p.name == "palpL"; }, [&](Part& P) {
    P.loft(loft(B, 2, {{0, 0.6f, 0.6f}, {0.5f, 1.05f, 1.05f}, {1, 0.85f, 0.85f}}, 0.5f, 1.f));
    spike(P, vec3(0, 0, P.mn.z + 0.4f), vec3(0, -0.8f, P.mn.z - 1.0f), 0.45f, fangC, 4);
  });
  // the legs: a thigh swelling at the hip, a spike of ice at the knee; a long shin tapering to a claw of ice
  B.each([](const RigPart& p) { return p.role == "sleg"; }, [&](Part& P) {
    const float s = P.side();
    std::vector<Key> k = {{0, 0.95f, 0.95f}, {0.15f, 1.15f, 1.15f}, {0.6f, 0.86f, 0.86f}, {1, 0.96f, 0.96f}};
    if (s < 0) { for (Key& q : k) q.t = 1 - q.t; std::reverse(k.begin(), k.end()); }
    P.loft(loft(B, 0, k, 0.9f, 1.f, 0.2f));
    const float xk = s > 0 ? P.mx.x - 0.8f : P.mn.x + 0.8f;
    spike(P, vec3(xk, 1.0f, 0), vec3(xk + s * 0.8f, 4.2f, 0.6f), 0.62f, rime, 5);
    band(P, vec3(s > 0 ? P.mn.x + 1.4f : P.mx.x - 1.4f, 0, 0), vec3(1, 0, 0), 1.55f, 0.6f, blue, 7);
  });
  B.each([](const RigPart& p) { return p.role == "sshin"; }, [&](Part& P) {
    P.loft(loft(B, 1, {{0, 0.14f, 0.14f}, {0.22f, 0.5f, 0.5f}, {0.66f, 0.86f, 0.86f}, {0.92f, 1.06f, 1.06f}, {1, 0.95f, 0.95f}}, 0.9f, 1.f, 0.2f));
    const float s = P.side();
    for (int i = 0; i < 2; i++) { const float y = -4.0f - i * 4.2f; spike(P, vec3(s * 0.7f, y, 0), vec3(s * 2.2f, y + 1.6f, 0.4f), 0.42f, rime, 4); }
  });
}

// ------------------------------------------------------------------ 4: the Swarm Mother, a winged queen of the egg worlds: a
// crowned head with great glowing eyes and hooked mandibles, two pairs of veined wings, six folded legs, a great striped
// abdomen studded with glowing eggs and tipped with a sting, her brood glowing under it
static float keySu(const std::vector<Key>& K, float t) {   // (a loft's width at t along it)
  if (t <= K.front().t) return K.front().su;
  for (size_t i = 1; i < K.size(); i++) if (t <= K[i].t) return K[i - 1].su + (K[i].su - K[i - 1].su) * (t - K[i - 1].t) / std::max(1e-4f, K[i].t - K[i - 1].t);
  return K.back().su;
}
void shapeSwarmMother(Build& B) {
  const u32 eye = glowCol(B.meanOf("brood", rgbCol(182, 255, 59)));
  const u32 dark = B.meanOf("mandR", rgbCol(50, 40, 60)), band_ = shadeCol(dark, 0.9f);
  if (Part* P = B.part("thorax")) {
    Loft L = loft(B, 2, {{0, 0.78f, 0.8f}, {0.4f, 1, 1}, {1, 0.82f, 0.84f}}, 2.2f, 1.f, 0.5f);
    L.dome[0] = L.dome[1] = 0.6f;
    P->loft(L);
    for (float s : {-1.f, 1.f}) lump(*P, vec3(s * 2.6f, 3.0f, -0.2f), vec3(1.2f, 0.7f, 2.4f), dark, 6);   // (where the wings join)
    band(*P, vec3(0, 0, P->mn.z + 0.4f), vec3(0, 0, 1), 3.1f, 0.9f, band_, 8);
  }
  if (Part* P = B.part("head")) {   // a crowned head: great glowing eyes on its sides, a tiara of spikes
    Loft L = loft(B, 2, {{0, 0.62f, 0.6f, 0, -0.6f}, {0.4f, 0.95f, 0.95f}, {1, 0.85f, 0.85f}}, 1.8f, 1.f, 0.3f);
    L.dome[0] = 0.5f;
    P->loft(L);
    for (float s : {-1.f, 1.f}) {
      lump(*P, vec3(s * 2.55f, 0.9f, -2.6f), vec3(1.25f, 1.6f, 1.8f), eye, 7, 0.3f);
      gem(*P, vec3(s * 1.0f, 2.2f, -4.0f), vec3(s * 0.2f, 0.4f, -1), 0.4f, 0.8f, eye, 5);   // (small eyes over the beak)
    }
    for (int i = -2; i <= 2; i++) spike(*P, vec3(i * 1.0f, P->mx.y - 0.3f, -1.0f + std::abs(i) * 0.4f), vec3(i * 1.5f, P->mx.y + 2.4f - std::abs(i) * 0.5f, 0.4f + std::abs(i) * 0.3f), 0.45f, dark, 5);
    gem(*P, vec3(0, P->mx.y + 0.5f, -1.6f), vec3(0, 1, -0.3f), 0.55f, 1.2f, eye, 6);   // (the crown's jewel)
  }
  B.each([](const RigPart& p) { return p.name == "mandR" || p.name == "mandL"; }, [&](Part& P) {
    P.loft(loft(B, 2, {{0, 0.25f, 0.4f, P.side() * -0.4f}, {0.5f, 0.85f, 0.9f}, {1, 1, 1}}, 0.5f, 0.8f));
    spike(P, vec3(-P.side() * 0.3f, -0.2f, P.mn.z + 0.8f), vec3(-P.side() * 1.4f, -0.4f, P.mn.z - 0.4f), 0.35f, shadeCol(dark, 0.8f), 4);
  });
  B.each([](const RigPart& p) { return p.name == "antR" || p.name == "antL"; }, [&](Part& P) {   // feathered feelers
    const float s = P.side();
    P.tube({{vec3(0, 0, 0), vec3(1, 0, 0), 0.32f, 0.32f, dark}, {vec3(s * 0.2f, 3.0f, -0.3f), vec3(1, 0, 0), 0.24f, 0.24f, dark}, {vec3(s * 0.4f, 6.6f, -0.9f), vec3(1, 0, 0), 0.16f, 0.16f, dark}}, 5, true, false);
    lump(P, vec3(s * 0.45f, 6.6f, -0.9f), vec3(0.7f, 0.45f, 0.5f), eye, 5);
  });
  if (Part* P = B.part("abdomen")) {   // the great abdomen: bands of dark chitin, glowing eggs along its sides, a sting
    const std::vector<Key> K = {{0, 0.6f, 0.6f}, {0.15f, 0.9f, 0.92f}, {0.5f, 1, 1, 0, -0.3f}, {0.82f, 0.9f, 0.88f}, {1, 0.35f, 0.35f, 0, 0.6f}};
    Loft L = loft(B, 2, K, 4.0f, 1.f, 0.6f);
    L.dome[0] = 0.6f; L.dome[1] = 1.0f;
    P->loft(L);
    const float z0 = P->mn.z, n = P->mx.z - P->mn.z, half = P->mx.x;
    for (int i = 0; i < 4; i++) {
      const float t = 0.22f + i * 0.17f, z = z0 + t * n;
      band(*P, vec3(0, -0.1f, z), vec3(0, 0, 1), half * keySu(K, t) * 0.97f, 1.1f, band_, 10);
      if (i < 3) for (float s : {-1.f, 1.f}) lump(*P, vec3(s * half * keySu(K, t + 0.085f) * 0.86f, -0.5f, z + 0.085f * n), vec3(0.9f, 1.1f, 1.1f), eye, 6);
    }
    spike(*P, vec3(0, 0.3f, P->mx.z - 1.2f), vec3(0, -0.8f, P->mx.z + 3.4f), 0.9f, dark, 6);
  }
  if (Part* P = B.part("brood")) {
    Loft L = loft(B, 2, {{0, 0.6f, 0.7f}, {0.5f, 1, 1}, {1, 0.6f, 0.7f}}, 1.6f, 1.f, 0.4f);
    L.dome[0] = L.dome[1] = 0.6f;
    P->loft(L);
  }
  // the wings: veined membranes, rounded at the tips (the picture's own veins kept, clear between: Loft::sheer)
  B.each([](const RigPart& p) { return p.role == "wing"; }, [&](Part& P) {
    const float s = P.side();
    std::vector<Key> k = {{0, 0.36f, 1}, {0.22f, 0.95f, 1, 0.5f, 0.5f}, {0.6f, 1.0f, 1, 0.9f, 0.9f}, {0.88f, 0.7f, 1, 0.9f, 0.4f}, {1, 0.18f, 1, 0.6f, -0.3f}};   // (arched along its span)
    if (s < 0) { for (Key& q : k) q.t = 1 - q.t; std::reverse(k.begin(), k.end()); }
    Loft L = loft(B, 0, k, 0.2f, 0.f);
    L.tile = 0; L.sheer = 2;
    P.loft(L);
  });
  B.each([](const RigPart& p) { return p.name.rfind("leg", 0) == 0; }, [&](Part& P) {
    P.loft(loft(B, 1, {{0, 0.7f, 0.7f}, {0.7f, 1, 1}, {1, 0.9f, 0.9f}}, 0.4f, 1.f));
  });
  B.each([](const RigPart& p) { return p.name.rfind("shin", 0) == 0; }, [&](Part& P) {
    P.loft(loft(B, 1, {{0, 0.3f, 0.3f}, {0.6f, 0.85f, 0.85f}, {1, 1, 1}}, 0.35f, 1.f));
    spike(P, vec3(0, P.mn.y + 0.6f, 0), vec3(0, P.mn.y - 0.6f, -1.2f), 0.3f, shadeCol(dark, 0.8f), 4);
  });
}

// ------------------------------------------------------------------ 5: the Bloom Queen, a carnivorous bloom of the spore
// worlds: a mound of roots and leaves, a thick stem with shelf fungi, a bulb whose spotted petals close over a glowing
// heart and open wide while she stands open, four tendrils round her ending in toothed pods
void shapeBloomQueen(Build& B) {
  const u32 glow = glowCol(B.meanOf("core", rgbCol(255, 123, 232)));
  const u32 leafC = shadeCol(B.meanOf("base", rgbCol(85, 107, 47)), 1.05f), capC = B.meanOf("pet0", rgbCol(90, 40, 90));
  const u32 tooth = rgbCol(236, 226, 200), stemC = B.meanOf("stem", rgbCol(200, 190, 150));
  if (Part* P = B.part("base")) {   // a mound of roots under a rosette of great leaves
    Loft L = loft(B, 1, {{0, 1, 1}, {0.6f, 0.8f, 0.8f}, {1, 0.45f, 0.45f}}, 3.0f, 1.f, 0.5f);
    L.dome[1] = 0.8f;
    P->loft(L);
    for (int i = 0; i < 7; i++) {
      const float a = TAU * (i + 0.3f) / 7, c = std::cos(a), sn = std::sin(a), r0 = 3.2f, r1 = 9.5f + (i % 3) * 1.2f, w = 2.2f;
      const vec3 dir(sn, 0, c), side(c, 0, -sn);
      auto at = [&](float r, float y, float wv) { return dir * r + side * wv + vec3(0, y, 0); };
      slab(*P, {at(r0, 1.6f, -0.6f), at((r0 + r1) * 0.45f, 0.5f, -w), at(r1 * 0.85f, 0.25f, -w * 0.7f), at(r1, 0.2f, 0), at(r1 * 0.85f, 0.25f, w * 0.7f), at((r0 + r1) * 0.45f, 0.5f, w), at(r0, 1.6f, 0.6f)},
           vec3(0, 1, 0), 0.35f, i % 2 ? leafC : shadeCol(leafC, 0.88f));
    }
    for (int i = 0; i < 5; i++) {   // roots crawling out over the ground
      const float a = TAU * (i + 0.8f) / 5;
      const vec3 d(std::sin(a), 0, std::cos(a));
      P->tube({{d * 4.0f + vec3(0, 1.2f, 0), vec3(0, 1, 0), 0.9f, 0.9f, stemC}, {d * 6.5f + vec3(0, 0.6f, 0), vec3(0, 1, 0), 0.6f, 0.5f, stemC}, {d * 8.6f + vec3(0, 0.25f, 0), vec3(0, 1, 0), 0.25f, 0.2f, shadeCol(stemC, 0.85f)}}, 5, true, true);
    }
  }
  if (Part* P = B.part("stem")) {
    P->loft(loft(B, 1, {{0, 1.14f, 1.14f}, {0.25f, 0.95f, 0.95f}, {0.7f, 0.86f, 0.86f}, {1, 0.92f, 0.92f}}, 1.4f, 1.f, 0.3f));
    for (int i = 0; i < 3; i++) {   // shelf fungi up the stem
      const float a = 1.3f + i * 2.2f, y = 3.0f + i * 2.6f;
      const vec3 d(std::sin(a), 0, std::cos(a)), sd(std::cos(a), 0, -std::sin(a));
      slab(*P, {d * 1.6f + sd * -1.6f + vec3(0, y, 0), d * 3.2f + sd * -1.2f + vec3(0, y + 0.3f, 0), d * 3.8f + vec3(0, y + 0.4f, 0), d * 3.2f + sd * 1.2f + vec3(0, y + 0.3f, 0), d * 1.6f + sd * 1.6f + vec3(0, y, 0)}, vec3(0, 1, 0), 0.7f, capC);
    }
    for (int i = 0; i < 4; i++) { const float a = i * 1.6f, y = 1.5f + i * 2.2f; const vec3 d(std::sin(a), 0, std::cos(a)); spike(*P, d * 1.8f + vec3(0, y, 0), d * 3.6f + vec3(0, y + 0.9f, 0), 0.4f, tooth, 4); }
  }
  if (Part* P = B.part("neck")) P->loft(loft(B, 1, {{0, 1.05f, 1.05f}, {0.5f, 0.85f, 0.85f}, {1, 1.0f, 1.0f}}, 1.1f, 1.f, 0.2f));
  if (Part* P = B.part("bulb")) {   // the cup the petals rise from
    Loft L = loft(B, 1, {{0, 0.5f, 0.5f}, {0.45f, 0.95f, 0.95f}, {1, 1.0f, 1.0f}}, 2.6f, 1.f, 0.5f);
    L.dome[0] = 0.8f;
    P->loft(L);
    for (int i = 0; i < 6; i++) { const float a = TAU * i / 6 + 0.5f; lump(*P, vec3(std::sin(a) * 4.0f, 0.4f, std::cos(a) * 4.0f), vec3(0.9f, 0.7f, 0.9f), shadeCol(capC, 1.1f), 5); }
  }
  if (Part* P = B.part("core")) {   // the glowing heart, stamens round it
    Loft L = loft(B, 1, {{0, 0.8f, 0.8f}, {0.6f, 1, 1}, {1, 0.5f, 0.5f}}, 1.4f, 1.f, 0.4f);
    L.dome[1] = 1.0f;
    P->loft(L);
    for (int i = 0; i < 6; i++) { const float a = TAU * i / 6; const vec3 d(std::sin(a), 0, std::cos(a)); spike(*P, d * 1.4f + vec3(0, 3.0f, 0), d * 2.6f + vec3(0, 7.0f, 0), 0.25f, stemC, 4); lump(*P, d * 2.6f + vec3(0, 7.0f, 0), vec3(0.45f), glow, 5); }
  }
  B.each([](const RigPart& p) { return p.name.rfind("pet", 0) == 0; }, [&](Part& P) {   // a spotted petal, jagged at its tip
    P.loft(loft(B, 1, {{0, 0.5f, 1}, {0.3f, 1.0f, 1}, {0.75f, 0.82f, 1, 0, -0.3f}, {1, 0.16f, 1, 0, -0.6f}}, 0.4f, 0.6f, 0.45f));
    for (int k = -1; k <= 1; k++) spike(P, vec3(k * 1.0f, P.mx.y - 1.6f + std::abs(k) * 0.8f, -0.7f), vec3(k * 1.2f, P.mx.y - 2.4f + std::abs(k) * 0.6f, -2.2f), 0.32f, tooth, 4);
  });
  B.each([](const RigPart& p) { return p.name.rfind("ten", 0) == 0; }, [&](Part& P) {
    const char seg = P.rig().name.back();
    if (seg == 'c') {   // the biting pod
      Loft L = loft(B, 1, {{0, 0.55f, 0.55f}, {0.45f, 1, 1}, {0.85f, 0.85f, 0.85f}, {1, 0.6f, 0.6f}}, 1.2f, 1.f, 0.4f);
      L.dome[0] = 0.4f;
      P.loft(L);
      for (int i = 0; i < 6; i++) { const float a = TAU * i / 6; const vec3 d(std::sin(a), 0, std::cos(a)); spike(P, d * 1.1f + vec3(0, P.mx.y - 0.3f, 0), d * 0.3f + vec3(0, P.mx.y + 1.3f, 0), 0.3f, tooth, 4); }
      lump(P, vec3(0, P.mx.y - 0.1f, 0), vec3(0.8f, 0.25f, 0.8f), glow, 6);
    } else {
      P.loft(loft(B, 1, {{0, 1, 1}, {0.5f, 0.86f, 0.86f}, {1, 0.92f, 0.92f}}, 0.8f, 1.f, 0.2f));
      for (int i = 0; i < 2; i++) { const float a = 0.8f + i * 2.9f + (seg == 'b') * 1.2f, y = 1.6f + i * 2.4f; const vec3 d(std::sin(a), 0, std::cos(a)); spike(P, d * 0.8f + vec3(0, y, 0), d * 2.0f + vec3(0, y + 0.8f, 0), 0.3f, tooth, 4); }
    }
  });
}

// ------------------------------------------------------------------ 6: the Geode Choir, a geode split open round a singing
// heart: two halves of a rough stone shell lined with crystal, teeth of crystal round their rims, a heart of glowing crystal
// with an eye in it between them, five great shards circling it
void shapeGeodeChoir(Build& B) {
  const u32 glow = glowCol(B.meanOf("core", rgbCol(255, 150, 230))), lineC = B.meanOf("shellT", rgbCol(160, 140, 210));
  const u32 crystal = shadeCol(rgbCol(196, 170, 255), 1.0f), crust = shadeCol(B.meanOf("shellT", rgbCol(150, 140, 160)), 0.85f);
  if (Part* P = B.part("core")) {   // the heart: a crystal pointed at both ends, an eye in its front
    Loft L = loft(B, 1, {{0, 0.12f, 0.12f}, {0.4f, 1, 1}, {0.62f, 0.92f, 0.92f}, {1, 0.12f, 0.12f}}, 1.6f, 0.f);
    P->loft(L);
    lump(*P, vec3(0, 0.2f, P->mn.z + 0.4f), vec3(1.5f, 1.5f, 0.6f), rgbCol(40, 20, 60), 8);   // (the iris)
    gem(*P, vec3(0, 0.2f, P->mn.z - 0.1f), vec3(0, 0, -1), 0.7f, 1.0f, glowCol(rgbCol(255, 255, 255)), 6);   // (the pupil's light)
  }
  auto shell = [&](Part& P, bool top) {
    std::vector<Key> k = {{0, 1, 1}, {0.35f, 0.95f, 0.95f}, {0.75f, 0.7f, 0.7f}, {1, 0.32f, 0.32f}};
    if (!top) { for (Key& q : k) q.t = 1 - q.t; std::reverse(k.begin(), k.end()); }
    Loft L = loft(B, 1, k, 4.2f, 1.f, 0.7f);
    L.dome[top ? 1 : 0] = 1.0f;
    P.loft(L);
    const float rim = top ? P.mn.y : P.mx.y, out = top ? 1.f : -1.f;
    for (int i = 0; i < 9; i++) {   // teeth of crystal round the rim, pointing in to the heart
      const float a = TAU * i / 9 + (top ? 0 : 0.35f), r = 5.6f - (i % 2) * 0.6f;
      const vec3 root(std::sin(a) * r, rim + out * 0.6f, std::cos(a) * r);
      gem(P, root, vec3(-std::sin(a) * 0.7f, -out, -std::cos(a) * 0.7f), 0.9f - (i % 2) * 0.2f, 3.0f + (i % 3) * 0.8f, i % 3 ? crystal : lineC, 6);
    }
    for (int i = 0; i < 6; i++) {   // the rough outside: knobs of stone
      const float a = TAU * i / 6 + 0.4f, y = rim + out * (2.6f + (i % 2) * 1.4f);
      lump(P, vec3(std::sin(a) * 5.6f, y, std::cos(a) * 5.6f), vec3(1.4f, 1.0f, 1.4f), i % 2 ? crust : shadeCol(crust, 1.1f), 6, 0.4f);
    }
    if (!top) for (int i = 0; i < 4; i++) {   // crystals hanging under it
      const float a = TAU * i / 4 + 0.7f, r = i ? 2.4f : 0.f;
      gem(P, vec3(std::sin(a) * r, P.mn.y + 1.0f, std::cos(a) * r), vec3(0, -1, 0), 1.0f - (i ? 0.25f : 0.f), 4.6f - (i ? 1.4f : 0.f), crystal, 6);
    }
    else for (int i = 0; i < 3; i++) {   // and a cluster on its crown
      const float a = TAU * i / 3 + 0.2f;
      gem(P, vec3(std::sin(a) * 1.4f, P.mx.y - 0.8f, std::cos(a) * 1.4f), vec3(std::sin(a) * 0.4f, 1, std::cos(a) * 0.4f), 0.9f, 3.6f - i * 0.6f, crystal, 6);
    }
  };
  if (Part* P = B.part("shellT")) shell(*P, true);
  if (Part* P = B.part("shellB")) shell(*P, false);
  B.each([](const RigPart& p) { return p.name.rfind("shard", 0) == 0; }, [&](Part& P) {
    P.loft(loft(B, 1, {{0, 0.1f, 0.1f}, {0.3f, 1, 1}, {0.7f, 0.9f, 0.9f}, {1, 0.08f, 0.08f}}, 0.9f, 0.f));
    gem(P, vec3(0.6f, -0.5f, 0.4f), vec3(0.5f, 0.8f, 0.2f), 0.5f, 2.6f, glow, 5);
  });
}

// ------------------------------------------------------------------ 7: the Pale Colossus, a gaunt giant of pale stone and bone:
// long legs on taloned feet, a bare spine for a waist, a great ribcage with its heart glowing between the ribs (the ribs
// swing open while it stands open), a crested skull with hollow glowing eyes, long arms to three-taloned hands, spires of
// radiant glass growing from its shoulders and back
void shapePaleColossus(Build& B) {
  const u32 glow = glowCol(B.meanOf("core", rgbCol(232, 255, 90)));
  const u32 bone = B.meanOf("ribR", rgbCol(226, 222, 200)), boneD = shadeCol(bone, 0.82f), dark = shadeCol(B.meanOf("body", rgbCol(80, 82, 66)), 0.8f);
  const u32 glass = rgbCol(236, 244, 200), glassG = glowCol(rgbCol(214, 255, 120));
  B.each([](const RigPart& p) { return p.role == "legR" || p.role == "legL"; }, [&](Part& P) {
    P.loft(loft(B, 1, {{0, 0.72f, 0.78f}, {0.45f, 1, 1}, {1, 1.08f, 1.05f}}, 1.0f, 1.f, 0.3f));
    lump(P, vec3(0, P.mn.y + 0.2f, -1.2f), vec3(1.2f, 1.0f, 0.9f), bone, 6);   // (the knee's cap)
  });
  B.each([](const RigPart& p) { return p.role == "shinR" || p.role == "shinL"; }, [&](Part& P) {
    P.loft(loftIn(B, 1, vec3(-1.4f, -5.6f, -1.5f), vec3(1.4f, P.mx.y, 1.5f), {{0, 0.66f, 0.7f}, {0.6f, 0.92f, 0.92f}, {1, 1, 1}}, 0.9f, 1.f, 0.25f));
    P.loft(loftIn(B, 2, vec3(P.mn.x, P.mn.y, -2.2f), vec3(P.mx.x, -5.2f, P.mx.z), {{0, 0.7f, 1, 0, 0, 0.8f}, {0.5f, 1, 1}, {1, 0.8f, 1}}, 0.8f, 0.7f));
    for (int k = -1; k <= 1; k++) spike(P, vec3(k * 1.0f, P.mn.y + 0.6f, -1.8f), vec3(k * 1.5f, P.mn.y + 0.15f, P.mn.z - 0.6f), 0.45f, bone, 5);
    spike(P, vec3(0, P.mn.y + 0.8f, P.mx.z - 0.4f), vec3(0, P.mn.y + 0.2f, P.mx.z + 1.2f), 0.35f, boneD, 4);
  });
  if (Part* P = B.part("body")) {   // a pelvis of bone and a bare spine up to the ribcage
    P->loft(loftIn(B, 2, vec3(-3.0f, -1.6f, -2.0f), vec3(3.0f, 1.6f, 2.2f), {{0, 0.8f, 0.8f}, {0.5f, 1, 1}, {1, 0.85f, 0.85f}}, 1.2f, 1.f, 0.3f));
    for (int i = 0; i < 4; i++) lump(*P, vec3(0, 2.2f + i * 1.15f, 0.9f), vec3(1.4f - i * 0.08f, 0.55f, 1.2f), i % 2 ? bone : boneD, 6);
    P->tube({{vec3(0, 1.0f, 0.2f), vec3(1, 0, 0), 0.9f, 0.9f, dark}, {vec3(0, 6.6f, 0.2f), vec3(1, 0, 0), 1.0f, 1.0f, dark}}, 6, true, true);
  }
  if (Part* P = B.part("chest")) {   // the ribcage's back and flanks (its front is the ribs, open over its heart)
    P->loft(loftIn(B, 1, vec3(P->mn.x, P->mn.y, -1.4f), vec3(P->mx.x, P->mx.y, P->mx.z), {{0, 0.55f, 0.65f}, {0.35f, 0.95f, 0.95f}, {0.75f, 1, 1}, {1, 0.76f, 0.72f}}, 2.6f, 1.f, 0.4f));
    // spires of glass from the shoulders and the back
    for (float s : {-1.f, 1.f}) for (int i = 0; i < 3; i++)
      gem(*P, vec3(s * (3.4f + i * 0.9f), P->mx.y - 1.0f - i * 1.4f, 1.6f + i * 0.4f), vec3(s * (0.35f + 0.15f * i), 1, 0.5f), 0.9f - i * 0.15f, 5.0f - i * 1.0f, i == 1 ? glassG : glass, 6);
    gem(*P, vec3(0, P->mx.y - 1.6f, 3.0f), vec3(0, 0.8f, 1), 1.1f, 5.4f, glassG, 6);
    // the ribs' roots along its sides, and the breastbone
    for (int i = 0; i < 4; i++) for (float s : {-1.f, 1.f}) lump(*P, vec3(s * 5.6f, 1.6f + i * 1.9f, -1.0f), vec3(0.6f, 0.5f, 0.7f), bone, 5);
  }
  if (Part* P = B.part("core")) {
    Loft L = loft(B, 1, {{0, 0.6f, 0.6f}, {0.5f, 1, 1}, {1, 0.6f, 0.6f}}, 1.6f, 1.f, 0.5f);
    L.dome[0] = L.dome[1] = 0.6f;
    P->loft(L);
    for (int i = 0; i < 5; i++) { const float a = TAU * i / 5; gem(*P, vec3(std::sin(a) * 1.8f, std::cos(a) * 1.8f, -1.0f), vec3(std::sin(a), std::cos(a), -0.6f), 0.5f, 1.8f, glow, 5); }
  }
  B.each([](const RigPart& p) { return p.name == "ribR" || p.name == "ribL"; }, [&](Part& P) {   // four ribs curving from the flank to the breastbone
    const float s = P.side();
    for (int i = 0; i < 4; i++) {
      const float y = -3.4f + i * 2.4f, r = 0.5f - i * 0.04f;
      P.tube({{vec3(0, y, -0.2f), vec3(0, 1, 0), r, r, bone}, {vec3(-s * 1.6f, y + 0.2f, -1.1f), vec3(0, 1, 0), r, r, bone}, {vec3(-s * 3.6f, y + 0.5f, -1.3f), vec3(0, 1, 0), r * 0.9f, r * 0.9f, boneD}, {vec3(-s * 5.3f, y + 0.8f, -0.9f), vec3(0, 1, 0), r * 0.7f, r * 0.7f, boneD}}, 5, true, true);
    }
    P.tube({{vec3(-s * 5.3f, -4.0f, -0.9f), vec3(0, 0, 1), 0.45f, 0.45f, bone}, {vec3(-s * 5.3f, 4.6f, -0.9f), vec3(0, 0, 1), 0.45f, 0.45f, bone}}, 5, true, true);   // (the breastbone's half)
  });
  if (Part* P = B.part("head")) {   // a crested skull, hollow glowing eyes
    P->loft(loft(B, 2, {{0, 0.55f, 0.6f, 0, -0.6f}, {0.35f, 0.9f, 0.9f}, {0.8f, 1, 1}, {1, 0.8f, 0.85f}}, 1.6f, 0.9f, 0.3f));
    const float zf = P->mn.z + 1.6f;
    for (float s : {-1.f, 1.f}) {
      lump(*P, vec3(s * 1.15f, 2.2f, zf - 0.7f), vec3(0.95f, 0.85f, 0.55f), shadeCol(dark, 0.4f), 6);
      gem(*P, vec3(s * 1.15f, 2.2f, zf - 1.05f), vec3(0, 0, -1), 0.5f, 0.6f, glow, 6);
    }
    slab(*P, {{-0.5f, 0.9f, zf - 1.15f}, {0.5f, 0.9f, zf - 1.15f}, {0, 1.8f, zf - 1.1f}}, vec3(0, 0, -1), 0.3f, shadeCol(dark, 0.4f));   // (the nose's hollow)
    for (int i = 0; i < 3; i++) slab(*P, {{0, P->mx.y - 0.4f, -2.6f + i * 1.6f}, {0, P->mx.y + 2.4f - i * 0.5f, -0.6f + i * 1.8f}, {0, P->mx.y + 1.0f - i * 0.3f, 1.6f + i * 1.4f}, {0, P->mx.y - 0.3f, 0.6f + i * 1.6f}}, vec3(1, 0, 0), 0.6f, i % 2 ? boneD : bone);
  }
  if (Part* P = B.part("jaw")) {
    P->loft(loft(B, 2, {{0, 0.6f, 0.7f, 0, 0.2f}, {0.5f, 1, 1}, {1, 0.92f, 0.92f}}, 0.7f, 0.8f));
    for (int i = -2; i <= 2; i++) spike(*P, vec3(i * 0.7f, P->mx.y - 0.1f, P->mn.z + 0.6f + std::abs(i) * 0.5f), vec3(i * 0.7f, P->mx.y + 0.8f, P->mn.z + 0.5f + std::abs(i) * 0.5f), 0.22f, bone, 4);
  }
  B.each([](const RigPart& p) { return p.role == "armR" || p.role == "armL"; }, [&](Part& P) {
    P.loft(loft(B, 1, {{0, 0.7f, 0.7f}, {0.6f, 0.9f, 0.9f}, {1, 1, 1}}, 0.9f, 1.f, 0.3f));
    lump(P, vec3(0, P.mn.y + 0.2f, 0.4f), vec3(1.2f, 1.0f, 1.1f), bone, 6);   // (the elbow)
  });
  B.each([](const RigPart& p) { return p.role == "foreR" || p.role == "foreL"; }, [&](Part& P) {   // a long forearm, a hand of three talons
    P.loft(loftIn(B, 1, vec3(-1.4f, -7.0f, -1.5f), vec3(1.4f, P.mx.y, 1.5f), {{0, 0.7f, 0.7f}, {0.6f, 0.95f, 0.95f}, {1, 0.85f, 0.85f}}, 0.9f, 1.f, 0.25f));
    P.loft(loftIn(B, 1, vec3(P.mn.x, -8.4f, P.mn.z), vec3(P.mx.x, -6.6f, P.mx.z), {{0, 0.8f, 0.85f}, {1, 0.9f, 0.9f}}, 0.7f, 0.8f));
    const float s = P.side();
    for (int k = -1; k <= 1; k++)
      P.tube({{vec3(k * 0.8f, -8.2f, -0.4f), vec3(1, 0, 0), 0.36f, 0.36f, bone}, {vec3(k * 1.0f, -9.6f, -1.0f), vec3(1, 0, 0), 0.3f, 0.3f, bone}, {vec3(k * 1.0f, -10.4f, -0.4f), vec3(1, 0, 0), 0.05f, 0.05f, boneD}}, 4, true, true);
    P.tube({{vec3(s * -1.2f, -7.8f, -0.8f), vec3(1, 0, 0), 0.3f, 0.3f, bone}, {vec3(s * -1.9f, -8.8f, -1.6f), vec3(1, 0, 0), 0.05f, 0.05f, boneD}}, 4, true, true);
  });
  B.each([](const RigPart& p) { return p.name == "padR" || p.name == "padL"; }, [&](Part& P) {
    Loft L = loft(B, 1, {{0, 0.7f, 0.7f}, {0.4f, 1, 1}, {1, 0.55f, 0.55f, 0.3f * P.side()}}, 1.6f, 1.f, 0.4f);
    L.dome[1] = 0.6f;
    P.loft(L);
    gem(P, vec3(P.side() * 1.0f, P.mx.y - 0.4f, 0.3f), vec3(P.side() * 0.5f, 1, 0.2f), 0.7f, 3.6f, glass, 6);
  });
}

// ------------------------------------------------------------------ 8: the Lantern Stalker, a long-limbed hunter of the dark
// woods: lean and black, a long neck and an eyeless head of needle teeth, quills down its back, a long whip of a tail, and
// a lure on a jointed stalk arching from its back over its head
void shapeLanternStalker(Build& B) {
  const u32 lure = glowCol(B.meanOf("lure", rgbCol(140, 255, 200)));
  const u32 horn = B.meanOf("lureA", rgbCol(40, 36, 52)), tooth = rgbCol(224, 220, 236), hide = B.meanOf("body", rgbCol(40, 30, 60));
  if (Part* P = B.part("body")) {   // deep chest, a waist drawn in, haunches
    P->loft(loft(B, 2, {{0, 0.85f, 0.95f, 0, -0.2f}, {0.25f, 1, 1, 0, -0.3f, 1, 1.05f}, {0.6f, 0.7f, 0.68f, 0, 0.4f}, {0.85f, 0.92f, 0.86f, 0, 0.2f}, {1, 0.7f, 0.66f}}, 2.0f, 1.f, 0.3f));
    for (int i = 0; i < 8; i++) {   // quills down the spine, longest over the shoulders
      const float z = -6.8f + i * 1.9f, k = 1 - std::fabs(i - 1.5f) / 7.f, y = P->mx.y - 0.4f - (i > 3 ? 0.8f : 0);
      spike(*P, vec3(0, y, z), vec3(0, y + 2.6f * k + 0.4f, z + 2.2f), 0.45f * k + 0.15f, horn, 4);
      if (i % 2 == 0) for (float s : {-1.f, 1.f}) spike(*P, vec3(s * 1.4f, y - 0.6f, z + 0.4f), vec3(s * 2.8f, y + 1.0f * k, z + 2.0f), 0.3f, horn, 4);
    }
  }
  if (Part* P = B.part("neck")) {
    Loft L = loft(B, 2, {{0, 0.72f, 0.76f}, {0.6f, 0.9f, 0.9f}, {1, 1, 1}}, 1.1f, 1.f, 0.2f);
    P->loft(L);
    for (int i = 0; i < 3; i++) spike(*P, vec3(0, P->mx.y - 0.3f, -4.2f + i * 1.6f), vec3(0, P->mx.y + 1.1f, -3.0f + i * 1.6f), 0.25f, horn, 4);
  }
  if (Part* P = B.part("head")) {   // a long eyeless head, the brow swept back into fins, small pits of light where eyes would be
    P->loft(loft(B, 2, {{0, 0.5f, 0.45f, 0, -0.3f}, {0.4f, 0.85f, 0.8f}, {1, 1, 1}}, 1.2f, 0.9f, 0.3f));
    for (float s : {-1.f, 1.f}) {
      flap(*P, vec3(s * 1.6f, 1.2f, -1.0f), vec3(s * 2.6f, 1.9f, 0.8f), vec3(s * 3.0f, 2.4f, 3.0f), vec3(0, 1, 0.2f), 0.7f, 0.55f, 0.25f, horn);
      gem(*P, vec3(s * 1.2f, 0.7f, -3.6f), vec3(s * 0.4f, 0.1f, -1), 0.26f, 0.5f, lure, 5);
      gem(*P, vec3(s * 1.45f, 0.5f, -2.8f), vec3(s * 0.5f, 0.1f, -1), 0.2f, 0.4f, lure, 5);
    }
    for (int i = 0; i < 6; i++) { const float z = P->mn.z + 0.8f + i * 0.9f, x = (i % 2 ? 1 : -1) * (0.9f + i * 0.08f); spike(*P, vec3(x, P->mn.y + 0.3f, z), vec3(x * 1.05f, P->mn.y - 1.0f, z + 0.1f), 0.2f, tooth, 4); }
  }
  if (Part* P = B.part("jaw")) {
    P->loft(loft(B, 2, {{0, 0.45f, 0.6f, 0, 0.15f}, {0.5f, 0.9f, 1}, {1, 1, 1}}, 0.6f, 0.9f));
    for (int i = 0; i < 6; i++) { const float z = P->mn.z + 0.6f + i * 0.85f, x = (i % 2 ? -1 : 1) * (0.75f + i * 0.08f); spike(*P, vec3(x, P->mx.y - 0.2f, z), vec3(x * 1.05f, P->mx.y + 1.0f, z - 0.1f), 0.2f, tooth, 4); }
  }
  B.each([](const RigPart& p) { return p.name == "lureA" || p.name == "lureB"; }, [&](Part& P) {   // the stalk: ringed, a spur at each joint
    P.loft(loft(B, 1, {{0, 1, 1}, {0.5f, 0.85f, 0.85f}, {1, 0.75f, 0.75f}}, 0.25f, 1.f));
    for (int i = 1; i < 4; i++) band(P, vec3(0, P.mx.y * i / 4.f, 0), vec3(0, 1, 0), P.mx.x * 1.2f, 0.4f, shadeCol(horn, 1.2f), 6);
    spike(P, vec3(0, P.mx.y - 0.4f, 0.2f), vec3(0, P.mx.y + 0.4f, 1.4f), 0.22f, horn, 4);
  });
  if (Part* P = B.part("lure")) {   // the light: a bulb in a cup of fins
    Loft L = loft(B, 1, {{0, 0.6f, 0.6f}, {0.5f, 1, 1}, {1, 0.55f, 0.55f}}, 0.9f, 1.f, 0.3f);
    L.dome[0] = L.dome[1] = 0.5f;
    P->loft(L);
    for (int i = 0; i < 4; i++) { const float a = TAU * i / 4 + 0.4f; flap(*P, vec3(std::sin(a) * 0.6f, 0.8f, std::cos(a) * 0.6f), vec3(std::sin(a) * 1.4f, 1.6f, std::cos(a) * 1.4f), vec3(std::sin(a) * 1.5f, 2.4f, std::cos(a) * 1.5f), vec3(std::cos(a), 0, -std::sin(a)), 0.5f, 0.4f, 0.15f, horn); }
  }
  // the legs: long and thin, a hock high on the hind ones, three claws a foot
  B.each([](const RigPart& p) { return p.role == "qleg"; }, [&](Part& P) {   // (bowed: the knee forward on a foreleg, the hock back on a hind one)
    const float b = P.rig().front ? -0.5f : 0.6f;
    P.loft(loft(B, 1, {{0, 0.62f, 0.62f, 0, b * 0.6f}, {0.5f, 0.86f, 0.92f, 0, -b * 0.4f}, {1, 1.05f, 1.15f}}, 0.8f, 1.f, 0.25f));
  });
  B.each([](const RigPart& p) { return p.role == "qshin"; }, [&](Part& P) {
    P.loft(loftIn(B, 1, vec3(-0.8f, -4.4f, -0.9f), vec3(0.8f, P.mx.y, 0.9f), {{0, 0.7f, 0.7f}, {0.6f, 0.9f, 0.9f}, {1, 1.05f, 1.05f}}, 0.5f, 1.f));
    P.loft(loftIn(B, 2, vec3(P.mn.x, P.mn.y, P.mn.z), vec3(P.mx.x, -4.2f, P.mx.z - 0.4f), {{0, 0.7f, 1, 0, 0, 0.8f}, {0.5f, 1, 1}, {1, 0.85f, 1}}, 0.4f, 0.8f));
    for (int k = -1; k <= 1; k++) spike(P, vec3(k * 0.55f, P.mn.y + 0.4f, P.mn.z + 0.4f), vec3(k * 0.7f, P.mn.y + 0.12f, P.mn.z - 0.9f), 0.22f, tooth, 4);
  });
  if (Part* P = B.part("tail")) {   // a whip, two barbs at its end
    P->loft(loft(B, 1, {{0, 0.25f, 0.25f}, {0.5f, 0.6f, 0.6f}, {1, 1, 1}}, 0.5f, 1.f));
    for (float s : {-1.f, 1.f}) spike(*P, vec3(0, P->mn.y + 1.4f, 0), vec3(s * 1.2f, P->mn.y - 0.2f, 0.4f), 0.25f, horn, 4);
  }
}

// ------------------------------------------------------------------ 9: the Starheart Engine, the custodians' greatest machine:
// piston legs, an armoured trunk with its reactor of starheart behind two shutters, a sensor head with a burning visor, a
// beam cannon for a right arm and a grinding disc on the left, a reactor pack on its back crowned with shards
void shapeStarheartEngine(Build& B) {
  const u32 glow = glowCol(B.meanOf("core", rgbCol(157, 252, 255)));
  const u32 hull = B.meanOf("chest", rgbCol(170, 180, 190)), plate = B.meanOf("shutR", rgbCol(70, 80, 110)), brass = B.meanOf("saw", rgbCol(110, 150, 150));
  const u32 dark = shadeCol(plate, 0.6f), shard = glowCol(rgbCol(180, 250, 255));
  B.each([](const RigPart& p) { return p.role == "legR" || p.role == "legL"; }, [&](Part& P) {   // a thigh of plate, a piston down its front
    P.loft(loft(B, 1, {{0, 0.8f, 0.8f}, {0.5f, 1, 1}, {1, 1.05f, 1.05f}}, 1.0f, 0.4f, 0.6f));
    P.tube({{vec3(0, -1.0f, P.mn.z - 0.3f), vec3(1, 0, 0), 0.55f, 0.55f, brass}, {vec3(0, -6.2f, P.mn.z - 0.3f), vec3(1, 0, 0), 0.55f, 0.55f, brass}}, 6, true, true);
    band(P, vec3(0, P.mn.y + 0.2f, 0), vec3(1, 0, 0), 1.8f, 1.6f, dark, 8);   // (the knee's axle)
    band(P, vec3(0, P.mn.y + 0.2f, 0), vec3(1, 0, 0), 1.0f, 2.6f, glow, 6);
  });
  B.each([](const RigPart& p) { return p.role == "shinR" || p.role == "shinL"; }, [&](Part& P) {
    P.loft(loftIn(B, 1, vec3(P.mn.x + 0.3f, -5.4f, -2.4f), vec3(P.mx.x - 0.3f, P.mx.y, 2.6f), {{0, 0.85f, 0.85f}, {0.6f, 1.05f, 1.05f}, {1, 0.9f, 0.9f}}, 1.2f, 0.35f, 0.6f));
    P.loft(loftIn(B, 2, vec3(P.mn.x, P.mn.y, P.mn.z), vec3(P.mx.x, -5.0f, P.mx.z), {{0, 0.75f, 1, 0, 0, 0.7f}, {0.35f, 1, 1}, {1, 0.92f, 1}}, 0.9f, 0.4f));
    band(P, vec3(0, -5.2f, 0), vec3(0, 1, 0), 2.0f, 0.5f, glow, 8);
  });
  if (Part* P = B.part("body")) {
    P->loft(loft(B, 1, {{0, 0.86f, 0.9f}, {0.5f, 1, 1}, {1, 0.8f, 0.8f}}, 1.4f, 0.4f, 0.6f));
    band(*P, vec3(0, P->mx.y - 0.6f, 0), vec3(0, 1, 0), 3.3f, 0.6f, glow, 10);
  }
  if (Part* P = B.part("chest")) {   // the armoured trunk: faceted plate, vents, the reactor's housing
    P->loft(loft(B, 1, {{0, 0.58f, 0.7f}, {0.3f, 0.9f, 0.95f}, {0.72f, 1.0f, 1.0f, 0, -0.2f}, {1, 0.82f, 0.78f}}, 3.0f, 0.3f, 0.9f));
    for (float s : {-1.f, 1.f}) {
      for (int i = 0; i < 3; i++) slab(*P, {{s * 4.4f, 1.6f + i * 1.1f, P->mn.z + 0.9f}, {s * 6.2f, 1.6f + i * 1.1f, P->mn.z + 1.4f}, {s * 6.2f, 2.1f + i * 1.1f, P->mn.z + 1.3f}, {s * 4.4f, 2.1f + i * 1.1f, P->mn.z + 0.8f}}, vec3(0, 0, -1), 0.4f, dark);
      lump(*P, vec3(s * 3.2f, 9.6f, P->mn.z + 1.2f), vec3(0.5f), brass, 6);
    }
    band(*P, vec3(0, 5.4f, P->mn.z + 0.7f), vec3(0, 0, 1), 3.4f, 0.8f, dark, 10);   // (the reactor's rim)
  }
  if (Part* P = B.part("core")) {   // the star in its heart
    P->loft(loft(B, 2, {{0, 0.7f, 0.7f}, {0.5f, 1, 1}, {1, 0.9f, 0.9f}}, 1.6f, 1.f));
    for (int i = 0; i < 6; i++) { const float a = TAU * i / 6; gem(*P, vec3(std::sin(a) * 1.5f, std::cos(a) * 1.5f, P->mn.z + 0.2f), vec3(std::sin(a) * 0.6f, std::cos(a) * 0.6f, -1), 0.45f, 1.6f, glow, 5); }
    gem(*P, vec3(0, 0, P->mn.z), vec3(0, 0, -1), 1.0f, 2.2f, glowCol(rgbCol(255, 255, 255)), 6);
  }
  B.each([](const RigPart& p) { return p.name == "shutR" || p.name == "shutL"; }, [&](Part& P) {
    P.loft(loft(B, 1, {{0, 0.82f, 0.9f}, {0.25f, 1, 1}, {0.75f, 1, 1}, {1, 0.82f, 0.9f}}, 0.6f, 0.3f, 0.6f));
    const float s = P.side();
    for (int i = 0; i < 3; i++) lump(P, vec3(-s * 0.6f, -2.4f + i * 2.4f, P.mn.z - 0.1f), vec3(0.4f), brass, 5);
  });
  if (Part* P = B.part("head")) {   // a sensor dome, its visor burning across its face, an antenna
    P->loft(loft(B, 2, {{0, 0.8f, 0.7f, 0, -0.2f}, {0.4f, 1, 1}, {1, 0.9f, 0.9f}}, 1.6f, 0.6f, 0.3f));
    // (laid on the front: the dome's face is its box's front, drawn in a little at its edges)
    slab(*P, {{-1.9f, 1.2f, P->mn.z - 0.1f}, {1.9f, 1.2f, P->mn.z - 0.1f}, {1.7f, 2.2f, P->mn.z - 0.15f}, {-1.7f, 2.2f, P->mn.z - 0.15f}}, vec3(0, 0, -1), 0.35f, glow);
    slab(*P, {{-2.2f, 2.4f, P->mn.z - 0.2f}, {2.2f, 2.4f, P->mn.z - 0.2f}, {2.0f, 3.1f, P->mn.z + 0.3f}, {-2.0f, 3.1f, P->mn.z + 0.3f}}, vec3(0, 0.6f, -1), 0.5f, dark);
    P->tube({{vec3(1.4f, P->mx.y - 0.2f, 0.8f), vec3(1, 0, 0), 0.22f, 0.22f, dark}, {vec3(1.6f, P->mx.y + 3.0f, 1.4f), vec3(1, 0, 0), 0.12f, 0.12f, dark}}, 5, true, true);
    gem(*P, vec3(1.6f, P->mx.y + 3.2f, 1.4f), vec3(0, 1, 0), 0.35f, 0.9f, shard, 5);
  }
  if (Part* P = B.part("pack")) {   // the reactor pack: three shards of starheart standing out of it, pipes to the trunk
    P->loft(loft(B, 1, {{0, 0.8f, 0.85f}, {0.5f, 1, 1}, {1, 0.85f, 0.8f}}, 1.6f, 0.4f, 0.7f));
    for (int i = -1; i <= 1; i++) gem(*P, vec3(i * 2.8f, P->mx.y - 0.6f, 1.6f), vec3(i * 0.35f, 1, 0.3f), 1.0f - std::abs(i) * 0.2f, 6.0f - std::abs(i) * 1.6f, shard, 6);
    for (float s : {-1.f, 1.f}) P->tube({{vec3(s * 3.6f, -3.0f, 1.0f), vec3(1, 0, 0), 0.5f, 0.5f, brass}, {vec3(s * 4.8f, -4.2f, 0.4f), vec3(1, 0, 0), 0.5f, 0.5f, brass}, {vec3(s * 5.2f, -5.6f, -0.4f), vec3(1, 0, 0), 0.5f, 0.5f, brass}}, 6, true, true);
  }
  B.each([](const RigPart& p) { return p.role == "armR" || p.role == "armL"; }, [&](Part& P) {
    P.loft(loft(B, 1, {{0, 0.86f, 0.86f}, {0.6f, 1, 1}, {1, 0.92f, 0.92f}}, 1.0f, 0.4f, 0.6f));
    band(P, vec3(0, P.mn.y + 0.3f, 0), vec3(1, 0, 0), 1.6f, 1.2f, dark, 8);
  });
  if (Part* P = B.part("foreR")) {   // the beam cannon: a housing, a barrel, a burning lens at its mouth
    P->loft(loftIn(B, 1, vec3(P->mn.x, -6.0f, P->mn.z), vec3(P->mx.x, P->mx.y, P->mx.z), {{0, 1, 1}, {0.6f, 0.96f, 0.96f}, {1, 0.85f, 0.85f}}, 1.4f, 0.35f, 0.6f));
    P->tube({{vec3(0, -5.6f, 0), vec3(1, 0, 0), 1.9f, 1.9f, dark}, {vec3(0, -9.6f, 0), vec3(1, 0, 0), 1.6f, 1.6f, dark}, {vec3(0, -10.4f, 0), vec3(1, 0, 0), 2.1f, 2.1f, brass}, {vec3(0, -11.2f, 0), vec3(1, 0, 0), 2.1f, 2.1f, brass}}, 8, true, true);
    for (int i = 0; i < 3; i++) band(*P, vec3(0, -6.6f - i * 1.1f, 0), vec3(0, 1, 0), 1.85f, 0.35f, glow, 8);
    gem(*P, vec3(0, -11.0f, 0), vec3(0, -1, 0), 1.3f, 1.4f, glowCol(rgbCol(255, 255, 255)), 8);
  }
  if (Part* P = B.part("foreL")) {
    P->loft(loft(B, 1, {{0, 0.86f, 0.86f}, {0.6f, 1, 1}, {1, 0.9f, 0.9f}}, 1.2f, 0.35f, 0.6f));
    band(*P, vec3(0, P->mn.y + 0.2f, 0), vec3(1, 0, 0), 1.2f, 2.6f, dark, 8);   // (the disc's axle)
  }
  if (Part* P = B.part("saw")) {   // the grinding disc and its teeth
    P->tube({{vec3(-1.0f, 0, 0), vec3(0, 1, 0), 1.3f, 1.3f, brass}, {vec3(-0.45f, 0, 0), vec3(0, 1, 0), 4.4f, 4.4f, brass}, {vec3(0.45f, 0, 0), vec3(0, 1, 0), 4.4f, 4.4f, shadeCol(brass, 0.9f)},
             {vec3(1.0f, 0, 0), vec3(0, 1, 0), 1.3f, 1.3f, shadeCol(brass, 0.9f)}}, 12, true, true);   // (dished both sides to a hub)
    band(*P, vec3(0, 0, 0), vec3(1, 0, 0), 1.4f, 2.2f, dark, 8);
    for (int i = 0; i < 12; i++) { const float a = TAU * (i + 0.5f) / 12; spike(*P, vec3(0, std::sin(a) * 4.0f, std::cos(a) * 4.0f), vec3(0, std::sin(a + 0.25f) * 5.6f, std::cos(a + 0.25f) * 5.6f), 0.6f, shadeCol(hull, 0.9f), 4); }
  }
  B.each([](const RigPart& p) { return p.name == "padR" || p.name == "padL"; }, [&](Part& P) {
    P.loft(loft(B, 1, {{0, 0.8f, 0.8f}, {0.4f, 1, 1}, {1, 0.62f, 0.62f, 0.4f * P.side()}}, 1.8f, 0.3f, 0.3f));
    for (int i = 0; i < 3; i++) lump(P, vec3(P.side() * 2.4f, 0.2f, -1.6f + i * 1.6f), vec3(0.4f), brass, 5);
  });
}

// ------------------------------------------------------------------ 10: the Rift-Crowned, him at the Centre: robed and caped in
// the rift's violet, pauldrons of its crystal, gauntleted hands, a face of his own with eyes burning white, and his crown
void shapeRiftCrowned(Build& B) {
  const u32 rift = glowCol(rgbCol(214, 150, 255)), white = glowCol(rgbCol(255, 255, 255));
  const u32 robe = B.meanOf("body", rgbCol(60, 34, 90)), trim = B.meanOf("foreR", rgbCol(90, 50, 130)), gold = B.meanOf("crown", rgbCol(176, 132, 220));
  const u32 hair = B.meanOf("head", rgbCol(60, 40, 30)), skin = rgbCol(176, 128, 102);
  B.each([](const RigPart& p) { return p.role == "legR" || p.role == "legL"; }, [&](Part& P) { P.loft(loft(B, 1, {{0, 0.78f, 0.8f}, {0.6f, 1, 1}, {1, 1.04f, 1.02f}}, 0.8f, 1.f, 0.4f)); });
  B.each([](const RigPart& p) { return p.role == "shinR" || p.role == "shinL"; }, [&](Part& P) {   // a pointed boot
    P.loft(loftIn(B, 1, vec3(-1.5f, -4.4f, -1.6f), vec3(1.5f, P.mx.y, 1.6f), {{0, 0.86f, 0.86f}, {1, 1, 1}}, 0.7f, 1.f));
    P.loft(loftIn(B, 2, vec3(P.mn.x, P.mn.y, P.mn.z), vec3(P.mx.x, -4.0f, P.mx.z), {{0, 0.4f, 1, 0, 0, 0.6f}, {0.4f, 1, 1}, {1, 0.92f, 1}}, 0.5f, 0.8f));
  });
  if (Part* P = B.part("body")) {   // a robed chest, a belt with a clasp of the rift
    P->loft(loft(B, 1, {{0, 0.8f, 0.86f}, {0.55f, 1, 1, 0, -0.2f}, {0.85f, 1.02f, 0.98f}, {1, 0.88f, 0.82f}}, 1.2f, 0.8f, 0.5f));
    band(*P, vec3(0, 1.2f, 0), vec3(0, 1, 0), 3.6f, 0.9f, trim, 10);
    gem(*P, vec3(0, 1.2f, P->mn.z - 0.3f), vec3(0, 0, -1), 0.7f, 1.0f, rift, 6);
    seam(*P, {vec3(0, 2.4f, P->mn.z + 0.05f), vec3(0, 6.0f, P->mn.z - 0.05f), vec3(0, 9.8f, P->mn.z + 0.05f)}, vec3(0, 0, -1), 0.5f, rift, 0.2f);
  }
  B.each([](const RigPart& p) { return p.name == "skirtR" || p.name == "skirtL"; }, [&](Part& P) {   // the robe's skirts, ragged at the hem
    P.loft(loft(B, 1, {{0, 1.12f, 1.1f, 0, 0.3f}, {0.35f, 1.0f, 1.0f, 0, -0.2f}, {0.7f, 0.94f, 0.94f, 0, 0.2f}, {1, 0.84f, 0.86f}}, 0.9f, 0.8f, 0.5f));
    for (int i = 0; i < 4; i++) { const float x = -1.8f + i * 1.2f; spike(P, vec3(x, P.mn.y + 0.6f, P.mn.z * 0.8f + (i % 2) * 1.0f), vec3(x * 1.1f, P.mn.y - 1.0f - (i % 2) * 0.6f, P.mn.z * 0.9f + (i % 2) * 1.2f), 0.6f, robe, 4); }
  });
  if (Part* P = B.part("cape")) {   // the cape, widening to a torn hem
    P->loft(loft(B, 1, {{0, 1.1f, 1, 0, 0.5f}, {0.25f, 1.05f, 1, 0, -0.2f}, {0.5f, 1.0f, 1, 0, 0.6f}, {0.75f, 0.92f, 1, 0, 0.0f}, {1, 0.8f, 1, 0, 0.4f}}, 0.3f, 0.6f, 0.4f));
    for (int i = 0; i < 6; i++) { const float x = -4.2f + i * 1.7f; spike(*P, vec3(x, P->mn.y + 0.8f, 0.3f), vec3(x * 1.05f, P->mn.y - 1.2f - (i % 2) * 1.0f, 0.6f), 0.7f, robe, 4); }
  }
  if (Part* P = B.part("head")) {   // his face: a heavy brow over eyes burning white in dark sockets, high cheekbones, a hard jaw; dark hair swept back
    P->loft(loft(B, 1, {{0, 0.56f, 0.66f, 0, -0.35f}, {0.28f, 0.9f, 0.94f, 0, -0.1f}, {0.7f, 1, 1}, {1, 0.86f, 0.9f}}, 1.5f, 0.9f, 0.2f));
    const float zf = P->mn.z + 0.3f;
    slab(*P, {{-2.5f, 4.1f, zf + 0.4f}, {0, 4.3f, zf - 0.3f}, {2.5f, 4.1f, zf + 0.4f}, {2.3f, 3.5f, zf}, {0, 3.6f, zf - 0.5f}, {-2.3f, 3.5f, zf}}, vec3(0, 0.3f, -1), 0.7f, shadeCol(skin, 0.8f));   // (the brow)
    for (float s : {-1.f, 1.f}) {
      lump(*P, vec3(s * 1.1f, 3.0f, zf + 0.15f), vec3(0.85f, 0.55f, 0.45f), rgbCol(26, 14, 34), 6);   // (a sunken socket)
      slab(*P, {{s * 0.45f, 3.05f, zf - 0.32f}, {s * 1.1f, 3.3f, zf - 0.3f}, {s * 1.75f, 3.15f, zf - 0.22f}, {s * 1.2f, 2.85f, zf - 0.3f}}, vec3(0, 0, -1), 0.2f, white);   // (an eye burning white, narrowed)
      lump(*P, vec3(s * 1.9f, 2.1f, zf + 0.5f), vec3(0.7f, 0.45f, 0.6f), shadeCol(skin, 1.05f), 5);   // (a cheekbone)
    }
    P->tube({{vec3(0, 3.2f, zf - 0.1f), vec3(1, 0, 0), 0.45f, 0.3f, shadeCol(skin, 0.92f)}, {vec3(0, 2.0f, zf - 0.7f), vec3(1, 0, 0), 0.55f, 0.38f, shadeCol(skin, 0.92f)}}, 4, true, true);   // (the nose)
    slab(*P, {{-1.0f, 1.15f, zf + 0.05f}, {1.0f, 1.15f, zf + 0.05f}, {0.8f, 0.85f, zf + 0.2f}, {-0.8f, 0.85f, zf + 0.2f}}, vec3(0, 0, -1), 0.2f, shadeCol(skin, 0.5f));   // (a hard mouth)
    // the hair: close over the crown and down the back of the head to the nape
    lump(*P, vec3(0, P->mx.y - 0.9f, 0.6f), vec3(3.05f, 1.1f, 3.05f), hair, 8);
    lump(*P, vec3(0, 3.4f, 2.3f), vec3(2.85f, 2.6f, 1.0f), shadeCol(hair, 0.9f), 8);
  }
  if (Part* P = B.part("crown")) {   // the crown of the rift: a band of gold, tall spikes, the rift's gems
    band(*P, vec3(0, 0.6f, 0), vec3(0, 1, 0), 3.1f, 1.2f, gold, 12);
    for (int i = 0; i < 8; i++) {
      const float a = TAU * i / 8, r = 2.9f, tall = i % 2 ? 1.8f : 3.2f;
      spike(*P, vec3(std::sin(a) * r, 1.0f, std::cos(a) * r), vec3(std::sin(a) * (r + 0.5f), 1.0f + tall, std::cos(a) * (r + 0.5f)), 0.45f, gold, 4);
      if (i % 2 == 0) gem(*P, vec3(std::sin(a) * (r + 0.25f), 0.6f, std::cos(a) * (r + 0.25f)), vec3(std::sin(a), 0, std::cos(a)), 0.4f, 0.6f, rift, 5);
    }
    gem(*P, vec3(0, 2.4f, -3.0f), vec3(0, 0.3f, -1), 0.6f, 1.2f, rift, 6);
  }
  B.each([](const RigPart& p) { return p.role == "armR" || p.role == "armL"; }, [&](Part& P) { P.loft(loft(B, 1, {{0, 0.82f, 0.84f}, {0.6f, 1, 1}, {1, 0.94f, 0.94f}}, 0.7f, 1.f, 0.4f)); });
  B.each([](const RigPart& p) { return p.role == "foreR" || p.role == "foreL"; }, [&](Part& P) {   // a sleeve flaring at the cuff, a clawed gauntlet
    P.loft(loftIn(B, 1, vec3(-1.4f, -4.6f, -1.5f), vec3(1.4f, P.mx.y, 1.5f), {{0, 1.15f, 1.15f}, {1, 0.92f, 0.92f}}, 0.6f, 1.f, 0.2f));
    P.loft(loftIn(B, 1, vec3(-1.0f, P.mn.y, -1.1f), vec3(1.0f, -4.4f, 1.1f), {{0, 0.7f, 0.8f}, {1, 1, 1}}, 0.4f, 0.8f));
    for (int k = -1; k <= 1; k++) spike(P, vec3(k * 0.55f, P.mn.y + 0.4f, -0.5f), vec3(k * 0.65f, P.mn.y - 0.9f, -0.9f), 0.2f, gold, 4);
  });
  B.each([](const RigPart& p) { return p.name == "padR" || p.name == "padL"; }, [&](Part& P) {   // pauldrons grown with the rift's crystal
    P.loft(loft(B, 1, {{0, 0.8f, 0.8f}, {0.5f, 1, 1}, {1, 0.6f, 0.6f, 0.3f * P.side()}}, 1.0f, 0.8f, 0.3f));
    for (int i = 0; i < 3; i++) gem(P, vec3(P.side() * (0.6f + i * 0.5f), P.mx.y - 0.6f, -0.8f + i * 0.8f), vec3(P.side() * 0.6f, 1, 0.1f * i), 0.45f, 2.6f - i * 0.5f, rift, 5);
  });
}

} // namespace gd

void guardianSpecies(std::vector<Species>& out) {
  out.push_back({"dune_maw", 12000, gd::shapeDuneMaw, false, 0, 0, nullptr, nullptr, true});
  out.push_back({"hollow_mother", 9000, gd::shapeHollowMother, false, 0, 0, nullptr, nullptr, true});
  out.push_back({"forge_titan", 9000, gd::shapeForgeTitan, false, 0, 0, nullptr, nullptr, true});
  out.push_back({"swarm_mother", 9000, gd::shapeSwarmMother, false, 0, 0, nullptr, nullptr, true});
  out.push_back({"bloom_queen", 11000, gd::shapeBloomQueen, false, 0, 0, nullptr, nullptr, true});
  out.push_back({"geode_choir", 9000, gd::shapeGeodeChoir, false, 0, 0, nullptr, nullptr, true});
  out.push_back({"pale_colossus", 9000, gd::shapePaleColossus, false, 0, 0, nullptr, nullptr, true});
  out.push_back({"lantern_stalker", 9000, gd::shapeLanternStalker, false, 0, 0, nullptr, nullptr, true});
  out.push_back({"starheart_engine", 10000, gd::shapeStarheartEngine, false, 0, 0, nullptr, nullptr, true});
  out.push_back({"rift_crowned", 7000, gd::shapeRiftCrowned, false, 0, 0, nullptr, nullptr, true});
}

} // namespace dq::lpc
