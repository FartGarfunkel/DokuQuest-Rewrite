// sim/far_world.cpp — a rolled far world's weather, hazards and boss (gen/far_life.h), round whoever is on it:
//   storms: by the world's own clock (farStorm), a warning 25 seconds before one comes;
//   hazard events from its record (the reference's numbers, data/space/far_life.json "hazards"): each a tell first (the
//     ground marked: smoke, sparks or a glow where it will land, a sound) then its blow in a radius: meteors, lava bombs
//     from vents, firestorms and crystal hail in storms, toxic clouds and spore bursts (poison), radiation pockets
//     (wither), lightning in storms, dust devils rising, odd gravity patches that throw you up; never on the home system's
//     hand-made worlds (their weather is their own), never while you're aboard;
//   its boss (if its seed gave it one): asleep at its lair till someone comes into its circle, then up and fighting; it
//     never strays past its leash (it is turned home), goes back to sleep at full health when everyone has been away 30
//     seconds, and once killed stays dead (the save keeps which worlds' bosses are down: lv.info.data "farBosses").
#include "sim/level.h"
#include "sim/creature.h"
#include "sim/player.h"
#include "sim/combat.h"
#include "sim/effects.h"
#include "sim/weather.h"
#include "gen/space_bodies.h"
#include "gen/far_life.h"
#include "core/registry.h"
#include "world/world.h"
#include "world/dims.h"
#include "world/land.h"
#include "common/noise.h"
#include "common/seeds.h"

namespace dq {

void registerFarWorld();

namespace {

const PlanetRecord* rolledRecord(Level& lv, const BodyCard& b) {
  if (b.system.empty() || !b.land.is_object() || !b.land.contains("layers")) return nullptr;   // (the home system's, or a save's old far land)
  const PlanetRecord* R = planetRecord(b.key, lv.info.seed);
  return R && R->source == "rolled" ? R : nullptr;
}

int groundY(World& w, int x, int z) {
  const Registry& R = reg();
  const int base = dimBase(DIM_OVERWORLD);
  for (int y = base + 250; y > base + 3; y--) { const BlockId b = w.getBlock(x, y, z); if ((b && R.tSolid[b] && !R.tOrganic[b]) || landInside(w.getDens(x, y, z)) || (b && R.tLiquid[b])) return y; }
  return -1;
}

struct Pending { int realm; vec3 at; double fire; std::string kind; json H; double nextTell = 0; };

struct FarWorld : LevelSystem {
  const char* name() const override { return "farWorld"; }
  double acc = 0, clock = 0;
  std::map<std::string, double> next;      // "<player>:<hazard>" -> when its next event comes
  std::map<std::string, i64> warned;       // "<player>:<world>" -> the storm it was warned of
  std::vector<Pending> pending;
  std::map<std::string, double> bossAway;  // world -> seconds nobody has been near its awake boss
  std::map<std::string, u32> bossId;       // world -> its awake boss's entity

  void tick(Level& lv, double dt) override {
    if (lv.isRemote()) return;
    clock += dt;
    fire(lv);
    for (auto it = bossId.begin(); it != bossId.end();) {   // (a boss falling: its world's boss stays dead)
      auto* c = dynamic_cast<Creature*>(lv.entity(it->second));
      if (c && !c->alive()) {
        json& down = lv.info.data["farBosses"];
        if (!down.is_object()) down = json::object();
        down[it->first] = true;
        const BodyCard* b = bodyCard(it->first);
        for (auto& e : lv.entities()) if (e && e->isPlayer() && b && e->realm == b->realm) lv.fx->message(e->id, "The great one of " + b->name + " has fallen.", "rare");
        it = bossId.erase(it);
      } else ++it;
    }
    if ((acc += dt) < 0.5) return;
    const double step = acc; acc = 0;
    std::map<const BodyCard*, std::vector<Player*>> here;
    for (auto& e : lv.entities()) if (e && !e->removed && e->isPlayer() && e->realm >= REALM_FAR0 && !static_cast<Player*>(e.get())->dead)
      if (const BodyCard* b = bodyOfRealm(e->realm)) here[b].push_back(static_cast<Player*>(e.get()));
    for (auto& [b, ps] : here) {
      const PlanetRecord* R = rolledRecord(lv, *b);
      if (!R) continue;
      storms(lv, *b, *R, ps);
      hazards(lv, *b, *R, ps);
      boss(lv, *b, *R, ps, step);
    }
    // a boss whose world nobody is on any more: back to sleep (the world's creatures go with them: sim/space_life.cpp)
    for (auto it = bossId.begin(); it != bossId.end();) {
      bool live = false;
      for (auto& [b, ps] : here) if (b->key == it->first) live = true;
      if (!live) { if (Entity* e = lv.entity(it->second)) e->removed = true; it = bossId.erase(it); } else ++it;
    }
  }

