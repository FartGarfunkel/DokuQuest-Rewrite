// sim/rope_swing.h — ropes that hang free and swing: a grappling hook's (sim/camping.cpp grappleLodge). The rope hangs
// from where the hook caught, as long as it is, down to the ground and lying there if it's longer; render/content_layers
// draws it as a chain of short pieces that sways, piles on the ground and follows the hand that holds it.
//
// Hold it: jump into it, or stand by it and use it with an empty hand. Sneak and use it to tug the hook free: it drops to
// you, rope and all. Hanging on it you swing under where it hangs:
// the movement keys push you along your look (pump the swing), hold jump to climb up it, sneak to slide down it (past
// its end you drop off), use to let go, flying on as you were swinging (Player::ropeHold, sim/player.cpp ropeStep).
#pragma once
#include "sim/entity.h"

namespace dq {
class Level; class Player;

// the hands over the feet, hanging on a rope (arms up)
constexpr float ROPE_HANDS = 1.95f;

class RopeLine : public Entity {
public:
  RopeLine() { type = "rope_line"; w = 0.05f; h = 0.05f; noGravity = true; persistent = true; }
  // pos: where it hangs from. data: "len" its length; "anchor" [x, y, z] the hook's block (it's gone with it)
  float len() const { return data.value("len", 4.f); }
  void tick(Level& lv, double dt) override;
};

// a rope of `len` hanging from `top`, held by the hook in block `anchor`
RopeLine* spawnRopeLine(Level& lv, int realm, vec3 top, float len, ivec3 anchor);
void removeRopeLinesAt(Level& lv, int realm, ivec3 anchor);
// the rope whose hanging line passes nearest a point (within `reach` across, between its top and its end); null if none
RopeLine* ropeNear(Level& lv, int realm, vec3 p, float reach);
// take hold of it at the hands' height (clamped to its length); let go (keeping the swing, a little hop)
void ropeGrab(Level& lv, Player& p, RopeLine& r);
void ropeLetGo(Player& p, float hop = 2.f);
// each tick, before the move: jumped into a rope, it's held; its line held to where it hangs (it may be gone)
void ropeTick(Level& lv, Player& p, float dt);
void registerRopeLines();   // called from initCore's registrations

} // namespace dq
