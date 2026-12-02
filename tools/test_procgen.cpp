// tools/test_procgen.cpp — the generation core (docs/superpowers/specs/2026-12-01-procgen-design.md, steps 1-5): the seed
// tree, part trees and their picker, the planet record, palettes, terrain layers and placement. For each: the same seed
// gives the same thing, different seeds differ, and nothing about a place is kept that its address can't remake.
// Run: build/test_procgen [section...]   (sections: seeds parts record palettes terrain placement; none: all)
#include "common/seeds.h"
#include "common/part_tree.h"
#include "common/fs.h"
#include "core/init.h"
#include "core/registry.h"
#include "gen/generator.h"
#include "gen/space_bodies.h"
#include "gen/planet_record.h"
#include "gen/terrain_layers.h"
#include "gen/scatter.h"
#include "sim/level.h"
#include <algorithm>
#include "world/chunk.h"
#include "world/dims.h"
#include <cmath>
#include <memory>
#include <cstdio>
#include <fstream>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

using namespace dq;
static int passes = 0, fails = 0;
static void check(bool ok, const std::string& what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str()); (ok ? passes : fails)++; }

// ---------------------------------------------------------------- seeds
static void testSeeds() {
  printf("[seeds: one tree, one salt per purpose, streams for things made once, hashes for things scattered]\n");
  const u64 g = seeds::root(424242);
  check(g == seeds::root(424242) && g != seeds::root(424243), "the world's seed is the root: the same seed the same root, another another");
  const u64 star = seeds::child(g, 3, Purpose::System), planet = seeds::child(star, 1, Purpose::Body);
  check(planet == seeds::child(seeds::child(g, 3, Purpose::System), 1, Purpose::Body), "a child's seed is a pure function of its parent, index and purpose");
  std::set<u64> kids;
  for (Purpose p : {Purpose::Land, Purpose::Life, Purpose::Flora, Purpose::Sky, Purpose::Name, Purpose::Places, Purpose::Palette, Purpose::Resources})
    for (u64 i = 0; i < 16; i++) kids.insert(seeds::child(planet, i, p));
  check(kids.size() == 8 * 16, "every purpose and index gives its own seed (no two systems share a stream)");
  check(seeds::child(planet, "head=snout/crest", Purpose::Parts) == seeds::child(planet, seeds::hashStr("head=snout/crest"), Purpose::Parts), "a labelled child is the label's hash as its index");
  SeedStream a(planet), b(planet), c(planet + 1);
  bool same = true, differ = false;
  for (int i = 0; i < 64; i++) { const u64 x = a.next(), y = b.next(), z = c.next(); same &= x == y; differ |= x != z; }
  check(same && differ, "a stream: the same seed the same numbers, another seed others");
  SeedStream s(99); double lo = 1, hi = 0; int iLo = 99, iHi = -99; std::vector<int> hits(3);
  for (int i = 0; i < 20000; i++) { const double f = s.f(); lo = std::min(lo, f); hi = std::max(hi, f); const int k = s.rangeInt(-2, 2); iLo = std::min(iLo, k); iHi = std::max(iHi, k); hits[s.weighted(std::vector<double>{1, 0, 3})]++; }
  check(lo >= 0 && hi < 1 && lo < 0.01 && hi > 0.99, "f() covers [0, 1)");
  check(iLo == -2 && iHi == 2, "rangeInt covers its ends");
  check(hits[1] == 0 && std::abs(hits[2] / 20000.0 - 0.75) < 0.02, "weighted: by weight, never a zero one");
  // stateless: the same spot gives the same whatever was asked before, and neighbours differ
  const u64 h1 = seeds::at(planet, 10, 0, -4, 7);
  for (int i = 0; i < 100; i++) (void)seeds::at(planet, i, i, i, 7);
  check(h1 == seeds::at(planet, 10, 0, -4, 7) && h1 != seeds::at(planet, 11, 0, -4, 7) && h1 != seeds::at(planet, 10, 0, -4, 8), "a position hash is order-free, and every spot and salt its own");
  // no stripes: the share over a row, a column and a diagonal is even
  auto share = [&](int dx, int dz) { int n = 0; for (int i = 0; i < 4000; i++) n += seeds::atF(planet, i * dx, 0, i * dz, 1) < 0.5; return n / 4000.0; };
  check(std::abs(share(1, 0) - 0.5) < 0.03 && std::abs(share(0, 1) - 0.5) < 0.03 && std::abs(share(1, 1) - 0.5) < 0.03, "position hashes are even along rows, columns and diagonals");
}

// ---------------------------------------------------------------- part trees
static PartTree treeOf(const std::string& key, const std::string& text) {
  PartTree t; std::string why;
  if (!partTreeFromJson(key, json::parse(text), t, &why)) printf("     (%s: %s)\n", key.c_str(), why.c_str());
  return t;
}
static const char* STRIDER = R"({
  "kit": "strider", "rig": "quad", "version": 1,
  "ranges": {"scale": [0.8, 1.25], "legs": {"min": 2, "max": 6, "int": true}},
  "sliders": {"head": [0.8, 1.25]},
  "slots": [
    {"slot": "head", "variants": [
      {"id": "snout", "mesh": "head_snout", "when": {"diet": ["grazer", "hunter"]},
       "slots": [{"slot": "crest", "variants": [{"id": "none"}, {"id": "two_horns", "mesh": "horn_pair"}, {"id": "fan", "mesh": "crest_fan", "ranges": {"spread": [0.5, 1.0]}}]}]},
      {"id": "boar", "mesh": "head_boar", "when": {"diet": ["grazer"]}},
      {"id": "hammer", "mesh": "head_hammer", "rare": true, "when": {"diet": ["hunter"]}}]},
    {"slot": "tail", "variants": [{"id": "stub"}, {"id": "long"}, {"id": "club", "weight": 0.5}]},
    {"slot": "back", "count": [0, 3], "variants": [{"id": "none", "weight": 3}, {"id": "plates", "mesh": "back_plates"}, {"id": "spines", "mesh": "back_spines"}]}
  ]})";

