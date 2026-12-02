// sim/derelict.cpp — see derelict.h
#include "sim/derelict.h"
#include "sim/space_places.h"
#include "sim/ship_salvage.h"
#include "sim/ship_hold.h"
#include "sim/combat.h"
#include "sim/creature.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/physics.h"
#include "sim/content.h"
#include "sim/station_traffic.h"
#include "gen/galaxy.h"
#include "world/world.h"
#include "world/dims.h"
#include "core/registry.h"
#include "common/seeds.h"
#include <map>

namespace dq {

namespace {
const json& sub(const json& j, const char* k) { static const json none; return j.is_object() && j.contains(k) ? j[k] : none; }
const json& HZ(const std::string& kind) { return sub(sub(sub(spacePlacesData(), "derelict"), "hazards"), kind.c_str()); }
float base() { return (float)dimBase(DIM_OVERWORLD); }
json& recOf(Level& lv, const std::string& key) {
  json& d = lv.info.data["derelicts"];
  if (!d.is_object()) d = json::object();
  json& r = d[key];
  if (!r.is_object()) r = json::object();
  return r;
}
const json& recOfC(const LevelInfo& info, const std::string& key) { return sub(sub(info.data, "derelicts"), key.c_str()); }
}  // namespace
// where a hazard is now: a floater drifting and bobbing about its spot, the others where they stand (global)
vec3 derelictHazardPos(const DerelictHazard& h, double t) {
  vec3 p = h.at + vec3(0, base(), 0);
  if (h.kind == "floaters") {
    const float ph = (float)(h.id * 1.37);
    p += vec3(std::sin((float)t * 0.31f + ph) * 0.9f, std::sin((float)t * 0.83f + ph * 2) * 0.35f, std::cos((float)t * 0.27f + ph) * 0.9f);
  }
  return p;
}
namespace {
vec3 hazardAt(const DerelictHazard& h, double t) { return derelictHazardPos(h, t); }
float hazardRadius(const std::string& kind) { return kind == "floaters" ? 0.7f : kind == "turrets" ? 0.6f : 0.f; }
}  // namespace

const SpacePlace* derelictOfRealm(Level& lv, int realm) {
  const std::string sys = derelictSystemOfRealm(realm);
  if (sys.empty()) return nullptr;
  const SpacePlace* P = spacePlace(derelictKey(sys), (i32)lv.info.seed);
  return P && P->kind == 'd' ? P : nullptr;
}
int derelictRealmFor(Level& lv, const std::string& key) {
  const SpacePlace* P = spacePlace(key, (i32)lv.info.seed);
  return P && P->kind == 'd' ? derelictRealmOf(P->system) : -1;
}
const DerelictPlan* derelictPlanOf(Level& lv, int realm) {
  const SpacePlace* P = derelictOfRealm(lv, realm);
  return P ? &derelictPlan(P->seed, P->layout) : nullptr;
}
vec3 derelictArrival(Level& lv, int realm) {
  const DerelictPlan* P = derelictPlanOf(lv, realm);
  return (P ? P->arrival : vec3(0.5f, (float)DERELICT_DECK_Y, 0.5f)) + vec3(0, base(), 0);
}
bool derelictHazardGone(Level& lv, const std::string& key, u32 id) {
  const json& g = sub(recOfC(lv.info, key), "gone");
  if (g.is_array()) for (const json& x : g) if (x.is_number() && x.get<u32>() == id) return true;
  return false;
}

bool derelictRayHazard(Level& lv, int realm, vec3 from, vec3 dir, float reach, u32& id, vec3& hit) {
  const SpacePlace* SP = derelictOfRealm(lv, realm);
  const DerelictPlan* P = derelictPlanOf(lv, realm);
  if (!SP || !P) return false;
  const double t = stationClock(lv.info);
  float best = reach; id = 0;
  for (const DerelictHazard& h : P->hazards) {
    const float rr = hazardRadius(h.kind);
    if (rr <= 0 || derelictHazardGone(lv, SP->key, h.id)) continue;
    const vec3 c = hazardAt(h, t), oc = from - c;
    const float b = glm::dot(oc, dir), cc = glm::dot(oc, oc) - rr * rr, disc = b * b - cc;
    if (disc < 0 || (cc > 0 && b > 0)) continue;
    const float tt = std::max(0.f, -b - std::sqrt(disc));
    if (tt < best) { best = tt; id = h.id; }
  }
  if (!id) return false;
  hit = from + dir * best;
  return true;
}

namespace {
std::map<std::pair<const void*, u32>, float> g_hp;   // (the host's: a turret's damage taken)
void burst(Level& lv, int realm, vec3 at, bool hurt, u32 hazardId, const std::string& key) {
  if (lv.fx) {
    FxRealmScope fr(lv, realm);
    lv.fx->particles("explosion", at, 3);
    lv.fx->particles("smoke", at, 12);
    lv.fx->sound("explode", at, 40, 0.8f, 1.2f);
  }
  json& gone = recOf(lv, key)["gone"];
  if (!gone.is_array()) gone = json::array();
  gone.push_back(hazardId);
  if (!hurt) return;
  const json& H = HZ("floaters");
  const float R = H.value("radius", 2.6f) + 1.f, dmg = H.value("damage", 8.f);
  for (auto& e : lv.entities()) {
    if (!e || e->removed || !e->isPlayer() || e->realm != realm) continue;
    Player& p = *static_cast<Player*>(e.get());
    const float d = glm::distance(p.pos + vec3(0, p.h * 0.5f, 0), at);
    if (d > R) continue;
    DamageSource src; src.type = "explosion";
    damagePlayer(lv, p, dmg * (1.f - 0.5f * d / R), src);
  }
}
}  // namespace

void derelictHazardHit(Level& lv, Player& p, u32 id, float dt) {
  if (lv.isRemote()) {   // (a guest's beam goes a quarter second at a time)
    static std::map<u32, float> acc;
    float& a = acc[id]; a += dt;
    if (a >= 0.25f || dt <= 0) { contentAction(lv, p, "dhz", json{{"id", id}, {"dt", dt > 0 ? a : 0.f}}); a = 0; }
    return;
  }
  const SpacePlace* SP = derelictOfRealm(lv, p.realm);
  const DerelictPlan* P = derelictPlanOf(lv, p.realm);
  if (!SP || !P || derelictHazardGone(lv, SP->key, id)) return;
  for (const DerelictHazard& h : P->hazards) if (h.id == id) {
    const vec3 c = hazardAt(h, stationClock(lv.info));
    if (glm::distance(c, p.pos) > 40) return;   // (checked: within a beam's or a bolt's reach)
    if (h.kind == "floaters") { burst(lv, p.realm, c, true, id, SP->key); return; }   // (set off where it drifts: from afar, harmless)
    if (h.kind == "turrets") {
      float& hp = g_hp[{&lv, id}];
      hp += dt > 0 ? dt * 4.f : 3.f;   // (a beam's second or a bolt)
      if (lv.fx && std::fmod(hp, 1.f) < 0.3f) { FxRealmScope fr(lv, p.realm); lv.fx->particles("crit", c, 3); }
      if (hp >= HZ("turrets").value("health", 10.f)) {
        if (lv.fx) { FxRealmScope fr(lv, p.realm); lv.fx->particles("smoke", c, 16); lv.fx->sound("break", c, 24, 0.9f, 0.7f); lv.fx->message(p.id, "The turret sparks and goes dark"); }
        json& gone = recOf(lv, SP->key)["gone"]; if (!gone.is_array()) gone = json::array(); gone.push_back(id);
      }
    }
    return;
  }
}

namespace {
struct DerelictSystem : LevelSystem {
  const char* name() const override { return "derelicts"; }
  double t = 0, lootT = 0;
  std::map<std::pair<u32, u32>, double> shotAt;   // (turret, player): when it last fired at them
  std::map<u32, double> slimeAt;                   // (player): when a pool last bit
  void tick(Level& lv, double dt) override {
    t += dt;
    if (lv.isRemote()) return;
    std::map<int, std::vector<Player*>> aboard;
    for (auto& e : lv.entities()) if (e && !e->removed && e->isPlayer() && !static_cast<Player*>(e.get())->dead && isDerelictRealm(e->realm)) aboard[e->realm].push_back(static_cast<Player*>(e.get()));
    const bool lootNow = (lootT += dt) >= 0.5; if (lootNow) lootT = 0;
    for (auto& [realm, ps] : aboard) {
      const SpacePlace* SP = derelictOfRealm(lv, realm);
      const DerelictPlan* P = derelictPlanOf(lv, realm);
      if (!SP || !P) continue;
      World& w = lv.world(realm);
      // its stores, rolled the first time anyone comes near (the same roll for everyone: the store's own seed)
      if (lootNow) for (const DerelictStore& s : P->stores) {
        bool near = false; const vec3 at = vec3(s.at) + vec3(0.5f, base(), 0.5f);
        for (Player* p : ps) near |= glm::distance(p->pos, at) < 14.f;
        if (!near) continue;
        json* be = w.blockEntity(s.at.x, s.at.y + (int)base(), s.at.z);
        if (!be || !be->is_object() || !be->contains("loot")) continue;
        const std::string table = (*be)["loot"].get<std::string>();
        const u64 seed = (*be).contains("lootSeed") && (*be)["lootSeed"].is_string() ? std::stoull((*be)["lootSeed"].get<std::string>()) : s.seed;
        const SalvageLoot L = salvageRoll(table, seed);
        json& items = (*be)["items"];
        if (!items.is_array()) { items = json::array(); for (int i = 0; i < 27; i++) items.push_back(nullptr); }
        int slot = 0;
        for (const ItemStack& it : L.items) {
          while (slot < (int)items.size() && !items[(size_t)slot].is_null()) slot++;
          if (slot >= (int)items.size()) break;
          items[(size_t)slot++] = it.toJson();
        }
        be->erase("loot"); be->erase("lootSeed");
        w.blockEntityChanged(s.at.x, s.at.y + (int)base(), s.at.z);
        if (L.holdSlots > 0) {
          const int got = shipHoldAddSlots(lv, L.holdSlots);
          if (lv.fx) for (Player* p : ps) if (glm::distance(p->pos, at) < 14.f) lv.fx->message(p->id, got > 0 ? "A freighter storage unit in the locker: the ship's hold gains a slot" : std::string("A freighter storage unit, but the ship's hold is as big as its class allows"), "rare");
        }
      }
      json& rec = recOf(lv, SP->key);
      // the bugs wake when someone first comes aboard
      if (P->hazard == "bugs" && !rec.value("woke", false)) {
        rec["woke"] = true;
        const std::string type = HZ("bugs").value("creature", std::string("rust_crawler"));
        for (const DerelictHazard& h : P->hazards) if (h.kind == "bugs") spawnCreature(lv, realm, type, h.at + vec3(0, base(), 0));
      }
      for (const DerelictHazard& h : P->hazards) {
        if (h.kind == "bugs" || derelictHazardGone(lv, SP->key, h.id)) continue;
        const vec3 c = hazardAt(h, stationClock(lv.info));
        for (Player* p : ps) {
          if (p->creative()) continue;
          const vec3 mid = p->pos + vec3(0, p->h * 0.5f, 0);
          if (h.kind == "floaters") {   // drifting mines: too close and they burst
            if (glm::distance(mid, c) < HZ("floaters").value("radius", 2.6f)) { burst(lv, realm, c, true, h.id, SP->key); break; }
          } else if (h.kind == "turrets") {   // still on guard: in its range and its sight, it fires
            const json& T = HZ("turrets");
            if (glm::distance(mid, c) > T.value("range", 14.f)) continue;
            double& last = shotAt[{h.id, p->id}];
            if (t - last < T.value("rate", 1.2)) continue;
            const vec3 d = glm::normalize(mid - c);
            const RayHit rh = raycastBlocks(w, glm::dvec3(c + d * 0.8f), d, glm::distance(mid, c) - 0.8f);
            if (rh.hit) continue;
            last = t;
            if (lv.fx) {
              FxRealmScope fr(lv, realm);
              for (float s = 0.8f; s < glm::distance(mid, c); s += 1.2f) lv.fx->particles("crit", c + d * s, 1);
              lv.fx->sound("fizz", c, 24, 0.7f, 1.6f);
            }
            DamageSource src; src.type = "projectile"; src.hasRay = true; src.rayO = c; src.rayD = d;
            damagePlayer(lv, *p, T.value("damage", 2.f), src);
          } else if (h.kind == "slime") {   // a pool underfoot eats through boots
            const json& S = HZ("slime");
            if (std::abs(p->pos.y - c.y) > 1.2f || glm::distance(vec2(p->pos.x, p->pos.z), vec2(c.x, c.z)) > S.value("radius", 1.6f)) continue;
            double& last = slimeAt[p->id];
            if (t - last < 1.0) continue;
            last = t;
            DamageSource src; src.type = "acid"; src.bypassArmor = false;
            damagePlayer(lv, *p, S.value("damage", 1.5f), src);
            if (lv.fx) { FxRealmScope fr(lv, realm); lv.fx->particles("slime", c + vec3(0, 0.2f, 0), 4); }
          }
        }
      }
    }
  }
};
}  // namespace

void registerDerelicts() {
  registerLevelSystem([](Level&) -> std::shared_ptr<LevelSystem> { return std::make_shared<DerelictSystem>(); });
}

} // namespace dq
