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
#include "world/land.h"
#include "world/chunk.h"
#include "net/protocol.h"
#include "common/fs.h"
#include <cstdio>
#include <cmath>
#include <set>
#include <thread>
#include <tuple>

using namespace dq;
using net::chunkHash;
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

  printf("[land data]\n");
  {   // world/land.h: each cell's signed distance to the land (i8, 16 a block), -128 = a cube the land meets
    check(landEncode(-0.5f) == -8, "half a block inside is -8");
    check(landEncode(0.f) == 1 || landEncode(0.f) == -1, "on the surface is never 0");
    check(landEncode(-100.f) == -127 && landEncode(100.f) == 127, "far away clamps to -127 / 127 (-128 is the cube mark)");
    check(std::fabs(landDecode(landEncode(0.75f)) - 0.75f) <= 1.f / 16, "a distance comes back within 1/16 of a block");
    Chunk c(DIM_OVERWORLD, 0, 0);
    check(c.dens(3, 70, 4) == LAND_OPEN && !c.hasDens(70 >> 4), "a chunk without land data reads open");
    c.setDens(3, 70, 4, -20);
    check(c.dens(3, 70, 4) == -20 && c.hasDens(70 >> 4) && c.dens(4, 70, 4) == LAND_OPEN, "setDens then dens round-trips (others stay open)");
    c.compact();
    check(c.dens(3, 70, 4) == -20, "compacting an all-air section keeps its land data");
    c.dropDens(70 >> 4);
    check(c.dens(3, 70, 4) == LAND_OPEN && !c.hasDens(70 >> 4), "dropDens frees it");
    auto id = [](const char* k) { return reg().blockId(k); };
    check(landBlock(id("stone")) && landBlock(id("grass")) && landBlock(id("sand")) && landBlock(id("netherrack")) && landBlock(id("end_stone")),
          "stone, grass, sand, netherrack and end stone can be land");
    check(!landBlock(id("planks")) && !landBlock(id("stone_bricks")) && !landBlock(id("oak_log")) && !landBlock(id("glowstone")),
          "planks, bricks, logs and glowstone are never land");
    check(landCubeBlock(id("stone_bricks"), 0) && landCubeBlock(id("oak_slab"), 0) && landCubeBlock(id("oak_fence"), 0) && landCubeBlock(id("stone"), 0x0F),
          "bricks, slabs, fences and a carved stone are cubes to the land");
    check(!landCubeBlock(id("torch"), 0) && !landCubeBlock(id("flower_red"), 0) && !landCubeBlock(id("leaves"), 0) && !landCubeBlock(id("oak_branch"), 0) &&
          !landCubeBlock(id("snow_layer"), 0) && !landCubeBlock(id("moss_carpet"), 0) && !landCubeBlock(AIR, 0) && !landCubeBlock(id("stone"), 0),
          "torches, plants, leaves, branches, snow layers, carpets, air and plain land are not cubes");

    auto sl = makeLevel("SmoothData", true, pool, bus);
    World& w = sl->world();
    const int Y = dimBase(DIM_OVERWORLD) + 200;
    for (int i = 0; i < 3000 && !(w.chunk(DIM_OVERWORLD, 0, 0) && w.chunk(DIM_OVERWORLD, 1, 1)); i++) {
      w.stream({{vec3(16, Y, 16), 2, false}}, 20); std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    w.setBlock(5, Y, 5, id("stone")); w.setDens(5, Y, 5, -30);
    w.setBlock(5, Y, 5, AIR);
    check(w.getDens(5, Y, 5) > 0, "stone dug out of a Smooth world: the cell is open");
    w.setBlock(5, Y, 5, id("planks"));
    check(w.getDens(5, Y, 5) == LAND_CUBE, "planks set there: a cube");
    w.setBlock(5, Y, 5, AIR); w.setBlock(5, Y, 5, id("dirt"));
    check(w.getDens(5, Y, 5) < 0 && w.getDens(5, Y, 5) != LAND_CUBE, "dirt set in an open cell: land");
    w.setDens(5, Y, 5, LAND_CUBE); w.setBlock(5, Y, 5, id("dirt"), 1);
    check(w.getDens(5, Y, 5) == LAND_CUBE, "a dirt cube stays a cube when its meta changes");
    w.drainDirtySections();
    const int cy = Y | 15;   // the corner of four chunks' sections: x 15|16, y 15|16 of the section, z 15|16
    w.setDens(15, cy, 15, -40);
    auto d = w.drainDirtySections();
    std::set<std::tuple<int, int, int>> got; for (auto& k : d) got.insert({k.cx, k.sy, k.cz});
    const int sy = (cy & 255) >> 4;
    bool all8 = true; for (int a = 0; a < 2; a++) for (int b = 0; b < 2; b++) for (int e = 0; e < 2; e++) all8 = all8 && got.count({a, sy + b, e});
    check(all8 && got.size() == 8, "a land edit at a section corner remeshes all eight sections round it (" + std::to_string(got.size()) + ")");
    check(w.getDens(15, cy, 15) == -40, "World::setDens / getDens round-trip");
    sl->close();
  }

  printf("[land saved and sent]\n");
  {   // the chunk record's 'D' trailer, and the hash a guest checks its copy by
    Chunk c(DIM_OVERWORLD, 2, -3);
    const BlockId stone = reg().blockId("stone");
    for (int x = 0; x < 16; x++) for (int z = 0; z < 16; z++) for (int y = 60; y < 64; y++) c.set(x, y, z, stone);
    for (int i = 0; i < 16; i++) for (int y = 56; y < 72; y++) c.setDens(i, y, (i * 7) & 15, (i8)(y < 64 ? -10 - i : 5 + i));
    c.setDens(3, 63, 3, LAND_CUBE);
    c.climate[5] = 77;
    auto rec = encodeChunk(c);
    Chunk d(DIM_OVERWORLD, 2, -3);
    bool same = decodeChunk(d, rec.data(), rec.size());
    for (int sy = 0; sy < SECS && same; sy++) for (int y = sy * 16; y < sy * 16 + 16 && same; y++) for (int z = 0; z < 16 && same; z++)
      for (int x = 0; x < 16; x++) if (c.dens(x, y, z) != d.dens(x, y, z) || c.get(x, y, z) != d.get(x, y, z)) { same = false; break; }
    check(same && d.climate[5] == 77 && d.dens(3, 63, 3) == LAND_CUBE, "a chunk's land comes back from its record, cell for cell");
    check(!d.hasDens(0) && d.hasDens(56 >> 4), "only the sections that had land data get it back");
    Chunk plain(DIM_OVERWORLD, 2, -3);
    for (int x = 0; x < 16; x++) for (int z = 0; z < 16; z++) plain.set(x, 60, z, stone);
    plain.climate[5] = 77;
    auto r1 = encodeChunk(plain);
    // (what the codec wrote before 'D': no land trailer at all: the record of a chunk without land data must not end with one)
    Chunk back(DIM_OVERWORLD, 2, -3);
    check(decodeChunk(back, r1.data(), r1.size()) && !back.hasDens(60 >> 4) && back.get(4, 60, 4) == stone, "a Classic chunk writes no land and reads none");
    const u32 h0 = chunkHash(plain);
    check(chunkHash(plain) == h0, "a Classic chunk's hash is steady");
    Chunk hc2(DIM_OVERWORLD, 2, -3);
    for (int x = 0; x < 16; x++) for (int z = 0; z < 16; z++) hc2.set(x, 60, z, stone);
    hc2.setDens(9, 60, 9, -40);
    const u32 hc = chunkHash(hc2); hc2.setDens(9, 60, 9, -99);
    check(chunkHash(hc2) != hc, "one cell's land changed, its blocks the same: the chunk's hash differs (a guest asks for it again)");
    // an unknown letter after 'D' (a later version's) is skipped
    std::vector<u8> raw; { u32 rs = rec[4] | rec[5] << 8 | rec[6] << 16 | (u32)rec[7] << 24; zDecompress(rec.data() + 8, rec.size() - 8, raw, rs); }
    raw.push_back('Q'); raw.push_back(1); raw.push_back(2);
    auto z = zCompress(raw.data(), raw.size(), 6);
    std::vector<u8> rec2 = {'D', 'Q', 'C', '1'}; const u32 rs2 = (u32)raw.size(); for (int b = 0; b < 4; b++) rec2.push_back((u8)(rs2 >> (b * 8)));
    rec2.insert(rec2.end(), z.begin(), z.end());
    Chunk e(DIM_OVERWORLD, 2, -3);
    check(decodeChunk(e, rec2.data(), rec2.size()) && e.dens(3, 63, 3) == LAND_CUBE, "a record with something newer after the land still reads");
  }

  printf("\n%d passed, %d failed\n", passes, fails);
  return fails;
}
