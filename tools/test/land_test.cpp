// tools/test/land_test.cpp — a Smooth world's land surface (render/land_mesh.h), built from hand-made cells: closed,
// the same on both sides of a section's border, joined to cubes without a gap, never in a room, smooth on a gentle slope.
// No GL. Run: build/test_land (exit code = failures)
#include "core/init.h"
#include "core/registry.h"
#include "render/land_mesh.h"
#include "render/mesher.h"
#include "render/tree_mesh.h"
#include "render/felled_mesh.h"
#include "sim/felled.h"
#include "render/distant.h"
#include "gen/generator.h"
#include "sim/dyntree.h"
#include "assets/tileset.h"
#include "world/land.h"
#include "world/light.h"
#include "sim/level.h"
#include "sim/events.h"
#include "common/threadpool.h"
#include "sim/blockinfo.h"
#include <atomic>
#include <thread>
#include <cmath>
#include <cstdio>
#include <functional>
#include <map>
#include <set>
#include <memory>
#include <tuple>

using namespace dq;
static int fails = 0, passes = 0;
static u8 branchMetaOf(int r) { return branchMeta(r); }   // (a growing tree's branch, sim/dyntree.h)
static void check(bool ok, const std::string& what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str()); (ok ? passes : fails)++; }

using P3 = std::tuple<float, float, float>;
static P3 pos(const LandVertex& v, float ox = 0, float oy = 0, float oz = 0) { return {v.px + ox, v.py + oy, v.pz + oz}; }

// every edge of the triangles (and the extra quads) used exactly twice: a closed surface
static int openEdges(const LandMesh& m, const std::vector<std::array<P3, 4>>& quads = {}) {
  std::map<std::pair<P3, P3>, int> e;
  auto add = [&](P3 a, P3 b) { if (b < a) std::swap(a, b); e[{a, b}]++; };
  for (size_t i = 0; i + 2 < m.tris.size(); i += 3) {
    const P3 a = pos(m.tris[i]), b = pos(m.tris[i + 1]), c = pos(m.tris[i + 2]);
    add(a, b); add(b, c); add(c, a);
  }
  for (auto& q : quads) { add(q[0], q[1]); add(q[1], q[2]); add(q[2], q[0]); add(q[0], q[2]); add(q[2], q[3]); add(q[3], q[0]); }
  int bad = 0; for (auto& [k, n] : e) if (n != 2) bad++;
  return bad;
}

// fill an input from a function of the cell (section-relative -1..16 on each axis)
static void fill(LandInput& in, const std::function<void(int, int, int, i8&, BlockId&, u8&)>& f) {
  for (int y = -1; y <= 16; y++) for (int z = -1; z <= 16; z++) for (int x = -1; x <= 16; x++) {
    const int i = LandInput::idx(x, y, z);
    in.ids[i] = AIR; in.carve[i] = 0; in.meta[i] = 0; in.rgb[i] = fullSunRgb(); in.dens[i] = LAND_OPEN;
    f(x, y, z, in.dens[i], in.ids[i], in.carve[i]);
  }
  for (auto& c : in.climate) c = 128;
}

