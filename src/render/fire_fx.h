// render/fire_fx.h — fire as particles instead of flat pictures of flame: tongues of flame that rise from the fuel,
// waver, stretch and thin as they cool from white-hot through orange to red (soul fire: pale to deep blue), drawn adding
// their light so the heart of a fire glows where they cross; embers that drift up glowing; a little smoke off the top.
// One emitter for everything on fire: campfires, the cooking grill, braziers, fire blocks, lit furnaces, torches, burning
// creatures and players, flaming arrows. Each fire's rate is cut with its distance from the eye and the particle setting,
// and every frame has one budget for all of them, so a burning forest costs no more than a few fires up close. The light
// is the blocks' own, as ever.
#pragma once
#include "common/common.h"

namespace dq {
class GameSession;

struct FireSpec {
  vec3 base{0};          // the middle of the fuel, where the flames rise from
  float radius = 0.2f;   // how wide the fire is
  float height = 0.5f;   // how tall its flames reach
  float rate = 30;       // tongues a second, up close
  u8 kind = 1;           // 1 fire, 2 soul fire, 3 a redstone torch's red
  float embers = 1, smoke = 0;   // how many of each, against the flames (0 none)
};
// a frame's fires begin: the eye they're seen from, the particle setting (0 off, 1 few, 2 all)
void fireFrame(vec3 eye, int level);
// one fire for dt seconds (call once a frame per fire, after fireFrame)
void fireEmit(const FireSpec& f, float dt);
// the near range fires are drawn as particles in (blocks); past it a fire's own picture stands in (torches)
constexpr float FIRE_NEAR = 24.f;
constexpr float FIRE_FAR = 128.f;   // (and none past this: their light alone)
float fireDistance(vec3 p);   // from this frame's eye

void registerBurningFx();   // creatures, players and arrows on fire (a render layer)

} // namespace dq
