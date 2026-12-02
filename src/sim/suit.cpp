// sim/suit.cpp — see suit.h
#include "sim/suit.h"
#include "sim/gear_stats.h"
#include "sim/crafting.h"
#include "sim/rooms.h"
#include "gen/space_bodies.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/content.h"
#include "core/registry.h"
#include "world/world.h"
#include "world/dims.h"

#include <unordered_map>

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
  // the suit's modules (the suit piece's sockets)
  if (p.suit.size() > 1 && !p.suit[1].empty()) {
    float airMul = 1;
    for (const std::string& k : suitModsOf(p.suit[1])) {
      const ItemDef* m = reg().item(k);
      if (!m || !m->props.contains("suitModule") || !m->props["suitModule"].is_object()) continue;
      const json& e = m->props["suitModule"];
      S.mods.push_back(k);
      airMul += e.value("air", 0.f);
      if (S.warmLo > -1e8f) S.warmLo -= e.value("cold", 0.f);
      if (S.warmHi < 1e8f) S.warmHi += e.value("heat", 0.f);
      S.rad += e.value("rad", 0); S.fall = std::min(0.9f, S.fall + e.value("fall", 0.f));
      S.signal |= e.value("signal", false); S.gel |= e.value("gel", false); S.spores |= e.value("spores", false);
    }
    S.airMax *= airMul;
  }
  return S;
}

std::vector<std::string> suitModsOf(const ItemStack& piece) {
  std::vector<std::string> v;
  if (piece.tag.is_object() && piece.tag.contains("mods") && piece.tag["mods"].is_array())
    for (const json& m : piece.tag["mods"]) if (m.is_string()) v.push_back(m.get<std::string>());
  return v;
}

const char* placeAirName(PlaceAir a) {
  switch (a) { case PlaceAir::Breathable: return "breathable"; case PlaceAir::Thin: return "thin"; case PlaceAir::None: return "none"; case PlaceAir::Poison: return "poison"; }
  return "?";
}

PlaceAir placeAir(Level& lv, const Player& p) {
  if (const BodyCard* body = bodyOfRealm(p.realm)) {   // another world: its own air, unless a sealed room's life support unit keeps it in
    if (body->air != "breathable" && inLifeSupportedRoom(lv.world(p.realm), ivec3(ifloor(p.pos.x), ifloor(p.pos.y + p.eye), ifloor(p.pos.z)))) return PlaceAir::Breathable;
    return body->air == "thin" ? PlaceAir::Thin : body->air == "none" ? PlaceAir::None : body->air == "poison" ? PlaceAir::Poison : PlaceAir::Breathable;
  }
  if (p.realm != REALM_SHIP && !isStationRealm(p.realm)) return PlaceAir::Breathable;   // (the home world and its side realms breathe; other worlds will say)
  // aboard the ship: its life support keeps the air in its sealed hull; out past it, open space
  const World& w = lv.world(p.realm);
  const ivec3 head(ifloor(p.pos.x), ifloor(p.pos.y + p.eye), ifloor(p.pos.z));
  return inSealedRoom(w, head) ? PlaceAir::Breathable : PlaceAir::None;
}

float placeGravity(Level& lv, const Player& p) {
  if (const BodyCard* body = bodyOfRealm(p.realm)) return body->gravity;
  if (p.realm != REALM_SHIP && !isStationRealm(p.realm)) return 1.f;
  const World& w = lv.world(p.realm);
  const ivec3 head(ifloor(p.pos.x), ifloor(p.pos.y + p.eye), ifloor(p.pos.z));
  return inSealedRoom(w, head) ? 1.f : 0.f;
}

PackInfo packOf(const Player& p) {
  PackInfo k;
  if (p.cape.empty() || p.cape[0].empty()) return k;
  const ItemDef* d = reg().item(p.cape[0].id);
  if (!d || !d->props.contains("pack") || !d->props["pack"].is_object()) return k;
  const json& j = d->props["pack"];
  k.item = d->key; k.kind = j.value("kind", std::string());
  k.tank = j.value("tank", 20.f);
  k.flight = j.value("flight", std::string(k.kind == "jet" ? "suit_jet" : "suit_thruster"));
  Bags b{const_cast<std::vector<ItemStack>*>(&p.inv), nullptr};
  k.canisters = b.count("pack_canister");
  return k;
}

