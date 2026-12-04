// render/fire_fx.cpp — see fire_fx.h
#include "render/fire_fx.h"
#include "render/particles.h"
#include "client/session.h"
#include "client/app.h"
#include "sim/creature.h"
#include "sim/player.h"
#include <cmath>

namespace dq {

namespace {
struct Frame { vec3 eye{0}; int level = 2; int budget = 0; };
Frame g_fire;
u32 g_seed = 0x2545F491u;
float R01() { g_seed ^= g_seed << 13; g_seed ^= g_seed >> 17; g_seed ^= g_seed << 5; return (g_seed >> 8) * (1.0f / 16777216.0f); }
float R2() { return R01() * 2.f - 1.f; }
}  // namespace

float fireDistance(vec3 p) { return glm::distance(p, g_fire.eye); }

void fireFrame(vec3 eye, int level) {
  g_fire.eye = eye; g_fire.level = level;
  g_fire.budget = level >= 2 ? 220 : level == 1 ? 90 : 0;   // (tongues a frame, every fire together)
}

void fireEmit(const FireSpec& f, float dt) {
  if (g_fire.level <= 0 || dt <= 0) return;
  ParticleSystem& P = particles();
  // fewer far away (a few still out to 128 blocks: a burning wood seen across the valley), fewer on the "few" setting
  const float d = fireDistance(f.base);
  if (d > FIRE_FAR) return;
  const float lod = d < 12.f ? 1.f : d < 48.f ? 1.f - (d - 12.f) / 36.f * 0.8f : 0.2f - 0.1f * std::min(1.f, (d - 48.f) / (FIRE_FAR - 48.f));
  const float want = f.rate * dt * lod * (g_fire.level == 1 ? 0.5f : 1.f);
  int n = (int)want; if (R01() < want - n) n++;
  n = std::min(n, g_fire.budget);
  g_fire.budget -= n;
  static const u16 white = (u16)P.tile("white"), spark = (u16)P.tile("ember_spark");
  // far off, fewer but fuller tongues: the fire keeps its size (and past 48 blocks fuller still: a few pixels each, a
  // fire across the valley still reads as one)
  const float fill = 1.f / std::sqrt(std::max(0.2f, lod)) * (d > 48.f ? 1.f + std::min(1.f, (d - 48.f) / 40.f) : 1.f);
  for (int i = 0; i < n; i++) {
    Particle q;
    // from the fuel, most near the middle (the heart burns hottest and highest)
    const float a = R01() * 6.2831853f, r = f.radius * std::sqrt(R01()) * 0.85f, central = 1.f - r / std::max(1e-3f, f.radius);
    q.p = f.base + vec3(std::cos(a) * r, R01() * f.height * 0.12f, std::sin(a) * r);
    q.life = q.max = (0.3f + R01() * 0.3f) * (0.75f + 0.5f * central) * std::sqrt(std::max(0.05f, f.height) / 0.6f);
    q.v = vec3(R2() * 0.12f, f.height / q.max * (0.75f + R01() * 0.4f) * (0.7f + 0.5f * central), R2() * 0.12f);
    q.size = q.size0 = std::max(0.012f, f.radius * (0.45f + R01() * 0.35f) * (0.7f + 0.4f * central)) * std::min(d > 48.f ? 3.2f : 1.6f, fill);
    q.tile = white; q.light = 0xFF; q.glow = true; q.soft = true; q.fire = f.kind == 2 || f.kind == 3 ? f.kind : 1;   // (blended: flame by day)
    q.alpha = 0.8f + 0.15f * central; q.grav = -f.height * 0.6f;   // (buoyant: it hurries upward as it goes)
    q.ph = R01() * 6.f;
    P.add(q);
  }
  // the heart's glow, adding its light over the flames (at night the fire shines; by day it's hardly there)
  if (n > 0 && R01() < dt * 14.f) {
    Particle q; q.p = f.base + vec3(0, f.height * 0.3f, 0); q.life = q.max = 0.22f + R01() * 0.1f;
    q.size = q.size0 = f.radius * 1.5f + 0.04f; q.vert = q.size * 1.4f;
    q.tile = white; q.light = 0xFF; q.glow = true; q.soft = true; q.add = true; q.alpha = 0.28f;
    if (f.kind == 2) { q.tint[0] = 90; q.tint[1] = 200; q.tint[2] = 255; } else if (f.kind == 3) { q.tint[0] = 255; q.tint[1] = 40; q.tint[2] = 30; } else { q.tint[0] = 255; q.tint[1] = 150; q.tint[2] = 50; }
    P.add(q);
  }
  // embers: now and then a spark drifts up glowing, wandering, and goes out
  if (f.embers > 0 && R01() < f.rate * dt * lod * 0.05f * f.embers) {
    Particle q; q.p = f.base + vec3(R2() * f.radius * 0.6f, f.height * (0.3f + R01() * 0.5f), R2() * f.radius * 0.6f);
    q.v = vec3(R2() * 0.25f, 0.6f + R01() * 0.9f, R2() * 0.25f); q.grav = -0.15f;
    q.life = q.max = 0.9f + R01() * 1.2f; q.size = q.size0 = 0.012f + R01() * 0.012f; q.shrink = true;
    q.tile = spark; q.light = 0xFF; q.glow = true; q.flutter = 0.35f; q.ph = R01() * 6.f;
    if (f.kind == 2) { q.tint[0] = 140; q.tint[1] = 220; q.tint[2] = 255; } else if (f.kind == 3) { q.tint[0] = 255; q.tint[1] = 60; q.tint[2] = 40; }
    P.add(q);
  }
  // smoke off the tops of the flames
  if (f.smoke > 0 && R01() < f.rate * dt * lod * 0.06f * f.smoke)
    P.spawn("smoke_puff", f.base + vec3(R2() * f.radius * 0.4f, f.height * 0.95f, R2() * f.radius * 0.4f), 1,
            {{"vel", {R2() * 0.05f, 0.45f + R01() * 0.25f, R2() * 0.05f}}, {"life", 1.2f + R01() * 0.8f}, {"size", 0.06f + f.radius * 0.3f}, {"grow", 1.2}, {"grav", -0.03}, {"rise", true}});
}

namespace {
// creatures, players and flaming arrows on fire: flames all over the body, licking up past its top
class BurningFx : public RenderLayer {
public:
  const char* name() const override { return "burning-fx"; }
  int order() const override { return 40; }
  void update(GameSession& s, double dt) override {
    if (!s.level || !s.player) return;
    const vec3 eye = vec3(s.frame.cam.pos);
    for (auto& ep : s.level->entities()) {
      Entity* e = ep.get();
      if (!e || e->removed || e->realm != s.player->realm) continue;
      if (glm::distance(e->pos, eye) > 48.f) continue;
      float burn = 0;
      if (auto* c = dynamic_cast<Creature*>(e)) burn = c->burn;
      else if (e->isPlayer()) burn = static_cast<Player*>(e)->burn;
      else if (e->type == "arrow" && e->data.value("fire", false)) {   // a flaming arrow: a small fire on its head, streaming back
        fireEmit({e->pos, 0.05f, 0.18f, 40, 1, 0.6f, 0.f}, (float)dt);
        continue;
      }
      if (burn <= 0) continue;
      if (e == s.player && s.viewMode == 0) {   // your own: round your feet and at the edges of the view, not in your eyes
        fireEmit({e->pos + vec3(0, 0.05f, 0), 0.35f, 0.7f, 22, 1, 0.4f, 0.f}, (float)dt);
        continue;
      }
      const float w = std::max(0.2f, e->w), h = std::max(0.3f, e->h);
      // (a fire up the body: a few spread over it, each a fire of its own, so a tall one burns all the way up)
      const int bands = std::clamp((int)std::round(h / 0.7f), 1, 3);
      for (int b = 0; b < bands; b++)
        fireEmit({e->pos + vec3(0, h * b / bands, 0), w * 0.85f, h / bands + 0.35f, 26.f * w * 2.f / bands + 10.f, 1, 0.8f, b == bands - 1 ? 0.6f : 0.f}, (float)dt);
    }
  }
};
}  // namespace

void registerBurningFx() { registerRenderLayer([](GameSession&) { return std::make_shared<BurningFx>(); }); }

}  // namespace dq
