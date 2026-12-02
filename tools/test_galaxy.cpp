// tools/test_galaxy.cpp — the endless galaxy (gen/galaxy.h): the six near stars every save already has stay exactly as
// they were (names, kinds, worlds, cards, realms); then the open galaxy around them: the same address rolls the same
// system every time, the stars as dense and as coloured as the reference's numbers say, every star with neighbours in
// a base jump, the bands toward the centre and the centre itself, the jump range from the ship's modules and boosters,
// and the realm allocator (a save visiting fifty systems keeps them all).
// Run: build/test_galaxy [--golden: print the near stars' signatures as they are now]
#include "gen/space_bodies.h"
#include "gen/planet_record.h"
#include "gen/galaxy.h"
#include "gen/trail.h"
#include "sim/ship.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/events.h"
#include "sim/station_kind.h"
#include "gen/generator.h"
#include "world/world.h"
#include "common/threadpool.h"
#include "world/dims.h"
#include <algorithm>
#include <chrono>
#include "core/init.h"
#include "gen/far_life.h"
#include "core/registry.h"
#include "common/fs.h"
#include "common/noise.h"
#include <cstdio>
#include <map>
#include <set>
#include <string>

using namespace dq;
static int passes = 0, fails = 0;
static void check(bool ok, const std::string& what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str()); (ok ? passes : fails)++; }

static u64 fnv(const std::string& s) { u64 h = 1469598103934665603ull; for (unsigned char c : s) { h ^= c; h *= 1099511628211ull; } return h; }
static std::string num(double v) { char b[32]; snprintf(b, sizeof b, "%.4f", v); return b; }
static std::string cardSig(const BodyCard& c) {
  return c.key + "|" + c.name + "|" + std::to_string(c.realm) + "|" + std::to_string(c.tier) + "|" + c.kind + "|" + c.air + "|" + num(c.gravity) + "|" +
         num(c.tempDay) + "|" + num(c.tempNight) + "|" + std::to_string(c.rad) + "|" + num(c.dayDays) + "|" + num(c.orbitA) + "|" + num(c.orbitPhase) + "|" +
         num(c.orbitIncl) + "|" + num(c.radius) + "|" + c.archetype + "|" + c.land.dump() + "|" + c.life.dump() + "|" + c.places.dump() + "|" + c.notes + "|" +
         c.skyKind + "|" + c.storms + "|" + num(c.tripSeconds) + "|" + std::to_string(c.tripOut) + "|" + std::to_string(c.tripBack);
}
static std::string starSig(const StarSystem& S) {
  std::string s = S.key + "|" + S.name + "|" + S.star + "|" + std::to_string(S.index) + "|" + std::to_string(S.ring) + "|" + std::to_string(S.station) + "|" +
                  std::to_string(S.jumpCost) + "|" + num(S.jumpSeconds) + "|" + num(S.starCol.x) + num(S.starCol.y) + num(S.starCol.z) + "|";
  for (const std::string& w : S.worlds) { const BodyCard* c = bodyCard(w); s += c ? cardSig(*c) : w + ":none"; s += "#"; }
  return s;
}

// the near stars' signatures before the galaxy (captured with --golden on the code as it was, smooth-world e614a065)
struct Golden { i32 seed; const char* key; u64 sig; };
static const Golden GOLDEN[] = {
#include "test_galaxy_golden.inc"
};

