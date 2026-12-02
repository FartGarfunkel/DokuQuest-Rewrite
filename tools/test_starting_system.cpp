// tools/test_starting_system.cpp — the starting solar system (the first milestone's section 4;
// tools/port/starting_system.py): the system is the Sun, Home and its Moon, Rust, and the ringed giant Thane with
// Brimstone its moon, and nothing else; every body is a place the ship goes, each opened by the repairs in the path's
// order; each repair's needs can be had on the worlds the ship reaches by then, and each one off home needs its own
// world's; each world's suit is to be had before you first go; every new creature has its low-poly model, every new
// item its low-poly shape, every new plant its own shape; the giant's land is islands over a cloud deck.
#include "gen/asteroids.h"
#include "sim/system_model.h"
#include "sim/ship.h"
#include "sim/level.h"
#include "sim/events.h"
#include "sim/creature_rig.h"
#include "gen/space_bodies.h"
#include "gen/generator.h"
#include "core/init.h"
#include "core/registry.h"
#include "common/fs.h"
#include "common/threadpool.h"
#include "world/world.h"
#include "world/dims.h"
#include "assets/creature_lowpoly.h"
#include "assets/item_lowpoly.h"
#include "assets/tileset.h"
#include "render/creature_models.h"
#include "render/mesh_organic.h"
#include <cstdio>
#include <map>
#include <set>
#include <string>

using namespace dq;
static int passes = 0, fails = 0;
static void check(bool ok, const std::string& what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str()); (ok ? passes : fails)++; }
static std::string join(const std::set<std::string>& s) { std::string o; for (auto& x : s) o += (o.empty() ? "" : " ") + x; return o; }

// what each world gives: its ores' and plants' drops, its creatures' drops, what lies in its places' lockers
static std::map<std::string, std::set<std::string>> worldGives() {
  const Registry& R = reg();
  std::map<std::string, std::set<std::string>> W;
  for (const BodyCard& c : bodyCards()) {
    auto& S = W[c.key];
    auto blockDrop = [&](const std::string& k) { const BlockId b = R.blockId(k); if (!b) return; const std::string d = R.block(b).str("drop"); if (!d.empty()) S.insert(d); };
    for (const json& o : c.land.value("ores", json::array())) blockDrop(o.value("block", std::string()));
    for (const json& f : c.land.value("flora", json::array())) blockDrop(f.value("block", std::string()));
    for (const json& l : c.life) {
      const std::string t = l.value("type", std::string());
      if (R.mobs.contains(t)) for (const json& d : R.mobs[t].value("drops", json::array())) if (d.is_array() && !d.empty()) S.insert(d[0].get<std::string>());
    }
  }
  // the places' lockers (gen/planet_gen.cpp builds them): the Moon's observatory keeps the star chart's warden; the
  // waystation sells the chart once the warden's beaten (data/space/station.json)
  W["moon"].insert({"moonsilver_ingot", "frost_chunk", "star_chart"});
  return W;
}

