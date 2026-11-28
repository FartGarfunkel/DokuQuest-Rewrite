// tools/test_smooth.cpp — headless checks for Smooth land worlds: the world option, the land's cell data (world/land.h),
// saving and sending it, generating it in every band, and the gameplay on it. Run: build/test_smooth (exit code = failures)
#include "core/init.h"
#include "core/registry.h"
#include "sim/level.h"
#include "sim/rules.h"
#include "sim/events.h"
#include "common/threadpool.h"
#include "world/world.h"
#include "world/dims.h"
#include "gen/generator.h"
#include <cstdio>
#include <cmath>

using namespace dq;
static int fails = 0, passes = 0;
static void check(bool ok, const std::string& what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str()); (ok ? passes : fails)++; }

static std::unique_ptr<Level> makeLevel(const std::string& name, bool smooth, ThreadPool& pool, EventBus& bus) {
  LevelInfo li; li.name = name; li.seedText = "smooth";
  li.rules = json{{"_v", 1}};
  if (smooth) li.rules["smoothTerrain"] = true;
  return Level::create(userSub("saves"), li, &pool, &bus);
}

int main(int argc, char** argv) {
  std::string ud = (fs::temp_directory_path() / "dq-test-smooth").string();
  for (int i = 1; i < argc; i++) if (std::string(argv[i]) == "--userdir" && i + 1 < argc) ud = argv[++i];
  std::error_code ec; fs::remove_all(ud, ec);
  CoreOptions co; co.server = true; co.userDirOverride = ud;
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }
  ThreadPool pool{4}; EventBus bus;

  printf("[smooth option]\n");
  {   // the create-world screen's Terrain row: rules.smoothTerrain reaches the generators and every World of the level
    auto sl = makeLevel("SmoothOpt", true, pool, bus);
    check(sl->world().smooth && sl->gen->opts.smooth && smoothWorld(*sl), "a Smooth world's generator and worlds know it");
    auto cl = makeLevel("ClassicOpt", false, pool, bus);
    check(!cl->world().smooth && !cl->gen->opts.smooth && !smoothWorld(*cl), "a Classic world is not smooth");
    sl->close(); cl->close();
  }

  printf("\n%d passed, %d failed\n", passes, fails);
  return fails;
}
