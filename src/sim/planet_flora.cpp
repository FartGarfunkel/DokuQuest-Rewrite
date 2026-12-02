// sim/planet_flora.cpp — the other worlds' hostile plants (docs/research/CREATURES_AND_BOSSES_NOTES.md 5.3), rooted
// creatures made by the life kit (tools/port/planet_life.py, data/mobs.json "plantKind"): each gives a tell before it acts,
// so there's always a clean answer (strike first from out of reach, keep your distance, sneak past).
//   snap    a snapjaw: the jaws part with a click (0.4 s), then it bites whoever is still within reach, and they're slowed
//   burst   a burst bulb: within 2.5 it swells and hisses (1 s), then bursts into a poison cloud (a lingering poison's) and
//           lies spent for a minute (a sneaking walker doesn't wake it)
//   thistle an ember thistle: brushing past it (within 1.2) sets you alight, and it crackles; no tell, it's a plant you see
// None of them moves; none chases.
#include "sim/creature.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/combat.h"
#include "sim/effects.h"
#include "sim/brewing.h"
#include "sim/magic_fx.h"
#include "core/registry.h"
#include <cmath>

namespace dq {

void registerPlanetFlora();

namespace {
float dget(const Creature& m, const char* k, float d) { auto it = m.data.find(k); return it != m.data.end() && it->is_number() ? it->get<float>() : d; }
void dset(Creature& m, const char* k, float v) { m.data[k] = v; }
std::string kindOf(const Creature& m) {
  const json& M = reg().mobs;
  return M.is_object() && M.contains(m.type) ? M[m.type].value("plantKind", std::string()) : std::string();
}
bool sneaking(Entity* p) { auto* pl = dynamic_cast<Player*>(p); return pl && pl->sneaking; }

OptMove plantBrain(Level& lv, Creature& m, Entity* p, float dist, float dyp, float toPlayer, float dt) {
  m.vel.x = m.vel.z = 0;
  const std::string k = kindOf(m);
  Player* pl = dynamic_cast<Player*>(p);
  const bool target = pl && !pl->dead && !pl->creative() && std::fabs(dyp) < 2.5f;
  float tell = dget(m, "tellT", -1), rest = dget(m, "restT", 0) - dt;
  const vec3 head = m.pos + vec3(0, m.T->h * 0.8f, 0);
  if (k == "snap") {
    if (rest <= 0 && tell < 0 && target && dist < 2.6f) { tell = 0.4f; m.swingT = 0.4f; lv.fx->sound("click", head, 10, 1.4f, 0.6f); }
    if (tell >= 0 && (tell -= dt) < 0) {
      tell = -1; rest = 1.6f;
      lv.fx->sound("bite", head, 12, 0.9f, 1);
      if (target && dist < 2.8f) {
        DamageSource s; s.type = "mob"; s.attacker = m.id; s.knock = 0;
        damagePlayer(lv, *pl, std::max(1.f, m.T->damage), s);
        giveEffect(lv, *pl, "slow", 1.5f, 1, &m);
      }
    }
  } else if (k == "burst") {
    if (rest > 0) { dset(m, "spent", 1); }
    else {
      dset(m, "spent", 0);
      if (tell < 0 && target && dist < 2.5f && !sneaking(p)) { tell = 1.f; lv.fx->sound("fizz", head, 14, 0.7f, 1); }
      if (tell >= 0) {
        sfx::burst(lv, head, "smoke", 2, 0.3f);
        if ((tell -= dt) < 0) {
          tell = -1; rest = 60;
          lv.fx->sound("fizz", head, 20, 1.f, 0.6f);
          sfx::burst(lv, head, "smoke", 30, 1.5f);
          spawnPotionCloud(lv, m.realm, m.pos + vec3(0, 0.2f, 0), "lingering_potion_poison", m.id);
        }
      }
    }
  } else if (k == "thistle") {
    if (rest <= 0 && target && dist < 1.3f) {
      rest = 1.0f;
      lv.fx->sound("fire_ignite", head, 10, 1, 1);
      pl->data["burn"] = 3;
      DamageSource s; s.type = "burn"; s.element = "fire"; s.attacker = m.id; s.knock = 0;
      damagePlayer(lv, *pl, std::max(1.f, m.T->damage), s);
    }
    if (std::fmod(m.age, 2.f) < dt) sfx::burst(lv, head, "flame", 1, 0.2f);
  } else return std::nullopt;
  dset(m, "tellT", tell); dset(m, "restT", std::max(0.f, rest));
  return Move{0, m.yaw};
}
} // namespace

void registerPlanetFlora() {
  const json& M = reg().mobs;
  if (!M.is_object()) return;
  for (auto& [k, v] : M.items()) {
    if (!v.is_object() || v.value("plantKind", std::string()).empty()) continue;
    CreatureHooks h; h.brain = plantBrain;
    h.beforeHurt = [](Level&, Creature&, float&, const DamageSrc&) { return true; };
    setCreatureHooks(k, h);
  }
}

} // namespace dq
