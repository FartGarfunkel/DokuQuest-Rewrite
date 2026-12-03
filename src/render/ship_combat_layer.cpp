// render/ship_combat_layer.cpp — the ship's fight seen from aboard (sim/ship_combat.h; the state the host steps, or a guest's
// copy of it): the raiders where they really are round the ship (each a corvette of the ship parts by its class and look,
// drawn the way the ship's own hull is, its drive burning), and the bolts in flight, hers azure and theirs red, as bright
// streaks laid along their way. Everything is in the frame the ship flies in, carried into the ship realm as she's turned.
#include "client/session.h"
#include "client/app.h"
#include "render/gl.h"
#include "render/hull_layer.h"
#include "assets/ship_hull.h"
#include "sim/ship_fly.h"
#include "sim/ship_combat.h"
#include "sim/space_traffic.h"
#include "sim/ship_modules.h"
#include "sim/level.h"
#include "sim/player.h"
#include <map>

namespace dq {
namespace {

struct BV { float x, y, z, r, g, b, a; };

class ShipCombatLayer : public RenderLayer {
public:
  explicit ShipCombatLayer(App* a) : app(a) {}
  ~ShipCombatLayer() override { if (vbo) glDeleteBuffers(1, &vbo); if (vao) glDeleteVertexArrays(1, &vao); }
  const char* name() const override { return "shipCombat"; }
  int order() const override { return 114; }
  void update(GameSession&, double d) override { dt = d; }
  void drawOpaque(GameSession& s, const FrameCtx& f) override {
    if (!s.player || s.player->realm != REALM_SHIP || f.portalDepth > 0) return;
    Level& lv = *s.level;
    pose = shipPoseDrawn(lv, nowSeconds());
    if (pose.mode != FlyMode::Space) return;
    const CombatState& C = shipCombatOf(lv);
    if (C.ships.empty()) return;
    const glm::dmat3 T = shipFrameTurn(pose);
    const double lag = std::clamp(nowSeconds() - C.at, 0.0, 0.25);
    FrameCtx clear = f;   // (no fog out in space: the realm's own would hide them past its walls)
    clear.fogStart = 1e8f; clear.fogEnd = 2e8f; clear.nearFog = vec3(0); clear.heightFog = vec4(0); clear.mist = 0;
    for (const CombatShip& e : C.ships) {
      const std::string key = e.cls + "#" + std::to_string(e.look);
      auto& P = pics[key];
      if (!P.model) {
        ShipAssembly A;
        if (!spaceShipAssembly(e.cls, e.look, A)) continue;
        P.model = hull::shipHullOf(A);
        P.pic = std::make_unique<ShipHullPicture>(*app);
      }
      if (!P.model) continue;
      const glm::dvec3 at = shipFrameToRealm(lv, e.p + glm::dvec3(e.v) * lag, pose);
      const vec3 mid = (P.model->lo + P.model->hi) * 0.5f;
      const mat4 model = glm::translate(mat4(1), vec3(at - f.cam.origin)) * mat4(glm::mat3(T * glm::mat3_cast(e.q))) * glm::translate(mat4(1), -mid);
      P.pic->draw(*P.model, clear, model, e.state == CombatShip::FLEE ? 1.f : 0.75f, dt);
    }
  }
  void drawTranslucent(GameSession& s, const FrameCtx& f) override {
    if (!s.player || s.player->realm != REALM_SHIP || f.portalDepth > 0 || pose.mode != FlyMode::Space) return;
    const CombatState& C = shipCombatOf(*s.level);
    if (C.bolts.empty() && C.ships.empty()) return;
    if (!shader.ok() && !failed && !shader.load("ship_bolts.glsl", "ship_bolts.glsl")) failed = true;
    if (failed) return;
    const glm::dmat3 T = shipFrameTurn(pose);
    const double lag = std::clamp(nowSeconds() - C.at, 0.0, 0.25);
    const vec3 eye = vec3(f.cam.pos - f.cam.origin);
    V.clear();
    // a size that holds a few pixels however far off it is (the screen's pixel at that distance)
    const float px = 2.f * std::tan(glm::radians(f.cam.fov) * 0.5f) / std::max(1.f, (float)s.app.height);
    const ShipFootprint& fp0 = shipFootprint(*s.level);
    const vec3 nose = vec3(fp0.anchor + glm::dvec3(0, 2.5, fp0.lo.z - 1) - f.cam.origin);
    for (const Bolt& b : C.bolts) {   // each a streak along its way, bright at its head, its tail no further back than her guns
      const vec3 a = vec3(shipFrameToRealm(*s.level, b.p + glm::dvec3(b.v) * lag, pose) - f.cam.origin);
      const vec3 dir = glm::normalize(vec3(T * glm::dvec3(b.v)) + vec3(1e-6f));
      float len = b.mine ? 70.f : 45.f;   // (about a frame and a half of its flight)
      if (b.mine) len = std::clamp(glm::dot(a - nose, dir) + 12.f, 0.f, len);
      const vec3 tail = a - dir * len;
      const float wa = std::max(b.mine ? 0.6f : 0.8f, glm::length(a - eye) * px * 4.f), wt = std::max(0.25f, glm::length(tail - eye) * px * 2.f);
      const vec3 sa = glm::normalize(glm::cross(dir, eye - a) + vec3(1e-6f)) * wa, st = glm::normalize(glm::cross(dir, eye - tail) + vec3(1e-6f)) * wt;
      const vec3 col = b.mine ? vec3(0.45f, 0.85f, 1.f) : vec3(1.f, 0.32f, 0.22f);
      auto v = [&](vec3 p, float al) { V.push_back({p.x, p.y, p.z, col.r, col.g, col.b, al}); };
      v(a - sa, 1); v(a + sa, 1); v(tail + st, 0); v(a - sa, 1); v(tail + st, 0); v(tail - st, 0);
    }
    for (const CombatShip& e : C.ships) {   // each raider's drive glow at its tail: a soft diamond facing the eye, seen from afar
      const vec3 c = vec3(shipFrameToRealm(*s.level, e.p + glm::dvec3(e.v) * lag, pose) - f.cam.origin);
      const vec3 back = vec3(T * glm::dvec3(glm::mat3_cast(e.q) * glm::dvec3(0, 0, 1)));
      const vec3 g = c + back * 9.f;
      const float dist = glm::length(g - eye), r = std::max(3.f, dist * px * 6.f);
      const vec3 to = glm::normalize(eye - g + vec3(1e-6f));
      const vec3 ux = glm::normalize(glm::cross(to, std::fabs(to.y) > 0.9f ? vec3(1, 0, 0) : vec3(0, 1, 0))) * r, uy = glm::cross(to, ux);
      const vec3 col = e.state == CombatShip::FLEE ? vec3(1.f, 0.85f, 0.5f) : vec3(1.f, 0.45f, 0.2f);
      auto v = [&](vec3 p, float al) { V.push_back({p.x, p.y, p.z, col.r, col.g, col.b, al}); };
      const vec3 k[4] = {g + ux, g + uy, g - ux, g - uy};
      for (int i = 0; i < 4; i++) { v(g, 0.9f); v(k[i], 0); v(k[(i + 1) % 4], 0); }
    }
    if (C.firing) {   // the guns' mouths flash while the cannon fires (each muzzle about her middle: the realm's own place)
      const ShipFootprint& fp = shipFootprint(*s.level);
      const std::vector<vec3> mz = C.muzzles.empty() ? std::vector<vec3>{vec3(0, 2.5f, fp.lo.z - 1)} : C.muzzles;
      const float flick = 0.6f + 0.4f * std::sin((float)nowSeconds() * 47.f);
      for (const vec3& m : mz) {
        const vec3 g = vec3(fp.anchor + glm::dvec3(m) - f.cam.origin);
        const float r = std::min(1.6f, glm::length(g - eye) * 0.06f) * flick;   // (small from the helm, a flash from outside)
        const vec3 to = glm::normalize(eye - g + vec3(1e-6f));
        const vec3 ux = glm::normalize(glm::cross(to, std::fabs(to.y) > 0.9f ? vec3(1, 0, 0) : vec3(0, 1, 0))) * r, uy = glm::cross(to, ux);
        const vec3 col(0.55f, 0.9f, 1.f);
        auto v = [&](vec3 p, float al) { V.push_back({p.x, p.y, p.z, col.r, col.g, col.b, al}); };
        const vec3 k[4] = {g + ux, g + uy, g - ux, g - uy};
        for (int i = 0; i < 4; i++) { v(g, 1.f); v(k[i], 0); v(k[(i + 1) % 4], 0); }
      }
    }
    if (V.empty()) return;
    if (!vao) {
      glGenVertexArrays(1, &vao); glGenBuffers(1, &vbo);
      glBindVertexArray(vao); glBindBuffer(GL_ARRAY_BUFFER, vbo);
      glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(BV), (void*)0);
      glEnableVertexAttribArray(1); glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(BV), (void*)12);
      glBindVertexArray(0);
    }
    shader.use(); f.apply(shader); shader.set("uViewProj", f.cam.viewProj);
    GLboolean cull = glIsEnabled(GL_CULL_FACE);
    glDisable(GL_CULL_FACE); glEnable(GL_DEPTH_TEST); glDepthMask(GL_FALSE); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glBindVertexArray(vao); glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, V.size() * sizeof(BV), V.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)V.size());
    glBindVertexArray(0);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glDepthMask(GL_TRUE);
    if (cull) glEnable(GL_CULL_FACE);
  }
private:
  App* app;
  double dt = 0;
  ShipPose pose;
  struct Pic { const hull::Model* model = nullptr; std::unique_ptr<ShipHullPicture> pic; };
  std::map<std::string, Pic> pics;
  Shader shader; bool failed = false;
  GLuint vao = 0, vbo = 0;
  std::vector<BV> V;
};

}  // namespace

void registerShipCombatLayer() { registerRenderLayer([](GameSession& s) { return std::make_shared<ShipCombatLayer>(&s.app); }); }

} // namespace dq
