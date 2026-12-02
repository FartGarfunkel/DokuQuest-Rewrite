// tools/test/home_flora_test.cpp — the home world's small plants low-poly (render/mesh_home_flora.h; tools/port/
// home_flora.py names each plant's part tree). Every plant whose block names a home tree is meshed alone on its ground in
// the owner's pack, foliage detail on: it is drawn in the plant kit's low-poly facets, its leaves, blades and petals
// wearing strips of its own pack picture (not the cross or voxel slabs it was), stands on its ground, is as tall as its kind (a two-tall one drawn whole from its lower half, the upper
// half drawing nothing), a crop grows with its stage, a climate-tinted one keeps its tint, the soft ones sway and the
// stacked ones don't; with foliage detail Low it is the flat cross it was. Its block keeps drawing as a plant (no change
// to what it is: its drops, harvest and growth are the block's own). No GL. Run: ./build/test_home_flora [--userdir DIR]
#include "core/init.h"
#include "core/registry.h"
#include "assets/tileset.h"
#include "render/mesher.h"
#include "render/mesh_ctx.h"
#include "render/mesh_home_flora.h"
#include "common/part_tree.h"
#include "world/shapes.h"
#include "gen/tree_grow.h"
#include "render/tree_mesh.h"
#include <unordered_map>
#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <memory>
#include <map>
#include <set>
#include <string>

using namespace dq;
static int fails = 0, passes = 0;
#define CHECK(c, ...) do { if (c) { printf("  ok   " __VA_ARGS__); passes++; } else { printf("  FAIL " __VA_ARGS__); fails++; } printf("\n"); } while (0)

static const int SX = 6, SY = 6, SZ = 6;
struct Quad { vec3 p[4]; vec2 uv[4]; int tile; int tint; int sway; };
static std::vector<Quad> quadsOf(const MeshOutput& out) {
  std::vector<Quad> q;
  auto f = [](u32 v) { return (float)v / 256.f - 16.f; };
  for (const std::vector<ChunkVertex>* list : {&out.opaque, &out.cutout, &out.trans})
    for (size_t i = 0; i + 3 < list->size(); i += 4) {
      Quad Q;
      for (int k = 0; k < 4; k++) {
        const ChunkVertex& v = (*list)[i + k];
        Q.p[k] = vec3(f(v.a & 16383), f((v.a >> 14) & 16383), f(v.b & 16383));
        Q.uv[k] = vec2(f(v.c & 16383), f((v.c >> 14) & 16383));
      }
      const ChunkVertex& v = (*list)[i];
      Q.tile = (int)((v.b >> 14) & 0xFFF) | (int)(((v.d >> 16) & 1u) << 12);
      Q.tint = (int)((v.b >> 26) & 31); Q.sway = (int)((v.d >> 24) & 127);
      q.push_back(Q);
    }
  return q;
}
static std::unique_ptr<MeshInput> emptyInput() {
  auto in = std::make_unique<MeshInput>();
  for (int i = 0; i < MeshInput::N * MeshInput::N * MeshInput::NY; i++) {
    in->ids[i] = AIR; in->meta[i] = 0; in->carve[i] = 0; in->coat[i] = 0; in->light[i] = 0xF0; in->rgb[i] = LightRgb();
    for (int c = 0; c < 3; c++) in->rgb[i].s[c] = 255;
  }
  for (auto& c : in->climate) c = 128;
  in->dim = 1; in->cx = 0; in->sy = 0; in->cz = 0; in->empty = false;
  return in;
}
static void put(MeshInput& in, int x, int y, int z, BlockId id, u8 meta = 0) { const int i = MeshInput::idx(x, y, z); in.ids[i] = id; in.meta[i] = meta; }

