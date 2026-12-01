// tools/test_smooth.cpp — headless checks for Smooth land worlds: the world option, the land's cell data (world/land.h),
// saving and sending it, generating it in every band, and the gameplay on it. Run: build/test_smooth (exit code = failures)
#include "core/init.h"
#include "sim/chest_work.h"
#include "core/registry.h"
#include "sim/level.h"
#include "sim/gameplay.h"
#include "sim/minecart.h"
#include "sim/rope_swing.h"
#include "sim/creature.h"
#include "sim/ragdoll.h"
#include "sim/rules.h"
#include "sim/events.h"
#include "common/threadpool.h"
#include "world/world.h"
#include "world/dims.h"
#include "gen/generator.h"
#include "world/land.h"
#include "world/chunk.h"
#include "sim/land_physics.h"
#include "sim/physics.h"
#include "sim/controller.h"
#include "world/placement.h"
#include "world/shapes.h"
namespace dq { float npcStandAt(const World& w, int x, int y, int z, float bodyW, float bodyH); }   // (sim/villagers_internal.h: its header clashes with gameplay.h's)
#include "sim/player.h"
#include <functional>
#include "net/protocol.h"
#include "common/fs.h"
#include "gen/structures.h"
#include "gen/structures_api.h"
#include "gen/overworld.h"
#include "gen/trees.h"
#include <cstring>
#include <cstdio>
#include <cmath>
#include <set>
#include <map>
#include <thread>
#include <array>
#include <random>
#include <tuple>