  // ---- storms: the warning ----
  void storms(Level& lv, const BodyCard& b, const PlanetRecord& R, const std::vector<Player*>& ps) {
    int kind = 0; float warn = 0;
    farStorm(R, lv.info.day, lv.info.time, kind, &warn);
    if (!kind || warn <= 0) return;
    const i64 id = (i64)std::floor(((double)lv.info.day * 1200.0 + lv.info.time + warn) / 10.0);   // (the storm's start, to ten seconds)
    static const char* WHAT[] = {"", "A dust storm is coming. Find shelter.", "A blizzard is coming. Find shelter.", "A lightning storm is coming. Find shelter."};
    for (Player* p : ps) {
      const std::string k = std::to_string(p->id) + ":" + b.key;
      auto it = warned.find(k);
      if (it != warned.end() && std::llabs(it->second - id) <= 3) continue;
      warned[k] = id;
      lv.fx->message(p->id, WHAT[std::clamp(kind, 0, 3)], "warn");
      lv.fx->soundUi(p->id, "ship_warning");
    }
  }

  // ---- hazard events ----
  void hazards(Level& lv, const BodyCard& b, const PlanetRecord& R, const std::vector<Player*>& ps) {
    const json& HZ = farLifeTable().value("hazards", json::object());
    int sk = 0; const float storm = farStorm(R, lv.info.day, lv.info.time, sk);
    for (Player* p : ps) {
      if (p->creative()) continue;
      for (const std::string& h : R.hazards) {
        const json H = HZ.value(h, json::object());
        if (!H.contains("every")) continue;
        if (H.value("storm", false) && storm < 0.3f) continue;
        const std::string k = std::to_string(p->id) + ":" + h;
        Mulberry32 rnd(hash32((i32)lv.info.seed, (i32)p->id, (i32)(clock * 4), (i32)seeds::hashStr(h)));
        // (the danger tier: deeper in toward the core, every band's worlds harsher: their events come oftener, up to twice as often)
        const double tierK = 1.0 + 0.2 * std::clamp(b.tier - 1, 0, 5);
        const double e0 = H["every"][0].get<double>() / tierK, e1 = H["every"][1].get<double>() / tierK;
        auto it = next.find(k);
        if (it == next.end()) { next[k] = clock + e0 * 0.5 + rnd() * (e1 - e0); continue; }   // (not the moment you arrive)
        if (clock < it->second) continue;
        it->second = clock + e0 + rnd() * (e1 - e0);
        World& w = lv.world(b.realm);
        if (H.contains("spawn")) {   // (a dust devil rising out on the flats)
          const std::string t = H["spawn"].get<std::string>();
          const float a = (float)(rnd() * TAU), d = (float)(H["near"][0].get<double>() + rnd() * (H["near"][1].get<double>() - H["near"][0].get<double>()));
          const int x = ifloor(p->pos.x + std::cos(a) * d), z = ifloor(p->pos.z + std::sin(a) * d);
          const int y = groundY(w, x, z);
          if (y > 0 && isCreatureType(t)) spawnCreature(lv, b.realm, t, vec3(x + 0.5f, (float)y + 1, z + 0.5f));
          continue;
        }
        const int n = H.contains("count") ? H["count"][0].get<int>() + (int)(rnd() * (H["count"][1].get<int>() - H["count"][0].get<int>() + 1)) : 1;
        const double n0 = H.value("near", json::array({4, 30}))[0].get<double>(), n1 = H.value("near", json::array({4, 30}))[1].get<double>();
        for (int i = 0; i < n; i++) {
          const float a = (float)(rnd() * TAU), d = (float)(n0 + rnd() * (n1 - n0));
          const int x = ifloor(p->pos.x + std::cos(a) * d), z = ifloor(p->pos.z + std::sin(a) * d);
          if (!w.isLoaded(x, dimBase(DIM_OVERWORLD) + 64, z)) continue;
          const int y = groundY(w, x, z);
          if (y < 0) continue;
          const vec3 at(x + 0.5f, (float)y + 1, z + 0.5f);
          const double tell = H.value("tell", 0.0) + i * 0.6;
          pending.push_back({b.realm, at, clock + tell, h, H});
          if (tell > 0.2) {   // (the tell: a sound and the ground marked where it will come down)
            if (i == 0) lv.fx->sound(h == "meteors" ? "ghast_fireball" : h == "crystal_storms" ? "amethyst_chime" : h.find("vent") != std::string::npos || h == "toxic_clouds" ? "fizz" : "portal", at, 40, 0.8f, 0.7f);
            if (i == 0) lv.fx->message(p->id, h == "meteors" ? "Meteors! Get clear of the marked ground." : h == "lava_vents" ? "The ground rumbles: a vent is about to burst." :
                                              h == "toxic_clouds" ? "A toxic cloud is welling up." : h == "spore_vents" ? "Spore vents are swelling." :
                                              h == "crystal_storms" ? "Crystal hail!" : h == "radiation_pockets" ? "Your suit ticks: a radiation pocket." :
                                              h == "firestorms" ? "Burning debris is falling!" : h == "anomalies" ? "The air shimmers: gravity is wrong here." : "Look out!", "warn");
          }
        }
      }
    }
  }
  void fire(Level& lv) {
    for (size_t i = 0; i < pending.size();) {
      Pending& P = pending[i];
      const std::string& h = P.kind;
      if (clock < P.fire) {   // (the tell, every half second till it comes)
        if (clock >= P.nextTell) {
          P.nextTell = clock + 0.5;
          lv.fx->particles(h == "meteors" || h == "firestorms" || h == "lava_vents" ? "ember" : h == "crystal_storms" || h == "anomalies" ? "spark" : h == "radiation_pockets" ? "wisp" : "gas_puff", P.at, 6);
        }
        ++i; continue;
      }
      const json& H = P.H;
      const BodyCard* pb = bodyOfRealm(P.realm);   // (and they hit harder: a sixth more a danger tier)
      const float rad = H.value("radius", 2.f), dmg = H.value("damage", 0.f) * (1.f + 0.16f * (float)std::clamp((pb ? pb->tier : 1) - 1, 0, 5));
      vec3 at = P.at;
      if (H.value("lightning", false)) {   // (the home weather's bolts, wherever they are: render/env_layers.cpp draws them)
        if (WeatherSystem* W = weatherOf(lv)) { W->flashT = 0.35f; W->bolts.push_back({at, (u32)(clock * 1000), 0.45f}); }
      }
      const char* burst = h == "meteors" ? "explosion" : h == "lava_vents" || h == "firestorms" ? "flame" : h == "crystal_storms" ? "spark" : h == "radiation_pockets" ? "wisp" : h == "anomalies" ? "spark" : "gas_puff";
      lv.fx->particles(burst, at, h == "meteors" ? 24 : 14);
      if (h == "meteors" || H.value("lightning", false)) lv.fx->sound(h == "meteors" ? "explode" : "thunder", at, 60, 1, h == "meteors" ? 0.8f : 1.f);
      for (auto& e : lv.entities()) {
        if (!e || e->removed || e->realm != P.realm) continue;
        const float d = glm::distance(vec3(e->pos.x, 0, e->pos.z), vec3(at.x, 0, at.z));
        if (d > rad || std::abs(e->pos.y - at.y) > rad + 2) continue;
        if (e->isPlayer()) {
          Player& p = *static_cast<Player*>(e.get());
          if (p.dead || p.creative()) continue;
          if (h == "meteors" || H.value("lightning", false)) lv.fx->shake(p.id, 0.6f);
          if (dmg > 0) { DamageSource src; src.type = h == "meteors" ? "explosion" : "magic"; src.knock = h == "meteors" ? 6.f : 0.f; damagePlayer(lv, p, dmg * (1 - 0.5f * d / std::max(0.1f, rad)), src); }
          if (H.contains("fire")) p.data["burn"] = H["fire"];
          if (H.contains("poison")) giveEffect(lv, p, "poison", H["poison"].get<float>());
          if (H.contains("wither")) giveEffect(lv, p, "wither", H["wither"].get<float>());
          if (H.contains("levitate")) p.vel.y = std::max(p.vel.y, 9.f);
        } else if (e->type != "item" && dmg > 0) { DamageSource src; src.type = "magic"; damageEntity(lv, *e, dmg, src); }
      }
      pending.erase(pending.begin() + (long)i);
    }
  }

