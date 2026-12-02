// render/ship_thrust_fx.cpp — the ship's small jets as the pilot works them (sim/ship_flight.h ShipPose: retro, rcs, hover;
// the host's and so the guests' alike): braking, the retro jets at the nose blow forward; turning, the attitude jets puff at
// the nose and the tail across the turn (pitch, yaw) and at the wingtips (roll); taking off and landing, the hover jets
// under the hull blow down. Nothing while she stands landed or has no power. The main drive's flame is the hull's own plume
// (render/hull_layer.cpp), as long and bright as the thrust.
#include "client/session.h"
#include "render/particles.h"
#include "sim/ship_fly.h"
#include "sim/ship.h"
#include "sim/level.h"
#include "sim/player.h"

namespace dq {
namespace {

class ShipThrustFx : public RenderLayer {
public:
  const char* name() const override { return "shipThrustFx"; }
  int order() const override { return 111; }
  void update(GameSession& s, double dt) override {
    if (!s.player || !s.level || dt <= 0) return;
    Level& lv = *s.level;
    const ShipPose pose = shipPoseDrawn(lv, nowSeconds());
    if (pose.mode != FlyMode::Air && pose.mode != FlyMode::Space) return;
    if (!shipPowered(lv)) return;
    const int realm = s.player->realm;
    ShipXform X;
    const bool aboard = realm == REALM_SHIP, outside = !aboard && shipOuterXform(lv, X, &pose) && X.realm == realm;
    if (!aboard && !outside) return;
    const ShipFootprint fp = shipFootprint(lv);
    const float midY = (fp.lo.y + fp.hi.y) * 0.5f;
    auto at = [&](vec3 L) { const glm::dvec3 r = fp.anchor + glm::dvec3(L); return vec3(aboard ? r : X.toOuter(r)); };
    auto way = [&](vec3 d) { return aboard ? d : vec3(X.R * glm::dvec3(d)); };
    auto puff = [&](float& acc, float rate, vec3 L, vec3 d, float speed, float size, float alpha) {
      acc += rate * (float)dt;
      const int n = (int)acc; if (n <= 0) return;
      acc -= (float)n;
      const vec3 w = way(d);
      particles().spawn("gas_puff", at(L), n, json{{"dx", w.x}, {"dy", w.y}, {"dz", w.z}, {"speed", speed}, {"size", size}, {"alpha", alpha}});
    };
    // braking: the retro jets at the nose blow forward
    if (pose.retro > 0.08f) {
      const float r = 26.f * pose.retro;
      puff(acc[0], r, vec3(fp.hi.x * 0.55f, midY, fp.lo.z + 0.4f), vec3(0, 0, -1), 12.f, 0.22f, 0.5f);
      puff(acc[1], r, vec3(fp.lo.x * 0.55f, midY, fp.lo.z + 0.4f), vec3(0, 0, -1), 12.f, 0.22f, 0.5f);
    }
    // turning: the attitude jets across the turn, nose and tail opposite (pitch about x, yaw about y), wingtips for the roll
    const float pk = std::fabs(pose.rcs.x), yk = std::fabs(pose.rcs.y), rk = std::fabs(pose.rcs.z);
    if (pk > 0.15f) {
      const float sg = pose.rcs.x > 0 ? 1.f : -1.f;   // (nose up: the nose's jet blows down, the tail's up)
      puff(acc[2], 16.f * pk, vec3(0, fp.lo.y + 0.6f, fp.lo.z + 1.2f), vec3(0, -sg, 0), 7.f, 0.14f, 0.45f);
      puff(acc[3], 16.f * pk, vec3(0, fp.hi.y - 0.6f, fp.hi.z - 1.2f), vec3(0, sg, 0), 7.f, 0.14f, 0.45f);
    }
    if (yk > 0.15f) {
      const float sg = pose.rcs.y > 0 ? 1.f : -1.f;   // (turning left: the nose's jet blows right, the tail's left)
      puff(acc[4], 16.f * yk, vec3(sg > 0 ? fp.hi.x - 0.4f : fp.lo.x + 0.4f, midY, fp.lo.z + 1.2f), vec3(sg, 0, 0), 7.f, 0.14f, 0.45f);
      puff(acc[5], 16.f * yk, vec3(sg > 0 ? fp.lo.x + 0.4f : fp.hi.x - 0.4f, midY, fp.hi.z - 1.2f), vec3(-sg, 0, 0), 7.f, 0.14f, 0.45f);
    }
    if (rk > 0.15f) {
      const float sg = pose.rcs.z > 0 ? 1.f : -1.f;   // (rolling right: the right tip's jet blows up, the left's down)
      puff(acc[6], 14.f * rk, vec3(fp.hi.x, midY, 0), vec3(0, sg, 0), 6.f, 0.14f, 0.45f);
      puff(acc[7], 14.f * rk, vec3(fp.lo.x, midY, 0), vec3(0, -sg, 0), 6.f, 0.14f, 0.45f);
    }
    // the hover jets: only lifting off and coming down to land
    if (pose.hover > 0.1f) {
      const float r = 34.f * pose.hover;
      int k = 8;
      for (float sx : {-1.f, 1.f}) for (float sz : {-1.f, 1.f})
        puff(acc[k++], r, vec3(sx * fp.legX, fp.lo.y + 0.8f, sz * fp.legZ), vec3(0, -1, 0), 9.f, 0.3f, 0.55f);
    }
  }
private:
  float acc[12] = {};
};

}  // namespace

void registerShipThrustFx() { registerRenderLayer([](GameSession&) { return std::make_shared<ShipThrustFx>(); }); }

} // namespace dq
