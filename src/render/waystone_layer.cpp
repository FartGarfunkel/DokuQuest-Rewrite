// render/waystone_layer.cpp — the waystones (sim/way_net.h; the stone itself is a low-poly prop drawn by render/prop_layer.cpp,
// assets/prop_way.cpp) and their gates:
//   - the runes cut down the shaft, the glyph notches round its address ring and the heart hung in it light up on the ones
//     you know (the prop "waystone_runes" over the stone, breathing slowly); violet-blue motes drift up round them. One you
//     haven't found keeps its runes dark, a mote now and then the only sign it's more than stone.
//   - before a stone you're near, its holo hangs faint over the shaft (its name, a word to touch it); pointed at or taken it
//     is the live list (ui/world_screens.h, painted by render/world_screens_layer.cpp), so this one steps aside.
//   - a gate open at a stone (the true portal is render/portal_view.cpp's): a rim of light round the window's oval and twelve
//     rune stones turning slowly round it; it opens from a point over 0.8 s and closes in 0.65 s (the reference's mini
//     portal's appear and disappear times), with a flash.
//   - close by, the stone's name stands over it.
#include "client/session.h"
#include "client/app.h"
#include "render/be_scan.h"
#include "render/item_layers.h"
#include "render/content_draw.h"
#include "assets/voxel.h"
#include "assets/item_models.h"
#include "assets/prop_lowpoly.h"
#include "world/shapes.h"
#include "world/placement.h"
#include "sim/travel.h"
#include "sim/way_net.h"
#include "sim/portals.h"
#include "core/registry.h"
#include "ui/theme.h"
#include "ui/world_canvas.h"
#include "ui/world_screens.h"
#include "ui/touch_screen.h"
#include <set>

namespace dq {
namespace {

constexpr float OPEN_SECS = 0.8f, CLOSE_SECS = 0.65f;

class WaystoneLayer : public RenderLayer {
public:
  const char* name() const override { return "waystones"; }
  int order() const override { return 121; }
  void update(GameSession& s, double dt) override {
    time += dt;
    if (!s.player) { stones.clear(); return; }
    World& w = s.world();
    static const BlockId lower = reg().blockId("waystone");
    if (!lower) return;
    if ((scanT -= dt) <= 0) {   // the stones near the camera, a few times a second
      scanT = 0.5;
      stones.clear();
      forBlockEntities(w, s.frame, 40.f, [&](const Chunk&, json& e, int x, int y, int z) {
        if (e.value("type", "") != "waystone" || w.getBlock(x, y, z) != lower) return;
        Stone st; st.at = ivec3(x, y, z);
        st.id = wayIdAt(w, x, y, z);
        WayStone ws;
        st.name = wayStone(*s.level, st.id, ws, s.player) ? ws.name : e.value("name", std::string("A waystone"));
        st.known = wayKnows(*s.player, st.id) || wayKnown(*s.player, st.id);
        stones.push_back(st);
      });
    }
    // the gates in this realm: opening, standing, closing
    std::set<std::string> now;
    if (PortalSystem* ps = portalSystem(*s.level))
      for (const PortalWindow& pw : ps->windows(s.player->realm)) {
        if (!pw.round || pw.key.rfind("rift:way:", 0) != 0) continue;
        now.insert(pw.key);
        Gate& g = gates[pw.key];
        if (g.born < 0) { g.born = time; flash(s, pw); }
        g.c = pw.c; g.n = pw.n; g.along = pw.along; g.closing = -1;
      }
    for (auto it = gates.begin(); it != gates.end();) {
      if (!now.count(it->first) && it->second.closing < 0) it->second.closing = time;
      if (it->second.closing >= 0 && time - it->second.closing > CLOSE_SECS) { it = gates.erase(it); continue; }
      ++it;
    }
    moteAcc += dt;
    if (moteAcc < 0.06) return;
    moteAcc = 0;
    const vec3 cam = vec3(s.frame.cam.pos);
    Level& lv = *s.level;
    for (auto& st : stones) {
      const vec3 c = vec3(st.at) + vec3(0.5f, 0, 0.5f);
      if (glm::distance(c, cam) > 24.f) continue;
      if (frand() > (st.known ? 0.55f : 0.08f)) continue;
      const float a = frand() * TAU, r = 0.45f + frand() * 0.35f;
      lv.fx->particles("mana_arcane", c + vec3(std::cos(a) * r, 0.2f + frand() * 1.6f, std::sin(a) * r), 1,
        {{"vel", {std::cos(a) * 0.1f, 0.25f + frand() * 0.3f, std::sin(a) * 0.1f}}, {"life", 1.4f + frand() * 0.8f}, {"size", 0.05f + frand() * 0.03f},
         {"glow", true}, {"grav", 0}, {"shrink", true}});
    }
    // a gate's motes, drawn in at its rim
    for (auto& [k, g] : gates) {
      if (g.closing >= 0 || glm::distance(vec3(g.c), cam) > 32.f || frand() > 0.7f) continue;
      const float a = frand() * TAU;
      const vec3 at = vec3(g.c) + g.along * (std::sin(a) * WAY_GATE_W * 0.55f) + vec3(0, std::cos(a) * WAY_GATE_H * 0.55f, 0);
      lv.fx->particles("mana_arcane", at, 1, {{"vel", {-std::sin(a) * g.along.x * 0.4f, -std::cos(a) * 0.4f, -std::sin(a) * g.along.z * 0.4f}}, {"life", 0.9f},
                                             {"size", 0.05f}, {"glow", true}, {"grav", 0}, {"shrink", true}});
    }
  }

