// tools/test_planet_life.cpp — life on the other worlds (tools/port/planet_life.py, tools/port/life_kit.py):
//   decor (stage 2): every world's decor list names blocks that exist, drawn by the rock kit, giving something; generated,
//     each world stands thick with it at the references' densities (per chunk), every stacked piece knows its place in
//     its stack, and nothing stands in the air;
//   plants (stage 3): every plant a shape of the plant kit, swaying where it's soft, giving something; each world's new
//     plants grow at their densities; the starting system's plants still grow;
//   creatures (stage 4): every kit creature has its own pictures (no home creature's skin, no colour wash), a low-poly
//     model from its plan's shaper with every part shaped within its budget, its drops real items; no creature on the four
//     worlds is a home creature recoloured;
//   materials and tools (stage 5): every new item has its low-poly shape and a use (a recipe takes it, or it's food, a
//     tool or worn); each world's metal makes tools a tier above the last.
#include "gen/space_bodies.h"
#include "gen/generator.h"
#include "core/init.h"
#include "core/registry.h"
#include "common/fs.h"
#include "common/part_tree.h"
#include "core/tool_parts.h"
#include "world/chunk.h"
#include "world/dims.h"
#include "sim/creature_rig.h"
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
static std::string fmt(double v) { char b[32]; snprintf(b, sizeof b, "%.1f", v); return b; }

// a world's chunks generated: how many of each block stand on it, per chunk; stacks and footing checked
struct Census { std::map<std::string, double> per; int chunks = 0; std::string badStack, floating; };
static Census census(const std::string& body, int span) {
  Census C;
  WorldGenOptions o; o.seed = 1234; o.extra = json{{"body", body}}; o.worldType = "planet";
  auto gen = std::make_unique<WorldGen>(o);
  DimGenerator* g = gen ? gen->forDim(DIM_OVERWORLD) : nullptr;
  if (!g) return C;
  const Registry& R = reg();
  std::map<std::string, long> n;
  for (int cz = -span; cz < span; cz++) for (int cx = -span; cx < span; cx++) {
    Chunk c(DIM_OVERWORLD, cx, cz);
    g->generate(c);
    C.chunks++;
    for (int z = 0; z < 16; z++) for (int x = 0; x < 16; x++) for (int y = 3; y < 254; y++) {
      const BlockId b = c.get(x, y, z);
      if (!b) continue;
      const BlockDef& D = R.block(b);
      if (!D.has("planetDecor") && !D.has("planetFlora") && !D.has("startingSystem")) continue;
      const u8 m = c.getMeta(x, y, z);
      if ((m & 15) == 0) n[D.key]++;   // (a stack counts once, at its foot)
      if (m) {   // a piece of a stack: its place under its height, the piece under it the one before (or the ground)
        const int idx = m & 15, h = (m >> 4) + 1;
        const bool ok = idx < h && (idx == 0 ? c.get(x, y - 1, z) != b : (c.get(x, y - 1, z) == b && (c.getMeta(x, y - 1, z) & 15) == idx - 1));
        if (!ok && C.badStack.size() < 80) C.badStack += " " + D.key;
      }
      if ((m & 15) == 0 && D.str("organicShape").size() && !D.has("hangs")) {   // its foot on something solid
        const BlockId u = c.get(x, y - 1, z), a = c.get(x, y + 1, z);   // (or hanging from the rock over it: a crystal under an island)
        if ((!u || !R.tSolid[u] || R.tOrganic[u]) && !(a && R.tSolid[a] && !R.tOrganic[a]) && D.key != "storm_vent" && C.floating.size() < 80) C.floating += " " + D.key + "@" + std::to_string(cx * 16 + x) + "," + std::to_string(y) + "," + std::to_string(cz * 16 + z);
      }
    }
  }
  for (auto& [k, v] : n) C.per[k] = (double)v / C.chunks;
  return C;
}