  // ---- the boss ----
  void boss(Level& lv, const BodyCard& b, const PlanetRecord& R, const std::vector<Player*>& ps, double step) {
    const json far = R.card.value("farLife", json::object());
    if (!far.contains("boss")) return;
    const json& B = far["boss"];
    const std::string key = B.value("key", std::string());
    json& down = lv.info.data["farBosses"];
    if (!down.is_object()) down = json::object();
    if (down.value(b.key, false)) return;   // (killed: it stays dead)
    const json L = B.value("lair", json::object());
    const vec2 lair((float)L.value("x", 0) + 0.5f, (float)L.value("z", 0) + 0.5f);
    const float r = L.value("r", 14.f), leash = L.value("leash", 30.f);
    auto near = [&](float within) { for (Player* p : ps) if (glm::distance(vec2(p->pos.x, p->pos.z), lair) < within) return true; return false; };
    auto it = bossId.find(b.key);
    Creature* boss = nullptr;
    if (it != bossId.end()) {
      Entity* e = lv.entity(it->second);
      if (!e || e->removed) { bossId.erase(it); return; }   // (taken away: it sleeps again)
      boss = dynamic_cast<Creature*>(e);
    }
    if (!boss) {
      if (!near(r)) return;
      World& w = lv.world(b.realm);
      const int y = groundY(w, ifloor(lair.x), ifloor(lair.y));
      if (y < 0 || !isCreatureType(key)) return;
      Creature* c = spawnCreature(lv, b.realm, key, vec3(lair.x, (float)y + 1, lair.y));
      if (!c) return;
      c->kept = true;
      bossId[b.key] = c->id;
      bossAway[b.key] = 0;
      const CreatureType* T = creatureType(key);
      for (Player* p : ps) lv.fx->message(p->id, (T ? T->label : std::string("Something")) + " wakes!", "rare");
      lv.fx->sound("roar", c->pos, 64, 1, 0.6f);
      return;
    }
    // its leash: turned home past it, healing as it goes
    const vec2 bp(boss->pos.x, boss->pos.z);
    if (glm::distance(bp, lair) > leash) {
      World& w = lv.world(b.realm);
      const int y = groundY(w, ifloor(lair.x), ifloor(lair.y));
      if (y > 0) { boss->pos = vec3(lair.x, (float)y + 1, lair.y); boss->prevPos = boss->pos; boss->vel = vec3(0); }
      boss->hp = std::min(boss->maxHp, boss->hp + boss->maxHp * 0.1f);
    }
    // nobody near for 30 s: back to sleep at full health
    if (near(r + 16)) bossAway[b.key] = 0;
    else if ((bossAway[b.key] += step) > 30) { boss->removed = true; bossId.erase(b.key); }
  }
};

}  // namespace

void registerFarWorld() {
  registerLevelSystem([](Level&) -> std::shared_ptr<LevelSystem> { return std::make_shared<FarWorld>(); });
}

}  // namespace dq
