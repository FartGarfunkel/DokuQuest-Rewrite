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
    const float w = hi.x, hh = hi.y, ln = hi.z, last = i == n;
    // (scaled about its middle, its belly kept on the ground at its rings and arched a little between them)
    auto K = [&](float t, float s, float arch = 0) { return Key{t, s, s, 0, (s - 1) * hh * 0.5f + arch}; };
    std::vector<Key> keys = last ? std::vector<Key>{K(0, 1), K(0.1f, 1.02f), K(0.16f, 0.9f, 0.3f), K(0.5f, 0.72f, 0.5f), K(1, 0.14f, 0.9f)}
                                 : std::vector<Key>{K(0, 1), K(0.1f, 1.03f), K(0.17f, 0.9f, 0.25f), K(0.55f, 0.97f, 0.45f), K(1, 0.86f, 0.1f)};
    Loft L = loft(B, 2, keys, std::min(w, hh * 0.5f) * 0.62f, 1.f, 0.4f);
    L.dome[0] = L.dome[1] = std::min(1.2f, w * 0.2f);
    P->loft(L);
    const float zk = last ? ln * 0.45f : ln - 0.6f, top = last ? hh * 0.78f : hh;
    slab(*P, {{0, top - 0.4f, 0.4f}, {0, top + 1.4f, 1.6f}, {0, top + 1.9f, zk * 0.6f}, {0, top - 0.3f, zk}}, vec3(1, 0, 0), std::max(0.8f, w * 0.3f), rimC);
    for (float s : {-1.f, 1.f}) spike(*P, vec3(s * w * 0.5f, top * 0.86f, ln * 0.3f), vec3(s * w * 0.85f, top + 2.2f - 0.6f * (i / (float)n), ln * 0.72f), std::max(0.4f, w * 0.13f), i % 2 ? boneD : bone, 5);
    if (last) for (int k = -1; k <= 1; k++)   // the tail's spikes
      spike(*P, vec3(k * 0.4f, hh * 0.3f, ln - 1.2f), vec3(k * 1.8f, hh * 0.45f + (k == 0 ? 1.6f : 0.6f), ln + 2.4f), 0.55f, bone, 5);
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

} // namespace gd

void guardianSpecies(std::vector<Species>& out) {
  out.push_back({"dune_maw", 12000, gd::shapeDuneMaw, false, 0, 0, nullptr, nullptr, true});
  out.push_back({"hollow_mother", 9000, gd::shapeHollowMother, false, 0, 0, nullptr, nullptr, true});
  out.push_back({"forge_titan", 9000, gd::shapeForgeTitan, false, 0, 0, nullptr, nullptr, true});
}

} // namespace dq::lpc