static void testParts() {
  printf("[part trees: slots, variants, child slots; one seeded pick per slot, by its own path]\n");
  // a family file in data/parts loads (written before the library's first read, taken away after)
  const fs::path famFile = dataDir() / "parts" / "zz_test_family.json";
  {
    std::error_code ec; fs::create_directories(famFile.parent_path(), ec);
    std::ofstream(famFile) << R"({"trees": {"fern": {"kit": "fern", "slots": [{"slot": "frond", "count": [3, 6], "variants": [{"id": "curl"}, {"id": "flat"}]}]},
                                            "rock": {"slots": [{"slot": "body", "variants": [{"id": "lump"}, {"id": "slab", "rare": true}]}]}}})";
  }
  const PartTree T = treeOf("test/strider", STRIDER);
  check(T.slots.size() == 3 && T.kit == "strider" && T.rig == "quad" && T.extra.contains("sliders"), "a tree reads: its slots, its kit and rig, the family's own fields kept");
  check(partTreeProblem(T).empty(), "the strider holds together: " + partTreeProblem(T));
  // determinism and variety
  const PartPick a = pickParts(T, 1234), b = pickParts(T, 1234);
  check(a.ids() == b.ids() && a.values == b.values, "the same seed picks the same parts and numbers");
  std::set<std::string> sigs;
  for (u64 s = 0; s < 200; s++) sigs.insert(pickParts(T, seeds::child(77, s, Purpose::Species)).signature());
  check(sigs.size() > 60, "different seeds pick different things (" + std::to_string(sigs.size()) + " of 200 differ)");
  // every slot is picked; a child slot only under its parent
  bool childOk = true, slotsOk = true;
  for (u64 s = 0; s < 200; s++) {
    const PartPick p = pickParts(T, s);
    const PartChoice* h = p.find("head"); const PartChoice* t = p.find("tail");
    slotsOk &= h && t;
    if (h) childOk &= (h->id == "snout") == (p.find("head=snout/crest") != nullptr);
  }
  check(slotsOk, "every top slot gets a part");
  check(childOk, "a child slot is picked only when its parent variant is (head=snout/crest)");
  // changing one slot never reshuffles the others
  json j = json::parse(STRIDER);
  j["slots"][1]["variants"].push_back({{"id", "fan_tail"}});
  j["slots"][2]["variants"][1]["slots"] = json::array({{{"slot", "studs"}, {"variants", json::array({{{"id", "a"}}, {{"id", "b"}}})}}});
  PartTree T2; partTreeFromJson("test/strider2", j, T2);
  bool headSame = true; int tailMoved = 0;
  for (u64 s = 0; s < 300; s++) {
    const PartPick p = pickParts(T, s), q = pickParts(T2, s);
    headSame &= p.find("head")->id == q.find("head")->id && (p.find("head=snout/crest") ? p.find("head=snout/crest")->id : "") == (q.find("head=snout/crest") ? q.find("head=snout/crest")->id : "");
    headSame &= p.find("back#0") == nullptr ? q.find("back#0") == nullptr : q.find("back#0") && p.find("back#0")->id == q.find("back#0")->id;
    tailMoved += p.find("tail")->id != q.find("tail")->id;
  }
  check(headSame, "adding a tail variant and a child slot to the back leaves every head, crest and back pick as it was");
  check(tailMoved > 0, "the changed slot itself picks anew (" + std::to_string(tailMoved) + " of 300)");
  // rare: 1 in 10
  {
    const PartTree R = treeOf("test/rare", R"({"slots": [{"slot": "s", "variants": [{"id": "plain"}, {"id": "odd", "rare": true}]}]})");
    int odd = 0; for (u64 s = 0; s < 20000; s++) odd += pickParts(R, s).find("s")->id == "odd";
    const double share = odd / 20000.0;
    check(std::abs(share - 0.1 / 1.1) < 0.01, "a rare variant weighs 0.1 against a plain one's 1 (" + std::to_string(share) + ")");
    const PartTree R2 = treeOf("test/rare2", R"({"slots": [{"slot": "s", "variants": [{"id": "plain"}, {"id": "odd", "rare": true, "weight": 1}]}]})");
    odd = 0; for (u64 s = 0; s < 20000; s++) odd += pickParts(R2, s).find("s")->id == "odd";
    check(std::abs(odd / 20000.0 - 0.5) < 0.02, "a rare variant with its own weight keeps it (the data says otherwise)");
  }
  // weights
  {
    int club = 0, n = 6000; for (u64 s = 0; s < (u64)n; s++) club += pickParts(T, s).find("tail")->id == "club";
    check(std::abs(club / (double)n - 0.5 / 2.5) < 0.02, "weights: the club tail at 0.5 against two at 1");
  }
  // the context's tags filter
  {
    PickContext grazer; grazer.tags["diet"] = "grazer";
    PickContext hunter; hunter.tags["diet"] = "hunter";
    bool gOk = true, hOk = true; std::set<std::string> gHeads, hHeads, anyHeads;
    for (u64 s = 0; s < 2000; s++) {
      const std::string g = pickParts(T, s, grazer).find("head")->id, h = pickParts(T, s, hunter).find("head")->id;
      gHeads.insert(g); hHeads.insert(h); anyHeads.insert(pickParts(T, s).find("head")->id);
      gOk &= g != "hammer"; hOk &= h != "boar";
    }
    check(gOk && hOk, "a grazer never gets the hunter's head, a hunter never the boar's");
    check(gHeads == std::set<std::string>{"snout", "boar"} && hHeads == std::set<std::string>{"snout", "hammer"} && anyHeads.size() == 3, "with no diet said, every head can come");
  }
  // fixed picks: a save's stored ids (or a bought part) rebuild the same thing
  {
    const PartPick p = pickParts(T, 4242);
    PickContext ctx; ctx.fixed = p.ids();
    bool same = true; for (u64 s = 0; s < 50; s++) same &= pickParts(T, s, ctx).signature() == p.signature();
    check(same, "the ids a save keeps rebuild the same parts whatever the seed");
    PickContext one; one.fixed = {{"head", "hammer"}};
    bool fixedOk = true; for (u64 s = 0; s < 50; s++) fixedOk &= pickParts(T, s, one).find("head")->id == "hammer";
    check(fixedOk, "a part fixed by hand (a bought one) is always that part");
    PickContext bad; bad.fixed = {{"head", "no_such_head"}};
    check(pickParts(T, 4242, bad).find("head")->id == pickParts(T, 4242).find("head")->id, "a stored id the tree no longer has falls back to the seed's pick");
  }
  // counted slots
  {
    std::set<int> counts; bool each = true;
    for (u64 s = 0; s < 500; s++) {
      const PartPick p = pickParts(T, s); int n = 0;
      for (const PartChoice& c : p.parts) if (c.slot == "back") n++;
      counts.insert(n);
      for (int i = 0; i < n; i++) each &= p.find("back#" + std::to_string(i)) != nullptr;
    }
    check(counts == std::set<int>{0, 1, 2, 3}, "a counted slot gives 0 to 3 back pieces");
    check(each, "each copy has its own path (back#0, back#1 ...)");
  }
  // ranges
  {
    bool inside = true, ints = true; float lo = 9, hi = 0; std::set<int> legs;
    for (u64 s = 0; s < 3000; s++) {
      const PartPick p = pickParts(T, s);
      const float sc = p.values.at("scale"); lo = std::min(lo, sc); hi = std::max(hi, sc);
      inside &= sc >= 0.8f && sc <= 1.25f;
      const float l = p.values.at("legs"); ints &= l == std::floor(l); legs.insert((int)l);
      if (const PartChoice* c = p.find("head=snout/crest"); c && c->id == "fan") inside &= c->values.count("spread") && c->values.at("spread") >= 0.5f && c->values.at("spread") <= 1.f;
    }
    check(inside && lo < 0.82f && hi > 1.23f, "the tree's ranges and a part's own stay inside their bounds and reach both ends");
    check(ints && legs == std::set<int>{2, 3, 4, 5, 6}, "an integer range gives whole numbers, both ends included");
    PartRange up{0, 1, false, 3}, down{0, 1, false, -3}, even{0, 1, false, 0};
    double su = 0, sd = 0, se = 0; for (u64 s = 0; s < 5000; s++) { su += pickRange(up, s); sd += pickRange(down, s); se += pickRange(even, s); }
    check(su / 5000 < 0.3 && sd / 5000 > 0.7 && std::abs(se / 5000 - 0.5) < 0.03, "curves: the top rare (mean low), the bottom rare (mean high), even in the middle");
  }
  // refs: a tree nested in a part
  {
    addPartTree(treeOf("test/leaf", R"({"ranges": {"size": [1, 2]}, "slots": [{"slot": "leaf", "variants": [{"id": "frond"}, {"id": "needle"}, {"id": "broad"}]}]})"));
    const PartTree P = treeOf("test/plant", R"({"slots": [{"slot": "trunk", "variants": [{"id": "oak", "ref": "test/leaf"}, {"id": "bare"}]}]})");
    check(partTreeProblem(P).empty(), "a tree naming another tree holds together");
    bool nested = true, sized = true; std::set<std::string> leaves;
    for (u64 s = 0; s < 200; s++) {
      const PartPick p = pickParts(P, s);
      const PartChoice* t = p.find("trunk"); const PartChoice* l = p.find("trunk=oak/ref/leaf");
      nested &= (t->id == "oak") == (l != nullptr);
      if (l) { leaves.insert(l->id); sized &= p.values.count("trunk=oak/ref:size") && p.values.at("trunk=oak/ref:size") >= 1; }
    }
    check(nested && leaves.size() == 3, "a ref picks the nested tree whole under its part (trunk=oak/ref/leaf), every leaf in turn");
    check(sized, "and the nested tree's own numbers come with it");
    check(std::abs(partCombinations(P) - 4) < 1e-9, "refs multiply: oak x 3 leaves + bare = 4");
    const PartTree bad = treeOf("test/badref", R"({"slots": [{"slot": "trunk", "variants": [{"id": "oak", "ref": "no/such_tree"}]}]})");
    check(!partTreeProblem(bad).empty(), "a ref to a tree that doesn't exist is a problem");
  }
  // combinations
  {
    const PartTree C = treeOf("test/combo", R"({"slots": [
      {"slot": "a", "variants": [{"id": "x", "slots": [{"slot": "b", "variants": [{"id": "1"}, {"id": "2"}]}]}, {"id": "y"}]},
      {"slot": "c", "variants": [{"id": "p"}, {"id": "q"}, {"id": "r"}]}]})");
    check(std::abs(partCombinations(C) - 9) < 1e-9, "combinations: (x with 2 children + y) x 3 = 9");
    PickContext g; g.tags["diet"] = "grazer";
    check(partCombinations(T, g) < partCombinations(T), "a context's filter leaves fewer combinations");
  }
  // bad trees say why
  {
    PartTree t; std::string why;
    const bool refused = !partTreeFromJson("test/bad", json::parse(R"({"slots": [{"slot": "s", "variants": [{"id": "a"}, {"id": "a"}]}]})"), t, &why);
    check(refused && !why.empty(), "two variants of one id in a slot: refused, and why (" + why + ")");
    check(!partTreeFromJson("test/bad2", json::parse(R"({"slots": [{"slot": "s", "variants": [{"id": "a", "weight": -1}]}]})"), t, &why), "a negative weight: refused");
    check(!partTreeFromJson("test/bad3", json::parse(R"({"slots": [{"slot": "s", "count": [3, 1], "variants": [{"id": "a"}]}]})"), t, &why), "a count range upside down: refused");
  }
  // the data: every tree in data/parts loads, holds together and picks
  {
    const PartTree* fern = partTree("zz_test_family/fern");
    check(fern && partTree("zz_test_family/rock") && fern->kit == "fern" && pickParts(*fern, 3).parts.size() >= 3, "a family file's trees load by \"<family>/<name>\"");
    std::error_code ec; fs::remove(famFile, ec);
    bool all = true; std::string bad;
    for (const std::string& k : partTreeKeys()) {
      const PartTree* t = partTree(k);
      const std::string p = t ? partTreeProblem(*t) : std::string("missing");
      if (!p.empty()) { all = false; bad += " " + k + ": " + p; }
      else for (u64 s = 0; s < 20; s++) (void)pickParts(*t, s);
    }
    check(all, "every tree in data/parts holds together (" + std::to_string(partTreeKeys().size()) + " trees)" + bad);
  }
  // a ship module's variants (data/space/ship_modules.json) carried as a tree: the same module takes the same variant
  // wherever it's used in one world (a pair of wings match), and worlds differ
  {
    auto sm = readJson(dataDir() / "space" / "ship_modules.json");
    int trees = 0; bool matched = true; std::set<std::string> perWorld;
    if (sm) for (auto& [key, m] : (*sm)["modules"].items()) {
      if (!m.contains("variants") || m["variants"].size() < 2) continue;
      json t = {{"slots", json::array({{{"slot", "cut"}, {"variants", json::array()}}})}};
      for (size_t i = 0; i < m["variants"].size(); i++) t["slots"][0]["variants"].push_back({{"id", "v" + std::to_string(i)}, {"params", m["variants"][i]}});
      PartTree pt; if (!partTreeFromJson("ship/" + key, t, pt)) continue;
      trees++;
      for (i32 world : {11, 22, 33, 44, 55, 66}) {
        const u64 s = seeds::child(seeds::root(world), key, Purpose::ShipParts);
        const PartPick port = pickParts(pt, s), starboard = pickParts(pt, s);
        matched &= port.find("cut")->id == starboard.find("cut")->id;
        perWorld.insert(key + port.find("cut")->id);
      }
    }
    check(trees > 0 && matched, "ship modules' variants as trees (" + std::to_string(trees) + "): one module, one world, one cut");
    check((int)perWorld.size() > trees, "and the worlds don't all take the same cuts");
  }
}

