// sim/suit.cpp — see suit.h
#include "sim/settlements.h"
#include "sim/ship_fly.h"
#include "sim/visitor_ships.h"
#include "gen/derelict_realm.h"
#include "gen/asteroids.h"
#include "sim/suit.h"
#include "sim/air_lines.h"
#include "sim/gear_stats.h"
#include "sim/tech.h"
#include "sim/rooms.h"
#include "sim/ship_builder.h"
#include "gen/ship_shell.h"
#include "gen/ship_realm.h"
#include <unordered_set>
#include "gen/space_bodies.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/content.h"
#include "core/registry.h"
#include "world/world.h"
#include "world/dims.h"

#include <unordered_map>

#include "core/tech_modules.h"

namespace dq {

SuitStats suitOf(const Player& p) {
  SuitStats S;
  for (size_t i = 0; i < p.suit.size() && i < 3; i++) {
    if (p.suit[i].empty()) continue;
    const ItemDef* d = reg().item(p.suit[i].id);
    if (!d || !d->props.contains("suit") || !d->props["suit"].is_object()) continue;
    const json& s = d->props["suit"];
    S.def += s.value("def", 0.f);
    if (i == 0) S.airMax = S.airHelmet = s.value("air", 0.f);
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
      if (k.find('#') != std::string::npos) { S.tech.push_back(k); continue; }   // (a rolled upgrade: summed below)
      const ItemDef* m = reg().item(k);
      if (!m || !m->props.contains("suitModule") || !m->props["suitModule"].is_object()) continue;
      const json& e = m->props["suitModule"];
      S.mods.push_back(k);
      airMul += e.value("air", 0.f);
      S.airTanks += e.value("tank", 0.f);   // (an oxygen tank: seconds more in the helmet's)
      if (S.warmLo > -1e8f) S.warmLo -= e.value("cold", 0.f);
      if (S.warmHi < 1e8f) S.warmHi += e.value("heat", 0.f);
      S.rad += e.value("rad", 0); S.fall = std::min(0.9f, S.fall + e.value("fall", 0.f));
      S.signal |= e.value("signal", false); S.gel |= e.value("gel", false); S.spores |= e.value("spores", false);
    }
    // the rolled upgrades fitted at an upgrade bench (core/tech_modules.h): multipliers multiplied, additions added
    const auto T = techSums(S.tech, "suit");
    auto get = [&](const char* k, float d) { auto it = T.find(k); return it == T.end() ? d : it->second; };
    airMul *= get("air", 1);
    if (S.warmLo > -1e8f) S.warmLo += get("warmLo", 0);
    if (S.warmHi < 1e8f) S.warmHi += get("warmHi", 0);
    S.rad += (int)std::lround(get("rad", 0));
    S.def += get("def", 0);
    S.airMul = airMul;
  }
  // the helmet's tank: its own and the oxygen tanks', the reserve module's share on top (tanks without a helmet hold nothing)
  if (S.airHelmet <= 0) S.airTanks = 0;
  S.airMax = (S.airHelmet + S.airTanks) * S.airMul;
  // the head tech (sim/tech.h): the Rebreather draws the tank 30% slower; Emergency Air keeps a reserve
  if (S.airHelmet > 0) {
    if (techHas(p, "rebreather")) S.airUse = 0.7f;
    if (techHas(p, "emergency_air")) S.reserveMax = 45;
    const auto T = techSums(S.tech, "suit");   // (a rolled rebreather upgrade: drawn slower still)
    if (auto it = T.find("airUse"); it != T.end()) S.airUse *= it->second;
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

PlaceAir realmAir(int realm) {
  if (isDerelictRealm(realm)) return PlaceAir::None;   // (a derelict freighter: its life support long dead, sim/derelict.h)
  if (const BodyCard* body = bodyOfRealm(realm))
    return body->air == "thin" ? PlaceAir::Thin : body->air == "none" ? PlaceAir::None : body->air == "poison" ? PlaceAir::Poison : PlaceAir::Breathable;
  if (realm == REALM_SHIP || isStationRealm(realm) || isVisitorRealm(realm)) return PlaceAir::None;   // (open space, outside their sealed rooms; a traveller's own ship's too: sim/visitor_ships.h)
  return PlaceAir::Breathable;   // (the home world and its side realms)
}

// inside a ship's hull (the reference's rule: aboard, the ship's own gravity and air whatever its rooms' seal; only out past
// its hull is it open space): the deck under your feet, a roof over your head, and the hull's walls round you on every side
static bool insideShipHull(const World& w, const Player& p) {
  const int x = ifloor(p.pos.x), z = ifloor(p.pos.z), fy = ifloor(p.pos.y + 0.05f), hy = ifloor(p.pos.y + p.eye);
  auto solid = [&](int bx, int by, int bz) { return w.isLoaded(bx, by, bz) && w.getBlock(bx, by, bz) != AIR; };
  bool roof = false, deck = false;
  for (int y = hy + 1; y <= hy + 10 && !roof; y++) roof = solid(x, y, z);
  for (int y = fy; y >= fy - 7 && !deck; y--) deck = solid(x, y, z);   // (risen off the deck in a room as tall as the reference's: still aboard)
  if (!roof || !deck) return false;
  static const int D[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
  for (auto& d : D) {
    bool wall = false;
    for (int i = 1; i <= 28 && !wall; i++) wall = solid(x + d[0] * i, hy, z + d[1] * i) || solid(x + d[0] * i, fy, z + d[1] * i);
    if (!wall) return false;
  }
  return true;
}
// inside the ship's rooms (the reference's way: each of its parts carries its own interior volume, and inside any of them
// you're aboard — gravity and air whatever the seal): the room cells every module of the ship's assembly lays (gen/
// ship_shell.h, side rooms and upper decks included), kept until the assembly changes
static u64 shipCellKey(int x, int y, int z) { return ((u64)(u32)(x + 0x100000) << 42) | ((u64)(u32)(y + 0x100000) << 21) | (u64)(u32)(z + 0x100000); }
static bool inShipInterior(Level& lv, const Player& p) {
  static std::string sig; static std::unordered_set<u64> cells; static int age = 0;
  if (cells.empty() || ++age >= 200) {
    age = 0;
    ShipAssembly A;
    if (!shipAssemblyOf(lv, A)) return false;
    const std::string now = shipAssemblyToJson(A).dump();
    if (now != sig) {
      sig = now; cells.clear();
      for (const ShellCell& c : shipShell(A)) if (c.air || c.doorway) cells.insert(shipCellKey(c.p.x, c.p.y, c.p.z));
    }
  }
  // (the cells mark a room's walkable rows: its volume runs on up to its ceiling, so a room cell under you with nothing
  // solid between it and you is the same room; on the roof outside the ceiling's in between)
  const int base = dimBase(DIM_OVERWORLD), x = ifloor(p.pos.x), z = ifloor(p.pos.z), fy = ifloor(p.pos.y + 0.1f);
  const World& w = lv.world(p.realm);
  for (int y = fy; y >= fy - 6; y--) {
    if (y < fy && w.getBlock(x, y, z) != AIR && !cells.count(shipCellKey(x, y - base, z))) return false;
    if (cells.count(shipCellKey(x, y - base, z))) return true;
  }
  return false;
}
static bool aboardRealm(int realm) { return realm == REALM_SHIP || isStationRealm(realm) || isVisitorRealm(realm); }

PlaceAir placeAir(Level& lv, const Player& p) {
  if (bodyOfRealm(p.realm)) {   // another world: its own air, unless a sealed room's life support (an oxygenator, breathleaf) keeps it in
    const PlaceAir out = realmAir(p.realm);
    if (out != PlaceAir::Breathable && inLifeSupportedRoom(lv.world(p.realm), ivec3(ifloor(p.pos.x), ifloor(p.pos.y + p.eye), ifloor(p.pos.z)))) return PlaceAir::Breathable;
    if (out != PlaceAir::Breathable && settleAirAt(lv, p)) return PlaceAir::Breathable;   // (a settlement's own air: sim/settlements.h)
    return out;
  }
  if (realmAir(p.realm) == PlaceAir::Breathable) return PlaceAir::Breathable;
  if (isDerelictRealm(p.realm)) return PlaceAir::None;   // (its rooms sealed, but nothing fills them)
  // aboard the ship: its life support keeps the air in its sealed hull; out past it, open space (or, while it stands on a
  // world or flies in its air, that world's air: sim/ship_fly.h)
  const World& w = lv.world(p.realm);
  const ivec3 head(ifloor(p.pos.x), ifloor(p.pos.y + p.eye), ifloor(p.pos.z));
  if (inSealedRoom(w, head)) return PlaceAir::Breathable;
  if (p.realm == REALM_SHIP ? inShipInterior(lv, p) : aboardRealm(p.realm) && insideShipHull(w, p)) return PlaceAir::Breathable;
  if (p.realm == REALM_SHIP) { ShipXform X; if (shipOuterXform(lv, X)) return realmAir(X.realm); }
  if (isVisitorRealm(p.realm)) { ShipXform X; if (visitorXform(lv, visitorOwnerOf(lv, p.realm), X)) return realmAir(X.realm); }
  return PlaceAir::None;
}

float placeGravity(Level& lv, const Player& p) {
  if (const BodyCard* body = bodyOfRealm(p.realm)) return body->gravity;
  if (p.realm != REALM_SHIP && !isStationRealm(p.realm) && !isVisitorRealm(p.realm)) return 1.f;
  const World& w = lv.world(p.realm);
  const ivec3 head(ifloor(p.pos.x), ifloor(p.pos.y + p.eye), ifloor(p.pos.z));
  if (inSealedRoom(w, head) || (p.realm == REALM_SHIP ? inShipInterior(lv, p) : insideShipHull(w, p))) return 1.f;
  // the ship standing on a world or flying in its air (sim/ship_fly.h): out on its ramp or its hull, that world's pull
  if (p.realm == REALM_SHIP) { ShipXform X; if (shipOuterXform(lv, X)) { const BodyCard* b = bodyOfRealm(X.realm); return b ? b->gravity : 1.f; } }
  if (isVisitorRealm(p.realm)) { ShipXform X; if (visitorXform(lv, visitorOwnerOf(lv, p.realm), X)) { const BodyCard* b = bodyOfRealm(X.realm); return b ? b->gravity : 1.f; } }
  return 0.f;
}

PlaceClimate placeClimate(Level& lv, const Player& p) {
  PlaceClimate c;
  if (isDerelictRealm(p.realm)) {   // a derelict freighter: a killing cold (data/space/space_places.json "derelict" cold)
    static const float cold = spacePlacesData().value("derelict", json::object()).value("cold", -60.f);
    c.temp = cold; c.harmless = false; return c;
  }
  if (p.realm == REALM_SHIP || isStationRealm(p.realm) || isVisitorRealm(p.realm)) {   // the ship (the waystation): warm in its sealed rooms; open space round the home world cold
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
  float out = c.harmless ? 0.f : std::max(0.f, c.temp - hi) + std::max(0.f, lo - c.temp);
  if (p.hazardGuard > 0) { p.hazardGuard = std::max(0.f, p.hazardGuard - dt); out = 0; }   // (a thermal pack's guard: the lining holds, sim/hazard_packs.h)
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

// what each player's air line was at their last breath: on it or not, and where it came from (cut, or walked away from)
struct LineMemo { bool on = false, bad = false; vec3 at{0}; AirKind kind = AirKind::Post; };
static std::unordered_map<u32, LineMemo> lineMemo;

bool suitOpenReserve(Level& lv, Player& p) {
  const SuitStats S = suitOf(p);
  if (S.reserveMax <= 0 || S.airMax <= 0) return false;
  if (p.suitReserve < 0) p.suitReserve = S.reserveMax;
  const float tank = p.suitTank < 0 ? S.airMax : p.suitTank;
  const float give = std::min(p.suitReserve, S.airMax - tank);
  if (give < 0.5f) return false;
  p.suitTank = tank + give; p.suitReserve -= give;
  sfxUi(lv, p, "tether_clip");
  if (lv.fx) lv.fx->message(p.id, "Emergency air: " + std::to_string((int)std::lround(give)) + " seconds into your tank", "warn");
  return true;
}

bool suitBreathe(Level& lv, Player& p, float dt, bool eyesUnderWater) {
  const SuitStats S = suitOf(p);
  const bool safe = p.creative() || p.dead;
  PlaceAir here = safe ? PlaceAir::Breathable : placeAir(lv, p);
  if (here == PlaceAir::Poison && S.spores) here = PlaceAir::Thin;   // (the spore filter)
  if (p.filterT > 0) { p.filterT = std::max(0.f, p.filterT - dt); if (here == PlaceAir::Poison) here = PlaceAir::Thin; }   // (a toxin filter while it lasts: sim/hazard_packs.h)
  const bool noAir = eyesUnderWater || here != PlaceAir::Breathable;
  // the air line (sim/air_lines.h): another world's bad air, within reach of your ship or a linked post, a helmet on
  const bool bad = noAir && !eyesUnderWater && !safe && S.airMax > 0;
  const Tether T = bad ? tetherOf(lv, p) : Tether();
  {
    LineMemo& m = lineMemo[p.id];
    if (bad && m.bad && T.on() != m.on) {
      if (T.on()) {
        sfxUi(lv, p, "tether_clip");
        if (lv.fx) lv.fx->message(p.id, T.kind == AirKind::Ship ? "On your ship's air line" : T.kind == AirKind::Oxygenator ? "On the oxygenator's air line" : "On the air line", "good");
      } else {
        // the node you were on gone or dead (a post broken up the line): cut; else you walked out of its reach
        bool cut = true;
        const AirNet& N = airNet(lv, p.realm);
        for (const AirNode& n : N.nodes) if (n.live && glm::distance(n.at, m.at) < 0.3f) cut = false;
        sfxUi(lv, p, cut ? "tether_snap" : "tether_unclip");
        if (lv.fx) lv.fx->message(p.id, cut ? "Your air line is cut: your tank's air now" : "Off the air line: your tank's air now", "warn");
      }
    }
    m.bad = bad; m.on = T.on(); if (T.on()) { m.at = T.at; m.kind = T.kind; }
  }
  u8 flags = 0;
  auto done = [&](bool own) {
    p.airPct = S.airMax > 0 ? (u8)std::clamp((int)std::lround((p.suitTank < 0 ? S.airMax : p.suitTank) / S.airMax * 100), 0, 100) : 100;
    if (p.visorDown) flags |= AIR_VISOR;
    if (T.on()) flags |= AIR_LINE;
    if (own) flags |= AIR_HELD;
    p.airFlags = flags;
    return own;
  };
  if (S.airMax <= 0) { p.visorDown = false; p.visorT = 0; return done(noAir && !safe); }   // (no helmet: the tank keeps what it had)
  if (p.suitTank < 0) p.suitTank = S.airMax;   // (a helmet just put on: full)
  p.suitTank = std::min(p.suitTank, S.airMax);
  if (S.reserveMax > 0) { if (p.suitReserve < 0) p.suitReserve = S.reserveMax; p.suitReserve = std::min(p.suitReserve, S.reserveMax); }
  // the visor: down at once when the air goes bad, up once there's been good air for half a second (no flicker in a doorway)
  if (noAir) {
    p.visorT = 0;
    if (!p.visorDown) { p.visorDown = true; sfxUi(lv, p, "visor_close"); }
  } else if (p.visorDown && (p.visorT += dt) >= 0.5f) { p.visorDown = false; sfxUi(lv, p, "visor_open"); }
  if (!noAir || safe) {   // good air: the tank fills, a quarter of it a second (the reserve as fast)
    p.suitTank = std::min(S.airMax, p.suitTank + S.airMax * 0.25f * dt);
    if (S.reserveMax > 0) p.suitReserve = std::min(S.reserveMax, p.suitReserve + S.reserveMax * 0.25f * dt);
    p.suitWarn = 0;
    return done(false);
  }
  if (T.on()) {   // on the air line: the tank holds and fills, ten seconds of air a second (the reserve once it's full)
    p.suitTank = std::min(S.airMax, p.suitTank + airline::FILL * dt);
    if (S.reserveMax > 0 && p.suitTank >= S.airMax) p.suitReserve = std::min(S.reserveMax, p.suitReserve + airline::FILL * dt);
    p.suitWarn = 0;
    return done(false);
  }
  if (p.suitTank <= 0 && !suitOpenReserve(lv, p)) return done(true);   // nothing in the tank (nor the reserve): your own breath
  const float use = (here == PlaceAir::Thin ? 0.25f : 1.f) * (S.seal || eyesUnderWater ? 1.f : 2.f) * S.airUse;
  const float before = p.suitTank;
  p.suitTank = std::max(0.f, p.suitTank - dt * use);
  // the warnings: a soft chime and a word at half; at a quarter a word, then a chime every four seconds; empty, a last one
  const float half = S.airMax * 0.5f, quarter = S.airMax * 0.25f;
  if (before > half && p.suitTank <= half) { sfxUi(lv, p, "suit_chime"); if (lv.fx) lv.fx->message(p.id, "Air at half: " + std::to_string((int)std::ceil(p.suitTank / use)) + " seconds left", "warn"); }
  if (before > quarter && p.suitTank <= quarter && lv.fx) lv.fx->message(p.id, "Air low: " + std::to_string((int)std::ceil(p.suitTank / use)) + " seconds left", "bad");
  if (p.suitTank <= quarter && p.suitTank > 0) { if ((p.suitWarn -= dt) <= 0) { p.suitWarn = 4; sfxUi(lv, p, "suit_chime"); } }
  if (before > 0 && p.suitTank <= 0 && !suitOpenReserve(lv, p)) sfxUi(lv, p, "suit_empty");
  if (p.suitTank < half) flags |= AIR_HALF;
  if (p.suitTank < quarter) flags |= AIR_LOW;
  return done(false);
}

} // namespace dq