  void drawOpaque(GameSession& s, const FrameCtx& f) override {
    if (f.portalDepth > 0 || !s.player) return;   // (a window's far side: its own realm's stones aren't ours to scan)
    World& w = s.world();
    VoxelRenderer& VR = voxelRenderer();
    bool begun = false;
    const float breath = 0.5f + 0.5f * std::sin((float)time * 1.6f);
    // the runes' light on the stones you know
    const VoxelModel& runes = itemModel("prop:waystone_runes");
    if (runes.ready())
      for (auto& st : stones) {
        if (!st.known) continue;
        const vec3 rel = f.cam.rel(glm::dvec3(st.at.x, st.at.y, st.at.z));
        if (!f.cam.frustum.sphere(rel + vec3(0.5f, 1, 0.5f), 1.4f)) continue;
        if (!begun) { VR.begin(f, f.cam.viewProj); begun = true; }
        VR.draw(runes.gl, cellMatrix(w, st.at, rel) * runes.matrix(), VoxelLight{1, 1}, vec4(0.85f, 0.97f, 1.f, 0.1f + 0.3f * breath));
      }
    // the gates' rims and their turning stones
    const VoxelModel& band = itemModel("prop:way_gate_band");
    const VoxelModel& rune = itemModel("prop:way_gate_stone");
    for (auto& [k, g] : gates) {
      const float open = g.closing >= 0 ? 1.f - std::min(1.f, (float)(time - g.closing) / CLOSE_SECS) : std::min(1.f, (float)(time - g.born) / OPEN_SECS);
      const float e = open * open * (3 - 2 * open);
      if (e <= 0.001f) continue;
      const vec3 rel = f.cam.rel(g.c);
      if (!f.cam.frustum.sphere(rel, 2.4f)) continue;
      const float yaw = std::atan2(g.n.x, g.n.z);
      const mat4 M = glm::rotate(glm::translate(mat4(1), rel), yaw, vec3(0, 1, 0));
      if (!begun) { VR.begin(f, f.cam.viewProj); begun = true; }
      if (band.ready()) VR.draw(band.gl, M * glm::scale(mat4(1), vec3(e, e, 1)) * band.matrix(), VoxelLight{1, 1}, vec4(0.9f, 0.98f, 1.f, 0.15f * breath));
      if (rune.ready())
        for (int i = 0; i < 12; i++) {
          const float a = (i + 0.5f) / 12.f * TAU + (float)time * 0.25f;
          const vec3 at(std::sin(a) * (WAY_GATE_W * 0.5f + 0.32f) * e, std::cos(a) * (WAY_GATE_H * 0.5f + 0.32f) * e, 0);
          const mat4 R = glm::rotate(glm::translate(M, at), -a, vec3(0, 0, 1));
          const u8 l = w.getLight(ifloor(g.c.x), ifloor(g.c.y), ifloor(g.c.z));
          VR.draw(rune.gl, R * glm::scale(mat4(1), vec3(e)) * rune.matrix(), VoxelLight{std::max(0.35f, (l >> 4) / 15.f), std::max(0.4f, (l & 15) / 15.f)});
        }
    }
    if (begun) VR.end();
  }