int main(int argc, char** argv) {
  std::string ud = (fs::temp_directory_path() / "dq-test-planet-life").string();
  for (int i = 1; i < argc; i++) if (std::string(argv[i]) == "--userdir" && i + 1 < argc) ud = argv[++i];
  std::error_code ec; fs::remove_all(ud, ec);
  CoreOptions co; co.server = true; co.userDirOverride = ud;
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }
  const Registry& R = reg();
  setGalaxySeed(424242);

  printf("[decor: each world's, drawn by the rock kit]\n");
  {
    std::string bad; int n = 0;
    for (const BodyCard& c : bodyCards()) {
      const json& L = c.land.value("decor", json::array());
      if (L.empty()) bad += " " + c.key + "(no decor)";
      for (const json& f : L) {
        const BlockId b = R.blockId(f.value("block", std::string()));
        if (!b) { bad += " " + f.value("block", std::string()) + "(no block)"; continue; }
        const BlockDef& D = R.block(b);
        n++;
        if (!D.has("organic") || !decorShapeKnown(D.str("organicShape"))) bad += " " + D.key + "(not a rock-kit shape)";
        if (D.str("drop").empty() || !R.item(D.str("drop"))) bad += " " + D.key + "(drops nothing)";
      }
    }
    check(n >= 20 && bad.empty(), "every world has its decor (" + std::to_string(n) + " kinds), each a rock-kit shape that gives something" + bad);
  }
  // per chunk, from the references' own counts (tools/port/planet_life.py): an airless world's stones and boulders, a dust
  // world's rocks and fossils, a volcanic world's spires, a giant's crystals
  struct Want { const char* body; const char* block; double lo, hi; };
  const Want W[] = {
    {"moon", "moon_stones", 6, 14}, {"moon", "moon_rock", 2.5, 7}, {"moon", "moon_boulder", 0.3, 1.2}, {"moon", "moon_stalagmite", 0.5, 8},
    {"rust", "rust_stones", 5, 12}, {"rust", "rust_rock", 1.2, 4}, {"rust", "fossil_ribs", 0.05, 0.6},
    {"brimstone", "basalt_spire", 2, 6}, {"brimstone", "ash_rock", 1.5, 4.5}, {"brimstone", "ash_vent", 0.15, 1},
    {"thane", "skyrock_stones", 0.5, 8},
  };
  std::map<std::string, Census> CS;
  for (const char* b : {"moon", "rust", "brimstone", "thane"}) CS[b] = census(b, 6);
  for (const Want& w : W) {
    const double v = CS[w.body].per.count(w.block) ? CS[w.body].per[w.block] : 0;
    check(v >= w.lo && v <= w.hi, std::string(w.body) + ": " + w.block + " " + fmt(v) + " a chunk (wanted " + fmt(w.lo) + " to " + fmt(w.hi) + ")");
  }
  for (auto& [b, c] : CS) {
    check(c.badStack.empty(), b + ": every stacked piece knows its place" + c.badStack);
    check(c.floating.empty(), b + ": nothing stands in the air" + c.floating);
  }
  // the starting system's own plants still grow where the decor doesn't stand
  check(CS["moon"].per["frost_bloom"] > 0.3 && CS["rust"].per["rust_reed"] > 0.3 && CS["brimstone"].per["ember_cap"] > 0.3 && CS["thane"].per["cloud_grass"] > 0.5,
        "the starting system's plants still grow (frost blooms " + fmt(CS["moon"].per["frost_bloom"]) + ", rust reeds " + fmt(CS["rust"].per["rust_reed"]) + ", ember caps " +
        fmt(CS["brimstone"].per["ember_cap"]) + ", cloud grass " + fmt(CS["thane"].per["cloud_grass"]) + " a chunk)");

  if (getenv("DQ_PLANET_STAGE") && std::atoi(getenv("DQ_PLANET_STAGE")) < 3) { printf("\n%d passed, %d failed\n", passes, fails); return fails ? 1 : 0; }

  printf("[plants: each world's, from the plant kit]\n");
  {
    std::string bad; int n = 0;
    for (const BlockDef& D : R.blocks) {
      if (!D.has("planetFlora")) continue;
      n++;
      if (!D.has("organic") || !floraShapeKnown(D.str("organicShape")) && !organicShapeKnown(D.str("organicShape"))) bad += " " + D.key + "(not a plant-kit shape)";
      if (D.str("drop").empty() || !R.item(D.str("drop"))) bad += " " + D.key + "(drops nothing)";
    }
    check(n >= 20 && bad.empty(), "every new plant (" + std::to_string(n) + ") is a plant-kit shape that gives something" + bad);
    bad.clear();
    for (const char* k : {"lush_grass", "lush_frond", "lush_bloom", "star_bulb_plant", "frost_grass", "ice_shrub", "toxic_grass", "fungal_tree", "spore_tendril", "spore_sponge",
                          "glow_grass", "glow_curve", "glow_root_plant", "chime_bloom", "hydro_pod"})
      if (!R.blockId(k)) bad += std::string(" ") + k;
    check(bad.empty(), "the kinds of world's plant sets are there: lush, frozen, toxic, radioactive, exotic" + bad);
  }
  {
    const Want P[] = {
      {"rust", "rust_grass", 6, 40}, {"rust", "dust_scrub", 2, 7}, {"rust", "rust_spines", 0.5, 2.5}, {"rust", "dust_bloom", 0.5, 12},
      {"brimstone", "ash_grass", 3, 20}, {"brimstone", "cinder_bush", 1, 4.5}, {"thane", "cloud_fern", 0.1, 3},
    };
    for (const Want& w : P) {
      const double v = CS[w.body].per.count(w.block) ? CS[w.body].per[w.block] : 0;
      check(v >= w.lo && v <= w.hi, std::string(w.body) + ": " + w.block + " " + fmt(v) + " a chunk (wanted " + fmt(w.lo) + " to " + fmt(w.hi) + ")");
    }
  }
  if (getenv("DQ_PLANET_STAGE") && std::atoi(getenv("DQ_PLANET_STAGE")) < 4) { printf("\n%d passed, %d failed\n", passes, fails); return fails ? 1 : 0; }

  printf("[creatures: from the creature kit, each its own]\n");
  {
    TileSet ts;
    check(loadBuiltinTiles(ts), "the built-in tiles load");
    applyResourcePack(ts, "");
    std::string bad; int n = 0;
    for (auto& [k, m] : R.mobs.items()) {
      if (!m.is_object() || !m.contains("lifeKit")) continue;
      n++;
      const RigModel* M = rigModel(m.value("model", std::string()));
      if (!M || M->key != k) { bad += " " + k + "(not its own model)"; continue; }
      // (a fragment guardian is sculpted on a body of its own, its species its own key: tools/test/guardian_models_test.cpp)
      if (M->lowPolyAs.empty() && !(m.contains("trailGuardian") && lowPolySpeciesOf(*M) == k)) { bad += " " + k + "(no plan shaper)"; continue; }
      std::vector<CreaturePics> pics; std::vector<u8> hidden;
      LowPolyCreature C;
      if (lowPolySpeciesOf(*M).empty() || !creaturePartPicsFrom(ts, M->key, pics, hidden) || !buildLowPolyCreature(*M, pics, hidden, C)) { bad += " " + k + "(no low-poly)"; continue; }
      size_t shaped = 0; for (u8 s : C.shaped) shaped += s;
      if (shaped < M->parts.size() || C.triangles() > lowPolyCreatureBudget(*M) * 16 / 10) bad += " " + k + "(" + std::to_string(shaped) + "/" + std::to_string(M->parts.size()) + " parts, " + std::to_string(C.triangles()) + " tris)";
      if (m.contains("tint")) bad += " " + k + "(a colour wash)";
      for (const json& d : m.value("drops", json::array())) if (!d.is_array() || d.empty() || !R.item(d[0].get<std::string>())) bad += " " + k + "(drops " + (d.is_array() && !d.empty() ? d[0].get<std::string>() : "?") + ")";
    }
    check(n >= 25 && bad.empty(), "every kit creature (" + std::to_string(n) + ") has its own model and pictures, low-poly from its plan's shaper, every part shaped" + bad);
    // nothing on the four worlds, nor on the far kinds, is a home creature (its own model, made for the other worlds)
    auto own = [&](const std::string& t) {
      if (!R.mobs.contains(t)) return false;
      const json& m = R.mobs[t];
      return !m.contains("tint") && (m.contains("lifeKit") || m.value("startingSystem", false)) && m.value("model", std::string()) == t;
    };
    bad.clear();
    for (const BodyCard& c : bodyCards()) for (const json& l : c.life) if (!own(l.value("type", std::string()))) bad += " " + c.key + ":" + l.value("type", std::string());
    check(bad.empty(), "every creature on the four worlds is its own (no home creature, no colour wash)" + bad);
    bad.clear();
    auto A = readJson(dataDir() / "space" / "archetypes.json");
    if (A) for (auto& [k, a] : (*A)["archetypes"].items()) for (const json& l : a.value("life", json::array())) if (!own(l.value("type", std::string()))) bad += " " + k + ":" + l.value("type", std::string());
    check(A && bad.empty(), "every far kind of world's creature is a kit creature" + bad);
    // the waystation's bounties are on creatures that live where it sends you
    bad.clear();
    auto J = readJson(dataDir() / "space" / "jobs.json");
    if (J) for (const json& b : (*J).value("bounty", json::array())) {
      const BodyCard* c = bodyCard(b.value("world", std::string()));
      bool lives = false; if (c) for (const json& l : c->life) lives |= l.value("type", std::string()) == b.value("type", std::string());
      if (!lives) bad += " " + b.value("type", std::string()) + "@" + b.value("world", std::string());
    }
    check(J && bad.empty(), "every bounty's creature lives on its world" + bad);
    // the hostile plants: rooted, a tell and an answer (sim/planet_flora.cpp)
    bad.clear(); n = 0;
    for (auto& [k, m] : R.mobs.items()) if (m.is_object() && m.contains("plantKind")) { n++; if (m.value("speed", 1.0) != 0 || !m.value("noPush", false)) bad += " " + k; }
    check(n >= 3 && bad.empty(), "the hostile plants (" + std::to_string(n) + ") are rooted" + bad);
  }

  printf("[materials, items and tools]\n");
  {
    // a mining tool tier per world along the path: the Moon's and Rust's metals cut what the giant and Brimstone hold, theirs
    // what lies deep in the far stars' worlds
    auto tierOf = [&](const char* item) { const ToolMaterial* m = toolMaterialOfItem(item); return m && m->stats ? m->sTier : -1; };
    const int moon = tierOf("moonsilver_ingot"), fer = tierOf("ferrospar_ingot"), sun = tierOf("sunbrass_ingot"), cg = tierOf("cloudgold_ingot"), fo = tierOf("fire_opal"), neb = tierOf("nebulite_shard");
    check(moon >= 3 && fer >= 3 && sun >= 3 && cg >= 4 && fo >= 4 && neb >= 5, "each world's metal makes tools a tier on (moonsilver " + std::to_string(moon) + ", ferrospar " + std::to_string(fer) +
          ", sunbrass " + std::to_string(sun) + ", cloudgold " + std::to_string(cg) + ", fire opal " + std::to_string(fo) + ", nebulite " + std::to_string(neb) + ")");
    std::string bad;
    for (const char* k : {"cloudgold_ore", "ignium_ore", "fire_opal_ore", "heliotite_ore", "cinderite_ore"}) if (R.blockId(k) && (int)R.block(R.blockId(k)).tier > std::max(moon, fer)) bad += std::string(" ") + k;
    for (const char* k : {"nebulite_ore", "mithril_ore"}) if (R.blockId(k) && (int)R.block(R.blockId(k)).tier > std::max(cg, fo)) bad += std::string(" ") + k;
    check(bad.empty(), "the next worlds' ores can be cut with the last world's metal" + bad);
    // every new item: its low-poly shape, and a use
    TileSet ts; loadBuiltinTiles(ts); applyResourcePack(ts, "");
    std::set<std::string> ingredients;
    for (const Recipe& r : R.recipes) {
      for (const std::string& i : r.items) ingredients.insert(i);
      for (auto& [c, i] : r.key) ingredients.insert(i);
    }
    for (const ToolMaterial& m : toolMaterials()) for (const std::string& i : m.items) ingredients.insert(i);   // (a tool's head)
    bad.clear(); int n = 0;
    for (const ItemDef& d : R.items) {
      if (!d.has("planetLife")) continue;
      n++;
      VoxelModel vm;
      if (!spaceItemKey(d.key) || !buildSpaceItem(d.key, ts, vm) || vm.data.verts.empty()) bad += " " + d.key + "(no shape)";
      const bool used = ingredients.count(d.key) || d.has("food") || d.has("ventTap") || d.has("surveyScanner") || d.has("terrainShaper") || d.has("fuel") || d.has("light");
      if (!used) bad += " " + d.key + "(no use)";
    }
    check(n >= 13 && bad.empty(), "every new item (" + std::to_string(n) + ") has its low-poly shape and a use" + bad);
    bad.clear();
    for (const char* k : {"mithril_ingot", "cinderite_shard", "sulphur", "nebulite_shard", "gust_puff"}) {
      VoxelModel vm;
      if (!R.item(k)) continue;
      if (!spaceItemKey(k) || !buildSpaceItem(k, ts, vm) || vm.data.verts.empty()) bad += std::string(" ") + k;
    }
    check(bad.empty(), "the planet materials once drawn flat have their shapes" + bad);
  }

  printf("[the kits as part trees]\n");
  {
    std::string bad; int n = 0;
    for (const std::string& fam : {std::string("plant"), std::string("rock"), std::string("creature")})
      for (const std::string& k : partTreeKeys(fam)) { n++; const PartTree* t = partTree(k); const std::string why = t ? partTreeProblem(*t) : "missing"; if (!why.empty()) bad += " " + k + "(" + why + ")"; }
    check(n >= 60 && bad.empty(), "the plant, rock and creature kits are part trees (" + std::to_string(n) + "), every one sound" + bad);
    bad.clear(); n = 0;
    for (const BlockDef& D : R.blocks) {
      const std::string key = D.has("plantTree") ? D.str("plantTree") : D.has("rockTree") ? D.str("rockTree") : std::string();
      if (key.empty()) { if (D.has("planetDecor") || (D.has("planetFlora") && floraShapeKnown(D.str("organicShape")))) bad += " " + D.key + "(no tree)"; continue; }
      n++;
      const PartTree* t = partTree(key);
      if (!t) { bad += " " + D.key + "(" + key + " missing)"; continue; }
      const PartPick a = pickParts(*t, 1234), a2 = pickParts(*t, 1234), b = pickParts(*t, 98765);
      if (a.signature() != a2.signature() || a.values != a2.values) bad += " " + D.key + "(not the same twice)";
      bool differs = a.signature() != b.signature();
      for (auto& [k, v] : a.values) { auto it = b.values.find(k); if (it != b.values.end() && it->second != v) differs = true; }
      bool ranged = false; for (auto& [k, r] : t->ranges) ranged |= r.hi > r.lo;
      if (ranged && !differs) bad += " " + D.key + "(every place the same)";
    }
    check(n >= 45 && bad.empty(), "every plant and decor block names its tree (" + std::to_string(n) + "); a place's pick is the same each time, places differ" + bad);
    bad.clear(); n = 0;
    for (auto& [k, m] : R.mobs.items()) if (m.is_object() && m.contains("lifeKit")) { n++; if (!partTree("creature/" + k)) bad += " " + k; }
    check(n >= 25 && bad.empty(), "every kit creature (" + std::to_string(n) + ") is a fixed tree of the creature kit" + bad);
  }

  printf("\n%d passed, %d failed\n", passes, fails);
  return fails ? 1 : 0;
}
