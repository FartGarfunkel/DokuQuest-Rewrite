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
#include "gen/structures.h"
#include "gen/structures_api.h"
#include <cstring>
#include <cstdio>
#include <cmath>
#include <set>
#include <map>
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
    c.setDens(3, 70, 4, 20);
    check(c.dens(3, 70, 4) == 20 && c.hasDens(70 >> 4) && c.dens(4, 70, 4) == LAND_OPEN, "setDens then dens round-trips (others stay open)");
    c.compact();
    check(c.dens(3, 70, 4) == 20, "compacting an all-air section keeps its land data");
    c.setDens(3, 70, 4, -20);
    check(c.dens(3, 70, 4) == LAND_OPEN, "an air cell never reads as land, whatever is stored (read through its block)");
    c.set(3, 70, 4, reg().blockId("stone"));
    check(c.dens(3, 70, 4) == -20, "...and stone there reads what's stored");
    c.set(3, 71, 4, reg().blockId("stone"));
    check(c.dens(3, 71, 4) == LAND_IN, "stone with an open value stored reads half a block in");
    c.set(3, 70, 4, AIR); c.set(3, 71, 4, AIR);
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
    w.setDens(15, cy, 15, 40);
    auto d = w.drainDirtySections();
    std::set<std::tuple<int, int, int>> got; for (auto& k : d) got.insert({k.cx, k.sy, k.cz});
    const int sy = (cy & 255) >> 4;
    bool all8 = true; for (int a = 0; a < 2; a++) for (int b = 0; b < 2; b++) for (int e = 0; e < 2; e++) all8 = all8 && got.count({a, sy + b, e});
    check(all8 && got.size() == 8, "a land edit at a section corner remeshes all eight sections round it (" + std::to_string(got.size()) + ")");
    check(w.getDens(15, cy, 15) == 40, "World::setDens / getDens round-trip");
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

  printf("[smooth generation]\n");
  {   // gen/land_density.h: every band's chunks come with their land; buildings and dungeons are cubes to it
    auto sl = makeLevel("SmoothGen", true, pool, bus);
    auto cl = makeLevel("ClassicGen", false, pool, bus);
    // what's stored agrees with the blocks (no stored value contradicts its cell), and there is land
    auto audit = [&](const Chunk& c, int& land, int& bad, int& cubes, int& cobbleNotCube) {
      const BlockId cobble = reg().blockId("cobblestone");
      for (int sy = 0; sy < SECS; sy++) {
        const i8* d = c.densSection(sy);
        for (int i = 0; i < 4096; i++) {
          const int x = i & 15, z = (i >> 4) & 15, y = sy * 16 + (i >> 8);
          const BlockId id = c.get(x, y, z);
          const i8 raw = d ? d[i] : 0;
          const bool cube = landCubeBlock(id, c.getCarve(x, y, z));
          if (id == cobble && raw != LAND_CUBE) cobbleNotCube++;
          if (!d || raw == 0) { if (cube) cubes++; continue; }   // (0: nothing stored, read through the block)
          if (cube) { cubes++; if (raw != LAND_CUBE) bad++; }
          else if (landBlock(id)) { if (raw == LAND_CUBE) cubes++; else if (raw < 0) land++; else bad++; }
          else if (raw < 0) bad++;
        }
      }
    };
    struct Band { const char* name; int dim, cx, cz; };
    const StructurePlan* vil = locateStructure(*sl->gen, DIM_OVERWORLD, "village", 0, 0, 24);
    std::vector<Band> bands = {{"the Overworld", DIM_OVERWORLD, 0, 0}, {"the Skylands", DIM_SKYLANDS, 3, 2}, {"the Nether", DIM_NETHER, 1, 1}, {"the End", DIM_END, 0, 0}};
    if (vil) bands.push_back({"a village", DIM_OVERWORLD, vil->cx >> 4, vil->cz >> 4});
    if (sl->gen->forDim(DIM_UNDER1)) bands.push_back({"the Underworld", DIM_UNDER1, 0, 0});
    else printf("     (this world has no Underworld band: layout %d)\n", sl->info.layout);
    check(vil != nullptr, "a village to look at");
    {   // the Skylands are mostly sky: an isle to look at
      DimGenerator* g = sl->gen->forDim(DIM_SKYLANDS);
      int best = -1, bx = 0, bz = 0; std::map<std::string, int> keys;
      for (int cx = -12; cx <= 12 && g; cx += 3) for (int cz = -12; cz <= 12; cz += 3) {
        Chunk c(DIM_SKYLANDS, cx, cz); g->generateChunk(c);
        int n = 0; std::map<std::string, int> k;
        for (int y = 0; y < DIM_H; y++) for (int z = 0; z < 16; z++) for (int x = 0; x < 16; x++) if (BlockId id = c.get(x, y, z); id && reg().tSolid[id]) { n++; k[reg().block(id).key + (landBlock(id) ? "" : "(not ground)")]++; }
        if (n > best) { best = n; bx = cx; bz = cz; keys = k; }
      }
      std::string ks; for (auto& [k, n] : keys) if (n > 40) ks += " " + k + "=" + std::to_string(n);
      printf("     (the Skylands' fullest chunk %d,%d: %d solid:%s)\n", bx, bz, best, ks.c_str());
      bands[1].cx = bx; bands[1].cz = bz;
    }
    for (auto& b : bands) {
      DimGenerator* g = sl->gen->forDim(b.dim);
      if (!g) { check(false, std::string(b.name) + ": has a generator"); continue; }
      int land = 0, bad = 0, cubes = 0, cobble = 0, landAll = 0, solidAll = 0, notGround = 0;
      std::map<std::string, int> other;
      for (int dx = 0; dx < 2; dx++) for (int dz = 0; dz < 2; dz++) {
        Chunk c(b.dim, b.cx + dx, b.cz + dz); g->generateChunk(c);
        int l = 0; audit(c, l, bad, cubes, cobble); landAll += l;
        for (int y = 0; y < DIM_H; y++) for (int z = 0; z < 16; z++) for (int x = 0; x < 16; x++)
          if (BlockId id = c.get(x, y, z); id && reg().tSolid[id] && reg().tRender[id] == (u8)Render::Cube && !reg().tLeaves[id]) {
            solidAll++; if (!landBlock(id)) { notGround++; other[reg().block(id).key]++; }
          }
      }
      land = landAll;
      std::string os; for (auto& [k, n] : other) if (n > solidAll / 50) os += " " + k + "=" + std::to_string(n);
      if (std::string(b.name) != "a village")
        check(notGround * 10 < solidAll, strFormat("%s: its natural blocks are ground (%d of %d solid cubes are not:%s)", b.name, notGround, solidAll, os.c_str()));
      check(land > 200 && bad == 0, strFormat("%s: its chunks come with land (%d land cells), none contradicting its blocks (%d)", b.name, land, bad));
      if (std::string(b.name) == "a village") check(cubes > 50 && cobble == 0, strFormat("a village's blocks are cubes to the land (%d), its cobblestone too (%d not)", cubes, cobble));
    }
    {
      Chunk a(DIM_OVERWORLD, 5, -7), b(DIM_OVERWORLD, 5, -7);
      sl->gen->forDim(DIM_OVERWORLD)->generateChunk(a); sl->gen->forDim(DIM_OVERWORLD)->generateChunk(b);
      bool same = true;
      for (int sy = 0; sy < SECS && same; sy++) {
        const i8* da = a.densSection(sy); const i8* db = b.densSection(sy);
        if (!da != !db) same = false; else if (da && std::memcmp(da, db, 4096) != 0) same = false;
      }
      check(same, "the same chunk made twice has the same land (a guest makes it as the host did)");
      Chunk c(DIM_OVERWORLD, 5, -7); cl->gen->forDim(DIM_OVERWORLD)->generateChunk(c);
      bool none = true; for (int sy = 0; sy < SECS; sy++) none = none && !c.hasDens(sy);
      check(none, "a Classic world's chunks have no land data");
      int secsWith = 0; for (int sy = 0; sy < SECS; sy++) secsWith += a.hasDens(sy);
      check(secsWith > 0 && secsWith <= 10, strFormat("land data only near the land's surface (%d of 16 sections)", secsWith));
    }
    sl->close(); cl->close();
  }

  printf("[each band's own shape]\n");
  {   // a gentle slope is a ramp, not a step: along a row of columns whose top rises one block between two flats, the
      // land's height (where the distance crosses 0 going up from the top land cell) climbs in small even steps
    auto sl = makeLevel("SmoothShape", true, pool, bus);
    auto heightAt = [](const Chunk& c, int x, int z, int& top, float& h) {
      for (int y = DIM_H - 2; y >= 1; y--) {
        const i8 a = c.dens(x, y, z), up = c.dens(x, y + 1, z);
        if (landInside(a) && up > 0) {
          if (reg().tLiquid[c.get(x, y + 1, z)]) return false;   // (under water: the sea floor isn't this check's)
          const float fa = std::clamp(landDecode(a), -1.f, 1.f), fb = std::clamp(landDecode(up), -1.f, 1.f);
          top = y; h = y + 0.5f + fa / (fa - fb); return true;
        }
        if (a == LAND_CUBE) return false;
      }
      return false;
    };
    int runs = 0, smooth = 0; float worst = 0;
    DimGenerator* g = sl->gen->forDim(DIM_OVERWORLD);
    for (int cx = -4; cx < 4 && runs < 60; cx++) for (int cz = -4; cz < 4 && runs < 60; cz++) {
      Chunk c(DIM_OVERWORLD, cx, cz); g->generateChunk(c);
      for (int z = 0; z < 16; z++) for (int x0 = 0; x0 + 12 <= 16; x0 += 4) {
        int T[12]; float H[12]; bool ok = true;
        for (int i = 0; i < 12 && ok; i++) ok = heightAt(c, x0 + i, z, T[i], H[i]);
        if (!ok || T[11] - T[0] != 1) continue;
        bool mono = true; int stepAt = -1;
        for (int i = 1; i < 12; i++) { if (T[i] < T[i - 1]) mono = false; if (T[i] != T[i - 1]) stepAt = i; }
        if (!mono || stepAt < 4 || stepAt > 8) continue;   // (a flat each side of the one-block rise)
        runs++;
        float big = 0; for (int i = 1; i < 12; i++) big = std::max(big, std::fabs(H[i] - H[i - 1]));
        worst = std::max(worst, big);
        if (big <= 0.3f) smooth++;
      }
    }
    // (the estimate from the blocks alone climbs about a third a column at the rise: 18%% of these pass; a real step is a
    // whole block)
    check(runs >= 10 && smooth * 10 >= runs * 7 && worst < 0.5f, strFormat("a gentle slope is a ramp, not a step: %d of %d one-block rises climb by 0.3 a column at most, none by half a block (worst %.2f)", smooth, runs, worst));
    // each band's shape agrees with its blocks: few surface cells had to be forced to their block's side (stored ±1)
    struct B2 { const char* name; int dim, cx, cz; };
    for (const B2& bd : {B2{"the Overworld", DIM_OVERWORLD, 0, 0}, B2{"the Skylands", DIM_SKYLANDS, -6, -6}, B2{"the End's outer islands", DIM_END, 70, 0}}) {
      DimGenerator* gg = sl->gen->forDim(bd.dim);
      int stored = 0, forced = 0;
      for (int dx = 0; dx < 3 && gg; dx++) for (int dz = 0; dz < 3; dz++) {
        Chunk c(bd.dim, bd.cx + dx, bd.cz + dz); gg->generateChunk(c);
        for (int sy = 0; sy < SECS; sy++) if (const i8* d = c.densSection(sy)) for (int i = 0; i < 4096; i++)
          if (d[i] != 0 && d[i] != LAND_CUBE) { stored++; if (d[i] == 1 || d[i] == -1) forced++; }
      }
      check(stored > 300 && forced * 4 < stored, strFormat("%s: its own shape fits its blocks (%d of %d surface cells forced)", bd.name, forced, stored));
    }
    sl->close();
  }

  if (const char* pr = std::getenv("DQ_LAND_PROBE")) {   // (debugging: what a chunk's cells are, by block)
    int dim = DIM_END, cx = 0, cz = 0; std::sscanf(pr, "%d,%d,%d", &dim, &cx, &cz);
    auto sl = makeLevel("Probe", true, pool, bus);
    Chunk c(dim, cx, cz); sl->gen->forDim(dim)->generateChunk(c);
    std::map<std::string, std::array<int, 4>> k;   // land, cube, open, stored
    for (int y = 0; y < DIM_H; y++) for (int z = 0; z < 16; z++) for (int x = 0; x < 16; x++) {
      const BlockId id = c.get(x, y, z); if (!id) continue;
      const i8 d = c.dens(x, y, z);
      auto& a = k[reg().block(id).key]; a[landInside(d) ? 0 : d == LAND_CUBE ? 1 : 2]++; a[3] += c.densSection(y >> 4) && c.densSection(y >> 4)[secIdx(x, y & 15, z)] != 0;
    }
    for (auto& [n, a] : k) if (a[0] + a[1] + a[2] > 20) printf("  %-28s land %6d cube %6d open %6d stored %6d\n", n.c_str(), a[0], a[1], a[2], a[3]);
    sl->close();
  }
  printf("\n%d passed, %d failed\n", passes, fails);
  return fails;
}
