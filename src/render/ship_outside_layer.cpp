// render/ship_outside_layer.cpp — the ship and the world it's in, each seen from the other (free flight, sim/ship_fly.h). The
// ship's rooms stay in their realm; its pose places them in a world (in its air, or landed):
//   - aboard: the world outside drawn through the pose, its sky where the ship's own space sky would be and its land
//     where nothing of the ship is in front of it. The camera is the same eye, only put into the world's frame (its place
//     and its turn by the ship's), so the depths agree: the land outside meets the hull, the glass and the open doorway.
//     The world is kept loaded round the ship (with any friends in it).
//   - outside, in that world: the ship's rooms drawn through the pose the other way (the doorway and the canopy's glass
//     show the real cabin); render/hull_layer.cpp draws the hull at the same pose.
// Both ways the creatures and the people over there are drawn too (their own layers, from the camera over there), and from
// aboard the far land past the loaded chunks and the world's clouds.
// Space needs nothing here: the ship realm's own sky is the outside (render/sky.cpp turned with the ship).
#include "render/ship_view.h"
#include "client/session.h"
#include "client/app.h"
#include "render/sky.h"
#include "render/sky_bodies.h"
#include "render/world_renderer.h"
#include "render/distant.h"
#include "render/clouds.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/ship_fly.h"
#include "world/world.h"
#include "world/dims.h"
#include <map>
#include <cstring>

namespace dq {

Camera shipViewCamera(const Camera& in, const ShipXform& X, bool toOuter) {
  Camera c = in;
  const glm::dmat3 R = toOuter ? X.R : glm::transpose(X.R);
  c.pos = toOuter ? X.toOuter(in.pos) : X.toShip(in.pos);
  // the camera's turn (Ry(yaw) Rx(pitch) Rz(roll)) carried over, and taken apart again the same way
  const glm::dmat3 C0 = glm::dmat3(glm::rotate(glm::dmat4(1), (double)in.yaw, glm::dvec3(0, 1, 0)) * glm::rotate(glm::dmat4(1), (double)in.pitch, glm::dvec3(1, 0, 0)) *
                                   glm::rotate(glm::dmat4(1), (double)in.roll, glm::dvec3(0, 0, 1)));
  const glm::dmat3 C = R * C0;
  const glm::dvec3 f = C * glm::dvec3(0, 0, -1);
  c.pitch = (float)std::asin(std::clamp(f.y, -1.0, 1.0));
  c.yaw = (float)std::atan2(-f.x, -f.z);
  const glm::dmat3 YP = glm::dmat3(glm::rotate(glm::dmat4(1), (double)c.yaw, glm::dvec3(0, 1, 0)) * glm::rotate(glm::dmat4(1), (double)c.pitch, glm::dvec3(1, 0, 0)));
  const glm::dmat3 Z = glm::transpose(YP) * C;
  c.roll = (float)std::atan2(Z[0][1], Z[0][0]);
  c.realm = toOuter ? X.realm : REALM_SHIP;
  c.update();
  return c;
}

namespace {

class ShipOutsideLayer : public RenderLayer {
public:
  const char* name() const override { return "shipOutside"; }
  int order() const override { return 14; }   // (before the portal views and the particles)

  void update(GameSession& s, double dt) override {
    (void)dt;
    mode = 0;
    if (!s.player) return;
    Level& lv = *s.level;
    pose = shipPoseDrawn(lv, nowSeconds());
    if (!shipOuterXform(lv, X, &pose)) {
      // coming down from space over a world: its land under the ship streamed and meshed ahead of the hand-over into its air,
      // so it is there the moment she enters (nothing drawn from here yet: the sky's ground globe stands in for it)
      int lr = -1; glm::dvec3 la;
      if (s.player->realm == REALM_SHIP && shipLandBelow(lv, lr, la, &pose)) {
        for (auto it = rs.begin(); it != rs.end();) it = it->first != lr && it->first != REALM_SHIP ? rs.erase(it) : std::next(it);
        std::vector<StreamAnchor> a = {{vec3(la), s.app.settings.renderDist, true}};
        if (lv.net) lv.net->streamAnchors(lr, a);
        lv.world(lr).stream(a, 1.5);
        if (WorldRenderer* wr = rendererFor(s, lr)) {
          ShipXform FX; FX.on = true; FX.realm = lr; FX.p = la; FX.R = glm::dmat3(1); FX.anchor = shipFootprint(lv).anchor;
          cam = shipViewCamera(s.frame.cam, FX, true);
          wr->update(cam, *s.app.pool, 2.0);
          FrameCtx uf = s.frame; uf.cam = cam;
          if (lodRealm != lr) { lod.reset(); lodRealm = lr; }
          lod.realR = s.worldRenderer.budgetR;
          lod.update(*s.level, lv.world(lr), uf, *s.app.pool, dt, s.app.tiles);
        }
        r = nullptr;
        return;
      }
      drop(); return;
    }
    if (s.player->realm == REALM_SHIP) mode = 1;
    else if (s.player->realm == X.realm) mode = 2;
    else { drop(); return; }
    const int realm = mode == 1 ? X.realm : REALM_SHIP;
    // keep the other side loaded round the ship (aboard: the world and any friends in it; outside: the ship's rooms)
    const glm::dvec3 mid = mode == 1 ? X.p : X.anchor;
    std::vector<StreamAnchor> a = {{vec3(mid), mode == 1 ? s.app.settings.renderDist : 2, mode == 1}};
    if (mode == 1 && lv.net) lv.net->streamAnchors(realm, a);
    lv.world(realm).stream(a, 1.5);
    for (auto it = rs.begin(); it != rs.end();) it = it->first != X.realm && it->first != REALM_SHIP ? rs.erase(it) : std::next(it);   // (a world left behind)
    WorldRenderer* wr = rendererFor(s, realm);
    if (!wr) return;
    cam = shipViewCamera(s.frame.cam, X, mode == 1);
    wr->update(cam, *s.app.pool, 2.0);
    if (mode == 1) {   // aboard: the far land past the chunks and the world's clouds, from the camera out there
      FrameCtx uf = s.frame; uf.cam = cam;
      if (lodRealm != X.realm) { lod.reset(); lodRealm = X.realm; }
      lod.realR = s.worldRenderer.budgetR;
      lod.update(*s.level, lv.world(X.realm), uf, *s.app.pool, dt, s.app.tiles);
      clouds.update(*s.level, uf, skyOf(uf));
    }
  }