struct Drawn { int facets = 0, oneColour = 0, tinted = 0, swaying = 0, textured = 0; float lo = 1e9f, hi = -1e9f; };
// the plant at (SX, SY, SZ) (and its upper half over it, meta upper), meshed: its own facets (its pictures' tiles)
static Drawn mesh(const Registry& R, BlockId id, u8 meta, bool upper, u8 upperMeta, bool detail, const std::set<int>& tiles) {
  auto in = emptyInput();
  const BlockDef& b = R.block(id);
  const bool wet = b.props.value("wlog", false) || b.props.value("onWater", false);
  const BlockId ground = R.blockId(wet ? "sand" : b.props.contains("crop") ? "farmland" : "grass_block");
  put(*in, SX, SY - 1, SZ, ground ? ground : R.blockId("dirt"));
  if (b.props.value("onWater", false)) put(*in, SX, SY - 1, SZ, R.blockId("water"));
  put(*in, SX, SY, SZ, id, meta);
  if (upper) put(*in, SX, SY + 1, SZ, id, upperMeta);
  MesherOptions opt; opt.greedy = false; opt.detail = detail; opt.foliage = detail ? 1 : 0;
  MeshOutput out;
  buildSectionMesh(*in, out, opt);
  Drawn D;
  for (const Quad& q : quadsOf(out)) {
    if (!tiles.count(q.tile)) continue;
    D.facets++;
    bool one = true; for (int k = 1; k < 4; k++) one = one && glm::length(q.uv[k] - q.uv[0]) < 1e-3f;
    if (one) D.oneColour++; else D.textured++;
    if (q.tint) D.tinted++;
    if (q.sway) D.swaying++;
    for (const vec3& p : q.p) { D.lo = std::min(D.lo, p.y); D.hi = std::max(D.hi, p.y); }
  }
  return D;
}

