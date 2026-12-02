// tools/test/home_flora_test.cpp — the home world's small plants low-poly (render/mesh_home_flora.h; tools/port/
// home_flora.py names each plant's part tree). Every plant whose block names a home tree is meshed alone on its ground in
// the owner's pack, foliage detail on: it is drawn in facets of one colour each (the plant kit's, not the cross or voxel
// slabs it was), stands on its ground, is as tall as its kind (a two-tall one drawn whole from its lower half, the upper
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
#include <cmath>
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

struct Drawn { int facets = 0, oneColour = 0, tinted = 0, swaying = 0; float lo = 1e9f, hi = -1e9f; };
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
    if (one) D.oneColour++;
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
    if (D.facets < 8 || D.oneColour < D.facets) bad[0][b.key] = strFormat(" (%d facets, %d of one colour)", D.facets, D.oneColour);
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
    if (b.props.value("organic", false) || (R.tRender[id] != (u8)Render::Cross && R.tRender[id] != (u8)Render::Shape)) bad[7][b.key] = " (no longer drawn as a plant)";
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
  const char* what[8] = {"drawn in the kit's low-poly facets", "standing on its ground", "as tall as its kind (two-tall ones whole from below)",
                         "growing with its stage", "keeping its climate tint", "swaying as the foliage does (the stacked ones still)",
                         "the flat cross with foliage detail Low", "still drawn as a plant"};
  for (int c = 0; c < 8; c++) {
    std::string s; for (auto& [k, w] : bad[c]) s += "\n      " + k + ":" + w;
    CHECK(bad[c].empty(), "every home plant %s (%zu not)%s", what[c], bad[c].size(), s.c_str());
  }
  printf("%d passed, %d failed\n", passes, fails);
  return fails;
}
