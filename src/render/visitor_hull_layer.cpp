// render/visitor_hull_layer.cpp — travellers' own ships in this world (sim/visitor_ships.h), drawn as the world's own ship
// is (render/hull_layer.cpp: the same model, shader and pictures): aboard one, round its rooms; in the world it stands in or
// flies over, at its pose there, its gear let down once it has landed. One picture per ship (each its own assembly).
#include "render/sky.h"
#include "render/hull_layer.h"
#include "render/gl.h"
#include <algorithm>
#include "client/session.h"
#include "client/app.h"
#include "assets/ship_hull.h"
#include "sim/visitor_ships.h"
#include "sim/ship_modules.h"
#include "sim/level.h"
#include "sim/player.h"
#include "world/dims.h"
#include <map>

namespace dq {
namespace {

class VisitorHullLayer : public RenderLayer {
public:
  explicit VisitorHullLayer(App* a) : app(a) {}
  const char* name() const override { return "visitor hulls"; }
  int order() const override { return 111; }
  void update(GameSession& s, double dt) override { clock += dt; frameDt = dt; }
  void drawOpaque(GameSession& s, const FrameCtx& f) override {
    if (!s.player || f.portalDepth > 0) return;
    Level& lv = *s.level;
    const std::vector<std::string> owners = visitorOwners(lv);
    for (auto it = pics.begin(); it != pics.end();) { if (std::find(owners.begin(), owners.end(), it->first) == owners.end()) it = pics.erase(it); else ++it; }
    const double now = nowSeconds();
    const int base = dimBase(DIM_OVERWORLD);
    for (const std::string& o : owners) {
      ShipAssembly A;
      if (!visitorAssembly(lv, o, A)) continue;
      const hull::Model* M = hull::shipHullOf(A);
      if (!M) continue;
      const ShipPose pose = visitorPoseDrawn(lv, o, now);
      const int realm = visitorRealmOf(lv, o);
      mat4 place(1);
      vec3 mid = (M->lo + M->hi) * 0.5f;
      if (s.player->realm == realm) {   // aboard: round its rooms
        place = glm::translate(mat4(1), f.cam.rel(glm::dvec3(0, base, 0)));
        mid += f.cam.rel(glm::dvec3(0, base, 0));
      } else {
        ShipXform X;
        if (!visitorXform(lv, o, X, &pose) || X.realm != s.player->realm) continue;
        place = glm::translate(mat4(1), vec3(X.p - f.cam.origin)) * mat4(glm::mat3(X.R)) * glm::translate(mat4(1), vec3(glm::dvec3(0, base, 0) - X.anchor));
        mid = vec3(X.toOuter(glm::dvec3(mid) + glm::dvec3(0, base, 0)) - f.cam.origin);
      }
      if (!f.cam.frustum.sphere(mid, glm::length(M->hi - M->lo) * 0.5f + 8.f)) continue;
      auto& pic = pics[o];
      if (!pic) pic = std::make_unique<ShipHullPicture>(*app);
      const bool flying = pose.mode == FlyMode::Air;
      const float burn = flying ? std::clamp(0.5f + std::fabs(pose.speed) / 60.f, 0.5f, 1.f) : pose.mode == FlyMode::Landed ? 0.12f : 0.45f;
      const vec4 haze = s.player->realm == realm ? vec4(0) : skyAirHaze(lv, f.cam.realm, f.cam.pos, glm::length(mid));   // (through the air, as everything in the sky)
      pic->draw(*M, f, place, burn, frameDt, std::clamp(pose.gear, 0.f, 1.f), haze);
    }
  }
private:
  App* app;
  std::map<std::string, std::unique_ptr<ShipHullPicture>> pics;
  double clock = 0, frameDt = 0;
};

}  // namespace

void registerVisitorHullLayer() { registerRenderLayer([](GameSession& s) { return std::make_shared<VisitorHullLayer>(&s.app); }); }

} // namespace dq
