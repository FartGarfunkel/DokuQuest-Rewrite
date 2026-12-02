// assets/creature_lowpoly_fuse.cpp — the fuselings in the low-poly look (see creature_lowpoly_monsters.h): every look of
// every biome's fuseling (the pod rig: the moss-and-vine build of the plain one, the bark pod with its glowing
// cracks, the snow, sand, mud, magma, stone, bamboo, mushroom and swamp ones, their elders and the rest). Each: a rounded
// trunk of a body, a head with its face on a flat front (the glowing slits, the face's own stones of another block a
// tile each sunk into it), stubby root legs that grow up into the body and flare at the foot, and whatever it wears
// shaped by what it is: leaves and vine curtains, thorns, spikes, cactus, stones, blooms and tufts, moss caps and
// drips, bands and aprons, a log, a mushroom's cap over its gills, a hat's brim and crown. The cracks over a body glow,
// laid on its shaped surface. A look's own growths ("v_": moss, crystals of ice, ferns, flowers, mushrooms) are set on
// the shaped surface. Profiles run along each part's box from its low end (t 0) to its high end (t 1).
#include "assets/creature_lowpoly_monsters.h"
#include "assets/creature_lowpoly_kit.h"
#include <cmath>
#include <algorithm>

namespace dq::lpc::mon {
namespace {

// the body: a rounded trunk, a little narrower at its foot and its shoulders
Loft bodyLoft(const Part& P) {
  const vec3 h = half(P);
  Loft L = sm::loftOf(1, {{0, 0.9f, 0.9f}, {0.14f, 1, 1}, {0.86f, 1, 1}, {1, 0.93f, 0.93f}}, std::min(2.6f, h.x * 0.4f), std::min(2.6f, h.z * 0.4f), 1);
  L.puff = std::min(h.x, h.z) * 0.05f; L.dome[1] = 0.3f;
  return L;
}
// a shell laid just over a shaped body (the glowing cracks): the body's own profile at each height, its box's, a hair out
void overBody(Part& P, const Part& body, const Loft& BL, float out) {
  const vec3 hb = half(body), hc = half(P), cb = mid(body), cc = mid(P);
  Loft L = BL; L.ownBox = true; L.mn = P.mn; L.mx = P.mx; L.sheer = 1; L.keys.clear(); L.puff = BL.puff;
  for (int i = 0; i <= 8; i++) {
    const float t = i / 8.f, y = P.mn.y + (P.mx.y - P.mn.y) * t;
    Key k = sm::keyAt(BL.keys, (y - body.mn.y) / std::max(1e-3f, body.mx.y - body.mn.y));
    k.t = t;
    k.su = (hb.x * k.su + out) / std::max(1e-3f, hc.x); k.sv = (hb.z * k.sv + out) / std::max(1e-3f, hc.z);
    k.ou += cb.x - cc.x; k.ov += cb.z - cc.z;
    L.keys.push_back(k);
  }
  L.dome[1] = BL.dome[1] + out;
  P.loft(L);
}
// the head: its face on a flat front, its edges rounded back
void podHead(Part& P) {
  const vec3 h = half(P);
  Loft L = sm::loftOf(2, {{0, 0.98f, 0.98f}, {0.12f, 1, 1}, {0.85f, 1, 1}, {1, 0.93f, 0.93f}}, h.x * 0.32f, h.y * 0.32f, 1);
  L.dome[1] = 0.5f;
  P.loft(L);
}
// a root of a leg: flaring at its foot, narrowing at the ankle, up into the body when it stands under it
void podLeg(Part& P, const Part* body) {
  const vec3 h = half(P);
  float rise = 0;
  bool hip = false; vec3 hipLo(0), hipHi(0);
  if (body) {   // (under the body: its top grown up into it; out in front of it, as a block's feet are, left flat)
    const vec3 lp = P.rig().pivot * 16.f, bp = body->rig().pivot * 16.f;
    const float x0 = std::max(lp.x + P.mn.x, bp.x + body->mn.x), x1 = std::min(lp.x + P.mx.x, bp.x + body->mx.x);
    const float z0 = std::max(lp.z + P.mn.z, bp.z + body->mn.z), z1 = std::min(lp.z + P.mx.z, bp.z + body->mx.z);
    const float ox = x1 - x0, oz = z1 - z0;
    if (ox > 0 && oz > 0 && ox * oz > 0.4f * (P.mx.x - P.mn.x) * (P.mx.z - P.mn.z)) rise = std::min(1.6f, h.y * 0.4f);
    else if (ox > 0 && oz > -0.05f) {   // (out in front or behind, its top under the body's edge only along a strip or a line: a hip
                                        // across that edge, into the leg and up into the body, so a step doesn't lift the foot
                                        // off the body and open a gap)
      hip = true;
      const bool front = lp.z + (P.mn.z + P.mx.z) * 0.5f < bp.z;
      const float edge = front ? bp.z + body->mn.z : bp.z + body->mx.z, inLeg = std::min(1.5f, h.z * 0.65f), inBody = std::min(1.6f, (body->mx.z - body->mn.z) * 0.4f);
      hipLo = vec3(x0 + ox * 0.06f - lp.x, -std::min(1.5f, h.y * 0.5f), (front ? edge - inLeg : edge - inBody) - lp.z);
      hipHi = vec3(x1 - ox * 0.06f - lp.x, std::min(2.2f, h.y * 0.5f), (front ? edge + inBody : edge + inLeg) - lp.z);
    }
  }
  Loft L; L.axis = 1; L.ownBox = true; L.mn = P.mn; L.mx = P.mx; L.mx.y += rise;
  const float tt = (P.mx.y - P.mn.y) / (P.mx.y - P.mn.y + rise);
  L.bevU = h.x * 0.3f; L.bevV = h.z * 0.3f; L.round = 0.8f;
  L.keys = {{0, 1.14f, 1.18f, 0, -0.15f}, {tt * 0.16f, 1.04f, 1.08f, 0, -0.1f}, {tt * 0.4f, 0.86f, 0.86f}, {tt, 0.98f, 0.98f}};
  if (rise > 0) L.keys.push_back({1, 0.9f, 0.9f});
  P.loft(L);
  if (hip) joint(P, hipLo, hipHi);
}
// a leaf from its root up to a point (a frond on a head, a flame on a magma one)
void frond(Part& P) {
  const vec3 h = half(P);
  const bool down = std::fabs(P.mn.y) > std::fabs(P.mx.y);
  std::vector<Key> K = {{0, 0.4f, 1}, {0.3f, 1, 1}, {0.75f, 0.78f, 0.9f}, {1, 0.12f, 0.6f}};
  P.loft(sm::loftOf(1, down ? sm::flipped(K) : K, h.x * 0.35f, std::min(0.12f, h.z * 0.4f)));
}
// the decorations by what they are (the part's name)
void dress(Part& P, const std::string& n) {
  const vec3 h = half(P);
  auto band = [&] { Lump s; s.axis = 1; s.bev = 0.35f; s.ends = 0.92f; s.dome = 0; s.puff = 0.15f; lump(P, s); };
  if (starts(n, "stone") || starts(n, "pebble")) { Lump s; s.bev = 0.5f; s.ends = 0.72f; s.dome = 0.3f; lump(P, s); }
  else if (starts(n, "cactus")) { Lump s; s.axis = 1; s.bev = 0.3f; s.round = 0.6f; s.ends = 0.95f; s.dome = 0.15f; s.puff = 0.25f; s.flat[0] = true; lump(P, s); }
  else if (starts(n, "bloom")) { Lump s; s.bev = 0.5f; s.ends = 0.7f; s.dome = 0.4f; lump(P, s); }
  else if ((starts(n, "bush") || starts(n, "tuft")) && std::min({h.x, h.y, h.z}) < 0.4f) blades(P, 5);   // (a flat sprig: a dead bush, a tuft of grass)
  else if (starts(n, "bush")) { Lump s; s.bev = 0.45f; s.ends = 0.85f; s.dome = 0.3f; s.puff = 0.3f; lump(P, s); }   // (a leafy cushion)
  else if (starts(n, "fl")) blades(P, 3, true);
  else if (starts(n, "spike")) spike(P, 0.08f);
  else if (starts(n, "gold")) { Lump s; s.bev = 0.5f; s.ends = 0.7f; s.dome = 0.3f; lump(P, s); }
  else if (starts(n, "node") || starts(n, "mossLeg") || starts(n, "apron") || starts(n, "ring")) band();
  else if (n == "leaf" || n == "vine") sheet(P, 0.25f);
  else if (starts(n, "mossTop")) {   // a cushion of moss over the crown, its corners rounded
    Loft L = sm::loftOf(1, {{0, 1, 1}, {1, 0.96f, 0.96f}}, h.x * 0.35f, h.z * 0.35f);
    L.dome[1] = 0.35f; L.puff = 0.25f;
    P.loft(L);
  } else if (starts(n, "mossDrip")) {   // moss dripping down the face
    P.loft(sm::loftOf(1, {{0, 0.35f, 1}, {0.5f, 0.8f, 1}, {1, 1, 1}}, h.x * 0.3f, std::min(0.1f, h.z * 0.4f)));
  } else if (n == "trunk") { Lump s; s.axis = 0; s.bev = 0.45f; s.ends = 0.95f; s.dome = 0.05f; lump(P, s); }
  else if (n == "cap") {    // a mushroom's cap: domed, hollow underneath round its gills
    Loft L = sm::loftOf(1, {{0, 1, 1}, {0.35f, 0.98f, 0.98f}, {1, 0.5f, 0.5f}}, h.x * 0.4f, h.z * 0.4f);
    L.dome[1] = h.y * 0.4f; L.dome[0] = -h.y * 0.3f;
    P.loft(L);
  } else if (n == "gills" || n == "brim") {   // a round disc (a hat's brim a little wavy)
    Loft L = sm::loftOf(1, {{0, 1, 1}, {1, 1, 1}}, h.x * 0.4f, h.z * 0.4f);
    L.puff = n == "brim" ? 0.3f : 0;
    P.loft(L);
  } else if (n == "crown") { Lump s; s.axis = 1; s.bev = 0.35f; s.ends = 0.9f; s.dome = 0.25f; s.flat[0] = true; lump(P, s); }
  else if (n == "chin") spike(P, 0.35f);
  else { Lump s; s.bev = 0.4f; lump(P, s); }
}

void shapePod(Build& B) {
  Part* body = B.part("body");
  Loft BL;
  if (body) { BL = bodyLoft(*body); body->loft(BL); }
  if (Part* P = B.part("cracks")) { if (body) overBody(*P, *body, BL, 0.1f); else tile(*P, vec3(0, 0, -1), 0.1f, 1); }
  if (Part* P = B.part("head")) podHead(*P);
  if (Part* P = B.part("slits")) tile(*P, vec3(0, 0, -1), 0.12f, 1);   // (glowing, cut to its slits)
  if (Part* P = B.part("jaw")) faceLump(*P, 0.3f, 0.9f, 0.3f);
  for (const RigPart& r : B.M.parts) {
    if (B.isShaped(B.M.find(r.name)) || starts(r.name, "v_") || r.vox.is_object() || r.vox.is_array()) continue;
    Part* P = B.part(r.name);
    if (!P) continue;
    const std::string& n = r.name;
    if (r.role == "qleg") podLeg(*P, body);
    else if (starts(n, "face_")) tile(*P, vec3(0, 0, -1), 0.8f);   // (a stone of the face, sunk into it)
    else if (r.role == "frond") { if (P->mx.y - P->mn.y >= 10) sheet(*P, 0.35f); else frond(*P); }   // (a vine curtain down the flank; a leaf)
    else if (starts(n, "thorn")) spike(*P, 0.12f);
    else dress(*P, n);
  }
  growths(B);
}

} // namespace

// budgets: the whole creature, every part built, in every look of it (an elder's moss and stones, a look's growths count),
// about 10% over the most of any look of it now (since raised for the hips under the block bodies' edges)
void fuseSpecies(std::vector<Species>& out) {
  const std::pair<const char*, size_t> kinds[] = {
    {"fuseling", 2720}, {"frost_fuseling", 1880}, {"dune_fuseling", 2010}, {"bog_fuseling", 2090}, {"ember_fuseling", 2710}, {"moss_fuseling", 2440},
    {"sky_fuseling", 2710}, {"redlands_fuseling", 2870}, {"jungle_fuseling", 2290}, {"beach_fuseling", 2260}, {"savanna_fuseling", 2380},
    {"meadow_fuseling", 2740}, {"mushroom_fuseling", 1900}, {"gravel_fuseling", 1700}, {"swamp_fuseling", 2200}};
  for (auto& [k, n] : kinds) out.push_back(sm::on("pod", k, n, shapePod));
}

} // namespace dq::lpc::mon
