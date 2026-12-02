// tools/test_items_space.cpp — the space era's items and economy (tools/port/items_space.py; handoff ITEMS_COVERAGE.md):
// every new item is a low-poly model painted from its own picture; the four basics stand on every rolled world within 200
// blocks of its middle and fall from its plants and rock; each star colour has its metal; each component is used by three
// recipes or more; no new recipe needs a thing no world, creature, vendor or other recipe gives; the refiners refine by
// their book (one hopper, three; a batch every so many seconds, the tray filling); the trade goods in all seven of the
// market's categories, three tiers each; four furniture themes of twenty pieces, each a real prop doing its job by hand.
// No GL. Run: ./build/test_items_space (exit code = failures)
#include "core/init.h"
#include "core/registry.h"
#include "assets/tileset.h"
#include "assets/item_models.h"
#include "assets/item_lowpoly.h"
#include "assets/prop_lowpoly.h"
#include "gen/planet_record.h"
#include "gen/generator.h"
#include "gen/space_bodies.h"
#include "gen/galaxy.h"
#include "world/chunk.h"
#include "world/dims.h"
#include "sim/refiner.h"
#include "sim/multitool.h"
#include "sim/fabricator.h"
#include "sim/space_basics.h"
#include "sim/prop_store.h"
#include "common/fs.h"
#include <cmath>
#include <cstdio>
#include <algorithm>
#include <map>
#include <set>
#include <string>

using namespace dq;
static int passes = 0, fails = 0;
static void check(bool ok, const std::string& what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str()); (ok ? passes : fails)++; }

static json data(const char* f) { return readJson(dataDir() / f).value_or(json()); }

