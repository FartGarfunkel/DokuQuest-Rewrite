// tools/test_fragments.cpp — the story's fragment trail (gen/trail.h, sim/trail.h). Ten Realm Fragments, all out among the
// stars: one system a band on the way in (never two in one system), the tenth at the Centre. Checked:
//   the plan: the same seed the same trail; each fragment in its band and of its colour; every hop of every route within a
//     base jump, onto stars of a colour open by then; the wells' far mouths at the next band's edge; many seeds;
//   the no-deadlock proof, played: a ship with only its mended coil walks every route hop by hop (each jump open), the
//     guardian falls, the fragment is set in the compass, the drive its guardian teaches is made at the fabricator from
//     metal the reachable bands give and fitted by hand, the well throws the ship on; the Heart Drive to the Centre; the
//     tenth fragment opens the gateway;
//   the colour gate: a red star shut till the Ember Drive, the near six always open, a star been to always open;
//   old saves: fragments the rift had stay counted (4 given: exactly 6 more), packs' fragments still settable, sealed
//     saves get no fragments;
//   the home world's great foes give no fragment now: a star chart, a rift crystal or three, a tech module.
// Run: build/test_fragments [--seeds N]
#include "gen/trail.h"
#include "gen/galaxy.h"
#include "gen/space_bodies.h"
#include "gen/planet_record.h"
#include "sim/trail.h"
#include "sim/ship.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/events.h"
#include "sim/endstory.h"
#include "sim/fabricator.h"
#include "sim/crafting.h"
#include "sim/rpg.h"
#include "core/tech_modules.h"
#include "sim/creature.h"
#include "sim/combat.h"
#include "core/init.h"
#include "core/registry.h"
#include "common/threadpool.h"
#include "common/fs.h"
#include "common/noise.h"
#include "world/dims.h"
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>
#include <string>

using namespace dq;
static int passes = 0, fails = 0;
static void check(bool ok, const std::string& what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str()); (ok ? passes : fails)++; }

// the metal each colour's worlds carry (data/space/planet_kinds.json resources.starMetal, as items)
static const std::map<std::string, std::string> METAL = {{"amber", "heliotite_shard"}, {"red", "rubrite_shard"}, {"green", "verdite_shard"}, {"blue", "azurine_shard"}, {"violet", "violite_shard"}};

// one plan, checked from end to end; out: what failed
static bool planSound(i32 seed, const TrailPlan& P, std::string& why) {
  if (!P.ok()) { why = "no plan"; return false; }
  const double base = galaxyData().value("hyperdrive", json::object()).value("baseLy", 100.0);
  std::set<std::string> systems;
  GalaxyStar home; galaxyStar(seed, "home", home);
  for (int k = 1; k <= TRAIL_CENTRE; k++) {
    const TrailStep& S = *P.step(k);
    const std::string at = "step " + std::to_string(k) + ": ";
    GalaxyStar F;
    if (!galaxyStar(seed, S.star, F)) { why = at + "no such star " + S.star; return false; }
    if (!systems.insert(S.star).second) { why = at + "two fragments in one system"; return false; }
    if (S.cls != trailStepColour(k) || F.cls != S.cls) { why = at + "colour " + F.cls + " not " + trailStepColour(k); return false; }
    if (k == TRAIL_CENTRE) {
      if (S.star != galaxyCentreKey() || S.entry != P.step(9)->star) { why = at + "the tenth not at the Centre"; return false; }
      continue;
    }
    if (galaxyBand(F.coreLy()) != k) { why = at + "band " + std::to_string(galaxyBand(F.coreLy())); return false; }
    if (F.nearStar || F.home || F.centre || !F.packed) { why = at + "not an open star"; return false; }
    const std::string wantEntry = k == 1 ? std::string("home") : P.step(k - 1)->arrival;
    if (S.entry != wantEntry || S.route.empty() || S.route.front() != S.entry || S.route.back() != S.star) { why = at + "route ends"; return false; }
    const int hops = (int)S.route.size() - 1;
    if (k == 1 ? (hops < 3 || hops > 8) : (hops < 4 || hops > 10)) { why = at + std::to_string(hops) + " hops"; return false; }
    GalaxyStar prev; galaxyStar(seed, S.route[0], prev);
    for (size_t i = 1; i < S.route.size(); i++) {
      GalaxyStar g;
      if (!galaxyStar(seed, S.route[i], g)) { why = at + "no hop star"; return false; }
      const double d = glm::distance(g.pos, prev.pos);
      if (d > base) { why = at + "hop " + std::to_string((int)d) + " ly"; return false; }
      if (!g.nearStar && trailColourStep(g.cls) > k) { why = at + "a " + g.cls + " star on the way before its drive"; return false; }
      if (g.centre) { why = at + "the Centre on the way"; return false; }
      prev = g;
    }
    if (k < TRAIL_SYSTEMS) {
      GalaxyStar A;
      if (!galaxyStar(seed, S.arrival, A) || galaxyBand(A.coreLy()) != k + 1 || !A.packed || trailColourStep(A.cls) > k + 1) { why = at + "well's far mouth " + S.arrival; return false; }
      if (systems.count(S.arrival)) { why = at + "the well's mouth is a fragment system"; return false; }
    } else if (!S.arrival.empty()) { why = at + "a well past the ninth"; return false; }
  }
  return true;
}

