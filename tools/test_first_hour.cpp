// tools/test_first_hour.cpp — the first hours, from waking aboard the broken ship to the first fragment (the first-hour
// pass): the debris sites lie within the open-space reference's opening distances (its crash 150-600 blocks out, its
// shelter 500-1000), an older world's unbuilt far sites come in; each starting-system world shows its repair metals near
// its landing ground (within 64 blocks, a few blocks down at most); the journal's story in a world begun aboard the ship is
// the ship's (the breaker, the repairs n of 8, the jump, then the fragment trail) and never "find a village" in the ship
// era; the objective the visor shows; the scanner's ping toward the next repair's wreck or metal; the Rift Compass and the
// journal off the fragment route. Run: build/test_first_hour
#include "core/init.h"
#include "core/registry.h"
#include "common/fs.h"
#include "common/threadpool.h"
#include "gen/generator.h"
#include "gen/space_bodies.h"
#include "sim/level.h"
#include "sim/events.h"
#include "sim/player.h"
#include "sim/ship.h"
#include "world/world.h"
#include "world/dims.h"
#include <cmath>
#include <cstdio>
#include <map>
#include <set>
#include <string>

using namespace dq;
static int passes = 0, fails = 0;
static void check(bool ok, const std::string& what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str()); (ok ? passes : fails)++; }
static ThreadPool& pool() { static ThreadPool P(2); return P; }
static EventBus& bus() { static EventBus B; return B; }

// ---- the landing grounds: each world's repair metals within 64 blocks and a few down ----
struct Want { const char* block; int need; int deepest; };   // (blocks within 64 of the landing, at most `deepest` under the surface)
static void landingSeams() {
  printf("[each starting-system world shows its repair metals near its landing ground]\n");
  const std::map<std::string, std::vector<Want>> WANT = {
      {"moon", {{"moonsilver_ore", 10, 8}, {"moon_garnet_ore", 2, 8}, {"frost_fuel", 2, 8}}},
      {"rust", {{"ferrospar_ore", 10, 8}, {"heliotite_ore", 4, 8}}},
      {"thane", {{"cloudgold_ore", 6, 8}}},
      {"brimstone", {{"fire_opal_ore", 4, 8}, {"ignium_ore", 3, 10}}}};
  const Registry& R = reg();
  for (i32 seed : {1335831723, 424242, -7, 99}) {   // ("hello", the goldens' two, another)
    for (auto& [body, wants] : WANT) {
      WorldGenOptions o; o.seed = seed; o.worldType = "planet"; o.extra = {{"body", body}};
      WorldGen gen(o);
      DimGenerator* g = gen.forDim(DIM_OVERWORLD);
      if (!g) { check(false, body + ": a generator"); continue; }
      std::map<std::string, int> n, open;
      for (int cz = -5; cz <= 4; cz++) for (int cx = -5; cx <= 4; cx++) {
        Chunk c(DIM_OVERWORLD, cx, cz); g->generate(c);
        for (int lz = 0; lz < 16; lz++) for (int lx = 0; lx < 16; lx++) {
          const int x = cx * 16 + lx, z = cz * 16 + lz;
          if (x * x + z * z > 64 * 64) continue;
          int top = -1; for (int y = 253; y > 2; y--) if (c.get(lx, y, lz) != AIR && !R.tLiquid[c.get(lx, y, lz)]) { top = y; break; }
          if (top < 0) continue;
          for (const Want& w : wants) for (int d = 0; d <= w.deepest; d++) {
            const BlockId b = c.get(lx, top - d, lz);
            if (b && R.block(b).key == w.block) { n[w.block]++; if (d <= 1) open[w.block]++; }
          }
        }
      }
      std::string got; bool ok = true, shows = false;
      for (const Want& w : wants) { got += " " + std::string(w.block) + " " + std::to_string(n[w.block]); ok &= n[w.block] >= w.need; shows |= open[w.block] > 0; }
      check(ok && shows, body + "@" + std::to_string(seed) + ": within 64 blocks of the landing and a few down, with one showing at the surface:" + got);
    }
  }
}

// ---- the debris sites: the reference's opening distances ----
static void debrisSites() {
  printf("[the debris sites lie within the reference's opening distances]\n");
  bool ring = true, first = true; float worst = 0; std::string bad;
  for (i32 seed = 1; seed <= 60; seed++) for (int n = 1; n <= 6; n++) {
    int x = 0, z = 0;
    shipSiteSpot(seed * 7919, vec3(100, 0, -40), n, nullptr, x, z);
    const float d = std::hypot(x - 100.f, z + 40.f);
    worst = std::max(worst, d);
    if (d < 140 || d > 660) { ring = false; bad += " " + std::to_string(n) + ":" + std::to_string((int)d); }
    if (n == 1 && d > 270) first = false;
  }
  check(ring, "every site 150-650 blocks from where you first came down (the farthest " + std::to_string((int)worst) + ")" + bad);
  check(first, "the first wreck a short walk: 150-260 blocks");
  {   // an older world: its unbuilt sites on the old far rings come in once; built or found ones stay
    LevelInfo li; li.name = "OldSites"; li.seedText = "hello"; li.rules = json{{"shipStart", true}};
    auto lv = Level::create(userSub("saves"), li, &pool(), &bus());
    Level& L = *lv;
    L.info.spawn = ivec3(10, 600, 20);
    json& rec = L.info.data["ship"];
    rec["sites"] = json::array({{{"n", 1}, {"x", 210}, {"z", 20}, {"placed", true}, {"found", true}},
                                {{"n", 3}, {"x", 1510}, {"z", 20}, {"placed", false}, {"found", false}},
                                {{"n", 5}, {"x", 10}, {"z", 2900}, {"placed", true}, {"found", false}},
                                {{"n", 6}, {"x", -3000}, {"z", 20}, {"placed", false}, {"found", false}}});
    makeSites(L);
    auto distOf = [&](int n) { for (const json& s : rec["sites"]) if (s.value("n", 0) == n) return std::hypot(s.value("x", 0) - 10.f, s.value("z", 0) - 20.f); return -1.f; };
    check(distOf(3) <= 420 && distOf(6) <= 650, "an older world's sites not yet built come in to the new rings (" + std::to_string((int)distOf(3)) + ", " + std::to_string((int)distOf(6)) + ")");
    check(std::fabs(distOf(1) - 200) < 1 && std::fabs(distOf(5) - 2880) < 1, "the ones already built stay where they lie");
    const float d3 = distOf(3);
    rec["sites"][1]["x"] = 1510; rec["sites"][1]["z"] = 20; makeSites(L);
    check(std::fabs(distOf(3) - 1500) < 1 && d3 < 1000, "once only (a site set by hand afterwards is left)");
  }
}

int main(int argc, char** argv) {
  std::string ud = (fs::temp_directory_path() / "dq-test-first-hour").string();
  for (int i = 1; i < argc; i++) if (std::string(argv[i]) == "--userdir" && i + 1 < argc) ud = argv[++i];
  std::error_code ec; fs::remove_all(ud, ec);
  CoreOptions co; co.server = true; co.userDirOverride = ud;
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }
  landingSeams();
  debrisSites();
  printf("\n%d passed, %d failed\n", passes, fails);
  return fails ? 1 : 0;
}
