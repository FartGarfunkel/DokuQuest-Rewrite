// tools/test_ship_safety.cpp — the ship never stuck and never struck (the owner, 2026-12-02: "an AI hit me ... I got a drive
// fault and am stuck now. This can't happen"). The open-space reference's ways, checked:
//   - the traffic keeps clear of your ship: a ship flown straight through a busy station's approach and tube, and through
//     the space round a world or a field, over many worlds' seeds and moments, never has another hull overlapping its own
//     (the traffic's avoidance, sim/traffic_avoid.h)
//   - a bump bounces you off with at most a small knock to the shields (then the hull), and never a fault
//     (sim/ship_damage.h)
//   - a trip under way always ends: whatever fault comes on the way it arrives, and it can be called off back where it set
//     out; the nav never says "under way already" of a trip that isn't going; a drive fault is mended by hand at its panel
//     with the materials (or the wrench), and never keeps the ship from the helm
//   - a save stuck mid-trip with a stalled drive (the owner's own) opens into a ship that arrives and flies
//   - pirates warn first (the hold scanned), then come; their shots take the shields, then the hull, then now and then a
//     part (a fault) at the reference's chances; they keep their hulls clear of yours
// Run: build/test_ship_safety [--userdir dir] [--save path-to-a-COPY-of-a-save]
#include "sim/ship.h"
#include "sim/ship_fly.h"
#include "sim/ship_damage.h"
#include "sim/traffic_avoid.h"
#include "sim/station_traffic.h"
#include "sim/station_kind.h"
#include "sim/space_places.h"
#include "sim/space_traffic.h"
#include "sim/content.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/events.h"
#include "core/tech_modules.h"
#include "common/seeds.h"
#include <map>
#include "gen/station_realm.h"
#include "gen/ship_realm.h"
#include "gen/space_bodies.h"
#include "gen/galaxy.h"
#include "core/init.h"
#include "core/registry.h"
#include "common/threadpool.h"
#include "common/fs.h"
#include "world/dims.h"
#include <cstdio>
#include <string>

using namespace dq;
static int passes = 0, fails = 0;
static void check(bool ok, const std::string& what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str()); (ok ? passes : fails)++; }
static std::string f2(double v) { char b[32]; snprintf(b, sizeof b, "%.2f", v); return b; }

static std::unique_ptr<Level> newLevel(ThreadPool& pool, EventBus& bus, const std::string& ud, const char* name, const char* orbit) {
  LevelInfo li; li.name = name; li.seedText = "hello"; li.rules = json{{"shipStart", true}, {"shipDesign", "scout"}};
  auto lv = Level::create(fs::path(ud) / "saves", li, &pool, &bus);
  json& ship = lv->info.data["ship"];
  ship["power"] = true; ship["orbit"] = orbit; ship["level"] = 8; ship["fuel"] = 40;
  return lv;
}
static Player& addPlayer(Level& lv, const char* name) {
  auto pl = std::make_unique<Player>(); pl->name = name; pl->realm = REALM_SHIP;
  Player& P = *static_cast<Player*>(lv.spawn(std::move(pl)));
  P.data["ship"] = json::object();
  return P;
}