int main(int argc, char** argv) {
  CoreOptions co; co.userDirOverride = "/tmp/dq-home-flora-test";
  for (int i = 1; i < argc; i++) if (std::string(argv[i]) == "--userdir" && i + 1 < argc) co.userDirOverride = argv[++i];
  if (!initCore(co)) { printf("initCore failed\n"); return 2; }
  initBlockTraits();   // (a World does it in the game)
  TileSet ts; loadBuiltinTiles(ts); applyResourcePack(ts, "");
  setMeshTiles(ts);
  const Registry& R = reg();
  std::map<std::string, std::string> bad[8];
  int plants = 0;
  std::set<std::string> kinds;
  for (BlockId id = 1; id < (BlockId)R.blocks.size(); id++) {
    const BlockDef& b = R.block(id);
    if (!b.props.contains("plantTree") || b.str("plantTree").rfind("plant/home_", 0) != 0) continue;
    plants++;
    const PartTree* T = partTree(b.str("plantTree"));
    if (!T || !homeFloraPlanKnown(T->rig)) { bad[0][b.key] = " (its tree " + b.str("plantTree") + " is missing or its plan unknown)"; continue; }
    kinds.insert(T->rig);
    const bool dbl = T->extra.value("double", false), stages = T->extra.value("stages", false), still = !T->extra.value("sway", true);
    std::set<int> tiles{b.faces[0]};
    {
      if (b.props.contains("upperTile")) tiles.insert(b.props.value("upperTile", -1));
      if (b.props.contains("stageTiles")) for (auto& t : b.props["stageTiles"]) tiles.insert(t.get<int>());
    }
    const int last = stages && b.props.contains("crop") ? b.props["crop"].value("stages", 1) - 1 : 0;
    const Drawn D = mesh(R, id, (u8)last, dbl, 1, true, tiles);
    // drawn low-poly: facets of one colour each, enough of them to be a plant
    if (D.facets < 8) bad[0][b.key] = strFormat(" (%d facets)", D.facets);
    // (every part of it wears its picture: its leaves strips of it, its stalks too, its round parts a window of it, a
    // mushroom's cap its picture's cap; only a lichen's patches stay discs in its picture's colours)
    static const std::set<std::string> SOLID = {"lichen"};   // (a lichen's patches: flat discs on a wall in its picture's colours)
    const bool leafless = SOLID.count(T->rig) > 0;
    if (D.textured == 0 && !leafless)
      bad[0][b.key] += strFormat(" (no leaf of it wears its picture: %d facets all one colour)", D.facets);   // (its leaves textured from its own pack picture)
    // on its ground (a vine hangs on its wall; a lily pad lies on the water), as tall as its kind
    const PartRange hr = T->ranges.count("height") ? T->ranges.at("height") : PartRange{0.3f, 1.f};
    const PartRange sr = T->ranges.count("scale") ? T->ranges.at("scale") : PartRange{1, 1};
    const bool hangs = T->rig == "vine" || T->rig == "lichen" || T->rig == "blossom" || T->rig == "strand" || T->rig == "spike" || T->rig == "chorus" ||
                       T->rig == "web" || T->rig == "pod";   // (on a wall, or from what is over it; a web in the air)
    if (!hangs && T->rig != "pad" && std::fabs(D.lo - SY) > 0.12f) bad[1][b.key] = strFormat(" (its foot at %+.2f)", D.lo - SY);
    if (T->rig == "pad" && (D.lo < SY - 0.02f || D.hi > SY + 0.15f)) bad[1][b.key] = strFormat(" (a pad from %+.2f to %+.2f)", D.lo - SY, D.hi - SY);
    const float top = D.hi - SY, want = hr.hi * std::max(1.f, sr.hi) * 1.35f + 0.25f;
    if (!hangs && T->rig != "pad" && T->rig != "cane" && T->rig != "kelp" && (top > want || top < hr.lo * sr.lo * 0.5f)) bad[2][b.key] = strFormat(" (%.2f tall, its kind up to %.2f)", top, want);
    if (dbl) {   // two tall: reaching up into the upper half's cell, which draws nothing of its own
      if (top < 1.1f) bad[2][b.key] += strFormat(" (two-tall but %.2f tall)", top);
      auto in = emptyInput(); put(*in, SX, SY, SZ, id, 1);
      MesherOptions opt; opt.greedy = false; MeshOutput out; buildSectionMesh(*in, out, opt);
      int own = 0; for (const Quad& q : quadsOf(out)) if (tiles.count(q.tile)) own++;
      if (own) bad[2][b.key] += strFormat(" (its upper half alone drew %d facets)", own);
    }
    if (stages && last > 0) {   // a crop grows with its stage
      const Drawn S0 = mesh(R, id, 0, false, 0, true, tiles);
      if (!(S0.hi - S0.lo < D.hi - D.lo - 0.1f)) bad[3][b.key] = strFormat(" (stage 0 %.2f tall, its last %.2f)", S0.hi - S0.lo, D.hi - D.lo);   // (a pod grows down)
    }
    // a climate-tinted plant keeps its tint; the soft ones sway, the stacked and still ones don't
    if (b.props.contains("tint") && b.props["tint"].is_string() && D.tinted < D.facets) bad[4][b.key] = strFormat(" (%d of %d facets tinted)", D.tinted, D.facets);
    if (still ? D.swaying > 0 : D.swaying == 0) bad[5][b.key] = strFormat(" (%d of %d facets sway)", D.swaying, D.facets);
    // foliage detail Low: the flat cross (or plate) it was, no facet of the kit
    const Drawn F = mesh(R, id, (u8)last, dbl, 1, false, tiles);
    if (F.facets == 0 || F.oneColour == F.facets) bad[6][b.key] = strFormat(" (detail off: %d facets, %d of one colour)", F.facets, F.oneColour);
    // still a plant: its block draws as one (cross, or a vine's / pad's shape), not a round organic shape
    if (b.props.value("organic", false) || (R.tRender[id] != (u8)Render::Cross && R.tRender[id] != (u8)Render::Shape && R.tRender[id] != (u8)Render::Model)) bad[7][b.key] = " (no longer drawn as a plant)";   // (bamboo: a model)
  }
  printf("%d home plants on the kit, plans: ", plants); for (auto& k : kinds) printf("%s ", k.c_str()); printf("\n");
  // (for the record: how many quads the commonest of them costs a cell, foliage detail on)
  for (const char* k : {"tall_grass", "fern", "flower_red", "tall_grass_double", "wheat_crop"}) {
    const BlockId id = R.blockId(k);
    if (!id) continue;
    const BlockDef& b = R.block(id);
    std::set<int> tiles{b.faces[0]};
    if (b.props.contains("upperTile")) tiles.insert(b.props.value("upperTile", -1));
    if (b.props.contains("stageTiles")) for (auto& t : b.props["stageTiles"]) tiles.insert(t.get<int>());
    const bool dbl = b.props.value("double", false);
    const Drawn D = mesh(R, id, b.props.contains("crop") ? (u8)(b.props["crop"].value("stages", 1) - 1) : 0, dbl, 1, true, tiles);
    printf("  (%s: %d quads)\n", k, D.facets);
  }
  CHECK(plants >= 100, "the home world's small plants are on the kit (%d)", plants);
  const char* what[8] = {"drawn in the kit's low-poly facets, its leaves wearing its own pack picture", "standing on its ground", "as tall as its kind (two-tall ones whole from below)",
                         "growing with its stage", "keeping its climate tint", "swaying as the foliage does (the stacked ones still)",
                         "the flat cross with foliage detail Low", "still drawn as a plant"};
  for (int c = 0; c < 8; c++) {
    std::string s; for (auto& [k, w] : bad[c]) s += "\n      " + k + ":" + w;
    CHECK(bad[c].empty(), "every home plant %s (%zu not)%s", what[c], bad[c].size(), s.c_str());
  }
  // nothing of the home world's plants drawn as a sprite: every block the mesher sends down the cross or a flat plant
  // shape is on the kit (or is fire, an effect drawn as particles; or another world's plant, drawn low-poly by its own
  // shape; or a player's carpet, a building block)
  {
    std::string left; int n = 0;
    for (BlockId id = 1; id < (BlockId)R.blocks.size(); id++) if (plantDrawnAsSprite(R, id)) { n++; left += " " + R.block(id).key; }
    CHECK(n == 0, "no plant drawn as a sprite: every cross or flat plant block on the kit (%d left)%s", n, left.c_str());
  }
  // the trees' crowns: every species grown (a middling one), meshed whole with foliage detail on. Every leaf card belongs to
  // a clump on a twig (its middle within reach of a twig's or a branch's end: some wood near it), and the crown, seen
  // from the side, fills the block tree's own outline (seven tenths of it and more)
  {
    std::string loose, thin; int species = 0;
    for (const std::string& key : treeSpeciesKeys()) {
      const TreeSpecies* sp = treeSpecies(key);
      if (!sp) continue;
      std::vector<GrownBlock> gb; grownTreeBlocks(*sp, 4242u, 1, gb);
      auto in = emptyInput();
      std::set<int> leafTiles; std::set<std::pair<int, int>> outline;   // (the leaf blocks seen from the side: x, y)
      for (int x = -1; x <= 16; x++) for (int z = -1; z <= 16; z++) put(*in, x, -1, z, R.blockId("dirt"));
      int placed = 0;
      for (const GrownBlock& g : gb) {
        const ivec3 at = g.at + ivec3(8, 0, 8);
        if (at.x < 0 || at.z < 0 || at.x > 15 || at.z > 15 || at.y < 0 || at.y > 15) continue;
        put(*in, at.x, at.y, at.z, g.id, g.meta); placed++;
        if (g.leaf) { leafTiles.insert(R.block(g.id).faces[0]); outline.insert({at.x, at.y}); }
      }
      if (outline.empty() || !placed) continue;
      species++;
      MesherOptions opt; opt.greedy = false; opt.detail = true; opt.foliage = 1;
      MeshOutput out; buildSectionMesh(*in, out, opt);
      const int dirtTile = R.block(R.blockId("dirt")).faces[0];
      std::unordered_map<long long, std::vector<vec3>> wood;   // (wood vertices by cell)
      auto cellKey = [](vec3 p) { const ivec3 c(glm::floor(p)); return ((long long)(c.x + 64) << 32) | ((long long)(c.y + 64) << 16) | (long long)(c.z + 64); };
      std::vector<Quad> leaves;
      for (const Quad& q : quadsOf(out)) {
        if (leafTiles.count(q.tile)) { leaves.push_back(q); continue; }
        if (q.tile == dirtTile) continue;
        for (const vec3& p : q.p) wood[cellKey(p)].push_back(p);
      }
      int far = 0;
      for (const Quad& q : leaves) {
        const vec3 m = (q.p[0] + q.p[1] + q.p[2] + q.p[3]) * 0.25f;
        float best = 1e9f;
        for (int dx = -1; dx <= 1; dx++) for (int dy = -1; dy <= 1; dy++) for (int dz = -1; dz <= 1; dz++) {
          auto it = wood.find(cellKey(m + vec3(dx, dy, dz))); if (it == wood.end()) continue;
          for (const vec3& w : it->second) best = std::min(best, glm::length(w - m));
        }
        if (best > 0.95f) {
          far++;
          if (std::getenv("DQ_DEBUG_CROWN") && far < 2) {
            printf("    (%s: a card at %.2f %.2f %.2f, %.2f from wood)\n", key.c_str(), m.x, m.y, m.z, best);
            const ivec3 cc(glm::floor(m));
            for (int dx = -1; dx <= 1; dx++) for (int dy = -1; dy <= 1; dy++) for (int dz = -1; dz <= 1; dz++) {
              const BlockId b0 = in->ids[MeshInput::idx(cc.x + dx, cc.y + dy, cc.z + dz)];
              if (b0) printf("      %d %d %d %s\n", cc.x + dx, cc.y + dy, cc.z + dz, R.block(b0).key.c_str());
            }
          }
        }
      }
      if (far) loose += strFormat(" %s(%d of %zu cards)", key.c_str(), far, leaves.size());
      // from the side (x, y): the leaf cards' outline over the leaf blocks' own, eight samples a block each way
      constexpr int SS = 8;
      std::set<std::pair<int, int>> covered;
      for (const Quad& q : leaves) for (int t = 0; t < 2; t++) {
        const vec2 a(q.p[0].x, q.p[0].y), b2(q.p[1 + t].x, q.p[1 + t].y), c2(q.p[2 + t].x, q.p[2 + t].y);
        const vec2 lo = glm::min(a, glm::min(b2, c2)), hi = glm::max(a, glm::max(b2, c2));
        for (int py = (int)std::floor(lo.y * SS); py <= (int)std::ceil(hi.y * SS); py++) for (int px = (int)std::floor(lo.x * SS); px <= (int)std::ceil(hi.x * SS); px++) {
          const vec2 P((px + 0.5f) / SS, (py + 0.5f) / SS);
          auto side = [](vec2 u, vec2 v, vec2 w) { return (v.x - u.x) * (w.y - u.y) - (v.y - u.y) * (w.x - u.x); };
          const float d1 = side(a, b2, P), d2 = side(b2, c2, P), d3 = side(c2, a, P);
          if ((d1 >= 0 && d2 >= 0 && d3 >= 0) || (d1 <= 0 && d2 <= 0 && d3 <= 0)) covered.insert({px, py});
        }
      }
      int want = 0, got = 0;
      for (auto& [x, y] : outline) for (int j = 0; j < SS; j++) for (int i = 0; i < SS; i++) { want++; got += covered.count({x * SS + i, y * SS + j}) > 0; }
      if (got < want * 0.7f) thin += strFormat(" %s(%.0f%%)", key.c_str(), 100.f * got / std::max(1, want));
    }
    CHECK(species >= 20 && loose.empty(), "every leaf card of every tree (%d kinds) in a clump on a twig: none hanging loose%s", species, loose.c_str());
    CHECK(species >= 20 && thin.empty(), "every tree's crown fills its block tree's outline from the side (70%% and more)%s", thin.c_str());
  }
  // huge plants: a huge red mushroom, a brown one, a crimson and a warped fungus (stem, cap, wart, shroomlights) drawn
  // low-poly over their blocks (no face of theirs a block's square face); a lone mushroom block a player set down stays
  // a block
  {
    auto squares = [&](const std::vector<Quad>& qs, const std::set<int>& tiles) {
      int n = 0, all = 0;
      for (const Quad& q : qs) {
        if (!tiles.count(q.tile)) continue;
        all++;
        const vec3 lo = glm::min(glm::min(q.p[0], q.p[1]), glm::min(q.p[2], q.p[3])), hi = glm::max(glm::max(q.p[0], q.p[1]), glm::max(q.p[2], q.p[3])), e = hi - lo;
        int flat = 0, unit = 0; for (int k = 0; k < 3; k++) { flat += e[k] < 1e-3f; unit += std::fabs(e[k] - 1) < 1e-3f; }
        if (flat == 1 && unit == 2 && std::fabs(lo.x - std::round(lo.x)) < 1e-3f && std::fabs(lo.y - std::round(lo.y)) < 1e-3f && std::fabs(lo.z - std::round(lo.z)) < 1e-3f) n++;
      }
      return std::make_pair(n, all);
    };
    std::string bad2;
    struct Huge { const char* name; const char* cap; const char* stem; bool wide; };
    for (const Huge& h : {Huge{"red mushroom", "red_mushroom_block", "mushroom_stem", false}, Huge{"brown mushroom", "brown_mushroom_block", "mushroom_stem", true},
                          Huge{"crimson fungus", "nether_wart_block", "crimson_stem", false}, Huge{"warped fungus", "warped_wart_block", "warped_stem", false}}) {
      auto in = emptyInput();
      const BlockId cap = R.blockId(h.cap), stem = R.blockId(h.stem), sl = R.blockId("shroomlight");
      if (!cap || !stem) { bad2 += std::string(" ") + h.name + "(no blocks)"; continue; }
      for (int x = 2; x <= 12; x++) for (int z = 2; z <= 12; z++) put(*in, x, 1, z, R.blockId("dirt"));
      const int r = h.wide ? 3 : 2;
      for (int x = 7 - r; x <= 7 + r; x++) for (int z = 7 - r; z <= 7 + r; z++) if (std::abs(x - 7) + std::abs(z - 7) < 2 * r) put(*in, x, 7, z, cap);
      if (!h.wide) for (int x = 6; x <= 8; x++) for (int z = 6; z <= 8; z++) put(*in, x, 8, z, cap);
      for (int y = 2; y <= 6; y++) put(*in, 7, y, 7, stem);
      if (std::string(h.cap) == "nether_wart_block" && sl) put(*in, 8, 7, 9, sl);
      findHugeCapsIn(*in);   // (the game finds them round the section as it gathers it)
      MesherOptions opt; opt.greedy = false; opt.detail = true; opt.foliage = 1;
      MeshOutput out; buildSectionMesh(*in, out, opt);
      const std::set<int> tiles{R.block(cap).faces[0], R.block(cap).faces[2]};
      const auto qs = quadsOf(out);
      auto [sq, all] = squares(qs, tiles);
      if (sq || all < 20) bad2 += strFormat(" %s(%d of its cap's %d faces a block's square)", h.name, sq, all);
      // round from above: its cap's outline fills under 85%% of the square round it (a circle fills 79%%)
      vec2 lo(1e9f), hi(-1e9f);
      for (const Quad& q : qs) if (tiles.count(q.tile)) for (const vec3& p : q.p) { lo = glm::min(lo, vec2(p.x, p.z)); hi = glm::max(hi, vec2(p.x, p.z)); }
      int in2 = 0, n2 = 0;
      constexpr int G = 48;
      for (int j = 0; j < G; j++) for (int i = 0; i < G; i++) {
        const vec2 P(lo.x + (hi.x - lo.x) * (i + 0.5f) / G, lo.y + (hi.y - lo.y) * (j + 0.5f) / G);
        n2++;
        bool hit = false;
        for (const Quad& q : qs) {
          if (!tiles.count(q.tile) || hit) continue;
          for (int t = 0; t < 2 && !hit; t++) {
            const vec2 a(q.p[0].x, q.p[0].z), b2(q.p[1 + t].x, q.p[1 + t].z), c2(q.p[2 + t].x, q.p[2 + t].z);
            auto side = [](vec2 u, vec2 v, vec2 w) { return (v.x - u.x) * (w.y - u.y) - (v.y - u.y) * (w.x - u.x); };
            const float d1 = side(a, b2, P), d2 = side(b2, c2, P), d3 = side(c2, a, P);
            hit = (d1 >= 0 && d2 >= 0 && d3 >= 0) || (d1 <= 0 && d2 <= 0 && d3 <= 0);
          }
        }
        in2 += hit;
      }
      if (in2 >= n2 * 0.85f) bad2 += strFormat(" %s(its cap fills %.0f%% of its square from above: not round)", h.name, 100.f * in2 / n2);
    }
    CHECK(bad2.empty(), "every huge plant (mushrooms, the Nether's fungi) drawn low-poly over its blocks: none of it a cube, its cap round from above%s", bad2.c_str());
    auto in = emptyInput();
    put(*in, 7, 7, 7, R.blockId("red_mushroom_block"));
    MesherOptions opt; opt.greedy = false; opt.detail = true; opt.foliage = 1;
    MeshOutput out; buildSectionMesh(*in, out, opt);
    auto [sq, all] = squares(quadsOf(out), {R.block(R.blockId("red_mushroom_block")).faces[0]});
    CHECK(sq == 6 && all == 6, "a lone mushroom block a player set down stays a block (%d of %d faces square)", sq, all);
  }
  printf("%d passed, %d failed\n", passes, fails);
  return fails;
}
