// sim/rope_swing.cpp — ropes that hang free and swing (sim/rope_swing.h).
#include "sim/rope_swing.h"
#include "sim/level.h"
#include "sim/player.h"
#include "world/world.h"
#include "world/dims.h"
#include "core/registry.h"

namespace dq {

void RopeLine::tick(Level& lv, double) {
  vel = vec3(0);
  // gone with its hook: the hook's block broken or taken back (not while its chunk is away: it'd come back without it)
  if (age < 0.5f || !data.contains("anchor") || !data["anchor"].is_array() || data["anchor"].size() != 3) return;
  const ivec3 a(data["anchor"][0].get<int>(), data["anchor"][1].get<int>(), data["anchor"][2].get<int>());
  World& w = lv.world(realm);
  if (!w.chunk(dimOfY(a.y), a.x >> 4, a.z >> 4)) return;
  static const BlockId hook = reg().blockId("grapple_anchor");
  if (w.getBlock(a.x, a.y, a.z) != hook) removed = true;
}

RopeLine* spawnRopeLine(Level& lv, int realm, vec3 top, float len, ivec3 anchor) {
  auto r = std::make_unique<RopeLine>();
  r->realm = realm; r->pos = r->prevPos = top;
  r->data["len"] = len; r->data["anchor"] = json::array({anchor.x, anchor.y, anchor.z});
  return static_cast<RopeLine*>(lv.spawn(std::move(r)));
}
void removeRopeLinesAt(Level& lv, int realm, ivec3 anchor) {
  for (auto& e : lv.entities()) if (auto* r = dynamic_cast<RopeLine*>(e.get())) {
    if (r->removed || r->realm != realm || !r->data.contains("anchor")) continue;
    const json& a = r->data["anchor"];
    if (a.is_array() && a.size() == 3 && a[0] == anchor.x && a[1] == anchor.y && a[2] == anchor.z) r->removed = true;
  }
}

RopeLine* ropeNear(Level& lv, int realm, vec3 p, float reach) {
  RopeLine* best = nullptr; float bd = reach;
  for (auto& e : lv.entities()) if (auto* r = dynamic_cast<RopeLine*>(e.get())) {
    if (r->removed || r->realm != realm) continue;
    const float below = r->pos.y - p.y;
    if (below < 0.4f || below > r->len()) continue;   // (from under its top to its end)
    const float d = std::hypot(p.x - r->pos.x, p.z - r->pos.z);
    if (d < bd) { bd = d; best = r; }
  }
  return best;
}

void ropeGrab(Level& lv, Player& p, RopeLine& r) {
  (void)lv;
  RopeHold H; H.rope = r.id; H.top = r.pos; H.maxLen = r.len();
  H.len = std::clamp(glm::distance(r.pos, p.pos + vec3(0, ROPE_HANDS, 0)), 0.9f, H.maxLen);
  p.ropeHold = H;
  p.hang.reset(); p.climb.reset(); p.crawling = false; p.swimming = false; p.flying = false;
  p.hasFallStart = false; p.fallDist = 0;
  p.data["rope"] = r.id;   // (the others see you on it, and the rope in your hands: render/char_layer.cpp, content_layers.cpp)
}
void ropeLetGo(Player& p, float hop) {
  if (!p.ropeHold) return;
  p.ropeLast = p.ropeHold->rope; p.ropeAgain = 0.6f;
  p.ropeHold.reset();
  p.vel.y = std::max(p.vel.y, 0.f) + hop;
  p.data.erase("rope");
}

void ropeTick(Level& lv, Player& p, float dt) {
  if (p.ropeAgain > 0) p.ropeAgain -= dt;
  if (p.ropeHold) {
    // held to the rope as it is: gone (its hook taken back), you drop
    auto* r = dynamic_cast<RopeLine*>(lv.entity(p.ropeHold->rope));
    if (!r || r->removed || r->realm != p.realm || p.dead || p.riding || p.sleeping) { ropeLetGo(p, 0); return; }
    p.ropeHold->top = r->pos; p.ropeHold->maxLen = r->len();
    return;
  }
  // jumped (or fell) into a rope: caught hold of it
  if (p.onGround || p.flying || p.dead || p.riding || p.inWater || !p.carrying.is_null()) return;
  RopeLine* r = ropeNear(lv, p.realm, p.pos + vec3(0, ROPE_HANDS - 0.25f, 0), 0.5f);
  if (!r || (r->id == p.ropeLast && p.ropeAgain > 0)) return;
  ropeGrab(lv, p, *r);
}

void registerRopeLines() {
  registerEntityFactory("rope_line", [](const std::string&) { return std::make_unique<RopeLine>(); });
}

} // namespace dq
