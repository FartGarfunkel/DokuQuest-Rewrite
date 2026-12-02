// assets/creature_lowpoly_bipeds.cpp — the two-legged creatures that keep a rig of their own in the low-poly look (see
// creature_lowpoly_monsters.h): the golems (iron and every look of it, frost, moss, sandstone, savanna, cinder), the
// enderman (lean and jointed: shapeLean, as the imported bosses on the kit are), the witch and the warlock, the raiders
// and pirates, the ogre, the minotaur, the werewolf, the naga, the warden, the giant and the rest whose shape is not a
// plain person's (those wear the shared body: render/creature_layer creatureWearsSharedBody). Each: a torso fuller at the chest, a head with its face on a flat front, upper arms rounded
// at the shoulder, forearms narrowing to the wrist over a rounded fist, thighs, shins standing on a boot; and what more
// it has shaped by what it is: a hood with the face sunk inside it, a nose, a brow, a snout, horns, ears, a mane, a
// tail, spikes, a beard, a skirt, a sash, a belt, glowing eyes and souls. A look's own pieces ("v_": a hat, a quiver, a
// parrot, a flag) are rounded pieces; its growths (moss, flowers, mushrooms, rags) are set on the shaped surface.
// Profiles run along each part's box from its low end (t 0) to its high end (t 1).
#include "assets/creature_lowpoly_monsters.h"
#include "assets/creature_lowpoly_kit.h"
#include <cmath>
#include <algorithm>

