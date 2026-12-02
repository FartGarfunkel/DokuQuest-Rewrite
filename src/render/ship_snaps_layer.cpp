// render/ship_snaps_layer.cpp — the hands-on builder's lit places on your ship at the station's build pad (sim/
// ship_build_hands.h): with a ship part in hand every place it fits glows on the ship (azure), the one you look at brighter
// (amber, with a line of light), and the ship shows the part fitted there (its ghost: assets/ship_hull.h's preview); with
// the ship wrench in hand the parts fitted glow red, the one you look at brightest. The places pulse slowly.
#include "render/travel_fx.h"
#include "client/app.h"
#include "client/session.h"
#include "assets/ship_hull.h"
#include "sim/ship_build_hands.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/physics.h"
#include "ui/theme.h"
#include <imgui.h>

namespace dq {

namespace {

class ShipSnapsLayer : public RenderLayer {
public:
  const char* name() const override { return "ship_snaps"; }
  int order() const override { return 113; }   // (after the station's outside and the ship on its pad)
  void update(GameSession& s, double dt) override {
    t += dt;
    snaps.clear(); looked = -1;
    const bool screenUp = s.app.topScreen() && std::string(s.app.topScreen()->id()) == "ship_builder";   // (the builder's screen keeps its own preview)
    if (s.player && !screenUp) {
      Player& p = *s.player;
      snaps = handSnaps(*s.level, p);
      const vec3 eye(p.pos.x, p.pos.y + p.eye, p.pos.z);
      looked = handSnapLooked(snaps, eye, lookVector(p.yaw, p.pitch));
    }
    // the ghost: the ship with the part in hand fitted where you look
    ShipAssembly A;
    const bool ghost = looked >= 0 && handSnapPreview(*s.level, *s.player, snaps[(size_t)looked], A);
    if (ghost) {
      const std::string k = shipAssemblyToJson(A).dump();
      if (k != shown) { hull::setShipHullPreview(&A); shown = k; }
    } else if (!shown.empty()) { if (!screenUp) hull::setShipHullPreview(nullptr); shown.clear(); }
  }
  void drawTranslucent(GameSession& s, const FrameCtx& f) override {
    if (snaps.empty() || f.portalDepth > 0) return;
    const float pulse = 0.55f + 0.2f * std::sin((float)t * 3.f);
    for (size_t i = 0; i < snaps.size(); i++) {
      const HandSnap& h = snaps[i];
      const bool on = (int)i == looked;
      const vec3 dye = vec3((float)((h.colour >> 16) & 255), (float)((h.colour >> 8) & 255), (float)(h.colour & 255)) / 255.f;
      const vec3 col = h.paint ? dye : h.fitted ? vec3(1.f, 0.32f, 0.26f) : on ? vec3(1.f, 0.72f, 0.36f) : vec3(0.56f, 0.84f, 1.f);
      drawWarpGlow(f, f.cam.rel(glm::dvec3(h.at)), on ? 1.4f : 0.9f, vec3(0, 1, 0), col, on ? 1.f : pulse, on ? 0.6f : 0.f);
    }
  }
  void drawHud(GameSession& s) override {   // the place you look at, named under the crosshair
    if (looked < 0 || looked >= (int)snaps.size()) return;
    const HandSnap& h = snaps[(size_t)looked];
    const std::string text = (h.paint ? "Paint: " : h.fitted ? "Take off: " : "Fit: ") + h.label;
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    const ImVec2 sz = ImGui::CalcTextSize(text.c_str());
    const ImVec2 at((float)s.app.width * 0.5f - sz.x * 0.5f, (float)s.app.height * 0.5f + 28.f * ui::Z());
    dl->AddRectFilled(ImVec2(at.x - 8, at.y - 4), ImVec2(at.x + sz.x + 8, at.y + sz.y + 4), IM_COL32(12, 18, 26, 170), 4.f);
    dl->AddText(at, h.fitted ? IM_COL32(255, 120, 100, 255) : IM_COL32(255, 196, 120, 255), text.c_str());
  }
private:
  double t = 0;
  std::vector<HandSnap> snaps;
  int looked = -1;
  std::string shown;
};

} // namespace

void registerShipSnapsLayer() { registerRenderLayer([](GameSession&) { return std::make_shared<ShipSnapsLayer>(); }); }

} // namespace dq
