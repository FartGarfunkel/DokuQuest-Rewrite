// sim/space_life.cpp — the other worlds' creatures (data/space/bodies.json "life"; their kinds: tools/port/space_creatures.py):
// round each player on another world, now and then a few of that world's creatures turn up out of sight (20 to 44 blocks
// off): on the open surface, down in its caves or (fliers) in the air over it, some only by day or only by night, at most ten round a player. Ones
// that end up far from everyone (past 96 blocks) are taken away again. The home world's creatures never come here.
#include "sim/ship.h"
#include "sim/level.h"
#include "sim/creature.h"
#include "sim/player.h"
#include "gen/space_bodies.h"
#include "gen/planet_record.h"
#include "core/registry.h"
#include "world/world.h"
#include "world/dims.h"
#include "world/land.h"
#include "common/noise.h"
#include "sim/weather.h"

namespace dq {

void registerSpaceLife();

namespace {

struct SpaceLife : LevelSystem {
  const char* name() const override { return "spaceLife"; }
  double acc = 0;
  u32 beat = 0;
  void update(Level& lv, double dt) {
    if (lv.isRemote() || (acc += dt) < 1.0) return;
    acc = 0; beat++;
    std::vector<const BodyCard*> bodies;   // the home system's worlds, and any far world someone's on
    for (const BodyCard& b : bodyCards()) bodies.push_back(&b);
    for (auto& e : lv.entities()) if (e && !e->removed && e->isPlayer() && e->realm >= REALM_FAR0)
      if (const BodyCard* b = bodyOfRealm(e->realm); b && std::find(bodies.begin(), bodies.end(), b) == bodies.end()) bodies.push_back(b);
    for (const BodyCard* bp : bodies) {
      const BodyCard& body = *bp;
      if (!body.land.is_object()) continue;
      const json& life = body.life;
      std::vector<Player*> here;
      for (auto& e : lv.entities()) if (e && !e->removed && e->isPlayer() && e->realm == body.realm && !static_cast<Player*>(e.get())->dead) here.push_back(static_cast<Player*>(e.get()));
      for (Player* p : here) {   // (the worlds you've set foot on: the "Beyond the Sky" chapter, sim/rpg.cpp)
        json& W = p->stats["worlds"]; if (!W.is_object()) W = json::object();
        if (!W.value(body.key, false)) { W[body.key] = true; lv.fx->message(p->id, "A new world: " + body.name, "good"); }
      }
      // the far ones away
      for (auto& e : lv.entities()) {
        if (!e || e->removed || e->realm != body.realm || e->isPlayer()) continue;
        auto* c = dynamic_cast<Creature*>(e.get()); if (!c || c->tamed) continue;
        bool near = false; for (Player* p : here) near |= glm::distance(p->pos, c->pos) < 96;
        if (!near) c->removed = true;
      }
      // the Silent Observatory's warden: it wakes the first time someone comes into its dome, and only once
      if (body.places.is_array()) for (const json& pl : body.places) {
        if (pl.value("kind", std::string()) != "observatory") continue;
        const std::string flag = "warden_" + body.key;
        if (lv.info.data.value(flag, false)) continue;
        const vec2 at((float)pl.value("x", 0) + 0.5f, (float)pl.value("z", 0) + 0.5f);
        for (Player* p : here) if (glm::distance(vec2(p->pos.x, p->pos.z), at) < 7.5f) {
          lv.info.data[flag] = true;
          if (Creature* w = spawnCreature(lv, body.realm, "lunar_warden", vec3(at.x + 2.5f, p->pos.y, at.y))) { (void)w; }
          lv.fx->message(p->id, "Something stirs among the instruments. The observatory's warden wakes.", "rare");
          lv.fx->sound("portal", p->pos, 30, 0.6f, 0.4f);
          break;
        }
      }
      if (here.empty() || !life.is_array() || life.empty()) continue;
      World& w = lv.world(body.realm);
      const float t = (float)std::fmod(((double)lv.info.day * DAY_LEN + lv.info.time) / ((double)DAY_LEN * std::max(0.05f, body.dayDays)), 1.0);
      const bool day = std::sin(t * TAU) > -0.05f;
      int cap = 10;   // (a rolled world: as many as its life level makes it: 7 at low, 9 mid, 12 full)
      if (!body.system.empty() && body.land.contains("layers")) if (const PlanetRecord* R = planetRecord(body.key, lv.info.seed)) cap = (int)std::lround(4 + 8 * R->lifeDensity / 1.2f);
      for (Player* p : here) {
        int nearby = 0;
        for (auto& e : lv.entities()) if (e && !e->removed && e->realm == body.realm && !e->isPlayer() && dynamic_cast<Creature*>(e.get()) && glm::distance(e->pos, p->pos) < 64) nearby++;
        if (nearby >= cap) continue;
        Mulberry32 rnd(hash32((i32)lv.info.seed, (i32)beat, (i32)p->id, body.realm));
        if (rnd() > 0.35) continue;   // (about one try in three a second)
        // which kind: by weight, among those for this time of day
        double total = 0;
        for (const json& l : life) { if ((l.value("day", false) && !day) || (l.value("night", false) && day)) continue; total += l.value("weight", 1.0); }
        if (total <= 0) continue;
        double pick = rnd() * total; const json* L = nullptr;
        for (const json& l : life) { if ((l.value("day", false) && !day) || (l.value("night", false) && day)) continue; pick -= l.value("weight", 1.0); if (pick <= 0) { L = &l; break; } }
        if (!L) continue;
        const std::string type = L->value("type", std::string());
        if (!isCreatureType(type)) continue;   // (a far world's species: made the first time it's wanted, gen/far_life.h)
        // where: 20 to 44 blocks off; the surface's top, or a hollow in the rock under it
        const float ang = (float)(rnd() * TAU), dist = 20 + (float)rnd() * 24;
        const int x = ifloor(p->pos.x + std::cos(ang) * dist), z = ifloor(p->pos.z + std::sin(ang) * dist);
        if (!w.isLoaded(x, dimBase(DIM_OVERWORLD) + 64, z)) continue;
        const int base = dimBase(DIM_OVERWORLD);
        const Registry& R = reg();
        int top = -1;
        for (int y = base + 250; y > base + 4; y--) if (R.tSolid[w.getBlock(x, y, z)] || landInside(w.getDens(x, y, z))) { top = y; break; }
        if (top < 0 && L->value("where", std::string()) != "water") continue;
        int at = -1;
        if (L->value("where", std::string("surface")) == "cave") {
          for (int k = 0; k < 12 && at < 0; k++) {
            const int y = base + 8 + (int)(rnd() * std::max(1, top - base - 20));
            const bool floor = R.tSolid[w.getBlock(x, y - 1, z)] || landInside(w.getDens(x, y - 1, z));
            const bool room = !R.tSolid[w.getBlock(x, y, z)] && !R.tSolid[w.getBlock(x, y + 1, z)] && !R.tLiquid[w.getBlock(x, y, z)] && !landInside(w.getDens(x, y, z));
            if (floor && room && (w.getLight(x, y, z) >> 4) < 4) at = y;
          }
        } else if (L->value("where", std::string()) == "air") {   // a flier: in the open air some way over the land (a giant's: over its islands and its deck)
          const int y = top + 6 + (int)(rnd() * 18);
          if (y < base + 250 && w.getBlock(x, y, z) == AIR && w.getBlock(x, y + 1, z) == AIR && w.getBlock(x, y + 2, z) == AIR) at = y;
        } else if (L->value("where", std::string()) == "water") {   // a swimmer: in its sea, a block or three under the top of it
          int wt = -1;
          for (int y = base + 250; y > base + 4; y--) { const BlockId b = w.getBlock(x, y, z); if (b && R.tLiquid[b]) { wt = y; break; } if (b || landInside(w.getDens(x, y, z))) break; }
          if (wt > 0) { const int y = wt - 1 - (int)(rnd() * 3); if (R.tLiquid[w.getBlock(x, y, z)]) at = y; }
        } else if (top >= 0 && !R.tLiquid[w.getBlock(x, top + 1, z)] && !R.tLiquid[w.getBlock(x, top, z)]) at = top + 1;
        if (at < 0) continue;
        const json g = L->value("group", json::array({1, 1}));
        const int lo = g.is_array() && g.size() == 2 ? g[0].get<int>() : 1, hi = g.is_array() && g.size() == 2 ? g[1].get<int>() : 1;
        const int n = lo + (int)(rnd() * (hi - lo + 1));
        for (int i = 0; i < n; i++) spawnCreature(lv, body.realm, type, vec3(x + 0.5f + (i % 2) * 0.8f, (float)at, z + 0.5f + (i / 2) * 0.8f));
      }
    }
  }
  // out in open space round the ship, while it's in orbit and someone's aboard: a few drift jellies (gone when it's under way)
  double jellyT = 0;
  void jellies(Level& lv, double dt) {
    const json& rec0 = lv.info.data.is_object() && lv.info.data.contains("ship") ? lv.info.data["ship"] : json();
    if (rec0.is_object() && rec0.contains("travel")) {   // (under way: they're left behind at once)
      for (auto& e : lv.entities()) if (e && !e->removed && e->realm == REALM_SHIP && e->type == "drift_jelly") e->removed = true;
      jellyT = 0; return;
    }
    if ((jellyT -= dt) > 0) return;
    jellyT = 4;
    std::vector<Player*> aboard;
    for (auto& e : lv.entities()) if (e && !e->removed && e->isPlayer() && e->realm == REALM_SHIP && !static_cast<Player*>(e.get())->dead) aboard.push_back(static_cast<Player*>(e.get()));
    const json& rec = lv.info.data.is_object() && lv.info.data.contains("ship") ? lv.info.data["ship"] : json();
    const bool underWay = rec.is_object() && rec.contains("travel");
    int n = 0;
    for (auto& e : lv.entities()) {
      if (!e || e->removed || e->realm != REALM_SHIP || e->type != "drift_jelly") continue;
      bool near = false; for (Player* p : aboard) near |= glm::distance(p->pos, e->pos) < 96;
      if (!near || underWay) { e->removed = true; continue; }
      n++;
    }
    Mulberry32 rnd(hash32((i32)lv.info.seed, (i32)beat, 7071, (i32)lv.info.day));
    if (aboard.empty() || underWay || n >= 3 || rnd() < 0.5) return;
    ivec3 lo, hi; shipZone(lv, lo, hi);
    const vec3 mid = (vec3(lo) + vec3(hi)) * 0.5f;
    const float a = (float)(rnd() * TAU), r = 18 + (float)(rnd() * 22);
    const vec3 at = mid + vec3(std::cos(a) * r, (float)(rnd() * 16 - 8), std::sin(a) * r);
    World& w = lv.world(REALM_SHIP);
    if (!w.isLoaded(ifloor(at.x), ifloor(at.y), ifloor(at.z)) || w.getBlock(ifloor(at.x), ifloor(at.y), ifloor(at.z)) != AIR) return;
    if (at.x > lo.x - 2 && at.x < hi.x + 2 && at.y > lo.y - 2 && at.y < hi.y + 2 && at.z > lo.z - 2 && at.z < hi.z + 2) return;   // (not in the hull's zone)
    spawnCreature(lv, REALM_SHIP, "drift_jelly", at);
  }
  // a giant's lightning storms (gen/space_bodies.h storm kind 3): out in one, now and then a bolt comes down near you,
  // nearer and oftener the harder it blows; struck (within 2.5 blocks) it burns. The flash and the bolt are the home
  // weather's (render/env_layers.cpp draws its bolts wherever they are; render/sky.cpp lights the giant's sky)
  double boltT = 3;
  void lightning(Level& lv, double dt) {
    if ((boltT -= dt) > 0) return;
    boltT = 1;
    WeatherSystem* W = weatherOf(lv);
    if (!W) return;
    for (const BodyCard& b : bodyCards()) {
      if (bodyStormKind(b) != 3) continue;
      int kind = 0; const float storm = bodyStorm(b, lv.info.seed, lv.info.day, lv.info.time, kind);
      if (storm < 0.25f) continue;
      World& w = lv.world(b.realm);
      for (auto& e : lv.entities()) {
        if (!e || e->removed || !e->isPlayer() || e->realm != b.realm) continue;
        Player& p = *static_cast<Player*>(e.get());
        if (p.dead) continue;
        Mulberry32 rnd(hash32((i32)lv.info.seed, (i32)(lv.info.time * 7), (i32)p.id, 0xB017));
        if (rnd() > 0.18 * storm) continue;   // (about one a ten seconds in a full storm)
        const float a = (float)(rnd() * TAU), r = 6 + (float)(rnd() * 40);
        const int x = ifloor(p.pos.x + std::cos(a) * r), z = ifloor(p.pos.z + std::sin(a) * r);
        int y = dimBase(DIM_OVERWORLD) + 250;
        while (y > dimBase(DIM_OVERWORLD) + 2 && w.getBlock(x, y, z) == AIR && !landInside(w.getDens(x, y, z))) y--;
        const vec3 at(x + 0.5f, (float)y + 1, z + 0.5f);
        W->flashT = 0.35f;
        W->bolts.push_back({at, (u32)(rnd() * 1e6), 0.45f});
        for (auto& o : lv.entities()) {
          if (!o || o->removed || o->realm != b.realm) continue;
          const float d = std::hypot(o->pos.x - at.x, o->pos.z - at.z);
          if (o->isPlayer()) {
            lv.fx->sound(d < 40 ? "thunder" : "thunder_far", o->pos, 1e4f, 1, 1);
            if (d < 24) lv.fx->shake(o->id, 0.8f * (1 - d / 24));
            Player* q = static_cast<Player*>(o.get());
            if (!q->creative() && !q->dead && d < 2.5f && std::abs(o->pos.y - at.y) < 4) { q->hp -= 5; q->hurtTime = 0.5f; q->data["burn"] = 4; }
          } else if (o->type != "item" && d < 3 && std::abs(o->pos.y - at.y) < 4) { o->hp -= 5; o->hurtTime = 0.5f; }
        }
      }
    }
  }
  void tick(Level& lv, double dt) override { update(lv, dt); if (!lv.isRemote()) { jellies(lv, dt); lightning(lv, dt); } }
};

}  // namespace

void registerSpaceLife() {
  registerLevelSystem([](Level&) -> std::shared_ptr<LevelSystem> { return std::make_shared<SpaceLife>(); });
}

} // namespace dq