using namespace dq;
namespace dq { bool grappleLodge(Level& lv, Player& p, const json& stack, int hx, int hy, int hz, ivec3 n); }   // (sim/camping.h: its header clashes here)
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
  // the wire changed (blk entries [x,y,z,"p",rec] and [x,y,z,"d",dens], land with a block change, terrain 27's trees, new
  // blocks): a game from before (protocol 3, alpha.41) would read "p" and "d" as attachments and wipe the cell's, so the
  // host must turn it away with the version message, as it does any other
  check(net::PROTO > 3, "a game from before Smooth land (protocol 3) is told it's a different version, not let in (protocol " + std::to_string(net::PROTO) + ")");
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
          else if (raw < 0 && !(landSeated(id) && raw != LAND_CUBE)) bad++;   // (a plant or a cover may hold land: it lies on its top)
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
      if (std::string(b.name) == "a village") {   // but the ground it lays (its levelled grass and dirt, its paths and farm plots) is land
        int soil = 0, soilCube = 0; std::map<std::string, int> sc;
        for (int dx = 0; dx < 2; dx++) for (int dz = 0; dz < 2; dz++) {
          Chunk c(b.dim, b.cx + dx, b.cz + dz); g->generateChunk(c);
          for (int y = 0; y < DIM_H; y++) for (int z = 0; z < 16; z++) for (int x = 0; x < 16; x++) {
            const BlockId id = c.get(x, y, z); if (!id || !landSoil(id)) continue;
            const bool airAbove = y + 1 < DIM_H && !reg().tSolid[c.get(x, y + 1, z)];
            if (!airAbove) continue;
            soil++; if (c.dens(x, y, z) == LAND_CUBE) { soilCube++; sc[reg().block(id).key]++; }
          }
        }
        std::string s2; for (auto& [k, n] : sc) s2 += " " + k + "=" + std::to_string(n);
        check(soil > 50 && soilCube == 0, strFormat("  a village's ground is land: its grass, paths and farm plots (%d of %d top soil cells are cubes:%s)", soilCube, soil, s2.c_str()));
      }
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

  printf("[walking on land]\n");
  {   // sim/land_physics.h: you stand on the land as it's drawn, walk up its slopes without jumping, and it stops you
    auto sl = makeLevel("SmoothWalk", true, pool, bus);
    World& w = sl->world();
    const int B = dimBase(DIM_OVERWORLD) + 200;   // our own ground, high over the generated land
    for (int i = 0; i < 3000 && !(w.chunk(DIM_OVERWORLD, -3, -3) && w.chunk(DIM_OVERWORLD, 2, 2)); i++) {
      w.stream({{vec3(0, B, 0), 3, false}}, 20); std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    const BlockId stone = reg().blockId("stone"), soul = reg().blockId("soul_sand");
    // land from a height function over the test area (signed distance: up the column)
    auto ground = [&](const std::function<float(float, float)>& h) {
      for (int x = -40; x < 24; x++) for (int z = -40; z < 24; z++) for (int y = B - 6; y < B + 20; y++) {
        const float s = (y + 0.5f) - h(x + 0.5f, z + 0.5f);
        w.setBlock(x, y, z, s < 0 ? stone : AIR, 0, SetFlags::NoRemesh | SetFlags::NoNotify);
        w.setDens(x, y, z, landEncode(s), SetFlags::NoRemesh | SetFlags::NoNotify);
      }
    };
    auto spawn = [&](vec3 at) {
      for (auto& e : sl->entities()) if (dynamic_cast<Player*>(e.get())) e->removed = true;
      auto p = std::make_unique<Player>(); p->name = "Walker"; p->pos = at; p->yaw = 0; p->pitch = 0;
      Player* P = static_cast<Player*>(sl->spawn(std::move(p)));
      return P;
    };
    auto walk = [&](Player* P, float secs, float mz, int* airTicks = nullptr) {
      int air = 0, worst = 0;
      for (float t = 0; t < secs; t += 1 / 60.f) {
        PlayerInput in; in.mz = mz; P->move(w, in, 1 / 60.f, MoveOpts{});
        air = P->onGround ? 0 : air + 1; worst = std::max(worst, air);
      }
      if (airTicks) *airTicks = worst;
    };
    // a slope up one block in three, rising toward -z (where yaw 0 looks)
    auto slope = [&](float x, float z) { return (float)B + std::max(0.f, -z) / 3.f; };
    ground(slope);
    Player* P = spawn(vec3(4.5f, slope(4.5f, 3.5f) + 0.02f, 3.5f));
    walk(P, 0.5f, 0);
    check(std::fabs(P->pos.y - slope(P->pos.x, P->pos.z)) < 0.05f, strFormat("you stand on the land's surface (%.3f over it)", P->pos.y - slope(P->pos.x, P->pos.z)));
    const float y0 = P->pos.y; int air = 0;
    walk(P, 3.f, -1.f, &air);
    check(P->pos.y - y0 >= 0.8f && air <= 6, strFormat("you walk up a slope of one in three without jumping (%.2f up, at most %d ticks off the ground)", P->pos.y - y0, air));
    check(std::fabs(P->pos.y - slope(P->pos.x, P->pos.z)) < 0.05f, strFormat("...on its surface all the way (%.3f over it at the top)", P->pos.y - slope(P->pos.x, P->pos.z)));
    check(std::fabs(landSurfaceBelow(w, P->pos.x, P->pos.y + 0.5f, P->pos.z) - slope(P->pos.x, P->pos.z)) < 0.02f, "landSurfaceBelow finds the drawn surface under you");

    // falling fast onto the land (off a cliff, from a jump): you land on it, not through it (a step's search for the floor
    // began at its end, so a fall faster than about three blocks a second passed the land's top between two steps)
    {
      auto flat0 = [&](float, float) { return (float)B; };
      ground(flat0);
      for (float v : {-6.f, -12.f, -25.f}) {
        Player* F = spawn(vec3(4.5f, B + 3.f, 3.5f)); F->vel.y = v;
        walk(F, 1.f, 0);
        check(F->onGround && std::fabs(F->pos.y - B) < 0.05f, strFormat("falling at %.0f blocks a second onto the land, you land on it (%.3f from its top)", -v, F->pos.y - B));
      }
    }
    // a gentle bump 0.3 high across the way: you go over it at your pace
    auto flat = [&](float, float) { return (float)B; };
    auto bump = [&](float x, float z) { const float d = std::hypot(x - 4.5f, z + 6.f); return (float)B + (d < 2.5f ? 0.15f * (1 + std::cos(d / 2.5f * 3.14159f)) : 0.f); };
    ground(flat); P = spawn(vec3(4.5f, B + 0.02f, 3.5f)); walk(P, 0.3f, 0);
    float z0 = P->pos.z; walk(P, 1.5f, -1.f); const float flatGo = z0 - P->pos.z;
    ground(bump); P = spawn(vec3(4.5f, B + 0.02f, 3.5f)); walk(P, 0.3f, 0);
    z0 = P->pos.z; walk(P, 1.5f, -1.f); const float bumpGo = z0 - P->pos.z;
    check(bumpGo >= flatGo * 0.9f, strFormat("no snag on a gentle bump (%.2f blocks against %.2f on the flat)", bumpGo, flatGo));

    // a snow layer on land whose top is 0.3 under its cell's floor: drawn on the land (render/mesher.cpp), so it is walked
    // on there too, not as a ledge at the cell's floor
    {
      auto low = [&](float, float) { return (float)B - 0.3f; };
      ground(low);
      const BlockId snow = reg().blockId("snow_layer");
      for (int x = 3; x <= 5; x++) { w.setBlock(x, B, 3, snow, 0); w.setDens(x, B, 3, landEncode(0.8f)); }
      P = spawn(vec3(4.5f, B + 0.6f, 3.5f)); walk(P, 1.f, 0);
      check(P->onGround && P->pos.y < B - 0.05f && P->pos.y > B - 0.3f, strFormat("a snow layer on land is stood on where it's drawn, on the land (%.3f from its cell's floor; the land at -0.300)", P->pos.y - B));
      for (int x = 3; x <= 5; x++) w.setBlock(x, B, 3, AIR, 0);
    }
    // something lying on land whose top is under its cell's top (an item, a small creature) is lit by the open cell over
    // the land, not the land cell its middle is in (that one's dark: the lit things drawn black on a third of a slope)
    {
      auto low = [&](float, float) { return (float)B - 0.3f; };
      ground(low);
      const ivec3 c = lightCellOf(w, vec3(4.5f, B - 0.3f + 0.2f, 3.5f)), flat = lightCellOf(w, vec3(4.5f, B + 0.5f, 3.5f));
      check(c == ivec3(4, B, 3) && flat == ivec3(4, B, 3), strFormat("an item on land under its cell's top takes its light from the open cell over the land (y %d, the land cell %d)", c.y - B, -1));
    }
    // a cliff of 70 degrees ahead: it stops you
    auto cliff = [&](float x, float z) { return (float)B + (z < -2.f ? std::min(8.f, (-2.f - z) * 2.75f) : 0.f); };
    ground(cliff); P = spawn(vec3(4.5f, B + 0.02f, 3.5f)); walk(P, 0.3f, 0);
    walk(P, 3.f, -1.f);
    check(P->pos.z > -2.6f && P->pos.y < B + 1.f, strFormat("a steep cliff stops you (you got to z %.2f, %.2f up)", P->pos.z, P->pos.y - B));

    // a shaft one block across, dug down four: you drop into it
    ground(flat);
    for (int y = B - 4; y < B; y++) { w.setBlock(4, y, -6, AIR, 0, SetFlags::NoRemesh); w.setDens(4, y, -6, LAND_OPEN_FAR, SetFlags::NoRemesh); }
    P = spawn(vec3(4.5f, B + 0.5f, -5.5f));
    for (int i = 0; i < 120; i++) P->move(w, PlayerInput{}, 1 / 60.f, MoveOpts{});
    check(P->pos.y < B - 3.f, strFormat("a shaft a block across is wide enough to drop into (you're %.2f down)", B - P->pos.y));

    // the block you stand on is the land's under you, even when the land's top rises inside the cell over it
    ground(flat);
    w.setBlock(2, B - 1, 2, soul, 0, SetFlags::NoRemesh); w.setDens(2, B - 1, 2, landEncode(-0.9f), SetFlags::NoRemesh);   // (its top 0.4 over the cell)
    w.setDens(2, B, 2, landEncode(0.1f), SetFlags::NoRemesh);
    ivec3 gc; const BlockId under = groundUnder(w, vec3(2.5f, B + 0.4f, 2.5f), &gc);
    check(under == soul && gc == ivec3(2, B - 1, 2), "the ground under you is the land's (soul sand, its top risen into the cell over it)");

    // a creature walks up the slope too
    ground(slope);
    vec3 cp(10.5f, slope(10.5f, 2.5f) + 0.02f, 2.5f); const float cy0 = cp.y;
    for (int i = 0; i < 90; i++) moveBox(w, cp, 0.45f, 1.3f, vec3(0, -0.05f, -0.09f), 0.6f, true);
    check(cp.y - cy0 > 1.5f && std::fabs(cp.y - slope(cp.x, cp.z)) < 0.1f, strFormat("a creature walks up the slope on its surface (%.2f up, %.3f over it)", cp.y - cy0, cp.y - slope(cp.x, cp.z)));

    printf("[aiming at land]\n");
    {   // the crosshair finds the land where it's drawn; townsfolk stand on it
      ground(slope);
      const vec3 aim(6.3f, slope(6.3f, -7.4f), -7.4f);
      const glm::dvec3 eye(6.3, aim.y + 3.0, -4.4);
      const vec3 dir = glm::normalize(aim - vec3(eye));
      const RayHit hh = raycastBlocks(w, eye, dir, 8.f);
      // (the cells keep their distance to 1/16 of a block; along a slanting ray that's a few hundredths)
      check(hh.hit && glm::distance(hh.point, aim) < 0.08f, strFormat("a ray at the slope hits its surface (%.3f off)", hh.hit ? glm::distance(hh.point, aim) : -1.f));
      check(hh.hit && landInside(w.getDens(hh.block.x, hh.block.y, hh.block.z)) && std::fabs(hh.block.y + 0.5f - hh.point.y) < 1.1f,
            strFormat("...and names the land cell under it (%d %d %d)", hh.block.x, hh.block.y, hh.block.z));
      {   // looking down at the slope, the block you dig or build on is the one under the crosshair, not the one beside it
          // whose middle happens to be nearer the point you look at (the owner: "doesn't line up where I'm aiming")
        int n = 0, off = 0; std::string eg;
        for (float ax = 2.1f; ax < 13.f; ax += 0.37f) for (float az = -8.8f; az < -6.f; az += 0.53f) {
          const vec3 a(ax, slope(ax, az), az); const glm::dvec3 e(ax, a.y + 3.0, az + 0.3);
          const RayHit r = raycastBlocks(w, e, glm::normalize(a - vec3(e)), 6.f);
          if (!r.hit) continue;
          n++;
          if (r.block.x != (int)std::floor(r.point.x) || r.block.z != (int)std::floor(r.point.z)) { off++; if (eg.empty()) eg = strFormat(" (at %.2f %.2f: named %d %d)", r.point.x, r.point.z, r.block.x, r.block.z); }
        }
        check(n > 50 && off == 0, strFormat("looking down at a slope names the block under the crosshair (%d of %d beside it%s)", off, n, eg.c_str()));
      }
      check(hh.surfNormal.y > 0.9f && hh.surfNormal.z > 0.2f && hh.normal == ivec3(0, 1, 0),strFormat("...with the slope's own normal (%.2f %.2f %.2f) and the nearest face's (up)", hh.surfNormal.x, hh.surfNormal.y, hh.surfNormal.z));
      // just over the land, inside the top land cell's box: no hit there (the land is lower than its cell)
      const float hs = slope(10.5f, -9.0f);   // (the land's top at the middle of a cell whose box reaches over it)
      const int cyTop = (int)std::floor(hs - 0.5f);
      const glm::dvec3 o2(9.0, hs + 0.08, -9.0);
      const RayHit h2 = raycastBlocks(w, o2, vec3(1, 0, 0), 2.5f);
      check(!h2.hit || h2.dist > 1.0f, strFormat("a ray skimming just over the land isn't stopped by its cells' boxes (%s at %.2f; top cell %d)", h2.hit ? "hit" : "no hit", h2.dist, cyTop));
      // a townsperson's footing on the slope is its surface
      const int sx = 3, sz = -9; const float want = slope(sx + 0.5f, sz + 0.5f);
      const float f = npcStandAt(w, sx, (int)std::floor(want + 0.5f), sz, 0.3f, 1.8f);
      check(std::fabs(f - want) < 0.05f, strFormat("a townsperson stands on the slope's surface (%.3f, the land %.3f)", f, want));
      {   // a thing standing on the land in a cell the land's top crosses (a torch on the slope): aimed at, it's the thing,
          // not the land behind it in that cell (the land had always won there: things lying on the land were hard to aim at)
        const BlockId torch = reg().blockId("torch");
        int tested = 0, met = 0; std::string eg;
        for (int cx = 3; cx <= 11 && tested < 6; cx += 2) for (int cz = -9; cz <= -6 && tested < 6; cz++) {
          const float sf = slope(cx + 0.5f, cz + 0.5f); const int cy = (int)std::floor(sf);
          if (sf - cy < 0.1f || sf - cy > 0.45f || landInside(w.getDens(cx, cy, cz))) continue;
          w.setBlock(cx, cy, cz, torch, 0, SetFlags::NoRemesh | SetFlags::NoNotify);
          const vec3 at(cx + 0.5f, cy + 0.55f, cz + 0.5f);
          const glm::dvec3 e(cx + 0.5, cy + 2.2, cz + 2.0);
          const RayHit r = raycastBlocks(w, e, glm::normalize(at - vec3(e)), 6.f);
          tested++;
          if (r.hit && r.block == ivec3(cx, cy, cz) && r.id == torch) met++;
          else if (eg.empty()) eg = strFormat(" (at %d %d %d: %s %d %d %d)", cx, cy, cz, r.hit ? "hit" : "no hit", r.block.x, r.block.y, r.block.z);
          w.setBlock(cx, cy, cz, AIR, 0, SetFlags::NoRemesh | SetFlags::NoNotify);
        }
        check(tested >= 3 && met == tested, strFormat("a torch standing on the slope where the land's top crosses its cell is aimed at, not the land (%d of %d%s)", met, tested, eg.c_str()));
      }
      {   // a body falls onto the land and lies on it (the land is no box: bodies measured only against the blocks fell
          // through it, out of the caves)
        Creature* c = spawnCreature(*sl, REALM_MAIN, "pig", vec3(8.5f, slope(8.5f, -6.5f) + 1.2f, -6.5f));
        Ragdoll rd;
        if (c && ragdollFromCreature(*c, rd)) {
          c->removed = true;
          for (int i = 0; i < 60 * 8 && !rd.frozen; i++) rd.step(w, 1.f / 60);
          const float low = rd.origin.y + rd.lowest(), land = slope(rd.origin.x, rd.origin.z);
          check(low > land - 0.35f && low < land + 0.6f, strFormat("a body falls onto the slope and lies on it (its lowest %.2f, the land %.2f)", low, land));
        } else check(false, "a body falls onto the slope and lies on it (no ragdoll made)");
      }
      {   // a thing dropped a little downhill of you on the slope is picked up as you stand beside it
        Player* Q = spawn(vec3(6.5f, slope(6.5f, -6.5f) + 0.02f, -6.5f));
        for (auto& e : sl->entities()) if (e->type == "item") e->removed = true;
        Entity* it = dropItem(*sl, Q->realm, ItemStack("iron_sword", 1), vec3(6.5f, slope(6.5f, -5.6f) + 0.05f, -5.6f), false, 0.f, nullptr, 0.01f);
        for (int i = 0; i < 90 && it && !it->removed; i++) { sl->tick(1 / 60.0); Q->vel = vec3(0); }
        int swords = 0; for (auto& st : Q->inv) if (st.id == "iron_sword") swords += st.n;
        check(swords == 1, strFormat("a sword lying a little downhill of you on the slope is picked up (%d in the bag)", swords));
      }
    }

    printf("[digging and placing]\n");
    {   // dig: a hollow about a block across; put ground back: into the land, or as a cube (the placing-mode key, held ground)
      ground(flat);
      const BlockId dirt = reg().blockId("dirt"), planks = reg().blockId("planks");
      const float before = landSurfaceBelow(w, 6.5f, B + 1.f, 6.5f);
      w.setBlock(6, B - 1, 6, AIR, 0, SetFlags::Urgent);   // (as breaking it does)
      const float after = landSurfaceBelow(w, 6.5f, B + 1.f, 6.5f);
      check(w.getDens(6, B - 1, 6) > 0 && before - after >= 0.6f, strFormat("digging a land cell leaves a hollow (the land %.2f lower at its middle)", before - after));
      for (int y = B - 4; y < B; y++) w.setBlock(12, y, 12, AIR, 0, SetFlags::Urgent);
      Player* D = spawn(vec3(12.5f, B + 0.5f, 12.5f));
      for (int i = 0; i < 120; i++) D->move(w, PlayerInput{}, 1 / 60.f, MoveOpts{});
      check(D->pos.y < B - 3.f, strFormat("a shaft dug straight down is wide enough to drop into (%.2f down)", B - D->pos.y));
      // a pit one deep: dirt put in it as land comes up level with the land round it
      ground(flat);
      w.setBlock(4, B - 1, 4, AIR, 0, SetFlags::Urgent);
      Player* Q = spawn(vec3(4.5f, B + 0.02f, 7.5f));
      PlayerController pc(*sl, *Q);
      auto putAt = [&](int x, int y, int z, const char* item) {   // aimed at the top of the cell under (x, y, z)
        Q->inv[0] = ItemStack(item, 4); Q->selected = 0;
        pc.target = RayHit{}; pc.target.hit = true; pc.target.block = ivec3(x, y - 1, z); pc.target.normal = ivec3(0, 1, 0);
        pc.target.id = w.getBlock(x, y - 1, z); pc.target.point = vec3(x + 0.5f, (float)y, z + 0.5f);
        pc.use(false, PlayerInput{});
      };
      putAt(4, B - 1, 4, "dirt");
      const float mid = landSurfaceBelow(w, 4.5f, B + 1.f, 4.5f), side = landSurfaceBelow(w, 6.5f, B + 1.f, 4.5f);
      check(w.getBlock(4, B - 1, 4) == dirt && landInside(w.getDens(4, B - 1, 4)) && std::fabs(mid - side) < 0.2f,
            strFormat("dirt put in a pit goes into the land: level with it (%.2f against %.2f)", mid, side));
      // the placing-mode key with ground in hand: cubes
      Q->inv[0] = ItemStack("dirt", 4); Q->selected = 0;
      PlayerInput tog; tog.place = true; pc.update(1 / 60.f, tog);
      check(Q->landCubes && pc.placeMode == 0, "the placing-mode key with ground in hand switches to placing it as cubes");
      putAt(8, B, 4, "dirt");
      check(w.getBlock(8, B, 4) == dirt && w.getDens(8, B, 4) == LAND_CUBE, "...and dirt goes down as an exact cube");
      json pj = Q->save(); Player Q2; Q2.load(pj);
      check(Q2.landCubes, "...a choice kept with the player");
      pc.update(1 / 60.f, tog);
      check(!Q->landCubes, "the key again: back into the land");
      Q->inv[0] = ItemStack("planks", 4); Q->selected = 0;
      pc.update(1 / 60.f, tog);
      check(!Q->landCubes && pc.placeMode == 1, "with planks in hand the key is the slabs-and-stairs mode, as ever");
      pc.update(1 / 60.f, tog);
      putAt(9, B, 4, "planks");
      check(w.getBlock(9, B, 4) == planks && w.getDens(9, B, 4) == LAND_CUBE, "planks are always a cube");
    }

    printf("[things sit on the land]\n");
    {   // set down on a Smooth world's slope: on its surface; small things lean with it
      ground(slope);
      Player* Q = spawn(vec3(4.5f, slope(4.5f, 2.5f) + 0.02f, 2.5f));
      PlayerController pc(*sl, *Q);
      auto setOnLand = [&](float px, float pz, const char* item) {   // aimed at the land's surface at (px, pz)
        Q->inv[0] = ItemStack(item, 4); Q->selected = 0; Q->yaw = 0;
        const float h = slope(px, pz);
        const glm::dvec3 eye(px, h + 2.0, pz + 1.0);
        pc.target = raycastBlocks(w, eye, glm::normalize(vec3(px, h, pz) - vec3(eye)), 5.f);
        pc.use(false, PlayerInput{});
        return pc.target.hit ? pc.target.block + pc.target.normal : ivec3(0);
      };
      const ivec3 bc = setOnLand(6.5f, -7.5f, "oak_bench");
      const PlaceRec* br = w.placeRec(bc.x, bc.y, bc.z);
      const float want = slope(bc.x + 0.5f + (br ? br->dx : 0) / 16.f, bc.z + 0.5f + (br ? br->dz : 0) / 16.f);
      // (seated on the lowest of the land under it, so its downhill side doesn't stand off the ground: never over the land at
      //  its middle, a third of a block under it at most)
      const float base = br ? bc.y + br->dy / 16.f : -1.f;
      check(w.getBlock(bc.x, bc.y, bc.z) == reg().blockId("oak_bench") && br && base <= want + 1.f / 16 && base >= want - 0.34f - 1.f / 16 && br->tiltX == 0 && br->tiltZ == 0,
            strFormat("a bench set on the slope stands on it, level, its downhill side on the ground (base %.3f, land at its middle %.3f)", base, want));
      {   // a torch set on a plank block standing on the land: on the planks' top, not sunk into them toward the land under
          // them (the land search went past the block: the owner's torch half in a plank floor)
        const float px = 2.5f, pz = -5.5f, h = slope(px, pz);
        const int by = (int)std::floor(h) + 1;
        w.setBlock(2, by, -6, reg().blockId("planks"));
        Q->inv[0] = ItemStack("torch", 4); Q->selected = 0;
        const glm::dvec3 eye(px, by + 2.5, pz + 1.0);
        PlayerController pt(*sl, *Q);   // (its own: the bench below is set down by the other at once)
        pt.target = raycastBlocks(w, eye, glm::normalize(vec3(px, by + 1.f, pz) - vec3(eye)), 5.f);
        pt.use(false, PlayerInput{});
        const PlaceRec* tr = w.placeRec(2, by + 1, -6);
        check(w.getBlock(2, by + 1, -6) == reg().blockId("torch") && (!tr || tr->dy >= 0), strFormat("a torch set on a plank block on the land stands on the planks, not sunk into them (%d sixteenths down)", tr ? -tr->dy : 0));
      }
      {   // carts on a rail: looked at from beside, from above, into them, they're what you aim at (a chain used on one joins
          // it; the rail or the floor under it had been taken: "There's no room for it there")
        const BlockId rail = reg().blockId("rail");
        const int ry = (int)std::floor(slope(-26.f, 8.5f)) + 1;
        for (int x = -32; x <= -22; x++) for (int z = 6; z <= 11; z++) for (int y = ry - 3; y < ry + 5; y++) {
          w.setBlock(x, y, z, y < ry ? reg().blockId("stone") : AIR); w.setDens(x, y, z, y < ry ? LAND_CUBE : LAND_OPEN);
        }
        for (int x = -32; x <= -22; x++) w.setBlock(x, ry, 8, rail, 1);
        std::vector<Vehicle*> carts;
        for (int x : {-30, -28, -26}) if (Vehicle* v = placeCart(*sl, Q->realm, "minecart", x, ry, 8, 1)) carts.push_back(v);
        int missed = 0, tried = 0; std::string why;
        for (Vehicle* v : carts) for (int k = 0; k < 6; k++) {
          const vec3 c = v->pos + vec3(0, 0.35f, 0);
          const vec3 from = k < 3 ? c + vec3(0, 1.0f + 0.5f * k, 2.2f) : c + vec3(k == 3 ? 1.6f : -1.6f, k == 5 ? 2.2f : 1.2f, 0.4f);
          Q->pos = from - vec3(0, Q->eye, 0); Q->vel = vec3(0);
          const vec3 d = glm::normalize(c - vec3(0, k == 5 ? 0.25f : 0.f, 0) - from);
          Q->yaw = std::atan2(-d.x, -d.z); Q->pitch = std::asin(d.y);
          PlayerController pk(*sl, *Q); pk.updateTarget();
          tried++;
          if (pk.targetEnt != v->id) { missed++; if (why.size() < 200) why += strFormat(" cart view %d -> %s;", k, pk.targetEnt ? "another" : pk.target.hit ? reg().block(pk.target.id).key.c_str() : "nothing"); }
        }
        check(carts.size() == 3 && missed == 0, strFormat("carts on a rail are what you aim at, from beside, above and into them (%d of %d missed:%s)", missed, tried, why.c_str()));
        if (!carts.empty()) {   // sneak and use a chest on a plain cart: it's set in; with empty hands: up into your arms; carried
                                // and used on the cart: in again
          auto* mc = dynamic_cast<Minecart*>(carts[0]);
          const vec3 c = mc->pos + vec3(0, 0.35f, 0), from = c + vec3(0, 1.5f, 2.2f);
          Q->pos = from - vec3(0, Q->eye, 0); Q->vel = vec3(0);
          const vec3 d = glm::normalize(c - from); Q->yaw = std::atan2(-d.x, -d.z); Q->pitch = std::asin(d.y);
          Q->mode = "survival"; Q->carrying = nullptr;
          PlayerInput sn; sn.sneak = true;
          Q->inv[0] = ItemStack("chest", 2); Q->selected = 0; Q->sneaking = true;
          { PlayerController pk(*sl, *Q); pk.updateTarget(); pk.use(false, sn); }
          const bool in1 = mc->kind == "chest" && Q->inv[0].n == 1;
          Q->inv[0].clear();
          { PlayerController pk(*sl, *Q); pk.updateTarget(); pk.use(false, sn); }
          const bool out1 = mc->kind == "minecart" && Q->carrying.is_object() && Q->carrying.value("key", "") == "chest";
          Q->sneaking = false;
          { PlayerController pk(*sl, *Q); pk.updateTarget(); pk.placeCarried(); }   // (a use pressed while carrying: controller.cpp interact)
          const bool in2 = mc->kind == "chest" && Q->carrying.is_null();
          check(in1 && out1 && in2, strFormat("a chest goes into a plain cart (sneak and use it), comes up into your arms (sneak, empty hands) and goes back in carried (%d %d %d; the cart a %s)", (int)in1, (int)out1, (int)in2, mc->kind.c_str()));
        }
        for (Vehicle* v : carts) v->removed = true;
        {   // a grappling hook caught up a wall, out of reach: stand by its rope, sneak and use it, and the hook comes down to you
          for (int y = ry; y < ry + 8; y++) w.setBlock(-33, y, 10, reg().blockId("stone"));
          Q->inv[0].clear(); Q->carrying = nullptr; Q->ropeHold.reset();
          const bool caught = grappleLodge(*sl, *Q, ItemStack("grappling_hook", 1).toJson(), -33, ry + 6, 10, ivec3(1, 0, 0));
          RopeLine* r2 = nullptr; for (auto& e : sl->entities()) if (auto* r = dynamic_cast<RopeLine*>(e.get()); r && !r->removed) r2 = r;
          int had = 0; for (auto& st : Q->inv) if (st.id == "grappling_hook") had += st.n;
          if (r2) {
            Q->pos = vec3(r2->pos.x + 0.3f, (float)ry, r2->pos.z); Q->vel = vec3(0); Q->onGround = true;
            Q->yaw = 0; Q->pitch = 0;
            PlayerController pk(*sl, *Q); pk.updateTarget(); PlayerInput sn; sn.sneak = true;
            pk.use(false, sn);
          }
          int now = 0; for (auto& st : Q->inv) if (st.id == "grappling_hook") now += st.n;
          bool gone = true; for (auto& e : sl->entities()) if (auto* r = dynamic_cast<RopeLine*>(e.get()); r && !r->removed) gone = false;
          check(caught && r2 && gone && now == had + 1, strFormat("sneak and use a caught hook's rope from the ground: the hook comes down to you (caught %d, rope %d, gone %d, hooks %d -> %d)", (int)caught, (int)(r2 != nullptr), (int)gone, had, now));
        }
        {   // five carts in a row, a chain used on each and then the next: one train of five
          std::vector<Minecart*> row;
          for (int x : {-31, -29, -27, -25, -23}) if (auto* m = dynamic_cast<Minecart*>(placeCart(*sl, Q->realm, "minecart", x, ry, 8, 1))) row.push_back(m);
          Q->inv[0] = ItemStack("chain", 8); Q->selected = 0; Q->mode = "survival";
          for (size_t i = 0; i + 1 < row.size(); i++) { row[i]->use(*sl, *Q, &Q->inv[0]); row[i + 1]->use(*sl, *Q, &Q->inv[0]); }
          const size_t n = row.empty() ? 0 : trainOf(*sl, row[0]).size();
          check(row.size() == 5 && n == 5, strFormat("five carts chained one to the next make one train of five (%zu)", n));
          for (auto* m : row) m->removed = true;
        }
      }
      const ivec3 cc = setOnLand(9.5f, -10.5f, "candle");
      const PlaceRec* cr = w.placeRec(cc.x, cc.y, cc.z);
      check(w.getBlock(cc.x, cc.y, cc.z) == reg().blockId("candle") && cr && cr->tiltX > 5 && cr->tiltX <= 30,
            strFormat("a candle set on the slope leans with it (%d degrees)", cr ? cr->tiltX : 0));
      // a torch aimed at a steep bank (a cave wall, a cliff): on its face where it's aimed, not on a cell's face off it
      // (the owner: "torches should be placeable anywhere ... where I look it should place seamlessly on the surface")
      ground([&](float x, float) { return (float)B + std::clamp((x - 8.5f) * 2.5f, 0.f, 4.f); });   // (rises 4 over a block and a half; its face crosses cells mid-way)
      {
        const BlockId TORCH = reg().blockId("torch");
        Q->inv[0] = ItemStack("torch", 4); Q->selected = 0; Q->yaw = 0;
        const glm::dvec3 eye(5.2, B + 2.3, 2.5);
        pc.target = raycastBlocks(w, eye, vec3(1, 0, 0), 6.f);
        const vec3 hp = pc.target.point;
        pc.use(false, PlayerInput{});
        ivec3 at(0); int found = 0;
        for (int x = 5; x < 12; x++) for (int y = B; y < B + 5; y++) if (w.getBlock(x, y, 2) == TORCH) { at = ivec3(x, y, 2); found++; }
        const PlaceRec* tr = found ? w.placeRec(at.x, at.y, at.z) : nullptr;
        // (a wall torch's foot: its cell's face toward the bank, moved by its record)
        const int m = found ? w.getMeta(at.x, at.y, at.z) & 7 : -1;
        const float footX = at.x + 0.5f + (m == 1 ? -0.5f : m == 2 ? 0.5f : 0.f) + (tr ? tr->dx / 16.f : 0.f);
        const float footY = at.y + (m > 0 ? 0.35f : 0.f) + (tr ? tr->dy / 16.f : 0.f);   // (a wall torch fixes a third of the way up)
        check(pc.target.hit && found == 1 && std::fabs(footX - hp.x) < 0.15f && std::fabs(footY - hp.y) < 0.15f,
              strFormat("a torch aimed at a steep bank goes on its face where aimed (foot %.2f,%.2f; aimed %.2f,%.2f; %d placed, meta %d)", footX, footY, hp.x, hp.y, found, m));
      }
    }
    sl->close();
  }

  printf("[placement records]\n");
  {   // world/placement.h: where a thing sits in its cell (any world): offset, turn, tilt; kept, saved, sent, its boxes follow
    auto cl = makeLevel("PlaceRecs", false, pool, bus);
    World& w = cl->world();
    const int B = dimBase(DIM_OVERWORLD) + 200;
    for (int i = 0; i < 3000 && !w.chunk(DIM_OVERWORLD, 0, 0); i++) { w.stream({{vec3(8, B, 8), 1, false}}, 20); std::this_thread::sleep_for(std::chrono::milliseconds(20)); }
    const BlockId lantern = reg().blockId("lantern"), stone = reg().blockId("stone");
    w.setBlock(5, B - 1, 5, stone); w.setBlock(5, B, 5, lantern);
    std::vector<PixBox> before, after; worldBoxes(w, 5, B, 5, lantern, ShapePurpose::Select, before);
    PlaceRec r; r.dx = 3; r.dz = -2;
    w.setPlaceRec(5, B, 5, r);
    const PlaceRec* got = w.placeRec(5, B, 5);
    check(got && got->dx == 3 && got->dz == -2, "a thing's place in its cell is kept");
    worldBoxes(w, 5, B, 5, lantern, ShapePurpose::Select, after);
    check(!before.empty() && after.size() == before.size() && std::fabs(after[0].x0 + after[0].x1 - (before[0].x0 + before[0].x1) - 6.f) < 0.01f,
          "its boxes move with it (3 sixteenths east)");
    PlaceRec q; q.yaw = 4; w.setPlaceRec(5, B, 5, q);   // a quarter turn: its boxes' widths swap
    worldBoxes(w, 5, B, 5, lantern, ShapePurpose::Select, after);
    check(!after.empty() && !before.empty() && w.placeRec(5, B, 5)->yaw == 4 && std::fabs((after[0].x1 - after[0].x0) - (before[0].z1 - before[0].z0)) < 0.01f, "...and turn with it");
    PlaceRec far; far.dx = 15; w.setPlaceRec(5, B, 5, far);
    worldBoxes(w, 5, B, 5, lantern, ShapePurpose::Select, after);
    bool inside = true; for (auto& b : after) inside = inside && b.x0 >= -0.01f && b.x1 <= 16.01f && b.z0 >= -0.01f && b.z1 <= 16.01f;
    check(inside && w.placeRec(5, B, 5)->dx < 15, strFormat("pushed too far it stops at its cell's side (dx %d)", w.placeRec(5, B, 5)->dx));
    Chunk* c = w.chunk(DIM_OVERWORLD, 0, 0);
    auto rec = encodeChunk(*c); Chunk d(DIM_OVERWORLD, 0, 0); decodeChunk(d, rec.data(), rec.size());
    const int ci = colIdx(5, B & 255, 5);
    check(d.placeRecs.count((u16)ci) && d.placeRecs[(u16)ci].dx == w.placeRec(5, B, 5)->dx, "...saved with its chunk");
    w.setBlock(5, B, 5, AIR);
    check(w.placeRec(5, B, 5) == nullptr, "the block taken away: its place goes with it");

    printf("[set down where you aim]\n");
    {
      for (int x = 0; x < 16; x++) for (int z = 0; z < 16; z++) { w.setBlock(x, B - 1, z, stone); for (int y = B; y < B + 4; y++) w.setBlock(x, y, z, AIR); }
      auto pl = std::make_unique<Player>(); pl->name = "Setter"; pl->pos = vec3(8.5f, B, 13.5f); pl->mode = "creative";
      Player* Q = static_cast<Player*>(cl->spawn(std::move(pl)));
      PlayerController pc(*cl, *Q);
      auto putOn = [&](int x, int z, float fx, float fz, const char* item, float yawDeg) {   // on the top of the floor at (x+fx, z+fz)
        Q->inv[0] = ItemStack(item, 4); Q->selected = 0; Q->yaw = yawDeg * 3.14159265f / 180.f;
        pc.target = RayHit{}; pc.target.hit = true; pc.target.block = ivec3(x, B - 1, z); pc.target.normal = ivec3(0, 1, 0);
        pc.target.id = stone; pc.target.point = vec3(x + fx, (float)B, z + fz);
        pc.use(false, PlayerInput{});
      };
      putOn(3, 3, 0.2f, 0.5f, "candle", 0);
      const PlaceRec* c1 = w.placeRec(3, B, 3);
      check(w.getBlock(3, B, 3) == reg().blockId("candle") && c1 && c1->dx <= -4, strFormat("a candle aimed at its cell's west side stands there (dx %d)", c1 ? c1->dx : 0));
      putOn(6, 3, 0.5f, 0.5f, "oak_bench", 30);
      const PlaceRec* b1 = w.placeRec(6, B, 3);
      check(w.getBlock(6, B, 3) == reg().blockId("oak_bench") && b1 && (b1->yaw == 1 || b1->yaw == 2), strFormat("a bench set down looking 30 degrees round is turned to it (yaw %d)", b1 ? b1->yaw : -1));
      putOn(9, 3, 0.98f, 0.5f, "oak_bench", 0);
      std::vector<PixBox> bb; worldBoxes(w, 9, B, 3, reg().blockId("oak_bench"), ShapePurpose::Select, bb);
      bool in = !bb.empty(); for (auto& b : bb) in = in && b.x0 >= -0.01f && b.x1 <= 16.01f && b.z0 >= -0.01f && b.z1 <= 16.01f;
      check(in, "a bench aimed at its cell's edge stays inside its cell");
      // a torch on a block's side: fixed to the wall, where on the face it was aimed (the owner: "where I look it should
      // place seamlessly on the surface"), its middle aimed at: near where a wall torch always went
      w.setBlock(12, B, 3, stone);
      Q->inv[0] = ItemStack("torch", 4); Q->selected = 0;
      pc.target = RayHit{}; pc.target.hit = true; pc.target.block = ivec3(12, B, 3); pc.target.normal = ivec3(-1, 0, 0); pc.target.id = stone; pc.target.point = vec3(12.f, B + 0.5f, 3.5f);
      pc.use(false, PlayerInput{});
      const u8 tm = w.getMeta(11, B, 3) & 7;
      const PlaceRec* t0 = w.placeRec(11, B, 3);
      check(w.getBlock(11, B, 3) == reg().blockId("torch") && tm >= 1 && tm <= 4 && (!t0 || (t0->dx == 0 && t0->dz == 0 && std::abs(t0->dy) <= 3)), strFormat("a torch aimed at a wall's middle is fixed there (meta %d, dy %d)", tm, t0 ? t0->dy : 0));
      w.setBlock(12, B, 6, stone);
      Q->inv[0] = ItemStack("torch", 4); Q->selected = 0;
      pc.target = RayHit{}; pc.target.hit = true; pc.target.block = ivec3(12, B, 6); pc.target.normal = ivec3(-1, 0, 0); pc.target.id = stone; pc.target.point = vec3(12.f, B + 0.8f, 6.85f);
      pc.use(false, PlayerInput{});
      const PlaceRec* t1 = w.placeRec(11, B, 6);
      check(w.getBlock(11, B, 6) == reg().blockId("torch") && t1 && t1->dy >= 5 && t1->dz >= 4 && t1->dx == 0, strFormat("a torch aimed at a wall's upper corner is fixed there (dy %d, dz %d, dx %d)", t1 ? t1->dy : 0, t1 ? t1->dz : 0, t1 ? t1->dx : 0));

      // chests and the stations drawn from their own models (smaller than a block) are set down where you aim, turned
      putOn(3, 8, 0.3f, 0.6f, "furnace", 70);
      const PlaceRec* f1 = w.placeRec(3, B, 8);
      check(w.getBlock(3, B, 8) == reg().blockId("furnace") && f1 && (f1->dx != 0 || f1->yaw != 0), "a furnace is set down where you aim, turned to your look");
      putOn(7, 8, 0.25f, 0.5f, "chest", 10);
      const PlaceRec* ch1 = w.placeRec(7, B, 8);
      { std::vector<PixBox> cb; worldBoxes(w, 7, B, 8, reg().blockId("chest"), ShapePurpose::Select, cb); float lo = 99, hi = -99; for (auto& b : cb) { lo = std::min(lo, b.x0); hi = std::max(hi, b.x1); }
        check(w.getBlock(7, B, 8) == reg().blockId("chest") && (ch1 ? ch1->dx < 0 || (lo < 1.f && hi > 15.f) : lo < 1.f && hi > 15.f), strFormat("a lone chest too, as far as it has room (a whole pixel: its boxes %.1f..%.1f, dx %d)", lo, hi, ch1 ? ch1->dx : 0)); }
      putOn(8, 8, 0.25f, 0.5f, "chest", 0);
      ivec3 mate;
      if (DOUBLE_CHESTS) check(w.getBlock(8, B, 8) == reg().blockId("chest") && !w.placeRec(8, B, 8) && !w.placeRec(7, B, 8) && chestPartner(w, 8, B, 8, mate),
            "a chest set beside another joins it as a double chest, both square in their cells");
      else check(w.getBlock(8, B, 8) == reg().blockId("chest") && !chestPartner(w, 8, B, 8, mate), "a chest set beside another stays a chest of its own (large chests are off: sim/chest_work.h)");
      // the furnace still works turned a quarter round
      Q->inv[0] = ItemStack("iron_ore", 1); Q->selected = 0;
      PlaceRec quarter; quarter.yaw = 4; w.setPlaceRec(3, B, 8, quarter);
      pc.target = RayHit{}; pc.target.hit = true; pc.target.block = ivec3(3, B, 8); pc.target.normal = ivec3(0, 1, 0); pc.target.id = reg().blockId("furnace");
      pc.target.point = vec3(3.5f, B + 0.9f, 8.5f);
      std::vector<PixBox> fb; check(worldBoxes(w, 3, B, 8, reg().blockId("furnace"), ShapePurpose::Select, fb) && !fb.empty(), "a turned furnace keeps its own boxes (you can aim at it)");

      // set down against a wall: a sword leans on it; on the floor two things share a cell, side by side
      w.setBlock(12, B, 12, stone);
      Q->inv[0] = ItemStack("iron_sword", 1); Q->selected = 0; Q->sneaking = true;
      PlayerInput sn; sn.sneak = true;
      pc.target = RayHit{}; pc.target.hit = true; pc.target.block = ivec3(12, B, 12); pc.target.normal = ivec3(-1, 0, 0); pc.target.id = stone; pc.target.point = vec3(12.f, B + 0.5f, 12.5f);
      pc.use(false, sn);
      const json* le = w.blockEntity(11, B, 12);
      check(w.getBlock(11, B, 12) == reg().blockId("item_pile") && le && le->contains("lean") && (*le)["lean"][0] == 1 && Q->held().empty(),
            "a sword set down against a wall leans on it");
      for (int i = 0; i < 2; i++) {
        Q->inv[0] = ItemStack(i ? "iron_axe" : "iron_pickaxe", 1); Q->selected = 0;
        pc.target = RayHit{}; pc.target.hit = true; pc.target.normal = ivec3(0, 1, 0);
        pc.target.block = i ? ivec3(5, B, 12) : ivec3(5, B - 1, 12); pc.target.id = i ? reg().blockId("item_pile") : stone;
        pc.target.point = vec3(i ? 5.75f : 5.25f, (float)B + (i ? 0.1f : 0.f), 12.5f);
        pc.use(false, sn);
      }
      const json* two = w.blockEntity(5, B, 12);
      int n2 = 0; if (two && two->contains("items")) for (auto& it : (*two)["items"]) n2 += it.is_object();
      check(n2 == 2, strFormat("two tools set down in one cell lie side by side (%d in it)", n2));
      Q->sneaking = false;
    }
    cl->close();
  }

  if (std::getenv("DQ_DETERMINISM")) {   // (debugging: the same chunks made twice, by two generators, must match cell for cell)
    int diffB = 0, diffD = 0, chunks = 0; std::string eg;
    for (int pass = 0; pass < (std::string(std::getenv("DQ_DETERMINISM")) == "2" ? 0 : 2); pass++) for (int c = 0; c < 49; c++) {
      const int cx = 22 + c % 7, cz = 20 + c / 7;
      WorldGenOptions o; o.seed = 388454256; o.genVersion = 27; o.smooth = true;
      WorldGen g1(o), g2(o);
      Chunk a(DIM_OVERWORLD, cx, cz), b(DIM_OVERWORLD, cx, cz);
      g1.forDim(DIM_OVERWORLD)->generateChunk(a);
      if (pass == 1) { Chunk junk(DIM_OVERWORLD, cx + 40, cz - 30); g2.forDim(DIM_OVERWORLD)->generateChunk(junk); }   // (another chunk made first)
      g2.forDim(DIM_OVERWORLD)->generateChunk(b);
      chunks++;
      for (int y = 0; y < DIM_H; y++) for (int z = 0; z < 16; z++) for (int x = 0; x < 16; x++) {
        if (a.get(x, y, z) != b.get(x, y, z)) { diffB++; if (eg.empty()) eg = strFormat(" block at %d,%d,%d: %s vs %s", cx * 16 + x, y, cz * 16 + z, reg().block(a.get(x, y, z)).key.c_str(), reg().block(b.get(x, y, z)).key.c_str()); }
        else if (a.dens(x, y, z) != b.dens(x, y, z)) { diffD++; if (eg.empty()) eg = strFormat(" land at %d,%d,%d (%s): %d vs %d", cx * 16 + x, y, cz * 16 + z, reg().block(a.get(x, y, z)).key.c_str(), (int)a.dens(x, y, z), (int)b.dens(x, y, z)); }
      }
    }
    printf("     (determinism: %d chunk pairs, %d blocks differ, %d land cells differ;%s)\n", chunks, diffB, diffD, eg.c_str());
    {   // the same chunks made on 8 threads at once (as the game's workers make them) against one at a time
      WorldGenOptions o; o.seed = 388454256; o.genVersion = 27; o.smooth = true;
      std::vector<std::unique_ptr<Chunk>> ref(49), par(49);
      { WorldGen g(o); for (int c = 0; c < 49; c++) { ref[c] = std::make_unique<Chunk>(DIM_OVERWORLD, 22 + c % 7, 20 + c / 7); g.forDim(DIM_OVERWORLD)->generateChunk(*ref[c]); } }
      WorldGen gp(o);
      std::vector<std::thread> th; std::atomic<int> next{0};
      for (int t = 0; t < 8; t++) th.emplace_back([&] { for (int c; (c = next++) < 49;) { par[c] = std::make_unique<Chunk>(DIM_OVERWORLD, 22 + c % 7, 20 + c / 7); gp.forDim(DIM_OVERWORLD)->generateChunk(*par[c]); } });
      for (auto& t : th) t.join();
      int db = 0, dd = 0; std::string e2;
      for (int c = 0; c < 49; c++) for (int y = 0; y < DIM_H; y++) for (int z = 0; z < 16; z++) for (int x = 0; x < 16; x++) {
        if (ref[c]->get(x, y, z) != par[c]->get(x, y, z)) { db++; if (e2.empty()) e2 = strFormat(" block at chunk %d %d,%d,%d: %s vs %s", c, x, y, z, reg().block(ref[c]->get(x, y, z)).key.c_str(), reg().block(par[c]->get(x, y, z)).key.c_str()); }
        else if (ref[c]->dens(x, y, z) != par[c]->dens(x, y, z)) { dd++; if (e2.empty()) e2 = strFormat(" land at chunk %d %d,%d,%d (%s): %d vs %d", c, x, y, z, reg().block(ref[c]->get(x, y, z)).key.c_str(), (int)ref[c]->dens(x, y, z), (int)par[c]->dens(x, y, z)); }
      }
      printf("     (determinism on 8 threads: %d blocks differ, %d land cells differ;%s)\n", db, dd, e2.c_str());
    }
    return 0;
  }
  if (const char* pr = std::getenv("DQ_REST_PROBE")) {   // (debugging: "seed,x,z,r,key"; what's under each block of that key, Smooth, terrain 28)
    long long seed = 0; int px = 0, pz = 0, rr = 4; char key[64] = {0};
    std::sscanf(pr, "%lld,%d,%d,%d,%63s", &seed, &px, &pz, &rr, key);
    WorldGenOptions o; o.seed = seed; o.genVersion = 28; o.smooth = std::getenv("DQ_REST_CLASSIC") == nullptr; WorldGen g(o);
    const Registry& R = reg(); int shown = 0;
    for (int cx = (px >> 4) - rr; cx <= (px >> 4) + rr; cx++) for (int cz = (pz >> 4) - rr; cz <= (pz >> 4) + rr; cz++) {
      Chunk ch(DIM_OVERWORLD, cx, cz); g.forDim(DIM_OVERWORLD)->generateChunk(ch);
      for (int y = 1; y < DIM_H - 1; y++) for (int z = 1; z < 15; z++) for (int x = 1; x < 15; x++) {
        const BlockId id = ch.get(x, y, z); if (!id || R.block(id).key.find(key) == std::string::npos || shown >= 30) continue;
        auto top = [&](int ax, int az) {   // the land's top in column (ax, az) round this floor, from the floor (NaN none)
          for (int yy = y + 1; yy >= y - 3; yy--) { const i8 a = ch.dens(ax, yy - 1, az), b = ch.dens(ax, yy, az);
            if (landInside(a) && b > 0) { const float fa = std::clamp(landDecode(a), -1.f, 1.f), fb = std::clamp(landDecode(b), -1.f, 1.f); return (float)(yy - 1) + 0.5f + fa / (fa - fb) - y; } }
          return (float)NAN; };
        shown++;
        { std::string col; for (int yy = y - 3; yy <= y + 2; yy++) col += " " + R.block(ch.get(x, yy, z)).key;
          std::string nb; for (int d = 0; d < 4; d++) nb += " " + R.block(ch.get(x + DIRX[d], y, z + DIRZ[d])).key + "/" + R.block(ch.get(x + DIRX[d], y - 1, z + DIRZ[d])).key;
          std::string in = "(no structure)"; std::vector<const StructurePlan*> ps;
          if (const StructureIndex* si = structureIndexOf(g.forDim(DIM_OVERWORLD))) si->near(cx * 16 + x, cz * 16 + z, 0, ps);
          for (const StructurePlan* p : ps) in = structureTypes()[p->type].key + " " + p->name;
          printf("       column (y-3..y+2):%s ; beside (here/under):%s ; in %s\n", col.c_str(), nb.c_str(), in.c_str()); }
        printf("     (%s at %d,%d,%d: under %s dens %d, here dens %d; the land round it from its floor: %.2f %.2f %.2f %.2f)\n", R.block(id).key.c_str(), cx * 16 + x, y + dimBase(DIM_OVERWORLD), cz * 16 + z,
               R.block(ch.get(x, y - 1, z)).key.c_str(), (int)ch.dens(x, y - 1, z), (int)ch.dens(x, y, z), top(x + 1, z), top(x - 1, z), top(x, z + 1), top(x, z - 1));
      }
    }
    return 0;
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
  printf("[natural ground is land, not cubes]\n");
  {   // every band's natural ground, rock, ores and loose cover the land runs through: none left standing as cubes in the open
    std::map<std::string, int> cubes;
    int spawners = 0, shallow = 0, rests = 0, gaps = 0;
    std::map<std::string, std::map<std::string, int>> exposed; std::vector<std::string> exposedAt;
    std::map<std::string, int> gapKeys;
    std::map<std::string, int> buriedKeys; int seatedIn = 0, buried = 0;
    const Registry& R = reg();
    WorldGenOptions o; o.seed = 388454256;   /* (the owner's first Smooth world, played 2026-11-29) */ o.genVersion = 27; o.smooth = true; WorldGen g(o);
    struct Area { int dim, n, step, ox, oz; } areas[] = {{DIM_OVERWORLD, 196, 1, 25, 23}, {DIM_OVERWORLD, 120, 23, 0, 0}, {DIM_SKYLANDS, 40, 11, 0, 0}, {DIM_END, 60, 17, 0, 0}, {DIM_NETHER, 40, 13, 0, 0}};   // (round where its owner first played, then far and wide)
    for (const Area& a : areas) for (int c = 0; c < a.n; c++) {
      const int side = a.step == 1 ? 14 : 12;
      Chunk ch(a.dim, a.ox + (c % side) * a.step - side / 2 * a.step, a.oz + (c / side) * a.step - side / 2 * a.step + (a.step == 1 ? 0 : a.dim * 3));
      g.forDim(a.dim)->generateChunk(ch);   // (generateChunk: with its land, as the game makes it)
      std::vector<ivec3> spawnersHere;   // (a dungeon's cage: its walls round it are built)
      std::vector<const StructurePlan*> plansHere; if (const StructureIndex* si = structureIndexOf(g.forDim(a.dim))) si->near(ch.cx * 16 + 8, ch.cz * 16 + 8, 16, plansHere);
      auto built = [&](int x, int y, int z) {   // (in a structure, or by a dungeon's cage: its walls are built, cubes)
        const int wx = ch.cx * 16 + x, wz = ch.cz * 16 + z;
        for (const StructurePlan* p : plansHere) if (wx >= p->x0 - 2 && wx <= p->x1 + 2 && wz >= p->z0 - 2 && wz <= p->z1 + 2) return true;
        for (auto& s : spawnersHere) if (std::abs(s.x - x) <= 5 && std::abs(s.y - y) <= 5 && std::abs(s.z - z) <= 5) return true;
        return false;
      };
      for (int y = 1; y < DIM_H; y++) for (int z = 0; z < 16; z++) for (int x = 0; x < 16; x++) if (ch.get(x, y, z) == R.blockId("monster_spawner")) spawnersHere.push_back(ivec3(x, y, z));
      for (int y = 1; y < DIM_H - 8; y++) for (int z = 0; z < 16; z++) for (int x = 0; x < 16; x++) {
        const BlockId id = ch.get(x, y, z);
        if (a.dim == DIM_OVERWORLD && id == R.blockId("monster_spawner") && R.block(ch.get(x, y - 1, z)).key.find("cobblestone") != std::string::npos) {   // (a dungeon's: on its cobbled floor)
          spawners++; bool deep = true; for (int k = 5; k <= 7; k++) deep = deep && R.tSolid[ch.get(x, y + k, z)] && !R.tLiquid[ch.get(x, y + k, z)];
          if (!deep) shallow++;
        }
          if (landSeated(id) && landInside(ch.dens(x, y, z))) {   // (the land may run into its cell, to its top: never on over it, a lump drawn in a corridor or room)
            seatedIn++; const BlockId up = ch.get(x, y + 1, z); const i8 du = ch.dens(x, y + 1, z);
            if (landInside(du) || du == LAND_CUBE || (up && R.tSolid[up] && !landSeated(up))) { buried++; buriedKeys[R.block(id).key]++; if (buried <= 2) printf("     (buried: %s at %d,%d,%d dens %d; over it %s dens %d; under it %s)\n", R.block(id).key.c_str(), ch.cx * 16 + x, y, ch.cz * 16 + z, (int)ch.dens(x, y, z), R.block(up).key.c_str(), (int)du, R.block(ch.get(x, y - 1, z)).key.c_str()); }
          }
        if (id && R.tSolid[id] && !R.tLiquid[id] && !R.tLeaves[id] && !landBlock(id) && !landSeated(id) && !traits(id).branch && landInside(ch.dens(x, y - 1, z)) && landBlock(ch.get(x, y - 1, z))) {
          if (!R.block(id).str("remains").empty()) continue;   // (a fallen adventurer: render/fallen_layer.cpp stands it on the land's top)
          rests++; if (ch.dens(x, y, z) != LAND_CUBE && ch.dens(x, y - 1, z) > -LAND_SCALE / 2) { gaps++; gapKeys[R.block(id).key]++; }   // (its top at the cell's top: half a block inside at its middle. A cube can't: the land meets its corners)
        }
      }
      if (static const char* fk = std::getenv("DQ_FIND"); fk && a.step == 1) {   // (debugging: where a block is, round where its owner played)
        static int shown = 0; const BlockId fb = R.blockId(fk);
        for (int y = 1; y < DIM_H && shown < 12; y++) for (int z = 0; z < 16; z++) for (int x = 0; x < 16; x++) if (fb && ch.get(x, y, z) == fb && shown < 12) { shown++; printf("     (found %s at %d,%d,%d on %s, dens %d under %d)\n", fk, ch.cx * 16 + x, y + dimBase(a.dim), ch.cz * 16 + z, R.block(ch.get(x, y - 1, z)).key.c_str(), (int)ch.dens(x, y, z), (int)ch.dens(x, y - 1, z)); }
      }
      if (a.step == 1 && a.dim == DIM_OVERWORLD) {   // the cubes a structure leaves in the open air: by its kind
        const StructureIndex* si = structureIndexOf(g.forDim(a.dim));
        std::vector<const StructurePlan*> plans; if (si) si->near(ch.cx * 16 + 8, ch.cz * 16 + 8, 16, plans);
        int top[16][16];
        for (int z = 0; z < 16; z++) for (int x = 0; x < 16; x++) {
          top[z][x] = 0;
          for (int y = DIM_H - 1; y > 0; y--) { const BlockId b = ch.get(x, y, z); if (b && R.tSolid[b] && !R.tLiquid[b] && !R.tLeaves[b] && !traits(b).branch) { top[z][x] = y; break; } }
        }
        for (int z = 0; z < 16; z++) for (int x = 0; x < 16; x++) for (int y = 1; y <= top[z][x]; y++) {
          const BlockId id = ch.get(x, y, z);
          if (!id || ch.dens(x, y, z) != LAND_CUBE || !R.tSolid[id]) continue;
          bool sky = y == top[z][x];
          for (int d = 0; d < 4 && !sky; d++) { const int nx = x + DIRX[d], nz = z + DIRZ[d]; sky = nx >= 0 && nx < 16 && nz >= 0 && nz < 16 && top[nz][nx] < y; }
          if (!sky) continue;
          const int wx = ch.cx * 16 + x, wz = ch.cz * 16 + z;
          std::string who = "(no structure)";
          for (const StructurePlan* p : plans) if (wx >= p->x0 && wx <= p->x1 && wz >= p->z0 && wz <= p->z1) { who = structureTypes()[p->type].key + (p->surface ? "" : "[below]"); break; }
          exposed[who][R.block(id).key]++;
          if (who.find("[below]") != std::string::npos && exposedAt.size() < 8) exposedAt.push_back(strFormat("%s %d,%d,%d", who.c_str(), wx, y, wz));
        }
      }
      auto open = [&](int x, int y, int z) {
        if (x < 0 || x > 15 || z < 0 || z > 15 || y < 0 || y >= DIM_H) return false;
        const BlockId b = ch.get(x, y, z); return !b || !R.tSolid[b] || R.tLiquid[b];
      };
      for (int y = 1; y < DIM_H - 1; y++) for (int z = 1; z < 15; z++) for (int x = 1; x < 15; x++) {
        const BlockId id = ch.get(x, y, z);
        if (!id || ch.dens(x, y, z) != LAND_CUBE || !R.tSolid[id] || !R.tOpaque[id] || R.tLeaves[id]) continue;
        if (!(open(x + 1, y, z) || open(x - 1, y, z) || open(x, y + 1, z) || open(x, y - 1, z) || open(x, y, z + 1) || open(x, y, z - 1))) continue;
        if (built(x, y, z)) continue;
        cubes[R.block(id).key]++;
      }
    }
    std::vector<std::pair<int, std::string>> top; for (auto& [k, n] : cubes) top.push_back({n, k});
    std::sort(top.rbegin(), top.rend());
    std::string list; for (size_t i = 0; i < top.size() && i < 60; i++) list += strFormat(" %s %d,", top[i].second.c_str(), top[i].first);
    printf("     (cubes in the open: %s)\n", list.c_str());
    static const char* NATURAL[] = {"packed_mud", "kaolin", "travertine", "mossy_cobblestone", "brimsand", "brimthaw", "rutiscus", "chorus_turf", "glow_turf", "crystal_turf", "lantern_turf", "umbrella_turf",
      "pallidium_full", "pallidium_heavy", "pallidium_thin", "pallidium_tiny", "endstone_dust", "sulphur_block", "chert", "molten_pumice", "pumice", "ash", "smouldering_ash", "peat", "amber_block",
      "angelic_stone", "light_angelic_stone", "baked_mud", "cobbled_claystone", "mossy_cobbled_claystone", "cobbled_emberstone", "cobbled_gloomstone", "glimmersand", "ember_crust", "void_crust",
      "hellfire_stone", "light_hellfire_stone", "dead_coral_block"};
    int natural = 0; std::string which; for (const char* k : NATURAL) if (cubes.count(k)) { natural += cubes[k]; which += strFormat(" %s %d", k, cubes[k]); }
    check(natural == 0, "every band's natural ground and rock is land in a Smooth world, none left standing as cubes (" + std::to_string(natural) + " cubes:" + which + ")");
    for (auto& [who, m] : exposed) { std::string s; int n = 0; for (auto& [k, c] : m) { n += c; if (c > 3) s += " " + k + "=" + std::to_string(c); } printf("     (open to the sky: %s %d:%s)\n", who.c_str(), n, s.c_str()); }
    for (auto& s : exposedAt) printf("     (at %s)\n", s.c_str());
    check(spawners == 0 || shallow == 0, strFormat("a dungeon in a Smooth world lies well under the land: three blocks of ground over its roof (%d of %d too shallow)", shallow, spawners));
    { std::string s; for (auto& [k, n] : gapKeys) s += " " + k + "=" + std::to_string(n); printf("     (a gap under:%s)\n", s.c_str()); }
    { std::string s; for (auto& [k, n] : buriedKeys) s += " " + k + "=" + std::to_string(n); check(seatedIn > 0 && buried == 0, strFormat("a plant, cover or small thing the land runs into has the land's top in its cell, never land over it (%d of %d buried:%s)", buried, seatedIn, s.c_str())); }
    check(rests > 100 && gaps == 0, strFormat("the land meets what rests on it (logs, pumpkins, foundations, walls): no gap under them (%d of %d)", gaps, rests));
  }
  {   // a village's streets climbing the land: stairs of path in a cube world; on Smooth land the land slopes them (they stood as steps)
    int stairs[2] = {0, 0}, paths[2] = {0, 0};
    for (int sm = 0; sm < 2; sm++) {
      WorldGenOptions o; o.seed = 388454256; o.genVersion = 28; o.smooth = sm == 1; WorldGen g(o);
      const StructurePlan* v = locateStructure(g, DIM_OVERWORLD, "village", -152, 803, 2);
      if (!v) continue;
      for (int cx = v->x0 >> 4; cx <= v->x1 >> 4; cx++) for (int cz = v->z0 >> 4; cz <= v->z1 >> 4; cz++) {
        Chunk ch(DIM_OVERWORLD, cx, cz); g.forDim(DIM_OVERWORLD)->generateChunk(ch);
        for (int y = 1; y < DIM_H; y++) for (int z = 0; z < 16; z++) for (int x = 0; x < 16; x++) {
          const BlockId id = ch.get(x, y, z);
          if (id == reg().blockId("dirt_path_stairs")) stairs[sm]++; else if (id == reg().blockId("dirt_path")) paths[sm]++;
        }
      }
    }
    check(stairs[0] > 0 && paths[1] > 100 && stairs[1] == 0, strFormat("a village's streets up a slope: steps of path in a cube world (%d), on Smooth land a path the land slopes (%d steps, %d path)", stairs[0], stairs[1], paths[1]));
  }
  {   // the Overworld and the Underworld under it are one rock: where a cave runs across the border, the land's distances on
      // either side agree about as well as two rows inside a band do (a rough estimate under the border, the density's
      // own over it, made a ridge along the cave's walls)
    auto sl2 = makeLevel("BandSeam", true, pool, bus);
    DimGenerator* go = sl2->gen->forDim(DIM_OVERWORLD); DimGenerator* gu = sl2->gen->forDim(DIM_UNDER1);
    double across = 0, inside = 0; int na = 0, ni = 0;
    for (int c = 0; gu && c < 36; c++) {
      Chunk co(DIM_OVERWORLD, c % 6 - 3, c / 6 - 3), cu(DIM_UNDER1, c % 6 - 3, c / 6 - 3);
      go->generateChunk(co); gu->generateChunk(cu);
      for (int z = 0; z < 16; z++) for (int x = 0; x < 16; x++) {
        const i8 a = cu.dens(x, DIM_H - 1, z), b = co.dens(x, 0, z), b2 = co.dens(x, 1, z);
        auto near = [](i8 v) { return v != 0 && v != LAND_CUBE && std::abs((int)v) < 24; };
        if (near(a) && near(b)) { across += std::abs(a - b); na++; }
        if (near(b) && near(b2)) { inside += std::abs(b - b2); ni++; }
      }
    }
    const double ma = na ? across / na : 0, mi = ni ? inside / ni : 0;
    check(!gu || (na > 50 && ma <= mi * 1.5 + 1), strFormat("the land runs on across the Overworld's floor into the Underworld without a crease (%.1f apart across it, %.1f between two rows over it; %d cells)", ma, mi, na));
    sl2->close();
  }
  {   // the End's exit portal (its bedrock bowl and pillar) is built: cubes, not rounded land (the owner: "the end portal
      // needs to remain as blocks not terrain or the portal looks wrong")
    WorldGenOptions o; o.seed = 1387298976; o.genVersion = 28; o.smooth = true; WorldGen g(o);
    int bed = 0, cube = 0;
    for (int cx = -1; cx <= 0; cx++) for (int cz = -1; cz <= 0; cz++) {
      Chunk ch(DIM_END, cx, cz); g.forDim(DIM_END)->generateChunk(ch);
      for (int y = 1; y < DIM_H; y++) for (int z = 0; z < 16; z++) for (int x = 0; x < 16; x++) {
        const int wx = cx * 16 + x, wz = cz * 16 + z;
        if (std::hypot((double)wx, (double)wz) > 3.6 || ch.get(x, y, z) != reg().blockId("bedrock")) continue;
        bed++; if (ch.dens(x, y, z) == LAND_CUBE) cube++;
      }
    }
    check(bed >= 20 && cube == bed, strFormat("the End's exit portal is built of cubes, not land (%d of %d bedrock cells)", cube, bed));
  }
  {   // a pumpkin laid beside its stem (a block column laid east, west, north or south): terrain 27 stacked it on the stem, a
      // block over the ground (the owner's floating pumpkins round Millhurst); terrain 28 lays it beside
    int onStem[2] = {0, 0}, beside[2] = {0, 0};
    for (int v = 0; v < 2; v++) {
      WorldGenOptions o; o.seed = 1387298976; o.genVersion = v ? 28 : 27; WorldGen g(o);
      const BlockId P = reg().blockId("pumpkin"), ST = reg().blockId("pumpkin_stem");
      for (int cx = (491 >> 4) - 1; cx <= (491 >> 4) + 1; cx++) for (int cz = (-122 >> 4) - 1; cz <= (-122 >> 4) + 1; cz++) {
        Chunk ch(DIM_OVERWORLD, cx, cz); g.forDim(DIM_OVERWORLD)->generateChunk(ch);
        for (int y = 1; y < DIM_H; y++) for (int z = 1; z < 15; z++) for (int x = 1; x < 15; x++) {
          if (ch.get(x, y, z) != P) continue;
          if (ch.get(x, y - 1, z) == ST) onStem[v]++;
          for (int d = 0; d < 4; d++) if (ch.get(x + DIRX[d], y, z + DIRZ[d]) == ST) { beside[v]++; break; }
        }
      }
    }
    {   // grown trees stand apart: two trunks closer than 3 blocks grew into one another (the birches joined like ladders)
      int close[2] = {0, 0}, trees[2] = {0, 0};
      for (int v = 0; v < 2; v++) {
        WorldGenOptions o; o.seed = 1387298976; o.genVersion = v ? 28 : 27; WorldGen g(o);
        const auto* ow = dynamic_cast<const OverworldGen*>(g.forDim(DIM_OVERWORLD));
        if (!ow) continue;
        std::vector<TreeSpec> all, l;
        for (int cx = 20; cx < 36; cx++) for (int cz = -16; cz < 0; cz++) { l.clear(); ow->treesForChunk(cx, cz, l); all.insert(all.end(), l.begin(), l.end()); }
        trees[v] = (int)all.size();
        for (size_t i = 0; i < all.size(); i++) for (size_t j = i + 1; j < all.size(); j++) {
          const int dx = all[i].x - all[j].x, dz = all[i].z - all[j].z;
          if (dx * dx + dz * dz < 9) close[v]++;
        }
      }
      check(close[0] > 0 && close[1] == 0 && trees[1] * 10 > trees[0] * 8, strFormat("grown trees stand at least 3 blocks apart (terrain 27 kept: %d close pairs in %d trees; terrain 28: %d in %d)", close[0], trees[0], close[1], trees[1]));
    }
    check(onStem[0] > 0 && onStem[1] == 0 && beside[1] > 0,strFormat("a pumpkin grows beside its stem, on the ground (terrain 27 kept as it was: %d on stems; terrain 28: %d on stems, %d beside)", onStem[0], onStem[1], beside[1]));
  }
  printf("[a long walk over generated Smooth land]\n");
  {   // roaming the real land two minutes: turning, sprinting, jumping, crawling, swimming. It never ends up inside the land
    auto sl = makeLevel("SmoothRoam", true, pool, bus);
    World& w = sl->world();
    const float B = (float)dimBase(DIM_OVERWORLD);
    auto loadAround = [&](vec3 p, int r) {
      for (int i = 0; i < 1500; i++) {
        w.stream({{p, r, false}}, 20);
        bool all = true;
        for (int dz = -1; dz <= 1 && all; dz++) for (int dx = -1; dx <= 1 && all; dx++) all = w.isLoaded((int)p.x + dx * 16, (int)p.y, (int)p.z + dz * 16);
        if (all) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
      }
      return false;
    };
    // a start on dry land
    vec3 start(8.5f, B + 120, 8.5f);
    for (int t = 0; t < 40; t++) {
      loadAround(start, 2);
      const float g = landSurfaceBelow(w, start.x, B + 250, start.z, 250);
      if (g > -INFINITY && !reg().tLiquid[w.getBlock((int)std::floor(start.x), (int)std::floor(g + 0.5f), (int)std::floor(start.z))]) { start.y = g + 0.05f; break; }
      start.x += 37; start.z += 23;
    }
    auto p = std::make_unique<Player>(); p->name = "Roamer"; p->pos = start;
    Player* P = static_cast<Player*>(sl->spawn(std::move(p)));
    std::mt19937 rng(20261129);
    int stuck = 0, worstStuck = 0, ticks = 0, crawls = 0; vec3 at(0); bool sunk = false;
    PlayerInput in;
    for (int t = 0; t < 120 * 60; t++) {
      if (t % 15 == 0 && !loadAround(P->pos, 3)) break;
      static vec3 lastAt(0);
      if (t % 120 == 0) {   // (a new heading now and then; turned well round when it got nowhere: a cliff, a tree, the sea)
        const bool going = glm::distance(vec2(lastAt.x, lastAt.z), vec2(P->pos.x, P->pos.z)) > 2.f; lastAt = P->pos;
        in = PlayerInput(); in.mz = 1; in.sprint = rng() % 3 == 0;
        P->yaw += going ? (float)((int)(rng() % 200) - 100) / 100.f * 0.6f : 1.6f + (float)(rng() % 100) / 100.f;
      }
      in.jump = rng() % 40 == 0;
      in.crawl = rng() % 600 == 0; crawls += in.crawl;
      P->move(w, in, 1 / 60.f, MoveOpts{});
      ticks++;
      const bool inside = landInsideAt(w, P->pos.x, P->pos.y + 0.1f, P->pos.z) && landInsideAt(w, P->pos.x, P->pos.y + 0.5f, P->pos.z);
      stuck = inside ? stuck + 1 : 0;
      if (stuck > worstStuck) { worstStuck = stuck; at = P->pos; }
      if (stuck >= 6) { sunk = true; break; }
    }
    const float walked = glm::distance(vec2(start.x, start.z), vec2(P->pos.x, P->pos.z));
    check(!sunk && ticks > 60 * 60, strFormat("two minutes roaming generated Smooth land, it never sinks into it (%d ticks, %.0f blocks from the start, %d crawls; deepest stay inside the land %d ticks, at %.1f %.1f %.1f)",
                                              ticks, walked, crawls, worstStuck, at.x, at.y - B, at.z));
    sl->close();
  }
  printf("[water runs downhill]\n");
  {   // sim/worldsys.cpp: on Smooth land running water makes for the nearest drop within four cells, all round when none
    auto sl = makeLevel("SmoothWater", true, pool, bus);
    World& w = sl->world();
    const int B = dimBase(DIM_OVERWORLD) + 210;
    for (int i = 0; i < 3000 && !(w.chunk(DIM_OVERWORLD, -1, -1) && w.chunk(DIM_OVERWORLD, 1, 1)); i++) {
      w.stream({{vec3(0, B, 0), 2, false}}, 20); std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    const BlockId stone = reg().blockId("stone"), water = reg().blockId("water");
    auto run = [&](bool hole) {
      for (int x = -8; x <= 8; x++) for (int z = -8; z <= 8; z++) {
        for (int y = B - 3; y <= B + 3; y++) w.setBlock(x, y, z, AIR);
        w.setBlock(x, B - 3, z, stone); w.setBlock(x, B, z, stone);
      }
      if (hole) w.setBlock(3, B, 0, AIR);
      w.setBlock(0, B + 1, 0, water);
      for (int i = 0; i < 160; i++) sl->tick(0.05);
      auto wet = [&](int x, int z) { return reg().tLiquid[w.getBlock(x, B + 1, z)] == 1; };
      return std::array<bool, 4>{wet(1, 0), wet(2, 0), wet(-1, 0), wet(0, 1) || wet(0, -1)};
    };
    const auto h = run(true);
    check(h[0] && h[1] && !h[2] && !h[3], "a hole three cells east: the water runs only east to it (east " + std::to_string(h[0]) + std::to_string(h[1]) + ", west " + std::to_string(h[2]) + ", north/south " + std::to_string(h[3]) + ", smooth " + std::to_string(w.smooth) + ")");
    const auto f = run(false);
    check(f[0] && f[2] && f[3], "no way down in reach: it spreads all round");
    sl->close();
  }
  printf("\n%d passed, %d failed\n", passes, fails);
  return fails;
}
