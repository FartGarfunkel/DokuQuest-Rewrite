// assets/creature_lowpoly_sea.cpp — the fish, the squid and jellyfish, the turtle and the aerwhale in the low-poly look
// (see creature_lowpoly.h, creature_lowpoly_small.h). Profiles run along each part's box from its low end (t 0) to its
// high end (t 1): along z from the front, along y from the bottom, along x from the left.
#include "assets/creature_lowpoly_small.h"
#include <cmath>

namespace dq::lpc::sm {
namespace {
vec3 half(const Part& P) { return (P.mx - P.mn) * 0.5f; }

// ------------------------------------------------------------------ fish
// The fish rig: a body (the face on its front), a tail fin, a fin along the back, a fin each side. Bodies streamlined
// to a rounded snout and a narrow tail root; a forked tail (cod, salmon, the shark: its top lobe the longer) or a fan
// (the reef fish, the pufferfish); a dolphin's and an orca's flat flukes and beak.
std::vector<Key> dolphinKeys() {
  return {{0, 0.62f, 0.7f, 0, 0.5f}, {0.12f, 0.88f, 0.92f, 0, 0.15f}, {0.35f, 1, 1}, {0.65f, 0.88f, 0.88f}, {0.88f, 0.55f, 0.55f, 0, 0.3f}, {1, 0.32f, 0.3f}};
}
const float DOLPHIN_BEV_U = 0.65f, DOLPHIN_BEV_V = 0.68f;   // of its half width, half height

void fishBody(Part& P, const std::string& k, bool flukes) {
  const vec3 h = half(P);
  Loft L;
  if (flukes) {
    L = loftOf(2, dolphinKeys(), h.x * DOLPHIN_BEV_U, h.y * DOLPHIN_BEV_V);
    L.dome[0] = 1.0f; L.dome[1] = 0.3f;
  } else if (k == "shark") {
    L = loftOf(2, {{0, 0.5f, 0.45f, 0, -0.1f * h.y}, {0.12f, 0.8f, 0.75f}, {0.35f, 1, 1, 0, 0, 0.9f, 1}, {0.7f, 0.8f, 0.75f, 0, 0.05f * h.y}, {1, 0.3f, 0.36f, 0, 0.1f * h.y}}, h.x * 0.65f, h.y * 0.6f);
    L.dome[0] = 1.2f; L.dome[1] = 0.3f;
  } else if (k == "pufferfish") {
    L = loftOf(2, {{0, 0.75f, 0.75f}, {0.3f, 1, 1}, {0.7f, 1, 1}, {1, 0.7f, 0.7f}}, h.x * 0.7f, h.y * 0.7f);
    L.dome[0] = L.dome[1] = 0.6f; L.puff = 0.3f;
  } else if (k.rfind("tropical", 0) == 0) {   // tall and short: a disc, edged top and bottom
    L = loftOf(2, {{0, 0.65f, 0.5f, 0, -0.08f * h.y}, {0.35f, 1, 1}, {0.7f, 0.9f, 0.82f}, {1, 0.5f, 0.38f}}, h.x * 0.6f, h.y * 0.7f);
    L.dome[0] = 0.3f;
  } else {   // cod, salmon, the end fish
    L = loftOf(2, {{0, 0.6f, 0.62f, 0, -0.05f * h.y}, {0.18f, 0.95f, 0.95f}, {0.45f, 1, 1}, {0.8f, 0.7f, 0.72f}, {1, 0.38f, 0.45f}}, h.x * 0.6f, h.y * 0.55f);
    L.dome[0] = 0.4f; L.dome[1] = 0.15f;
  }
  P.loft(L);
}
// a tail fin: two lobes swept out to points (forked), or one fan
void fishTail(Part& P, const std::string& k) {
  const vec3 h = half(P);
  const float H = h.y;
  if (k.rfind("tropical", 0) == 0 || k == "pufferfish") {
    Loft L = loftOf(2, {{0, 0.8f, 0.35f}, {0.55f, 0.75f, 0.78f}, {1, 0.5f, 1.0f}}, 0, 0);
    L.cap[0] = false;
    P.loft(L);
    return;
  }
  for (int s : {1, -1}) {
    const bool shark = k == "shark", small = shark && s < 0;
    Loft L = loftOf(2, {}, 0, 0);
    L.ownBox = true;
    const float hh = small ? H * 0.62f : H, len = small ? (P.mx.z - P.mn.z) * 0.72f : P.mx.z - P.mn.z;
    L.mn = vec3(P.mn.x, s > 0 ? 0 : -hh, P.mn.z); L.mx = vec3(P.mx.x, s > 0 ? hh : 0, P.mn.z + len);
    L.keys = {{0, 0.85f, 0.5f, 0, -0.25f * hh * s}, {0.5f, 0.75f, 0.55f, 0, 0}, {1, 0.5f, 0.18f, 0, 0.4f * hh * s}};
    L.cap[0] = false;
    P.loft(L);
  }
}
// a fin along the back, swept back to its tip (its root sunk into the body, whose back curves away under it)
void fishDorsal(Part& P, const std::string& k) {
  const vec3 h = half(P);
  const float D = h.z;
  Loft L = loftOf(1, {}, 0, 0);
  L.ownBox = true; L.mn = vec3(P.mn.x, P.mn.y - 0.8f, P.mn.z); L.mx = P.mx;
  if (k == "shark" || k == "orca") L.keys = {{0, 0.8f, 0.95f}, {0.35f, 0.7f, 0.62f, 0, 0.2f * D}, {1, 0.35f, 0.12f, 0, (k == "orca" ? 0.35f : 0.75f) * D}};
  else if (k == "dolphin") L.keys = {{0, 0.8f, 0.95f}, {0.5f, 0.7f, 0.62f, 0, 0.25f * D}, {1, 0.4f, 0.15f, 0, 0.8f * D}};
  else L.keys = {{0, 0.8f, 0.95f}, {0.45f, 0.7f, 0.7f, 0, 0.18f * D}, {1, 0.4f, 0.18f, 0, 0.6f * D}};
  L.cap[0] = false;
  P.loft(L);
}
// a fin at the side: from its root (sunk into the body) out to a point swept back
void fishFin(Part& P) {
  const vec3 h = half(P);
  const bool R = P.side() > 0;
  Loft L = loftOf(0, {}, h.z * 0.2f, h.y * 0.4f, 0.4f);
  L.ownBox = true;
  L.mn = R ? vec3(P.mn.x - 0.6f, P.mn.y, P.mn.z) : P.mn; L.mx = R ? P.mx : vec3(P.mx.x + 0.6f, P.mx.y, P.mx.z);
  const std::vector<Key> K = {{0, 0.85f, 0.8f}, {0.45f, 0.75f, 0.7f, 0.15f * h.z}, {1, 0.3f, 0.45f, 0.55f * h.z}};
  L.keys = R ? K : flipped(K);
  L.cap[R ? 0 : 1] = false;
  P.loft(L);
}
// flukes: two flat lobes out from the tail's root, swept back to their tips
void flukes(Part& P) {
  const vec3 h = half(P);
  for (int s : {1, -1}) {
    Loft L = loftOf(0, {}, h.z * 0.15f, h.y * 0.4f, 0.5f);
    L.ownBox = true;
    L.mn = vec3(s > 0 ? -0.6f : P.mn.x, P.mn.y, P.mn.z); L.mx = vec3(s > 0 ? P.mx.x : 0.6f, P.mx.y, P.mx.z);
    const std::vector<Key> K = {{0, 0.95f, 0.8f}, {0.5f, 0.75f, 0.7f, 0.3f * h.z}, {1, 0.22f, 0.4f, 0.75f * h.z}};
    L.keys = s > 0 ? K : flipped(K);
    P.loft(L);
  }
}
// a dolphin's body side or underside where a patch lies: the body's surface at a depth (model pixels, the body's space)
struct BodyAt { float x, yBottom; };
BodyAt dolphinAt(const RigPart& body, float z) {
  const vec3 mn = body.min * 16.f, mx = body.max * 16.f;
  const Key k = keyAt(dolphinKeys(), (z - mn.z) / std::max(1e-3f, mx.z - mn.z));
  const float hx = (mx.x - mn.x) * 0.5f, hy = (mx.y - mn.y) * 0.5f, cy = (mn.y + mx.y) * 0.5f;
  return {hx * k.su, cy + k.ov - hy * k.sv};
}

void shapeFish(Build& B) {
  const std::string k = kindOf(B);
  const bool fl = B.M.flukes;
  for (const char* b : {"body", "big"}) if (Part* P = B.part(b)) fishBody(*P, k, fl);
  if (Part* P = B.part("tail")) { if (fl) flukes(*P); else fishTail(*P, k); }
  if (Part* P = B.part("dorsal")) fishDorsal(*P, k);
  for (const char* f : {"finR", "finL"}) if (Part* P = B.part(f)) fishFin(*P);
  if (Part* P = B.part("beak")) {   // a dolphin's beak, an orca's blunt jaw
    const vec3 h = half(*P);
    Loft L = k == "orca" ? loftOf(2, {{0, 0.72f, 0.68f, 0, -0.1f}, {0.5f, 0.9f, 0.9f}, {1, 1, 1}}, h.x * 0.6f, h.y * 0.6f)
                         : loftOf(2, {{0, 0.5f, 0.55f, 0, -0.1f}, {0.5f, 0.75f, 0.8f}, {1, 0.95f, 0.95f}}, h.x * 0.6f, h.y * 0.6f);
    L.dome[0] = 0.3f;   // (closed at its root too: it showed round the face)
    P->loft(L);
  }
  // a puffed pufferfish's spines: cones out of its round sides
  const int bigI = B.M.find("big");
  const char* SP[5] = {"spikeS0", "spikeS1", "spikeS2", "spikeS3", "spikeT"};
  const vec3 DIR[5] = {{0, 0, 1}, {0, 0, -1}, {1, 0, 0}, {-1, 0, 0}, {0, 1, 0}};
  for (int s = 0; s < 5; s++) if (Part* P = B.part(SP[s])) {
    const u32 c = shadeCol(P->mean(), 0.95f);
    const vec3 d = DIR[s], a = std::fabs(d.y) > 0.5f ? vec3(1, 0, 0) : vec3(0, 1, 0), b = glm::cross(d, a);
    for (int i = -1; i <= 1; i++) for (int j = -1; j <= 1; j++) {
      if (i && j && s < 4) continue;   // (a cross of five on each side, nine on top)
      const vec3 base = a * (i * 1.6f) + b * (j * 1.6f) - d * ((i || j) ? 1.2f : 0.6f);
      limb(*P, {base, base + d * ((i || j) ? 2.3f : 2.1f)}, 0.42f, 0.05f, c, 4);
    }
    (void)bigI;
  }
  // an orca's white patches: on its sides behind the eyes, and along its belly
  const int bodyI = B.M.find("body");
  for (const char* n : {"patchL", "patchR"}) if (Part* P = B.part(n)) {
    if (bodyI < 0) break;
    const RigPart& body = B.M.parts[bodyI];
    const float px = P->rig().pivot.x * 16, pz = P->rig().pivot.z * 16, s = px < 0 ? -1.f : 1.f;
    Loft L = loftOf(2, {}, 0.03f, (P->mx.y - P->mn.y) * 0.3f, 1);
    L.ownBox = true;
    const float xc = s * dolphinAt(body, pz).x - px;   // (its own space)
    L.mn = vec3(xc - 0.12f, P->mn.y, P->mn.z); L.mx = vec3(xc + 0.08f, P->mx.y, P->mx.z);
    for (float t : {0.f, 0.4f, 1.f}) {
      const float z = P->mn.z + (P->mx.z - P->mn.z) * t;
      const float ou = s * dolphinAt(body, pz + z).x - px - xc;
      L.keys.push_back({t, 1, t == 0 ? 0.45f : t < 0.5f ? 1.f : 0.55f, ou, t == 0 ? 0.1f : t < 0.5f ? 0 : 0.25f});
    }
    P->loft(L);
  }
  if (Part* P = B.part("belly")) {
    if (bodyI >= 0) {
      const RigPart& body = B.M.parts[bodyI];
      const float py = P->rig().pivot.y * 16, pz = P->rig().pivot.z * 16;
      Loft L = loftOf(2, {}, (P->mx.x - P->mn.x) * 0.3f, 0.5f, 1);
      L.ownBox = true; L.mn = vec3(P->mn.x, -0.3f, P->mn.z); L.mx = vec3(P->mx.x, 1.0f, P->mx.z);
      for (float t : {0.f, 0.15f, 0.35f, 0.6f, 0.85f, 1.f}) {
        const float z = P->mn.z + (P->mx.z - P->mn.z) * t;
        const BodyAt a = dolphinAt(body, pz + z);
        const Key bk = keyAt(dolphinKeys(), (pz + z - body.min.z * 16) / std::max(1e-3f, (body.max.z - body.min.z) * 16));
        L.keys.push_back({t, bk.su * (t == 0 || t == 1 ? 0.8f : 1.f), 1, 0, a.yBottom - py - 0.05f + 0.3f});
      }
      P->loft(L);
    }
  }
  shapeTrappings(B);   // (a look's own moss, barnacles, crystals...)
}

// ------------------------------------------------------------------ squid and jellyfish
// The squid's rig: a mantle with eight arms hanging under it. A squid: a long mantle tapering up to a point, fins at
// its tip, arms tapering and curling out at their tips. A jellyfish: a bell, domed and hollow underneath, its rim
// flared, thin tentacles trailing in waves.
void shapeSquid(Build& B) {
  const std::string k = kindOf(B);
  const bool jelly = k == "cubozoa" || k == "hydrogen_jellyfish", box = k == "cubozoa";
  if (Part* P = B.part("body")) {
    const vec3 h = half(*P);
    if (!jelly) {
      Loft L = loftOf(1, {{0, 0.8f, 0.8f}, {0.12f, 0.9f, 0.9f}, {0.35f, 1, 1}, {0.75f, 0.8f, 0.8f}, {1, 0.35f, 0.35f}}, h.x * 0.55f, h.z * 0.55f);
      L.dome[0] = 0.5f; L.dome[1] = 2.0f; L.puff = 0.5f;
      P->loft(L);
      const u32 c = shadeCol(P->mean(), 0.85f);   // the fins, an arrowhead either side of the tip: swept and drooping a
      for (float s : {-1.f, 1.f}) {                 // little, so they show from the side and from above, not edge on
        const vec3 n = glm::normalize(vec3(s * 0.45f, 0.5f, 0.75f));
        std::vector<vec3> O = {{s * h.x * 0.25f, P->mx.y - h.y * 0.9f, 0}, {s * (h.x + 2.6f), P->mx.y - h.y * 0.38f, 0}, {s * (h.x * 0.75f), P->mx.y - h.y * 0.05f, 0}, {s * h.x * 0.15f, P->mx.y + 1.5f, 0}};
        for (vec3& p : O) p.z = O[0].z - (n.x * (p.x - O[0].x) + n.y * (p.y - O[0].y)) / n.z;   // (onto the tilted plane, its outline kept)
        P->plate(O, n, 0.6f, c);
      }
    } else {
      Loft L = box ? loftOf(1, {{0, 1.0f, 1.0f}, {0.08f, 0.9f, 0.9f}, {0.5f, 0.96f, 0.96f}, {0.85f, 0.85f, 0.85f}, {1, 0.6f, 0.6f}}, h.x * 0.3f, h.z * 0.3f, 0.5f)
                   : loftOf(1, {{0, 1.05f, 1.05f}, {0.1f, 0.95f, 0.95f}, {0.45f, 1, 1}, {0.8f, 0.85f, 0.85f}, {1, 0.55f, 0.55f}}, h.x * 0.55f, h.z * 0.55f);
      L.ownBox = true; L.mn = P->mn; L.mx = vec3(P->mx.x, P->mn.y + (box ? 14.f : 12.f), P->mx.z);
      L.dome[1] = box ? 2.0f : 3.0f; L.dome[0] = box ? -6.f : -5.f;
      P->loft(L);
    }
  }
  for (int i = 0; i < 8; i++) if (Part* P = B.part("tent" + std::to_string(i))) {
    const vec3 h = half(*P), pv = P->rig().pivot;
    vec2 out(pv.x, pv.z); out = glm::length(out) > 1e-3f ? glm::normalize(out) : vec2(1, 0);
    if (!jelly) {   // tapering, the tip curling outward
      P->loft(loftOf(1, {{0, 0.25f, 0.25f, out.x * 0.7f, out.y * 0.7f}, {0.3f, 0.5f, 0.5f, out.x * 0.25f, out.y * 0.25f}, {0.7f, 0.8f, 0.8f}, {1, 1, 1}}, h.x * 0.4f, h.z * 0.4f, 0.7f));
    } else {        // thin, trailing in waves
      const vec2 sd(-out.y, out.x);
      const float w = 0.55f * (i & 1 ? 1.f : -1.f);
      std::vector<Key> K;
      const float T[4] = {0, 0.3f, 0.62f, 1}, S[4] = {0.14f, 0.24f, 0.34f, 0.45f}, W[4] = {0.8f, -1, 0.8f, 0};
      for (int j = 0; j < 4; j++) K.push_back({T[j], S[j], S[j], sd.x * w * W[j], sd.y * w * W[j]});
      // (its root up into the bell: under its hollow, rounded rim the tentacle had hung loose of it; reaching up to where
      // the bell's underside is over it, and a little into it)
      float rise = 1.8f;
      if (const Part* bell = B.part("body")) {
        const vec3 at = P->rig().pivot * 16.f + vec3((P->mn.x + P->mx.x) * 0.5f, P->mx.y, (P->mn.z + P->mx.z) * 0.5f);
        const float s = bell->hit(at - vec3(0, 0.5f, 0), vec3(0, 1, 0));
        if (s >= 0) rise = clampv(s - 0.5f + 0.7f, 1.f, 8.f);
      }
      Loft L = loftOf(1, K, h.x * 0.15f, h.z * 0.15f, 0.5f);
      L.ownBox = true; L.mn = P->mn; L.mx = P->mx; L.mx.y += rise;
      P->loft(L);
    }
  }
}

// ------------------------------------------------------------------ the turtle
// A domed shell with a ridge along its back over a flat underside, a rounded head with a beaked mouth, flat flippers
// tapering to points (the front ones long, swept back; the back ones rounded paddles).
void shapeTurtle(Build& B) {
  if (Part* P = B.part("body")) {
    const vec3 h = half(*P);
    Loft L = loftOf(2, {{0, 0.78f, 0.65f, 0, -0.6f, 0.72f}, {0.2f, 0.97f, 0.92f, 0, 0, 0.72f}, {0.5f, 1, 1, 0, 0, 0.72f}, {0.8f, 0.95f, 0.9f, 0, 0, 0.72f}, {1, 0.7f, 0.6f, 0, -0.6f, 0.72f}},
                    h.x * 0.5f, h.y * 0.87f);
    L.dome[0] = L.dome[1] = 0.6f; L.puff = 0.5f;
    P->loft(L);
  }
  if (Part* P = B.part("belly")) {
    const vec3 h = half(*P);
    P->loft(loftOf(2, {{0, 0.75f, 0.8f}, {0.2f, 1, 1}, {0.8f, 1, 1}, {1, 0.7f, 0.8f}}, h.x * 0.38f, h.y * 0.6f, 0.6f));
  }
  if (Part* P = B.part("head")) {
    const vec3 h = half(*P);
    Loft L = loftOf(2, {{0, 0.7f, 0.65f, 0, -0.2f}, {0.3f, 0.95f, 0.9f}, {0.6f, 1, 1}, {1, 0.75f, 0.75f}}, h.x * 0.55f, h.y * 0.55f);
    L.dome[0] = 0.6f;
    P->loft(L);
  }
  for (const char* f : {"flipFR", "flipFL", "flipBR", "flipBL"}) if (Part* P = B.part(f)) {
    const vec3 h = half(*P);
    const float s = P->side();
    // (the flippers hang from the belly's edge, their boxes meeting it only along a line: each roots in under the shell
    // with a shoulder that runs up into the belly to the shell's rim, so none floats loose of the body)
    const float up = h.y * 2 + 1.4f;   // (from the flipper's underside up to the shell's: its box is a pixel and a half tall)
    if (P->rig().front) {
      const std::vector<Key> K = {{0, 0.8f, 0.9f}, {0.35f, 1, 0.8f, -0.2f}, {0.75f, 0.7f, 0.6f, 0.6f}, {1, 0.2f, 0.4f, 1.4f}};
      P->loft(loftOf(0, s > 0 ? K : flipped(K), h.z * 0.45f, h.y * 0.45f));
      lpc::joint(*P, vec3(s > 0 ? -2.4f : -1.8f, P->mn.y + 0.3f, -h.z * 0.62f), vec3(s > 0 ? 1.8f : 2.4f, P->mn.y + up, h.z * 0.62f));
    } else {
      Loft L = loftOf(2, {{0, 0.8f, 0.9f}, {0.5f, 1, 0.8f, s * 0.2f}, {1, 0.45f, 0.5f, s * 0.6f}}, h.x * 0.4f, h.y * 0.4f);
      L.dome[1] = 0.4f;
      P->loft(L);
      lpc::joint(*P, vec3(-h.x * 0.8f, P->mn.y + 0.3f, -2.2f), vec3(h.x * 0.8f, P->mn.y + up, 1.8f));
    }
  }
  shapeTrappings(B);   // (a look's own moss, barnacles, crystals...)
}

// ------------------------------------------------------------------ the aerwhale
// A whale of the skies: a blunt rounded head, a great body with a low hump, narrowing through the tail to broad flat
// flukes swept back, long flippers.
void shapeAerwhale(Build& B) {
  if (Part* P = B.part("body")) {
    const vec3 h = half(*P);
    Loft L = loftOf(2, {{0, 0.95f, 0.95f, 0, 0, 0.92f, 1.05f}, {0.3f, 1.02f, 1.02f, 0, 0, 0.92f, 1.05f}, {0.7f, 0.95f, 0.95f, 0, 0, 0.92f, 1.05f}, {1, 0.66f, 0.6f, 0, 0.8f}}, h.x * 0.62f, h.y * 0.64f);
    L.puff = 0.6f;   // (its back end closed: the narrower tail had left a ring of it open)
    P->loft(L);
  }
  if (Part* P = B.part("head")) {
    const vec3 h = half(*P);
    Loft L = loftOf(2, {{0, 0.72f, 0.72f, 0, -0.3f}, {0.2f, 0.9f, 0.9f}, {0.6f, 1, 1}, {1, 1.1f, 1.12f}}, h.x * 0.6f, h.y * 0.63f);
    L.dome[0] = 1.2f;
    P->loft(L);
  }
  if (Part* P = B.part("hump")) {
    const vec3 h = half(*P);
    Loft L = loftOf(2, {{0, 0.5f, 0.6f, 0, -0.5f}, {0.3f, 0.9f, 1}, {0.75f, 0.75f, 0.9f}, {1, 0.3f, 0.4f, 0, -0.6f}}, h.x * 0.62f, 0.9f);
    L.ownBox = true; L.mn = vec3(P->mn.x, P->mn.y - 1.5f, P->mn.z); L.mx = P->mx;
    P->loft(L);
  }
  if (Part* P = B.part("tail1")) {
    const vec3 h = half(*P);
    Loft L = loftOf(2, {{0, 0.98f, 0.98f}, {1, 0.62f, 0.65f}}, h.x * 0.6f, h.y * 0.62f);
    L.dome[0] = L.dome[1] = 0.3f;
    P->loft(L);
  }
  if (Part* P = B.part("tail2")) {
    const vec3 h = half(*P);
    Loft L = loftOf(2, {{0, 0.98f, 0.98f}, {1, 0.55f, 0.5f}}, h.x * 0.6f, h.y * 0.6f);
    L.dome[0] = L.dome[1] = 0.3f;
    P->loft(L);
  }
  if (Part* P = B.part("fluke")) flukes(*P);
  for (const char* f : {"finR", "finL"}) if (Part* P = B.part(f)) {
    const vec3 h = half(*P);
    const std::vector<Key> K = {{0, 0.85f, 0.85f}, {0.3f, 1, 1, 0.1f * h.z}, {1, 0.3f, 0.5f, 0.5f * h.z}};
    P->loft(loftOf(0, P->side() > 0 ? K : flipped(K), h.z * 0.3f, h.y * 0.5f));
  }
  shapeTrappings(B);   // (a look's own moss, barnacles, crystals...)
}
} // namespace

void seaSpecies(std::vector<Species>& out) {
  // budgets: the whole creature, every part built, about 10% over what it is now (a cod 312, a reef fish 262, the
  // pufferfish 808 with its puffed-up body and spines, a dolphin 506, the shark 312, the orca 794 with its patches; a
  // squid 984, a jellyfish 900; the turtle 738; the aerwhale 706. Since: the turtle 1362 in its barnacled look, its flippers
  // rooted under its shell)
  for (const char* k : {"cod", "salmon", "end_fish"}) out.push_back(on("fish", k, 350, shapeFish));
  out.push_back(on("fish", "shark", 450, shapeFish));   // (its scarred look's harpoon)
  for (const char* k : {"tropical_orange", "tropical_blue", "tropical_pink"}) out.push_back(on("fish", k, 290, shapeFish));
  out.push_back(on("fish", "pufferfish", 890, shapeFish));
  out.push_back(on("fish", "dolphin", 560, shapeFish));
  out.push_back(on("fish", "orca", 880, shapeFish));
  for (const char* k : {"squid", "glow_squid"}) out.push_back(on("squid", k, 1090, shapeSquid));
  for (const char* k : {"cubozoa", "hydrogen_jellyfish"}) out.push_back(on("squid", k, 990, shapeSquid));
  out.push_back(on("turtle", "turtle", 1450, shapeTurtle, 1.3f));   // (its barnacled look)
  out.push_back(on("aerwhale", "aerwhale", 1100, shapeAerwhale));   // (its barnacled look)
  // Thane's (tools/port/starting_system.py): the storm ray, wide and flat on the whale's plan; the gasbag drifter on the jellyfish's
  out.push_back(on("aerwhale", "storm_ray", 1100, shapeAerwhale));
  out.push_back(on("squid", "gasbag_drifter", 990, shapeSquid));
}

} // namespace dq::lpc::sm
