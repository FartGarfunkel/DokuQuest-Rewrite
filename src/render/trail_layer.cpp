// render/trail_layer.cpp — what the fragment trail shows in the world (sim/trail.h): a pillar of violet light standing
// over a fragment's arena till its guardian is beaten (seen from far across its world, through the haze: the way to it),
// the Rift Compass panel's live needle on its dial aboard the ship (the bearing from the ship's star to the next fragment,
// as if the panel looked straight out through its wall; the ten pips round it, lit for the fragments set), and the sky
// going the rift's colour round an awake guardian (p.data "riftSky": sim/guardian_fight.cpp).
#include "client/session.h"
#include "client/app.h"
#include "render/content_draw.h"
#include "sim/trail.h"
#include "sim/endstory.h"
#include "sim/player.h"
#include "gen/space_bodies.h"
#include "core/registry.h"
#include "world/world.h"
#include "world/dims.h"
#include "imgui.h"

namespace dq {

void registerTrailLayer();

namespace {

constexpr int SCAN_R = 12, SCAN_EVERY = 20;

class TrailLayer : public RenderLayer {
public:
  const char* name() const override { return "trail"; }
  int order() const override { return 118; }

  void drawTranslucent(GameSession& s, const FrameCtx& f) override {
    if (!s.player || !s.level) return;
    if (!tex) {   // a soft white strip: bright down its middle, fading to its edges
      std::vector<u8> px(32 * 4 * 4, 0);
      for (int y = 0; y < 4; y++) for (int x = 0; x < 32; x++) {
        const float u = std::fabs((x + 0.5f) / 16.f - 1.f), a = std::pow(std::max(0.f, 1 - u), 1.6f);
        u8* d = &px[((size_t)y * 32 + x) * 4]; d[0] = d[1] = d[2] = 255; d[3] = (u8)(a * 255);
      }
      tex = makeTexRGBA(32, 4, px.data(), false, false);
      std::vector<u8> w(4 * 4, 255); solid = makeTexRGBA(2, 2, w.data(), true, false);
    }
    Level& lv = *s.level; Player& p = *s.player;
    ContentDraw& cd = contentDraw();
    bool begun = false;
    auto begin = [&] { if (!begun) begun = cd.begin(f, f.cam.viewProj, false); return begun; };
    const float t = (float)f.time;
    // the arena's pillar of light
    if (const BodyCard* b = bodyOfRealm(p.realm); b && b->places.is_array())
      for (const json& pl : b->places) {
        if (pl.value("kind", std::string()) != "arena" || trailFallen(lv, pl.value("step", 0))) continue;
        const glm::dvec3 c(pl.value("x", 0) + 0.5, dimBase(DIM_OVERWORLD), pl.value("z", 0) + 0.5);
        const vec3 rc = f.cam.rel(c);
        vec3 to = rc; to.y = 0;
        const float d = std::max(1.f, glm::length(to));
        const vec3 right = glm::normalize(vec3(-to.z, 0, to.x) / d + vec3(1e-6f, 0, 0));
        const float width = std::max(3.f, d * 0.012f), H = 256.f;
        if (!begin()) return;
        for (int layer = 0; layer < 2; layer++) {   // (a wide soft glow, a narrow bright core)
          const float wl = layer ? width * 0.35f : width, alpha = (layer ? 0.75f : 0.32f) * (0.85f + 0.15f * std::sin(t * 2.f + layer));
          mat4 m(1);
          m[0] = vec4(right * wl, 0); m[1] = vec4(0, H, 0, 0); m[2] = vec4(glm::normalize(to / d * -1.f), 0) * 0.001f; m[3] = vec4(rc + vec3(0, H * 0.5f, 0), 1);
          cd.picture(tex, m, vec4(0, 0, 1, 1), layer ? vec4(0.92f, 0.78f, 1.f, alpha) : vec4(0.62f, 0.32f, 1.f, alpha), vec2(1, 1), false);
        }
      }
    // the Rift Compass panels near: their needles
    if (frameNo++ % SCAN_EVERY == 0) {
      panels.clear();
      World& w = s.world();
      const Registry& R = reg();
      if (panelId < 0) { panelId = 0; for (size_t i = 1; i < R.blocks.size(); i++) if (R.blocks[i].has("riftPanel")) panelId = (int)i; }
      if (panelId > 0) {
        const ivec3 c = ivec3(glm::floor(vec3(p.pos)));
        for (int x = c.x - SCAN_R; x <= c.x + SCAN_R; x++) for (int z = c.z - SCAN_R; z <= c.z + SCAN_R; z++) for (int y = c.y - 6; y <= c.y + 6; y++)
          if (w.getBlock(x, y, z) == (BlockId)panelId) panels.push_back({ivec3(x, y, z), (int)(w.getMeta(x, y, z) & 3)});
      }
    }
    if (!panels.empty()) {
      const TrailBearing tb = trailBearing(lv, p);
      static const float TURN[4] = {0.f, -PI / 2, PI, PI / 2};
      const int frags = std::min(RIFT_NEED, riftRec(lv).value("frags", 0));
      for (auto& [pos, meta] : panels) {
        if (!begin()) return;
        const float yaw = TURN[meta];
        const mat4 cell = glm::rotate(glm::translate(mat4(1), f.cam.rel(glm::dvec3(pos)) + vec3(0.5f, 0.5f, 0.5f)), yaw, vec3(0, 1, 0));
        const vec3 C(0, 0.04f, -0.36f);   // (the dial's middle, just before its face, in the panel's space: its wall at -z)
        // the needle's angle on the dial: up is straight out through the wall
        float a = t * 0.9f;   // (searching: at its star, or nothing to point at)
        if (tb.ok && !tb.inSystem) { const float bearing = std::atan2(-tb.dir.x, -tb.dir.z); a = -(bearing - (yaw + PI)); }
        const mat4 needle = glm::scale(glm::rotate(glm::translate(cell, C), a, vec3(0, 0, 1)), vec3(1));
        cd.picture(solid, glm::scale(glm::translate(needle, vec3(0, 0.1f, 0)), vec3(0.03f, 0.2f, 1)), vec4(0, 0, 1, 1), vec4(0.92f, 0.8f, 1.f, 1), vec2(1, 1), false);
        cd.picture(solid, glm::scale(glm::translate(needle, vec3(0, -0.06f, 0)), vec3(0.025f, 0.12f, 1)), vec4(0, 0, 1, 1), vec4(0.2f, 0.1f, 0.3f, 1), vec2(1, 1), false);
        cd.picture(tex, glm::scale(glm::translate(cell, C + vec3(0, 0, 0.002f)), vec3(0.07f, 0.07f, 1)), vec4(0, 0, 1, 1), vec4(0.8f, 0.5f, 1.f, 0.9f), vec2(1, 1), false);
        for (int i = 0; i < RIFT_NEED; i++) {   // its pips: the fragments set
          const float q = TAU * i / RIFT_NEED;
          const vec3 at = C + vec3(std::sin(q) * 0.27f, std::cos(q) * 0.27f, 0.001f);
          cd.picture(solid, glm::scale(glm::translate(cell, at), vec3(0.03f, 0.03f, 1)), vec4(0, 0, 1, 1), i < frags ? vec4(0.85f, 0.6f, 1.f, 1) : vec4(0.15f, 0.1f, 0.22f, 1), vec2(1, 1), false);
        }
      }
    }
    if (begun) cd.end();
  }