// ---------------------------------------------------------------- the land
// a chunk's whole content as one number (by block keys, not ids: ids are the run's own)
static u64 chunkHash(const Chunk& c) {
  const Registry& R = reg();
  u64 h = 0xCBF29CE484222325ull;
  auto eat = [&](const void* p, size_t n) { const u8* b = (const u8*)p; for (size_t i = 0; i < n; i++) { h ^= b[i]; h *= 0x100000001B3ull; } };
  for (int y = 0; y < 256; y++) for (int z = 0; z < 16; z++) for (int x = 0; x < 16; x++) {
    const BlockId b = c.get(x, y, z);
    if (b == AIR) { eat("_", 1); continue; }
    const std::string& k = R.block(b).key; eat(k.data(), k.size());
    const u8 m = c.getMeta(x, y, z); eat(&m, 1);
  }
  for (auto& [i, e] : c.blockEntities) { eat(&i, sizeof i); const std::string s = e.dump(); eat(s.data(), s.size()); }
  return h;
}
static u64 sampleHash(const DimGenerator& g, int x0, int z0) {
  const Registry& R = reg();
  u64 h = 0xCBF29CE484222325ull;
  auto eat = [&](const std::string& s) { for (char ch : s) { h ^= (u8)ch; h *= 0x100000001B3ull; } };
  for (int z = z0; z < z0 + 64; z += 3) for (int x = x0; x < x0 + 64; x += 3) {
    ColumnSample s; g.sample(x, z, s);
    eat(std::to_string(s.height) + "," + std::to_string(s.water) + "," + std::to_string(s.floatBottom) + "," + R.block(s.top).key + "," + R.block(s.under).key + "," + R.block(s.fluid).key + "," + std::to_string(g.spawnHeight(x, z)) + ";");
  }
  return h;
}
static std::unique_ptr<WorldGen> planetGen(const std::string& body, i32 seed) {
  WorldGenOptions o; o.seed = seed; o.worldType = "planet"; o.extra = {{"body", body}};
  return std::make_unique<WorldGen>(o);
}
static const std::vector<std::pair<int, int>> PROBE_CHUNKS = {{0, 0}, {5, -3}, {-12, 7}, {40, 40}, {2, 130}, {-3, -131}};
// the four hand-made worlds' land, block for block (with their samples and spawn heights): recorded from the merged
// generator (the layers and planet life's decor and plants, smooth-world 1ac0a435); the layers must leave it as it is
static const std::map<std::string, u64> GOLDEN = {
    {"moon@424242", 0xe289ca68054c8a13ull},
    {"moon@-7", 0x7446c463ab355404ull},
    {"rust@424242", 0x8f68a2195975ed1full},
    {"rust@-7", 0x062872f08c6c0553ull},
    {"thane@424242", 0xed027cfe7efd8c13ull},   // (the first-hour pass: the landing island's cloudgold seam, tools/port/first_hour.py)
    {"thane@-7", 0x2fce9817c4990c5cull},
    {"brimstone@424242", 0xc944cf4aaaad3f19ull},
    {"brimstone@-7", 0x39af59d83ce061e4ull},
};
// ... and as it was before the layers and planet life (gen/planet_gen.cpp at smooth-world 6311ac85, its cards then):
// "test_procgen spotcheck <that bodies.json>" runs those cards through today's generator against these
static const std::map<std::string, u64> GOLDEN_BEFORE = {
    {"moon@424242", 0xe56d194476bf3413ull},
    {"moon@-7", 0x7d4a4a0f6fed84d1ull},
    {"rust@424242", 0xff0d404316f970d8ull},
    {"rust@-7", 0xa83d90aaee1b32f9ull},
    {"thane@424242", 0x349397e36f125d47ull},
    {"thane@-7", 0x2f67c012778ef73full},
    {"brimstone@424242", 0x113b6235a00269b8ull},
    {"brimstone@-7", 0x843980fc253a2ac6ull},
};
static void testLandGolden(bool print) {
  printf("[the starting system's worlds keep their land, block for block]\n");
  for (const char* body : {"moon", "rust", "thane", "brimstone"})
    for (i32 seed : {424242, -7}) {
      auto W = planetGen(body, seed);
      DimGenerator* g = W->forDim(DIM_OVERWORLD);
      u64 h = 0;
      for (auto [cx, cz] : PROBE_CHUNKS) { Chunk c(DIM_OVERWORLD, cx, cz); g->generate(c); h = h * 31 + chunkHash(c); }
      h = h * 31 + sampleHash(*g, -40, -40) + sampleHash(*g, 1000, 2030) * 7;
      const std::string key = std::string(body) + "@" + std::to_string(seed);
      if (print) printf("    {\"%s\", 0x%016llxull},\n", key.c_str(), (unsigned long long)h);
      else { auto it = GOLDEN.find(key); check(it != GOLDEN.end() && it->second == h, key + ": the same blocks, samples and spawn heights as before"); }
    }
}

// ---------------------------------------------------------------- the planet record
static int countFiles(const fs::path& dir) { int n = 0; std::error_code ec; for (auto it = fs::recursive_directory_iterator(dir, ec); it != fs::recursive_directory_iterator(); it.increment(ec)) n++; return n; }
static PlanetAddress addr(i32 seed, const std::string& sys, int body, const std::string& star, int ring) {
  PlanetAddress a; a.worldSeed = seed; a.system = sys; a.body = body; a.key = sys + "p" + std::to_string(body); a.starClass = star; a.ring = ring; a.coreLy = ring > 0 ? 45000 - 400.0 * ring : 30000;
  return a;
}
static bool blockKnown(const std::string& k) { return reg().blockId(k) != AIR || k == "air"; }
static void landBlocks(const json& land, std::set<std::string>& out) {
  for (const char* k : {"surface", "rock"}) for (auto& l : land.value(k, json::array())) if (l.is_array() && !l.empty()) out.insert(l[0].get<std::string>());
  for (auto& p : land.value("patches", json::array())) out.insert(p.value("block", std::string()));
  for (auto& o : land.value("ores", json::array())) out.insert(o.value("block", std::string()));
  if (land.contains("fluid")) out.insert(land["fluid"].value("block", std::string()));
  if (land.contains("grid")) for (auto& [band, row] : land["grid"]["rows"].items()) for (auto& g : row) for (auto& l : g) out.insert(l[0].get<std::string>());
}