int main(int argc, char** argv) {
  CoreOptions co; co.server = true; co.userDirOverride = "build/scratch/dq-test-items-space";
  for (int i = 1; i < argc; i++) if (std::string(argv[i]) == "--userdir" && i + 1 < argc) co.userDirOverride = argv[++i];
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }
  const Registry& R = reg();
  TileSet ts;
  check(loadBuiltinTiles(ts), "the built-in tiles load");
  const json recipes = data("recipes.json"), refining = data("space/refining.json"), market = data("space/market.json"), station = data("space/station.json");

  printf("[every new item: low-poly, painted from its own picture]\n");
  std::vector<std::string> mine;
  for (const ItemDef& d : R.items) if (d.has("itemsSpace") && d.block.empty()) mine.push_back(d.key);
  {
    int built = 0; std::string bad;
    for (const std::string& k : mine) {
      const ItemDef* d = R.item(k);
      VoxelModel m;
      const bool pic = ts.index.count(d->icon) > 0;
      const bool ok = pic && spaceItemKey(k) && buildSpaceItem(k, ts, m) && !m.data.verts.empty();
      if (ok) built++; else bad += " " + k;
    }
    check(mine.size() >= 44, "the new items are there (" + std::to_string(mine.size()) + ")");
    check(built == (int)mine.size(), "each has its picture and builds low-poly (" + std::to_string(built) + " of " + std::to_string(mine.size()) + ")" + bad);
  }

  printf("[the four basics on every world off home]\n");
  {
    const json B = planetKinds().value("resources", json::object()).value("basics", json::array());
    std::map<std::string, std::string> gives;   // deposit block -> its basic
    for (const json& b : B) { const std::string k = b.value("block", std::string()); if (R.blockId(k)) gives[k] = R.block(R.blockId(k)).str("drop"); }
    std::set<std::string> basics; for (auto& [k, v] : gives) basics.insert(v);
    check(gives.size() == 4 && basics == std::set<std::string>{"biomass", "aerium", "salt_crystal", "iron_dust"}, "four deposits, one for each basic");
    // rolled worlds of every biome kind: each of the four within 200 blocks of the middle
    int worlds = 0, good = 0; std::string bad;
    for (auto& [biome, def] : planetKinds()["biomes"].items()) {
      PlanetAddress a; a.worldSeed = 777; a.key = "s7p0"; a.system = "s7"; a.body = 0; a.starClass = "amber"; a.ring = -1; a.coreLy = 40000; a.force = {{"biome", biome}};
      const PlanetRecord rec = rollPlanet(a);
      WorldGenOptions o; o.seed = 777; o.worldType = "planet";
      o.extra = {{"card", {{"land", rec.land}, {"name", "test"}}}, {"body", "itest_" + biome}};
      WorldGen gen(o);
      DimGenerator* g = gen.forDim(DIM_OVERWORLD);
      if (!g) continue;
      worlds++;
      std::set<std::string> found;
      for (int r = 0; r <= 12 && found.size() < 4; r++)   // rings of chunks out from the middle (12 chunks: 192 blocks)
        for (int cz = -r; cz <= r && found.size() < 4; cz++) for (int cx = -r; cx <= r && found.size() < 4; cx++) {
          if (std::max(std::abs(cx), std::abs(cz)) != r) continue;
          Chunk c(DIM_OVERWORLD, cx, cz); g->generate(c);
          for (int i = 0; i < 16 * 16 * 256; i++) {
            const BlockId b = c.get(i & 15, i >> 8, (i >> 4) & 15);
            if (b && gives.count(R.block(b).key)) found.insert(gives[R.block(b).key]);
          }
        }
      if (found.size() == 4) good++; else bad += " " + biome + "(" + std::to_string(found.size()) + ")";
    }
    check(worlds >= 8 && good == worlds, "every rolled world kind out in the open galaxy has all four within 200 blocks (" + std::to_string(good) + " of " + std::to_string(worlds) + ")" + bad);
    {   // real open-galaxy worlds of a real seed (the stars a jump out from home): all four round where you land
      const i32 seed = 1335831723;   // ("hello")
      setGalaxySeed(seed);
      int n = 0, ok = 0; std::string bad;
      std::vector<std::string> keys = {"s537888608p0"};   // (the one the loop playtest lands on: "/ship land outward")
      for (const GalaxyStar& gs : galaxyStarsNear(seed, galaxyHomePos(), 160)) if (gs.packed != 0 && keys.size() < 6) keys.push_back(gs.key + "p0");
      for (const std::string& key : keys) {
        const PlanetRecord* rec = planetRecord(key, seed);
        if (!rec) continue;
        n++;
        WorldGenOptions o; o.seed = seed; o.worldType = "planet"; o.extra = {{"card", {{"land", rec->land}, {"name", "test"}}}, {"body", "itest_" + key}};
        WorldGen gen(o); DimGenerator* g = gen.forDim(DIM_OVERWORLD);
        std::map<std::string, int> cnt;
        for (int cz = -6; cz < 6; cz++) for (int cx = -6; cx < 6; cx++) {
          Chunk c(DIM_OVERWORLD, cx, cz); g->generate(c);
          for (int i = 0; i < 16 * 16 * 256; i++) { const BlockId b = c.get(i & 15, i >> 8, (i >> 4) & 15); if (b && gives.count(R.block(b).key)) cnt[gives[R.block(b).key]]++; }
        }
        if (cnt.size() == 4) ok++;
        bad += " " + key + "(" + rec->biome + ":"; for (auto& [k, v] : cnt) bad += " " + k + " " + std::to_string(v); bad += ")";
      }
      check(n >= 3 && ok == n, "the worlds a jump out from home have all four near the landing (" + std::to_string(ok) + " of " + std::to_string(n) + ")" + bad);
    }
    {   // the near six keep their land as it was (old saves): no deposits rolled into it, their old star metal
      PlanetAddress a; a.worldSeed = 777; a.key = "s0p0"; a.system = "s0"; a.body = 0; a.starClass = "red"; a.ring = 1;
      const PlanetRecord rec = rollPlanet(a);
      bool ruby = false; for (const PlanetResource& r : rec.resources) if (r.block == "ruby_ore" || r.block == "rubrite_ore") ruby |= r.block == "ruby_ore";
      check(!rec.land.contains("basics") && ruby, "a near star's world is rolled as it always was (no deposits, its old red-star ruby)");
    }
    // the land's share: plants give biomass, rock iron dust (off home only)
    const BlockId stone = R.blockId("stone"), leaves = R.blockId("leaves"), sand = R.blockId("sand");
    check(basicKindOf(R.blockId("frost_bloom")) == "crystal", "a crystal breathes out aerium now and then");
    check(basicKindOf(stone) == "rock" && basicKindOf(leaves) == "leaves" && basicKindOf(sand) == "sand" && basicKindOf(R.blockId("iron_ore")).empty() && basicKindOf(R.blockId("salt_crust")).empty(),
          "stone is rock, leaves leaves, sand sand; an ore and a deposit give only their own");
    std::vector<ItemStack> homeOut, moonOut;
    basicsDrops(REALM_MAIN, stone, homeOut, 0.0f, 0.5f);
    const BodyCard* moon = bodyCard("moon");
    if (moon) basicsDrops(moon->realm, stone, moonOut, 0.0f, 0.5f);
    check(homeOut.empty() && moon && !moonOut.empty() && moonOut[0].id == "iron_dust", "rock gives iron dust on the Moon, nothing extra at home");
  }

  printf("[the star metals by colour]\n");
  {
    const json SM = data("space/star_metals.json");
    std::string bad; int ok = 0;
    for (const char* c : {"amber", "red", "green", "blue", "violet"}) {
      const json m = SM.value(c, json::object());
      const std::string ore = m.value("ore", std::string()), metal = m.value("metal", std::string());
      PlanetAddress a; a.worldSeed = 99; a.key = "s7p1"; a.system = "s7"; a.body = 1; a.starClass = c; a.ring = -1; a.coreLy = 40000; a.force = {{"biome", "barren"}};
      const PlanetRecord rec = rollPlanet(a);
      bool rolled = false; for (const PlanetResource& r : rec.resources) if (r.block == ore) rolled = true;
      const bool good = R.blockId(ore) && R.block(R.blockId(ore)).str("drop") == metal && R.item(metal) && rolled;
      if (good) ok++; else bad += std::string(" ") + c;
    }
    check(ok == 5, "each colour's worlds hold its own metal, ore dropping metal (" + std::to_string(ok) + " of 5)" + bad);
    check(R.item(SM.value("alloy", std::string())) && R.item(SM["centre"].value("metal", std::string())), "the alloy and the Centre's starheart are items");
  }

  // ---- the recipe book (crafted, at the fabricator, refined)
  std::map<std::string, int> uses;    // item -> recipes it goes into
  std::vector<std::pair<std::string, std::vector<std::string>>> mineRecipes;   // out, ins
  std::set<std::string> made;         // made by some recipe
  for (const json& r : recipes["recipes"]) {
    if (!r.is_object()) continue;
    std::vector<std::string> ins;
    if (r.contains("items")) for (const json& k : r["items"]) if (k.is_string()) ins.push_back(k.get<std::string>());
    if (r.contains("key")) for (auto& [c, k] : r["key"].items()) if (k.is_string()) ins.push_back(k.get<std::string>());
    std::set<std::string> u(ins.begin(), ins.end());
    for (auto& k : u) uses[k]++;
    made.insert(r.value("out", std::string()));
    if (r.value("itemsSpace", false)) mineRecipes.push_back({r.value("out", std::string()), ins});
  }
  for (const json& r : refining["recipes"]) {
    std::vector<std::string> ins; for (const json& i : r["in"]) ins.push_back(i[0].get<std::string>());
    for (auto& k : ins) uses[k]++;
    made.insert(r["out"][0].get<std::string>());
    mineRecipes.push_back({r["out"][0].get<std::string>(), ins});
  }
  if (recipes.contains("smelting")) for (auto& [k, v] : recipes["smelting"].items()) if (v.is_string()) made.insert(v.get<std::string>());

  printf("[components: each in three recipes or more]\n");
  {
    std::string bad; int n = 0;
    for (const char* c : {"metal_plating", "carbon_weave", "seal_strip", "micro_chip", "wiring_loom", "bonding_gel", "flux_core", "logic_lattice"}) {
      n++;
      if (uses[c] < 3) bad += std::string(" ") + c + "(" + std::to_string(uses[c]) + ")";
    }
    check(n == 8 && bad.empty(), "eight components, each used by 3+ recipes" + bad);
  }

  printf("[no dead end: every input of the new recipes can be had]\n");
  {
    std::set<std::string> have;
    for (size_t i = 1; i < R.blocks.size(); i++) {   // what the land drops (natural blocks: the worlds' ground, ores, plants, deposits)
      const BlockDef& b = R.blocks[i];
      if (!(b.has("natural") || b.has("terrain") || b.has("organic"))) continue;
      have.insert(b.key);
      const std::string d = b.str("drop"); if (!d.empty()) have.insert(d);
    }
    for (const char* k : {"oak_log", "cobblestone", "dirt", "sand", "gravel"}) have.insert(k);
    if (R.mobs.is_object()) for (auto& [k, m] : R.mobs.items()) if (m.contains("drops") && m["drops"].is_array()) for (const json& d : m["drops"]) if (d.is_array() && !d.empty() && d[0].is_string()) have.insert(d[0].get<std::string>());
    if (auto bj = readJson(dataDir() / "space" / "basics.json")) for (const json& r : (*bj)["rules"]) have.insert(r.value("item", std::string()));
    for (auto& [stall, s] : station.items()) if (s.is_object() && s.contains("sells")) for (const json& l : s["sells"]) have.insert(l.value("item", std::string()));
    for (const json& g : market["goods"]) have.insert(g.value("item", std::string()));   // (the trade terminal sells every good of the market)
    // made from what can be had, till nothing more comes
    std::vector<std::pair<std::string, std::vector<std::string>>> all = mineRecipes;
    for (const json& r : recipes["recipes"]) {
      if (!r.is_object()) continue;
      std::vector<std::string> ins;
      if (r.contains("items")) for (const json& k : r["items"]) if (k.is_string()) ins.push_back(k.get<std::string>());
      if (r.contains("key")) for (auto& [c, k] : r["key"].items()) if (k.is_string()) ins.push_back(k.get<std::string>());
      all.push_back({r.value("out", std::string()), ins});
    }
    if (recipes.contains("smelting")) for (auto& [k, v] : recipes["smelting"].items()) if (v.is_string()) all.push_back({v.get<std::string>(), {k}});
    for (bool grew = true; grew;) {
      grew = false;
      for (auto& [out, ins] : all) {
        if (have.count(out)) continue;
        bool ok = true; for (auto& k : ins) if (k.empty() || (k[0] != '#' && !have.count(k))) { ok = false; break; }
        if (ok) { have.insert(out); grew = true; }
      }
    }
    std::set<std::string> missing;
    for (auto& [out, ins] : mineRecipes) for (auto& k : ins) if (!k.empty() && k[0] != '#' && !have.count(k)) missing.insert(k);
    std::string list; for (auto& k : missing) list += " " + k;
    check(missing.empty(), "every ingredient of the new recipes comes from a world, a creature, a vendor or a recipe" + list);
    int out = 0; for (const std::string& k : mine) if (have.count(k)) out++;
    check(out == (int)mine.size(), "and every new item can be had (" + std::to_string(out) + " of " + std::to_string(mine.size()) + ")");
  }

  printf("[the refiners]\n");
  {
    const BlockId fr = R.blockId("field_refiner"), rf = R.blockId("refinery");
    check(fr && R.block(fr).props.value("refiner", 0) == 1 && rf && R.block(rf).props.value("refiner", 0) == 3 && !R.block(rf).has("furnace"),
          "the field refiner has one hopper, the refinery three (no furnace screen)");
    check(propKey("prop:" + R.block(fr).str("lowpoly")) && propKey("prop:" + R.block(rf).str("lowpoly")), "both are low-poly props");
    int ones = 0, twos = 0, threes = 0;
    for (const RefineRecipe& r : refineRecipes()) (r.in.size() == 1 ? ones : r.in.size() == 2 ? twos : threes)++;
    check(ones >= 20 && twos >= 10 && threes >= 4, "refining in every shape: " + std::to_string(ones) + " one-input, " + std::to_string(twos) + " two, " + std::to_string(threes) + " three");
    check(refinerTakes("biomass", 1) && refinerTakes("crude_lump", 1) && !refinerTakes("frost_petal", 1) && refinerTakes("frost_petal", 3), "the field refiner takes one-input things only; the refinery more");
    // a batch every so many seconds while there's enough in and room on the tray
    json rec = {{"in", json::array({ItemStack("biomass", 5).toJson()})}};
    const int ri = refinerMatch({ItemStack("biomass", 5)});
    check(ri >= 0 && refineRecipes()[(size_t)ri].out == "packed_biomass", "biomass alone refines to packed biomass");
    const float secs = ri >= 0 ? refineRecipes()[(size_t)ri].secs : 10;
    int b0 = refinerSettle(rec, 1, 100.0);
    int b1 = refinerSettle(rec, 1, 100.0 + secs * 1.5);
    int b2 = refinerSettle(rec, 1, 100.0 + secs * 10);
    const ItemStack in = ItemStack::fromJson(rec["in"][0]), out = ItemStack::fromJson(rec.value("out", json()));
    check(b0 == 0 && b1 == 1 && b2 == 1 && in.n == 1 && out.id == "packed_biomass" && out.n == 2 && !rec.contains("at"),
          "it starts, makes one batch a time, stops when too little is left (" + std::to_string(b0) + "/" + std::to_string(b1) + "/" + std::to_string(b2) + ", " + std::to_string(in.n) + " in, " + std::to_string(out.n) + " out)");
    check(refinerMatch({ItemStack("biomass", 4), ItemStack("iron_dust", 4)}) < 0, "a mix no recipe has makes nothing");
    const int r3 = refinerMatch({ItemStack("biomass", 2), ItemStack("aerium", 1), ItemStack("salt_crystal", 1)});
    check(r3 >= 0 && refineRecipes()[(size_t)r3].in.size() == 3, "three in, exactly a recipe's things: its recipe");
    json full = {{"in", json::array({ItemStack("biomass", 40).toJson()})}, {"out", ItemStack("iron_ingot", 1).toJson()}};
    check(refinerSettle(full, 1, 0) == 0 && !full.contains("at"), "something else on the tray: it waits for a hand");
  }

  printf("[the trade goods and the market]\n");
  {
    std::map<std::string, std::set<int>> tiers;   // category -> base values of its trade goods
    std::set<std::string> inMarket; for (const json& g : market["goods"]) inMarket.insert(g.value("item", std::string()));
    int goods = 0; std::string bad;
    for (const ItemDef& d : R.items) {
      if (!d.has("tradeGood")) continue;
      goods++;
      if (!inMarket.count(d.key)) bad += " " + d.key;
    }
    for (const json& g : market["goods"]) { const ItemDef* d = R.item(g.value("item", std::string())); if (d && d->has("tradeGood")) tiers[g.value("cat", std::string())].insert(g.value("base", 0)); }
    int cats = 0; for (auto& [c, t] : tiers) if (t.size() >= 3) cats++;
    check(goods == 35 && bad.empty(), "35 trade goods, all at the trade terminals" + bad);
    int five = 0; for (auto& [c, t] : tiers) if (t.size() >= 5) five++;
    check(cats == 7 && five == 7, "all seven categories, five tiers each, as the reference's (" + std::to_string(five) + ")");
    int lines = 0, missing = 0;
    for (auto& [stall, s] : station.items()) if (s.is_object()) for (const char* side : {"sells", "buys"}) if (s.contains(side))
      for (const json& l : s[side]) if (l.value("itemsSpace", false)) { lines++; if (!R.item(l.value("item", std::string()))) missing++; }
    check(lines >= 25 && missing == 0, "the stalls sell and buy the new things (" + std::to_string(lines) + " lines)");
    const json salvage = data("space/salvage.json");
    int loot = 0; for (auto& [t, T] : salvage["tables"].items()) for (const json& l : T.value("lines", json::array())) if (l.value("itemsSpace", false)) loot++;
    check(loot >= 12, "wrecks and crashed containers give them (" + std::to_string(loot) + " loot lines)");
  }

  printf("[batteries and health packs by tier; the asteroid fields' finds; a sea's own]\n");
  {
    float last = 0; bool up = true; int n = 0;
    for (const char* k : {"multitool_battery", "battery_dense", "battery_flux", "battery_lattice"}) {
      const float c = batteryChargeOf(k); n += c > 0; up = up && c > last; last = c;
      VoxelModel m; if (!R.item(k) || !buildSpaceItem(k, ts, m) || m.data.verts.empty()) up = false;
    }
    check(n == 4 && up, "four battery tiers, each stronger, each a low-poly battery");
    float lh = 0; bool hu = true;
    for (const char* k : {"med_patch", "med_pack", "trauma_kit"}) { const ItemDef* d = R.item(k); const float h = d && d->props.contains("hazardPack") ? d->props["hazardPack"].value("heal", 0.f) : 0.f; hu = hu && h > lh; lh = h; }
    check(hu, "three health packs, each healing more");
    const json A = data("space/asteroid_items.json");
    int ai = 0, bad = 0; for (const char* kind : {"common", "fuel", "uncommon", "rare"}) for (const json& l : A.value(kind, json::array())) { ai++; if (!R.item(l.value("item", std::string()))) bad++; }
    check(ai >= 6 && bad == 0, "the asteroid fields' table names real items (" + std::to_string(ai) + " lines)");
    // a sea world out in the open galaxy: salt beds and fronds on its floor, under the water
    PlanetAddress a; a.worldSeed = 31; a.key = "s7p2"; a.system = "s7"; a.body = 2; a.starClass = "amber"; a.ring = -1; a.coreLy = 40000; a.force = {{"biome", "ocean"}, {"sea", "ocean"}};
    const PlanetRecord rec = rollPlanet(a);
    WorldGenOptions o; o.seed = 31; o.worldType = "planet"; o.extra = {{"card", {{"land", rec.land}, {"name", "test"}}}, {"body", "itest_sea"}};
    WorldGen gen(o); DimGenerator* g = gen.forDim(DIM_OVERWORLD);
    int beds = 0, fronds = 0, wet = 0; const BlockId sb = R.blockId("salt_bed"), sf = R.blockId("sea_frond_plant");
    for (int cz = -4; cz < 4 && g; cz++) for (int cx = -4; cx < 4; cx++) {
      Chunk c(DIM_OVERWORLD, cx, cz); g->generate(c);
      for (int i = 0; i < 16 * 16 * 256; i++) { const int lx = i & 15, y = i >> 8, lz = (i >> 4) & 15; const BlockId b = c.get(lx, y, lz);
        if (b == sb || b == sf) { (b == sb ? beds : fronds)++; if ((c.getMeta(lx, y, lz) & 0x80) && R.tLiquid[c.get(lx, std::min(255, y + 1), lz)] == 1) wet++; } }
    }
    check(rec.sea != "none" && beds > 0 && fronds > 0 && wet > (beds + fronds) / 2, "a sea world's floor grows salt beds (" + std::to_string(beds) + ") and fronds (" + std::to_string(fronds) + "), in the water");
  }

  printf("[the fabricator's holo by kind]\n");
  {
    std::map<std::string, int> per; int none = 0;
    for (const Recipe& r : R.recipes) if (r.props.is_object() && r.props.value("fabricator", false)) { const std::string c = fabCategory(r); per[c]++; if (std::find(fabCategoryOrder().begin(), fabCategoryOrder().end(), c) == fabCategoryOrder().end()) none++; }
    check(none == 0 && per["furniture:station"] == 20 && per["furniture:alien"] == 20 && per["components"] >= 7 && per["packs"] >= 10 && per["machines"] >= 2 && per["ship"] >= 5,
          "every fabricator recipe falls in a kind on its holo's filter (furniture by theme 20 each, components " + std::to_string(per["components"]) + ", packs " + std::to_string(per["packs"]) + ", ship " + std::to_string(per["ship"]) + ")");
  }

  printf("[the reference's money: one scale]\n");
  {   // every data the reference's units or nanites were turned into coins for says which scale (tools/port/money.py)
    const json sal = data("space/salvage.json"), places = data("space/space_places.json");
    const json m = market.value("money", json()), ms = sal.value("money", json()), mp = places.value("money", json());
    check(m.is_object() && m == ms && m == mp && m.value("unitsPerCoin", 0) == 2500 && m.value("nanitesPerCoin", 0) == 10,   // (m an object before value(): a data without it is a fail, not a throw)
          "the market, the wreck tables and the space places all turn the reference's money into coins at one scale (" + m.dump() + " / " + ms.dump() + " / " + mp.dump() + ")");
    const double upc = m.is_object() ? m.value("unitsPerCoin", 1.0) : 1.0;
    int refs = 0, off = 0; std::string bad;
    for (const json& g : market["goods"]) if (g.contains("ref")) {
      refs++;
      const int want = std::max(1, (int)(g["ref"].get<double>() / upc + 0.5));
      if (g.value("base", 0) != want) { off++; bad += " " + g.value("item", std::string()); }
    }
    check(refs >= 35 && off == 0, "every trade good is worth its reference value on that scale (" + std::to_string(refs) + " goods)" + bad);
  }

  printf("[four furniture themes, used by hand]\n");
  {
    std::map<std::string, int> theme;
    std::string bad; int seats = 0, beds = 0, stores = 0, lights = 0, tables = 0;
    for (size_t i = 1; i < R.blocks.size(); i++) {
      const BlockDef& b = R.blocks[i];
      if (!b.has("itemsSpace") || b.key.size() < 3 || b.key[2] != '_' || !R.item(b.key) || !R.item(b.key)->has("theme")) continue;
      theme[R.item(b.key)->str("theme")]++;
      const std::string lp = b.str("lowpoly");
      if (!propKey("prop:" + lp)) bad += " " + b.key;
      if (b.has("seat")) seats++;
      if (b.has("bed")) { beds++; if (!propKey("prop:" + b.str("lowpolyHead")) || !propKey("prop:" + b.str("lowpolyItem"))) bad += " " + b.key + "(halves)"; }
      if (b.has("container")) { stores++; if (!propStore(lp) || !propOpening(lp)) bad += " " + b.key + "(opens)"; }
      if (b.props.value("light", 0) > 0) lights++;
      if (b.has("table")) tables++;
    }
    check(theme.size() == 4 && theme["Station"] == 20 && theme["Outpost"] == 20 && theme["Alien"] == 20 && theme["Derelict"] == 20, "four themes of twenty pieces");
    check(bad.empty(), "each is a real low-poly prop; beds have both halves; stores open where they stand" + bad);
    check(seats == 12 && beds == 4 && stores == 12 && lights >= 28 && tables == 8, "seats " + std::to_string(seats) + ", beds " + std::to_string(beds) + ", stores " + std::to_string(stores) + ", lights " + std::to_string(lights) + ", tables " + std::to_string(tables));
  }

  printf("\n%d passed, %d failed\n", passes, fails);
  return fails;
}
