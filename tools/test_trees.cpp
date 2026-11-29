// tools/test_trees.cpp — the trees' grower (gen/tree_grow.h): every species, many seeds and sizes: its wood all one piece
// from the trunk's foot (nothing floats), its leaves near its wood, inside the reach the land's trees are planned with,
// thickest at the foot, a full crown, the same tree from the same seed. Run: build/test_trees (exit code = failures)
#include "core/init.h"
#include "core/registry.h"
#include "gen/tree_grow.h"
#include "gen/generator.h"
#include "world/chunk.h"
#include "world/dims.h"
#include <cstdio>
#include <map>
#include <set>
#include <queue>
#include <tuple>

using namespace dq;
static int fails = 0, passes = 0;
static void check(bool ok, const std::string& what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str()); (ok ? passes : fails)++; }

int main(int argc, char** argv) {
  CoreOptions co; co.server = true; co.userDirOverride = "/tmp/dq-test-trees";
  for (int i = 1; i < argc; i++) if (std::string(argv[i]) == "--userdir" && i + 1 < argc) co.userDirOverride = argv[++i];
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }
  const auto keys = treeSpeciesKeys();
  check(keys.size() >= 25, "a grower for every kind of tree (" + std::to_string(keys.size()) + " species)");
  for (const std::string& key : keys) {
    const TreeSpecies* sp = treeSpecies(key);
    if (!sp) { check(false, key + ": its species"); continue; }
    const BlockId wood = reg().blockId(sp->branch), leaf = reg().blockId(sp->leaves);
    int bad = 0, floating = 0, farLeaves = 0, wide = 0, thin = 0, sparse = 0, minLeaves = 1 << 30, fat = 0;
    std::string why;
    for (int size = 0; size < 3; size++) for (u32 seed = 1; seed <= 20; seed++) {
      std::vector<TreeCell> t; growTree(*sp, seed * 7919u + size, size, t);
      std::set<std::tuple<int, int, int>> woodAt; std::map<std::tuple<int, int, int>, int> rad; int leaves = 0;
      for (auto& c : t) {
        if (c.leaf) leaves++;
        else { woodAt.insert({c.at.x, c.at.y, c.at.z}); rad[{c.at.x, c.at.y, c.at.z}] = c.radius; }
        if (std::max(std::abs(c.at.x), std::abs(c.at.z)) > TREE_REACH || c.at.y > TREE_HEIGHT || c.at.y < -2) wide++;
      }
      if (!woodAt.count({0, 0, 0})) { bad++; why = "no wood at the trunk's foot"; continue; }
      // one piece of wood from the foot (26 neighbours)
      std::set<std::tuple<int, int, int>> seen{{0, 0, 0}}; std::queue<std::tuple<int, int, int>> q; q.push({0, 0, 0});
      while (!q.empty()) {
        auto [x, y, z] = q.front(); q.pop();
        for (int dy = -1; dy <= 1; dy++) for (int dz = -1; dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++) {
          std::tuple<int, int, int> n{x + dx, y + dy, z + dz};
          if (woodAt.count(n) && !seen.count(n)) { seen.insert(n); q.push(n); }
        }
      }
      if (seen.size() != woodAt.size()) floating++;
      for (auto& c : t) if (c.leaf) {
        bool near = false;
        for (int dy = -3; dy <= 3 && !near; dy++) for (int dz = -3; dz <= 3 && !near; dz++) for (int dx = -3; dx <= 3 && !near; dx++)
          near = woodAt.count({c.at.x + dx, c.at.y + dy, c.at.z + dz}) > 0;
        if (!near) { farLeaves++; break; }
      }
      const int footR = rad[{0, 0, 0}];
      for (auto& [k, r] : rad) if (r > footR) { thin++; break; }
      for (auto& [k, r] : rad) if (r > 7) { fat++; break; }   // (no wood thicker than its own cell: drawn round, not as a block)
      const int want = sp->crown == "palm" || key.find("shrub") != std::string::npos ? 8 : size == 0 ? 12 : 30;
      if (leaves < want) sparse++;
      minLeaves = std::min(minLeaves, leaves);
    }
    check(bad == 0 && floating == 0 && farLeaves == 0 && wide == 0 && thin == 0 && fat == 0 && sparse == 0 && wood && leaf,
          strFormat("%s: whole (%d floating), leaves by its wood (%d far), within reach (%d out), thickest at the foot (%d), no thicker than its cell (%d), a full crown (fewest %d leaves, %d sparse)%s",
                    key.c_str(), floating, farLeaves, wide, thin, fat, minLeaves, sparse, bad ? (" — " + why).c_str() : ""));
    std::vector<TreeCell> a, b; growTree(*sp, 4242, 1, a); growTree(*sp, 4242, 1, b);
    bool same = a.size() == b.size(); for (size_t i = 0; same && i < a.size(); i++) same = a[i].at == b[i].at && a[i].leaf == b[i].leaf && a[i].radius == b[i].radius;
    if (!same) check(false, key + ": the same seed grows the same tree");
  }
  {   // what growing them costs the land's making: a wood's chunks, terrain 26 (stamped trees) against 27 (grown)
    auto time = [&](int ver) {
      WorldGenOptions o; o.seed = 4242; o.genVersion = ver; WorldGen g(o);
      const double t0 = nowSeconds();
      for (int c = 0; c < 36; c++) { Chunk ch(DIM_OVERWORLD, 275 + c % 6, 165 + c / 6); g.forDim(DIM_OVERWORLD)->generate(ch); }
      return (nowSeconds() - t0) * 1000.0 / 36;
    };
    time(27);   // (warm: the land's tables loaded)
    const double a = time(26), b = time(27);
    printf("     (a wood's chunk made in %.1f ms with stamped trees, %.1f ms grown)\n", a, b);
    check(b < a * 2 + 5, strFormat("growing a wood's trees costs its chunks less than twice their making (%.1f ms against %.1f)", b, a));
  }
  printf("\n%d passed, %d failed\n", passes, fails);
  return fails;
}