static void testRecord(const std::string& ud) {
  printf("[the planet record: rolled from the address, kept in memory, never saved]\n");
  const json& K = planetKinds(); const json& TK = terrainKinds(); const json& P = paletteKinds();
  check(K.contains("biomes") && TK.contains("kinds") && P.size() >= 50, "the tables load (" + std::to_string(K["biomes"].size()) + " biome kinds, " + std::to_string(TK["kinds"].size()) + " terrain kinds, " + std::to_string(P.size()) + " palette kinds)");
  {
    int small = 0; size_t total = 0;
    for (auto& [k, v] : P.items()) { const size_t n = v["swatches"].size(); total += n; if (n < 8) small++; }
    check(TK["kinds"].size() == 10, "our ten terrain kinds");
    check(small <= 8 && total >= 500, "palettes: about sixty kinds of 8 to 64 swatches (" + std::to_string(total) + " swatches; " + std::to_string(small) + " kinds under 8)");
  }
  // the same address, the same record
  const PlanetAddress a = addr(424242, "s2", 1, "amber", 2);
  const PlanetRecord r1 = rollPlanet(a), r2 = rollPlanet(a);
  check(r1.toJson() == r2.toJson(), "the same address rolls the same record (" + r1.biome + "/" + r1.subType + " on " + r1.terrain + ")");
  // variety: across many addresses and seeds
  std::map<std::string, int> biomes, terrains, subs; std::set<std::string> leaves, rocks, seas; int rich = 0, n = 0;
  bool exoticAmber = false, lushNear = false, blocksOk = true, palOk = true, ironOk = true; std::string badBlocks;
  for (const char* star : {"amber", "red", "green", "blue", "violet"})
    for (i32 seed : {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12})
      for (int ring : {1, 2, 3, -1})
        for (int body = 0; body < 3; body++) {
          const PlanetRecord R = rollPlanet(addr(seed, "s" + std::to_string(ring < 0 ? 9 : ring), body, star, ring));
          n++; biomes[R.biome]++; terrains[R.terrain]++; subs[R.biome + "/" + R.subType]++; seas.insert(R.sea); rich += R.rich;
          if (R.palette.count("leaf")) leaves.insert(R.palette.at("leaf").name);
          if (R.palette.count("rock")) rocks.insert(R.palette.at("rock").name);
          if (R.biome == "exotic" && std::string(star) == "amber") exoticAmber = true;
          if (R.biome == "lush" && ring >= 1 && ring <= 2) lushNear = true;
          std::set<std::string> bl; landBlocks(R.land, bl);
          for (const std::string& b : bl) if (!blockKnown(b)) { blocksOk = false; badBlocks += " " + b; }
          palOk &= R.palette.size() == P.size();
          ironOk &= std::any_of(R.resources.begin(), R.resources.end(), [](const PlanetResource& p) { return p.block == "iron_ore"; });
        }
  auto keys = [](const std::map<std::string, int>& m) { std::string s; for (auto& [k, v] : m) s += " " + k + "=" + std::to_string(v); return s; };
  check(biomes.size() >= 10, "worlds of every kind turn up:" + keys(biomes));
  check(terrains.size() == 10, "every terrain kind turns up:" + keys(terrains));
  check(subs.size() >= 30, "and many sub-types (" + std::to_string(subs.size()) + ")");
  check(seas.size() >= 4 && rich > n / 12 && rich < n / 3, "seas of every class and a rich world now and then (" + std::to_string(rich) + " of " + std::to_string(n) + ")");
  check(leaves.size() >= 15 && rocks.size() >= 8, "palette picks vary world to world (" + std::to_string(leaves.size()) + " leaf colours, " + std::to_string(rocks.size()) + " rocks)");
  check(!exoticAmber, "no exotic world round an amber star (the weights by colour)");
  check(!lushNear, "no world with air you can breathe in the near rings (they turn up in the far ring: the progression)");
  check(blocksOk, "every block a record's land names is a block of the game" + badBlocks);
  check(palOk, "every record picks one swatch of every palette kind");
  check(ironOk, "every rolled world has iron (the build metal)");
  // seeds: a world's record differs from another seed's
  {
    std::set<std::string> sigs;
    for (i32 seed = 100; seed < 130; seed++) { const PlanetRecord R = rollPlanet(addr(seed, "s1", 0, "amber", 2)); sigs.insert(R.biome + R.terrain + R.palette.at("leaf").name + R.palette.at("rock").name); }
    check(sigs.size() >= 20, "one address under thirty world seeds: " + std::to_string(sigs.size()) + " different worlds");
  }
  // changing one table leaves the other rolls: a forced terrain keeps the world's biome, palette and sea's roll
  {
    PlanetAddress f = a; f.force = {{"terrain", "arches"}};
    const PlanetRecord F = rollPlanet(f);
    check(F.terrain == "arches" && F.biome == r1.biome && F.subType == r1.subType && F.palette.at("leaf").name == r1.palette.at("leaf").name && F.floraLevel == r1.floraLevel,
          "each roll has its own seed: forcing the terrain leaves the kind, sub-type, palettes and levels as they were");
  }
  // palettes honour the kind's rules
  {
    bool ok = true;
    for (i32 seed = 1; seed < 60; seed++) {
      PlanetAddress f = addr(seed, "s3", 0, "amber", 3); f.force = {{"biome", "lush"}};
      const PlanetRecord R = rollPlanet(f);
      const auto& sw = P["leaf"]["swatches"][(size_t)R.palette.at("leaf").index];
      const json tags = sw["tags"];
      bool any = false; for (const char* t : {"green", "yellow", "teal", "orange"}) any |= std::find(tags.begin(), tags.end(), json(t)) != tags.end();
      ok &= any && R.palette.at("leaf").from == "leaf";
      PlanetAddress e = f; e.force = {{"biome", "exotic"}};
      ok &= rollPlanet(e).palette.at("leaf").from == "leaf_alien";
    }
    check(ok, "a lush world's leaves are of its allowed families; an exotic world's come from the alien leaves");
  }
  // resources: the dominant tier rich, the others thin; the star's metal; the far ring's nebulite
  {
    bool domOk = true, starOk = true, nebOk = true, nebNear = false;
    const json& RS = K["resources"];
    for (i32 seed = 1; seed < 40; seed++) {
      const PlanetRecord R = rollPlanet(addr(seed, "s5", 0, "red", 3));
      for (const PlanetResource& p : R.resources) {
        if (p.block == "iron_ore") continue;
        const double base = RS["tiers"][std::to_string(p.tier)]["per"].get<double>();
        const double k = p.per / base;
        if (p.tier == R.dominantTier) domOk &= k > 2.5; else domOk &= k < 0.7;
      }
      starOk &= std::any_of(R.resources.begin(), R.resources.end(), [](const PlanetResource& p) { return p.block == "ruby_ore"; });
      nebOk &= std::any_of(R.resources.begin(), R.resources.end(), [](const PlanetResource& p) { return p.block == "nebulite_ore"; });
      const PlanetRecord N = rollPlanet(addr(seed, "s0", 0, "amber", 1));
      nebNear |= N.biome != "exotic" && std::any_of(N.resources.begin(), N.resources.end(), [](const PlanetResource& p) { return p.block == "nebulite_ore"; });
    }
    check(domOk, "one tier dominant: its ores four times as thick, the others a third");
    check(starOk, "a red star's worlds hold its metal (ruby)");
    check(nebOk && !nebNear, "the far ring's worlds carry nebulite; the near ring's don't");
  }
  // the difficulty field
  check(galaxyDifficulty(50000) == 0 && galaxyDifficulty(0) == 1 && galaxyDifficulty(45000) < galaxyDifficulty(20000) && galaxyDifficulty(20000) < galaxyDifficulty(5000),
        "difficulty rises toward the galaxy's core (rim 0, home " + std::to_string(galaxyDifficulty(45000)) + ", core 1)");
  // the named worlds: their override files, their hand-made land
  {
    bool all = true; std::string what;
    for (const char* k : {"home", "moon", "rust", "thane", "brimstone"}) {
      const PlanetRecord* R = planetRecord(k, 424242);
      const BodyCard* c = bodyCard(k);
      bool ok = R && R->source == std::string("worlds/") + k + ".json" && (!c || R->land == c->land) && (R->floraLevel == 0 || R->floraDensity > 0);
      if (R && c) ok &= R->resources.size() == c->land.value("ores", json::array()).size();
      if (R) { auto o = readJson(dataDir() / "space" / "worlds" / (std::string(k) + ".json")); const json pal = (*o).value("palette", json::object()); for (auto& [kind, name] : pal.items()) ok &= R->palette.count(kind) && R->palette.at(kind).name == name.get<std::string>(); }
      all &= ok; what += std::string(" ") + k + (R ? "=" + R->biome : "=none") + (ok ? "" : "(!)");
    }
    check(all, "the five named worlds are their override files: hand-made land, the starting system's resources, their own colours:" + what);
    const PlanetRecord* m1 = planetRecord("moon", 1); const PlanetRecord* m2 = planetRecord("moon", 2);
    check(m1 && m2 && m1->land == m2->land && m1->biome == m2->biome, "a named world is the same under every world seed");
  }
  // the far worlds' cards are their records'
  {
    bool ok = true; int nw = 0; std::string list;
    for (const StarSystem& st : starSystems()) for (const std::string& w : st.worlds) {
      const BodyCard* c = bodyCard(w); const PlanetRecord* R = planetRecord(w, 424242);
      nw++;
      ok &= c && R && c->land == R->land && c->archetype == R->card.value("archetype", std::string());
      if (R) list += " " + w + "=" + R->biome + "/" + R->terrain;
    }
    check(ok && nw >= 12, "every far world's card is made from its record:" + list);
  }
  // a save that set foot on a far world before the records keeps the land that world was made with (no seams with its
  // saved chunks); every other far world rolls from its record
  {
    const std::string w0 = starSystems()[0].worlds[0], w1 = starSystems()[0].worlds[1];
    setFarLandVersions({{w0, 1}});
    const BodyCard* old0 = bodyCard(w0); const BodyCard* new1 = bodyCard(w1);
    const bool oldKept = old0 && !old0->land.contains("layers") && old0->land.contains("base") && !old0->archetype.empty();
    const bool newRolled = new1 && new1->land == planetRecord(w1, 424242)->land;
    setFarLandVersions(json::object());
    const BodyCard* now0 = bodyCard(w0);
    check(oldKept && newRolled && now0 && now0->land == planetRecord(w0, 424242)->land && now0->realm == old0->realm,
          "a far world a save visited before the records keeps its archetype land (" + w0 + "), the rest roll from their records");
    // the level notes it once: a far world's realm folder already in the save and no note yet -> its old land
    const fs::path save = fs::path(ud) / "gate-save";
    std::error_code ec; fs::create_directories(save / ("realm" + std::to_string(REALM_FAR0 + 1)), ec);
    LevelInfo li; li.seed = 424242;
    json noted = farLandFor(li, save);
    check(noted.is_object() && noted.value("s0p1", 0) == 1 && noted.size() == 1, "an old save's visited far worlds are noted for their old land: " + noted.dump());
    li.data["farLand"] = json::object();
    check(farLandFor(li, save).empty(), "a save noted already (a new world's empty note) keeps its note: worlds it visits later roll from their records");
    fs::remove_all(save, ec);
    setFarLandVersions(json::object());
  }
  // nothing about a place is kept that its address can't remake
  {
    const int before = countFiles(ud);
    for (i32 seed = 0; seed < 200; seed++) (void)rollPlanet(addr(seed, "s4", seed % 4, "blue", 1 + seed % 3));
    for (const StarSystem& st : starSystems()) for (const std::string& w : st.worlds) (void)planetRecord(w, 424242);
    check(countFiles(ud) == before, "rolling 200 records writes nothing (the user folder holds " + std::to_string(before) + " files before and after)");
    const json j = planetRecord(starSystems()[0].worlds[0], 424242)->toJson();
    check(j == rollPlanet([&] { PlanetAddress x; planetAddressOf(starSystems()[0].worlds[0], 424242, x); return x; }()).toJson(), "the kept record is just the roll again: dropping it loses nothing");
  }
}

