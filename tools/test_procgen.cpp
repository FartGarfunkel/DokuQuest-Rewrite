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
#include "world/chunk.h"
#include "world/dims.h"
#include <cmath>
#include <memory>
#include <cstdio>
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
// what the four hand-made worlds' land was before the layers (recorded from gen/planet_gen.cpp at smooth-world 6311ac85):
// the refactor must leave every block where it was
static const std::map<std::string, u64> GOLDEN = {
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

int main(int argc, char** argv) {
  std::set<std::string> want; for (int i = 1; i < argc; i++) want.insert(argv[i]);
  auto run = [&](const char* name, const std::function<void()>& f) { if (want.empty() || want.count(name)) f(); };
  run("seeds", testSeeds);
  run("parts", testParts);
  if (want.count("golden") || want.empty() || want.count("terrain")) {
    std::string ud = (fs::temp_directory_path() / "dq-test-procgen").string();
    std::error_code ec; fs::remove_all(ud, ec);
    CoreOptions co; co.server = true; co.userDirOverride = ud;
    if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }
    setGalaxySeed(424242);
    testLandGolden(want.count("golden") > 0);
  }
  printf("\n%d passed, %d failed\n", passes, fails);
  return fails ? 1 : 0;
}