int main(int argc, char** argv) {
  std::string ud = (fs::temp_directory_path() / "dq-test-starting-system").string();
  for (int i = 1; i < argc; i++) if (std::string(argv[i]) == "--userdir" && i + 1 < argc) ud = argv[++i];
  std::error_code ec; fs::remove_all(ud, ec);
  CoreOptions co; co.server = true; co.userDirOverride = ud;
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }
  const Registry& R = reg();
  setGalaxySeed(424242);

  printf("[the system: the Sun, Home and its Moon, Rust, Thane and Brimstone]\n");
  const SystemModel& H = homeSystem();
  {
    std::set<std::string> keys; for (const SysBody& b : H.bodies) keys.insert(b.key);
    check(keys == std::set<std::string>{"home", "moon", "rust", "thane", "brimstone"}, "exactly these bodies round the sun: " + join(keys));
    check(H.sunRadius > 0, "the Sun");
    const int th = H.find("thane"), br = H.find("brimstone");
    check(th >= 0 && br >= 0 && H.bodies[br].parent == th && H.bodies[H.find("moon")].parent == H.find("home"), "the Moon goes round home, Brimstone round Thane");
    bool all = true; std::string not_;
    for (const SysBody& b : H.bodies) if (b.key != "home" && (!b.landable || !bodyCard(b.key))) { all = false; not_ += " " + b.key; }
    check(all, "every body but home has its card and is a place the ship goes" + not_);
    std::set<int> realms; for (const BodyCard& c : bodyCards()) realms.insert(c.realm);
    check(bodyCards().size() == 4 && realms.size() == 4 && bodyOfRealm(9) && bodyOfRealm(9)->key == "thane", "four worlds' cards, each its own realm (Thane's 9)");
    const BodyCard* T = bodyCard("thane");
    check(T && T->gravity < 1 && T->air != "breathable" && bodyStormKind(*T) == 3 && T->land.contains("islands") && T->land.contains("deck"),
          "Thane: low gravity, air you can't breathe, lightning storms, islands over a cloud deck");
    auto txt = readFile(dataDir() / "space" / "home_system.json");
    auto kit = readFile(dataDir() / "space" / "sky_kit.json");
    check(txt && kit && txt->find("vesper") == std::string::npos && txt->find("umber\"") == std::string::npos && kit->find("ice_giant") == std::string::npos,
          "no sky-only planet left in the sky's data");
  }

  printf("[every body reachable, in the path's order]\n");
  {
    ThreadPool pool(2); EventBus bus;
    LevelInfo li; li.name = "SystemTest"; li.seedText = "system";
    auto lv = Level::create(userSub("saves"), li, &pool, &bus);
    json& ship = lv->info.data["ship"];
    ship = json{{"power", true}, {"orbit", "home"}};
    auto canGo = [&](int level, int fuel, const std::string& from) {
      ship["level"] = level; ship["fuel"] = fuel; ship["orbit"] = from;
      std::set<std::string> s; for (const NavDest& d : navDestinations(*lv)) if (d.can && !d.jump && !d.crawl && !isSpacePlaceKey(d.key)) s.insert(d.key);   // (the bodies: the fields and derelicts off them are sim/space_places.h's)
      return s;
    };
    const auto at3 = canGo(3, 12, "home"), at4 = canGo(4, 12, "home"), at5 = canGo(5, 12, "home"), at7 = canGo(7, 40, "home");
    check(at3.empty(), "before the hull and the cargo beam, nowhere (" + join(at3) + ")");
    check(at4 == std::set<std::string>{"moon", "waystation"}, "after the home repairs: the Moon and the waystation (" + join(at4) + ")");
    check(at5 == std::set<std::string>{"moon", "rust", "waystation"}, "after the drive: and Rust, on the reserve bay's 12 cells (" + join(at5) + ")");
    check(at7 == std::set<std::string>{"moon", "rust", "thane", "brimstone", "waystation"}, "after the tank and the navigation core: every body (" + join(at7) + ")");
    ship["level"] = 6; ship["fuel"] = 0;
    check(shipFuelCap(*lv) == SHIP_FUEL_MAX, "the mended tank holds 40");
    ship["level"] = 5;
    check(shipFuelCap(*lv) == SHIP_FUEL_RESERVE && bodyCard("rust")->tripOut + bodyCard("rust")->tripBack <= SHIP_FUEL_RESERVE && bodyCard("thane")->tripOut + bodyCard("thane")->tripBack > SHIP_FUEL_RESERVE,
          "till then the reserve bay: Rust and back fits in it, the giant doesn't");
    ship["level"] = 7; ship["fuel"] = 40; ship["orbit"] = "thane";
    int hop = -1; for (const NavDest& d : navDestinations(*lv)) if (d.key == "brimstone") hop = d.cost;
    check(hop == 2, "from Thane to its moon Brimstone is a short hop (" + std::to_string(hop) + " cells)");
    ship["level"] = 8; ship["orbit"] = "home";
    bool jumps = false; for (const NavDest& d : navDestinations(*lv)) jumps |= d.jump && d.can;
    check(jumps, "the jump coil mended: the stars");
  }

  printf("[each repair's needs, from the worlds reached by then]\n");
  {
    const auto W = worldGives();
    // what only another world gives: the drops of its own blocks and creatures that no home block or creature gives
    std::set<std::string> offWorld;
    {
      std::set<std::string> homeDrops;
      // (the other worlds' own blocks: this milestone's, and the first space kit's)
      static const std::set<std::string> FIRST = {"moonsilver_ore", "heliotite_ore", "fire_opal_ore", "frost_fuel", "gas_pocket", "frozen_crude"};
      for (const BlockDef& b : R.blocks) {
        if (b.key.empty() || !b.has("natural")) continue;
        const std::string d = b.str("drop");
        const bool space = b.has("startingSystem") || FIRST.count(b.key);
        if (!space && !d.empty()) homeDrops.insert(d);
      }
      for (auto& [k, m] : R.mobs.items()) if (!m.value("spaceLife", false)) for (const json& d : m.value("drops", json::array())) if (d.is_array() && !d.empty()) homeDrops.insert(d[0].get<std::string>());
      for (auto& [w, S] : W) for (const std::string& it : S) if (!homeDrops.count(it)) offWorld.insert(it);
      for (const ItemDef& d : R.items) if (d.has("startingSystem") && !R.smelting.count(d.key)) offWorld.insert(d.key);   // (and everything made from them)
      offWorld.insert({"moonsilver_ingot", "sunbrass_ingot", "star_chart"});
    }
    printf("     only off home: %s\n", join(offWorld).c_str());
    // what can be had: home's own (every item not only off home), each reachable world's, and what's made from them
    json refining = json::object();
    if (auto rj = readJson(dataDir() / "recipes.json"); rj && rj->contains("refining")) refining = (*rj)["refining"];
    auto obtainable = [&](const std::set<std::string>& worlds) {
      std::set<std::string> have;
      for (const ItemDef& d : R.items) if (!offWorld.count(d.key)) have.insert(d.key);
      for (const std::string& w : worlds) if (W.count(w)) for (const std::string& it : W.at(w)) have.insert(it);
      for (bool grew = true; grew;) {
        grew = false;
        auto add = [&](const std::string& k) { if (!have.count(k)) { have.insert(k); grew = true; } };
        auto ok = [&](const std::string& k) {
          if (k.empty()) return true;
          if (k[0] == '#') { auto t = R.tags.find(k); if (t == R.tags.end()) return false; for (auto& x : t->second) if (have.count(x)) return true; return false; }
          return have.count(k) > 0;
        };
        for (const Recipe& r : R.recipes) {
          if (have.count(r.out)) continue;
          bool all = true;
          for (auto& [c, k] : r.key) all = all && ok(k);
          for (auto& k : r.items) all = all && ok(k);
          if (all) add(r.out);
        }
        for (auto& [in, out] : R.smelting) if (have.count(in)) add(out);
        for (auto& [in, o] : refining.items()) if (have.count(in) && o.is_array() && !o.empty()) add(o[0].get<std::string>());
      }
      return have;
    };
    auto rj = readJson(dataDir() / "space" / "repairs.json");
    int step = 0;
    for (const json& r : (*rj)["repairs"]) {
      step++;
      const int before = step - 1;   // (the repairs done when this one is fitted)
      std::set<std::string> worlds = {"home"};
      for (const BodyCard& c : bodyCards()) if (c.reach <= before) worlds.insert(c.key);
      const std::set<std::string> have = obtainable(worlds);
      std::string missing;
      for (auto& [k, n] : r["needs"].items()) if (!have.count(k)) missing += " " + k;
      const std::string where = r.value("where", std::string());
      check(missing.empty(), std::to_string(step) + " " + r.value("name", std::string()) + " (" + where + "): its needs can be had on " + join(worlds) + (missing.empty() ? "" : ": not" + missing));
      // and it needs its own world: without that world (or, the jump, without either of its two), it can't be had
      if (where != "home") {
        bool needsIt = true; std::string ws;
        for (size_t a = 0, b; a < where.size(); a = b + 1) {
          b = where.find('+', a); if (b == std::string::npos) b = where.size();
          const std::string w = where.substr(a, b - a); ws += " " + w;
          std::set<std::string> less = worlds; less.erase(w);
          const std::set<std::string> h2 = obtainable(less);
          bool lacks = false; for (auto& [k, n] : r["needs"].items()) lacks |= !h2.count(k);
          needsIt = needsIt && lacks && worlds.count(w);
        }
        check(needsIt, std::to_string(step) + ": the trip is needed: what it wants comes from" + ws + ", reached by then");
      }
    }
  }

  printf("[the suit for each world, before you first go]\n");
  {
    // the best suit (and one module) that the fabricator makes from what's had by the time a world opens: its warmth
    // covers the world's deep and its day or its night, its shielding the world's radiation
    struct Suit { std::string key; float lo, hi; int rad, gate; std::set<std::string> needs; };
    std::vector<Suit> suits;
    for (const Recipe& r : R.recipes) {
      const ItemDef* d = R.item(r.out);
      if (!d || !d->props.contains("suit") || d->props["suit"].value("slot", -1) != 1) continue;
      Suit s{r.out, d->props["suit"].value("warmLo", -1e9f), d->props["suit"].value("warmHi", 1e9f), d->props["suit"].value("rad", 0), r.props.value("shipLevel", 0), {}};
      for (auto& [c, k] : r.key) s.needs.insert(k);
      suits.push_back(s);
    }
    const std::map<std::string, std::string> metalFrom = {{"moonsilver_ingot", "moon"}, {"sunbrass_ingot", "rust"}, {"fire_opal", "brimstone"}, {"nebulite_shard", "far"}};
    for (const BodyCard& c : bodyCards()) {
      std::set<std::string> before = {"home"};   // (the worlds opened before it)
      for (const BodyCard& o : bodyCards()) if (o.reach < c.reach) before.insert(o.key);
      std::string best; bool ok = false;
      for (const Suit& s : suits) {
        if (s.gate > c.reach) continue;
        bool can = true;
        for (const std::string& n : s.needs) if (metalFrom.count(n) && !before.count(metalFrom.at(n))) can = false;
        if (!can) continue;
        for (const vec2 m : {vec2(-40, 0), vec2(0, 40)}) {   // (a heater or a cooler module in its socket)
          const float lo = s.lo + m.x, hi = s.hi + m.y;
          auto in = [&](float t) { return t >= lo && t <= hi; };
          if (in(c.tempDeep) && (in(c.tempDay) || in(c.tempNight)) && s.rad >= c.rad) { ok = true; best = s.key; }
        }
      }
      check(ok, c.name + ": a suit to be had before you first go (" + (best.empty() ? "none" : best) + ")");
    }
  }

  printf("[models: creatures, items, plants]\n");
  {
    TileSet ts;
    check(loadBuiltinTiles(ts), "the built-in tiles load");
    applyResourcePack(ts, "");
    std::string bad; int n = 0;
    for (auto& [k, m] : R.mobs.items()) {
      if (!m.value("startingSystem", false)) continue;
      n++;
      const RigModel* M = rigModel(m.value("model", std::string()));
      std::vector<CreaturePics> pics; std::vector<u8> hidden;
      LowPolyCreature C;
      if (!M || lowPolySpeciesOf(*M).empty() || !creaturePartPicsFrom(ts, M->key, pics, hidden) || !buildLowPolyCreature(*M, pics, hidden, C)) { bad += " " + k; continue; }
      size_t shaped = 0; for (u8 s : C.shaped) shaped += s;
      if (shaped < M->parts.size() || C.triangles() > lowPolyCreatureBudget(*M) * 12 / 10) bad += " " + k + "(" + std::to_string(shaped) + "/" + std::to_string(M->parts.size()) + " parts, " + std::to_string(C.triangles()) + " tris)";
    }
    check(n >= 8 && bad.empty(), "every new creature (" + std::to_string(n) + ") has a low-poly model, every part shaped" + bad);
    bad.clear(); n = 0;
    for (const ItemDef& d : R.items) {
      if (!d.has("startingSystem") && !(d.has("spaceModel") && materialShapeKind(d.str("spaceModel")))) continue;
      n++;
      VoxelModel vm;
      if (!spaceItemKey(d.key) || !buildSpaceItem(d.key, ts, vm) || vm.data.verts.empty()) bad += " " + d.key;
    }
    check(n >= 25 && bad.empty(), "every new item (" + std::to_string(n) + ") has its low-poly shape" + bad);
    bad.clear(); n = 0;
    for (const BodyCard& c : bodyCards()) for (const json& f : c.land.value("flora", json::array())) {
      const BlockId b = R.blockId(f.value("block", std::string()));
      if (!b) { bad += " " + f.value("block", std::string()) + "(no block)"; continue; }
      const BlockDef& D = R.block(b);
      if (D.str("drop").empty() || !R.item(D.str("drop"))) bad += " " + D.key + "(drops nothing)";
      if (D.key == "storm_vent") continue;   // (set into the ground: a block of rock)
      n++;
      if (!D.has("organic") || !organicShapeKnown(D.str("organicShape"))) bad += " " + D.key;
    }
    check(n >= 9 && bad.empty(), "every world's plant (" + std::to_string(n) + ") has its own shape and gives something" + bad);
  }

  printf("[Thane's land]\n");
  {
    const BodyCard* T = bodyCard("thane");
    WorldGenOptions o; o.seed = 1234; o.extra = json{{"body", "thane"}}; o.worldType = "planet";
    auto gen = std::make_unique<WorldGen>(o);
    const DimGenerator* g = gen ? gen->forDim(DIM_OVERWORLD) : nullptr;
    check(g != nullptr, "Thane has a generator");
    if (g && T) {
      ColumnSample s; g->sample(0, 0, s);
      const int sp = g->spawnHeight(0, 0);
      check(s.floatBottom > 0 && s.height > s.floatBottom && sp > s.height && sp > 100, "an island over the landing ground, floating (" + std::to_string(s.floatBottom) + " to " + std::to_string(s.height) + ")");
      int deck = 0, isles = 0;
      for (int x = -600; x <= 600; x += 12) for (int z = -600; z <= 600; z += 12) { ColumnSample q; g->sample(x, z, q); if (q.floatBottom > 0) isles++; else deck++; }
      check(isles > 200 && deck > isles, "islands here and there over the deck (" + std::to_string(isles) + " columns of island, " + std::to_string(deck) + " of deck)");
    }
  }
  printf("\n%d passed, %d failed\n", passes, fails);
  return fails ? 1 : 0;
}