// ---------------------------------------------------------------- the rolled land
static PlanetRecord forcedWorld(i32 seed, const json& force, const std::string& star = "amber", int ring = 3) {
  PlanetAddress a = addr(seed, "s7", 0, star, ring); a.force = force;
  return rollPlanet(a);
}
static std::unique_ptr<WorldGen> genOf(const PlanetRecord& R, i32 seed) {
  WorldGenOptions o; o.seed = seed; o.worldType = "planet";
  json card = {{"land", R.land}, {"name", "test"}};
  o.extra = {{"card", card}, {"body", "test_" + R.terrain}};
  return std::make_unique<WorldGen>(o);
}
static int topSolid(const Chunk& c, int lx, int lz) {
  const Registry& R = reg();
  for (int y = 254; y > 0; y--) { const BlockId b = c.get(lx, y, lz); if (b != AIR && !R.tLiquid[b]) return y; }
  return -1;
}

static void testTerrain() {
  printf("[terrain layers: ten kinds as layer lists; 3D shapes, arches, floating blobs; ground by bands]\n");
  const json& TK = terrainKinds()["kinds"];
  std::set<u64> shapes; bool allOk = true, orderFree = true, agree = true; std::string feat;
  for (auto& [kind, def] : TK.items()) {
    const PlanetRecord R = forcedWorld(31, {{"biome", "lush"}, {"terrain", kind}, {"sea", "none"}});
    // its 3D layers: what they add and cut over a wide patch
    TerrainLayers L; L.build(R.land, 31);
    int floating = 0, added = 0, cut = 0; u64 hh = 1469598103934665603ull; int lo = 999, hi = -1;
    ColumnSpans sp;
    for (int z = -600; z < 600; z += 6) for (int x = -600; x < 600; x += 6) {
      const int g = (int)L.height(x, z); lo = std::min(lo, g); hi = std::max(hi, g);
      hh = (hh ^ (u64)g) * 1099511628211ull;
      if (L.spans(x, z, g, sp)) { added += (int)sp.add.size(); cut += (int)sp.cut.size(); for (auto& s : sp.add) floating += s.floating; }
    }
    shapes.insert(hh);
    const std::string types = def["layers"].dump();
    bool ok = lo >= 12 && hi <= 240 && hi - lo >= 20;
    if (types.find("\"blobs\"") != std::string::npos || types.find("\"arches\"") != std::string::npos) ok &= floating > 0;
    if (types.find("\"subtract\":true") != std::string::npos) ok &= cut > 0;
    if (types.find("\"shapes\"") != std::string::npos) ok &= added > 0;
    allOk &= ok;
    char b[200]; snprintf(b, sizeof b, " %s(%d..%d +%d ~%d -%d)%s", kind.c_str(), lo, hi, added, floating, cut, ok ? "" : "!");
    feat += b;
    // chunks: the same in any order, and their tops where the samples say
    auto W1 = genOf(R, 31), W2 = genOf(R, 31);
    std::vector<std::pair<int, int>> cs = {{0, 0}, {1, 0}, {0, 1}, {-3, 5}, {12, -9}};
    std::vector<u64> fwd, back;
    for (auto [cx, cz] : cs) { Chunk c(DIM_OVERWORLD, cx, cz); W1->forDim(DIM_OVERWORLD)->generate(c); fwd.push_back(chunkHash(c)); }
    for (auto it = cs.rbegin(); it != cs.rend(); ++it) { Chunk c(DIM_OVERWORLD, it->first, it->second); W2->forDim(DIM_OVERWORLD)->generate(c); back.insert(back.begin(), chunkHash(c)); }
    orderFree &= fwd == back;
    int same = 0, cols = 0;
    for (auto [cx, cz] : cs) {
      Chunk c(DIM_OVERWORLD, cx, cz); W1->forDim(DIM_OVERWORLD)->generate(c);
      for (int lz = 0; lz < 16; lz += 3) for (int lx = 0; lx < 16; lx += 3) {
        ColumnSample s; W1->forDim(DIM_OVERWORLD)->sample(cx * 16 + lx, cz * 16 + lz, s);
        cols++; same += std::abs(topSolid(c, lx, lz) - s.height) <= 1;
      }
    }
    agree &= same >= cols * 85 / 100;
    if (same < cols * 85 / 100) printf("     (%s: the samples' tops match %d of %d columns)\n", kind.c_str(), same, cols);
  }
  check(allOk, "every kind makes land in the band, with its own features (lo..hi, +added ~floating -cut):" + feat);
  check(shapes.size() == TK.size(), "the ten kinds make ten different lands");
  check(orderFree, "chunks come out the same in any order (generated forward and backward)");
  check(agree, "the far view's samples stand where the chunks' tops are");
  // a world's seed changes its land; its address keeps it
  {
    const PlanetRecord A = forcedWorld(5, {{"biome", "lush"}, {"terrain", "alpine"}}), B = forcedWorld(6, {{"biome", "lush"}, {"terrain", "alpine"}});
    TerrainLayers la, lb, la2; la.build(A.land, 5); lb.build(B.land, 6); la2.build(A.land, 5);
    int diff = 0, same = 0; for (int i = 0; i < 400; i++) { diff += la.height(i * 37, i * 11) != lb.height(i * 37, i * 11); same += la.height(i * 37, i * 11) == la2.height(i * 37, i * 11); }
    check(diff > 350 && same == 400, "the same kind under two seeds: two lands; the same seed twice: one");
  }
  // the ground by bands: grass at the landing ground, cold toward the poles; snow and ice on a frozen world; the sea
  {
    const Registry& G = reg();
    auto tops = [&](const PlanetRecord& R, int z0, std::map<std::string, int>& out, int& wet) {
      auto W = genOf(R, 9); wet = 0;
      for (int x = -800; x < 800; x += 20) for (int z = z0 - 200; z < z0 + 200; z += 20) {
        ColumnSample s; W->forDim(DIM_OVERWORLD)->sample(x, z, s);
        out[G.block(s.top).key]++; wet += s.water >= 0;
      }
    };
    const PlanetRecord lush = forcedWorld(9, {{"biome", "lush"}, {"terrain", "alpine"}, {"sea", "none"}});
    std::map<std::string, int> mid, pole, ice; int wet;
    tops(lush, 0, mid, wet); tops(lush, 3900, pole, wet);
    const int coldMid = mid["snow_block"] + mid["coarse_dirt"] + mid["packed_ice"], coldPole = pole["snow_block"] + pole["coarse_dirt"] + pole["packed_ice"];
    int sward = 0; for (auto& [k, n] : mid) if (k.rfind("far_turf_", 0) == 0) sward += n;   // (its own grass: gen/far_life.h)
    check(sward > 0 && coldPole > coldMid, "a lush world: its own sward round the landing ground, colder ground toward its pole (" + std::to_string(coldMid) + " cold columns at home, " + std::to_string(coldPole) + " near the pole)");
    const PlanetRecord frozen = forcedWorld(9, {{"biome", "frozen"}, {"terrain", "alpine"}, {"sea", "none"}});
    tops(frozen, 0, ice, wet);
    const int icy = ice["snow_block"] + ice["packed_ice"] + ice["blue_ice"];
    check(icy > 160 * 6 / 10, "a frozen world: snow and ice ground (" + std::to_string(icy) + " of 1600 columns)");
    std::map<std::string, int> sea;
    const PlanetRecord ocean = forcedWorld(9, {{"biome", "ocean"}, {"terrain", "floating_isles"}, {"sea", "ocean"}});
    tops(ocean, 0, sea, wet);
    check(wet > 1600 * 7 / 10, "an ocean world: its sea over most of it (" + std::to_string(wet) + " of 1600 columns)");
    {   // where the ship beams down: dry land, even on a world of water
      bool dry = true; std::string lows;
      for (i32 seed : {9, 10, 11, 12, 13}) for (const char* sea : {"ocean", "high"}) {
        const PlanetRecord O = forcedWorld(seed, {{"biome", "ocean"}, {"terrain", "floating_isles"}, {"sea", sea}});
        auto W = genOf(O, seed); ColumnSample s; W->forDim(DIM_OVERWORLD)->sample(0, 0, s);
        if (s.height < O.seaLevel + 2) { dry = false; lows += " " + std::to_string(s.height) + "<" + std::to_string(O.seaLevel); }
      }
      check(dry, "the landing ground of a high or ocean sea's world stands out of the water" + lows);
      const PlanetRecord O = forcedWorld(9, {{"biome", "ocean"}, {"terrain", "floating_isles"}, {"sea", "ocean"}});
      auto W = genOf(O, 9); ColumnSample s; W->forDim(DIM_OVERWORLD)->sample(0, 0, s);
      const std::string top = reg().block(s.top).key;
      check(top != "stone" && top != "snow_block", "and its shore is shore, not mountain rock: the bands count from the sea (" + top + ")");
    }
    // the grass's tint: the palette's pick in the chunk's climate
    auto W = genOf(lush, 9); Chunk c(DIM_OVERWORLD, 0, 0); W->forDim(DIM_OVERWORLD)->generate(c);
    const auto& g = lush.palette.at("grass");
    check(g.climateT >= 0 && std::abs((int)c.climate[0] - g.climateT) <= 12 && std::abs((int)c.climate[1] - g.climateH) <= 8, "the world's grass is its palette's pick (" + g.name + ")");
    // its ores where the record says, the dominant tier's among them
    std::map<std::string, int> found;
    for (int cz = -2; cz < 2; cz++) for (int cx = -2; cx < 2; cx++) {
      Chunk k(DIM_OVERWORLD, cx, cz); W->forDim(DIM_OVERWORLD)->generate(k);
      for (int y = 0; y < 256; y++) for (int z = 0; z < 16; z++) for (int x = 0; x < 16; x++) { const BlockId b = k.get(x, y, z); if (b) found[G.block(b).key]++; }
    }
    bool oresIn = true; std::string ol;
    for (const PlanetResource& p : lush.resources) { ol += " " + p.block + "=" + std::to_string(found[p.block]); if (p.tier == lush.dominantTier || p.block == "iron_ore") oresIn &= found[p.block] > 0; }
    check(oresIn, "its ores are in its rock, the dominant tier's too:" + ol);
    // the spawn stands on the land
    bool spawnOk = true;
    for (int i = 0; i < 6; i++) {
      const int x = i * 2 + 2, z = i * 2 + 1;
      const int y = W->forDim(DIM_OVERWORLD)->spawnHeight(x, z);
      spawnOk &= y > 3 && y < 254 && c.get(x & 15, y, z & 15) == AIR && c.get(x & 15, y - 1, z & 15) != AIR;
    }
    check(spawnOk, "a spawn stands on the land, in the open");
  }
}