int main(int argc, char** argv) {
  CoreOptions co; co.server = true; co.userDirOverride = "/tmp/dq-land-test";
  for (int i = 1; i < argc; i++) if (std::string(argv[i]) == "--userdir" && i + 1 < argc) co.userDirOverride = argv[++i];
  { std::error_code ec; fs::remove_all(co.userDirOverride, ec); }   // (a fresh start: an old run's worlds would load instead)
  if (!initCore(co)) { printf("initCore failed\n"); return 2; }
  setvbuf(stdout, nullptr, _IOLBF, 0);   // (a crash keeps what came before it)
  const Registry& R = reg();
  {   // the block table (sim/blockinfo.h) asked for by the land's makers on many threads at once, before anyone made it:
      // made once, read whole (made in place, two threads freed it under each other: a crash in generation)
    std::atomic<int> ready{0}; std::atomic<bool> go{false}; std::atomic<long> seen{0};
    std::vector<std::thread> ts;
    for (int t = 0; t < 8; t++) ts.emplace_back([&, t] {
      ready++; while (!go) std::this_thread::yield();
      long n = 0; for (size_t i = 0; i < R.blocks.size(); i += 7) n += (binfo((BlockId)((i + t) % R.blocks.size())).f != 0) ? 1 : 0;
      n += KB().water != 0 ? 1 : 0;
      seen += n;
    });
    while (ready < 8) std::this_thread::yield();
    go = true;
    for (auto& t : ts) t.join();
    check(seen > 0, "the block table, asked for on eight threads at once, is made once and read whole");
  }
  const BlockId stone = R.blockId("stone"), bricks = R.blockId("stone_bricks"), planks = R.blockId("planks");
  auto in = std::make_unique<LandInput>();
  LandMesh m;

  // a ball of land (signed distance from its centre)
  auto ball = [&](float cx, float cy, float cz, float r) {
    return [=](int x, int y, int z, i8& d, BlockId& id, u8&) {
      const float s = std::sqrt((x + 0.5f - cx) * (x + 0.5f - cx) + (y + 0.5f - cy) * (y + 0.5f - cy) + (z + 0.5f - cz) * (z + 0.5f - cz)) - r;
      d = landEncode(s); if (s < 0) id = stone;
    };
  };
  printf("[the land's surface]\n");
  fill(*in, ball(8, 8, 8, 5.3f)); buildLandMesh(*in, m);
  check(m.tris.size() > 300 && openEdges(m) == 0, "a ball of land is one closed surface (" + std::to_string(m.tris.size() / 3) + " triangles)");
  {
    bool out = true;   // its faces look out of it
    for (size_t i = 0; i + 2 < m.tris.size(); i += 3) {
      const auto &a = m.tris[i], &b = m.tris[i + 1], &c = m.tris[i + 2];
      const float ux = b.px - a.px, uy = b.py - a.py, uz = b.pz - a.pz, vx = c.px - a.px, vy = c.py - a.py, vz = c.pz - a.pz;
      const float nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx;
      const float mx = (a.px + b.px + c.px) / 3 - 8, my = (a.py + b.py + c.py) / 3 - 8, mz = (a.pz + b.pz + c.pz) / 3 - 8;
      if (nx * mx + ny * my + nz * mz <= 0) out = false;
    }
    check(out, "its triangles face out (counter-clockwise from outside)");
  }

  // a cube on the ball's top, and a 3x3x2 block of cubes on its side: one closed surface with their open faces
  auto cubeFaces = [&](const LandInput& L, std::vector<std::array<P3, 4>>& q) {
    static const int D[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
    for (int y = 0; y < 16; y++) for (int z = 0; z < 16; z++) for (int x = 0; x < 16; x++) {
      if (L.dens[LandInput::idx(x, y, z)] != LAND_CUBE) continue;
      for (auto& d : D) {
        const i8 n = L.dens[LandInput::idx(x + d[0], y + d[1], z + d[2])];
        if (n == LAND_CUBE || landInside(n)) continue;   // (against land or a cube: hidden)
        // the face's corners on the plane between them
        const int ax = d[0] ? 0 : d[1] ? 1 : 2; const float f = d[ax] > 0 ? 1.f : 0.f;
        std::array<P3, 4> c;
        const int u = (ax + 1) % 3, v = (ax + 2) % 3;
        for (int k = 0; k < 4; k++) {
          float p[3] = {(float)x, (float)y, (float)z};
          p[ax] += f; p[u] += (k == 1 || k == 2); p[v] += (k >= 2);
          c[k] = {p[0], p[1], p[2]};
        }
        q.push_back(c);
      }
    }
  };
  {
    fill(*in, ball(8, 7, 8, 5.3f));
    // the top cell of the ball's middle column, and a block of six on its +x side
    int top = 0; for (int y = 0; y < 16; y++) if (landInside(in->dens[LandInput::idx(8, y, 8)])) top = y;
    in->dens[LandInput::idx(8, top, 8)] = LAND_CUBE; in->ids[LandInput::idx(8, top, 8)] = bricks;
    for (int y = 6; y < 8; y++) for (int z = 7; z < 10; z++) for (int x = 12; x < 15; x++) { in->dens[LandInput::idx(x, y, z)] = LAND_CUBE; in->ids[LandInput::idx(x, y, z)] = bricks; }
    buildLandMesh(*in, m);
    std::vector<std::array<P3, 4>> q; cubeFaces(*in, q);
    const int open = openEdges(m, q);
    check(open == 0, "cubes set in the land (one on top, a 3x3x2 block on its slope) join it without a gap (" + std::to_string(open) + " open edges)");
    // no land triangle lies on a cube's open face
    int onFace = 0;
    for (size_t i = 0; i + 2 < m.tris.size(); i += 3) for (auto& f : q) {
      const auto &a = m.tris[i], &b = m.tris[i + 1], &c = m.tris[i + 2];
      const float cx = (a.px + b.px + c.px) / 3, cy = (a.py + b.py + c.py) / 3, cz = (a.pz + b.pz + c.pz) / 3;
      const float lo[3] = {std::min(std::get<0>(f[0]), std::get<0>(f[2])), std::min(std::get<1>(f[0]), std::get<1>(f[2])), std::min(std::get<2>(f[0]), std::get<2>(f[2]))};
      const float hi[3] = {std::max(std::get<0>(f[0]), std::get<0>(f[2])), std::max(std::get<1>(f[0]), std::get<1>(f[2])), std::max(std::get<2>(f[0]), std::get<2>(f[2]))};
      if (cx >= lo[0] && cx <= hi[0] && cy >= lo[1] && cy <= hi[1] && cz >= lo[2] && cz <= hi[2]) onFace++;
    }
    check(onFace == 0, "no land is drawn over a cube's open face (" + std::to_string(onFace) + ")");
  }
  {   // a slab (a carved cube) on the land and beside it: the land shows its own face where the slab doesn't cover it
    fill(*in, [&](int x, int y, int z, i8& d, BlockId& id, u8&) { const float s = (y + 0.5f) - 8.f; d = landEncode(s); if (s < 0) id = stone; });
    in->dens[LandInput::idx(6, 8, 6)] = LAND_CUBE; in->ids[LandInput::idx(6, 8, 6)] = planks; in->carve[LandInput::idx(6, 8, 6)] = 0x33;   // on the land
    in->dens[LandInput::idx(9, 7, 9)] = LAND_CUBE; in->ids[LandInput::idx(9, 7, 9)] = planks; in->carve[LandInput::idx(9, 7, 9)] = 0x33;   // in its top row
    in->dens[LandInput::idx(12, 7, 12)] = LAND_CUBE; in->ids[LandInput::idx(12, 7, 12)] = bricks;                                       // a full cube there
    buildLandMesh(*in, m);
    auto facesOn = [&](int ax, float plane, float u0, float u1, float v0, float v1) {   // land triangles lying on part of a plane
      int n = 0;
      for (size_t i = 0; i + 2 < m.tris.size(); i += 3) {
        const float* p[3] = {&m.tris[i].px, &m.tris[i + 1].px, &m.tris[i + 2].px};
        bool on = true; float cu = 0, cv = 0;
        for (auto* v : p) { on = on && std::fabs(v[ax] - plane) < 1e-4f; cu += v[(ax + 1) % 3] / 3; cv += v[(ax + 2) % 3] / 3; }
        if (on && cu > u0 && cu < u1 && cv > v0 && cv < v1) n++;
      }
      return n;
    };
    check(facesOn(1, 8.f, 6, 7, 6, 7) == 2, "the land's top under a slab is drawn (the slab doesn't cover it)");
    check(facesOn(0, 10.f, 7, 8, 9, 10) == 2, "the land's side by a slab in its top row is drawn");
    check(facesOn(0, 13.f, 7, 8, 12, 13) == 0, "...but not by a full cube (it covers it)");
  }
  {   // a room of cubes dug into the land: no land inside it
    fill(*in, ball(8, 8, 8, 7.5f));
    for (int y = 5; y <= 11; y++) for (int z = 5; z <= 11; z++) for (int x = 5; x <= 11; x++) {
      const bool wall = x == 5 || x == 11 || y == 5 || y == 11 || z == 5 || z == 11;
      const int i = LandInput::idx(x, y, z);
      if (wall) { in->dens[i] = LAND_CUBE; in->ids[i] = bricks; } else { in->dens[i] = landEncode(0.5f); in->ids[i] = AIR; }
    }
    buildLandMesh(*in, m);
    int inside = 0;
    for (auto& v : m.tris) if (v.px > 6 && v.px < 11 && v.py > 6 && v.py < 11 && v.pz > 6 && v.pz < 11) inside++;
    check(inside == 0, "no land inside a room of cubes in the land (" + std::to_string(inside) + " points)");
  }
  {   // a gentle slope: one block up over ten
    fill(*in, [&](int x, int y, int z, i8& d, BlockId& id, u8&) { const float s = (y + 0.5f) - (6.f + (x + 0.5f) / 10.f); d = landEncode(s); if (s < 0) id = stone; });
    buildLandMesh(*in, m);
    float minUp = 1;
    for (size_t i = 0; i + 2 < m.tris.size(); i += 3) {
      const auto &a = m.tris[i], &b = m.tris[i + 1], &c = m.tris[i + 2];
      const float ux = b.px - a.px, uy = b.py - a.py, uz = b.pz - a.pz, vx = c.px - a.px, vy = c.py - a.py, vz = c.pz - a.pz;
      const float nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx, l = std::sqrt(nx * nx + ny * ny + nz * nz);
      if (l > 1e-6f) minUp = std::min(minUp, ny / l);
    }
    check(m.tris.size() > 100 && minUp > 0.98f, "a slope of one in ten is smooth: every triangle faces up (least " + std::to_string(minUp) + ")");
    bool nrm = true; for (auto& v : m.tris) nrm = nrm && v.ny > 100;
    check(nrm, "and its vertex normals point up");
  }

  printf("[section borders]\n");
  {   // one land over two sections side by side (and above, and at a corner): the dual points on their borders agree exactly
    auto field = [](int X, int Y, int Z) {   // (world cells)
      const float s = (Y + 0.5f) - (10.f + 3.f * std::sin(X * 0.37f) + 2.f * std::cos(Z * 0.29f + X * 0.11f));
      return landEncode(s);
    };
    int checked = 0, differ = 0;
    const int OFF[3][3] = {{16, 0, 0}, {0, 16, 0}, {16, 16, 16}};
    for (auto& o : OFF) for (int a = -1; a <= 15; a++) for (int b = -1; b <= 15; b++) {
      // dual cells on the border plane(s): A's 15 is B's -1 along each offset axis
      int m0[3] = {a, b, a}; for (int k = 0; k < 3; k++) if (o[k]) m0[k] = 15;
      float pa[3], pb[3];
      auto dA = [&](int x, int y, int z) { return field(x, y, z); };
      auto dB = [&](int x, int y, int z) { return field(x + o[0], y + o[1], z + o[2]); };
      const bool ha = landDualVertex(dA, m0[0], m0[1], m0[2], pa), hb = landDualVertex(dB, m0[0] - o[0], m0[1] - o[1], m0[2] - o[2], pb);
      if (!ha && !hb) continue;
      checked++;
      if (ha != hb || pa[0] != pb[0] + o[0] || pa[1] != pb[1] + o[1] || pa[2] != pb[2] + o[2]) differ++;
    }
    check(checked > 20 && differ == 0, "a border's points are bit for bit the same seen from either section (" + std::to_string(checked) + " checked, " + std::to_string(differ) + " differ)");
    // a ball of land where eight sections meet, each section meshed on its own: together one closed surface
    LandMesh all, part;
    for (int s = 0; s < 8; s++) {
      const int ox = (s & 1) * 16, oy = ((s >> 1) & 1) * 16, oz = ((s >> 2) & 1) * 16;
      fill(*in, [&](int x, int y, int z, i8& d, BlockId& id, u8&) {
        const float X = x + ox + 0.5f - 16, Y = y + oy + 0.5f - 16, Z = z + oz + 0.5f - 16;
        const float sd = std::sqrt(X * X + Y * Y + Z * Z) - 5.3f; d = landEncode(sd); if (sd < 0) id = stone;
      });
      buildLandMesh(*in, part);
      for (auto v : part.tris) { v.px += ox; v.py += oy; v.pz += oz; all.tris.push_back(v); }
    }
    const int open = openEdges(all);
    check(all.tris.size() > 300 && open == 0, "a ball where eight sections meet, each meshed alone, is one closed surface (" + std::to_string(open) + " open edges)");
  }

  printf("[in a world]\n");
  {   // the mesher on a Smooth world's section: its land is the land's surface, not cubes; the sea reaches the shore
    TileSet ts; loadBuiltinTiles(ts); setMeshTiles(ts);
    ThreadPool pool{8}; EventBus bus;
    auto lvFor = [&](bool smooth) {
      LevelInfo li; li.name = smooth ? "LandMeshS" : "LandMeshC"; li.seedText = "land mesh"; li.rules = json{{"_v", 1}};
      if (smooth) li.rules["smoothTerrain"] = true;
      return Level::create(userSub("saves"), li, &pool, &bus);
    };
    auto sm = lvFor(true), cl = lvFor(false);
    const int Y = dimBase(DIM_OVERWORLD) + 200;   // high up: our own floor, nothing generated near (after the level: its layout places the bands)
    auto setUp = [&](World& w) {
      for (int i = 0; i < 3000 && !(w.chunk(DIM_OVERWORLD, -1, -1) && w.chunk(DIM_OVERWORLD, 1, 1) && w.chunk(DIM_OVERWORLD, 0, 0)); i++) { w.stream({{vec3(8, Y, 8), 2, false}}, 20); std::this_thread::sleep_for(std::chrono::milliseconds(20)); }
      for (int x = -4; x < 20; x++) for (int z = -4; z < 20; z++) for (int y = Y - 2; y <= Y + 6; y++) w.setBlock(x, y, z, y <= Y ? stone : AIR);
      // a pool: water in a dip, one land cell its shore
      for (int x = 4; x < 8; x++) for (int z = 4; z < 8; z++) w.setBlock(x, Y, z, R.blockId("water"));
    };
    auto meshAt = [&](World& w, MeshOutput& out) {
      auto in = std::make_unique<MeshInput>();
      SectionKey k{DIM_OVERWORLD, 0, ((Y & 255) >> 4), 0};
      gatherMeshInput(w, k, *in);
      MesherOptions opt; opt.greedy = false; buildSectionMesh(*in, out, opt);
      return (Y & 15);
    };
    setUp(sm->world()); setUp(cl->world());
    for (int z = 3; z <= 8; z++) {   // the pool's west shore on the Smooth one: column 3 as far under the water as land in its row goes (its top just over its middle), column 2 out of it
      World& w = sm->world(); w.setDens(3, Y, z, landEncode(0.5f - 0.55f)); w.setDens(3, Y + 1, z, landEncode(1.5f - 0.55f)); w.setDens(2, Y, z, landEncode(0.5f - 0.95f)); w.setDens(2, Y + 1, z, landEncode(1.5f - 0.95f));
    }
    MeshOutput os, oc; const int ly = meshAt(sm->world(), os); meshAt(cl->world(), oc);
    auto topQuads = [&](const std::vector<ChunkVertex>& v, float h) {   // quads lying flat at height h (section-relative)
      int n = 0;
      for (size_t i = 0; i + 3 < v.size(); i += 4) {
        bool flat = true; for (int k = 0; k < 4; k++) { const float y = (float)((v[i + k].a >> 14) & 16383u) / 256.f - 16.f; flat = flat && std::fabs(y - h) < 0.01f; }
        n += flat;
      }
      return n;
    };
    printf("     (classic: %zu opaque quads, %d on top; smooth: %zu opaque; chunks %d %d)\n", oc.opaque.size() / 4, topQuads(oc.opaque, ly + 1.f), os.opaque.size() / 4,
           cl->world().chunk(DIM_OVERWORLD, 0, 0) != nullptr, sm->world().chunk(DIM_OVERWORLD, 0, 0) != nullptr);
    check(topQuads(oc.opaque, ly + 1.f) > 50 && os.land.size() > 300, "a Classic floor is cube tops; a Smooth one is the land's surface (" + std::to_string(os.land.size() / 3) + " triangles)");
    check(topQuads(os.opaque, ly + 1.f) == 0, "...and no cube tops are drawn for it");
    // the pool's surface is drawn over the land cells beside it too (one water cell each), so the shore is where the land rises out of it
    int over = 0;
    for (size_t i = 0; i + 3 < os.trans.size(); i += 4) {
      float cx = 0, cz = 0; for (int k = 0; k < 4; k++) { cx += (float)(os.trans[i + k].a & 16383u) / 256.f - 16.f; cz += (float)(os.trans[i + k].b & 16383u) / 256.f - 16.f; }
      cx /= 4; cz /= 4;
      if (cx > 3 && cx < 4 && cz > 5 && cz < 6) over++;   // (the land cell at x 3, z 5: west of the pool)
    }
    check(over == 2, "the sea reaches the shore: the water's surface is laid over the land beside it, once (both faces: " + std::to_string(over) + ")");
    {   // the foam lies along the waterline: over the land rising out of the water, not over all the water laid on the land, nor
        // out at a water cell's edge where the land under it is still deep (the pool's west shore: column 3 well under, column 2 out)
      auto foamOf = [](const ChunkVertex& v) { return (float)((v.d >> 16) & 0xFEu) / 255.f; };
      float sheetIn = 1, sheetOut = 0, waterEdge = 0; int nIn = 0, nOut = 0, nEdge = 0;
      for (size_t i = 0; i + 3 < os.trans.size(); i += 4) {
        float cx = 0, cz = 0; for (int k = 0; k < 4; k++) { cx += (float)(os.trans[i + k].a & 16383u) / 256.f - 16.f; cz += (float)(os.trans[i + k].b & 16383u) / 256.f - 16.f; }
        cx /= 4; cz /= 4; if (cz < 5 || cz > 6) continue;
        for (int k = 0; k < 4; k++) {
          const float x = (float)(os.trans[i + k].a & 16383u) / 256.f - 16.f, f = foamOf(os.trans[i + k]);
          if (cx > 3 && cx < 4 && std::fabs(x - 3.f) < 0.01f) { sheetOut = std::max(sheetOut, f); nOut++; }   // (the sheet's edge by the land out of the water)
          if (cx > 3 && cx < 4 && std::fabs(x - 4.f) < 0.01f) { sheetIn = std::min(sheetIn, 1 - f); nIn++; }   // (its edge by the water cells: the land deep under it)
          if (cx > 4 && cx < 5 && std::fabs(x - 4.f) < 0.01f) { waterEdge = std::max(waterEdge, f); nEdge++; }   // (the water cell's edge over it)
        }
      }
      check(nOut && nIn && sheetOut > 0.9f && sheetIn > 0.9f, strFormat("  foam along the waterline, where the land rises out (%.2f), none over the land deep under the water (%.2f)", sheetOut, 1 - sheetIn));
      check(nEdge && waterEdge < 0.1f, strFormat("  and no line of foam out at the water cells' edge over the deep land (%.2f)", waterEdge));
    }
    {   // a gentle beach: the water reaches over the land at an inside corner, over the next land in while its top is still
        // under the water, and once (not twice) over land between two chunks' water
      World& w = sm->world();
      const BlockId water = R.blockId("water");
      for (int x = 12; x <= 14; x++) for (int z = 12; z <= 13; z++) w.setBlock(x, Y, z, water);
      w.setBlock(14, Y, 15, water); w.setBlock(16, Y, 15, water);
      auto setTop = [&](int x, int z, float t) { w.setDens(x, Y, z, landEncode(0.5f - t)); w.setDens(x, Y + 1, z, landEncode(1.5f - t)); };
      setTop(11, 12, 0.75f); setTop(11, 13, 0.75f); setTop(10, 12, 0.6f); setTop(10, 13, 0.95f);
      auto sheets = [&](int cx, int lx, int lz) {   // quads of water laid over the land cell (lx, lz) of chunk cx (section coordinates)
        auto in = std::make_unique<MeshInput>();
        gatherMeshInput(w, SectionKey{DIM_OVERWORLD, cx, ((Y & 255) >> 4), 0}, *in);
        MeshOutput o; MesherOptions opt; opt.greedy = false; buildSectionMesh(*in, o, opt);
        int n = 0;
        for (size_t i = 0; i + 3 < o.trans.size(); i += 4) {
          float x = 0, z = 0; for (int k = 0; k < 4; k++) { x += (float)(o.trans[i + k].a & 16383u) / 256.f - 16.f; z += (float)(o.trans[i + k].b & 16383u) / 256.f - 16.f; }
          x /= 4; z /= 4;
          if (x > lx && x < lx + 1 && z > lz && z < lz + 1) n++;
        }
        return n;
      };
      const int corner = sheets(0, 11, 14), second = sheets(0, 10, 12), dry = sheets(0, 10, 13);
      const int border = sheets(0, 15, 15) + sheets(1, -1, 15);
      check(corner == 2, strFormat("the water reaches over land at an inside corner of the shore (%d faces)", corner));
      check(second == 0 && dry == 0, strFormat("  and over that land only: the water ends in it at a waterline, none is laid over the land further in (%d faces, %d)", second, dry));
      check(border == 2, strFormat("  and once over land between two chunks' water, not twice (%d faces)", border));
    }
    {   // a plant standing in the water (cattails, seagrass: the water is its cell's too) is moved onto the lake's bed with all
        // its cell drew; the water in its cell is not the plant's: it stays the lake's flat surface (it went with the plant: a
        // tilted square of water by every cattail, and a hole in the lake over it)
      World& w = sm->world();
      w.setBlock(5, Y, 5, R.blockId("cattail"), WLOG); w.setBlock(5, Y + 1, 5, R.blockId("cattail"), 1);
      w.setDens(5, Y, 5, landEncode(0.1f)); w.setDens(6, Y, 5, landEncode(0.3f));   // (the bed just under its cell's middle, sloping)
      MeshOutput o; const int py = meshAt(w, o);
      int flat = 0, moved = 0;
      for (size_t i = 0; i + 3 < o.trans.size(); i += 4) {
        float cx = 0, cz = 0; bool lvl = true;
        for (int k = 0; k < 4; k++) {
          cx += (float)(o.trans[i + k].a & 16383u) / 256.f - 16.f; cz += (float)(o.trans[i + k].b & 16383u) / 256.f - 16.f;
          lvl = lvl && std::fabs((float)((o.trans[i + k].a >> 14) & 16383u) / 256.f - 16.f - (py + 0.875f)) < 0.01f;
        }
        cx /= 4; cz /= 4;
        if (cx > 5 && cx < 6 && cz > 5 && cz < 6) (lvl ? flat : moved)++;
      }
      check(flat == 2 && moved == 0, strFormat("the water round a cattail standing in it stays the lake's flat surface (%d flat faces, %d moved with the plant)", flat, moved));
      w.setBlock(5, Y + 1, 5, AIR); w.setBlock(5, Y, 5, R.blockId("water")); w.setDens(5, Y, 5, LAND_OPEN); w.setDens(6, Y, 5, LAND_OPEN);
    }
    {   // land beside or under water fills its cell as it's drawn: the water stands against it, not in the air over a dip
        // where the land rounded off under the cell's edge (the cave pools hanging in mid-air)
      World& w = sm->world();
      const BlockId water = R.blockId("water");
      w.setBlock(2, Y + 2, 9, water);   // (a cell of water on a ledge: the land beside it and under it rounded low)
      w.setBlock(3, Y + 2, 9, R.blockId("dirt")); w.setDens(3, Y + 2, 9, landEncode(-0.1f));
      w.setBlock(2, Y + 1, 9, R.blockId("dirt")); w.setDens(2, Y + 1, 9, landEncode(-0.1f));
      w.setBlock(4, Y + 2, 9, R.blockId("dirt")); w.setDens(4, Y + 2, 9, landEncode(-0.1f));   // (not beside the water: as it was)
      auto in = std::make_unique<MeshInput>();
      gatherMeshInput(w, SectionKey{DIM_OVERWORLD, 0, ((Y & 255) >> 4), 0}, *in);
      const int ly = (Y & 15) + 2;
      const i8 beside = in->dens[MeshInput::idx(3, ly, 9)], under = in->dens[MeshInput::idx(2, ly - 1, 9)], away = in->dens[MeshInput::idx(4, ly, 9)];
      check(beside <= landEncode(-0.5f) && under <= landEncode(-0.5f) && away == landEncode(-0.1f),
            strFormat("land beside and under water fills its cell as it's drawn (%d, %d; away from it %d as stored)", (int)beside, (int)under, (int)away));
      w.setBlock(2, Y + 2, 9, AIR); w.setBlock(3, Y + 2, 9, AIR); w.setBlock(4, Y + 2, 9, AIR); w.setBlock(2, Y + 1, 9, stone);
    }
    {   // glow lichen on a cave wall of land lies on the wall's surface, not on its cell's face a hand's breadth off it
      World& w = sm->world();
      for (int z = 10; z <= 12; z++) for (int y = Y + 1; y <= Y + 3; y++) {
        w.setBlock(9, y, z, stone); w.setDens(9, y, z, landEncode(-0.3f));   // (the wall's face 0.3 past the stone's middle: x 9.8)
        w.setBlock(10, y, z, AIR); w.setDens(10, y, z, landEncode(0.7f));
      }
      w.setBlock(10, Y + 2, 11, R.blockId("glow_lichen"), 3);   // (on its west side: the wall at x 9)
      MeshOutput o; const int py = meshAt(w, o); (void)py;
      float lo = 1e9f, hi = -1e9f; int n = 0;
      for (auto* L : {&o.opaque, &o.cutout}) for (auto& v : *L) {
        const float x = (float)(v.a & 16383u) / 256.f - 16.f, z = (float)(v.b & 16383u) / 256.f - 16.f;
        if (z < 11.f || z > 12.f || x < 9.f || x > 11.f) continue;
        n++; lo = std::min(lo, x); hi = std::max(hi, x);
      }
      check(n > 0 && lo > 9.75f && hi < 9.95f, strFormat("glow lichen on a wall of land lies on its surface (x %.3f..%.3f, the wall at 9.8)", lo, hi));
      for (int z = 10; z <= 12; z++) for (int y = Y + 1; y <= Y + 3; y++) { w.setBlock(9, y, z, AIR); w.setBlock(10, y, z, AIR); w.setDens(9, y, z, LAND_OPEN); w.setDens(10, y, z, LAND_OPEN); }
    }
    {   // a cell of water is open to its middle at least: a channel a structure dug where the land's shape says ground (stored:
        // just outside, 1) is a channel with a bed and banks, not a film of water over ground filled back in to its middle
      const BlockId water = R.blockId("water");
      check(landReconcile(1, true, water, 0) == LAND_OPEN && landReconcile(4, true, water, 0) == LAND_OPEN && landReconcile(40, true, water, 0) == 40 && landReconcile(1, true, AIR, 0) == 1,
            strFormat("a cell of water reads open by half a block at least (stored 1 reads %d; 40 reads %d; air keeps 1: %d)", (int)landReconcile(1, true, water, 0), (int)landReconcile(40, true, water, 0), (int)landReconcile(1, true, AIR, 0)));
    }
    {   // a pond brim-full between level banks (a village's channel): the foam is a line at the waterline up the bank, not all
        // the water's edge white (the bank beside a corner being up out of the water whitened the corner, a block deep or not)
      MeshOutput o; meshAt(sm->world(), o);
      float edge = 0; int n = 0;
      for (size_t i = 0; i + 3 < o.trans.size(); i += 4) {
        float cx = 0, cz = 0; for (int k = 0; k < 4; k++) { cx += (float)(o.trans[i + k].a & 16383u) / 256.f - 16.f; cz += (float)(o.trans[i + k].b & 16383u) / 256.f - 16.f; }
        cx /= 4; cz /= 4; if (cx < 5 || cx > 6 || cz < 4 || cz > 5) continue;   // (the water cell at 5, 4: the pool's north bank is beside it)
        for (int k = 0; k < 4; k++) if (std::fabs((float)(o.trans[i + k].b & 16383u) / 256.f - 16.f - 4.f) < 0.01f) { edge = std::max(edge, (float)((o.trans[i + k].d >> 16) & 0xFEu) / 255.f); n++; }
      }
      check(n && edge < 0.3f, strFormat("a pond's edge at a level bank a block deep isn't white with foam (%.2f)", edge));
    }
    {   // flat ground lying a little under the water's level for cells on end (a levelled village street by a channel, a wide
        // beach): the water laid over the land ends in the land, at a waterline, never at a cell's edge in the air over it
        // (a straight white edge of water hanging over the grass)
      World& w = sm->world();
      for (int x = 8; x <= 11; x++) for (int z = 3; z <= 8; z++) { w.setDens(x, Y, z, landEncode(0.5f - 0.6f)); w.setDens(x, Y + 1, z, landEncode(1.5f - 0.6f)); }
      MeshOutput o; const int py = meshAt(w, o);
      int nearN = 0, farN = 0, hang = 0, beyond = 0; float nearLo = 1e9f, farHi = -1e9f;
      for (size_t i = 0; i + 3 < o.trans.size(); i += 4) {
        float cx = 0, cz = 0; for (int k = 0; k < 4; k++) { cx += (float)(o.trans[i + k].a & 16383u) / 256.f - 16.f; cz += (float)(o.trans[i + k].b & 16383u) / 256.f - 16.f; }
        cx /= 4; cz /= 4; if (cz < 5 || cz > 6) continue;
        for (int k = 0; k < 4; k++) {
          const float vx = (float)(o.trans[i + k].a & 16383u) / 256.f - 16.f, vy = (float)((o.trans[i + k].a >> 14) & 16383u) / 256.f - 16.f - py;
          if (cx > 8 && cx < 9 && std::fabs(vx - 8.f) < 0.01f) { nearN++; nearLo = std::min(nearLo, vy); }   // (the sheet's edge at the water)
          if (cx > 8 && cx < 9 && std::fabs(vx - 9.f) < 0.01f) { farN++; farHi = std::max(farHi, vy); if (vy > 0.875f - 0.1f) hang++; }   // (its edge a cell inland: into the bank, under the water's level)
          if (cx > 9 && cx < 11 && vy > 0.6f) beyond++;   // (and no water over the land further in)
        }
      }
      check(nearN && farN && std::fabs(nearLo - 0.875f) < 0.01f && hang == 0 && beyond == 0,
            strFormat("water laid over ground under its level ends in the bank the land makes by it, not in the air (at the water %.3f, a cell inland %.3f; %d corners not down in the land, %d further in)", nearLo, farHi, hang, beyond));
      for (int x = 8; x <= 11; x++) for (int z = 3; z <= 8; z++) { w.setDens(x, Y, z, LAND_IN); w.setDens(x, Y + 1, z, LAND_OPEN); }
    }
    {   // water that stops in the air (a pool's edge over a drop): its side is drawn for someone in the water too, so going
        // under doesn't make the water's edge vanish (it had a face for the outside only)
      World& w = sm->world();
      w.setBlock(8, Y, 5, AIR);
      MeshOutput o; meshAt(w, o);
      int out = 0, in = 0;
      for (size_t i = 0; i + 3 < o.trans.size(); i += 4) {
        float p[4][3]; bool wall = true; float cz = 0;
        for (int k = 0; k < 4; k++) {
          p[k][0] = (float)(o.trans[i + k].a & 16383u) / 256.f - 16.f; p[k][1] = (float)((o.trans[i + k].a >> 14) & 16383u) / 256.f - 16.f; p[k][2] = (float)(o.trans[i + k].b & 16383u) / 256.f - 16.f;
          wall = wall && std::fabs(p[k][0] - 8.f) < 0.01f; cz += p[k][2] / 4;
        }
        if (!wall || cz < 5 || cz > 6) continue;
        // which way it faces: (p1 - p0) x (p2 - p0), along x
        const float nx = (p[1][1] - p[0][1]) * (p[2][2] - p[0][2]) - (p[1][2] - p[0][2]) * (p[2][1] - p[0][1]);
        (nx > 0 ? out : in)++;
      }
      check(out == 1 && in == 1, strFormat("water that stops in the air has its side drawn from outside and from in the water (%d, %d)", out, in));
      w.setBlock(8, Y, 5, stone);
    }
    // a flower and a snow layer on a Smooth world's land whose top is a quarter block up in their cells: drawn on it
    {
      World& w = sm->world();
      for (int x = 1; x <= 3; x++) for (int z = 1; z <= 3; z++) { w.setDens(x, Y, z, landEncode(-0.75f)); w.setDens(x, Y + 1, z, landEncode(0.25f)); }
      w.setBlock(2, Y + 1, 2, R.blockId("flower_red")); w.setDens(2, Y + 1, 2, landEncode(0.25f));
      for (int x = 5; x <= 7; x++) for (int z = 1; z <= 3; z++) { w.setDens(x, Y, z, landEncode(-0.75f)); w.setDens(x, Y + 1, z, landEncode(0.25f)); }
      for (int x = 9; x <= 11; x++) for (int z = 1; z <= 3; z++) { w.setDens(x, Y, z, landEncode(-0.75f)); w.setDens(x, Y + 1, z, landEncode(0.25f)); }
      w.setBlock(10, Y + 1, 2, R.blockId("loose_stones")); w.setDens(10, Y + 1, 2, landEncode(0.25f));   // (a small model on the ground)
      w.setBlock(6, Y + 1, 2, R.blockId("snow_layer"), 1); w.setDens(6, Y + 1, 2, landEncode(0.25f));
      for (int x = 13; x <= 15; x++) for (int z = 1; z <= 3; z++) { w.setDens(x, Y, z, landEncode(-0.75f)); w.setDens(x, Y + 1, z, landEncode(0.25f)); }
      w.setBlock(14, Y + 1, 2, R.blockId("sugar_cane")); w.setDens(14, Y + 1, 2, landEncode(0.25f)); w.setBlock(14, Y + 2, 2, R.blockId("sugar_cane"));   // (a stack two high)
      MeshOutput o; meshAt(w, o);
      auto lowest = [&](float x0, float x1) {
        float lo = 1e9f;
        for (auto& v : o.cutout) { const float x = (float)(v.a & 16383u) / 256.f - 16.f, z = (float)(v.b & 16383u) / 256.f - 16.f, y = (float)((v.a >> 14) & 16383u) / 256.f - 16.f;
          if (x >= x0 && x <= x1 && z >= 2.f && z <= 3.f) lo = std::min(lo, y); }
        return lo;
      };
      const float land = (float)((Y + 1) & 15) + 0.25f, fl = lowest(2.f, 3.f), sn = lowest(6.f, 7.f);
      check(std::fabs(fl - land) < 1.f / 16, strFormat("a flower on Smooth land stands on its surface (%.3f, the land %.3f)", fl, land));
      { const BlockId snowB = R.blockId("snow_layer"); int painted = 0; for (auto& v : o.land) if (v.px >= 6.f && v.px <= 7.f && v.pz >= 2.f && v.pz <= 3.f) for (int k = 0; k < 3; k++) painted += v.mat[k] == snowB;
        check(sn > 1e8f && painted > 0, strFormat("a thin snow layer on it is the land's own surface there: no plate over it (%s), the land drawn as snow (%d corners)", sn > 1e8f ? "none" : "a plate", painted)); }
      const float st = lowest(10.f, 11.f);
      check(std::fabs(st - land) < 1.f / 16, strFormat("loose stones on it lie on its surface, not floating over it (%.3f)", st));
      {   // a stack of plants moves as one, by its foot: the upper piece stays on the lower (it found the land in the lower's cell and sank onto it)
        float lo = 1e9f, hi = -1e9f;
        for (auto& v : o.cutout) { const float x = (float)(v.a & 16383u) / 256.f - 16.f, z = (float)(v.b & 16383u) / 256.f - 16.f, y = (float)((v.a >> 14) & 16383u) / 256.f - 16.f;
          if (x >= 14.f && x <= 15.f && z >= 2.f && z <= 3.f) { lo = std::min(lo, y); hi = std::max(hi, y); } }
        check(std::fabs(lo - land) < 1.f / 16 && hi > lo + 1.7f, strFormat("a stack of sugar cane two high stands on the land, its upper piece on the lower (foot %.3f, top %.3f)", lo, hi));
      }
      w.setBlock(14, Y + 2, 2, AIR); w.setBlock(14, Y + 1, 2, AIR);
      {   // bamboo two high and a sea pickle (solid things set on the ground, not cubes): on the land too, not floating over it
        w.setBlock(14, Y + 1, 2, R.blockId("bamboo")); w.setDens(14, Y + 1, 2, landEncode(0.25f)); w.setBlock(14, Y + 2, 2, R.blockId("bamboo"));
        w.setBlock(10, Y + 1, 2, R.blockId("sea_pickle")); w.setDens(10, Y + 1, 2, landEncode(0.25f));
        MeshOutput o2; meshAt(w, o2);
        auto span = [&](float x0, float &lo, float &hi) { lo = 1e9f; hi = -1e9f; for (auto* L : {&o2.opaque, &o2.cutout}) for (auto& v : *L) { const float x = (float)(v.a & 16383u) / 256.f - 16.f, z = (float)(v.b & 16383u) / 256.f - 16.f, y = (float)((v.a >> 14) & 16383u) / 256.f - 16.f;
          if (x >= x0 && x <= x0 + 1 && z >= 2.f && z <= 3.f) { lo = std::min(lo, y); hi = std::max(hi, y); } } };
        float blo, bhi, plo, phi; span(14.f, blo, bhi); span(10.f, plo, phi);
        check(std::fabs(blo - land) < 1.f / 16 && bhi > blo + 1.7f, strFormat("bamboo two high stands on the land as one (foot %.3f, top %.3f)", blo, bhi));
        check(std::fabs(plo - land) < 1.f / 16, strFormat("a sea pickle sits on it (%.3f)", plo));
        w.setBlock(14, Y + 2, 2, AIR); w.setBlock(14, Y + 1, 2, AIR); w.setBlock(10, Y + 1, 2, AIR);
      }
      {   // a solid thing (a lantern) set on a slope is moved whole, not torn apart corner by corner (a shrine's cap and feet
          // stood askew); a button on the floor (a small rock) sits on the land too
        auto extent = [&]() { MeshOutput m; meshAt(w, m); float lo = 1e9f, hi = -1e9f;
          for (auto* L : {&m.opaque, &m.cutout}) for (auto& v : *L) { const float x = (float)(v.a & 16383u) / 256.f - 16.f, z = (float)(v.b & 16383u) / 256.f - 16.f, y = (float)((v.a >> 14) & 16383u) / 256.f - 16.f;
            if (x >= 10.f && x <= 11.f && z >= 2.f && z <= 3.f) { lo = std::min(lo, y); hi = std::max(hi, y); } } return std::make_pair(lo, hi); };
        w.setBlock(10, Y + 1, 2, R.blockId("lantern"));
        const auto flat = extent();
        const float tops[3] = {0.0f, 0.25f, 0.5f};   // (the land rising east under it)
        for (int i = 0; i < 3; i++) for (int z = 1; z <= 3; z++) { w.setDens(9 + i, Y, z, landEncode(0.5f - tops[i] - 1.f)); w.setDens(9 + i, Y + 1, z, landEncode(0.5f - tops[i])); }
        w.setBlock(10, Y + 1, 2, R.blockId("lantern"));
        const auto sl = extent();
        check(std::fabs((sl.second - sl.first) - (flat.second - flat.first)) < 0.02f, strFormat("a lantern set on a slope keeps its shape (%.3f tall, %.3f on the flat)", sl.second - sl.first, flat.second - flat.first));
        w.setBlock(10, Y + 1, 2, R.blockId("stone_button"), 0);
        const auto bt = extent();
        check(std::fabs(bt.first - (float)((Y + 1) & 15) - tops[1]) < 1.f / 16, strFormat("a button on the floor (a small rock) sits on the land (%.3f, the land %.3f)", bt.first, (float)((Y + 1) & 15) + tops[1]));
        w.setBlock(10, Y + 1, 2, AIR);
        for (int x = 9; x <= 11; x++) for (int z = 1; z <= 3; z++) { w.setDens(x, Y, z, landEncode(-0.75f)); w.setDens(x, Y + 1, z, landEncode(0.25f)); }
      }
      {   // a hollow log and a sculk vein lying in the woods (models with nothing to say they need holding up): on the land too
        w.setBlock(14, Y + 1, 2, R.blockId("hollow_poplar_log")); w.setDens(14, Y + 1, 2, landEncode(0.25f));
        w.setBlock(10, Y + 1, 2, R.blockId("sculk_vein")); w.setDens(10, Y + 1, 2, landEncode(0.25f));
        MeshOutput o3; meshAt(w, o3);
        auto low = [&](float x0) { float lo = 1e9f; for (auto* L : {&o3.opaque, &o3.cutout}) for (auto& v : *L) { const float x = (float)(v.a & 16383u) / 256.f - 16.f, z = (float)(v.b & 16383u) / 256.f - 16.f, y = (float)((v.a >> 14) & 16383u) / 256.f - 16.f;
          if (x >= x0 && x <= x0 + 1 && z >= 2.f && z <= 3.f) lo = std::min(lo, y); } return lo; };
        const float lg = low(14.f), vn = low(10.f);
        check(std::fabs(lg - land) < 1.f / 16 && std::fabs(vn - land) < 1.f / 16, strFormat("a hollow log and a sculk vein lie on the land, not floating over it (%.3f, %.3f; the land %.3f)", lg, vn, land));
        w.setBlock(14, Y + 1, 2, AIR); w.setBlock(10, Y + 1, 2, AIR);
      }
      {   // what isn't set on the ground stays where it is: a torch over the land with air between, a vine hanging from a
          // ceiling (both slid down onto the land under them)
        for (int x = 9; x <= 11; x++) for (int z = 9; z <= 11; z++) { w.setDens(x, Y, z, landEncode(-0.75f)); w.setDens(x, Y + 1, z, landEncode(0.25f)); }
        auto lowIn = [&](const MeshOutput& m, float x0, float z0) { float lo = 1e9f; for (auto* L : {&m.opaque, &m.cutout}) for (auto& v : *L) {
          const float x = (float)(v.a & 16383u) / 256.f - 16.f, z = (float)(v.b & 16383u) / 256.f - 16.f, y = (float)((v.a >> 14) & 16383u) / 256.f - 16.f;
          if (x >= x0 && x <= x0 + 1 && z >= z0 && z <= z0 + 1) lo = std::min(lo, y); } return lo; };
        const float row2 = (float)((Y + 2) & 15);
        w.setBlock(10, Y + 2, 10, R.blockId("torch"));
        { MeshOutput m; meshAt(w, m); const float lo = lowIn(m, 10.f, 10.f); check(lo >= row2 - 0.01f, strFormat("a torch over the land with air between stays in its cell (%.3f, its floor %.3f)", lo, row2)); }
        w.setBlock(10, Y + 3, 10, stone); w.setBlock(10, Y + 2, 10, R.blockId("cave_vines"));
        { MeshOutput m; meshAt(w, m); const float lo = lowIn(m, 10.f, 10.f); check(lo >= row2 - 0.01f, strFormat("  nor does a vine hanging from a ceiling (%.3f)", lo)); }
        w.setBlock(10, Y + 2, 10, AIR); w.setBlock(10, Y + 3, 10, AIR);
        // a flower in a cell the land rises past the middle of: the land isn't painted with the flower, and picking it
        // leaves the land as it was, not a hollow
        const BlockId flower = R.blockId("flower_red");
        w.setBlock(10, Y + 1, 10, flower); w.setDens(10, Y + 1, 10, landEncode(-0.2f)); w.setDens(10, Y + 2, 10, landEncode(0.8f));
        { MeshOutput m; meshAt(w, m); int painted = 0; for (auto& v : m.land) for (int k = 0; k < 3; k++) painted += v.mat[k] == flower;
          check(painted == 0, strFormat("the land the flower stands in is drawn as ground, not the flower (%d corners)", painted)); }
        w.setBlock(10, Y + 1, 10, AIR);
        { const i8 d = w.getDens(10, Y + 1, 10); check(d > 0 && d <= 2, strFormat("  picking it leaves the land where it was, not a hollow (%d)", (int)d)); }
        // farmland on the land: the land, not a box drawn over it as well
        w.setBlock(10, Y, 10, R.blockId("farmland"));
        { MeshOutput m; meshAt(w, m); int boxTop = 0; const float top = (float)(Y & 15) + 15.f / 16;
          for (auto* L : {&m.opaque, &m.cutout}) for (size_t i = 0; i + 3 < L->size(); i += 4) { bool on = true;
            for (int k = 0; k < 4; k++) { const ChunkVertex& v = (*L)[i + k]; const float x = (float)(v.a & 16383u) / 256.f - 16.f, z = (float)(v.b & 16383u) / 256.f - 16.f, y = (float)((v.a >> 14) & 16383u) / 256.f - 16.f;
              on = on && x >= 10.f && x <= 11.f && z >= 10.f && z <= 11.f && std::fabs(y - top) < 0.01f; }
            boxTop += on; }
          check(boxTop == 0, strFormat("farmland on Smooth land is the land, not a box drawn over it too (%d box tops)", boxTop)); }
        w.setBlock(10, Y, 10, stone);
        // a torch on the land lights it: the land round it takes the torch's light (owner: "torches don't show light")
        w.setBlock(6, Y + 1, 10, R.blockId("torch"));
        if (auto* le = w.system<LightEngine>()) for (int k = 0; k < 4000 && le->busy(); k++) le->flush(w);   // (light changes wait for the tick)
        { MeshOutput m; meshAt(w, m); int best = 0, near = 0; const float fy = (float)((Y + 1) & 15);
          for (auto& v : m.land) if (std::fabs(v.px - 6.5f) < 1.6f && std::fabs(v.pz - 10.5f) < 1.6f && std::fabs(v.py - fy) < 1.2f) {
            near++; const u32 b = v.lit; best = std::max<int>(best, (int)std::max({(b >> 10) & 31u, (b >> 5) & 31u, b & 31u})); }
          check(near > 0 && best >= 20, strFormat("a torch on Smooth land lights the land round it (block light %d of 31, %d corners; the torch cell %d, the floor cell under it %d)", best, near, w.getLight(6, Y + 1, 10) & 15, w.getLight(6, Y, 10) & 15)); }
        w.setBlock(6, Y + 1, 10, AIR);
      }
    }
    // a lantern set a quarter block east in its cell (world/placement.h) is drawn there
    {
      World& w = cl->world();
      w.setBlock(10, Y + 1, 10, R.blockId("lantern"));
      auto centre = [&]() {
        MeshOutput o; meshAt(w, o);
        double sx = 0; int n = 0;
        for (auto& v : o.cutout) { const float x = (float)(v.a & 16383u) / 256.f - 16.f, y = (float)((v.a >> 14) & 16383u) / 256.f - 16.f;
          if (x > 9.5f && x < 11.5f && y > (Y & 15) + 0.9f) { sx += x; n++; } }
        return n ? sx / n : -1.0;
      };
      const double c0 = centre();
      PlaceRec r; r.dx = 4; w.setPlaceRec(10, Y + 1, 10, r);
      const double c1 = centre();
      check(c0 > 0 && std::fabs(c1 - c0 - 0.25) < 0.02, strFormat("a lantern set a quarter block east in its cell is drawn there (%.3f)", c1 - c0));
    }
    printf("[trees drawn as grown wood and leafy crowns]\n");
    {
      World& w = cl->world();
      const BlockId BR = R.blockId("oak_branch"), LV = R.blockId("leaves");
      const int ly = (Y + 1) & 15;   // (section-local y of the row over the floor)
      for (int x = 9; x <= 15; x++) for (int z = 0; z <= 15; z++) for (int y = Y + 1; y <= Y + 6; y++) w.setBlock(x, y, z, AIR);
      auto cellMesh = [&](int x, int y, int z, int foliage, std::vector<ChunkVertex>& got) {   // one cell's geometry alone
        auto in = std::make_unique<MeshInput>();
        gatherMeshInput(w, SectionKey{DIM_OVERWORLD, 0, ((Y & 255) >> 4), 0}, *in);
        MeshOutput o; MesherOptions opt; opt.greedy = false; opt.foliage = (u8)foliage;
        auto tiles = meshTilesSnapshot();
        MeshCtx c(*in, o, opt, R, tiles.get());
        const int sy = y - (Y & ~15) ;
        const BlockId id = in->ids[MeshInput::idx(x, sy, z)]; const u8 m = in->meta[MeshInput::idx(x, sy, z)];
        got.clear();
        const bool drew = R.tLeaves[id] ? emitLeafCluster(c, got, id, x, sy, z, m) : emitTreeWood(c, got, id, x, sy, z, m);
        return drew;
      };
      auto P = [](const ChunkVertex& v) { return vec3((float)(v.a & 16383u) / 256.f - 16.f, (float)((v.a >> 14) & 16383u) / 256.f - 16.f, (float)(v.b & 16383u) / 256.f - 16.f); };
      std::vector<ChunkVertex> g;
      // a branch joined up and east: it reaches both those faces
      w.setBlock(11, Y + 1, 3, BR, branchMetaOf(3)); w.setBlock(11, Y + 2, 3, BR, branchMetaOf(2)); w.setBlock(12, Y + 1, 3, BR, branchMetaOf(2));
      const bool a = cellMesh(11, Y + 1, 3, 2, g);
      float maxX = -1e9f, maxY = -1e9f, minY = 1e9f;
      for (auto& v : g) { const vec3 p = P(v); maxX = std::max(maxX, p.x); maxY = std::max(maxY, p.y); minY = std::min(minY, p.y); }
      check(a && g.size() >= 4 * 8 && maxX > 12.f - 0.02f && maxY > ly + 1.f - 0.02f, strFormat("a grown branch joined up and east reaches both faces (%zu quads, to x %.3f, y %.3f of %d)", g.size() / 4, maxX, maxY, ly + 1));
      check(maxX < 12.f + 0.02f && maxY < ly + 1.f + 0.02f, "  and stops at them (its neighbours draw their own halves)");
      check(minY > ly - 0.02f, strFormat("  and it stands on the floor block, not through it (lowest %.3f)", minY));
      // a branch whose only wood is across an edge (up and east at once): it reaches that edge
      for (int x = 11; x <= 12; x++) for (int y = Y + 1; y <= Y + 2; y++) w.setBlock(x, y, 3, AIR);
      w.setBlock(11, Y + 3, 8, BR, branchMetaOf(2)); w.setBlock(12, Y + 4, 8, BR, branchMetaOf(2));
      cellMesh(11, Y + 3, 8, 2, g);
      maxX = maxY = -1e9f;
      for (auto& v : g) { const vec3 p = P(v); maxX = std::max(maxX, p.x); maxY = std::max(maxY, p.y); }
      check(maxX > 12.f - 0.05f && maxY > ((Y + 3) & 15) + 1.f - 0.05f, strFormat("a grown branch whose wood goes on across an edge reaches it (to x %.3f, y %.3f)", maxX, maxY));
      // a branch a whole block thick (an old grown tree's trunk): drawn round, as wide as its cell (it was a square block)
      w.setBlock(13, Y + 3, 3, BR, branchMetaOf(8)); w.setBlock(13, Y + 4, 3, BR, branchMetaOf(8));
      { const bool round = cellMesh(13, Y + 3, 3, 2, g); int corner = 0; for (auto& v : g) { const vec3 p = P(v); if ((std::fabs(p.x - 13.f) < 0.01f || std::fabs(p.x - 14.f) < 0.01f) && (std::fabs(p.z - 3.f) < 0.01f || std::fabs(p.z - 4.f) < 0.01f)) corner++; }
        check(round && !g.empty() && corner == 0, strFormat("a branch a whole block thick is drawn round (%zu quads, %d at the cell's corners)", g.size() / 4, corner)); }
      w.setBlock(14, Y + 3, 3, BR, branchMetaOf(8));   // (one beside it: a terrain 27 trunk spread over the cells round it)
      { const bool round2 = cellMesh(13, Y + 3, 3, 2, g); check(!round2, "  but two side by side (a terrain 27 trunk) are drawn as the cubes they were, not a bundle of pipes"); }
      w.setBlock(14, Y + 3, 3, AIR);
      // a lone leaf block: leafy cards past its cell at High; cubes at Low
      w.setBlock(14, Y + 4, 13, LV);
      const bool hi = cellMesh(14, Y + 4, 13, 2, g);
      int out = 0; for (auto& v : g) { const vec3 p = P(v); if (p.x < 14.f - 0.05f || p.x > 15.f + 0.05f || p.z < 13.f - 0.05f || p.z > 14.f + 0.05f) out++; }
      check(hi && g.size() / 4 >= 3 * 2 && out > 0, strFormat("a leaf block at High is leafy cards reaching past its cell (%zu quads, %d corners outside)", g.size() / 4, out));
      const bool med = cellMesh(14, Y + 4, 13, 1, g); const size_t medQ = g.size() / 4;
      const bool lo = cellMesh(14, Y + 4, 13, 0, g);
      check(med && medQ >= 3 * 2 && !lo, strFormat("  Medium: three cards (%zu quads); Low: a cube, as before", medQ));
      // a leaf with leaves all round it draws nothing (none of it shows)
      for (int dx = -1; dx <= 1; dx++) for (int dy = -1; dy <= 1; dy++) for (int dz = -1; dz <= 1; dz++) w.setBlock(10 + dx, Y + 4 + dy, 12 + dz, LV);
      const bool buried = cellMesh(10, Y + 4, 12, 2, g);
      check(buried && g.empty(), strFormat("  a leaf buried in leaves draws nothing (%zu quads)", g.size() / 4));
      // Smooth: a trunk's foot reaches down to the land's surface (a quarter block up in its cell)
      World& s = sm->world();
      for (int x = 9; x <= 11; x++) for (int z = 5; z <= 7; z++) { s.setDens(x, Y, z, landEncode(-0.75f)); s.setDens(x, Y + 1, z, landEncode(0.25f)); }
      s.setBlock(10, Y + 1, 6, BR, branchMetaOf(4)); s.setDens(10, Y + 1, 6, landEncode(0.25f)); s.setBlock(10, Y + 2, 6, BR, branchMetaOf(4));
      {
        auto in = std::make_unique<MeshInput>();
        gatherMeshInput(s, SectionKey{DIM_OVERWORLD, 0, ((Y & 255) >> 4), 0}, *in);
        MeshOutput o; MesherOptions opt; opt.greedy = false;
        auto tiles = meshTilesSnapshot();
        MeshCtx c(*in, o, opt, R, tiles.get());
        const int sy = (Y + 1) - (Y & ~15);
        const bool drew = emitTreeWood(c, g, BR, 10, sy, 6, in->meta[MeshInput::idx(10, sy, 6)]);
        float lowY = 1e9f; for (auto& v : g) lowY = std::min(lowY, P(v).y);
        const float land = ly + 0.25f;
        check(drew && std::fabs(lowY - land) < 1.f / 16, strFormat("on Smooth land a trunk's foot reaches down to the land's surface (%.3f, the land %.3f)", lowY, land));
      }
    }
    {   // a crystal growing under a ceiling of blocks (air under it) hangs from it, its foot on the ceiling's face; on a floor
        // it stands on it (it stood upright in the air under the ceiling, floating)
      World& w = cl->world();
      const BlockId cry = R.blockId("red_crystal_cluster");
      for (int x = 3; x <= 5; x++) for (int z = 12; z <= 14; z++) for (int y = Y + 1; y <= Y + 5; y++) w.setBlock(x, y, z, AIR);
      w.setBlock(4, Y + 4, 13, stone); w.setBlock(4, Y + 3, 13, cry);
      auto feet = [&](float at) { MeshOutput m; meshAt(w, m); int n = 0; for (auto* L : {&m.cutout}) for (auto& v : *L) {   // (the crystal's: not the stone's faces)
        const float x = (float)(v.a & 16383u) / 256.f - 16.f, z = (float)(v.b & 16383u) / 256.f - 16.f, y = (float)((v.a >> 14) & 16383u) / 256.f - 16.f;
        if (x >= 4.f && x <= 5.f && z >= 13.f && z <= 14.f && std::fabs(y - at) < 0.02f) n++; } return n; };
      const float ly = (float)((Y + 3) & 15);
      const int hung = feet(ly + 1.f), floorFeet = feet(ly);
      w.setBlock(4, Y + 4, 13, AIR); w.setBlock(4, Y + 2, 13, stone);
      const int stood = feet(ly);
      check(cry && hung >= 4 && floorFeet < hung && stood >= 4, strFormat("a crystal under a ceiling hangs from it, its foot on it (%d corners there, %d of its tip at the floor); on a floor it stands (%d)", hung, floorFeet, stood));
      w.setBlock(4, Y + 3, 13, AIR); w.setBlock(4, Y + 2, 13, AIR);
    }
    {   // a cactus, a pumpkin and a melon are round shapes, not cubes: nothing of them on their cell's square edges
      World& w = cl->world();
      int bad = 0, n = 0; std::string why;
      for (const char* k : {"cactus", "pumpkin", "melon"}) {
        for (int x = 2; x <= 4; x++) for (int z = 2; z <= 4; z++) for (int y = Y + 1; y <= Y + 3; y++) w.setBlock(x, y, z, AIR);
        w.setBlock(3, Y, 3, R.blockId("sand")); w.setBlock(3, Y + 1, 3, R.blockId(k));
        MeshOutput m; meshAt(w, m); int here = 0, edge = 0;
        for (auto* L : {&m.opaque, &m.cutout}) for (auto& v : *L) {
          const float x = (float)(v.a & 16383u) / 256.f - 16.f, z = (float)(v.b & 16383u) / 256.f - 16.f, y = (float)((v.a >> 14) & 16383u) / 256.f - 16.f;
          if (x < 2.99f || x > 4.01f || z < 2.99f || z > 4.01f || y < (float)((Y + 1) & 15) + 0.01f || y > (float)((Y + 1) & 15) + 1.2f) continue;   // (in its own cell, over the sand's top)
          here++; if ((std::fabs(x - 3.f) < 0.01f || std::fabs(x - 4.f) < 0.01f) && (std::fabs(z - 3.f) < 0.01f || std::fabs(z - 4.f) < 0.01f)) edge++;
        }
        n++; if (here < 40 || edge > 0) { bad++; why += strFormat(" %s(%d drawn, %d at corners)", k, here, edge); }
        w.setBlock(3, Y + 1, 3, AIR); w.setBlock(3, Y, 3, stone);
      }
      check(bad == 0, strFormat("a cactus, a pumpkin and a melon are round shapes, not cubes (%d of %d wrong:%s)", bad, n, why.c_str()));
    }
    {   // a band's edge, the band under it not here yet: its rock runs on into it, no lid of land across it at the border (a
        // crease along every cave there: the owner's "broken seam" where the Underworld meets the Overworld)
      World& w = sm->world();
      const int top = dimBase(DIM_OVERWORLD) + DIM_H - 1, over = dimOfY(top + 1);
      int cx = -9; for (int t = -2; t <= 2 && cx == -9; t++) if (w.chunk(DIM_OVERWORLD, t, 0) && !w.chunk(over, t, 0)) cx = t;
      if (cx == -9) cx = 0;
      std::vector<std::pair<ivec3, BlockId>> was;
      for (int x = cx * 16 - 1; x <= cx * 16 + 16; x++) for (int z = -1; z <= 16; z++) for (int y = top - 3; y <= top; y++) { was.push_back({ivec3(x, y, z), w.getBlock(x, y, z)}); w.setBlock(x, y, z, stone, 0, SetFlags::NoRemesh); w.setDens(x, y, z, LAND_IN, SetFlags::NoRemesh); }
      auto in = std::make_unique<MeshInput>();
      gatherMeshInput(w, SectionKey{DIM_OVERWORLD, cx, SECS - 1, 0}, *in);
      MeshOutput o; MesherOptions opt; opt.greedy = false; buildSectionMesh(*in, o, opt);
      int lid = 0;
      for (size_t i = 0; i + 2 < o.land.size(); i += 3) { bool flat = true; for (int k = 0; k < 3; k++) flat = flat && o.land[i + k].py > 15.5f; lid += flat; }
      check(w.chunk(over, cx, 0) == nullptr && lid == 0, strFormat("a band's edge with the band over it not here yet: no lid of land across the border (%d triangles; over it %s)", lid, w.chunk(over, cx, 0) ? "loaded" : "not here"));
      for (auto& [p, b] : was) { w.setBlock(p.x, p.y, p.z, b, 0, SetFlags::NoRemesh); w.setDens(p.x, p.y, p.z, LAND_IN, SetFlags::NoRemesh); }
    }
    printf("[a felled tree falls as it stood]\n");
    {
      World& w = cl->world();
      const BlockId BR = R.blockId("oak_branch"), LV = R.blockId("leaves");
      for (int x = 9; x <= 19; x++) for (int z = 0; z <= 15; z++) for (int y = Y + 1; y <= Y + 12; y++) w.setBlock(x, y, z, AIR);
      // a little grown tree on the floor, over a chunk's edge and a section's top: a trunk a whole block thick at its foot,
      // a limb joined across an edge, leaves round both tips
      std::vector<std::array<int, 4>> logs, leaves;
      const int TR[8] = {8, 6, 5, 4, 3, 2, 2, 1};
      for (int i = 0; i < 8; i++) { w.setBlock(15, Y + 1 + i, 8, BR, branchMetaOf(TR[i])); logs.push_back({15, Y + 1 + i, 8, (int)BR}); }
      w.setBlock(16, Y + 6, 8, BR, branchMetaOf(2)); logs.push_back({16, Y + 6, 8, (int)BR});
      for (const ivec3 l : {ivec3(15, Y + 9, 8), ivec3(14, Y + 8, 8), ivec3(16, Y + 8, 8), ivec3(15, Y + 8, 7), ivec3(15, Y + 8, 9), ivec3(17, Y + 6, 8), ivec3(16, Y + 7, 8), ivec3(16, Y + 6, 9)}) {
        w.setBlock(l.x, l.y, l.z, LV); leaves.push_back({l.x, l.y, l.z, (int)LV});
      }
      using Q = std::tuple<int, int, int>;
      struct Got { std::multiset<Q> wood, leaf; int cards = 0, cubes = 0, corner = 0, cap = 0; float lowY = 1e9f; };
      const float floorY = (float)(Y + 1);
      auto take = [&](const MeshOutput& o, vec3 org, Got& g) {
        auto P = [&](const ChunkVertex& v) { return org + vec3((float)(v.a & 16383u) / 256.f - 16.f, (float)((v.a >> 14) & 16383u) / 256.f - 16.f, (float)(v.b & 16383u) / 256.f - 16.f); };
        auto key = [](vec3 p) { return Q((int)std::lround(p.x * 256), (int)std::lround(p.y * 256), (int)std::lround(p.z * 256)); };
        for (size_t i = 0; i + 3 < o.opaque.size(); i += 4) {
          int low = 0;
          for (int k = 0; k < 4; k++) {
            const vec3 p = P(o.opaque[i + k]);
            if (p.y > floorY + 0.01f) g.wood.insert(key(p)); else if (p.y > floorY - 0.01f) low++;   // (over the floor: the tree alone)
            g.lowY = std::min(g.lowY, p.y);
            if (p.y > floorY - 0.01f && p.y < floorY + 1.01f && (std::fabs(p.x - 15.f) < 0.01f || std::fabs(p.x - 16.f) < 0.01f) && (std::fabs(p.z - 8.f) < 0.01f || std::fabs(p.z - 9.f) < 0.01f)) g.corner++;
          }
          if (low == 4) g.cap++;   // (a quad flat on the floor's level)
        }
        for (auto& v : o.cutout) { g.leaf.insert(key(P(v))); (((v.a >> 28) & 7u) == (u32)NORMAL_NONE ? g.cards : g.cubes)++; }
      };
      auto standing = [&](int foliage) {
        Got g;
        for (int cx = 0; cx <= 1; cx++) for (int sy = ((Y & 255) >> 4); sy <= ((Y & 255) >> 4) + 1; sy++) {
          auto in = std::make_unique<MeshInput>();
          gatherMeshInput(w, SectionKey{DIM_OVERWORLD, cx, sy, 0}, *in);
          if (in->empty) continue;
          MeshOutput o; MesherOptions opt; opt.greedy = false; opt.foliage = (u8)foliage; buildSectionMesh(*in, o, opt);
          take(o, in->origin(), g);
        }
        return g;
      };
      const Got s2 = standing(2), s0 = standing(0);
      // felled: its records, the blocks out of the world, the mesh built from the records alone
      const ivec3 stump(15, Y + 1, 8);
      const std::vector<FelledBlock> fb = felledBlocks(w, logs, leaves);
      Entity* ft = spawnFallingTree(*cl, w.realm, fb, stump, 0.f, {});
      const json bl = ft ? ft->data.value("blocks", json::array()) : json::array();
      if (ft) ft->removed = true;
      for (auto& l : logs) w.setBlock(l[0], l[1], l[2], AIR);
      for (auto& l : leaves) w.setBlock(l[0], l[1], l[2], AIR);
      int pieces = 0;
      auto felled = [&](int foliage) {
        Got g; pieces = 0;
        felledMeshInputs(felledCells(bl, stump), &w, [&](ivec3 corner, const MeshInput& in) {
          MeshOutput o; MesherOptions opt; opt.greedy = false; opt.foliage = (u8)foliage; buildSectionMesh(in, o, opt);
          take(o, vec3(corner), g); pieces++;
          if (!o.land.empty()) g.corner += 1000;   // (no land in it)
        });
        return g;
      };
      const Got f2 = felled(2);
      check(bl.size() == logs.size() + leaves.size() && pieces >= 3, strFormat("a felled tree's records are meshed a section at a time (%zu records, %d pieces)", bl.size(), pieces));
      check(!f2.wood.empty() && f2.corner == 0, strFormat("  its wood comes out round: nothing on the corners of its trunk's cell (%zu corners of wood, %d there)", f2.wood.size(), f2.corner));
      check(!s2.wood.empty() && f2.wood == s2.wood, strFormat("  the same wood as it stood, joins and all (%zu corners felled, %zu standing)", f2.wood.size(), s2.wood.size()));
      check(std::fabs(f2.lowY - floorY) < 0.01f && f2.cap >= 1, strFormat("  its foot as it stood on the floor, end grain under it now (lowest %.3f of %.0f, %d quads under)", f2.lowY, floorY, f2.cap));
      check(f2.cards > 0 && f2.cubes == 0 && f2.leaf == s2.leaf, strFormat("  its leaves the same leafy cards (%d corners of cards felled, %d standing)", f2.cards, s2.cards));
      const Got f0 = felled(0);
      check(f0.cards == 0 && f0.cubes > 0 && f0.leaf == s0.leaf && f0.wood == s0.wood, strFormat("  at Low foliage its leaves the same cubes (%d corners felled, %d standing)", f0.cubes, s0.cubes));
    }
    printf("[3D foliage]\n");
    {
      World& w = cl->world();
      const BlockId TG = R.blockId("tall_grass"), FL = R.blockId("flower_red");
      const int ly = (Y + 1) & 15, sy = (Y + 1) - (Y & ~15);
      auto P = [](const ChunkVertex& v) { return vec3((float)(v.a & 16383u) / 256.f - 16.f, (float)((v.a >> 14) & 16383u) / 256.f - 16.f, (float)(v.b & 16383u) / 256.f - 16.f); };
      auto crossMesh = [&](World& ww, int x, int z, int foliage, bool detail, std::vector<ChunkVertex>& got) {
        auto in = std::make_unique<MeshInput>();
        gatherMeshInput(ww, SectionKey{DIM_OVERWORLD, 0, ((Y & 255) >> 4), 0}, *in);
        MeshOutput o; MesherOptions opt; opt.greedy = false; opt.foliage = (u8)foliage; opt.detail = detail;
        auto tiles = meshTilesSnapshot();
        MeshCtx c(*in, o, opt, R, tiles.get());
        got.clear();
        emitCross(c, got, in->ids[MeshInput::idx(x, sy, z)], x, sy, z, in->meta[MeshInput::idx(x, sy, z)]);
      };
      for (int x = 0; x <= 8; x++) for (int z = 12; z <= 15; z++) w.setBlock(x, Y + 1, z, AIR);
      w.setBlock(1, Y + 1, 13, TG);
      std::vector<ChunkVertex> hi, lo, flat;
      crossMesh(w, 1, 13, 2, true, hi); crossMesh(w, 1, 13, 0, true, lo); crossMesh(w, 1, 13, 2, false, flat);
      bool same = lo.size() == flat.size();
      for (size_t i = 0; same && i < lo.size(); i++) same = lo[i].a == flat[i].a && lo[i].b == flat[i].b && lo[i].c == flat[i].c;
      bool hiFlat = hi.size() == flat.size();
      for (size_t i = 0; hiFlat && i < hi.size(); i++) hiFlat = hi[i].a == flat[i].a && hi[i].b == flat[i].b;
      check(!hiFlat && same, strFormat("tall grass at High is 3D (%zu quads, not the flat cross's %zu); at Low exactly the flat cross (%zu quads, %s)", hi.size() / 4, flat.size() / 4, lo.size() / 4, same ? "the same" : "different"));
      // flowers each their own size (and lean): their tops not all the same height, their feet on the floor
      std::set<int> tops; float lowest = 1e9f;
      for (int k = 0; k < 6; k++) {
        w.setBlock(2 + k, Y + 1, 14, FL);
        std::vector<ChunkVertex> g; crossMesh(w, 2 + k, 14, 2, true, g);
        float top = -1e9f; for (auto& v : g) { const vec3 p = P(v); top = std::max(top, p.y); lowest = std::min(lowest, p.y); }
        tops.insert((int)std::lround(top * 64));
      }
      check(tops.size() >= 4 && std::fabs(lowest - ly) < 1.f / 32, strFormat("flowers grow each its own size (%zu heights of 6), their feet on the floor (%.3f)", tops.size(), lowest));
      // on a Smooth world's slope a flower leans with the land (downhill, as its surface faces)
      World& s = sm->world();
      auto setTop = [&](int x, int z, float t) { s.setDens(x, Y, z, landEncode(-(0.5f + t))); s.setDens(x, Y + 1, z, landEncode(0.5f - t)); };
      for (int x = 11; x <= 15; x++) for (int z = 9; z <= 11; z++) setTop(x, z, 0.25f);
      s.setBlock(13, Y + 1, 10, FL); setTop(13, 10, 0.25f);
      auto lean = [&]() {   // its upper half's middle over its lower half's, along x
        MeshOutput o; meshAt(s, o);
        std::vector<vec3> ps; for (auto& v : o.cutout) { const vec3 p = P(v); if (p.x > 12.4f && p.x < 13.6f && p.z > 9.4f && p.z < 10.6f && p.y > ly - 0.6f && p.y < ly + 1.5f) ps.push_back(p); }
        float y0 = 1e9f, y1 = -1e9f; for (auto& p : ps) { y0 = std::min(y0, p.y); y1 = std::max(y1, p.y); }
        double up = 0, dn = 0; int nu = 0, nd = 0;
        for (auto& p : ps) { if (p.y > (y0 + y1) / 2) { up += p.x; nu++; } else { dn += p.x; nd++; } }
        return (nu && nd) ? (float)(up / nu - dn / nd) : 0.f;
      };
      const float flatLean = lean();
      for (int z = 9; z <= 11; z++) { setTop(12, z, 0.45f); setTop(13, z, 0.25f); setTop(14, z, 0.05f); }   // (falling toward +x)
      const float slopeLean = lean();
      check(slopeLean - flatLean > 0.025f, strFormat("on a Smooth slope a flower leans downhill with the land (%.3f against %.3f on the flat)", slopeLean, flatLean));
      s.setBlock(13, Y + 1, 10, AIR); setTop(13, 10, 0.25f);   // (it's done)
      check(slopeLean - flatLean < 0.2f, strFormat("  but not far: a plant grows up, a little with the slope (%.3f)", slopeLean - flatLean));
      {   // a tuft of grass across a slope: its foot on the land all along, not level over it
        s.setBlock(13, Y + 1, 10, TG); setTop(13, 10, 0.25f);   // (in the middle of the slope: the pool by z 12 lies a block lower)
        MeshOutput o; meshAt(s, o);
        std::vector<vec3> ps; for (auto& v : o.cutout) { const vec3 p = P(v); if (p.x > 12.3f && p.x < 13.7f && p.z > 9.3f && p.z < 10.7f && p.y > ly - 0.6f && p.y < ly + 1.5f) ps.push_back(p); }
        float y0 = 1e9f; for (auto& p : ps) y0 = std::min(y0, p.y);
        auto landAt = [&](float x) { return ly + std::clamp(0.25f - (x - 13.5f) * 0.2f, 0.05f, 0.45f); };   // (between the columns' middles)
        int foot = 0, off = 0; float worst = 0;
        for (auto& p : ps) if (p.y < y0 + 0.1f) { foot++; const float d = std::fabs(p.y - landAt(p.x)); worst = std::max(worst, d); if (d > 1.f / 16) off++; }
        check(foot > 4 && off == 0, strFormat("  a tuft's foot follows the slope under it (%d of %d foot corners off the land, at most %.3f)", off, foot, worst));
      }
      {   // snow lying where the land rises past the middle of its cell (that cell is the land's): on the land's top, not buried
        for (int x = 0; x <= 4; x++) for (int z = 12; z <= 15; z++) { s.setBlock(x, Y + 1, z, stone); s.setDens(x, Y, z, landEncode(-1.3f)); s.setDens(x, Y + 1, z, landEncode(-0.3f)); s.setDens(x, Y + 2, z, landEncode(0.7f)); }   // (the land risen past the middle of the row over the floor)
        s.setBlock(2, Y + 1, 13, R.blockId("snow_layer"), 0); s.setDens(2, Y + 1, 13, landEncode(-0.3f));
        MeshOutput o; meshAt(s, o);
        float lo = 1e9f; for (auto& v : o.cutout) { const vec3 p = P(v); if (p.x >= 2.f && p.x <= 3.f && p.z >= 13.f && p.z <= 14.f) lo = std::min(lo, p.y); }
        { const BlockId snowB = R.blockId("snow_layer"); int painted = 0; for (auto& v : o.land) if (v.px >= 2.f && v.px <= 3.f && v.pz >= 13.f && v.pz <= 14.f) for (int k = 0; k < 3; k++) painted += v.mat[k] == snowB;
          check(lo > 1e8f && painted > 0, strFormat("  snow where the land rises past its cell's middle is the land's surface there (%s plate, %d corners as snow)", lo > 1e8f ? "no" : "a", painted)); }
      }
    }
    printf("[the far land]\n");
    {   // a Smooth world's far tiles: the land's top sloped (no steps), walls only where it falls away; a Classic one as ever
      auto colours = lod::makeColorTable(ts);
      auto farTiles = [&](bool smooth, int& tops, int& sloped, int& walls) {
        WorldGenOptions o; o.seed = 4242; o.genVersion = 27; o.smooth = smooth;
        auto gen = std::make_shared<WorldGen>(o);
        tops = sloped = walls = 0;
        for (int t = 0; t < 4; t++) {
          lod::TileInput in; in.dim = DIM_OVERWORLD; in.L = 2; in.tx = t % 2 + 3; in.tz = t / 2 - 1; in.gen = gen; in.colors = colours;
          lod::TileOutput out; lod::buildTile(in, out);
          for (size_t i = 0; i + 3 < out.verts.size(); i += 4) {
            const int face = (out.verts[i].pk >> 4) & 7;
            if ((face == 2 && (out.verts[i].pk & 1)) || (out.verts[i].pk & 8)) continue;   // (the land only: not water's flat surface, nor the woods' canopy of leaves)
            if (face == 2) {
              tops++;
              i16 lo = out.verts[i].y, hi = lo; for (int k = 1; k < 4; k++) { lo = std::min(lo, out.verts[i + k].y); hi = std::max(hi, out.verts[i + k].y); }
              if (hi - lo > 0) sloped++;
            } else if (face != 3) walls++;
          }
        }
      };
      int ct, cs, cw, st, ss, sw;
      farTiles(false, ct, cs, cw); farTiles(true, st, ss, sw);
      check(cs == 0 && ss > st / 4, strFormat("far off, a Smooth world's land slopes (%d of %d tops sloped; Classic %d of %d)", ss, st, cs, ct));
      check(sw * 2 < cw, strFormat("  and stands without steps (%d walls; Classic %d)", sw, cw));
    }
    sm->close(); cl->close();
  }

  printf("\n%d passed, %d failed\n", passes, fails);
  return fails;
}