PlaceClimate placeClimate(Level& lv, const Player& p) {
  PlaceClimate c;
  if (p.realm == REALM_SHIP || isStationRealm(p.realm)) {   // the ship (the waystation): warm in its sealed rooms; open space round the home world cold
    if (placeGravity(lv, p) > 0) return c;
    c.temp = -20; c.harmless = false; return c;
  }
  const BodyCard* body = bodyOfRealm(p.realm);
  if (!body) return c;
  if (inLifeSupportedRoom(lv.world(p.realm), ivec3(ifloor(p.pos.x), ifloor(p.pos.y + p.eye), ifloor(p.pos.z)))) return c;   // (a base's sealed room: warm, shielded)
  int stormKind = 0; const float storm = bodyStorm(*body, lv.info.seed, lv.info.day, lv.info.time, stormKind);   // (a blizzard: colder out in it)
  c.harmless = false;
  const World& w = lv.world(p.realm);
  const ivec3 head(ifloor(p.pos.x), ifloor(p.pos.y + p.eye), ifloor(p.pos.z));
  const int sky = w.getLight(head.x, head.y, head.z) >> 4;
  // its own sun: the day as the sky draws it (render/sky.cpp)
  const float t = (float)std::fmod(((double)lv.info.day * DAY_LEN + lv.info.time) / ((double)DAY_LEN * std::max(0.05f, body->dayDays)), 1.0);
  const float sunH = std::sin(t * TAU), dayF = std::clamp((sunH + 0.1f) / 0.4f, 0.f, 1.f);
  c.temp = body->tempNight + (body->tempDay - body->tempNight) * dayF;
  c.rad = sky >= 9 ? body->rad : 0;   // (rock over you shields you)
  if (sky < 4) c.temp = body->tempDeep;   // deep under the rock
  if (body->land.contains("caps") && std::abs(ifloor(p.pos.z)) >= body->land["caps"].value("from", 1 << 30)) c.temp = std::min(c.temp, body->tempCaps);
  if (stormKind == 2 && sky >= 9) c.temp -= 25 * storm;   // (out in a blizzard)
  return c;
}

static std::unordered_map<u32, double> gelT;   // (the med-gel's clock, by player)
float suitHazards(Level& lv, Player& p, float dt) {
  if (p.creative() || p.dead) { p.exposure = 0; return 0; }
  PlaceClimate c = placeClimate(lv, p);
  // beside lava on another world: its heat (a look round every half second)
  static thread_local std::unordered_map<u32, bool> nearLava;
  if (!c.harmless && (p.hazardT -= dt) <= 0) {
    p.hazardT = 0.5f;
    const World& w = lv.world(p.realm);
    bool hot = false;
    const BlockId lava = reg().blockId("lava");
    for (int dy = -2; dy <= 2 && !hot; dy++) for (int dz = -4; dz <= 4 && !hot; dz++) for (int dx = -4; dx <= 4 && !hot; dx++)
      if (w.getBlock(ifloor(p.pos.x) + dx, ifloor(p.pos.y) + dy, ifloor(p.pos.z) + dz) == lava) hot = true;
    nearLava[p.id] = hot;
  }
  if (!c.harmless) if (const BodyCard* body = bodyOfRealm(p.realm); body && nearLava[p.id]) c.temp = std::max(c.temp, body->tempLava);
  const SuitStats S = suitOf(p);
  float lo, hi; warmthRange(p, lo, hi);   // (the suit, or your clothes: sim/gear_stats.h)
  const float out = c.harmless ? 0.f : std::max(0.f, c.temp - hi) + std::max(0.f, lo - c.temp);
  const float before = p.exposure;
  if (out > 0) p.exposure = std::min(100.f, p.exposure + out / 10.f * dt);
  else p.exposure = std::max(0.f, p.exposure - 20.f * dt);
  if (before < 50 && p.exposure >= 50) sfxUi(lv, p, "suit_chime");
  if (p.exposure >= 100 && c.temp < lo) p.slow = std::max(p.slow, 0.3f);   // (the cold slows you)
  // radiation: what the suit doesn't stop
  const int through = std::max(0, c.rad - S.rad);
  const int heartsBefore = (int)(p.dose / 30);
  if (through > 0) p.dose += through * dt;
  else p.dose = std::max(0.f, p.dose - dt / 60.f);
  if ((int)(p.dose / 30) > heartsBefore && heartsBefore < 5) { p.recalcMax(); sfxUi(lv, p, "suit_empty"); }
  const float harm = p.exposure >= 100 ? p.maxHp * 0.05f * dt : 0.f;
  // the med-gel module: while cold, heat or radiation is getting at you, a little healed back every 8 seconds
  if ((harm > 0 || out > 0 || p.dose > 0) && !c.harmless && suitOf(p).gel) {
    double& t = gelT[p.id]; t += dt;
    if (t >= 8) { t = 0; if (p.hp < p.maxHp) { p.hp = std::min((float)p.maxHp, p.hp + 1.f); lv.fx->particles("heart", p.pos + vec3(0, 1.8f, 0), 1); } }
  }
  return harm;
}

bool suitBreathe(Level& lv, Player& p, float dt, bool eyesUnderWater) {
  const SuitStats S = suitOf(p);
  PlaceAir here = p.creative() || p.dead ? PlaceAir::Breathable : placeAir(lv, p);
  if (here == PlaceAir::Poison && suitOf(p).spores) here = PlaceAir::Thin;   // (the spore filter)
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