// ---------------------------------------------------------------- placement
static ScatterList listOf(const char* text) { ScatterList L; std::string why; if (!scatterListFromJson(json::parse(text), L, &why)) printf("     (list: %s)\n", why.c_str()); return L; }

static void testPlacement() {
  printf("[placement: everywhere by density, patches with variants in groves, one cluster a grid cell]\n");
  ScatterGround flat; flat.height = [](int, int) { return 100.0; };
  const ScatterList grass = listOf(R"({"key": "t", "entries": [{"key": "grass", "style": "everywhere", "density": 0.05, "scale": [0.6, 1.3], "tilt": 5}]})");
  // the same in any chunking, and the same again
  {
    std::vector<ScatterThing> whole, parts, again;
    scatterArea(grass, 77, -32, -32, 64, 64, flat, whole);
    for (int cz = -2; cz < 2; cz++) for (int cx = -2; cx < 2; cx++) scatterChunk(grass, 77, cx, cz, flat, parts);
    scatterArea(grass, 77, -32, -32, 64, 64, flat, again);
    std::set<u64> a, b; for (auto& t : whole) a.insert(t.id); for (auto& t : parts) b.insert(t.id);
    bool same = whole.size() == again.size(); for (size_t i = 0; same && i < whole.size(); i++) same = whole[i].id == again[i].id && whole[i].pos == again[i].pos && whole[i].scale == again[i].scale;
    check(a == b && a.size() == whole.size() && parts.size() == whole.size(), "chunk by chunk or all at once, the same things (each belongs to one chunk; " + std::to_string(whole.size()) + " here)");
    check(same, "and the same again: nothing kept, everything remade");
    std::vector<ScatterThing> other; scatterArea(grass, 78, -32, -32, 64, 64, flat, other);
    int moved = 0; for (size_t i = 0; i < std::min(other.size(), whole.size()); i++) moved += other[i].pos != whole[i].pos;
    check(moved > (int)whole.size() / 2, "another seed, other places");
  }
  // everywhere: its density
  {
    std::vector<ScatterThing> v; scatterArea(grass, 5, 0, 0, 256, 256, flat, v);
    const double want = 0.05 * 256 * 256;
    bool sized = true, upright = true; for (auto& t : v) { sized &= t.scale >= 0.6f && t.scale <= 1.3f; upright &= t.up.y >= std::cos(5.01 * 3.14159265 / 180); }
    check(std::abs(v.size() - want) < want * 0.08, "everywhere: 0.05 a square block gives " + std::to_string(v.size()) + " on 256 x 256 (" + std::to_string((int)want) + " wanted)");
    check(sized && upright, "scales inside their range; tilted no more than 5 degrees");
    std::vector<ScatterThing> half, none; scatterArea(grass, 5, 0, 0, 256, 256, flat, half, 0.5); scatterArea(grass, 5, 0, 0, 256, 256, flat, none, 0);
    check(none.empty() && std::abs(half.size() - want / 2) < want * 0.06, "the world's flora level scales it (x0.5: " + std::to_string(half.size()) + "; dead: none)");
  }
  // patches: woods, with their variants in groves
  {
    const ScatterList woods = listOf(R"({"key": "t", "entries": [{"key": "tree", "style": "patches", "density": 0.04, "coverage": 0.3, "patch": 64, "typeSize": 50, "variants": 3}]})");
    std::vector<ScatterThing> v; scatterArea(woods, 11, 0, 0, 512, 512, flat, v);
    const double share = v.size() / (0.04 * 512 * 512);   // (the things there are, against the wood everywhere)
    int sameNear = 0, pairs = 0;
    for (size_t i = 0; i < v.size(); i += 3) {
      float best = 1e9; int bv = -1;
      for (size_t j = 0; j < v.size(); j++) if (j != i) { const float dd = glm::length(vec2(v[i].pos.x - v[j].pos.x, v[i].pos.z - v[j].pos.z)); if (dd < best) { best = dd; bv = v[j].variant; } }
      pairs++; sameNear += bv == v[i].variant;
    }
    std::set<int> kinds; for (auto& t : v) kinds.insert(t.variant);
    check(share > 0.15 && share < 0.55, "patches: woods over about the share asked for (" + std::to_string((int)(share * 100)) + "% of a wood everywhere, for 30%)");
    check(kinds.size() == 3 && sameNear > pairs * 7 / 10, "variants come in groves: a tree's nearest neighbour is its own kind " + std::to_string(sameNear * 100 / std::max(1, pairs)) + "% of the time (one in three by chance)");
  }
  // grid: one cluster in a cell
  {
    const ScatterList fuel = listOf(R"({"key": "t", "entries": [{"key": "fuel_crystal", "style": "grid", "cell": 140, "cluster": [2, 5], "spread": 6, "variants": 2}]})");
    std::vector<ScatterThing> v; scatterArea(fuel, 3, 0, 0, 1400, 1400, flat, v);
    std::map<std::pair<int, int>, std::vector<const ScatterThing*>> byCell;
    for (auto& t : v) byCell[{(int)std::floor((t.pos.x) / 140), (int)std::floor((t.pos.z) / 140)}].push_back(&t);
    bool tight = true, sizes = true, oneKind = true;
    for (auto& [c, list] : byCell) {
      sizes &= list.size() <= 5;
      for (auto* a : list) for (auto* b : list) { tight &= glm::length(vec2(a->pos.x - b->pos.x, a->pos.z - b->pos.z)) <= 12.01f; oneKind &= a->variant == b->variant; }
    }
    check(byCell.size() >= 90 && byCell.size() <= 100 && v.size() >= byCell.size() * 2, "grid: one cluster a cell of 140 (" + std::to_string(byCell.size()) + " clusters, " + std::to_string(v.size()) + " crystals over 1400 x 1400)");
    check(tight && sizes && oneKind, "each cluster 2 to 5 together, all of one kind");
  }
  // the ground's limits: slope, the sea, the block it grows on, leaning with the ground
  {
    ScatterGround g;
    g.height = [](int x, int z) { return z < 0 ? 90.0 : x >= 100 ? 100.0 + (x - 100) * 1.5 : 100.0; };   // (under the sea; flat; a 56 degree slope)
    g.top = [](int x, int) { return std::string(x < 50 ? "sand" : "grass"); };
    g.seaLevel = 95;
    const ScatterList L = listOf(R"({"key": "t", "entries": [{"key": "bush", "style": "everywhere", "density": 0.1, "maxSlope": 40, "on": ["grass"]},
                                                              {"key": "rock", "style": "everywhere", "density": 0.1, "maxSlope": 70, "align": true, "height": [-20, 200]}]})");
    std::vector<ScatterThing> v; scatterArea(L, 8, 0, -100, 200, 200, g, v);
    bool bushOk = true, rockSlope = false, rockLean = true, rockWet = false; int bushes = 0, rocks = 0; std::string bad;
    for (auto& t : v) {
      if (t.entry == 0) { bushes++; const bool ok = t.pos.z >= 0 && t.pos.x >= 50 && t.pos.x < 101; if (!ok && bad.size() < 80) bad += " (" + std::to_string((int)t.pos.x) + "," + std::to_string((int)t.pos.z) + ")"; bushOk &= ok; }
      else { rocks++; if (t.pos.x >= 102 && t.pos.z > 1) { rockSlope = true; rockLean &= t.up.y < 0.7f; } if (t.pos.z < -1) rockWet = true; }
    }
    check(bushOk && bushes > 0, "nothing past its steepest slope, under the sea, or off the ground it grows on (" + std::to_string(bushes) + " bushes" + bad + ")");
    check(rockSlope && rockLean && rockWet, "a rock lets the slope and the sea be, and leans with the ground (" + std::to_string(rocks) + " rocks)");
  }
  // a list that doesn't hold together says why
  {
    ScatterList L; std::string why;
    check(!scatterListFromJson(json::parse(R"({"entries": [{"key": "x", "style": "sprinkled"}]})"), L, &why) && !why.empty(), "a style it doesn't know: refused (" + why + ")");
  }
  // on a rolled world: things stand on its land
  {
    const PlanetRecord R = forcedWorld(9, {{"biome", "lush"}, {"terrain", "arches"}, {"sea", "standard"}});
    auto W = genOf(R, 9);
    const DimGenerator& G = *W->forDim(DIM_OVERWORLD);
    const ScatterGround g = scatterGroundOf(G, R.seaLevel);
    const std::string turf = R.card.value("farLife", json::object()).value("ground", json::object()).value("turf", std::string("grass"));   // (its own sward: gen/far_life.h)
    const std::string text = R"({"key": "t", "entries": [{"key": "fern", "style": "patches", "density": 0.1, "coverage": 0.6, "variants": 2, "on": ["grass", "moss_block", "podzol", ")" + turf + R"("]}]})";
    const ScatterList L = listOf(text.c_str());
    std::vector<ScatterThing> v;
    for (int cz = -3; cz < 3; cz++) for (int cx = -3; cx < 3; cx++) scatterChunk(L, R.seed, cx, cz, g, v, R.floraDensity > 0 ? R.floraDensity : 1);
    bool stand = !v.empty();
    for (auto& t : v) { ColumnSample s; G.sample((int)std::floor(t.pos.x), (int)std::floor(t.pos.z), s); stand &= (int)t.pos.y == s.height + 1 && s.height > R.seaLevel - 1; }
    check(stand, "on a rolled world its things stand on its land, out of the sea (" + std::to_string(v.size()) + " ferns over 96 x 96)");
  }
}

