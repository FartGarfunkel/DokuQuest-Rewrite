// assets/ship_parts/turrets.cpp — the turret family (mounts on a spine module's roof or under its belly): a fixed ring on
// an octagonal foot, a head that traverses on it and barrels that elevate in the head. Two moving parts each
// (families.h): landed the turret is parked (its head turned to `park`, the barrels level in their rest); in flight it is
// readied: the head traverses to `aim` and the barrels rise `elev` degrees. (The barrels' one turn is their elevation and
// then the head's traverse made into one, about their trunnion on the traverse axis: mounts.h composeTurns.)
//   turret_twin     a chamfered head with a mantlet, twin barrels with muzzle brakes and glowing bores, a sight box
//   turret_cannon   a heavier wedge-fronted head, one long barrel in a shroud, a slotted brake
//   turret_rotary   a round head between two drum magazines, a cluster of six barrels in clamp rings
//   params: at, park (degrees from the bow, landed), aim (in flight), elev (degrees, in flight), len (the barrels' length
//   past the head), glow ("amber", "azure" or "red": the bores)
#include "assets/ship_parts/mounts.h"

namespace dq::hull {
namespace {

float rad(float deg) { return deg * PI / 180.f; }

enum Style { TWIN, CANNON, ROTARY };

int glowOf(const PartCtx& c, int def) {
  const std::string g = c.p.value("glow", std::string());
  return g == "amber" ? M_GLOW_AMBER : g == "azure" ? M_GLOW_AZURE : g == "red" ? M_NAV_RED : def;
}

// a barrel along d from p, L long, radius r: a sleeve, the tube, a brake at the muzzle, its bore glowing
void barrel(Builder& b, vec3 p, vec3 d, vec3 up, float L, float r, int glow, bool brake) {
  const int n = b.detail ? 8 : 5;
  if (!b.detail) { b.drum(p, d, up, n, {{0.f, r, M_DARK}, {L, r * 0.8f, M_MID}}, M_DARK, M_DARK, PI / n); return; }
  std::vector<Builder::St> S = {{0.f, r * 1.3f, M_DARK}, {L * 0.28f, r * 1.3f, M_MID_B}, {L * 0.28f, r * 0.82f, M_DARK}, {L * 0.32f, r * 0.82f, M_RIM_MID}, {L * 0.32f, r * 0.75f, M_RIM_MID},
                                {L - (brake ? 0.26f : 0.08f), r * 0.75f, M_MID}};
  if (brake) { S.push_back({L - 0.26f, r * 1.15f, M_RIM_DARK}); S.push_back({L - 0.14f, r * 1.15f, M_DARK}); S.push_back({L - 0.14f, r * 0.9f, M_DARK}); S.push_back({L - 0.1f, r * 0.9f, M_DARK}); S.push_back({L - 0.1f, r * 1.15f, M_DARK}); S.push_back({L, r * 1.15f, M_RIM_DARK}); }
  else { S.push_back({L - 0.08f, r * 0.95f, M_RIM_MID}); S.push_back({L, r * 0.95f, M_RIM_MID}); }
  S.push_back({L, r * 0.5f, M_DARK}); S.push_back({L - 0.1f, r * 0.5f, glow});   // (the bore, glowing down it)
  b.drum(p, d, up, n, S, M_DARK, glow, PI / n);
}

void turret(Builder& b, PartCtx& c, Style st) {
  const MountFrame F = mountFrame(c);
  const float park = rad(c.num("park", 180.f)), aim = rad(c.num("aim", 0.f)), elev = rad(c.num("elev", 12.f));
  const float L = c.num("len", st == CANNON ? 1.5f : st == ROTARY ? 1.0f : 1.2f);
  const int glow = glowOf(c, st == ROTARY ? M_GLOW_AMBER : M_GLOW_AZURE);
  auto heading = [&](float th) { return glm::normalize(-F.a * std::cos(th) + F.w * std::sin(th)); };
  const vec3 hp = heading(park), across = glm::normalize(glm::cross(F.n, hp));   // (parked: the head looks along hp)
  // the fixed foot and ring
  plinth(b, F, 0.66f, 0.18f);
  const float ringTop = 0.34f;
  b.drum(F.at(0, 0, 0.18f), F.n, F.a, b.detail ? 12 : 6, {{0.f, 0.56f, M_MID}, {ringTop - 0.18f - 0.05f, 0.54f, M_MID}, {ringTop - 0.18f, 0.5f, M_RIM_LIGHT}}, -1, M_DARK, PI / 12);
  if (b.detail) collar(b, F.at(0, 0, 0.18f), F.n, F.a, 12, 0.04f, 0.08f, 0.56f, 0.02f, M_GLOW_AMBER, M_DARK);
  const float hh = st == ROTARY ? 0.22f : st == CANNON ? 0.27f : 0.24f;   // (the head's half height)
  const vec3 trunnion = F.o + F.n * (ringTop + hh);
  // the moving parts (the far silhouette keeps the turret parked, as the body)
  const bool moving = b.detail;
  const u8 keep = b.part;
  const float trav = park - aim;   // (a turn about n by f takes heading th to th - f)
  if (moving) {
    Mover mh; mh.name = "turret_traverse"; mh.pivot = F.o; mh.axis = F.n; mh.angle = trav; mh.t0 = 0.f; mh.t1 = 0.45f;
    b.part = c.mover(mh);
  }
  // ---- the head
  if (st == ROTARY) {
    b.drum(F.o + F.n * ringTop, F.n, hp, b.detail ? 10 : 6, {{0.f, 0.42f, M_MID_B}, {hh * 1.4f, 0.4f, M_MID}, {2 * hh, 0.3f, M_RIM_MID}}, -1, M_DARK, PI / 10);
    for (float s : {-1.f, 1.f}) {   // the drum magazines either side, their ends lit amber in a ring
      const vec3 mc = trunnion + across * (s * 0.5f) - hp * 0.05f;
      b.drum(mc - across * (s * 0.12f), across * s, F.n, b.detail ? 10 : 6, {{0.f, 0.27f, M_DARK}, {0.04f, 0.3f, M_RIM_DARK}, {0.2f, 0.3f, M_DRUM}, {0.24f, 0.27f, M_RIM_MID}}, M_DARK, M_MID_B, PI / 10);
      if (b.detail) collar(b, mc - across * (s * 0.12f), across * s, F.n, 10, 0.245f, 0.25f, 0.06f, 0.1f, M_GLOW_AMBER, M_DARK);
    }
    platedBox(b, trunnion - hp * 0.52f - F.n * 0.06f, across, F.n, hp, vec3(0.22f, 0.15f, 0.14f), 0.04f, M_DARK, {M_PLATE_C}, FV | FNW);   // (the feed box behind)
  } else {
    const bool cannon = st == CANNON;
    const vec3 hc = trunnion + hp * (cannon ? 0.06f : 0.1f);
    platedBox(b, hc, across, F.n, hp, vec3(cannon ? 0.46f : 0.42f, hh, cannon ? 0.58f : 0.5f), cannon ? 0.15f : 0.11f, M_MID_B, {M_PLATE, M_LIGHT, M_PLATE_B, M_PLATE_D}, FU | FNU | FV);
    if (b.detail) {
      // the mantlet: a raised plate over the barrels' slot; a louvred vent at the back; the sight box
      const float hz = cannon ? 0.58f : 0.5f;
      b.cbox(hc + hp * (hz + 0.04f), across, F.n, hp, vec3(cannon ? 0.3f : 0.34f, hh * 0.72f, 0.05f), 0.04f, M_BRONZE, M_RIM_MID, true);
      vent(b, hc - hp * (hz + 0.005f) + across * 0.28f - F.n * (hh * 0.6f), -across, F.n, -hp, 0.56f, hh * 1.1f, M_LOUVRE);
      const vec3 sb = hc + across * ((cannon ? 0.46f : 0.42f) + 0.09f) + F.n * (hh * 0.35f) + hp * 0.1f;
      b.cbox(sb, across, F.n, hp, vec3(0.08f, 0.1f, 0.2f), 0.03f, M_DARK, M_DARK, true);
      b.quad(sb + hp * 0.201f + across * -0.05f + F.n * -0.05f, sb + hp * 0.201f + across * 0.05f + F.n * -0.05f, sb + hp * 0.201f + across * 0.05f + F.n * 0.05f, sb + hp * 0.201f + across * -0.05f + F.n * 0.05f, M_GLOW_GREEN, hp);
      b.stud(hc + F.n * hh - hp * 0.3f + across * 0.25f, F.n, hp, 0.05f, 0.05f, 0.06f, M_NAV_RED, 0.015f);
      b.plate1(hc + F.n * hh - hp * (0.3f * hz - 0.12f) - across * 0.18f, across, -hp, F.n, 0.36f, hz * 0.7f, M_LIGHT, 0.1f);   // (a raised pale hatch on its back)
      if (cannon) {   // the wedge's raked brow
        const float hw = 0.46f - 0.15f;
        b.quad(hc + hp * hz + F.n * hh - across * hw, hc + hp * hz + F.n * hh + across * hw, hc + hp * (hz - 0.3f) + F.n * (hh + 0.12f) + across * hw, hc + hp * (hz - 0.3f) + F.n * (hh + 0.12f) - across * hw, M_RIM_MID, hp + F.n);
        b.quad(hc + hp * (hz - 0.3f) + F.n * (hh + 0.12f) - across * hw, hc + hp * (hz - 0.3f) + F.n * (hh + 0.12f) + across * hw, hc - hp * (hz - 0.1f) + F.n * (hh + 0.12f) + across * hw, hc - hp * (hz - 0.1f) + F.n * (hh + 0.12f) - across * hw, M_MID, F.n);
        b.quad(hc - hp * (hz - 0.1f) + F.n * (hh + 0.12f) - across * hw, hc - hp * (hz - 0.1f) + F.n * (hh + 0.12f) + across * hw, hc - hp * hz + F.n * hh + across * hw, hc - hp * hz + F.n * hh - across * hw, M_DARK, -hp + F.n);
        for (float s : {-1.f, 1.f}) b.poly({hc + hp * hz + F.n * hh + across * (s * hw), hc + hp * (hz - 0.3f) + F.n * (hh + 0.12f) + across * (s * hw), hc - hp * (hz - 0.1f) + F.n * (hh + 0.12f) + across * (s * hw), hc - hp * hz + F.n * hh + across * (s * hw)}, M_DARK, across * s);
      }
    }
  }
  // ---- the barrels (their own moving part: the elevation and the traverse in one turn about the trunnion)
  if (moving) {
    vec3 ax; float an;
    composeTurns(glm::cross(hp, F.n), elev, F.n, trav, ax, an);
    Mover mb; mb.name = "turret_elevation"; mb.pivot = trunnion; mb.axis = ax; mb.angle = an; mb.t0 = 0.f; mb.t1 = 0.45f;
    b.part = c.mover(mb);
  }
  if (st == TWIN) {
    b.drum(trunnion - across * 0.32f, across, F.n, b.detail ? 8 : 5, {{0.f, 0.12f, M_DARK}, {0.64f, 0.12f, M_RIM_MID}}, M_DARK, M_DARK, PI / 8);   // (the trunnion)
    for (float s : {-1.f, 1.f}) barrel(b, trunnion + across * (s * 0.16f) + hp * 0.5f, hp, F.n, L, 0.095f, glow, true);
  } else if (st == CANNON) {
    b.drum(trunnion - across * 0.25f, across, F.n, b.detail ? 8 : 5, {{0.f, 0.15f, M_DARK}, {0.5f, 0.15f, M_RIM_MID}}, M_DARK, M_DARK, PI / 8);
    barrel(b, trunnion + hp * 0.55f, hp, F.n, L, 0.13f, glow, true);
    if (b.detail) platedBox(b, trunnion + hp * (0.55f + L * 0.18f), across, F.n, hp, vec3(0.17f, 0.15f, L * 0.18f + 0.05f), 0.05f, M_MID_B, {M_PLATE_C}, FV | FU | FNU);   // (the shroud)
  } else {
    b.drum(trunnion - hp * 0.1f, hp, F.n, b.detail ? 8 : 5, {{0.f, 0.2f, M_DARK}, {0.35f, 0.2f, M_MID}, {0.35f, 0.14f, M_DARK}}, M_DARK, M_DARK, PI / 8);   // (the cluster's breech)
    const vec3 p0 = trunnion + hp * 0.25f;
    for (int k = 0; k < (b.detail ? 6 : 3); k++) {
      const float t = TAU * k / (b.detail ? 6.f : 3.f);
      const vec3 o = (F.n * std::cos(t) + across * std::sin(t)) * 0.09f;
      b.drum(p0 + o, hp, F.n, b.detail ? 6 : 4, {{0.f, 0.04f, M_MID}, {L, 0.04f, M_MID}, {L, 0.022f, M_DARK}, {L - 0.08f, 0.022f, glow}}, M_DARK, glow, 0.f);
    }
    if (b.detail) for (float t : {L * 0.35f, L * 0.8f}) b.drum(p0 + hp * t, hp, F.n, 8, {{0.f, 0.15f, M_RIM_DARK}, {0.07f, 0.15f, M_RIM_DARK}}, M_DARK, M_DARK, PI / 8);
  }
  b.part = keep;
}

void turretTwin(Builder& b, PartCtx& c) { turret(b, c, TWIN); }
void turretCannon(Builder& b, PartCtx& c) { turret(b, c, CANNON); }
void turretRotary(Builder& b, PartCtx& c) { turret(b, c, ROTARY); }

} // namespace

void registerTurretParts() {
  registerMountBuilder("turret_twin", turretTwin, 1.4f);
  registerMountBuilder("turret_cannon", turretCannon, 1.4f);
  registerMountBuilder("turret_rotary", turretRotary, 1.4f);
}

} // namespace dq::hull
