// tools/test_space_places.cpp — the places in a system's space (stream 10; gen/asteroids.h, sim/space_places.h): their keys,
// each system's fields and derelict made the same every time and where the reference allows them (off a world, past its
// clear zone), the rocks in clusters at each kind's spacing, their sizes and what they give over thousands of rocks at the
// reference's odds, the beam's time; then on a level: the nav table's places, the ship going to a field, the sky from there
// real (the field's place in the system, its world below), a rock mined by the beam (its things in the bag, gone, back after
// its time), a spacewalker kept out of the rocks.
// Run: build/test_space_places [--userdir dir]
#include "gen/asteroids.h"
#include "gen/galaxy.h"
#include "gen/space_bodies.h"
#include "sim/space_places.h"
#include "sim/derelict.h"
#include "sim/space_traffic.h"
#include "sim/ship_modules.h"
#include "sim/ship_hold.h"
#include "sim/ship_alerts.h"
#include "sim/suit.h"
#include "sim/ship_salvage.h"
#include "gen/derelict_realm.h"
#include "world/world.h"
#include <deque>
#include <thread>
#include <chrono>
#include "sim/system_model.h"
#include "sim/ship.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/events.h"
#include "sim/station_traffic.h"
#include "core/init.h"
#include "core/registry.h"
#include "core/tech_modules.h"
#include "common/threadpool.h"
#include "common/fs.h"
#include "world/dims.h"
#include <cstdio>
#include <map>
#include <set>
#include <string>

using namespace dq;
static int passes = 0, fails = 0;
static void check(bool ok, const std::string& what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str()); (ok ? passes : fails)++; }
static std::string f2(double v) { char b[32]; snprintf(b, sizeof b, "%.3f", v); return b; }