// ---------------------------------------------------------------- contact sheets' data (not a test): test_procgen sheets <dir>
// writes what tools' sheet painter draws: maps and side cuts of worlds, every terrain kind, the placement styles
struct SheetKeys { std::map<std::string, int> idx; json list = json::array(); int of(const std::string& k) { auto it = idx.find(k); if (it != idx.end()) return it->second; idx[k] = (int)list.size(); list.push_back(k); return idx[k]; } };
static json worldSheet(const PlanetRecord& R, i32 seed, SheetKeys& K, int G, int step, int x0, int z0) {
  auto W = genOf(R, seed); const DimGenerator& g = *W->forDim(DIM_OVERWORLD);
  json map = json::array();
  for (int j = 0; j < G; j++) for (int i = 0; i < G; i++) {
    ColumnSample s; g.sample(x0 + i * step, z0 + j * step, s);
    map.push_back({s.height, s.water, s.floatBottom, K.of(reg().block(s.top).key)});
  }
  // a side cut: every block of the columns along x, through the row with the most land floating over the ground (else
  // the middle), centred on its first floating column
  json cut = json::array();
  int bestRow = G / 2, bestN = 0, firstFloat = G / 2;
  for (int j = 0; j < G; j++) { int n = 0, f = -1; for (int i = 0; i < G; i++) if (map[(size_t)(j * G + i)][2].get<int>() >= 0) { n++; if (f < 0) f = i; } if (n > bestN) { bestN = n; bestRow = j; firstFloat = f; } }
  const int zc = z0 + bestRow * step, xs = std::clamp(x0 + firstFloat * step - 60, x0, x0 + G * step - 192);
  std::map<int, std::unique_ptr<Chunk>> chunks;
  for (int x = xs; x < xs + 192; x++) {
    const int cx = (int)std::floor(x / 16.0);
    if (!chunks.count(cx)) { chunks[cx] = std::make_unique<Chunk>(DIM_OVERWORLD, cx, (int)std::floor(zc / 16.0)); W->forDim(DIM_OVERWORLD)->generate(*chunks[cx]); }
    json col = json::array();
    for (int y = 20; y < 240; y++) col.push_back(K.of(reg().block(chunks[cx]->get(x - cx * 16, y, zc & 15)).key));
    cut.push_back(col);
  }
  json rec = R.toJson(); rec.erase("land"); rec.erase("card");
  json pal = json::object(); for (auto& [k, c] : R.palette) { json r = json::array(); for (vec3 v : c.ramp) r.push_back({v.x, v.y, v.z}); pal[k] = {{"name", c.name}, {"from", c.from}, {"ramp", r}}; }
  return {{"record", rec}, {"palette", pal}, {"tint", R.land.value("tint", json())}, {"G", G}, {"step", step}, {"map", map}, {"cut", cut}, {"cutY0", 20}, {"air", R.card.value("air", std::string())}};
}
static void writeSheets(const fs::path& dir) {
  fs::create_directories(dir);
  SheetKeys K; K.of("air");
  json kinds = json::object();
  for (auto& [kind, def] : terrainKinds()["kinds"].items()) {
    const PlanetRecord R = forcedWorld(31, {{"biome", "lush"}, {"terrain", kind}, {"sea", def.value("sea", false) ? "standard" : "none"}, {"rich", false}});
    kinds[kind] = worldSheet(R, 31, K, 128, 4, -256, -256);
    kinds[kind]["name"] = def.value("name", kind);
  }
  json worlds = json::array();
  const char* stars[] = {"amber", "red", "green", "blue", "violet", "amber", "red", "blue", "green", "amber", "violet", "blue"};
  for (int i = 0; i < 12; i++) {
    PlanetAddress a = addr(1000 + i * 37, "s" + std::to_string(3 + i % 3), i % 3, stars[i], 3);
    const PlanetRecord R = rollPlanet(a);
    json w = worldSheet(R, a.worldSeed, K, 128, 4, -256, -256);
    w["seed"] = a.worldSeed; w["star"] = stars[i];
    worlds.push_back(w);
  }
  // placement: the three styles over one world's land
  json place = json::object();
  {
    const PlanetRecord R = forcedWorld(9, {{"biome", "lush"}, {"terrain", "arches"}, {"sea", "standard"}});
    auto W = genOf(R, 9); const DimGenerator& G = *W->forDim(DIM_OVERWORLD);
    place = worldSheet(R, 9, K, 192, 2, -192, -192);
    const ScatterGround g = scatterGroundOf(G, R.seaLevel);
    const ScatterList L = listOf(R"({"key": "sheet", "entries": [
      {"key": "grass", "style": "everywhere", "density": 0.02, "maxSlope": 35},
      {"key": "woods", "style": "patches", "density": 0.03, "coverage": 0.35, "patch": 70, "typeSize": 45, "variants": 3, "maxSlope": 30},
      {"key": "fuel_crystal", "style": "grid", "cell": 64, "cluster": [2, 5], "spread": 5, "variants": 2, "maxSlope": 60},
      {"key": "rare_find", "style": "grid", "cell": 160, "cluster": [1, 1], "cellChance": 0.6, "maxSlope": 60, "height": [-40, 200]}]})");
    std::vector<ScatterThing> v; scatterArea(L, R.seed, -192, -192, 384, 384, g, v);
    json things = json::array(); for (auto& t : v) things.push_back({t.entry, t.variant, t.pos.x, t.pos.z, t.scale});
    place["things"] = things; place["entries"] = json::array({"grass (everywhere, 0.02)", "woods (patches 35%, 3 kinds in groves)", "fuel crystals (a cluster a 64-block cell)", "rare finds (one in 60% of 160-block cells)"});
  }
  std::ofstream(dir / "procgen_sheets.json") << json{{"keys", K.list}, {"kinds", kinds}, {"worlds", worlds}, {"placement", place}}.dump();
  printf("sheet data -> %s\n", (dir / "procgen_sheets.json").string().c_str());
}