  void drawTranslucent(GameSession& s, const FrameCtx& f) override {
    if (f.portalDepth > 0 || !s.player || !worldScreensOn(s.app)) return;
    // the holo, faint, before a stone you're near (the live one steps in when you point at it)
    ContentDraw& cd = contentDraw();
    bool begun = false;
    const vec3 me = s.player->pos;
    World& w = s.world();
    for (auto& st : stones) {
      const vec3 foot = vec3(st.at) + vec3(0.5f, 0, 0.5f);
      const float d = glm::distance(foot, me);
      if (d > 7.f || worldScreenCovers(st.at, -1)) continue;
      const int facing = w.getMeta(st.at.x, st.at.y, st.at.z) & 3;
      const vec3 fr = wayFront(facing);
      if (glm::dot(me - foot, fr) < 0.2f) continue;   // (from behind: nothing)
      vec3 hc, hr, hu; wayHoloFace(facing, hc, hr, hu);
      const CanvasPic pic = canvasPaint("way:" + st.id, std::hash<std::string>()(st.name) + (st.known ? 1 : 0), 360, 250, [&](ImDrawList* dl, ImVec2) {
        TouchUi ui; ui.dl = dl; ui.size = vec2(360, 250); ui.th = themeHolo(); ui.time = 0;
        ui.begin(); ui.background();
        ui.text(vec2(10, 10), st.name, ui.th.hot, 1.3f);
        ui.line(vec2(10, 32), vec2(350, 32), ui.th.dim, 200);
        ui.text(vec2(10, 42), st.known ? "ATTUNED" : "NOT YET ATTUNED", st.known ? ui.th.good : ui.th.dim);
        ui.wrap(vec2(10, 66), 340, "TOUCH TO CHOOSE A WAYSTONE YOU KNOW. A GATE OPENS BESIDE THE STONE: WALK THROUGH.", ui.th.ink, 1, 6, 16);
      });
      if (!pic.tex) continue;
      const float alpha = std::clamp((7.f - d) / 3.f, 0.f, 1.f) * 0.75f;
      mat4 M(1);   // (the picture's quad is -0.5..0.5: twice the half sizes)
      M[0] = vec4(hr * 2.f, 0); M[1] = vec4(hu * 2.f, 0); M[2] = vec4(glm::normalize(glm::cross(hr, hu)), 0);
      M[3] = vec4(f.cam.rel(glm::dvec3(st.at)) + hc, 1);
      if (!begun) { if (!cd.begin(f, f.cam.viewProj)) return; begun = true; }
      cd.picture(pic.tex, M, vec4(0, 1, 1, 0), vec4(1, 1, 1, alpha), vec2(1, 1), false);
    }
    if (begun) cd.end();
  }

  void drawHud(GameSession& s) override {   // the stone's name over it, up close
    if (!s.player || s.hudHidden || stones.empty()) return;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    const float W = (float)s.app.width, H = (float)s.app.height, z = ui::Z();
    Camera& cam = s.frame.cam;
    for (auto& st : stones) {
      const vec3 top = vec3(st.at) + vec3(0.5f, 2.35f, 0.5f);
      const float d = glm::distance(top, vec3(cam.pos));
      if (d > 10.f) continue;
      vec4 c = cam.viewProj * vec4(cam.rel(glm::dvec3(top)), 1);
      if (c.w <= 0.1f) continue;
      const ImVec2 sp((c.x / c.w * 0.5f + 0.5f) * W, (1 - (c.y / c.w * 0.5f + 0.5f)) * H);
      const char* nm = st.name.c_str();
      const ImVec2 ts = ui::textSize(ui::F_MID, nm);
      const int alpha = (int)(255 * std::clamp((10.f - d) / 3.f, 0.f, 1.f));
      dl->AddRectFilled(ImVec2(sp.x - ts.x / 2 - 6 * z, sp.y - ts.y), ImVec2(sp.x + ts.x / 2 + 6 * z, sp.y), IM_COL32(0, 0, 0, alpha * 107 / 255), 2 * z);
      ui::textShadow(dl, ui::F_MID, ImVec2(sp.x - ts.x / 2, sp.y - ts.y), st.known ? IM_COL32(190, 240, 255, alpha) : IM_COL32(220, 220, 220, alpha), nm, ImVec2(z, z), IM_COL32(0, 0, 0, alpha));
    }
  }

private:
  struct Stone { ivec3 at; std::string id, name; bool known = false; };
  struct Gate { double born = -1, closing = -1; glm::dvec3 c{0}; vec3 n{0, 0, 1}, along{1, 0, 0}; };
  std::vector<Stone> stones;
  std::map<std::string, Gate> gates;
  double time = 0, scanT = 0, moteAcc = 0;

  // where the stone's prop is drawn (render/prop_layer.cpp's way: its turn, a slab under it, as it was set down)
  static mat4 cellMatrix(World& w, ivec3 p, vec3 rel) {
    const BlockId b = w.getBlock(p.x, p.y, p.z);
    const WorldShapeNb nb(w, p.x, p.y, p.z);
    return glm::translate(mat4(1), rel) * propCellMatrix(w.placeRec(p.x, p.y, p.z), sinkOffset(b, nb), propMeta(false, w.getMeta(p.x, p.y, p.z)));
  }
  void flash(GameSession& s, const PortalWindow& pw) {   // a gate opening: a burst of light at its middle
    if (!s.level || !s.level->fx) return;
    for (int i = 0; i < 40; i++) {
      const float a = i / 40.f * TAU;
      const vec3 dir = pw.along * std::sin(a) + vec3(0, std::cos(a), 0);
      s.level->fx->particles("mana_arcane", vec3(pw.c), 1, {{"vel", {dir.x * 2.2f, dir.y * 2.2f, dir.z * 2.2f}}, {"life", 0.8f}, {"size", 0.09f}, {"glow", true}, {"grav", 0}, {"shrink", true}});
    }
  }
};

} // namespace

void registerWaystoneLayer() {
  static bool done = false;
  if (done) return;
  done = true;
  registerRenderLayer([](GameSession&) { return std::make_shared<WaystoneLayer>(); });
}

} // namespace dq
