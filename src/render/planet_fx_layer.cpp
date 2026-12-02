// render/planet_fx_layer.cpp — the other worlds' vents breathing (blocks.json "planetVent", render/mesh_decor.cpp draws the
// vent): found every couple of seconds round you on another world, each puffs on its own slow beat from the world's
// clock (so everyone sees the same): an ash vent a dark smoke with sparks in it, a storm vent a violet haze that glows.
#include "client/session.h"
#include "render/particles.h"
#include "gen/space_bodies.h"
#include "core/registry.h"
#include "sim/level.h"
#include "sim/player.h"
#include "world/world.h"
#include <cmath>

namespace dq {

namespace {
inline float rnd() { static u32 s = 0x51ED27u; s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (s & 0xFFFFFF) / 16777216.f; }
inline float rs() { return rnd() * 2 - 1; }
}

class PlanetFxLayer : public RenderLayer {
public:
  const char* name() const override { return "planet_fx"; }
  void update(GameSession& s, double dtIn) override {
    if (!s.player || !s.level || s.paused() || dtIn <= 0) return;
    if (!bodyOfRealm(s.player->realm)) { vents.clear(); return; }
    const float dt = (float)std::min(dtIn, 0.1);
    ParticleSystem& P = particles();
    if (P.level <= 0) return;
    const float amount = P.level == 1 ? 0.4f : 1.f;
    const vec3 p = s.player->pos;
    World& w = s.world();
    if ((scanT -= dt) <= 0 || glm::distance(p, scanAt) > 12) {
      scanT = 2; scanAt = p; vents.clear();
      const Registry& R = reg();
      const int px = (int)std::floor(p.x), py = (int)std::floor(p.y), pz = (int)std::floor(p.z);
      for (int z = pz - 28; z <= pz + 28; z++) for (int x = px - 28; x <= px + 28; x++) for (int y = py - 12; y <= py + 10; y++) {
        const BlockId b = w.getBlock(x, y, z);
        if (!b || w.getBlock(x, y + 1, z) != AIR) continue;
        const std::string k = R.block(b).str("planetVent");
        if (!k.empty()) vents.push_back({ivec3(x, y, z), k == "storm" ? 1 : 0});
      }
    }
    const double now = s.level->info.time;
    const u16 smoke = (u16)P.tile("smoke"), spark = (u16)P.tile("flame");
    for (const Vent& v : vents) {
      const vec3 c(v.at.x + 0.5f, v.at.y + (v.kind ? 1.02f : 0.62f), v.at.z + 0.5f);
      if (glm::distance(c, p) > 48) continue;
      const u32 h = hash32(v.at.x, v.at.y, v.at.z, 0x7E47);
      const float ph = (float)std::fmod(now / (6.0 + (h % 5)) + (h >> 8) % 100 / 100.0, 1.0);
      const bool puff = ph < 0.25f;
      const float rate = (v.kind ? (puff ? 8.f : 0.6f) : (puff ? 22.f : 2.f)) * amount;   // (a storm vent's haze thin, an ash vent's smoke thick)
      for (int n = (int)std::floor(rate * dt + rnd()); n > 0; n--) {
        Particle q; q.tile = smoke; q.rise = true; q.p = c + vec3(rs() * 0.12f, 0, rs() * 0.12f);
        q.v = vec3(rs() * 0.3f, (puff ? 2.6f : 0.8f) + rnd(), rs() * 0.3f);
        q.life = q.max = v.kind ? 1.f + rnd() * 0.6f : 2.f + rnd() * 1.5f;
        q.size = q.size0 = v.kind ? 0.07f + rnd() * 0.06f : 0.2f + rnd() * 0.15f; q.grow = v.kind ? 1.2f : 2.4f; q.grav = -0.1f; q.wind = P.windDrift * 0.4f;
        if (v.kind) { q.tint[0] = 176; q.tint[1] = 150; q.tint[2] = 250; q.light = 0xF0 | 15; }   // (a storm vent's glowing haze)
        else { q.tint[0] = 70; q.tint[1] = 64; q.tint[2] = 62; q.light = 0xF0 | 8; }
        P.add(q);
      }
      if (!v.kind && puff && rnd() < dt * 8 * amount) {   // sparks in the ash
        Particle q; q.tile = spark; q.p = c; q.v = vec3(rs() * 0.8f, 2.5f + rnd() * 2, rs() * 0.8f);
        q.life = q.max = 0.8f + rnd() * 0.5f; q.size = q.size0 = 0.06f; q.grav = 3.f; q.light = 0xF0 | 15;
        P.add(q);
      }
    }
  }
private:
  struct Vent { ivec3 at; int kind; };
  std::vector<Vent> vents;
  float scanT = 0; vec3 scanAt{0};
};

void registerPlanetFxLayer() { registerRenderLayer([](GameSession&) { return std::make_shared<PlanetFxLayer>(); }); }

} // namespace dq