namespace dq::lpc::mon {
namespace {

void torso(Part& P) {   // fuller at the chest, narrower at the waist and the shoulders' top
  const vec3 h = half(P);
  Loft L = sm::loftOf(1, {{0, 0.9f, 0.92f}, {0.3f, 0.92f, 0.95f}, {0.75f, 1.0f, 1.0f}, {1, 0.92f, 0.9f}}, std::min(2.5f, h.x * 0.3f), std::min(2.2f, h.z * 0.38f));
  L.dome[1] = 0.3f;
  P.loft(L);
}
void upperArm(Part& P) {   // rounded over the shoulder (its top, at the pivot), a little narrower to the elbow
  const vec3 h = half(P);
  const bool down = std::fabs(P.mn.y) > std::fabs(P.mx.y);
  std::vector<Key> K = {{0, 0.92f, 0.92f}, {0.6f, 1, 1}, {1, 0.96f, 0.96f}};
  Loft L = sm::loftOf(1, down ? K : sm::flipped(K), h.x * 0.4f, h.z * 0.4f);
  L.dome[down ? 1 : 0] = std::min(h.x, h.z) * 0.5f; L.dome[down ? 0 : 1] = 0.15f;
  P.loft(L);
}
void forearm(Part& P) {    // narrowing to the wrist, a rounded fist at its end
  const vec3 h = half(P);
  const bool down = std::fabs(P.mn.y) > std::fabs(P.mx.y);
  std::vector<Key> K = {{0, 0.9f, 0.9f}, {0.12f, 0.8f, 0.8f}, {0.25f, 0.86f, 0.86f}, {0.8f, 0.96f, 0.96f}, {1, 0.94f, 0.94f}};
  Loft L = sm::loftOf(1, down ? K : sm::flipped(K), h.x * 0.4f, h.z * 0.4f);
  L.dome[down ? 0 : 1] = std::min(h.x, h.z) * 0.4f;
  P.loft(L);
}
void thigh(Part& P) {
  const vec3 h = half(P);
  const bool down = std::fabs(P.mn.y) > std::fabs(P.mx.y);
  std::vector<Key> K = {{0, 0.9f, 0.9f}, {0.7f, 1, 1}, {1, 1, 1}};
  P.loft(sm::loftOf(1, down ? K : sm::flipped(K), h.x * 0.36f, h.z * 0.36f));
}
void shin(Part& P) {        // standing flat on a boot, its toe a little forward
  const vec3 h = half(P);
  Loft L = sm::loftOf(1, {{0, 1.0f, 1.08f, 0, -0.18f * h.z}, {0.12f, 0.98f, 1.04f, 0, -0.14f * h.z}, {0.26f, 0.86f, 0.86f}, {1, 0.93f, 0.93f}}, h.x * 0.36f, h.z * 0.36f);
  P.loft(L);
}
// a hood over the head: closed, its front sunk deep so the face inside shows, a lining down its sides
void hood(Part& P) {
  const vec3 h = half(P);
  Loft L = sm::loftOf(2, {{0, 1, 1}, {0.2f, 1.02f, 1.02f, 0, 0, 0.94f}, {1, 0.92f, 0.9f, 0, 0, 0.9f}}, h.x * 0.22f, h.y * 0.22f);
  L.dome[0] = -std::min(2.6f, h.z * 0.6f); L.dome[1] = 0.5f;
  P.loft(L);
}
void flare(Part& P, float k) {   // a skirt or a kilt, wider to its hem
  const vec3 h = half(P);
  Loft L = sm::loftOf(1, {{0, k, k}, {1, 0.97f, 0.97f}}, h.x * 0.3f, h.z * 0.35f);
  P.loft(L);
}
void band(Part& P) { Lump s; s.bev = 0.3f; s.ends = 0.95f; s.dome = 0.05f; lump(P, s); }   // a belt, a sash, a pad, a strap
void piece(Part& P) { Lump s; s.bev = 0.35f; s.ends = 0.88f; s.dome = 0.15f; lump(P, s); }  // anything else: a rounded piece

void shapeBiped(Build& B) {
  for (const RigPart& r : B.M.parts) {
    if (r.vox.is_object() || r.vox.is_array() || !r.item.empty()) continue;
    const std::string& n = r.name;
    if (B.isShaped(B.M.find(n))) continue;   // (shaped already: a lean body's limbs, shapeLean)
    if (starts(n, "v_g") || starts(n, "v_f") || starts(n, "v_c") || starts(n, "v_drape")) continue;   // (growths: last, on the shaped surface)
    Part* P = B.part(n);
    if (!P) continue;
    const std::string& role = r.role;
    const vec3 h = half(*P);
    const float thin = std::min({h.x, h.y, h.z});
    if (n == "body" || role == "body") torso(*P);
    else if (n == "head" || role == "head") faceLump(*P, 0.3f, 0.92f, 0.6f);
    else if (role == "armR" || role == "armL") upperArm(*P);
    else if (role == "foreR" || role == "foreL") forearm(*P);
    else if (role == "legR" || role == "legL") thigh(*P);
    else if (role == "shinR" || role == "shinL") shin(*P);
    else if (starts(n, "hood") && n.size() == 4) hood(*P);
    else if (starts(n, "eye") || n == "souls") tile(*P, vec3(0, 0, -1), 0.3f, r.glow || r.unlit ? 1 : 0);   // (glowing ones cut to their eyes)
    else if (n == "skirt") flare(*P, 1.16f);
    else if (n == "kilt") flare(*P, 1.06f);
    else if (n == "herbs") sheet(*P, 0.2f);
    else if (n == "snout") faceLump(*P, 0.35f, 0.95f, 0.2f);
    else if (n == "nose") { Lump s; s.bev = 0.45f; s.ends = 0.8f; s.dome = 0.3f; lump(*P, s); }
    else if (starts(n, "horn") || starts(n, "tip") || starts(n, "v_lhorn") || starts(n, "spike") || n == "crest") spike(*P, 0.15f);
    else if (starts(n, "ear")) ear(*P, {0.3f, 0.8f, 0.32f});
    else if (n == "mane") { Gen g; g.bev = 0.42f; g.ends = 0.82f; g.puff = 0.3f; generic(*P, g); }
    else if (n == "tail" || starts(n, "tendril")) spike(*P, 0.35f);
    else if (n == "beard") spike(*P, 0.4f);
    else if (n == "cap") { Loft L = sm::loftOf(1, {{0, 1, 1}, {0.35f, 0.98f, 0.98f}, {1, 0.55f, 0.55f}}, h.x * 0.4f, h.z * 0.4f); L.dome[1] = h.y * 0.4f; L.dome[0] = -h.y * 0.3f; P->loft(L); }
    else if (thin < 0.6f && (starts(n, "sash") || starts(n, "belt") || starts(n, "v_band") || starts(n, "v_strap") || starts(n, "loin"))) band(*P);
    else if (starts(n, "sash") || starts(n, "belt") || starts(n, "waist") || starts(n, "shoulders") || starts(n, "pad") || starts(n, "v_band") || starts(n, "v_strap")) band(*P);
    else piece(*P);
  }
  growths(B);
}

// ---- a lean body, jointed (the enderman; the imported bosses on the kit): a torso narrowing from its shoulders to a
// small waist, a skull of a head narrower at the jaw, upper arms from a round shoulder to a knob of an elbow, forearms
// thinning to a wrist over a long flat hand, thighs swelling below the hip to a knee, shins thinning to an ankle over a
// foot pointing forward. Profiles from the limb's low end (t 0) up.
struct Lean { float waist = 0.62f, hand = 1.25f, foot = 2.0f, skull = 0.8f, chest = 1.0f; };
Loft limbLoft(const Part& P, std::vector<Key> K, float bev) {   // (a limb hanging down from its pivot, or standing up from it)
  const vec3 h = half(P);
  const bool down = std::fabs(P.mn.y) > std::fabs(P.mx.y);
  return sm::loftOf(1, down ? K : sm::flipped(K), std::max(0.12f, h.x * bev), std::max(0.12f, h.z * bev));
}
void leanTorso(Part& P, const Lean& s) {
  const vec3 h = half(P);
  Loft L = sm::loftOf(1, {{0, s.waist + 0.1f, 0.82f}, {0.28f, s.waist, 0.8f}, {0.62f, 0.92f * s.chest, 1.0f}, {0.86f, 1.0f, 1.0f, 0, 0}, {1, 0.78f, 0.74f}},
                      std::min(2.4f, h.x * 0.34f), std::min(2.0f, h.z * 0.42f));
  L.dome[1] = 0.35f; L.dome[0] = 0.2f;
  P.loft(L);
}
void leanHead(Part& P, const Lean& s) {   // its front a flat plane for its face, the jaw narrower under the cheeks, the back of the skull domed
  Lump l; l.axis = 2; l.bev = 0.3f; l.round = 1; l.ends = 0.9f; l.dome = 0.45f; l.flat[0] = true; l.wBot = s.skull;
  lump(P, l);
}
void leanUpperArm(Part& P) { Loft L = limbLoft(P, {{0, 0.78f, 0.78f}, {0.12f, 0.7f, 0.7f}, {0.55f, 0.86f, 0.9f}, {0.9f, 1.08f, 1.05f}, {1, 0.9f, 0.9f}}, 0.42f); L.dome[0] = 0.25f; L.dome[1] = 0.5f; P.loft(L); }
void leanForearm(Part& P, const Lean& s) {   // the hand: flat across, longer than the wrist is wide
  Loft L = limbLoft(P, {{0, 0.62f, s.hand * 0.55f}, {0.07f, 0.9f, s.hand}, {0.17f, 0.58f, 0.62f}, {0.24f, 0.6f, 0.6f}, {0.78f, 0.84f, 0.86f}, {1, 0.8f, 0.8f}}, 0.4f);
  L.dome[0] = 0.2f; L.dome[1] = 0.25f;
  P.loft(L);
}
void leanThigh(Part& P) { Loft L = limbLoft(P, {{0, 0.86f, 0.9f}, {0.1f, 0.94f, 0.98f}, {0.3f, 0.78f, 0.8f}, {0.8f, 1.02f, 1.05f}, {1, 0.96f, 0.96f}}, 0.4f); L.dome[0] = 0.25f; L.dome[1] = 0.3f; P.loft(L); }
void leanShin(Part& P, const Lean& s) {   // its foot pointing forward along the ground, flat under
  const vec3 h = half(P);
  const float f = s.foot;
  Loft L = limbLoft(P, {{0, 1.05f, f, 0, -(f - 1) * h.z * 0.9f}, {0.05f, 0.95f, f * 0.8f, 0, -(f - 1) * h.z * 0.6f}, {0.13f, 0.6f, 0.62f}, {0.82f, 0.86f, 0.88f}, {1, 0.92f, 0.95f}}, 0.38f);
  L.dome[1] = 0.25f;
  P.loft(L);
}
void shapeLean(Build& B, const Lean& s) {
  for (const RigPart& r : B.M.parts) {
    if (r.vox.is_object() || r.vox.is_array() || !r.item.empty()) continue;
    const std::string& n = r.name, &role = r.role;
    if (n != "body" && n != "head" && role != "armR" && role != "armL" && role != "foreR" && role != "foreL" && role != "legR" && role != "legL" && role != "shinR" && role != "shinL") continue;
    Part* P = B.part(n);
    if (!P) continue;
    if (n == "body") leanTorso(*P, s);
    else if (n == "head") leanHead(*P, s);
    else if (role == "armR" || role == "armL") leanUpperArm(*P);
    else if (role == "foreR" || role == "foreL") leanForearm(*P, s);
    else if (role == "legR" || role == "legL") leanThigh(*P);
    else leanShin(*P, s);
  }
  if (Part* P = B.part("jaw")) { Loft L = sm::loftOf(1, {{0, 0.7f, 0.78f}, {0.6f, 0.95f, 0.95f}, {1, 1, 1}}, half(*P).x * 0.3f, half(*P).z * 0.3f); L.dome[0] = 0.3f; P->loft(L); }
  shapeBiped(B);   // (the rest as any two-legged one's: its eyes, a hood, a skirt, a beard, a crown...)
}
void shapeEnderman(Build& B) { Lean s; s.waist = 0.56f; s.hand = 1.35f; s.foot = 2.2f; s.skull = 0.74f; shapeLean(B, s); }
// the imported bosses' and spirits' bodies on the kit (tools/port/home_beasts.py): a person's build, lean
void shapeHumanoid(Build& B) { Lean s; s.waist = 0.74f; s.hand = 1.12f; s.foot = 1.45f; s.skull = 0.84f; shapeLean(B, s); }

} // namespace

// budgets: the whole creature, every part built, in every look of it (a look's own pieces count: a scout's quiver, a
// pirate's parrot, a golem's growths), about 10% over the most of any look of it now. For scale: the low-poly character
// body is about 2,000 with a plain skin.
void bipedSpecies(std::vector<Species>& out) {
  const std::pair<const char*, size_t> kinds[] = {
    {"iron_golem", 2700}, {"frost_golem", 2310}, {"moss_golem", 2850}, {"sandstone_golem", 2260}, {"savanna_golem", 2420}, {"cinder_golem", 1180},
    {"witch", 1640}, {"warlock", 1500}, {"hollow_archmage", 1380}, {"raider", 2220}, {"ogre", 1840}, {"minotaur", 2000},
    {"werewolf", 2470}, {"naga", 1420}, {"warden", 1320}, {"giant", 1060}, {"rot_king", 1060}, {"fire_minion", 1060}, {"sun_spirit", 1060},
    {"valkyrie", 1620}, {"scarecrow", 1890}, {"snow_sentry", 530}};
  for (auto& [k, n] : kinds) {
    Species s = sm::on("biped", k, n, shapeBiped);
    s.prefix = std::string(k) == "iron_golem";   // (its looks are models of their own: iron_golem_copper...)
    out.push_back(s);
  }
  out.push_back(sm::on("biped", "enderman", 1700, shapeEnderman));    // (lean, long-limbed: its crystal and end-stone looks too)
  out.push_back(sm::on("biped", "humanoid", 2600, shapeHumanoid));    // (a kit body's plan only: the bosses on the kit)
}

} // namespace dq::lpc::mon
