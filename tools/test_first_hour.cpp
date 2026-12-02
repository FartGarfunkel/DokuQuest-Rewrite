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
#include "sim/rpg.h"
#include "sim/guidance.h"
#include "sim/first_hour.h"
#include "sim/trail.h"
#include "gen/galaxy.h"
#include "gen/trail.h"
#include <chrono>
#include <thread>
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


// ---- the ship era's story, its objective, the scanner's ping, off the fragment route ----
static const StoryChapter* chap(const Story& s, const std::string& id) { for (auto& c : s.ch) if (c.id == id) return &c; return nullptr; }
static std::string curId(Level& L, Player& P) { Story s = storyOf(L, P); return s.cur >= 0 ? s.ch[(size_t)s.cur].id : std::string("-"); }
static bool anyVillage(Level& L, Player& P) {
  for (const NextGoal& g : whatNext(L, P)) if (g.title.find("village") != std::string::npos || g.title.find("Village") != std::string::npos) return true;
  const Story s = storyOf(L, P);
  return s.cur >= 0 && s.ch[(size_t)s.cur].id == "village";
}
static void shipEra() {
  printf("[a world begun aboard the ship: its story is the ship's]\n");
  LevelInfo li; li.name = "ShipEra"; li.seedText = "hello"; li.rules = json{{"shipStart", true}};
  auto lv = Level::create(userSub("saves"), li, &pool(), &bus());
  Level& L = *lv;
  trailEnsure(L);
  auto pl = std::make_unique<Player>(); pl->name = "Waker"; pl->realm = REALM_SHIP; pl->pos = vec3(0, 600, 0);
  Player& P = *static_cast<Player*>(L.spawn(std::move(pl)));
  {
    const Story s = storyOf(L, P);
    const StoryChapter* v = chap(s, "village");
    check(curId(L, P) == "ship_power" && s.ch[0].id == "ship_power" && v && !v->shown, "waking: the story opens on the breaker (\"" + curId(L, P) + "\"), the village hidden");
    check(!anyVillage(L, P), "  ...and nothing says find a village");
    const Objective o = shipObjective(L, P);
    check(o.on && o.head == "RESTORE POWER", "  ...the objective: " + o.head + " (" + o.line + ")");
  }
  shipDebugRepair(L, &P, 0);
  {
    const Story s = storyOf(L, P);
    const StoryChapter* m = chap(s, "ship_mend");
    check(curId(L, P) == "ship_mend" && m && m->goal.find("(0 of 8)") != std::string::npos && m->goal.find("Power Couplings") != std::string::npos, "the power on: mending the ship, 0 of 8, next the couplings (" + (m ? m->goal : std::string()) + ")");
    const Objective o = shipObjective(L, P);
    check(o.head == "MEND THE SHIP 1/8: POWER COUPLINGS" && o.line.find("Coupling Housing") != std::string::npos && o.line.find("Copper") != std::string::npos, "  ...the objective: " + o.head + " · " + o.line);
    check(!anyVillage(L, P), "  ...and still no village");
  }
  shipDebugRepair(L, &P, 4);
  {
    const Objective o = shipObjective(L, P);
    const Story st = storyOf(L, P);
    const StoryChapter* m = chap(st, "ship_mend");
    check(m && m->goal.find("(4 of 8)") != std::string::npos && o.head == "MEND THE SHIP 5/8: DRIVE COILS" && o.line.find("the Moon") != std::string::npos,
          "four mended: 4 of 8, the drive next, its metal on the Moon (" + o.head + " · " + o.line + ")");
  }
  shipDebugRepair(L, &P, 8);
  {
    check(curId(L, P) == "ship_jump" && shipObjective(L, P).head == "JUMP TO THE STARS", "all eight: past the rim next (" + curId(L, P) + ", " + shipObjective(L, P).head + ")");
    bool jumpGoal = false; for (const NextGoal& g : whatNext(L, P)) jumpGoal |= g.title == "Jump to the stars";
    check(jumpGoal, "  ...What next says jump to the stars");
  }
  L.info.data["ship"]["jumps"] = 1;
  {
    const Objective o = shipObjective(L, P);
    check(curId(L, P) == "trail" && o.head.rfind("THE FIRST FRAGMENT: ", 0) == 0, "the first jump made: the fragment trail is the story (" + curId(L, P) + ", " + o.head + ")");
    P.stats["vseen"] = json{{"v1", 1}};
    const Story st = storyOf(L, P);
    const StoryChapter* v = chap(st, "village");
    check(v && v->shown && v->branch != 0 && curId(L, P) == "trail", "a village found: a branch off the trunk, not the story's step");
  }
  printf("[off the fragment route: the Rift Compass and the journal say so and point the way back]\n");
  {
    const TrailPlan& TP = trailPlanOf(L);
    std::string ignored; double ly0 = 0;
    check(TP.ok() && !trailWayBack(L, ignored, ly0), "at home: on the way");
    // a star near home, off the first fragment's route, the fragment beyond a jump from it
    const i32 seed = (i32)L.info.seed;
    GalaxyStar F; galaxyStar(seed, TP.step(1)->star, F);
    std::string off;
    for (const GalaxyStar& g : galaxyStarsNear(seed, galaxyHomePos(), 200)) {
      if (g.home || g.centre || !g.packed) continue;
      const auto& R = TP.step(1)->route;
      if (std::find(R.begin(), R.end(), g.key) != R.end() || g.key == F.key) continue;
      if (glm::distance(g.pos, F.pos) > shipJumpRange(L) + 20) { off = g.key; break; }
    }
    check(!off.empty(), "a star off the way to find (" + off + ")");
    if (!off.empty()) {
      L.info.data["ship"]["orbit"] = off + "p0";
      std::string back; double ly = 0;
      const bool wb = trailWayBack(L, back, ly);
      const auto& R = TP.step(1)->route;
      check(wb && std::find(R.begin(), R.end(), back) != R.end() && ly > 0, "off the way: the guide star to go back to is on the route (" + back + ", " + std::to_string((int)ly) + " ly)");
      const TrailBearing b = trailBearing(L, P);
      check(b.offRoute && b.backStar == back && b.text.find("Off the guide stars") == 0, "  ...the Rift Compass's needle swings to it: \"" + b.text + "\"");
      const Story st = storyOf(L, P);
      const StoryChapter* t = chap(st, "trail");
      check(t && t->goal.find("off the guide stars") != std::string::npos, "  ...the journal's The Way In says so");
      bool wn = false; for (const NextGoal& g : whatNext(L, P)) wn |= g.why.find("off the guide stars") != std::string::npos;
      check(wn && shipObjective(L, P).line.find("Off the guide stars") == 0, "  ...What next and the visor's objective too");
      L.info.data["ship"]["orbit"] = "home";
    }
  }
  printf("[the scanner pings the next repair's wreck and its metal]\n");
  {
    auto srcs = [](const char* it) { std::string o; for (const std::string& k : sourceBlocksOf(it)) o += " " + k; return o; };
    printf("     sources: moonsilver_ingot:%s | copper_ingot:%s | ignium_cell:%s | fire_opal:%s\n", srcs("moonsilver_ingot").c_str(), srcs("copper_ingot").c_str(), srcs("ignium_cell").c_str(), srcs("fire_opal").c_str());
    check(std::find(sourceBlocksOf("moonsilver_ingot").begin(), sourceBlocksOf("moonsilver_ingot").end(), "moonsilver_ore") != sourceBlocksOf("moonsilver_ingot").end() &&
          std::find(sourceBlocksOf("copper_ingot").begin(), sourceBlocksOf("copper_ingot").end(), "copper_ore") != sourceBlocksOf("copper_ingot").end() &&
          std::find(sourceBlocksOf("ignium_cell").begin(), sourceBlocksOf("ignium_cell").end(), "ignium_ore") != sourceBlocksOf("ignium_cell").end() &&
          std::find(sourceBlocksOf("fire_opal").begin(), sourceBlocksOf("fire_opal").end(), "fire_opal_ore") != sourceBlocksOf("fire_opal").end(),
          "what each repair metal comes out of the ground as (moonsilver, copper, ignium, fire opal)");
    LevelInfo li2; li2.name = "Ping"; li2.seedText = "hello"; li2.rules = json{{"shipStart", true}};
    auto lv2 = Level::create(userSub("saves"), li2, &pool(), &bus());
    Level& L2 = *lv2;
    auto p2 = std::make_unique<Player>(); p2->name = "Scanner"; p2->realm = REALM_MAIN; p2->pos = vec3(0.5f, 700, 0.5f);
    Player& Q = *static_cast<Player*>(L2.spawn(std::move(p2)));
    L2.info.spawn = ivec3(0, 650, 0);
    shipDebugRepair(L2, &Q, 0);
    World& w = L2.world(REALM_MAIN);
    const int y0 = 700;
    for (auto t0 = std::chrono::steady_clock::now(); std::chrono::steady_clock::now() - t0 < std::chrono::seconds(60) && !w.isLoaded(0, y0, 0);) { w.stream({{vec3(0, (float)y0, 0), 2, false}}, 20); std::this_thread::sleep_for(std::chrono::milliseconds(20)); }
    const int told = shipRepairPing(L2, Q, 24);
    check(told >= 1, "the part not yet found: its wreck pinged (" + std::to_string(told) + " lines)");
    Q.inv[1] = ItemStack("coupling_housing", 1);
    for (int x = -6; x <= 6; x++) for (int z = -6; z <= 6; z++) for (int y = y0 - 24; y <= y0 + 12; y++) {
      const std::string k = reg().block(w.getBlock(x, y, z)).key;
      if (k.find("copper") != std::string::npos || k.find("coal") != std::string::npos || k.find("clay") != std::string::npos || k.find("log") != std::string::npos) w.setBlock(x, y, z, reg().blockId("stone"), 0);
    }
    w.setBlock(4, y0 - 3, 2, reg().blockId("copper_ore"), 0);
    const int told2 = shipRepairPing(L2, Q, 24);
    check(told2 >= 1, "the part in the bag: the nearest copper ore pinged for the couplings (" + std::to_string(told2) + " lines)");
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
  shipEra();
  printf("\n%d passed, %d failed\n", passes, fails);
  return fails ? 1 : 0;
}
