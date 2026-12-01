// sim/ship.cpp — the ship you start aboard (space, stage 2; docs/PLAN_TOWNS_DUNGEONS_SPACE.md: "start aboard a broken-down
// ship in orbit, beam down to the world below"). A world made with the rule shipStart begins each newcomer aboard the
// ship in orbit (the side realm REALM_SHIP; gen/ship_realm.cpp builds it), beside its teleporter pad, with the ship's
// beacon in hand. Stand on the pad and use it: you're beamed down to the world below, to where you last beamed up from (the
// first time, the world's spawn). Use the beacon anywhere in the home world and you're beamed back up to the pad.
// No loading screen either way: a flash of light where you stood, and you're there.
#include "sim/content.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/combat.h"
#include "sim/world_spawn.h"
#include "gen/ship_realm.h"
#include "core/registry.h"
#include "world/world.h"
#include "world/dims.h"

namespace dq {

namespace {

bool shipWorld(const Level& lv) { return lv.info.rules.is_object() && lv.info.rules.value("shipStart", false); }

vec3 padStand() { return vec3(SHIP_PAD_X + 0.5f, (float)(dimBase(DIM_OVERWORLD) + SHIP_DECK_Y), SHIP_PAD_Z + 1.5f); }

void loadShip(Level& lv) {
  World& w = lv.world(REALM_SHIP);
  for (int dz = -1; dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++) w.requestChunk(DIM_OVERWORLD, dx, dz, 1000);
}
bool shipLoaded(Level& lv) {
  World& w = lv.world(REALM_SHIP);
  for (int dz = -1; dz <= 0; dz++) for (int dx = -1; dx <= 0; dx++) if (!w.chunk(DIM_OVERWORLD, dx, dz)) return false;
  return true;
}

// the ship's own state, shared by its crew (the world's): power on or not
json& shipRec(Level& lv) { json& d = lv.info.data["ship"]; if (!d.is_object()) d = json::object(); return d; }
bool shipPower(Level& lv) { return shipRec(lv).value("power", false); }

void writeStatus(Level& lv) {
  World& w = lv.world(REALM_SHIP);
  const int b = dimBase(DIM_OVERWORLD);
  const char* L[4]; shipStatusLines(shipPower(lv), L);
  w.setBlockEntity(SHIP_STATUS[0], b + SHIP_STATUS[1], SHIP_STATUS[2], json{{"type", "sign"}, {"lines", {L[0], L[1], L[2], L[3]}}});
}

// the main breaker thrown: the first lamps come up white, the red emergency lights go out, the status board says so
void powerOn(Level& lv, Player& p) {
  World& w = lv.world(REALM_SHIP);
  const int b = dimBase(DIM_OVERWORLD);
  const BlockId lit = reg().blockId("sea_lantern");
  for (int i = 0; i < 2; i++) w.setBlock(SHIP_LAMPS[i][0], b + SHIP_DECK_Y + 4, SHIP_LAMPS[i][1], lit);
  for (auto& e : SHIP_EMERGENCY) w.setBlock(e[0], b + SHIP_DECK_Y, e[1], AIR);
  shipRec(lv)["power"] = true;
  writeStatus(lv);
  const vec3 at(SHIP_BREAKER[0] + 0.5f, b + SHIP_BREAKER[1] + 0.5f, SHIP_BREAKER[2] + 0.5f);
  lv.fx->particles("crit", at, 16); lv.fx->sound("click", at, 16, 1, 0.7f); lv.fx->sound("portal", at, 24, 0.4f, 2.f);
  lv.fx->message(p.id, "The main breaker thunks over. The lights come up, the screens wake: the ship has power again.", "rare");
  lv.fx->message(p.id, "Two of its lights are still out: the power couplings burnt through. The drive is dead and the tank empty.");
}

// the shimmer of a beam where you stand and where you arrive
void beamFx(Level& lv, int realm, vec3 at) {
  (void)realm;
  for (int k = 0; k < 4; k++) lv.fx->particles("end_mote", at + vec3(0, 0.4f + 0.5f * k, 0), 10);
  lv.fx->particles("white", at + vec3(0, 1, 0), 24);
  lv.fx->sound("portal", at + vec3(0, 1, 0), 24, 0.7f, 1.6f);
}

void arrive(Level& lv, Player& p, int realm, vec3 at, float yaw) {
  beamFx(lv, p.realm, p.pos);
  lv.world(realm);
  p.realm = realm; p.pos = at; p.prevPos = at; p.vel = vec3(0); p.hasFallStart = false; p.fallDist = 0; p.yaw = yaw;
  beamFx(lv, realm, at);
}

void beamUp(Level& lv, Player& p) {
  p.data["ship"]["down"] = {{"x", p.pos.x}, {"y", p.pos.y}, {"z", p.pos.z}};
  loadShip(lv);
  p.data["ship"]["arriving"] = true;   // (held where the pad is till the ship is in: sim/ship tick)
  arrive(lv, p, REALM_SHIP, padStand(), 0.f);
}

void beamDown(Level& lv, Player& p) {
  const json d = p.data.contains("ship") ? p.data["ship"].value("down", json()) : json();
  beamFx(lv, p.realm, p.pos);
  if (d.is_object()) {
    const vec3 at(d.value("x", 0.f), d.value("y", 0.f), d.value("z", 0.f));
    World& w = lv.world(REALM_MAIN);
    for (int dz = -1; dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++) w.requestChunk(dimOfY(std::clamp(ifloor(at.y), 0, WORLD_H - 1)), (ifloor(at.x) >> 4) + dx, (ifloor(at.z) >> 4) + dz, 1000);
    arrive(lv, p, REALM_MAIN, at, p.yaw);
  } else {
    placeAtSpawn(lv, p, false);   // (the first time: the world's own start)
    beamFx(lv, REALM_MAIN, p.pos);
  }
  lv.fx->message(p.id, "Beamed down", "rare");
}

struct ShipSystem : LevelSystem {
  const char* name() const override { return "ship"; }
  void tick(Level& lv, double dt) override {
    if (lv.isRemote() || !shipWorld(lv)) return;
    for (auto& e : lv.entities()) {
      if (!e || e->removed || !e->isPlayer()) continue;
      Player& p = *static_cast<Player*>(e.get());
      if (p.dead) continue;
      // a newcomer: aboard the ship, by its pad, the beacon in hand
      if (!p.data.contains("ship") || !p.data["ship"].is_object()) {
        p.data["ship"] = json::object();
        loadShip(lv);
        p.data["ship"]["arriving"] = true;
        p.realm = REALM_SHIP; p.pos = padStand(); p.prevPos = p.pos; p.vel = vec3(0); p.hasFallStart = false; p.fallDist = 0; p.yaw = 0;
        if (reg().item("ship_beacon")) p.give(ItemStack("ship_beacon", 1));
        lv.fx->message(p.id, "You wake aboard your ship, in orbit. Its engines are cold and half its lights are out.", "rare");
        lv.fx->message(p.id, "Stand on the teleporter pad and use it to beam down to the world below. The ship's beacon brings you back up.");
        continue;
      }
      // a beam charging: the light rises round you; moved away, it lets go; charged, it fires
      if (p.data["ship"].contains("charge")) {
        json& C = p.data["ship"]["charge"];
        const vec3 from(C.value("x", 0.f), C.value("y", 0.f), C.value("z", 0.f));
        if (glm::distance(vec2(p.pos.x, p.pos.z), vec2(from.x, from.z)) > 1.2f) { p.data["ship"].erase("charge"); lv.fx->message(p.id, "The beam lets go"); continue; }
        const double t = C.value("t", 0.0) - dt; C["t"] = t;
        if (std::fmod(t, 0.25) < dt) lv.fx->particles("end_mote", p.pos + vec3(0, 0.2f + (float)(3.0 - t) * 0.6f, 0), 6);
        if (t <= 0) {
          const std::string dir = C.value("dir", std::string("down"));
          p.data["ship"].erase("charge");
          if (dir == "down" && p.realm == REALM_SHIP) beamDown(lv, p);
          else if (dir == "up" && p.realm == REALM_MAIN) { beamUp(lv, p); lv.fx->message(p.id, "Beamed aboard", "rare"); }
        }
        continue;
      }
      // just beamed aboard: held at the pad until the ship's deck is there under you
      if (p.realm == REALM_SHIP && p.data["ship"].value("arriving", false)) {
        if (shipLoaded(lv)) p.data["ship"].erase("arriving");
        else { p.pos = padStand(); p.vel = vec3(0); p.hasFallStart = false; p.fallDist = 0; }
      }
      // off the ship's deck into open space (out through a broken canopy): caught by the ship's beam and set back aboard
      if (p.realm == REALM_SHIP && p.pos.y < dimBase(DIM_OVERWORLD) + SHIP_DECK_Y - 24) {
        lv.fx->message(p.id, "The ship's teleporter catches you and brings you back aboard");
        arrive(lv, p, REALM_SHIP, padStand(), p.yaw);
      }
    }
  }
};

}  // namespace

// the beam charges a moment first (the light rises round you; step away and it lets go), then fires
void startCharge(Level& lv, Player& p, const char* dir) {
  json& S = p.data["ship"];
  if (S.contains("charge")) { lv.fx->message(p.id, "The teleporter is charging"); return; }
  S["charge"] = {{"t", 3.0}, {"dir", dir}, {"x", p.pos.x}, {"y", p.pos.y}, {"z", p.pos.z}};
  lv.fx->sound("portal", p.pos + vec3(0, 1, 0), 20, 0.4f, 0.8f);
  lv.fx->message(p.id, std::string(dir) == "down" ? "The teleporter charges... hold still" : "The beacon calls the ship... hold still");
}

bool shipUse(UseCtx& u) {
  Level& lv = u.lv; Player& p = u.p;
  // the breaker panel: the ship's power back
  if (u.hasHit() && reg().block(u.world().getBlock(u.hit.x, u.hit.y, u.hit.z)).has("breakerPanel")) {
    if (lv.isRemote()) return true;
    if (p.realm != REALM_SHIP) { lv.fx->message(p.id, "It isn't wired to anything here"); return true; }
    if (shipPower(lv)) { lv.fx->message(p.id, "The main breaker is on"); return true; }
    powerOn(lv, p);
    return true;
  }
  // the teleporter pad, stood on (or looked at, close by): down to the world below (whatever's in hand)
  if (u.hasHit() && !p.sneaking && reg().block(u.world().getBlock(u.hit.x, u.hit.y, u.hit.z)).has("teleporter")) {
    if (lv.isRemote()) return true;
    if (p.realm != REALM_SHIP) { lv.fx->message(p.id, "This pad answers only aboard your ship"); return true; }
    if (glm::distance(p.pos, vec3(u.hit) + vec3(0.5f, 0.5f, 0.5f)) > 2.5f) { lv.fx->message(p.id, "Stand on the pad to beam down"); return true; }
    startCharge(lv, p, "down");
    return true;
  }
  // the ship's beacon: back up to the pad, from anywhere in the home world
  const ItemDef* held = !p.held().empty() ? reg().item(p.held().id) : nullptr;
  if (held && held->has("shipBeacon")) {
    if (lv.isRemote()) return true;
    if (!shipWorld(lv) && !p.data.contains("ship")) { lv.fx->message(p.id, "It's silent: no ship answers"); return true; }
    if (p.realm == REALM_SHIP) { lv.fx->message(p.id, "You're aboard already"); return true; }
    if (p.realm != REALM_MAIN) { lv.fx->message(p.id, "No signal reaches the ship from here"); return true; }
    startCharge(lv, p, "up");
    return true;
  }
  return false;
}

void registerShip() {
  registerLevelSystem([](Level& lv) -> std::shared_ptr<LevelSystem> { (void)lv; return std::make_shared<ShipSystem>(); });
}

} // namespace dq