  void drawHud(GameSession& s) override {   // the sky the rift's colour round a guardian
    if (!s.player || s.player->realm < REALM_FAR0) return;
    const json& d = s.player->data;
    const float v = d.contains("riftSky") && d["riftSky"].is_number() ? std::min(1.f, d["riftSky"].get<float>()) : 0.f;
    eased += (v - eased) * 0.05f;
    if (eased < 0.01f) return;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    const float W = (float)s.app.width, H = (float)s.app.height;
    const ImU32 top = IM_COL32(96, 30, 150, (int)(110 * eased)), mid = IM_COL32(60, 10, 100, 0);
    dl->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(W, H * 0.55f), top, top, mid, mid);
    const ImU32 edge = IM_COL32(40, 0, 70, (int)(90 * eased)), none = IM_COL32(40, 0, 70, 0);
    dl->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(W * 0.12f, H), edge, none, none, edge);
    dl->AddRectFilledMultiColor(ImVec2(W * 0.88f, 0), ImVec2(W, H), none, edge, edge, none);
  }

private:
  GLuint tex = 0, solid = 0;
  int panelId = -1;
  u64 frameNo = 0;
  float eased = 0;
  std::vector<std::pair<ivec3, int>> panels;
};

}  // namespace

void registerTrailLayer() { registerRenderLayer([](GameSession&) { return std::make_shared<TrailLayer>(); }); }

} // namespace dq