static std::vector<ItemStack> itemsNear(Level& lv, int realm, vec3 at, float r, bool take) {
  std::vector<ItemStack> out;
  for (auto& e : lv.entities()) {
    if (!e || e->removed || e->type != "item" || e->realm != realm || glm::distance(e->pos, at) > r) continue;
    if (!e->data.contains("stack")) continue;
    out.push_back(ItemStack::fromJson(e->data["stack"]));
    if (take) e->removed = true;
  }
  return out;
}
static int countOf(const std::vector<ItemStack>& v, const std::string& id) { int n = 0; for (auto& s : v) if (s.id == id) n += s.n; return n; }
static int invCount(const Player& p, const std::string& id) { int n = 0; for (auto& s : p.inv) if (s.id == id) n += s.n; return n; }
static void give(Player& p, const ItemStack& s) { for (auto& q : p.inv) if (q.empty()) { q = s; return; } }
static void flyTo(Level& lv, Player& P, const std::string& key) {
  shipDebugFuel(lv, 99);
  shipTravel(lv, P, key);
  for (int i = 0; i < 20 * 400 && shipInTransit(lv); i++) lv.tick(0.05);
}

int main(int argc, char** argv) {
  int nSeeds = 40;
  std::string ud = (fs::temp_directory_path() / "dq-test-fragments").string();
  for (int i = 1; i < argc; i++) { const std::string a = argv[i]; if (a == "--seeds" && i + 1 < argc) nSeeds = std::atoi(argv[++i]); else if (a == "--userdir" && i + 1 < argc) ud = argv[++i]; }
  std::error_code ec; fs::remove_all(ud, ec);
  CoreOptions co; co.server = true; co.userDirOverride = ud;
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }

  printf("[the plan: one fragment system a band, the tenth at the Centre]\n");
  {
    const i32 seed = seedFromString("hello");
    const TrailPlan A = trailPlanMake(seed), B = trailPlanMake(seed), C = trailPlanMake(seed + 1);
    check(A.ok() && A.toJson() == B.toJson(), "the same seed, the same trail");
    check(C.ok() && C.toJson() != A.toJson(), "another seed, another trail");
    check(TrailPlan::fromJson(A.toJson()).toJson() == A.toJson(), "the plan kept in a save reads back the same");
    std::string why;
    check(planSound(seed, A, why), "the world 'hello': every step sound " + why);
    int sound = 0; std::string bad;
    for (int i = 0; i < nSeeds; i++) {
      const i32 s = (i32)hash32(i, 77, 0x7E57, 1);
      const TrailPlan P = trailPlanMake(s);
      std::string w;
      if (planSound(s, P, w)) sound++; else if (bad.size() < 200) bad += " [" + std::to_string(s) + ": " + w + "]";
    }
    check(sound == nSeeds, std::to_string(sound) + " of " + std::to_string(nSeeds) + " seeds sound" + bad);
    // the arenas: one world of each fragment system, within reach of a compass on it
    int arenas = 0;
    for (int k = 1; k <= TRAIL_CENTRE; k++) {
      TrailArena a;
      if (trailArenaOf(seed, A.step(k)->star, 4, a) && a.step == k && a.world >= 0 && a.world < 4 && std::hypot(a.x, a.z) < 2000 && a.r >= 16 && a.guardian == trailGuardianOf(k)) arenas++;
    }
    TrailArena none;
    check(arenas == 10 && !trailArenaOf(seed, "s0", 4, none) && !trailArenaOf(seed, "home", 4, none), "an arena in each of the ten systems, none anywhere else");
    std::set<std::string> guardians; for (int k = 1; k <= TRAIL_CENTRE; k++) guardians.insert(trailGuardianOf(k));
    bool known = guardians.size() == 10;
    for (const std::string& g : guardians) known &= reg().mobs.is_object() && reg().mobs.contains(g) && reg().mobs[g].value("boss", false);
    check(known, "ten guardians, each a boss of its own (data/mobs.json)");
  }

  printf("[the colours: each fragment world carries its star's metal]\n");
  {
    const i32 seed = seedFromString("hello");
    setGalaxySeed(seed); setFarLandVersions(json::object()); setGalaxyRealms(json::object());
    const TrailPlan& P = trailPlan(seed);
    int ok = 0; std::string bad;
    for (int k = 1; k <= TRAIL_SYSTEMS; k++) {
      const StarSystem* S = starSystem(P.step(k)->star);
      if (!S) { bad += " no system " + std::to_string(k); continue; }
      const std::string ore = planetKinds().value("resources", json::object()).value("starMetal", json::object()).value(P.step(k)->cls, std::string());
      bool has = false, arena = false;
      for (size_t j = 0; j < S->worlds.size(); j++) {
        PlanetAddress ad; ad.worldSeed = seed; ad.key = S->worlds[j]; ad.system = S->key; ad.systemIndex = S->index; ad.body = (int)j; ad.starClass = S->cls; ad.ring = S->ring; ad.coreLy = S->coreLy;
        for (const PlanetResource& r : rollPlanet(ad).resources) has |= r.block == ore;
        if (const BodyCard* c = bodyCard(S->worlds[j])) for (const json& pl : c->places) arena |= pl.value("kind", std::string()) == "arena" && pl.value("step", 0) == k;
      }
      if (has && arena) ok++; else bad += " " + std::to_string(k) + (has ? "" : ":metal") + (arena ? "" : ":arena");
    }
    check(ok == TRAIL_SYSTEMS, "every fragment system's worlds carry its colour's metal, and one carries the arena (" + std::to_string(ok) + "/9)" + bad);
  }

  ThreadPool pool(2); EventBus bus;
  printf("[the no-deadlock proof, played: home to the Centre with only what each step gives]\n");
  {
    LevelInfo li; li.name = "TrailRun"; li.seedText = "hello"; li.rules = json{{"shipStart", true}, {"shipDesign", "scout"}, {"shipFaults", 0}};
    auto lv = Level::create(userSub("saves"), li, &pool, &bus);
    Level& L = *lv;
    trailEnsure(L);
    const TrailPlan P = trailPlanOf(L);
    check(P.ok() && trailRec(L).contains("plan") && trailPlanOf(L).toJson() == trailPlanMake((i32)L.info.seed).toJson(), "the save keeps the plan its seed makes");
    json& ship = L.info.data["ship"];
    ship["power"] = true; ship["orbit"] = "home";
    auto pl = std::make_unique<Player>(); pl->name = "Pilot"; pl->realm = REALM_SHIP;
    Player& Pp = *static_cast<Player*>(L.spawn(std::move(pl)));
    Pp.data["ship"] = json::object();
    shipDebugRepair(L, &Pp, 8);
    check(shipJumpRange(L) == 100, "the scout's coil mended, no boosters: 100 light-years");
    give(Pp, ItemStack("rift_compass", 1));
    // the colour gate before any drive: a red star in reach shut, the near six open whatever their colour
    {
      int redShut = 0, red = 0, nearOpen = 0;
      for (const GalaxyStar& g : galaxyStarsNear((i32)L.info.seed, galaxyHomePos(), 100)) {
        NavDest d; if (g.home || !shipJumpDest(L, g.key, d)) continue;
        if (g.nearStar) { if (d.can) nearOpen++; continue; }
        if (g.cls == "red") { red++; if (!d.can && d.why.find("Ember") != std::string::npos) redShut++; }
      }
      check(nearOpen == 6, "the six near stars open whatever their colour (" + std::to_string(nearOpen) + ")");
      check(red > 0 && redShut == red, "red stars in reach shut till the Ember Drive (" + std::to_string(redShut) + "/" + std::to_string(red) + ")");
    }
    int frags0 = std::min(RIFT_NEED, riftRec(L).value("frags", 0));
    std::set<std::string> learnt;
    bool allHops = true, allFell = true, allSet = true, allDrives = true, allWells = true; std::string bad;
    for (int k = 1; k <= TRAIL_CENTRE; k++) {
      const TrailStep& S = *P.step(k);
      const std::string at = " [" + std::to_string(k) + "]";
      if (shipStarKey(L) != S.entry) { allHops = false; bad += at + " not at the entry " + S.entry + " but " + shipStarKey(L); break; }
      if (k < TRAIL_CENTRE) {
        for (size_t i = 1; i < S.route.size(); i++) {
          NavDest d;
          shipDebugFuel(L, 99);
          if (!shipJumpDest(L, S.route[i], d) || !d.can) { allHops = false; bad += at + " hop " + std::to_string(i) + " shut: " + d.why; break; }
          flyTo(L, Pp, d.key);
          if (shipStarKey(L) != S.route[i]) { allHops = false; bad += at + " never got to hop " + std::to_string(i); break; }
        }
      } else {
        NavDest hd; bool found = false;
        shipDebugFuel(L, 99);
        if (shipFuelCap(L) < galaxyJumpFuel(500)) { allHops = false; bad += at + " the tank can't hold the Heart Drive's jump"; break; }
        for (const NavDest& d : navDestinations(L)) if (d.starKey == S.star) { hd = d; found = true; }
        if (!found || !hd.can) { allHops = false; bad += at + " the Heart Drive's jump to the Centre " + (found ? "shut: " + hd.why : "missing"); break; }
        flyTo(L, Pp, hd.key);
      }
      if (!allHops || shipStarKey(L) != S.star) { allHops = false; bad += at + " not at its fragment system"; break; }
      // its arena's world, and the guardian falling there
      const StarSystem* SS = starSystem(S.star);
      TrailArena a;
      if (!SS || !trailArenaOf((i32)L.info.seed, S.star, trailPlanetsOf(*SS), a)) { allFell = false; bad += at + " no arena"; break; }
      const int realm = starWorldRealm(*SS, a.world);
      const vec3 spot((float)a.x + 0.5f, 120.f, (float)a.z + 0.5f);
      trailGuardianFell(L, k, realm, spot);
      if (!trailFallen(L, k)) { allFell = false; bad += at + " not marked fallen"; }
      const auto drops = itemsNear(L, realm, spot, 6, true);
      for (const ItemStack& s : drops) give(Pp, s);
      if (trailGivesFragment(L, k) != (countOf(drops, "realm_fragment") == 1) || countOf(drops, "realm_fragment") != 1) { allFell = false; bad += at + " fragments dropped " + std::to_string(countOf(drops, "realm_fragment")); }
      // set in the compass, wherever the ship is
      const int before = riftRec(L).value("frags", 0);
      Pp.selected = 0; for (int i = 0; i < (int)Pp.inv.size(); i++) if (Pp.inv[i].id == "realm_fragment") { Pp.selected = i; break; }
      if (!trailSetFragment(L, Pp) || riftRec(L).value("frags", 0) != before + 1) { allSet = false; bad += at + " not set in the compass"; }
      // its drive: taught to the fabricator, made from what the bands reached so far give, fitted by hand
      const std::string drive = S.opens;
      if (!drive.empty()) {
        const auto known = trailPlansKnown(L);
        const std::string item = trailDriveItem(drive);
        int ri = -1;
        for (int i : fabRecipes(L)) if (reg().recipes[(size_t)i].out == item) ri = i;
        if (std::find(known.begin(), known.end(), drive) == known.end() || ri < 0) { allDrives = false; bad += at + " " + drive + " not at the fabricator"; }
        else {
          // its metal: only colours open by now (the step's own colour's at the latest)
          bool metalsOk = true, prevMetal = false;
          for (auto& [ing, n] : recipeIngredients(reg().recipes[(size_t)ri]))
            for (auto& [cls, m] : METAL) if (ing == m) { if (trailColourStep(cls) > k) metalsOk = false; if (cls == trailStepColour(k)) prevMetal = true; }
          if (!metalsOk || !prevMetal) { allDrives = false; bad += at + " " + drive + "'s metal not from the colour just reached"; }
        }
        Pp.inv[Pp.selected] = ItemStack(item, 1);
        Pp.realm = REALM_SHIP;
        if (!trailFitDrive(L, Pp)) { allDrives = false; bad += at + " " + drive + " wouldn't fit"; }
        learnt.insert(drive);
      }
      // the well: from here to the next band's edge
      if (k < TRAIL_SYSTEMS) {
        NavDest wd; bool found = false;
        for (const NavDest& d : navDestinations(L)) if (d.starKey == S.arrival && d.jump) { wd = d; found = true; }
        if (!trailWellOpen(L, k) || !found || !wd.can) { allWells = false; bad += at + " no well" + (found ? ": " + wd.why : ""); break; }
        flyTo(L, Pp, wd.key);
      }
    }
    check(allHops, "every hop of every route a jump the ship can make by then" + bad);
    check(allFell, "every guardian falls once and gives its fragment");
    check(allSet, "each fragment set in the Rift Compass out among the stars");
    check(allDrives && learnt.size() == 5, "five drives taught, made from the colour just reached, fitted by hand (" + std::to_string(learnt.size()) + ")");
    check(allWells, "eight wells, each throwing the ship to the next band");
    const json& R = riftRec(L);
    check(std::min(RIFT_NEED, R.value("frags", 0)) == RIFT_NEED && frags0 == 0, "ten fragments given (" + std::to_string(R.value("frags", 0)) + ")");
    check(R.value("stage", 0) >= 3, "the tenth opens the gateway");
    check(trailNext(L) == TRAIL_CENTRE + 1, "the trail walked to its end");
  }

  printf("[a guardian in its arena: wakes, falls in a fight, stays beaten]\n");
  {
    LevelInfo li; li.name = "Arena"; li.seedText = "hello";
    auto lv = Level::create(userSub("saves"), li, &pool, &bus);
    Level& L = *lv;
    trailEnsure(L);
    auto pl = std::make_unique<Player>(); pl->name = "Fighter"; pl->realm = REALM_MAIN; pl->pos = vec3(0, 600, 0);
    Player& Pp = *static_cast<Player*>(L.spawn(std::move(pl)));
    Creature* g = spawnCreature(L, REALM_MAIN, "dune_maw", vec3(2, 600, 0));
    check(g != nullptr && g->T && g->T->boss, "the Dune Maw is a creature of its own, a boss");
    if (g) {
      g->data["trailStep"] = 1;
      DamageSource ds; ds.attacker = Pp.id; ds.bypass = true; ds.knock = 0;
      g->hp = 1;   // (a boss takes only so much a second: the fight's end)
      damageEntity(L, *g, 100.f, ds);
      for (int i = 0; i < 40; i++) L.tick(0.05);
      const auto drops = itemsNear(L, REALM_MAIN, vec3(2, 600, 0), 8, true);
      check(trailFallen(L, 1) && countOf(drops, "realm_fragment") == 1, "killed in a fight: its step marked beaten, its fragment on the ground");
      const json& ec = Pp.stats.value("trail", json::object()).value("echo", json::object());
      check(ec.contains("1"), "the one who fought it has its echo in their own record");
    }
  }

  printf("[old saves: fragments given stay given]\n");
  {
    LevelInfo li; li.name = "OldSave"; li.seedText = "hello";
    auto lv = Level::create(userSub("saves"), li, &pool, &bus);
    Level& L = *lv;
    L.info.data["rift"] = json{{"stage", 2}, {"frags", 4}, {"at", {0, 600, 0}}};
    L.info.data.erase("trail");
    trailEnsure(L);
    int needs = 0; for (int k = 1; k <= TRAIL_CENTRE; k++) needs += trailGivesFragment(L, k) ? 1 : 0;
    check(trailPre(L) == 4 && riftRec(L).value("frags", 0) == 4, "a save with four given: still four given");
    check(needs == 6 && !trailGivesFragment(L, 1) && !trailGivesFragment(L, 4) && trailGivesFragment(L, 5) && trailGivesFragment(L, TRAIL_CENTRE), "it needs exactly six more: the first four guardians give crystals, the Centre's always its fragment");
    trailEnsure(L);
    check(trailPre(L) == 4, "counted once (opening it again changes nothing)");
    // a guardian of the four given: crystals and its drive, no fragment
    const TrailPlan P = trailPlanOf(L);
    trailGuardianFell(L, 2, 7, vec3(0, 100, 0));
    const auto drops = itemsNear(L, 7, vec3(0, 100, 0), 6, true);
    const auto known = trailPlansKnown(L);
    check(countOf(drops, "realm_fragment") == 0 && countOf(drops, "rift_crystal") >= 3 && std::find(known.begin(), known.end(), "ember") != known.end(), "the second guardian: rift crystals and the Ember Drive, no fragment");
    // a fragment still in a pack from the old way: set like any other
    auto pl = std::make_unique<Player>(); pl->name = "Old"; pl->realm = REALM_MAIN;
    Player& Pp = *static_cast<Player*>(L.spawn(std::move(pl)));
    Pp.inv[0] = ItemStack("realm_fragment", 1); Pp.inv[1] = ItemStack("rift_compass", 1); Pp.selected = 0;
    check(trailSetFragment(L, Pp) && riftRec(L).value("frags", 0) == 5, "a fragment from a pack set in the compass: five");
    Pp.inv[0] = ItemStack("realm_fragment", 1); Pp.inv[1] = ItemStack(); Pp.selected = 0;
    check(!trailSetFragment(L, Pp) && riftRec(L).value("frags", 0) == 5, "no compass: nothing set (the rift in the square still takes it)");
    // a sealed save: the trail is the next turning, no fragments
    LevelInfo l2; l2.name = "Sealed"; l2.seedText = "hello";
    auto lv2 = Level::create(userSub("saves"), l2, &pool, &bus);
    lv2->info.data["rift"] = json{{"stage", 5}, {"frags", 10}, {"sealed", 1}};
    lv2->info.data.erase("trail");
    trailEnsure(*lv2);
    bool none = true; for (int k = 1; k <= TRAIL_CENTRE; k++) none &= !trailGivesFragment(*lv2, k);
    check(none && riftRec(*lv2).value("frags", 0) == 10, "a sealed save: its ten kept, the guardians give no more");
  }

  printf("[the home world's great foes: other rewards now]\n");
  {
    LevelInfo li; li.name = "Foes"; li.seedText = "hello";
    auto lv = Level::create(userSub("saves"), li, &pool, &bus);
    Level& L = *lv;
    L.info.data["rift"] = json{{"stage", 1}, {"frags", 0}};
    trailEnsure(L);
    auto foe = [&](const std::string& type) {
      Entity e; e.type = type; e.realm = REALM_MAIN; e.pos = vec3(10, 600, 10);
      onGreatFoeDied(L, e);
      return itemsNear(L, REALM_MAIN, e.pos, 6, true);
    };
    const auto a = foe("cinder_golem");
    bool module = false; for (const ItemStack& s : a) module |= !techModuleOf(s).empty();
    check(countOf(a, "realm_fragment") == 0, "the Cinder Golem gives no fragment");
    check(countOf(a, "star_chart") == 1 && countOf(a, "rift_crystal") >= 3 && module, "the first great foe: a star chart, rift crystals and a rolled tech module");
    const auto b = foe("lich_king");
    bool mod2 = false; for (const ItemStack& s : b) mod2 |= !techModuleOf(s).empty();
    check(countOf(b, "realm_fragment") == 0 && countOf(b, "star_chart") == 0 && countOf(b, "rift_crystal") >= 3 && mod2, "the next: no chart, crystals and a module");
    const auto c = foe("lich_king");
    check(c.empty(), "each foe's reward the first time only");
    check(riftRec(L).value("frags", 0) == 0, "the rift took nothing from them");
  }

  printf("\n%d passed, %d failed\n", passes, fails);
  return fails ? 1 : 0;
}
