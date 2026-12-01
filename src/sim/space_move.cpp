// sim/space_move.cpp — moving where there's no gravity (space, stage 3; docs/research/SUIT_AIR_PACK_NOTES.md 5): open space
// round the ship, out past its sealed rooms (sim/suit.h placeGravity). Nothing pulls you down and nothing slows you: you
// drift on as you were going till you push or hit something.
//   * a thruster pack flies you every way: the way you look and strafe, jump up, sneak down; 4 blocks a second each
//     second, at most 8 (12 sprinting); let go and it brakes you to a stop (6 a second each second)
//   * a jetpack pushes weakly the way you look (1.5), no brakes
//   * a suit alone puffs its air: a slow drift (1 a second each second, at most 1.2), no fuel
//   * nothing: jump against something solid to push off it (4 a second the way you look)
//   * magnetic boots hold you to the hull, walking a little slower (Player::move); jump lets go
// Every push but the suit's burns the pack's fuel (Player::packFuel; the controller fills it from a canister).
#include "sim/player.h"
#include "sim/physics.h"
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
  sneaking = false; crawling = false; swimming = false; h = PLAYER_H; eye = EYE;
  hang.reset(); climb.reset();
  hasFallStart = false; fallDist = 0;
  // the way you push: forward along your look, sideways, jump up, sneak down
  const vec3 F = lookVector(yaw, pitch), Rt(std::cos(yaw), 0, -std::sin(yaw));
  vec3 want = F * (-inp.mz) + Rt * inp.mx + vec3(0, (inp.jump ? 1.f : 0.f) - (inp.sneak ? 1.f : 0.f), 0);
  if (glm::length(want) > 1) want = glm::normalize(want);
  const bool pushing = glm::length(want) > 0.05f;
  const float speed = glm::length(vel);
  auto cap = [&](float top) { const float s = glm::length(vel); if (s > top) vel *= top / s; };
  if (o.pack == 2 && packFuel > 0) {   // the thruster pack
    const float top = (inp.sprint ? 1.5f : 1.f) * o.packTop;
    if (pushing) { vel += want * o.packAccel * dt; if (glm::length(vel) > top) cap(std::max(top, speed - o.packBrake * dt)); packFuel -= dt; packFiring = true; }
    else if (speed > 0.02f) { const float s = std::max(0.f, speed - o.packBrake * dt); vel *= speed > 0 ? s / speed : 0.f; packFuel -= dt * 0.5f; packFiring = true; }
    else vel = vec3(0);
  } else if (o.pack == 1 && packFuel > 0 && pushing && inp.jump) {   // a jetpack: a weak shove where you look
    vel += F * o.packAccel * dt; cap(4.f); packFuel -= dt; packFiring = true;
  } else if (o.suitPuffs && pushing) {   // the suit's puffs of air: a slow drift
    if (speed < 1.2f) { vel += want * 1.f * dt; cap(std::max(1.2f, speed)); }
  }
  packFuel = std::max(0.f, packFuel);
  // pushing off: jump with something solid beside you (a fresh press)
  const bool fresh = inp.jump && !packWasJump;
  packWasJump = inp.jump;
  if (fresh && !(o.pack == 2 && packFuel > 0)) {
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
