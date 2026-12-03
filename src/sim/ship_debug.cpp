// sim/ship_debug.cpp — the ship for testing: /ship (with the world's commands on, or in creative) mends every repair at once
// (or up to one), fills the tank, sends the ship anywhere it can go and arrives at once, beams you down there. The ship
// computer's DEBUG page (ui/screen_apps.cpp, in creative) presses the same commands.
//   /ship repair [n]       every repair done (or up to repair n), as if each were fitted by hand; the tank filled
//   /ship fuel <n>         the tank to n cells
//   /ship goto <place>     set off for a world or station (home, waystation, moon, rust, thane, brimstone, a far star's
//                          world or station; "nextstar": the first other star's first world; "outward": the star in
//                          the drive's reach farthest from home; "inward": the one nearest the galaxy's core; "trail":
//                          the next star on the way to the next fragment, a rift well's far mouth, the Centre) and arrive
//                          at once
//   /ship land <place>     go there, then beam down (the landing itself will come with landing)
//   /ship list             where it can go from here, and what stops it
//   /ship status           the repairs, the fuel, where it is
//   /ship touchdown <place> [x z]   the ship set over that world's landing ground (or x, z there) in its air, coming down to
//                          land by itself (free flight, sim/ship_fly.h); you're put aboard
//   /ship fly [orbit|space|aim <body>] where it flies now; parked in orbit again; from orbit out flying in space; the nose
//                          on a body (in space)
//   /ship pirates [n]      a pirate raid now, one to three of them (sim/space_traffic.h)
//   /ship fight [track|free]  the ship's fight: shields, hull, heat, raiders (track: the nose kept on them, for playtests)
//   /ship travel <place>   set off as the nav table does (a real trip, not arrived at once); /ship calloff: call it off
//   /ship mind             the ship's mind used as at its wall terminal: rebooted, its next line, or its status
//   /ship fix <part>       a damaged part repaired from the bag (half its bill); /ship break <part>: one damaged now
#include "sim/ship_damage.h"
#include "sim/ship.h"
#include "sim/ship_mind.h"
#include "sim/ship_combat.h"
#include "sim/ship_fly.h"
#include "sim/space_traffic.h"
#include "sim/trail.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/commands.h"
#include "sim/ship_builder.h"
#include "gen/space_bodies.h"
#include "gen/galaxy.h"
#include "world/dims.h"
#include <algorithm>