int main(int argc, char** argv) {
  bool golden = false;
  std::string ud = (fs::temp_directory_path() / "dq-test-galaxy").string();
  for (int i = 1; i < argc; i++) { const std::string a = argv[i]; if (a == "--golden") golden = true; else if (a == "--userdir" && i + 1 < argc) ud = argv[++i]; }
  std::error_code ec; fs::remove_all(ud, ec);
  CoreOptions co; co.server = true; co.userDirOverride = ud;
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }
  const i32 SEEDS[] = {424242, seedFromString("hello"), 7};

  if (golden) {
    setFarLifeEnabled(false);
    for (i32 seed : SEEDS) {
      setGalaxySeed(seed); setFarLandVersions(json::object());
      for (const StarSystem& S : starSystems()) printf("  {%d, \"%s\", 0x%016llxull},\n", seed, S.key.c_str(), (unsigned long long)fnv(starSig(S)));
      setFarLandVersions(json{{"s0p1", 1}, {"s2p0", 1}});
      for (const char* w : {"s0p1", "s2p0"}) if (const BodyCard* c = bodyCard(w)) printf("  {%d, \"%s#1\", 0x%016llxull},\n", seed, w, (unsigned long long)fnv(cardSig(*c)));
    }
    setFarLandVersions(json::object());
    return 0;
  }

  printf("[the six near stars every save has: exactly as they were]\n");
  // (as the generation core rolls them: their far life, gen/far_life.h, is the far worlds' own grounds, plants and
  // creatures on that land, checked in tools/test_far_life.cpp; their stars, worlds, orbits and lands are these)
  setFarLifeEnabled(false);
  {
    int same = 0, total = 0; std::string bad;
    for (i32 seed : SEEDS) {
      setGalaxySeed(seed); setFarLandVersions(json::object());
      std::map<std::string, u64> now;
      for (const StarSystem& S : starSystems()) now[S.key] = fnv(starSig(S));
      setFarLandVersions(json{{"s0p1", 1}, {"s2p0", 1}});
      for (const char* w : {"s0p1", "s2p0"}) if (const BodyCard* c = bodyCard(w)) now[std::string(w) + "#1"] = fnv(cardSig(*c));
      setFarLandVersions(json::object());
      for (const Golden& g : GOLDEN) if (g.seed == seed) { total++; if (now[g.key] == g.sig) same++; else bad += " " + std::to_string(seed) + ":" + g.key; }
    }
    check(total == 3 * 8 && same == total, "every near star, its worlds' cards and the old archetype lands as before (" + std::to_string(same) + "/" + std::to_string(total) + ")" + bad);
  }
  setFarLifeEnabled(true);

  const i32 seed = 424242;
  setGalaxySeed(seed); setFarLandVersions(json::object()); setGalaxyRealms(json::object());
  const glm::dvec3 H = galaxyHomePos();
  const json& GD = galaxyData();

  printf("[the open galaxy: the same address, the same system]\n");
  {
    const auto A1 = galaxyStarsNear(seed, H, 200), A2 = galaxyStarsNear(seed, H, 200);
    bool same = A1.size() == A2.size();
    for (size_t i = 0; same && i < A1.size(); i++) same = A1[i].key == A2[i].key && A1[i].pos == A2[i].pos && A1[i].cls == A2[i].cls;
    check(same && A1.size() > 10, "the stars round home, asked for twice: the same " + std::to_string(A1.size()));
    int byKey = 0, roundTrip = 0, open = 0;
    for (const GalaxyStar& g : A1) {
      GalaxyStar b; if (galaxyStar(seed, g.key, b) && b.pos == g.pos && b.cls == g.cls) byKey++;
      u32 p; if (galaxyPackedOf(g.key, p)) { open++; if (galaxyKeyOf(p) == g.key) roundTrip++; }
    }
    check(byKey == (int)A1.size(), "each star found again by its key alone, where it was and its colour (" + std::to_string(byKey) + "/" + std::to_string(A1.size()) + ")");
    check(open > 0 && roundTrip == open, "an open star's key is its address and back");
    // the same piece of the galaxy, asked for from somewhere else
    const glm::dvec3 off = H + glm::dvec3(150, 0, -120);
    std::set<std::string> a, b;
    for (const GalaxyStar& g : A1) if (glm::distance(g.pos, off) <= 120) a.insert(g.key);
    for (const GalaxyStar& g : galaxyStarsNear(seed, off, 120)) if (glm::distance(g.pos, H) <= 200) b.insert(g.key);
    check(!a.empty() && a == b, "the stars they share, asked for round another place: the same (" + std::to_string(a.size()) + ")");
    std::set<std::string> other; for (const GalaxyStar& g : galaxyStarsNear(seed + 1, H, 200)) other.insert(g.key + std::to_string(g.pos.x));
    std::set<std::string> mine; for (const GalaxyStar& g : A1) mine.insert(g.key + std::to_string(g.pos.x));
    check(other != mine, "another world's seed, another galaxy");
    // a system rolled twice is the same system
    int sys = 0, sysSame = 0;
    for (const GalaxyStar& g : A1) {
      u32 p; if (!galaxyPackedOf(g.key, p) || sys >= 20) continue;
      const StarSystem* S = starSystem(g.key); sys++;
      const StarSystem* T = starSystem(g.key);
      if (S && S == T && S->name == T->name && !S->worlds.empty() && S->worlds[0] == g.key + "p0" && S->pos == g.pos && S->cls == g.cls) sysSame++;
    }
    check(sys == 20 && sysSame == sys, "an open star's system: made once and kept, at its star's place, its first world its key + p0");
  }

  printf("[ten thousand addresses roll]\n");
  {
    const auto t0 = std::chrono::steady_clock::now();
    int rolled = 0, failed = 0, tried = 0, worlds = 0, cards = 0; std::string bad;
    std::map<std::string, int> cls; int total = 0;
    for (int k = 0; rolled < 10000 && tried < 400000; k++) {
      tried++;
      // a cell somewhere in the disc, anywhere from the rim to the core
      const double r = 52000.0 * std::sqrt(hashFloat(seed, k, 1, 0xAD)), th = hashFloat(seed, k, 2, 0xAD) * 6.2831853, y = (hashFloat(seed, k, 3, 0xAD) * 2 - 1) * 700;
      const glm::dvec3 at(r * std::cos(th), y, r * std::sin(th));
      for (const GalaxyStar& g : galaxyStarsNear(seed, at, 30)) {
        u32 p; if (!galaxyPackedOf(g.key, p)) continue;
        total++; cls[g.cls]++;
        if (rolled >= 10000) continue;
        rolled++;
        const StarSystem* S = starSystem(g.key);
        bool ok = S && !S->name.empty() && !S->star.empty() && S->worlds.size() >= 1 && (int)S->worlds.size() <= OPEN_PLANETS && S->open && S->ring == -1 && S->cls == g.cls;
        if (ok && rolled % 10 == 0) for (const std::string& w : S->worlds) { worlds++; const BodyCard* c = bodyCard(w); if (c && c->realm == -1 && !c->name.empty() && c->land.is_object()) cards++; else ok = false; }
        if (!ok) { failed++; if (bad.size() < 200) bad += " " + g.key; }
      }
    }
    const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    check(rolled == 10000 && failed == 0, "10,000 open systems rolled, every one with its name, its star and its worlds (a tenth with every world's card: " + std::to_string(worlds) + " worlds, " + std::to_string(secs).substr(0, 5) + " s)" + bad);
    check(cards == worlds, "every world's card made before any realm is handed out (realm -1)");
    // colours as the reference's shares (a wider sample: the stars alone)
    cls.clear(); total = 0;
    for (int k = 0; total < 60000; k++) {
      const double r = 50000.0 * std::sqrt(hashFloat(seed, k, 6, 0xC0)), th = hashFloat(seed, k, 7, 0xC0) * 6.2831853;
      for (const GalaxyStar& g : galaxyStarsNear(seed, glm::dvec3(r * std::cos(th), 0, r * std::sin(th)), 60)) { u32 p; if (galaxyPackedOf(g.key, p) && !g.centre) { total++; cls[g.cls]++; } }
    }
    const json C = GD.value("classes", json::object());
    double wsum = 0; for (auto& [k, c] : C.items()) wsum += c.value("weight", 0.0);
    std::string line; bool near_ = total >= 60000;
    for (auto& [k, c] : C.items()) {
      const double want = c.value("weight", 0.0) / wsum, got = (double)cls[k] / std::max(1, total);
      line += " " + k + " " + std::to_string((int)std::lround(got * 1000) / 10.0).substr(0, 4) + "%";
      near_ &= std::fabs(got - want) < 0.01;
    }
    check(near_, "star colours over " + std::to_string(total) + " stars as galaxy.json's shares:" + line);
  }

  printf("[density round home, and neighbours within a base jump]\n");
  {
    int in100 = 0; for (const GalaxyStar& g : galaxyStarsNear(seed, H, 100)) if (!g.home) in100++;
    const double mapR = GD.value("map", json::object()).value("minRadiusLy", 180.0);
    const int onMap = (int)galaxyStarsNear(seed, H, mapR).size();
    check(in100 >= 20 && in100 <= 80, "within a base jump (100 light-years) of home: " + std::to_string(in100) + " stars");
    check(onMap >= 200, "the map round home (" + std::to_string((int)mapR) + " light-years) shows " + std::to_string(onMap) + " stars (at least 200)");
    int lonely = 0, checked = 0; std::string which;
    for (int k = 0; checked < 2000; k++) {
      const double r = 50000.0 * std::sqrt(hashFloat(seed, k, 4, 0xBE)), th = hashFloat(seed, k, 5, 0xBE) * 6.2831853;
      const auto S = galaxyStarsNear(seed, glm::dvec3(r * std::cos(th), 0, r * std::sin(th)), 40);
      if (S.empty()) continue;
      checked++;
      const int n = (int)galaxyStarsNear(seed, S[0].pos, 100).size() - 1;
      if (n < 3) { lonely++; if (which.size() < 120) which += " " + S[0].key + "(" + std::to_string(n) + ")"; }
    }
    for (const GalaxyStar& g : galaxyStarsNear(seed, H, 150)) if ((int)galaxyStarsNear(seed, g.pos, 100).size() - 1 < 3) { lonely++; which += " " + g.key; }
    check(lonely == 0, "every star, round home and in 2,000 places across the disc, has at least three others within 100 light-years" + which);
  }

  printf("[the near stars on the map: where every save has them]\n");
  {
    std::set<std::string> inReach; for (const GalaxyStar& g : galaxyStarsNear(seed, H, 100)) inReach.insert(g.key);
    bool all = true, rings = true; std::string d;
    for (int i = 0; i < FAR_SYSTEMS; i++) {
      const std::string k = "s" + std::to_string(i);
      all &= inReach.count(k) > 0;
      const double ly = glm::distance(galaxyNearPos(seed, i), H);
      rings &= std::fabs(ly - 32.0 * (1 + i / 2)) < 0.01 && galaxyNearPos(seed, i).z < H.z;
      d += " " + k + " " + std::to_string((int)std::lround(ly));
      const StarSystem* S = starSystem(k);
      rings &= S && S->pos == galaxyNearPos(seed, i) && !S->open;
    }
    check(all, "all six within a base jump of home");
    check(rings, "each in its ring (32, 64, 96 light-years), toward the core:" + d);
    const StarSystem* s0 = starSystem("s0");
    check(s0 && starWorldRealm(*s0, 1) == REALM_FAR0 + 1 && starStationRealm(*s0) == REALM_FAR_STATION0 && stationRealmOfKey("s0st") == REALM_FAR_STATION0 && stationKeyOfRealm(REALM_FAR_STATION0) == "s0st",
          "their realms as they were (s0p1 realm 33, its station 24)");
    check(galaxyJumpFuel(32) == 12 && galaxyJumpFuel(64) == 14 && galaxyJumpFuel(96) == 16 && galaxyJumpSeconds(32) == 55 && galaxyJumpSeconds(64) == 70 && galaxyJumpSeconds(96) == 85,
          "a jump from home to each ring costs what it did (12, 14, 16 cells; 55, 70, 85 seconds)");
  }

  printf("[bands toward the centre, and the Centre]\n");
  {
    check(galaxyBand(45000) == 0 && galaxyBand(46000) == 0 && galaxyBand(44999) == 1 && galaxyBand(40000) == 1 && galaxyBand(39999) == 2 && galaxyBand(4000) == 9 && galaxyBand(0) == 9,
          "nine bands of 5,000 light-years in from home (band 1 just in, band 9 round the core; home and outward the rim)");
    GalaxyStar c;
    const bool cOk = galaxyStar(seed, galaxyCentreKey(), c) && c.centre && c.coreLy() == 0;
    const StarSystem* CS = starSystem(galaxyCentreKey());
    check(cOk && CS && CS->centre && CS->band == 9 && CS->name == GD.value("centre", json::object()).value("name", std::string("?")), "the Centre: a star at the core, " + (CS ? CS->name : std::string("none")));
    // a hop at a time, never more than a base jump, always the star nearest the core: home to the Centre
    GalaxyStar here; galaxyStar(seed, "home", here);
    int hops = 0; double longest = 0; bool progress = true; std::set<int> bands;
    while (!here.centre && hops < 3000) {
      const auto N = galaxyStarsNear(seed, here.pos, 100);
      const GalaxyStar* best = nullptr;
      for (const GalaxyStar& g : N) if (g.key != here.key && (!best || g.coreLy() < best->coreLy())) best = &g;
      if (!best || best->coreLy() >= here.coreLy()) { progress = false; break; }
      longest = std::max(longest, glm::distance(best->pos, here.pos));
      here = *best; hops++; bands.insert(galaxyBand(here.coreLy()));
    }
    check(progress && here.centre && longest <= 100, "home to the Centre by base jumps alone: " + std::to_string(hops) + " hops, the longest " + std::to_string((int)longest) + " light-years");
    check(bands.size() == 9, "the way in crosses every band (" + std::to_string(bands.size()) + ")");
  }

  printf("[the hyperdrive's range]\n");
  {
    using S = std::map<std::string, float>;
    check(galaxyJumpRange(S{}) == 0 && galaxyJumpRange(S{{"jump", 1}}) == 100 && galaxyJumpRange(S{{"jump", 2}}) == 150, "no coil: none; the scout's coil 100 light-years; each further jump point +50");
    check(galaxyJumpRange(S{{"jump", 1}, {"jumpLy", 75}}) == 175 && std::fabs(galaxyJumpRange(S{{"jump", 1}, {"jumpLy", 100}, {"jumpPct", 10}}) - 220) < 1e-6, "boosters and tech add light-years (jumpLy) and a share (jumpPct)");
    const json B = GD.value("hyperdrive", json::object()).value("boosters", json::object());
    double all3 = 100; bool items = true;
    for (auto& [k, ly] : B.items()) { all3 += ly.get<double>(); const ItemDef* d = reg().item(k); items &= d && d->num("coilBooster", 0) == ly.get<double>(); }
    check(B.size() == 3 && items && all3 == 505, "three coil boosters, each an item with its light-years: all three fitted, 505");
  }

  printf("[the realm allocator: fifty systems visited]\n");
  {
    json rec = json::object();
    std::vector<std::string> keys;
    for (const GalaxyStar& g : galaxyStarsNear(seed, H, 200)) { u32 p; if (galaxyPackedOf(g.key, p) && keys.size() < 50) keys.push_back(g.key); }
    std::set<int> bases; bool step = true;
    for (const std::string& k : keys) { const int b = galaxyAllocate(rec, k); bases.insert(b); step &= b >= REALM_GALAXY0 && (b - REALM_GALAXY0) % GALAXY_REALMS == 0; }
    check(keys.size() == 50 && bases.size() == 50 && step, "fifty stars, fifty blocks of sixteen realms from " + std::to_string(REALM_GALAXY0) + ", none shared");
    check(galaxyAllocate(rec, keys[3]) == galaxyRealmBase(keys[3]) && rec["realms"].size() == 50, "a star asked again keeps its realms");
    check(galaxyAllocate(rec, "s2") == -1 && galaxyAllocate(rec, "home") == -1, "home and the near stars keep their own");
    // the table saved and read back (a save reopened, a friend told)
    setGalaxyRealms(json::object());
    check(galaxyRealmBase(keys[0]) == -1, "forgotten: none");
    setGalaxyRealms(json::parse(rec.dump()));
    int back = 0, cardsOk = 0, stations = 0, stationsOk = 0;
    for (const std::string& k : keys) {
      const int b = galaxyRealmBase(k);
      if (b >= 0 && galaxyStarOfRealm(b + 3) == k) back++;
      const BodyCard* c = bodyOfRealm(b);
      const StarSystem* S = starSystem(k);
      if (c && S && c->key == k + "p0" && c->realm == b && bodyCard(k + "p0") == c && starWorldRealm(*S, 1) == b + 1) cardsOk++;
      if (S && S->station) {
        stations++;
        if (starStationRealm(*S) == b + GALAXY_REALMS - 1 && isStationRealm(b + GALAXY_REALMS - 1) && stationKeyOfRealm(b + GALAXY_REALMS - 1) == k + "st" && stationRealmOfKey(k + "st") == b + GALAXY_REALMS - 1) stationsOk++;
      }
    }
    check(back == 50, "read back: every star's realms found from any of them (" + std::to_string(back) + ")");
    check(cardsOk == 50, "each one's worlds' cards carry their realms, and a realm finds its world (" + std::to_string(cardsOk) + ")");
    check(stations > 0 && stationsOk == stations, "their stations at the last realm of each (" + std::to_string(stationsOk) + "/" + std::to_string(stations) + ")");
    check(!isStationRealm(REALM_GALAXY0) && bodyOfRealm(REALM_GALAXY0 + 16 * 999) == nullptr, "a realm no star was handed: nothing");
    setGalaxyRealms(json::object());
  }

  printf("[the nav table: every star in reach, and the jump]\n");
  {
    ThreadPool pool(2); EventBus bus;
    LevelInfo li; li.name = "GalaxyTest"; li.seedText = "galaxy"; li.rules = json{{"shipStart", true}, {"shipDesign", "scout"}, {"shipFaults", 0}};
    auto lv = Level::create(userSub("saves"), li, &pool, &bus);
    const i32 ls = (i32)lv->info.seed;
    json& ship = lv->info.data["ship"];
    ship["power"] = true; ship["orbit"] = "home"; ship["level"] = 7; ship["fuel"] = 40;
    auto jumps = [&] { std::vector<NavDest> j; for (const NavDest& d : navDestinations(*lv)) if (d.jump) j.push_back(d); return j; };
    {
      const auto J = jumps(); bool shut = !J.empty(); for (const NavDest& d : J) shut &= !d.can;
      check(shut && shipJumpRange(*lv) == 0, "before the jump coil: the stars a base jump reaches shown, none open (" + std::to_string(J.size()) + ")");
    }
    ship["level"] = 8;
    const double range = shipJumpRange(*lv);
    check(range == 100, "the scout's coil mended: 100 light-years (" + std::to_string(range) + ")");
    {
      const auto J = jumps();
      std::set<std::string> listed; bool inRange = true, open_ = true, sorted = true; double last = 0;
      for (const NavDest& d : J) { listed.insert(d.starKey); inRange &= d.ly <= range + 1e-9; open_ &= d.can || d.cost > 40 || (!trailDriveOf(d.cls).empty() && d.why.find(" Drive ") != std::string::npos); sorted &= d.ly >= last; last = d.ly; }   // (shut: a colour the drives don't open yet, gen/trail.h)
      std::set<std::string> want; for (const GalaxyStar& g : galaxyStarsNear(ls, galaxyHomePos(), range)) if (!g.home) want.insert(g.key);
      check(listed == want && inRange, "every star within reach, and only those (" + std::to_string(listed.size()) + ")");
      check(open_ && sorted, "each one open with fuel enough (or shut by its colour till its drive), nearest first");
      bool near6 = true; for (int i = 0; i < FAR_SYSTEMS; i++) near6 &= listed.count("s" + std::to_string(i)) > 0;
      check(near6, "the six near stars among them, as ever");
    }
    // a booster in hand, fitted on the drive core: the range grows
    auto pl = std::make_unique<Player>(); pl->name = "Pilot"; pl->realm = REALM_SHIP;
    Player& P = *static_cast<Player*>(lv->spawn(std::move(pl)));
    P.data["ship"] = json::object();
    P.inv[P.selected] = ItemStack("coil_booster_1", 1);
    check(shipFitBooster(*lv, P) && shipJumpRange(*lv) == 175 && P.held().empty(), "Coil Booster Mk1 fitted by hand: 175 light-years, the booster gone from the hand");
    P.inv[P.selected] = ItemStack("coil_booster_1", 1);
    check(!shipFitBooster(*lv, P) && shipJumpRange(*lv) == 175, "a second Mk1 won't go on");
    // ship tech fitted (the rolled modules' place in the ship's record): its jumpLy and jumpPct reach the drive
    ship["tech"] = json::array({json{{"key", "jumpamp_b#00001"}, {"stats", {{"jumpLy", 25}}}}});
    check(shipJumpRange(*lv) == 200, "a tech module's +25 light-years: 200");
    setShipTechStats([](const json& e, std::map<std::string, float>& st) { if (e.value("key", std::string()).rfind("jumpamp", 0) == 0) st["jumpPct"] += 10; });
    check(std::fabs(shipJumpRange(*lv) - 192.5) < 1e-3, "the tech's own numbers through its hook: +10% (192.5)");
    setShipTechStats(nullptr); ship.erase("tech");
    // the farthest star in the longer reach, a jump: its realms handed out as the ship sets off; arriving, marked
    const auto J = jumps();
    const size_t navJumps = (size_t)GD.value("map", json::object()).value("navJumps", 40);
    check(J.size() <= navJumps + 1, "the list keeps the nearest " + std::to_string(navJumps) + " (" + std::to_string(J.size()) + ")");
    // the farthest open star in the longer reach: past the list's few, still a jump the map can make
    NavDest farD; const NavDest* far = nullptr; u32 pk; bool inList = false;
    for (const GalaxyStar& g : galaxyStarsNear(ls, galaxyHomePos(), shipJumpRange(*lv))) if (galaxyPackedOf(g.key, pk) && (!far || glm::distance(g.pos, galaxyHomePos()) > farD.ly)) { NavDest d; if (shipJumpDest(*lv, g.key, d) && d.can) { farD = d; far = &farD; } }
    for (const NavDest& d : J) inList |= far && d.starKey == far->starKey;
    check(far && far->ly > 150 && !inList, "a star past a base jump now in reach, not on the list (" + (far ? std::to_string((int)far->ly) : std::string("none")) + " light-years)");
    NavDest outside; GalaxyStar beyond; bool gotBeyond = false;
    for (const GalaxyStar& g : galaxyStarsNear(ls, galaxyHomePos(), 260)) if (glm::distance(g.pos, galaxyHomePos()) > 200) { beyond = g; gotBeyond = true; break; }
    const bool beyondOk = gotBeyond && shipJumpDest(*lv, beyond.key, outside) && !outside.can && outside.why.find("past the drive's reach") != std::string::npos;
    check(beyondOk, "a star beyond the reach: shown, not open (" + outside.why + ")");
    if (far) {
      const std::string to = far->key, star = far->starKey;
      const int fuel = shipFuel(*lv);
      check(shipTravel(*lv, P, to), "set off for " + to);
      check(galaxyRealmBase(star) >= REALM_GALAXY0 && shipFuel(*lv) == fuel - galaxyJumpFuel(far->ly) && shipStarKey(*lv) == "home", "its realms handed out at once, the fuel by its distance, the map still centred where it left");
      for (int i = 0; i < 20 * 200 && shipInTransit(*lv); i++) lv->tick(0.05);
      check(!shipInTransit(*lv) && shipOrbitKey(*lv) == to && shipStarKey(*lv) == star, "arrived over " + to);
      check(shipOrbitRealm(*lv) == galaxyRealmBase(star) && bodyOfRealm(shipOrbitRealm(*lv)) == bodyCard(to), "over its world, in its own realm (" + std::to_string(shipOrbitRealm(*lv)) + ")");
      check(galaxyVisited(lv->info.data["galaxy"], star) && galaxyVisited(lv->info.data["galaxy"], "home"), "marked as been to (and home)");
      bool homeBack = false; for (const NavDest& d : jumps()) homeBack |= d.key == "home";
      check(homeBack == (glm::distance(galaxyHomePos(), starSystem(star)->pos) <= shipJumpRange(*lv)), "home on the charts only when it's in reach");
      // saved and opened again: the same realms
      const int base = galaxyRealmBase(star);
      lv->save();
      const fs::path folder = lv->folder;
      lv.reset();
      setGalaxyRealms(json::object());
      auto lv2 = Level::open(folder, &pool, &bus);
      check(lv2 && galaxyRealmBase(star) == base && shipOrbitRealm(*lv2) == base, "the save reopened: the star's realms as they were");
      // the same star's land, whatever realms it was handed: another save of the same seed visits another star first
      const i32 seedWas = lv2 ? lv2->info.seed : 0;
      const i32 landSeed = lv2 ? lv2->world(base).gen->opts.seed : 0;
      lv2.reset();
      LevelInfo l3 = li; l3.name = "GalaxyTest2";
      auto lv3 = Level::create(userSub("saves"), l3, &pool, &bus);
      json& g3 = lv3->info.data["galaxy"];
      std::string other; for (const GalaxyStar& g : galaxyStarsNear(ls, galaxyHomePos(), 60)) { u32 q; if (galaxyPackedOf(g.key, q) && g.key != star) { other = g.key; break; } }
      galaxyAllocate(g3, other);
      const int base3 = galaxyAllocate(g3, star);
      check(lv3->info.seed == seedWas && base3 != base && lv3->world(base3).gen->opts.seed == landSeed && bodyOfRealm(base3) && bodyOfRealm(base3)->key == star + "p0",
            "the same star's land the same in another save that handed it other realms (" + std::to_string(base) + " / " + std::to_string(base3) + ")");
    }
  }

  printf("\n%d passed, %d failed\n", passes, fails);
  return fails ? 1 : 0;
}