  void drawOpaque(GameSession& s, const FrameCtx& f) override {
    if (!mode || f.portalDepth > 0 || !r) return;
    vf = f; vf.lightVolOn = false; vf.roomOn = false;
    vf.cam = shipViewCamera(f.cam, X, mode == 1);
    if (mode == 1) {   // the world's own sky where nothing of the ship is (its space sky drawn there first)
      s.sky->computeFrame(*s.level, vf, s.app.settings.renderDist, false);
      s.sky->draw(vf, true);
      drawSkyGlobes(vf);   // (its sky's bodies, and the world below whole where its land isn't in yet: render/sky_bodies.h)
    }
    glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glEnable(GL_CULL_FACE); glCullFace(GL_BACK);
    r->pushView();
    r->drawOpaque(vf);
    r->drawCutout(vf);
    r->popView();
    if (mode == 1) lod.draw(vf, skyOf(vf), s.app.tileTex);
    drawOthers(s);
    if (mode == 1) { clouds.drawOpaque(vf, skyOf(vf)); clouds.drawWisps(vf, skyOf(vf)); }
    drawn = true;
  }
  // the creatures and the people on the other side, drawn by their own layers from the camera over there: as if you stood
  // there for the moment (your own body stays where it is, in the cabin or out on the land)
  void drawOthers(GameSession& s) {
    if (others.empty()) for (auto& l : s.layers) if (!std::strcmp(l->name(), "creatures") || !std::strcmp(l->name(), "characters")) others.push_back(l.get());
    Player& me = *s.player;
    const int realm0 = me.realm; const vec3 pos0 = me.pos, prev0 = me.prevPos; const bool gone0 = me.removed;
    me.realm = vf.cam.realm;
    me.pos = vec3(mode == 1 ? X.toOuter(glm::dvec3(pos0)) : X.toShip(glm::dvec3(pos0)));
    me.prevPos = vec3(mode == 1 ? X.toOuter(glm::dvec3(prev0)) : X.toShip(glm::dvec3(prev0)));
    me.removed = true;   // (not drawn a second time over there)
    glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glEnable(GL_CULL_FACE); glCullFace(GL_BACK);
    for (RenderLayer* l : others) l->drawOpaque(s, vf);
    me.realm = realm0; me.pos = pos0; me.prevPos = prev0; me.removed = gone0;
  }
  void drawTranslucent(GameSession& s, const FrameCtx& f) override {
    (void)s;
    if (!drawn || !mode || f.portalDepth > 0 || !r) return;
    drawn = false;
    r->pushView();
    r->drawTranslucent(vf);
    r->popView();
    glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glDepthMask(GL_TRUE);
  }

private:
  int mode = 0;          // 0 nothing, 1 aboard (the world outside), 2 outside (the ship's rooms)
  ShipPose pose;
  ShipXform X;
  Camera cam;
  FrameCtx vf;
  bool drawn = false;
  DistantTerrain lod; int lodRealm = -1;   // (the far land of the world outside)
  CloudRenderer clouds;
  std::vector<RenderLayer*> others;
  WorldRenderer* r = nullptr;   // (this frame's: the other side's)
  // a renderer each for the world outside and the ship's rooms, kept while the ship is in a world (walking out and back in
  // needs both meshed already: no hitch at the ramp)
  std::map<int, std::unique_ptr<WorldRenderer>> rs;

  WorldRenderer* rendererFor(GameSession& s, int realm) {
    auto& u = rs[realm];
    if (!u) {
      u = std::make_unique<WorldRenderer>();
      if (!u->init(s.app.settings, s.app.tileTex)) { u.reset(); r = nullptr; return nullptr; }
      u->setWorld(&s.level->world(realm));
      u->remeshAll();
    }
    r = u.get();
    return r;
  }
  void drop() { mode = 0; r = nullptr; rs.clear(); }
};

}  // namespace

void registerShipOutsideLayer() { registerRenderLayer([](GameSession&) { return std::make_shared<ShipOutsideLayer>(); }); }

} // namespace dq