int main(int argc, char** argv) {
  std::string ud = "build/scratch/dq-test-space-places";
  for (int i = 1; i < argc; i++) if (std::string(argv[i]) == "--userdir" && i + 1 < argc) ud = argv[++i];
  std::error_code ec; fs::remove_all(ud, ec);
  CoreOptions co; co.server = true; co.userDirOverride = ud;
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }
  const json& AS = spacePlacesData()["asteroids"];

  printf("[the places' keys]\n");
  {
    SpacePlaceKey k;
    check(parseSpacePlace("homeaf0", k) && k.system == "home" && k.kind == 'f' && k.index == 0, "homeaf0: the home system's first field");
    check(parseSpacePlace("s3af12", k) && k.system == "s3" && k.kind == 'f' && k.index == 12, "s3af12: a near star's field");
    check(parseSpacePlace("s1048923745dr", k) && k.system == "s1048923745" && k.kind == 'd', "an open star's derelict");
    bool none = true; for (const char* s : {"home", "s3", "s3p1", "s3st", "waystation", "homeafx", "moon", "homeaf", "s3drx"}) none &= !isSpacePlaceKey(s);
    check(none, "worlds, stations and odd keys are none of them");
    check(galaxySystemKeyOf("s3af1") == "s3" && galaxySystemKeyOf("homedr") == "home" && galaxySystemKeyOf("homeaf2") == "home", "the galaxy finds a place's star");
  }

  const i32 seed = seedFromString("hello");
  setGalaxySeed(seed); setFarLandVersions(json::object()); setGalaxyRealms(json::object());

  printf("[each system's places: the same every time, off its worlds, past their clear zone]\n");
  {
    const auto A = systemSpacePlaces("home", seed), B = systemSpacePlaces("home", seed);
    bool same = A.size() == B.size();
    for (size_t i = 0; same && i < A.size(); i++) same = A[i].key == B[i].key && A[i].at == B[i].at && A[i].field.seed == B[i].field.seed;
    int fields = 0, derelicts = 0; for (const SpacePlace& p : A) (p.kind == 'f' ? fields : derelicts)++;
    check(same && fields >= 1 && derelicts == 1, "the home system: " + std::to_string(fields) + " fields and its derelict, the same twice");
    check(!A.empty() && A[0].key == "homeaf0" && A[0].body == "home", "its first field off the home world");
    const double ff = AS.value("fieldFrom", 15000.0), ft = AS.value("fieldTo", 32000.0);
    int okD = 0, all = 0;
    for (const char* sys : {"home", "s0", "s1", "s2", "s3", "s4", "s5"}) for (const SpacePlace& p : systemSpacePlaces(sys, seed)) {
      if (p.kind != 'f') continue;
      all++;
      const double d = glm::length(p.at) - p.field.worldRadius;
      if (d >= ff - 1 && d <= ft + 1) okD++;
    }
    check(all > 7 && okD == all, "every field " + f2(ff) + "-" + f2(ft) + " blocks out from its world's ground (" + std::to_string(okD) + "/" + std::to_string(all) + ")");
    std::set<std::string> other; for (const SpacePlace& p : systemSpacePlaces("home", seed + 1)) other.insert(p.key + f2(p.at.x));
    std::set<std::string> mine; for (const SpacePlace& p : A) mine.insert(p.key + f2(p.at.x));
    check(other != mine, "another world's seed, other places");
    const auto S0 = systemSpacePlaces("s0", seed);
    const SpacePlace* s0 = nullptr; for (const SpacePlace& p : S0) if (p.kind == 'f') { s0 = &p; break; }
    check(s0 && spacePlace(s0->key, seed) && spacePlace(s0->key, seed)->key == s0->key && systemOfWorld(s0->key) && systemOfWorld(s0->key)->key == "s0", "a near star's field found by its key, at its star");
  }

  printf("[the rocks: clusters at the reference's spacing, sizes, the clear zones]\n");
  const SpacePlace* F = spacePlace("homeaf0", seed);
  {
    check(F != nullptr, "the home world's field");
    const auto C = fieldClusters(F->field);
    std::map<int, std::set<std::tuple<int, int, int>>> cells; std::map<int, int> per;
    bool unique = true; double minGap[RK_COUNT] = {1e9, 1e9, 1e9, 1e9};
    for (const RockCluster& c : C) { unique &= cells[c.kind].insert({c.cell.x, c.cell.y, c.cell.z}).second; per[c.kind]++; }
    for (size_t i = 0; i < C.size(); i++) for (size_t j = i + 1; j < C.size(); j++) if (C[i].kind == C[j].kind) minGap[C[i].kind] = std::min(minGap[C[i].kind], glm::distance(C[i].at, C[j].at));
    const char* K[] = {"common", "fuel", "large", "rare"};
    std::string gaps; bool spaced = true;
    for (int k = 0; k < RK_COUNT; k++) {
      if (!per[k]) continue;
      const double sp = AS["kinds"][K[k]].value("spacing", 0.0);
      spaced &= minGap[k] >= 0.4 * sp - 1;
      gaps += std::string(" ") + K[k] + " " + std::to_string(per[k]) + " (" + std::to_string((int)sp) + ": nearest " + (minGap[k] < 1e8 ? std::to_string((int)minGap[k]) : "-") + ")";
    }
    check(unique && per[RK_COMMON] > 0 && spaced, "one cluster a cell of its kind's grid, none closer than its spacing's jitter allows:" + gaps);
    bool commonHere = false; for (const RockCluster& c : C) commonHere |= c.kind == RK_COMMON && glm::length(c.at) < AS["kinds"]["common"].value("spacing", 3225.0);
    check(commonHere, "the ship parks in the thick of its common rocks (a cluster in its own cell)");
    const auto R1 = fieldRocks(F->field), R2 = fieldRocks(F->field);
    bool same = R1.size() == R2.size(); for (size_t i = 0; same && i < R1.size(); i++) same = R1[i].at == R2[i].at && R1[i].seed == R2[i].seed && R1[i].r == R2[i].r;
    check(same && R1.size() > 200 && R1.size() <= (size_t)AS.value("drawMost", 2600), "the rocks made the same twice (" + std::to_string(R1.size()) + ")");
    const double clear = AS.value("worldClear", 10000.0), park = AS.value("parkClear", 24.0);
    int inZone = 0, inPark = 0, near = 0, sorted = 1; float last = 0;
    for (const Rock& r : R1) {
      if (glm::length(F->field.centre + glm::dvec3(r.at)) < F->field.worldRadius + clear) inZone++;
      if (glm::length(r.at) < park) inPark++;
      if (glm::length(r.at) < 100) near++;
      sorted &= glm::length(r.at) >= last - 1e-3f; last = glm::length(r.at);
    }
    check(inZone == 0, "none within the world's clear zone (10,000 past its ground)");
    check(inPark == 0 && near >= 8 && sorted, "the parking spot clear, " + std::to_string(near) + " rocks a short spacewalk off, nearest first");
    // sizes: the kind's scale over the rock's radius, most of them small
    std::vector<float> com; for (const Rock& r : R1) if (r.kind == RK_COMMON && glm::length(r.at) > 200) com.push_back(r.r);
    std::sort(com.begin(), com.end());
    const double base = AS.value("baseRadius", 53.0) * 0.28;
    check(!com.empty() && com.front() >= base * 0.25 - 0.01 && com.back() <= base * 1.6 + 0.01 && com[com.size() / 2] < base * 0.5,
          "common rocks " + f2(base * 0.25) + " to " + f2(base * 1.6) + " across their radius, the middle one small (" + f2(com.empty() ? 0 : com[com.size() / 2]) + ")");
  }

  printf("[what a rock gives, over ten thousand of each]\n");
  {
    const json& Y = AS["yields"];
    int n = 10000, mainOk = 0, second = 0, fuel = 0, geode = 0, rareOk = 0, rareGeode = 0, locator = 0, fuelRock = 0;
    for (int i = 0; i < n; i++) {
      Rock r; r.kind = RK_COMMON; r.seed = (u32)(i * 2654435761u + 17);
      const RockYield y = rockYield(r);
      for (auto& [k, c] : y.items) {
        if (k == Y["common"]["main"].get<std::string>()) mainOk += c >= 3 && c <= 5;
        if (k == Y["common"]["second"].get<std::string>()) second++;
        if (k == Y["common"]["fuel"].get<std::string>()) fuel++;
      }
      geode += !y.goods.empty();
      Rock q = r; q.kind = RK_RARE;
      const RockYield yr = rockYield(q);
      for (auto& [k, c] : yr.items) if (k == Y["rare"]["main"].get<std::string>()) rareOk += c >= 5 && c <= 10;
      rareGeode += !yr.goods.empty(); locator += yr.locator;
      Rock u = r; u.kind = RK_FUEL;
      const double fm = Y["fuel"].value("fuelMul", 1.0) / Y["fuel"].value("fuelUnit", 1.0);   // (3-5 of the reference's, in our fuel's own units: crude's tens, void ice's sevens)
      for (auto& [k, c] : rockYield(u).items) if (k == Y["fuel"]["fuel"].get<std::string>()) fuelRock += c >= std::max(1L, std::lround(3 * fm)) && c <= std::lround(5 * fm);
    }
    auto near = [&](int got, double want, double tol = 0.02) { return std::fabs(got / (double)n - want) <= tol; };
    check(mainOk == n, "a common rock: 3-5 of its main metal, every time");
    check(near(second, 0.2) && near(fuel, 0.5) && near(geode, 0.2), "its second metal " + f2(second / (double)n) + " (0.2), its fuel " + f2(fuel / (double)n) + " (0.5), a geode " + f2(geode / (double)n) + " (0.2)");
    check(rareOk == n && near(rareGeode, 0.2) && locator < n * 0.02, "a rare rock: 5-10 of its rare metal, a geode " + f2(rareGeode / (double)n) + " (0.2), a locator " + f2(locator / (double)n) + " (0.005)");
    check(fuelRock == n, "a fuel rock: the reference's ten times its fuel, in our fuel's units (3-5 crude, 4-7 void ice)");
    bool items = true; for (const char* k : {"gold_nugget", "crushed_silver", "crude_lump", "nebulite_shard"}) items &= reg().item(k) != nullptr;
    check(items, "every thing a rock gives is one of ours");
    const float s = rockBeamSeconds(RK_COMMON, 6);
    check(s > 3.5f && s < 7.f && rockBeamSeconds(RK_RARE, 6) > s && !rockMineable(RK_LARGE), "a Mk1's beam breaks a common rock in " + f2(s) + " s, a rare one slower; the landmarks don't break");
  }

  printf("[on a level: the nav table, the trip, the sky from the field, mining by hand]\n");
  {
    ThreadPool pool(2); EventBus bus;
    LevelInfo li; li.name = "PlacesTest"; li.seedText = "hello"; li.rules = json{{"shipStart", true}, {"shipDesign", "scout"}, {"shipFaults", 0}};
    auto lv = Level::create(fs::path(ud) / "saves", li, &pool, &bus);
    json& ship = lv->info.data["ship"];
    ship["power"] = true; ship["orbit"] = "home"; ship["level"] = 8; ship["fuel"] = 40;
    auto pl = std::make_unique<Player>(); pl->name = "Miner"; pl->realm = REALM_SHIP;
    Player& P = *static_cast<Player*>(lv->spawn(std::move(pl)));
    P.data["ship"] = json::object();
    const auto D = navDestinations(*lv);
    const NavDest* fd = nullptr; const NavDest* dd = nullptr;
    for (const NavDest& d : D) { if (d.key == "homeaf0") fd = &d; if (d.key == "homedr") dd = &d; }
    check(fd && fd->can && fd->cost == 1 && fd->seconds > 0, "the nav table lists the rocks off the home world: a short hop (" + (fd ? std::to_string(fd->cost) + " cell, " + f2(fd->seconds) + " s" : std::string("none")) + ")");
    check(dd && dd->can, "and the derelict freighter");
    check(shipTravel(*lv, P, "homeaf0"), "set off for the field");
    for (int i = 0; i < 20 * 120 && shipInTransit(*lv); i++) lv->tick(0.05);
    check(!shipInTransit(*lv) && shipOrbitKey(*lv) == "homeaf0" && shipField(*lv) && shipOrbitRealm(*lv) == REALM_SHIP, "arrived, parked among the rocks (nothing under the ship to beam to)");
    // the sky from there: its eye at the field's place in the system, the home world below where it is
    glm::dvec3 at, home; glm::dmat3 fr;
    const bool posOk = spacePlacePosition(lv->info, "homeaf0", at, &fr) && placePosition("home", lv->info, home);
    const SystemSkyView V = systemSkyView(lv->info, "homeaf0", true);
    const double dist = glm::distance(at, home) * SPACE_BLOCKS_PER_UNIT, want = glm::length(F->at);
    check(posOk && std::fabs(dist - want) < 1.0 && glm::distance(V.eye, at) < 1e-9, "the field in the system " + f2(dist) + " blocks from the home world's middle (" + f2(want) + "), the sky seen from there");
    const glm::dvec3 downSys = home - at;
    const vec3 downSky = vec3(glm::normalize(glm::dmat3(V.eclToSky) * downSys));
    check(V.here >= 0 && glm::dot(downSky, V.belowDir) > 0.999f && std::fabs(V.belowDist - dist / (homeSystem().bodies[V.here].radius * SPACE_BLOCKS_PER_UNIT)) < 0.01,
          "the home world below in the sky, its way and its size from there (" + f2(V.belowDist) + " radii)");
    check(placeDistance("homeaf0", "moon", lv->info) > 0 && systemOfPlace("homeaf0") == &homeSystem(), "its distance to the Moon, in the home system");
    // mining: a Mk1 multitool's beam held on the nearest rock till it breaks
    const std::vector<Rock>& R = spaceFieldRocks(*F);
    int target = -1; for (size_t i = 0; i < R.size(); i++) if (rockMineable(R[i].kind)) { target = (int)i; break; }
    const vec3 mid = shipRealmMiddle(*lv);
    const vec3 c = mid + R[target].at;
    const vec3 way = glm::normalize(R[target].at);
    P.pos = c - way * (R[target].r + 3.f) - vec3(0, P.eye, 0);
    P.inv[P.selected] = makeMultitool(7, CLS_C, 1);
    int rk = -1; vec3 hit;
    const bool rayOk = fieldRayRock(*lv, P.pos + vec3(0, P.eye, 0), way, 8.f, rk, hit);
    check(rayOk && rk == target, "the beam aimed at the nearest rock meets it (rock " + std::to_string(rk) + ")");
    auto count = [&](const std::string& k) { int n = 0; for (const ItemStack& s : P.inv) if (!s.empty() && s.id == k) n += s.n; return n; };
    const RockYield y = rockYield(R[target]);
    const std::string mainItem = y.items.empty() ? std::string("gold_nugget") : y.items[0].first;
    const int goldBefore = count(mainItem);
    float secs = 0; bool broke = false;
    for (int i = 0; i < 20 * 20 && !broke; i++) { spaceRockBeamHost(*lv, P, F->key, target, 0.05f); secs += 0.05f; broke = rockMined(lv->info, F->key, target); }
    const float want2 = rockBeamSeconds(R[target].kind, multitoolStats(multitoolSpec(P.held())).speed);
    check(broke && std::fabs(secs - want2) < 0.11f, "held on it " + f2(secs) + " s (" + f2(want2) + "): it breaks");
    int want3 = 0; for (auto& [k, n] : y.items) if (k == mainItem) want3 += n;
    check(want3 > 0 && count(mainItem) == goldBefore + want3 && rocksMined(lv->info, F->key) == 1, "its things in the bag (" + std::to_string(want3) + " " + mainItem + "), the rock gone");
    check(!fieldRayRock(*lv, P.pos + vec3(0, P.eye, 0), way, 8.f, rk, hit) || rk != target, "the beam passes where it was");
    // the ship's cannon breaks a rock (sim/ship_fly.cpp: enough bolts on it): its yield goes into the hold, the rock gone
    {
      int gun = target + 1; while (gun < (int)R.size() && (!rockMineable(R[(size_t)gun].kind) || rockMined(lv->info, F->key, gun))) gun++;
      const RockYield yg = rockYield(R[(size_t)gun]);
      const std::string gItem = yg.items.empty() ? std::string() : yg.items[0].first;
      const int inHold = gItem.empty() ? 0 : shipHoldCount(*lv, gItem);
      const std::string got = spaceRockBreakToHold(*lv, F->key, gun, mid + R[(size_t)gun].at);
      check(!got.empty() && rockMined(lv->info, F->key, gun) && (gItem.empty() || shipHoldCount(*lv, gItem) > inHold),
            "a rock broken by the ship's cannon: into the hold " + got + ", the rock gone");
      check(spaceRockBreakToHold(*lv, F->key, gun, mid).empty(), "a rock already broken gives nothing more");
      lv->info.data["spaceplaces"]["mined"][F->key].erase(std::to_string(gun));   // (back for the rest of the tests)
    }
    // a spacewalker drifting into a rock is kept to its surface
    int other = target + 1; while (other < (int)R.size() && !rockMineable(R[(size_t)other].kind)) other++;
    const vec3 c2 = mid + R[(size_t)other].at;
    P.pos = c2 - vec3(0, P.h * 0.5f, 0); P.vel = vec3(0, 0, 3);
    lv->tick(0.05);
    const float d2 = glm::distance(P.pos + vec3(0, P.h * 0.5f, 0), c2);
    check(d2 >= R[(size_t)other].r * 0.88f, "a spacewalker inside a rock is put out on its surface (" + f2(d2) + " of " + f2(R[(size_t)other].r) + ")");
    // back after its time
    lv->info.data["stationClock"] = stationClock(lv->info) + AS.value("regrowSeconds", 1800.0) + 1;
    check(!rockMined(lv->info, F->key, target), "a new rock in its place after " + std::to_string((int)AS.value("regrowSeconds", 1800.0)) + " s");
    // the record a guest is sent with the story's state
    check(lv->info.data.contains("spaceplaces"), "the mined rocks kept in the world's record (sent to guests)");
    // the tether reaches out to the rocks while it's parked here
    float pull = 0, catchAt = 0; shipTetherRange(*lv, pull, catchAt);
    float maxNear = 0; for (const Rock& r : R) if (glm::length(r.at) < 100) maxNear = std::max(maxNear, glm::length(r.at) + r.r);
    check(pull >= maxNear && catchAt > pull, "the ship's tether reaches every rock by the parking spot (" + f2(maxNear) + " < " + f2(pull) + ")");
  }

  printf("[derelict freighters: the reference's layouts, 6-10 rooms, every one reachable, its stores and hazards]\n");
  {
    const json& DRJ = spacePlacesData()["derelict"];
    int plans = 0, roomsOk = 0, mainOk = 0, needOk = 0, reachOk = 0, storeOk = 0, hazOk = 0; std::string bad;
    std::map<std::string, int> kinds;
    for (auto& [layout, L] : DRJ["layouts"].items()) for (u64 sd = 1; sd <= 12; sd++) {
      const u64 seed = sd * 0x9E3779B97F4A7C15ull + layout.size();
      const DerelictPlan& P = derelictPlan(seed, layout);
      plans++;
      const int n = (int)P.rooms.size();
      if (n >= 6 && n <= 10) roomsOk++; else bad += " " + layout + ":" + std::to_string(n);
      if (P.mainRooms() == L.value("rooms", 7) && P.rooms[0].kind == "hangar" && P.rooms[(size_t)P.mainRooms() - 1].kind == "end") mainOk++;
      bool need = true;
      for (auto& [k, c] : L["need"].items()) { int got = 0; for (const DerelictRoom& r : P.rooms) got += !r.branch && r.kind == k; need &= got >= c.get<int>(); }
      needOk += need;
      for (const DerelictRoom& r : P.rooms) kinds[r.kind]++;
      // every room's air reached on foot from where you beam in (a flood over the plan's air, its floor under it)
      std::set<std::tuple<int, int, int>> seen; std::deque<ivec3> q;
      const ivec3 s0 = ivec3(glm::floor(P.arrival));
      q.push_back(s0); seen.insert({s0.x, s0.y, s0.z});
      auto airAt = [&](int x, int y, int z) { return derelictPlanBlock(seed, layout, x, y, z) == 0 || !reg().block(derelictPlanBlock(seed, layout, x, y, z)).solid; };
      while (!q.empty() && seen.size() < 200000) {
        const ivec3 c = q.front(); q.pop_front();
        const ivec3 N[4] = {{1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}};
        for (const ivec3& d : N) {
          const ivec3 m = c + d;
          if (m.x < P.lo.x || m.x > P.hi.x || m.z < 0 || m.z > P.hi.z) continue;
          if (!airAt(m.x, m.y, m.z) || !airAt(m.x, m.y + 1, m.z) || airAt(m.x, m.y - 1, m.z)) continue;
          if (seen.insert({m.x, m.y, m.z}).second) q.push_back(m);
        }
      }
      bool all = true;
      for (const DerelictRoom& r : P.rooms) { bool in = false; for (int z = r.lo.z; z <= r.hi.z && !in; z++) for (int x = r.lo.x; x <= r.hi.x && !in; x++) in = seen.count({x, DERELICT_DECK_Y, z}) > 0; all &= in; }
      reachOk += all;
      bool st = P.stores.size() >= 6;
      for (const DerelictStore& s : P.stores) {
        st &= reg().block(derelictPlanBlock(seed, layout, s.at.x, s.at.y, s.at.z)).key == s.block;
        bool reach = false; for (const ivec3& d : {ivec3(1, 0, 0), ivec3(-1, 0, 0), ivec3(0, 0, 1), ivec3(0, 0, -1)}) reach |= seen.count({s.at.x + d.x, s.at.y, s.at.z + d.z}) > 0;
        st &= reach;
      }
      storeOk += st;
      bool hz = !P.hazards.empty(); for (const DerelictHazard& h : P.hazards) hz &= h.room > 0 && h.kind == L.value("hazard", std::string());
      hazOk += hz;
    }
    check(roomsOk == plans, "every derelict 6 to 10 rooms (" + std::to_string(roomsOk) + "/" + std::to_string(plans) + ")" + bad);
    check(mainOk == plans, "seven along the main way, the hangar first, the captain's room last");
    check(needOk == plans, "each layout's needed rooms on its main way (barracks, a small one, its bays or holds)");
    check(reachOk == plans, "every room reached on foot from where you beam in");
    check(storeOk == plans, "at least six stores in each, every one a hands-on crate, case or locker you can walk up to");
    check(hazOk == plans, "its hazards in its rooms (none in the hangar), the layout's own kind");
    std::string ks; for (auto& [k, c] : kinds) ks += " " + k + " " + std::to_string(c);
    check(kinds.count("barracks") && kinds.count("medical") && kinds.count("cargo") && kinds.count("supply"), "rooms of every kind across them:" + ks);
    // the stores' tables over a thousand rolls: the reference's one-pick odds
    int n = 2000, ammo = 0, scrap = 0, none = 0, slot = 0;
    for (int i = 0; i < n; i++) {
      const SalvageLoot L = salvageRoll("aband_crate", (u64)i * 7919 + 3);
      for (const std::string& l : L.lines) { ammo += l == "aband_crate#1"; scrap += l == "aband_crate#16"; none += l == "aband_crate#0"; }
      slot += salvageRoll("aband_slot", (u64)i).holdSlots;
    }
    double sum = 0; for (const json& l : spacePlacesData()["tables"]["aband_crate"]["lines"]) sum += l.value("chance", 0.0);
    check(std::fabs(ammo / (double)n - 65 / sum) < 0.03 && std::fabs(scrap / (double)n - 20 / sum) < 0.02, "an abandoned crate: one pick by the reference's weights (ammunition " + f2(ammo / (double)n) + " of " + f2(65 / sum) + ", rusted metal " + f2(scrap / (double)n) + ")");
    check(slot == n, "the captain's locker always holds a storage unit for the hold");
  }

  printf("[aboard the home system's derelict]\n");
  {
    ThreadPool pool(2); EventBus bus;
    LevelInfo li; li.name = "DerelictTest"; li.seedText = "hello"; li.rules = json{{"shipStart", true}, {"shipDesign", "scout"}, {"shipFaults", 0}};
    auto lv = Level::create(fs::path(ud) / "saves", li, &pool, &bus);
    json& ship = lv->info.data["ship"];
    ship["power"] = true; ship["orbit"] = "home"; ship["level"] = 8; ship["fuel"] = 40;
    auto pl = std::make_unique<Player>(); pl->name = "Boarder"; pl->realm = REALM_SHIP;
    Player& P = *static_cast<Player*>(lv->spawn(std::move(pl)));
    P.data["ship"] = json::object();
    check(shipTravel(*lv, P, "homedr"), "set off for the derelict");
    for (int i = 0; i < 20 * 120 && shipInTransit(*lv); i++) lv->tick(0.05);
    const int realm = shipOrbitRealm(*lv);
    check(!shipInTransit(*lv) && shipOrbitKey(*lv) == "homedr" && realm == REALM_DERELICT_HOME && isDerelictRealm(realm), "alongside it: the teleporter's place is its rooms (realm " + std::to_string(realm) + ")");
    shipDebugBeamDown(*lv, P);
    for (int i = 0; i < 40; i++) lv->tick(0.05);
    const DerelictPlan* DP = derelictPlanOf(*lv, realm);
    check(P.realm == realm && DP && glm::distance(P.pos, derelictArrival(*lv, realm)) < 3.f, "beamed into its hangar by the pad");
    check(placeAir(*lv, P) == PlaceAir::None && placeClimate(*lv, P).temp <= -50 && !placeClimate(*lv, P).harmless && placeGravity(*lv, P) == 1.f, "no air, a killing cold, its gravity still on");
    World& w = lv->world(realm);
    const int base = dimBase(DIM_OVERWORLD);
    {   // (its rooms streamed in round the hangar and the first store)
      const vec3 a = derelictArrival(*lv, realm), b = vec3(DP->stores.front().at) + vec3(0, (float)base, 0);
      for (int i = 0; i < 600 && !(w.isLoaded(ifloor(a.x), ifloor(a.y), ifloor(a.z)) && w.isLoaded(ifloor(b.x), ifloor(b.y), ifloor(b.z))); i++) {
        w.stream({{a, 3, false}, {b, 3, false}}, 50); w.pumpMain(50); std::this_thread::sleep_for(std::chrono::milliseconds(5));
      }
    }
    const BlockId padB = w.getBlock(DP->pad.x, DP->pad.y + base, DP->pad.z);
    check(reg().block(padB).has("teleporter"), "its beam pad there, to go back by");
    // its stores rolled as you come near (the same for everyone): walk up to the first
    const DerelictStore& S0 = DP->stores.front();
    P.pos = vec3(S0.at) + vec3(0.5f, (float)base, 1.5f);
    for (int i = 0; i < 30; i++) lv->tick(0.05);
    const json* be = w.blockEntity(S0.at.x, S0.at.y + base, S0.at.z);
    int got = 0; if (be && be->contains("items")) for (const json& it : (*be)["items"]) got += !it.is_null();
    const SalvageLoot want = salvageRoll(S0.table, S0.seed);
    check(be && !be->contains("loot") && got == (int)want.items.size(), "a " + S0.block + " near you holds its " + S0.table + " roll (" + std::to_string(got) + " things)");
    // a floater or a turret: the beam deals with it
    const DerelictHazard* hz = nullptr;
    for (const DerelictHazard& h : DP->hazards) if (h.kind == "floaters" || h.kind == "turrets") { hz = &h; break; }
    if (hz) {
      const SpacePlace* SP = derelictOfRealm(*lv, realm);
      for (int i = 0; i < 40 && !derelictHazardGone(*lv, SP->key, hz->id); i++) { P.pos = derelictHazardPos(*hz, stationClock(lv->info)) + vec3(0, 0, 6); derelictHazardHit(*lv, P, hz->id, 0.25f); }
      check(derelictHazardGone(*lv, SP->key, hz->id), "a " + hz->kind + " beamed from afar: gone");
    } else check(DP->hazard == "bugs" || DP->hazard == "slime", "its hazards (" + DP->hazard + ")");
    // back by its pad
    P.pos = derelictArrival(*lv, realm);
    shipDebugBoard(*lv, P);
    check(P.realm == REALM_SHIP, "back aboard the ship");
  }

  printf("[ships about a system: at most 15 near you, classes by the reference's weights, a pirate's colours one in ten]\n");
  {
    LevelInfo info; info.seed = seed; info.data = json::object();
    const json& TRJ = spacePlacesData()["traffic"];
    int most = 0, total = 0, samples = 0, warps = 0; std::map<std::string, int> cls; int pirates = 0;
    for (const char* place : {"home", "homeaf0", "moon", "s0p0", "s1af0"}) for (int k = 0; k < 600; k++) {
      info.data["stationClock"] = k * 7.3;
      const auto S = spaceTraffic(info, place);
      int near = 0;
      for (const SpaceShip& s : S) { near += glm::length(s.pos) <= TRJ.value("near", 10000.f); total++; cls[s.cls]++; pirates += s.pirate; warps += s.phase == SpaceShip::WARP_IN; }
      most = std::max(most, near); samples++;
    }
    check(most <= 15 && total > samples, "never more than 15 within 10,000 blocks (" + std::to_string(most) + " at most, " + f2(total / (double)samples) + " about on average)");
    check(warps > 0, "they drop out of their jumps (" + std::to_string(warps) + " seen arriving)");
    std::string cs; for (auto& [k, n] : cls) cs += " " + k + " " + f2(n / (double)total);
    check(cls["exotic"] < total * 0.02 && cls["shuttle"] > cls["exotic"] * 20 && cls["hauler"] > 0 && cls["fighter"] > 0 && cls["explorer"] > 0, "the classes by weight (the exotic rare):" + cs);
    check(std::fabs(pirates / (double)total - 0.1) < 0.04, "a pirate's colours on " + f2(pirates / (double)total) + " of them (0.1 in a quiet system)");
    info.data["stationClock"] = 1234.5;
    const auto A = spaceTraffic(info, "homeaf0"), B = spaceTraffic(info, "homeaf0");
    bool same = A.size() == B.size(); for (size_t i = 0; same && i < A.size(); i++) same = A[i].pos == B[i].pos && A[i].cls == B[i].cls;
    check(same && spaceTraffic(info, "waystation").empty(), "the same ships for everyone at the same moment (a station keeps its own)");
    int built = 0, n = 0;
    for (const char* c : {"shuttle", "hauler", "fighter", "explorer", "exotic"}) for (int look = 0; look < 4; look++) { ShipAssembly a; n++; built += spaceShipAssembly(c, look, a) && a.spine.size() >= 3 && !a.mounts.empty(); }
    check(built == n, "every class's looks put together from the ship parts (" + std::to_string(built) + "/" + std::to_string(n) + ")");
  }

  printf("[a pirate raid: where the ship is, its shots, left behind or driven off]\n");
  {
    ThreadPool pool(2); EventBus bus;
    LevelInfo li; li.name = "PirateTest"; li.seedText = "hello"; li.rules = json{{"shipStart", true}, {"shipDesign", "scout"}, {"shipFaults", 0}};
    auto lv = Level::create(fs::path(ud) / "saves", li, &pool, &bus);
    json& ship = lv->info.data["ship"];
    ship["power"] = true; ship["orbit"] = "homeaf0"; ship["level"] = 8; ship["fuel"] = 40;
    auto pl = std::make_unique<Player>(); pl->name = "Gunner"; pl->realm = REALM_SHIP;
    Player& P = *static_cast<Player*>(lv->spawn(std::move(pl)));
    P.data["ship"] = json::object();
    check(pirateRaidStart(*lv, 2), "a raid of two at the field");
    PirateRaid R = pirateRaid(lv->info);
    check(R.on && R.count == 2 && R.place == "homeaf0" && R.ships.size() == 2, "two raiders over the field");
    const float far0 = glm::length(R.ships[0].pos);
    for (int i = 0; i < 20 * (12 + 15); i++) lv->tick(0.05);   // (the reference's warning first: the hold scanned 15 s, then the red warp)
    R = pirateRaid(lv->info);
    check(far0 > 1200 && glm::length(R.ships[0].pos) < 200, "out of their flash " + f2(far0) + " off, closed in to " + f2(glm::length(R.ships[0].pos)));
    for (int i = 0; i < 20 * 14; i++) lv->tick(0.05);
    const json& on = lv->info.data["spaceplaces"]["pirates"]["on"];
    check(on.value("hits", 0) > 0, "their shots hit the ship (" + std::to_string(on.value("hits", 0)) + " hits, " + std::to_string(on.value("hull", 0)) + " through the shields)");
    // a spacewalker's bolts bring one down
    P.inv[P.selected] = makeMultitool(7, CLS_C, 1);
    int bolts = 0;   // (the reference's raider: 10,000 shield over 5,200 hull, data/space/ai_ships.json: a spacewalker's bolts, many)
    for (; bolts < 20000; bolts++) { pirateHit(*lv, P, 0, 4.f); if (pirateRaid(lv->info).ships[0].down) { bolts++; break; } }
    R = pirateRaid(lv->info);
    check(R.ships[0].down && !R.ships[1].down && bolts > 20, "a spacewalker's bolts bring the first one down in the end (" + std::to_string(bolts) + " of them: the reference's shields and hull; its salvage to the gunner)");
    // set a course: the other's left behind
    check(shipTravel(*lv, P, "home"), "set a course for home");
    lv->tick(0.05);
    check(!pirateRaid(lv->info).on, "the raid's over: left behind");
    // the alarm while one's on
    for (int i = 0; i < 20 * 30 && shipInTransit(*lv); i++) lv->tick(0.05);
    lv->info.data["ship"]["orbit"] = "homeaf0";
    pirateRaidStart(*lv, 1);
    bool alarm = false; for (const ShipAlert& a : shipAlerts(*lv, &P)) alarm |= a.key == "pirates";
    check(alarm, "the helm's alarm: PIRATES");
    // their battle over and their interest spent: they go
    for (int i = 0; i < 20 * 95; i++) lv->tick(0.05);   // (the warning 15 s, the warp 3, the battle 20, the interest 30)
    check(!pirateRaid(lv->info).on, "after their warning, their battle and their circling, they break off");
  }

  printf("\n%d passed, %d failed\n", passes, fails);
  return fails ? 1 : 0;
}
