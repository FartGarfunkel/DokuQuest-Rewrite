// render/hands_furnaces.cpp — the hands-on furnace, smoker and blast furnace: what lies on each one's grid
// (sim/furnace_grid.h) drawn where it lies, in the station's own frame (north-facing, then turned and placed): ore in the
// furnaces' ingot moulds glowing, slumping and melting down into a pool that sets as the ingot (glowing a while as it
// cools), food browning on the smoker's rack; the fuel tossed loose on the firebox's floor, flames while it burns.
// Worked by hand in the world: sim/hands.h handsFurnaceUse.
#include "client/session.h"
#include "world/placement.h"
#include "client/app.h"
#include "render/be_scan.h"
#include "render/particles.h"
#include "render/fire_fx.h"
#include "render/hands_kit.h"
#include "render/content_draw.h"
#include "assets/local_models.h"
#include "sim/hands.h"
#include <map>
#include <tuple>
#include "sim/furnace_grid.h"
#include "sim/blockinfo.h"
#include "core/registry.h"
#include "world/world.h"
#include "render/tile_box.h"
#include "sim/worldsys.h"

namespace dq {
namespace {
float rnd01(u32 h) { return (h & 0xFFFF) / 65535.f; }

// a furnace, smoker or blast furnace to draw: its grid's cells (sim/furnace_grid.h), each with how hot it is (eased
// between what reaches us), what it made out at slot 2, its fuel and what burns
struct Furn { ivec3 at; int facing; mat4 place{1}; std::string kind; bool lit, door; ItemStack cell[6], fuel, out; float heat[6] = {0, 0, 0, 0, 0, 0}; bool done[6] = {}; float cool[6] = {}; bool molten[6] = {}; int cells = 0; std::string burn; VoxelLight L; };

class HandsFurnaces : public RenderLayer {
public:
  const char* name() const override { return "hands-furnaces"; }
  std::vector<Furn> list;
  std::map<std::tuple<int, int, int, int>, float> heats;   // (each cell's heat as shown)
  std::map<std::tuple<int, int, int, int>, double> setAt;   // (when a mould's ingot was seen to set: it glows a while, cooling)
  double dtLast = 0;
  void update(GameSession& s, double dt) override {
    dtLast = dt;
    ParticleSystem& P = particles();
    if (P.level == 0) return;
    for (const Furn& f : list) {
      if (!f.lit) continue;
      // (FourBlockEntity.clientTick: two flames a tick about the fire, smoke now and then)
      // the fire in its firebox, licking up round the fuel (render/fire_fx.h)
      const vec3 c = handsWorld(s.world(), f.at, f.facing, vec3(0.5f, 0.05f, f.kind == "smoker" ? 0.3f : 0.36f));
      fireEmit({c, f.kind == "smoker" ? 0.16f : 0.2f, f.kind == "smoker" ? 0.2f : 0.24f, 26, 1, 0.5f, 0.f}, (float)dt);
    }
  }
  void drawOpaque(GameSession& s, const FrameCtx& f) override {
    if (!s.player) return;
    World& w = s.world();
    list.clear();
    forBlockEntities(w, f, 24.f, [&](const Chunk&, json& e, int x, int y, int z) {
      const BlockId id = w.getBlock(x, y, z);
      if (!stationModel(id)) return;
      const BlockInfo& bi = binfo(id);
      if (bi.furnace != "furnace" && bi.furnace != "smoker" && bi.furnace != "blast") return;
      Furn fu; fu.at = ivec3(x, y, z); fu.facing = handsFacing(w, fu.at); fu.place = placeMatrixAt(w, fu.at); fu.kind = bi.furnace;
      fu.lit = reg().block(id).light > 0; fu.door = e.value("door", false);
      const json& it = e.contains("items") && e["items"].is_array() ? e["items"] : json::array();
      auto at = [&](size_t k) { return k < it.size() ? ItemStack::fromJson(it[k]) : ItemStack(); };
      fu.fuel = at(1); fu.out = at(2);
      fu.cells = std::min(6, furnaceGridSize(fu.kind));
      for (int k = 0; k < fu.cells; k++) {   // (each cell: what lies there and how hot; the heat eased toward what reached us)
        fu.cell[k] = furnaceCellItem(e, k); fu.done[k] = furnaceCellDone(e, k);
        float& shown = heats[{x, y, z, k}];
        const float want = fu.cell[k].empty() ? 0.f : furnaceCellHeat(e, k);
        const bool wasCooking = shown > 0.5f && shown < 1.f;
        shown = fu.done[k] || want < shown - 0.3f ? want : shown + (want - shown) * std::min(1.f, (float)dtLast * 3.f);
        fu.heat[k] = shown;
        // (a mould's ore runs down molten into it; what it makes sets there, glowing as it cools)
        if (fu.kind != "smoker" && !fu.cell[k].empty()) {
          const std::string made = fu.done[k] ? fu.cell[k].id : smeltResult(fu.cell[k].id, fu.kind);
          fu.molten[k] = made.find("ingot") != std::string::npos || made.find("nugget") != std::string::npos || made.find("scrap") != std::string::npos;
        }
        auto st = setAt.find({x, y, z, k});
        if (!fu.done[k]) { if (st != setAt.end()) setAt.erase(st); }
        else if (st == setAt.end()) setAt[{x, y, z, k}] = wasCooking && fu.lit ? f.time : -1e9;
        else fu.cool[k] = std::clamp(1.f - (float)(f.time - st->second) / 6.f, 0.f, 1.f);
      }
      fu.burn = fu.lit ? e.value("burnId", std::string()) : std::string();
      fu.L = handsLight(w, fu.at);
      list.push_back(fu);
    });
    if (list.empty()) return;
    VoxelRenderer& VR = voxelRenderer();
    VR.begin(f, f.cam.viewProj);
    for (const Furn& fu : list) drawItems(f, fu);
    VR.end();
    ContentDraw& cd = contentDraw();
    if (!cd.begin(f, f.cam.viewProj)) return;
    // the melt in the moulds: a pool rising in each one's hollow as its ore runs down
    if (const GLuint lava = tileTexture(s.app, "lava")) for (const Furn& fu : list) for (int k = 0; k < fu.cells; k++) {
      if (!fu.molten[k] || fu.done[k] || fu.cell[k].empty()) continue;
      const float melt = std::clamp((fu.heat[k] - 0.35f) / 0.55f, 0.f, 1.f);
      if (melt <= 0.02f) continue;
      const vec3 at = furnaceGridSpot(fu.kind, k);
      TPose pool = handsBlockPose(f, fu.place, fu.at, fu.facing);
      pool.t(at.x / 16, (at.y + 0.1f + 0.6f * melt) / 16, at.z / 16).rx(-90).s(2.2f / 16, 3.f / 16, 1);
      cd.picture(lava, pool.m, vec4(0.2f, 0.2f, 0.55f, 0.75f), vec4(1.f, 0.8f, 0.6f, 1.f), vec2(fu.L.sky, 1.f), false);
    }
    // (the smoker's door and the blast furnace's hatch aren't drawn: the owner found them in the way of what's inside)
    cd.end();
  }
  void drawItems(const FrameCtx& f, const Furn& fu) {
    const TPose base = handsBlockPose(f, fu.place, fu.at, fu.facing);
    const VoxelLight glow{fu.L.sky, 1.f};
    const bool food = fu.kind == "smoker";
    // a cell's piece where it lies, flat. On the smoker's rack food browns. In a mould ore glows from dull red to orange,
    // slumps and runs down into the mould's hollow (render: the pool, drawOpaque); done, what it made lies in the mould,
    // glowing as it cools in a lit furnace
    auto piece = [&](int k, vec3 at) {
      const ItemStack& it = fu.cell[k];
      if (it.empty()) return;
      if (food) {
        const float h = fu.done[k] ? 0.f : fu.heat[k];
        TPose p = base; p.t(at.x / 16, (at.y + 0.1f) / 16, at.z / 16).ry(k * 37.f).rx(90).s(0.26f, 0.26f, 0.195f);
        handsItem(it, p.m, fu.L, h > 0.02f ? vec4(0.32f, 0.16f, 0.05f, 0.5f * h) : vec4(0));
        return;
      }
      if (fu.done[k]) {   // (set in its mould, along it)
        const float c = fu.cool[k];
        TPose p = base; p.t(at.x / 16, (at.y + 0.15f) / 16, at.z / 16).ry(90.f).rx(90).s(0.2f, 0.2f, 0.15f);
        handsItem(it, p.m, c > 0.02f ? VoxelLight{fu.L.sky, std::max(fu.L.block, 0.4f + 0.6f * c)} : fu.L, c > 0.02f ? vec4(1.f, 0.45f, 0.08f, 0.75f * c) : vec4(0));
        return;
      }
      const float h = fu.heat[k], melt = fu.molten[k] ? std::clamp((h - 0.35f) / 0.55f, 0.f, 1.f) : 0.f;
      if (melt >= 0.98f) return;   // (all run down: the pool alone)
      const vec4 tint = h > 0.02f ? vec4(1.f, 0.38f + 0.25f * h, 0.06f, 0.2f + 0.6f * h) : vec4(0);
      const bool hot = fu.lit && h > 0.15f;
      const float sz = 0.22f * (1.f - 0.8f * melt), flat = 1.f - 0.25f * h * h;
      TPose p = base; p.t(at.x / 16, (at.y + 0.1f + 0.6f * melt) / 16, at.z / 16).ry(k * 37.f).rx(90).s(sz, sz, 0.75f * sz * flat);
      handsItem(it, p.m, hot ? VoxelLight{fu.L.sky, std::min(1.f, 0.4f + h)} : fu.L, tint);
    };
    for (int k = 0; k < fu.cells; k++) piece(k, furnaceGridSpot(fu.kind, k));
    // the fuel tossed on the floor, up to eight, each where the block's own seed throws it (what burns, glowing, first)
    std::vector<ItemStack> fuel;
    if (!fu.burn.empty()) fuel.push_back(ItemStack(fu.burn, 1));
    for (int k = 0; k < fu.fuel.n && fuel.size() < 8; k++) fuel.push_back(ItemStack(fu.fuel.id, 1));
    const float fz = fu.kind == "smoker" ? 4.f : 5.5f;
    u32 h = (u32)(fu.at.x * 73856093) ^ (u32)(fu.at.y * 19349663) ^ (u32)(fu.at.z * 83492791);
    auto next = [&] { h = h * 1664525u + 1013904223u; return rnd01(h >> 8); };
    for (size_t k = 0; k < fuel.size(); k++) {
      const float jx = (next() - 0.5f) * 4.f, jz = (next() - 0.5f) * 4.f, spin = next() * 360.f, tx = (next() - 0.5f) * 30.f, tz = (next() - 0.5f) * 30.f;
      TPose p = base; p.t((8.f + jx) / 16, (1.1f + k * 0.5f) / 16, (fz + jz) / 16).ry(spin).rx(90.f + tx).rz(tz).s(0.4f);
      const bool burning = k == 0 && !fu.burn.empty();
      handsItem(fuel[k], p.m, burning ? glow : fu.L, burning ? vec4(1.f, 0.45f, 0.1f, 0.35f) : vec4(0));
    }
  }
};
}  // namespace

void registerHandsFurnaces() { registerRenderLayer([](GameSession&) { return std::make_shared<HandsFurnaces>(); }); }

} // namespace dq
