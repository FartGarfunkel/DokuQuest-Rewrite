// sim/space_move.cpp — moving where there's no gravity (space, stage 3; docs/research/SUIT_AIR_PACK_NOTES.md 5,
// OPEN_SPACE_NOTES.md 2.3): open space round the ship, out past its sealed rooms (sim/suit.h placeGravity). Nothing pulls
// you down and nothing slows you but what you wear:
//   * a pack in the cape slot flies you as a space suit's thrusters do (sim/flight_model.h; its numbers by kind in
//     data/space/flight.json): push the way you look and strafe, jump up and sneak down (the suit's own up, square to
//     your look), sprint to boost. It builds up speed rather than jumping to it. Dampening is on by default: let go and
//     its thrusters stop you within a second, and while you push they cancel your drift sideways, so you go where you
//     look. Switched off (drift: tap sneak twice, or the Dampers key) you keep your way until you push against it
//   * out here it never runs out (its tank is for the short boosts where there's gravity: sim/jetpack.h)
//   * a suit alone puffs its air: a slow drift (1 a second each second, at most 1.2), no fuel
//   * nothing: jump against something solid to push off it (4 a second the way you look)
//   * magnetic boots hold you to the hull, walking a little slower (Player::move); jump lets go
// The view stays level with the ship's or station's deck (the realm's up): you look round freely but never roll.
#include "sim/player.h"
#include "sim/physics.h"
#include "sim/flight_model.h"
#include "core/registry.h"
#include "world/world.h"

namespace dq {

bool Player::magFooting(const World& wd) const {
  const Registry& R = reg();
  const int y = ifloor(pos.y - 0.12f);
  for (float dx : {-w * 0.8f, w * 0.8f}) for (float dz : {-w * 0.8f, w * 0.8f})
    if (R.tSolid[wd.getBlockPhys(ifloor(pos.x + dx), y, ifloor(pos.z + dz))]) return true;
  return false;
}

MoveInfo Player::spaceStep(const World& wd, const PlayerInput& inp, float dt, const MoveOpts& o) {
  const Registry& R = reg();
  sneaking = false; crawling = false; swimming = false; sprinting = false; h = PLAYER_H; eye = EYE;
  hang.reset(); climb.reset();
  hasFallStart = false; fallDist = 0;
  adrift = true;
  // the suit's frame: ahead along your look, right level with the deck, up square to both (the camera's own up)
  const vec3 F = lookVector(yaw, pitch), Rt(std::cos(yaw), 0, -std::sin(yaw)), U = glm::cross(Rt, F);
  // sneak tapped is a gesture (twice: the dampening, sim/controller.cpp), so down waits for it to be held a moment
  sneakHeldT = inp.sneak ? sneakHeldT + dt : 0.f;
  const float down = inp.sneak && sneakHeldT > SNEAK_TAP ? 1.f : 0.f;
  vec3 want = F * (-inp.mz) + Rt * inp.mx + U * ((inp.jump ? 1.f : 0.f) - down);
  if (glm::length(want) > 1) want = glm::normalize(want);
  const bool pushing = glm::length(want) > 0.05f;
  const float speed = glm::length(vel);
  auto cap = [&](float top) { const float s = glm::length(vel); if (s > top) vel *= top / s; };
  packPush = packFix = vec3(0); packBoost = false; packBurning = false; leapT = 0;
  const bool packFlies = o.flight != nullptr;
  if (packFlies) {   // the pack: thrust, dampening, boost (sim/flight_model.h); no fuel spent out here
    FlightIn fi; fi.want = want; fi.boost = inp.sprint; fi.damp = !dampOff;
    const FlightOut fo = flightStep(*o.flight, fi, vel, dt);
    packPush = fo.push; packFix = fo.fix; packBoost = fo.boosting; sprinting = fo.boosting;
    packFiring = fo.thrust || fo.correct;
    // its flames (render/pack_flames.h): while you push, as hard as you push, fuller while it gathers speed and boosting
    const float gather = glm::length(fo.push) / std::max(1e-4f, o.flight->accel * dt);
    packFlame = fo.thrust ? std::min(1.5f, std::max(0.6f * std::min(1.f, glm::length(want)), gather) * (fo.boosting ? 1.4f : 1.f)) : 0.f;
  } else if (o.suitPuffs && pushing) {   // the suit's puffs of air: a slow drift
    if (speed < 1.2f) { vel += want * 1.f * dt; cap(std::max(1.2f, speed)); }
  }
  // pushing off: jump with something solid beside you (a fresh press)
  const bool fresh = inp.jump && !packWasJump;
  packWasJump = inp.jump;
  if (fresh && !packFlies) {
    bool touch = false;
    for (int dy = 0; dy <= 2 && !touch; dy++) for (int dz = -1; dz <= 1 && !touch; dz++) for (int dx = -1; dx <= 1 && !touch; dx++) {
      const int bx = ifloor(pos.x + dx * (w + 0.2f)), by = ifloor(pos.y + dy * 0.9f - 0.15f), bz = ifloor(pos.z + dz * (w + 0.2f));
      if (R.tSolid[wd.getBlockPhys(bx, by, bz)]) touch = true;
    }
    if (touch) vel = F * 4.f;
  }
  const MoveOut mo = moveEntity(wd, *this, dt, {0.f, 0.f, false});
  hitWall = mo.hitWall; hitCeiling = mo.hitCeiling;
  // a knock against something: a little of it back the other way
  if (mo.hitX) vel.x = -vel.x * 0.3f;
  if (mo.hitZ) vel.z = -vel.z * 0.3f;
  if (mo.hitCeiling || mo.landed) vel.y = -vel.y * 0.3f;
  onGround = false;
  bobAmt *= 0.9f;
  return {glm::length(vel), false};
}

} // namespace dq
