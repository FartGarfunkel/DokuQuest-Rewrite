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
      for (auto& [k, c] : rockYield(u).items) if (k == Y["fuel"]["fuel"].get<std::string>()) fuelRock += c >= 3 && c <= 5;
    }
    auto near = [&](int got, double want, double tol = 0.02) { return std::fabs(got / (double)n - want) <= tol; };
    check(mainOk == n, "a common rock: 3-5 of its main metal, every time");
    check(near(second, 0.2) && near(fuel, 0.5) && near(geode, 0.2), "its second metal " + f2(second / (double)n) + " (0.2), its fuel " + f2(fuel / (double)n) + " (0.5), a geode " + f2(geode / (double)n) + " (0.2)");
    check(rareOk == n && near(rareGeode, 0.2) && locator < n * 0.02, "a rare rock: 5-10 of its rare metal, a geode " + f2(rareGeode / (double)n) + " (0.2), a locator " + f2(locator / (double)n) + " (0.005)");
    check(fuelRock == n, "a fuel rock: the reference's ten times its fuel, in cells' tens (3-5 crude)");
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
    const int goldBefore = count("gold_nugget");
    float secs = 0; bool broke = false;
    for (int i = 0; i < 20 * 20 && !broke; i++) { spaceRockBeamHost(*lv, P, F->key, target, 0.05f); secs += 0.05f; broke = rockMined(lv->info, F->key, target); }
    const float want2 = rockBeamSeconds(R[target].kind, multitoolStats(multitoolSpec(P.held())).speed);
    check(broke && std::fabs(secs - want2) < 0.11f, "held on it " + f2(secs) + " s (" + f2(want2) + "): it breaks");
    const RockYield y = rockYield(R[target]);
    int want3 = 0; for (auto& [k, n] : y.items) if (k == "gold_nugget") want3 += n;
    check(count("gold_nugget") == goldBefore + want3 && rocksMined(lv->info, F->key) == 1, "its things in the bag (" + std::to_string(want3) + " gold), the rock gone");
    check(!fieldRayRock(*lv, P.pos + vec3(0, P.eye, 0), way, 8.f, rk, hit) || rk != target, "the beam passes where it was");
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

  printf("\n%d passed, %d failed\n", passes, fails);
  return fails ? 1 : 0;
}
