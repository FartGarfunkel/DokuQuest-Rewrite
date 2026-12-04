// client/ship_audio.cpp — what the sound engine needs to know about the off-world places round the player (AudioScene's
// ship, station, body, visor, music): read from the ship's record (synced to guests, so every crewmate hears the same),
// its layout (where the drive, the alarm panel and the computer are) and the player. The session's audio layer calls it
// each frame (client/client_fx.cpp); the sound engine turns it into the beds, the warnings and the music.
#include "sim/ship_fly.h"
#include "sim/ship_flight.h"
#include "client/client_fx.h"
#include "client/session.h"
#include "audio/audio.h"
#include "audio/bed.h"
#include "sim/ship.h"
#include "sim/ship_alerts.h"
#include "sim/suit.h"
#include "sim/ship_collide.h"
#include "sim/air_lines.h"
#include "sim/player.h"
#include "gen/ship_realm.h"
#include "gen/space_bodies.h"
#include "gen/station_realm.h"
#include "world/dims.h"

namespace dq {

void fillPlaceAudio(GameSession& s, Player& p, AudioScene& sc, double dt) {
  Level& lv = *s.level;
  sc.station = isStationRealm(p.realm);
  if (const BodyCard* b = bodyOfRealm(p.realm)) sc.body = b->key;
  sc.visor = p.visorDown;
  const float mx = suitOf(p).airMax;
  sc.airLow = p.visorDown && mx > 0 && p.suitTank >= 0 && p.suitTank < mx * 0.25f && !(p.airFlags & AIR_LINE);   // (on the air line it fills: calm)
  // the warnings (a few times a second: the list reads the rooms' seals)
  static double alertT = 0; static std::vector<ShipAudio::Alert> alerts;
  if ((alertT -= dt) <= 0) {
    alertT = 0.25;
    alerts.clear();
    for (const ShipAlert& a : shipAlerts(lv, &p))
      if (p.realm == REALM_SHIP || a.key == "air" || a.key == "crewair") alerts.push_back({a.key, a.level, a.tones, a.urgency});   // (the ship's own only aboard)
  }
  sc.ship.alerts = alerts;
  if (p.realm == REALM_SHIP) {
    ShipAudio& A = sc.ship;
    const json& rec = lv.info.data.contains("ship") && lv.info.data["ship"].is_object() ? lv.info.data["ship"] : json::object();
    A.on = true;
    A.power = rec.value("power", false);
    const std::string fault = shipFaultKind(lv);
    if (fault == "breaker" || fault == "coil") A.drive = ShipAudio::STALLED;
    else if (rec.contains("travel") && rec["travel"].is_object()) {
      const json& T = rec["travel"];
      const double t = T.value("t", 0.0);
      if (t < 3) { A.drive = ShipAudio::SPOOLING; A.spool = (float)std::clamp(t / 3.0, 0.0, 1.0); }
      else A.drive = T.value("jump", false) ? ShipAudio::JUMPING : T.value("crawl", false) ? ShipAudio::CRAWLING : ShipAudio::CRUISING;
    } else A.drive = rec.value("level", 0) >= shipRepairNo("drive") ? ShipAudio::IDLE : ShipAudio::COLD;   // (cold till its coils are mended)
    {   // flown from the helm: what the drive is doing now (the flames show the same)
      const ShipPose& P = shipPoseOf(lv);
      if (P.mode == FlyMode::Air || P.mode == FlyMode::Space) {
        const ShipFlightNums& N = shipFlightNums();
        A.flying = true; A.thr = P.thr; A.retro = P.retro; A.hover = P.hover;
        A.speed01 = P.speed / std::max(1.f, P.mode == FlyMode::Space ? N.spaceEngine.maxSpeed : N.planetEngine.maxSpeed);
        A.pulse = P.phase == FlyPhase::Pulse ? 1.f : P.phase == FlyPhase::PulseCharge ? std::clamp(P.pulseCharge / std::max(0.1f, N.pulse.charge), 0.f, 1.f)
                : P.phase == FlyPhase::PulseExit ? 0.5f : 0.f;
      }
    }
    // under the hull's roof (out on it: the open sky of space over you): in its rooms as they're drawn (sim/ship_collide.h, the
    // test that gives you its gravity and air); a ship with no drawn rooms, by the sky over your head. (The sky over the
    // head misread the corvette's cabin as open space: the sky shone down through the lamps in its ceiling's row)
    const World* sw = lv.worldIfOpen(p.realm);
    A.inside = sw && sw->shipHull ? shipHullAboard(lv, p) : sc.skyAtHead < 15;
    const ShipLayout& L = shipLayout(shipDesignOf(lv));
    const float b = (float)dimBase(DIM_OVERWORLD);
    auto at = [&](ivec3 c) { return vec3(c.x + 0.5f, b + c.y + 0.5f, c.z + 0.5f); };
    auto drive = L.faults.find("drive");
    A.engine = drive != L.faults.end() ? at(drive->second) : at(ivec3((L.lo.x + L.hi.x) / 2, SHIP_DECK_Y + 1, L.hi.z - 2));
    A.panel = L.status.y > -100 ? at(L.status) : at(L.breaker);
    A.computer = at(L.computer);
    A.lo = vec3(L.lo) + vec3(0, b, 0); A.hi = vec3(L.hi) + vec3(1, b + 1, 1);
  }
  // out in open space: how near the star is (the worlds nearer it are warmer by day)
  if ((sc.ship.on && !sc.ship.inside) || (sc.station && sc.vacuum)) {
    const BodyCard* o = bodyCard(shipOrbitKey(lv));
    sc.starNear = o ? std::clamp((o->tempDay + 60.f) / 160.f, 0.1f, 1.f) : 0.5f;
  }
  // the place's music (audio/music.cpp): aboard, at a station, out in space, on a world by its kind
  if (sc.ship.on) sc.music = sc.ship.inside ? "ship" : "space";
  else if (sc.station) sc.music = sc.vacuum ? "space" : "station";
  else if (!sc.body.empty()) sc.music = std::string("world:") + snd::worldSoundKind(sc.body);
}

} // namespace dq
