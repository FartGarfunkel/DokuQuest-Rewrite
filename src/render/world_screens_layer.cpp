// render/world_screens_layer.cpp — the screens used where they stand (ui/world_screens.h): the one you took, the one your
// crosshair is on and the ones the others are using are painted live each frame with their apps (ui/screen_apps.h) into
// pictures of their own (ui/world_canvas.h) and drawn glowing on their faces, a hair proud of the readout under them (the
// readout layers leave those screens alone: worldScreenCovers).
#include "render/item_layers.h"
#include "render/content_draw.h"
#include "ui/world_screens.h"
#include "ui/world_canvas.h"
#include "client/app.h"
#include "client/session.h"
#include <cstdio>

namespace dq {
namespace {

class WorldScreensLayer : public RenderLayer {
public:
  const char* name() const override { return "world screens"; }
  int order() const override { return 116; }
  void drawOpaque(GameSession& s, const FrameCtx& f) override {
    if (!s.player || !s.level) return;
    const auto jobs = worldScreensJobs();
    if (jobs.empty()) return;
    // the pictures first (each is drawn into a target of its own), then onto the faces
    std::vector<std::pair<unsigned, mat4>> draw;
    for (const ScreenPaintJob& j : jobs) {
      char key[64]; if (j.npc) std::snprintf(key, sizeof key, "wscr:npc%u", j.npc); else std::snprintf(key, sizeof key, "wscr:%d,%d,%d,%d", j.pos.x, j.pos.y, j.pos.z, j.idx);
      const CanvasPic pic = canvasPaint(key, ++ver, (int)j.px.x, (int)j.px.y, [&](ImDrawList* dl, ImVec2) { worldScreensPaintOne(s, j, dl, f.time); });
      if (!pic.tex) continue;
      const vec3 n = screenNormal(j.face);
      mat4 M(1); M[0] = vec4(j.face.right * 2.f, 0); M[1] = vec4(j.face.up * 2.f, 0); M[2] = vec4(n, 0);
      M[3] = vec4(f.cam.rel(glm::dvec3(j.pos)) + j.face.c + n * 0.0025f, 1);
      draw.push_back({pic.tex, M});
    }
    ContentDraw& cd = contentDraw();
    if (draw.empty() || !cd.begin(f, f.cam.viewProj)) return;
    for (auto& [tex, M] : draw) cd.picture(tex, M, vec4(0, 1, 1, 0), vec4(1), vec2(1, 1), false);   // (the picture is upside down as GL draws it; a screen's own light)
    cd.end();
  }
private:
  u64 ver = 0;
};

}  // namespace

void registerWorldScreensLayer() { registerRenderLayer([](GameSession&) { return std::make_shared<WorldScreensLayer>(); }); }

} // namespace dq
