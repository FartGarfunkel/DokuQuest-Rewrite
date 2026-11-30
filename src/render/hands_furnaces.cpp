// render/hands_furnaces.cpp — the hands-on stations' furnace, smoker and blast furnace drawn
// over ours where their models are imported (assets/local_models.h): the block entity renderers read from the mod (their
// spots, tilts and sizes, in sixteenths of the block, north-facing then turned) over our three slots — what cooks on the
// shelf (the blast furnace: on its crucible), what's done on the tier above it (the blast furnace: in its mould), the fuel
// tossed loose on the floor; (no doors: the smoker's and the blast furnace's fronts stand open); flames while it burns.
// Worked by hand in the world: sim/hands.h handsFurnaceUse.
#include "client/session.h"
#include "world/placement.h"
#include "client/app.h"
#include "render/be_scan.h"
#include "render/particles.h"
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
struct Furn { ivec3 at; int facing; mat4 place{1}; std::string kind; bool lit, door; ItemStack cell[6], fuel, out; float heat[6] = {0, 0, 0, 0, 0, 0}; bool done[6] = {}; int cells = 0; std::string burn; VoxelLight L; };

class HandsFurnaces : public RenderLayer {
public:
  const char* name() const override { return "hands-furnaces"; }
  std::vector<Furn> list;
  std::map<std::tuple<int, int, int, int>, float> heats;   // (each cell's heat as shown)
  double dtLast = 0;
  void update(GameSession& s, double dt) override {
    dtLast = dt;
    ParticleSystem& P = particles();
    if (P.level == 0) return;
    for (const Furn& f : list) {
      if (!f.lit) continue;
      // (FourBlockEntity.clientTick: two flames a tick about the fire, smoke now and then)
      const vec3 c = handsWorld(s.world(), f.at, f.facing, vec3(0.5f, 0.125f, f.kind == "blast" ? 0.5f : 0.25f));
      static u32 seq = 1;
      if (rnd01(seq = seq * 1664525u + 1013904223u) < dt * 20) {
        const vec3 p = c + vec3((rnd01(seq * 7) - 0.5f) * 0.5f, rnd01(seq * 13) * 0.06f, (rnd01(seq * 29) - 0.5f) * 0.5f);
        P.spawn("flame", p, 1, {{"vel", {0, 0.16f, 0}}, {"life", 0.5f}, {"size", 0.04f}, {"shrink", true}, {"glow", true}, {"grav", 0}});
      }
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
        shown = fu.done[k] || want < shown - 0.3f ? want : shown + (want - shown) * std::min(1.f, (float)dtLast * 3.f);
        fu.heat[k] = shown;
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
    // the blast furnace's melt: down the trough from the crucible into the mould, a pool there as the ingot forms
    if (const GLuint lava = tileTexture(s.app, "lava")) for (const Furn& fu : list) {
      if (fu.kind != "blast" || !fu.lit) continue;
      float c = 0; for (int k = 0; k < fu.cells; k++) if (!fu.done[k] && !fu.cell[k].empty()) c = std::max(c, fu.heat[k]);
      if (c < 0.25f) continue;
      const float flow = std::min(1.f, (c - 0.25f) / 0.2f);   // (it starts to run a quarter of the way in)
      const vec2 hot(fu.L.sky, 1.f);
      const vec3 a(8.f / 16, 14.7f / 16, 6.0f / 16), b(8.f / 16, 12.4f / 16, 0.55f / 16);   // (the trough's sloped floor between its rails, north frame)
      const vec3 e2 = a + (b - a) * flow, mid = (a + e2) * 0.5f, d = e2 - a;
      TPose st = handsBlockPose(f, fu.place, fu.at, fu.facing);
      st.t(mid.x, mid.y + 0.002f, mid.z).rx(-90.f + glm::degrees(std::atan2(d.y, -d.z)));
      st.s(1.9f / 16, glm::length(d), 1);
      cd.picture(lava, st.m, vec4(0.4f, 0.f, 0.6f, 1.f), vec4(1.f, 0.85f, 0.7f, 1.f), hot, false);
      if (flow >= 1.f) {   // (the pool in the mould, filling as the piece melts in)
        TPose pool = handsBlockPose(f, fu.place, fu.at, fu.facing);
        pool.t(0.5f, (11.2f + 1.2f * c) / 16, -1.f / 16).rx(-90).s(5.f / 16, 5.f / 16, 1);
        cd.picture(lava, pool.m, vec4(0, 0, 1, 1), vec4(1.f, 0.8f, 0.6f, 1.f), hot, false);
      }
    }
    // (the smoker's door and the blast furnace's hatch aren't drawn: the owner found them in the way of what's inside)
    cd.end();
  }
  void drawItems(const FrameCtx& f, const Furn& fu) {
    const TPose base = handsBlockPose(f, fu.place, fu.at, fu.facing);
    const VoxelLight glow{fu.L.sky, 1.f};
    const bool food = fu.kind == "smoker";
    // a cell's piece where it lies, flat: heating, ore glows from dull red to orange and slumps a little as it melts;
    // food browns. Done, it's what it made, still hot a moment in a lit furnace
    auto piece = [&](int k, vec3 at, float size) {
      const ItemStack& it = fu.cell[k];
      if (it.empty()) return;
      const float h = fu.done[k] ? 0.f : fu.heat[k];
      vec4 tint(0);
      if (h > 0.02f) tint = food ? vec4(0.32f, 0.16f, 0.05f, 0.5f * h) : vec4(1.f, 0.38f + 0.25f * h, 0.06f, 0.2f + 0.6f * h);
      const bool hot = !food && fu.lit && h > 0.15f;
      const float slump = food ? 1.f : 1.f - 0.25f * h * h;
      TPose p = base; p.t(at.x / 16, (at.y + 0.1f) / 16, at.z / 16).ry(k * 37.f).rx(90).s(size, size, 0.75f * size * slump);
      handsItem(it, p.m, hot ? VoxelLight{fu.L.sky, std::min(1.f, 0.4f + h)} : fu.L, tint);
    };
    if (fu.kind == "blast") {   // (the ore on the crucible; what it made poured into the mould, a little stack of it)
      int poured = 0;
      for (int k = 0; k < fu.cells; k++) {
        if (fu.done[k]) {
          if (fu.cell[k].empty()) continue;
          TPose p = base; p.t(0.5f, 0.75625f + poured * 0.035f, -0.0625f).ry(poured * 9.f).rx(90).s(0.3f, 0.3f, 0.75f);
          handsItem(fu.cell[k], p.m, fu.L);
          poured++;
        } else piece(k, furnaceGridSpot(fu.kind, k), 0.3f);
      }
      if (!poured && !fu.out.empty()) { TPose p = base; p.t(0.5f, 0.75625f, -0.0625f).rx(90).s(0.3f, 0.3f, 0.75f); handsItem(fu.out, p.m, fu.L); }
    } else for (int k = 0; k < fu.cells; k++) piece(k, furnaceGridSpot(fu.kind, k), 0.26f);
    // the fuel tossed on the floor, up to eight, each where the block's own seed throws it (what burns, glowing, first)
    std::vector<ItemStack> fuel;
    if (!fu.burn.empty()) fuel.push_back(ItemStack(fu.burn, 1));
    for (int k = 0; k < fu.fuel.n && fuel.size() < 8; k++) fuel.push_back(ItemStack(fu.fuel.id, 1));
    const float fz = fu.kind == "blast" ? 8.f : 4.f;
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
