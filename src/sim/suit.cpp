// sim/suit.cpp — see suit.h
#include "sim/suit.h"
#include "sim/rooms.h"
#include "gen/space_bodies.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/content.h"
#include "core/registry.h"
#include "world/world.h"
#include "world/dims.h"

namespace dq {

SuitStats suitOf(const Player& p) {
  SuitStats S;
  for (size_t i = 0; i < p.suit.size() && i < 3; i++) {
    if (p.suit[i].empty()) continue;
    const ItemDef* d = reg().item(p.suit[i].id);
    if (!d || !d->props.contains("suit") || !d->props["suit"].is_object()) continue;
    const json& s = d->props["suit"];
    S.def += s.value("def", 0.f);
    if (i == 0) S.airMax = s.value("air", 0.f);
    if (i == 1) {
      S.seal = s.value("seal", false); S.warmLo = s.value("warmLo", -1e9f); S.warmHi = s.value("warmHi", 1e9f);
      S.rad = s.value("rad", 0); S.pressure = s.value("pressure", 0); S.energy = s.value("energy", 0.f); S.sockets = s.value("sockets", 0);
      S.mk = s.value("mk", 0);
    }
    if (i == 2) { S.grip = s.value("grip", false); S.mag = s.value("mag", false); S.fall = s.value("fall", 0.f); }
  }
  return S;
}

const char* placeAirName(PlaceAir a) {
  switch (a) { case PlaceAir::Breathable: return "breathable"; case PlaceAir::Thin: return "thin"; case PlaceAir::None: return "none"; case PlaceAir::Poison: return "poison"; }
  return "?";
}

PlaceAir placeAir(Level& lv, const Player& p) {
  if (const BodyCard* body = bodyOfRealm(p.realm)) {   // another world: its own air (a sealed room holds none of its own yet: life support to come)
    return body->air == "thin" ? PlaceAir::Thin : body->air == "none" ? PlaceAir::None : body->air == "poison" ? PlaceAir::Poison : PlaceAir::Breathable;
  }
  if (p.realm != REALM_SHIP) return PlaceAir::Breathable;   // (the home world and its side realms breathe; other worlds will say)
  // aboard the ship: its life support keeps the air in its sealed hull; out past it, open space
  const World& w = lv.world(p.realm);
  const ivec3 head(ifloor(p.pos.x), ifloor(p.pos.y + p.eye), ifloor(p.pos.z));
  return inSealedRoom(w, head) ? PlaceAir::Breathable : PlaceAir::None;
}

float placeGravity(Level& lv, const Player& p) {
  if (const BodyCard* body = bodyOfRealm(p.realm)) return body->gravity;
  if (p.realm != REALM_SHIP) return 1.f;
  const World& w = lv.world(p.realm);
  const ivec3 head(ifloor(p.pos.x), ifloor(p.pos.y + p.eye), ifloor(p.pos.z));
  return inSealedRoom(w, head) ? 1.f : 0.f;
}

bool suitBreathe(Level& lv, Player& p, float dt, bool eyesUnderWater) {
  const SuitStats S = suitOf(p);
  const PlaceAir here = p.creative() || p.dead ? PlaceAir::Breathable : placeAir(lv, p);
  const bool noAir = eyesUnderWater || here != PlaceAir::Breathable;
  if (S.airMax <= 0) { p.visorDown = false; p.visorT = 0; return noAir && !p.creative() && !p.dead; }   // (no helmet: the tank keeps what it had)
  if (p.suitTank < 0) p.suitTank = S.airMax;   // (a helmet just put on: full)
  p.suitTank = std::min(p.suitTank, S.airMax);
  // the visor: down at once when the air goes bad, up once there's been good air for half a second (no flicker in a doorway)
  if (noAir) {
    p.visorT = 0;
    if (!p.visorDown) { p.visorDown = true; sfxUi(lv, p, "visor_close"); }
  } else if (p.visorDown && (p.visorT += dt) >= 0.5f) { p.visorDown = false; sfxUi(lv, p, "visor_open"); }
  if (!noAir || p.creative() || p.dead) {   // good air: the tank fills, a quarter of it a second
    p.suitTank = std::min(S.airMax, p.suitTank + S.airMax * 0.25f * dt);
    p.suitWarn = 0;
    return false;
  }
  if (p.suitTank <= 0) return true;   // nothing in the tank: your own breath
  const float use = (here == PlaceAir::Thin ? 0.25f : 1.f) * (S.seal || eyesUnderWater ? 1.f : 2.f);
  const float before = p.suitTank;
  p.suitTank = std::max(0.f, p.suitTank - dt * use);
  // the warnings: a soft chime at half; at a quarter one every four seconds; empty, a last one
  const float half = S.airMax * 0.5f, quarter = S.airMax * 0.25f;
  if (before > half && p.suitTank <= half) sfxUi(lv, p, "suit_chime");
  if (p.suitTank <= quarter && p.suitTank > 0) { if ((p.suitWarn -= dt) <= 0) { p.suitWarn = 4; sfxUi(lv, p, "suit_chime"); } }
  if (before > 0 && p.suitTank <= 0) sfxUi(lv, p, "suit_empty");
  return false;
}

} // namespace dq