namespace dq {

namespace {

bool allowed(Level& lv, Player& p) {
  const bool commands = lv.info.rules.is_object() ? lv.info.rules.value("commands", true) : true;
  return commands || p.creative();
}

std::string placeKey(Level& lv, const std::string& w) {
  if (w == "trail") {   // (the next star on the way to the next fragment: a hop, a rift well, the Centre; sim/trail.h)
    const std::string star = trailNextHop(lv);
    const StarSystem* S = star.empty() ? nullptr : starSystem(star);
    return S && !S->worlds.empty() ? S->worlds[0] : w;
  }
  if (w == "nextstar") { for (const StarSystem& S : starSystems()) if (!S.worlds.empty()) return S.worlds[0]; return w; }
  if (w == "outward" || w == "inward") {   // (a jump open now: the farthest from home, or the nearest the core)
    std::string best; double bv = 0;
    GalaxyStar hs; galaxyStar((i32)lv.info.seed, shipStarKey(lv), hs);
    for (const GalaxyStar& g : galaxyStarsNear((i32)lv.info.seed, hs.pos, shipJumpRange(lv))) {
      if (g.home || g.key == hs.key) continue;
      const double v = w == "outward" ? glm::distance(g.pos, galaxyHomePos()) : -g.coreLy();
      NavDest d;
      if ((best.empty() || v > bv) && shipJumpDest(lv, g.key, d) && d.can) { best = d.key; bv = v; }
    }
    return best.empty() ? w : best;
  }
  return w;
}

std::string go(Level& lv, Player& p, const std::string& to, bool land) {
  if (to.empty()) return "Where to? /ship list shows the places";
  if (p.realm != REALM_SHIP) shipDebugBoard(lv, p);   // (the ship won't leave you below)
  if (shipOrbitKey(lv) != to) {
    std::string why; bool listed = false;
    for (const NavDest& d : navDestinations(lv)) if (d.key == to) { listed = true; if (!d.can) why = d.why.empty() ? "it can't go there" : d.why; }
    { NavDest j; const std::string star = galaxySystemKeyOf(to); if (!listed && why.empty() && !star.empty() && to == star + "p0" && shipJumpDest(lv, star, j) && !j.can) why = j.why; }   // (a rift well's or the Heart Drive's jump is listed: sim/trail.h)
    if (!why.empty()) return "The ship can't go to " + to + ": " + why;
    if (!shipTravel(lv, p, to)) return "The ship didn't set off for " + to;
    shipDebugArriveNow(lv);
  }
  if (land) shipDebugBeamDown(lv, p);
  return std::string(land ? "Beaming down at " : "Arriving at ") + to;
}

} // namespace

void registerShipDebug() {
  registerChatCommand("ship", "Test the ship: repair [n], fuel <n>, fit <assembly>, goto <place>, land <place>, touchdown <place>, fly, list, status", [](CommandSource& src, const std::vector<std::string>& a) -> std::string {
    if (!src.level || !src.player) return "Only a player aboard a world can use /ship";
    Level& lv = *src.level; Player& p = *src.player;
    if (!allowed(lv, p)) return "Commands are off in this world (creative mode can still use /ship)";
    const std::string op = a.empty() ? "status" : a[0];
    if (op == "repair") {
      const int upTo = a.size() >= 2 ? std::max(0, std::atoi(a[1].c_str())) : 99;
      const int done = shipDebugRepair(lv, &p, upTo);
      if (lv.info.data["ship"].is_object()) { lv.info.data["ship"].erase("damaged"); lv.info.data["ship"].erase("shield"); lv.info.data["ship"].erase("hull"); }   // (every damaged part whole, shields and hull full)
      return "Repairs done: " + std::to_string(done) + " of 8; the tank holds " + std::to_string(shipFuel(lv)) + "/" + std::to_string(shipFuelCap(lv));
    }
    if (op == "fit") {   // the ship refitted to a named assembly (a showcase: data/space/ship_modules.json), its cells laid as the workshop lays them
      if (a.size() < 2) return "Usage: /ship fit <assembly>";
      ShipAssembly from, to;
      if (!shipAssemblyOf(lv, from) || !shipAssembly(a[1], lv.info.seed, to)) return "No such assembly: " + a[1];
      const std::string why = shipAssemblyProblem(to);
      if (!why.empty()) return "That assembly doesn't hold together: " + why;
      shipApplyAssembly(lv, from, to);
      lv.info.data["ship"]["assembly"] = shipAssemblyToJson(to);
      return "The ship refitted: " + a[1];
    }
    if (op == "fuel") {
      if (a.size() < 2) return "Usage: /ship fuel <cells>";
      shipDebugFuel(lv, std::atoi(a[1].c_str()));
      return "The tank holds " + std::to_string(shipFuel(lv)) + "/" + std::to_string(shipFuelCap(lv));
    }
    if (op == "goto" || op == "land") return go(lv, p, placeKey(lv, a.size() >= 2 ? a[1] : std::string()), op == "land");
    if (op == "touchdown") {
      const std::string to = placeKey(lv, a.size() >= 2 ? a[1] : std::string("home"));
      if (p.realm != REALM_SHIP) shipDebugBoard(lv, p);
      std::string why;
      const bool at = a.size() >= 4;
      if (!shipFlightTouchdown(lv, to, at ? std::atof(a[2].c_str()) : 0.0, at ? std::atof(a[3].c_str()) : 0.0, at, &why)) return "No touchdown at " + to + ": " + why;
      return "Coming down to land on " + shipOrbitName(lv);
    }
    if (op == "fly") {
      const std::string w = a.size() >= 2 ? a[1] : std::string();
      if (w == "orbit") { shipFlightToOrbit(lv); return "Parked in orbit over " + shipOrbitName(lv); }
      if (w == "space") return shipFlightSpace(lv) ? "Flying in space over " + shipOrbitName(lv) : std::string("It can't: not parked in orbit (or docked)");
      if (w == "aim" && a.size() >= 5)   // (aim x y z: a point of the frame, the body's land frame: a waypoint round a world)
        return shipFlightAimAt(lv, glm::dvec3(std::atof(a[2].c_str()), std::atof(a[3].c_str()), std::atof(a[4].c_str()))) ? std::string("The nose on the point") : std::string("It can't: flying in space");
      if (w == "aim" && a.size() >= 3) return shipFlightAim(lv, placeKey(lv, a[2])) ? "The nose on " + a[2] + " (" + shipFlightLineNote(lv, placeKey(lv, a[2])) + ")" : std::string("It can't: flying in space, a body of this system");
      const ShipFlightInfo I = shipFlightInfo(lv);
      const ShipPose& s = shipPoseOf(lv);
      char b[200]; snprintf(b, sizeof b, "%s (%s) over %s, %.0f b/s, %.0f up, at %.1f %.1f %.1f", flyModeName(I.mode), flyPhaseName(I.phase), I.body.c_str(), I.speed, I.altitude, s.p.x, s.p.y, s.p.z);
      return b;
    }
    if (op == "fight") {   // /ship fight [track|free]: her fight's state; track keeps the nose on the nearest raider (playtests)
      const std::string w = a.size() >= 2 ? a[1] : "";
      if (w == "track" || w == "free") shipFightTrack(lv, w == "track");
      const CombatState& C = shipCombatOf(lv);
      int on = 0; for (const CombatShip& e : C.ships) on += e.state < CombatShip::GONE;
      char b[200]; snprintf(b, sizeof b, "Shield %.0f/%.0f, hull %.0f/%.0f, heat %.0f%%%s; %d raiders on, %d down; %d bolts fired", C.sh, C.shMax, C.hull, C.hullMax, C.heat * 100, C.hot ? " (overheated)" : "", on, C.downs, C.fired);
      return std::string(b) + (w == "track" ? " - tracking" : w == "free" ? " - free" : "");
    }
    if (op == "fix" || op == "break") {   // a damaged part repaired from the bag, as the status screen does; or one broken now (sim/ship_damage.h)
      if (a.size() < 2) { std::string s; for (const std::string& k : shipDamagedTech(lv)) s += (s.empty() ? "" : ", ") + k; return "Usage: /ship " + op + " <launcher|pulse|hyperdrive|shield|weapons>; damaged now: " + (s.empty() ? "none" : s); }
      if (op == "break") { shipTechBreak(lv, a[1]); return "The " + shipTechName(a[1]) + " is damaged"; }
      std::string why;
      return shipTechRepair(lv, p, a[1], &why) ? "The " + shipTechName(a[1]) + " is repaired" : why;
    }
    if (op == "encounter") { shipPulseEncounterNext(lv); return std::string("The pulse drive's next second meets something"); }
    if (op == "calloff") return shipTravelAbort(lv, &p) ? std::string("The trip is called off") : std::string("No trip under way");   // (as the nav's CALL OFF)
    if (op == "travel" && a.size() >= 2) return shipTravel(lv, p, a[1]) ? "Under way to " + a[1] : std::string("The ship didn't set off");   // (a real trip, waited out)
    if (op == "pirates") {   // a raid now, where the ship is (sim/space_traffic.h)
      const int n = a.size() >= 2 ? std::atoi(a[1].c_str()) : 0;
      return pirateRaidStart(lv, n) ? std::string("Pirates drop out of a red flash") : std::string("No raid: the ship must be out in space (not docked, not under way), with none on already");
    }
    if (op == "list") {
      std::string out = "From " + shipOrbitName(lv) + ":";
      for (const NavDest& d : navDestinations(lv)) out += "\n " + d.key + (d.jump ? " (jump)" : "") + (d.here ? " (here)" : d.can ? "" : " - " + d.why);
      return out;
    }
    if (op == "mind") { shipMindUse(lv, p); return shipMindAwake(lv) ? "The ship's mind: used" : "The ship's mind: asleep"; }   // (as the wall terminal's use: sim/ship_mind.h)
    if (op == "status") {
      GalaxyStar g; galaxyStar((i32)lv.info.seed, shipStarKey(lv), g);
      return "Repairs " + std::to_string(shipRepairsDone(lv)) + "/8, fuel " + std::to_string(shipFuel(lv)) + "/" + std::to_string(shipFuelCap(lv)) + ", over " + shipOrbitName(lv) + (shipInTransit(lv) ? " (under way)" : "") +
             ", jump range " + std::to_string((int)std::lround(shipJumpRange(lv))) + " ly, star " + shipStarKey(lv) + " " + std::to_string((int)std::lround(glm::distance(g.pos, galaxyHomePos()))) + " ly from home, " +
             std::to_string((int)std::lround(g.coreLy())) + " ly from the core";
    }
    return "Usage: /ship repair [n] | fuel <n> | fit <assembly> | goto <place> | land <place> | touchdown <place> [x z] | fly [orbit|space] | list | status";
  }, false, "repair [n] | fuel <n> | fit <assembly> | goto <place> | land <place> | touchdown <place> | fly | list | status");
}

} // namespace dq