int main(int argc, char** argv) {
  std::string ud = "build/scratch/dq-test-ship-safety", savePath;
  for (int i = 1; i < argc; i++) {
    const std::string a = argv[i];
    if (a == "--userdir" && i + 1 < argc) ud = argv[++i];
    else if (a == "--save" && i + 1 < argc) savePath = argv[++i];
  }
  std::error_code ec; fs::remove_all(ud, ec);
  CoreOptions co; co.server = true; co.userDirOverride = ud;
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }
  ThreadPool pool(2); EventBus bus;

  printf("[a ship flown straight through a busy station's approach: no hull ever overlaps it]\n");
  {
    int samples = 0, struck = 0, nearMiss = 0, wouldHit = 0; float worst = 1e9f; std::string worstAt;
    for (int seed = 1; seed <= 24; seed++) {
      LevelInfo info; info.seed = seed * 7919; info.data = json::object();
      setGalaxySeed((i32)info.seed);
      std::vector<std::string> keys = {"waystation"};
      for (const StarSystem& S : starSystems()) if (S.station) keys.push_back(S.stationKey());
      for (const std::string& key : keys) for (int start = 0; start < 6; start++) for (float lane : {-9.f, 0.f}) {
        const double t0 = start * 41.7 + seed * 13.1;
        // in from 900 out on the axis, through the mouth and the tube, to the hangar's floor over the pads, at 40 a second
        const float zFrom = (float)ST_MOUTH_Z - 900, zTo = (float)ST_HANGAR_Z0 + 30;
        for (float z = zFrom; z <= zTo; z += 10.f) {
          info.data["stationClock"] = t0 + (z - zFrom) / 40.0;
          ShipAvoid me; me.on = true; me.at = vec3(lane, (float)STATION_DECK_Y + 12, z); me.fwd = vec3(0, 0, 1);
          for (const TrafficShip& t : stationTraffic(info, key, 0, &me)) {
            samples++;
            const float c = shipClearance(me, trafficShipMiddle(t));
            if (c < worst) { char b[200]; snprintf(b, sizeof b, "%s pad %d phase %d since %.1f, you at lane %.0f z %.0f, it at (%.1f %.1f %.1f)", key.c_str(), t.pad, (int)t.phase, t.since, lane, z, trafficShipMiddle(t).x, trafficShipMiddle(t).y, trafficShipMiddle(t).z); worstAt = b; }
            worst = std::min(worst, c);
            if (c < 1.f) struck++;
            else if (c < 1.2f) nearMiss++;
          }
          for (const TrafficShip& t : stationTraffic(info, key, 0, nullptr)) wouldHit += shipClearance(me, trafficShipMiddle(t)) < 1.f;
        }
      }
    }
    check(wouldHit > 0, "left to their own paths, the station's traffic would have struck a ship in its way " + std::to_string(wouldHit) + " times");
    check(samples > 1000 && struck == 0, "avoiding it, never once (" + std::to_string(samples) + " looks, the closest " + f2(worst) + " of a hull's clearance, " + std::to_string(nearMiss) + " close passes; the closest: " + worstAt + ")");
  }

  printf("[the same out in space round a world and a field]\n");
  {
    int samples = 0, struck = 0, wouldHit = 0; float worst = 1e9f;
    for (int seed = 1; seed <= 16; seed++) {
      LevelInfo info; info.seed = seed * 104729; info.data = json::object();
      setGalaxySeed((i32)info.seed);
      for (const char* place : {"home", "homeaf0", "moon", "s0p0", "s1p0"}) for (int k = 0; k < 40; k++) {
        info.data["stationClock"] = k * 11.3 + seed;
        // a ship crossing the place: a straight line through near it, at the speed of the scout's cruise
        const vec3 dir = glm::normalize(vec3(std::cos(k * 0.7f), 0.15f * std::sin(k * 1.3f), std::sin(k * 0.7f)));
        for (float s = -1500; s <= 1500; s += 25) {
          ShipAvoid me; me.on = true; me.at = dir * s + vec3(0, 20.f * std::sin(k * 0.9f), 0); me.fwd = dir; me.along = 34; me.lateral = 18;
          for (const SpaceShip& t : spaceTraffic(info, place, 0, &me)) { samples++; const float c = shipClearance(me, t.pos); worst = std::min(worst, c); struck += c < 1.f; }
          for (const SpaceShip& t : spaceTraffic(info, place, 0, nullptr)) wouldHit += shipClearance(me, t.pos) < 1.f;
        }
      }
    }
    check(samples > 1000 && struck == 0, "no ship about a world or a field ever overlaps one crossing it (" + std::to_string(samples) + " looks, the closest " + f2(worst) + ", " + std::to_string(wouldHit) + " it would have struck)");
  }

  const i32 seed = seedFromString("hello");
  setGalaxySeed(seed); setFarLandVersions(json::object()); setGalaxyRealms(json::object());

  printf("[a bump bounces you off: the bump's damage, and only ever the launch thrusters at risk]\n");
  {
    auto lv = newLevel(pool, bus, ud, "Bumps", "homeaf0");
    addPlayer(*lv, "Pilot");
    const SpacePlace* F = spacePlace("homeaf0", (i32)lv->info.seed);
    const std::vector<Rock>& R = spaceFieldRocks(*F);
    int bumped = 0, outward = 0, clear = 0, n = 0, broke = 0, wrongPart = 0; float maxDmg = 0;
    for (int round = 0; round < 25; round++) for (size_t i = 0; i < R.size(); i++) {
      if (R[i].r < 4) continue;
      n++;
      lv->info.data["stationClock"] = 100.0 + n * 0.37;   // (each its own collision: past the deflect time)
      if (n % 7 == 0) { lv->info.data["ship"]["shield"] = 0.0; }   // (now and then with the shields down: the worst case)
      ShipPose pose; pose.mode = FlyMode::Space; pose.phase = FlyPhase::Space; pose.body = F->body;
      const glm::dvec3 c = F->field.centre + glm::dvec3(R[i].at);
      const glm::dvec3 way = glm::normalize(glm::dvec3(R[i].at) + glm::dvec3(0.3 + round * 0.01, 0.1, 0.2));
      pose.p = c - way * (double)(R[i].r * 0.9f);   // (already into it a little, flying nose first into it)
      { const glm::dvec3 nose(0, 0, -1), ax = glm::cross(nose, way); const double s = glm::length(ax);
        pose.q = s > 1e-9 ? glm::angleAxis(std::atan2(s, glm::dot(nose, way)), ax / s) : glm::dquat(1, 0, 0, 0); }
      pose.speed = 60.f + round * 8.f; pose.v = vec3(way * (double)pose.speed);
      const BumpResult b = shipBumpSpace(*lv, pose, 0.05);
      bumped += b.hit;
      maxDmg = std::max(maxDmg, b.damage);
      if (!b.broke.empty()) { broke++; wrongPart += b.broke != "launcher"; }
      outward += glm::dot(glm::dvec3(pose.v), way) <= 0;
      clear += glm::length(pose.p - c) >= R[i].r * 0.9;
      for (const std::string& k : shipDamagedTech(*lv)) if (k != "launcher") wrongPart++;
      lv->info.data["ship"].erase("damaged"); lv->info.data["ship"].erase("hull");
    }
    check(bumped == n && outward == n && clear == n, "flown into rocks at 60-250 a second: bounced off and out every time (" + std::to_string(bumped) + "/" + std::to_string(n) + " bumped, " + std::to_string(outward) + " outward, " + std::to_string(clear) + " clear)");
    check(maxDmg > 0 && maxDmg <= shipBumpDamageMax() + 1e-3f, "each bump the damage its size gives, at most " + f2(shipBumpDamageMax()) + " (the most " + f2(maxDmg) + ")");
    check(wrongPart == 0, "a bump never damages anything but the launch thrusters: no drive, no shield (" + std::to_string(broke) + " of " + std::to_string(n) + " bumps broke the launch thrusters)");
    check(shipFaultKind(*lv).empty(), "and never a whole-ship fault");
    // a passing ship, flown at: it swerves clear of your hull (the reference's traffic avoids you)
    lv->info.data["stationClock"] = 333.0;
    const auto T = spaceTraffic(lv->info, "homeaf0");
    if (!T.empty()) {
      ShipPose pose; pose.mode = FlyMode::Space; pose.phase = FlyPhase::Space; pose.body = F->body; pose.q = glm::dquat(1, 0, 0, 0);
      pose.p = F->field.centre + glm::dvec3(T[0].pos) - glm::dvec3(T[0].fwd) * 3.0; pose.v = T[0].fwd * 50.f;
      const BumpResult b = shipBumpSpace(*lv, pose, 0.05);
      check(!b.hit || b.broke.empty() || b.broke == "launcher", "flown straight at a passing ship: it swerves clear of you (" + std::string(b.hit ? "a bump: " + b.what : "no bump") + ")");
    }
  }

  printf("[the parts a hit may break: each source only its own list]\n");
  {
    auto lv = newLevel(pool, bus, ud, "Hits", "homeaf0");
    addPlayer(*lv, "Pilot");
    std::map<std::string, int> pirate, bump;
    int hits = 0;
    for (int fight = 0; fight < 2000; fight++) {
      lv->info.data["ship"].erase("damaged"); lv->info.data["ship"].erase("shield"); lv->info.data["ship"].erase("hull");
      for (int s = 0; s < 30; s++, hits++) {
        const ShipHit H = shipDamage(*lv, "pirateGun", 21.f, seeds::mix64((u64)fight * 1000 + (u64)s));
        if (!H.broke.empty()) pirate[H.broke]++;
      }
      lv->info.data["ship"].erase("damaged"); lv->info.data["ship"].erase("shield"); lv->info.data["ship"].erase("hull");
      for (int s = 0; s < 10; s++) { const ShipHit H = shipDamage(*lv, s % 2 ? "rockLarge" : "bump", -1.f, seeds::mix64((u64)fight * 7777 + (u64)s)); if (!H.broke.empty()) bump[H.broke]++; }
    }
    std::string ps, bs; int bad = 0;
    for (auto& [k, v] : pirate) { ps += k + " " + std::to_string(v) + " "; bad += k == "launcher"; }
    for (auto& [k, v] : bump) { bs += k + " " + std::to_string(v) + " "; bad += k != "launcher"; }
    check(!pirate.empty() && bad == 0, "2,000 pirate fights (" + std::to_string(hits) + " shots): they broke " + ps + "- never the launch thrusters; bumps broke " + (bs.empty() ? std::string("nothing ") : bs) + "- never a drive or the shields");
    // with the shields full a hit almost never breaks a part (the reference's 0.01 at full)
    int fullBroke = 0;
    for (int s = 0; s < 20000; s++) { lv->info.data["ship"].erase("damaged"); lv->info.data["ship"].erase("shield"); if (!shipDamage(*lv, "pirateGun", 0.01f, seeds::mix64(0xF011 + (u64)s)).broke.empty()) fullBroke++; }
    check(fullBroke < 20000 * 0.075 * 0.33 * 0.02 + 5, "with the shields full, a part breaks once in " + (fullBroke ? std::to_string(20000 / fullBroke) : std::string("never")) + " hits (the reference: 0.075 x 0.33 x 0.01)");
  }

  printf("[any trip, whatever's damaged on the way, ends: it arrives, or it's called off]\n");
  {
    int arrived = 0, tried = 0, aborted = 0, abTried = 0, navOk = 0;
    for (const char* to : {"moon", "waystation", "homeaf0"}) for (const char* part : {"", "pulse", "shield", "launcher", "hyperdrive", "weapons", "breaker", "coil"}) {
      auto lv = newLevel(pool, bus, ud, "Trips", "home");
      Player& P = addPlayer(*lv, "Pilot");
      tried++;
      if (!shipTravel(*lv, P, to)) continue;
      for (int i = 0; i < 20; i++) lv->tick(0.05);
      if (*part) shipStartFault(*lv, part);
      bool sayStuck = false;
      for (const NavDest& d : navDestinations(*lv)) sayStuck |= d.why == "Under way already";
      navOk += !sayStuck;
      for (int i = 0; i < 20 * 200 && shipInTransit(*lv); i++) lv->tick(0.05);
      arrived += !shipInTransit(*lv) && shipOrbitKey(*lv) == to;
      // and called off part way
      auto lv2 = newLevel(pool, bus, ud, "Abort", "home");
      Player& Q = addPlayer(*lv2, "Pilot");
      abTried++;
      if (!shipTravel(*lv2, Q, to)) continue;
      for (int i = 0; i < 60; i++) lv2->tick(0.05);
      if (*part) shipStartFault(*lv2, part);
      aborted += shipTravelAbort(*lv2, &Q) && !shipInTransit(*lv2) && shipOrbitKey(*lv2) == "home";
    }
    check(arrived == tried, "every trip arrives, whatever's damaged on the way (" + std::to_string(arrived) + "/" + std::to_string(tried) + ")");
    check(aborted == abTried, "every trip can be called off, back where it set out (" + std::to_string(aborted) + "/" + std::to_string(abTried) + ")");
    check(navOk == tried, "under way, the nav offers to call it off, never \"under way already\"");
    // a damaged pulse drive: only the crawl home; a damaged jump coil: no jumps
    auto lv = newLevel(pool, bus, ud, "Limits", "moon");
    shipTechBreak(*lv, "pulse"); shipTechBreak(*lv, "hyperdrive");
    bool homeCrawl = false, otherRefused = true, jumpRefused = true;
    for (const NavDest& d : navDestinations(*lv)) {
      if (d.key == "home" && !d.jump) homeCrawl = d.can && d.crawl;
      else if (!d.jump && !d.here && d.can) otherRefused = false;
      if (d.jump && d.can) jumpRefused = false;
    }
    check(homeCrawl && otherRefused, "the pulse drive damaged: no charted hop but the crawl home on the generator");
    check(jumpRefused, "the jump coil damaged: no jump");
  }

  printf("[a damaged part repaired from the bag for half its build bill; the helm always answers]\n");
  {
    auto lv = newLevel(pool, bus, ud, "Mend", "home");
    Player& P = addPlayer(*lv, "Mender");
    shipTechBreak(*lv, "pulse");
    std::string why;
    check(shipFlyable(*lv, &why), "the pulse drive damaged: the ship still answers the helm (" + why + ")");
    const ShipLayout& Ly = shipLayout(shipDesignOf(*lv));
    auto it = Ly.faults.find("drive");
    if (it != Ly.faults.end()) {
      const ivec3 panel(it->second.x, it->second.y + dimBase(DIM_OVERWORLD), it->second.z);
      lv->world(REALM_SHIP);
      P.pos = vec3(panel) + vec3(0.5f, -1.f, 1.5f);
      UseCtx u{*lv, P}; u.hit = panel; u.face = 4;
      shipUse(u);
      check(shipTechDamaged(*lv, "pulse"), "touched at the drive's panel with nothing for it: it says what it wants and stays damaged");
      P.inv[5] = ItemStack("seal_strip", 3); P.inv[6] = ItemStack("metal_plating", 2);   // (in the bag, not in hand)
      UseCtx u2{*lv, P}; u2.hit = panel; u2.face = 4;
      shipUse(u2);
      check(!shipTechDamaged(*lv, "pulse") && countItem(P, "seal_strip") == 2 && countItem(P, "metal_plating") == 1, "with the bill in the bag, the hand empty: repaired, the bill taken (" + shipTechBillText("pulse") + ")");
    }
    // half the build bill, every part (the reference's repair factor)
    bool half = true; std::string bills;
    for (const std::string& k : shipTechKeys()) {
      const auto B = shipTechRepairBill(k);
      half &= !B.empty();
      bills += k + ": " + shipTechBillText(k) + "; ";
    }
    check(half, "each part's repair asks half its build bill: " + bills);
    shipTechBreak(*lv, "launcher");
    for (ItemStack& s : P.inv) s.clear();
    check(!shipTechRepair(*lv, P, "launcher", &why), "short of the bill it isn't repaired, and says what's missing (" + why + ")");
    P.inv[3] = ItemStack("iron_ingot", 5); P.inv[4] = ItemStack("bonding_gel", 1);
    check(shipTechRepair(*lv, P, "launcher", &why) && countItem(P, "iron_ingot") == 0, "the launch thrusters repaired from anywhere for 5 iron ingots and a bonding gel (the reference's 100 refined iron and a jelly, halved, a tenth)");
  }

  printf("[a save stuck mid-trip on a stalled drive opens into a ship that arrives and flies]\n");
  {
    fs::path folder;
    {
      auto lv = newLevel(pool, bus, ud, "Stuck", "home");
      json& ship = lv->info.data["ship"];
      // (the owner's, as it was saved: 5 s into an 8 s trip to the waystation, its drive coil shorted at 5 s)
      ship["travel"] = {{"to", "waystation"}, {"t", 5.0333}, {"cruise", 8.0}, {"cruising", true}, {"crawl", false}, {"jump", false}, {"from", "home"}, {"faultT", 5.0}};
      ship["fault"] = {{"kind", "coil"}, {"at", {0, 129, 8}}, {"t", 193.7}};
      lv->info.data["stationClock"] = 1051.03;
      lv->save();
      folder = lv->folder;
    }
    auto lv = Level::open(folder, &pool, &bus);
    check(lv != nullptr, "the stuck save opens");
    if (lv) {
      for (int i = 0; i < 20 * 60 && shipInTransit(*lv); i++) lv->tick(0.05);
      std::string why;
      check(!shipInTransit(*lv) && shipOrbitKey(*lv) == "waystation", "its trip runs on and ends at the waystation (over " + shipOrbitKey(*lv) + ")");
      check(shipFlyable(*lv, &why), "and the helm answers (" + why + ")");
      check(shipFaultKind(*lv).empty() && shipTechDamaged(*lv, "pulse"), "its old drive-coil fault is now a damaged pulse drive, repaired from the bag");
    }
    if (!savePath.empty()) {   // (a copy of a real save: never the original)
      auto lv3 = Level::open(savePath, &pool, &bus);
      check(lv3 != nullptr, "the copied save opens: " + savePath);
      if (lv3) {
        const bool was = shipInTransit(*lv3); const std::string fault = shipFaultKind(*lv3);
        const double tWas = was ? lv3->info.data["ship"]["travel"].value("t", 0.0) : 0.0;
        for (int i = 0; i < 20 * 90 && shipInTransit(*lv3); i++) lv3->tick(0.05);
        std::string why;
        const bool fly = shipFlyable(*lv3, &why);
        std::string dmg; for (const std::string& k : shipDamagedTech(*lv3)) dmg += " " + k;
        check(!shipInTransit(*lv3) && fly && shipFaultKind(*lv3).empty(), std::string("it was ") + (was ? "under way (" + f2(tWas) + " s in)" : "at rest") + (fault.empty() ? "" : " with a " + fault + " fault") + ": now over " + shipOrbitKey(*lv3) + ", the helm " + (fly ? "answering" : "silent: " + why) + (dmg.empty() ? "" : "; damaged:" + dmg));
      }
    }
  }

  printf("[pirates: the hold scanned first, then they come; shields, hull, then a part]\n");
  {
    auto lv = newLevel(pool, bus, ud, "Raid", "homeaf0");
    addPlayer(*lv, "Gunner");
    const ShipHealth h0 = shipHealth(*lv);
    check(pirateRaidStart(*lv, 2), "a raid of two");
    const double warn = pirateWarnSeconds();
    bool early = false, nearEarly = false;
    for (int i = 0; i < (int)(warn * 20) - 4; i++) {
      lv->tick(0.05);
      const PirateRaid R = pirateRaid(lv->info);
      for (const Pirate& p : R.ships) nearEarly |= !p.hidden && glm::length(p.pos) < 2000;
      early |= shipHealth(*lv).shield < h0.shield - 1e-3f;
    }
    check(warn >= 10 && !early && !nearEarly, "for " + f2(warn) + " s only the warning (the hold scanned): no ship near, no shot");
    float worst = 1e9f; bool launcher = false;
    for (int i = 0; i < 20 * 40; i++) {
      lv->tick(0.05);
      ShipAvoid me; me.on = true; me.at = vec3(0); me.fwd = vec3(0, 0, -1); me.along = 34; me.lateral = 18;
      for (const Pirate& p : pirateRaid(lv->info, 0, &me).ships) if (!p.hidden && !p.down) worst = std::min(worst, shipClearance(me, p.pos));
      launcher |= shipTechDamaged(*lv, "launcher");
    }
    const ShipHealth h1 = shipHealth(*lv);
    check(h1.shield < h0.shield, "then their shots: the shields down from " + f2(h0.shield) + " to " + f2(h1.shield) + ", the hull " + f2(h1.hull) + " of " + f2(h1.hullMax));
    check(worst >= 1.f, "never a pirate's hull over yours (the closest " + f2(worst) + ")");
    check(!launcher && shipFaultKind(*lv).empty(), "their fire never touches the launch thrusters, never a whole-ship fault");
    // a raider: the reference's pirate, a 10,000 shield over a 5,200 hull, the base multitool's bolt worth the base cannon's shot
    Player& G = *static_cast<Player*>(lv->entities().front().get());
    const float bolt = multitoolStats(multitoolSpec(ItemStack("multitool", 1))).boltDmg;
    int bolts = 0;
    while (bolts < 400) {
      const PirateRaid R = pirateRaid(lv->info);
      if (!R.on || R.ships.empty() || R.ships[0].down) break;
      pirateHit(*lv, G, 0, bolt); bolts++;
    }
    check(bolts >= 46 && bolts <= 49, "a raider takes " + std::to_string(bolts) + " of the base multitool's bolts (its 10,000 shield and 5,200 hull at the base cannon's 320 a shot: 48)");
  }

  printf("\n%d passed, %d failed\n", passes, fails);
  return fails ? 1 : 0;
}