int main(int argc, char** argv) {
  if (argc >= 3 && std::string(argv[1]) == "spotcheck") {   // (an older bodies.json's four worlds against today's: what changed)
    CoreOptions co; co.server = true; co.userDirOverride = (fs::temp_directory_path() / "dq-test-procgen").string();
    if (!initCore(co)) return 1;
    auto old = readJson(argv[2]);
    if (!old) { printf("no %s\n", argv[2]); return 1; }
    const Registry& R = reg();
    for (const char* body : {"moon", "rust", "thane", "brimstone"}) for (i32 seed : {424242, -7}) {
      // the old card through today's generator, hashed as the golden check hashes: the same as recorded?
      WorldGenOptions o; o.seed = seed; o.worldType = "planet"; o.extra = {{"card", (*old)["bodies"][body]}, {"body", std::string("old_") + body}};   // (a key no body has: the card handed in is the one used)
      WorldGen Wold(o);
      auto Wnew = planetGen(body, seed);
      u64 h = 0;
      std::set<std::string> lifeKeys;   // (every block the new card's flora and decor, or the old card's flora, can place)
      const json oldLand = (*old)["bodies"][body]["land"], newLand = bodyCard(body)->land;
      for (const json* L : {&oldLand, &newLand}) for (const char* k : {"flora", "decor"}) for (auto& f : L->value(k, json::array())) lifeKeys.insert(f.value("block", std::string()));
      long life = 0, land = 0; std::map<std::string, int> landPairs;
      for (auto [cx, cz] : PROBE_CHUNKS) {
        Chunk a(DIM_OVERWORLD, cx, cz), b(DIM_OVERWORLD, cx, cz);
        Wold.forDim(DIM_OVERWORLD)->generate(a); Wnew->forDim(DIM_OVERWORLD)->generate(b);
        h = h * 31 + chunkHash(a);
        for (int y = 0; y < 256; y++) for (int z = 0; z < 16; z++) for (int x = 0; x < 16; x++) {
          const BlockId p = a.get(x, y, z), q = b.get(x, y, z);
          if (p == q && a.getMeta(x, y, z) == b.getMeta(x, y, z)) continue;
          const std::string kp = R.block(p).key, kq = R.block(q).key;
          if (lifeKeys.count(kp) || lifeKeys.count(kq)) life++;
          else { land++; landPairs[kp + "->" + kq]++; }
        }
      }
      h = h * 31 + sampleHash(*Wold.forDim(DIM_OVERWORLD), -40, -40) + sampleHash(*Wold.forDim(DIM_OVERWORLD), 1000, 2030) * 7;
      const std::string key = std::string(body) + "@" + std::to_string(seed);
      std::string lp; for (auto& [k, n] : landPairs) if (lp.size() < 200) lp += " " + k + "x" + std::to_string(n);
      printf("%s: old card, today's generator %s the recorded land; old card vs today's card: %ld blocks differ by plants and decor, %ld otherwise%s\n",
             key.c_str(), GOLDEN_BEFORE.count(key) && GOLDEN_BEFORE.at(key) == h ? "MATCHES" : "DIFFERS FROM", life, land, lp.c_str());
    }
    return 0;
  }
  if (argc >= 3 && std::string(argv[1]) == "galaxy") {   // (the far worlds of a world seed, as the create screen reads it)
    CoreOptions co; co.server = true; co.userDirOverride = (fs::temp_directory_path() / "dq-test-procgen").string();
    if (!initCore(co)) return 1;
    const i32 seed = seedFromString(argv[2]);
    setGalaxySeed(seed);
    for (const StarSystem& st : starSystems()) for (const std::string& w : st.worlds) {
      const PlanetRecord* R = planetRecord(w, seed); const BodyCard* c = bodyCard(w);
      printf("%s realm %d  %s (%s): %s/%s on %s, sea %s, air %s\n", w.c_str(), c ? c->realm : -1, st.name.c_str(), st.star.c_str(), R->biome.c_str(), R->subType.c_str(), R->terrain.c_str(), R->sea.c_str(), c ? c->air.c_str() : "?");
    }
    return 0;
  }
  if (argc >= 3 && std::string(argv[1]) == "sheets") {
    CoreOptions co; co.server = true; co.userDirOverride = (fs::temp_directory_path() / "dq-test-procgen").string();
    if (!initCore(co)) return 1;
    setGalaxySeed(424242);
    writeSheets(argv[2]);
    return 0;
  }
  std::set<std::string> want; for (int i = 1; i < argc; i++) want.insert(argv[i]);
  auto run = [&](const char* name, const std::function<void()>& f) { if (want.empty() || want.count(name)) f(); };
  run("seeds", testSeeds);
  run("parts", testParts);
  if (want.count("golden") || want.empty() || want.count("terrain") || want.count("record")) {
    std::string ud = (fs::temp_directory_path() / "dq-test-procgen").string();
    std::error_code ec; fs::remove_all(ud, ec);
    CoreOptions co; co.server = true; co.userDirOverride = ud;
    if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }
    setGalaxySeed(424242);
    if (want.empty() || want.count("golden") || want.count("terrain")) testLandGolden(want.count("golden") > 0);
    if (want.empty() || want.count("record")) testRecord(ud);
    if (want.empty() || want.count("terrain")) testTerrain();
  }
  if (want.empty() || want.count("placement")) {
    if (want.count("placement") && !want.count("terrain")) {   // (alone: the core for the rolled world at its end)
      std::string ud = (fs::temp_directory_path() / "dq-test-procgen").string();
      CoreOptions co; co.server = true; co.userDirOverride = ud;
      if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }
      setGalaxySeed(424242);
    }
    testPlacement();
  }
  printf("\n%d passed, %d failed\n", passes, fails);
  return fails ? 1 : 0;
}
