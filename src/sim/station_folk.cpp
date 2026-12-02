// sim/station_folk.cpp — see station_folk.h
#include "sim/station_folk.h"
#include "sim/station_kind.h"
#include "sim/creature.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/villagers.h"
#include "gen/station_realm.h"
#include "gen/space_bodies.h"
#include "common/noise.h"
#include "world/dims.h"

namespace dq {

void openScreen(Level& lv, const Player& p, const std::string& kind, const json& opts);   // sim/gameplay.h

namespace {
const json& stationData() { static const json S = readJson(dataDir() / "space" / "station.json").value_or(json::object()); return S; }
float hdg(vec3 from, vec3 to) { return std::atan2(-(to.x - from.x), -(to.z - from.z)); }
float wrapA(float a) { while (a > PI) a -= 2 * PI; while (a < -PI) a += 2 * PI; return a; }

// the station's roster: its keepers (one a stall or room) and its travellers, the same each time from the world's seed
struct Folk { std::string kind; u32 seed; vec3 at; float yaw; int walk = -1; bool sit = false; };
std::vector<Folk> roster(const std::string& station, i32 worldSeed) {
  std::vector<Folk> out;
  const u32 base = hash32(worldSeed, 0xF01C, (int)(std::hash<std::string>()(station) & 0x7fffffff), 3);
  int i = 0;
  for (const StationStall& s : stationStalls()) out.push_back({s.kind, hash32((i32)base, i++, 1, 2), s.keeper, s.yaw});
  const auto& W = stationWalks();
  static const int WALKS[] = {0, 1, 0, 2, 2, 2, 3, 3, 4, 4, 1};   // (the decks, the concourse, the hangar's floor, the crew rest)
  for (int w : WALKS) {
    if (w >= (int)W.size() || W[w].empty()) continue;
    const u32 sd = hash32((i32)base, i++, 7, 9);
    const vec3 at = W[w][sd % W[w].size()];
    out.push_back({"traveller", sd, at, 0, w, w == 4});
  }
  return out;
}

int folkCount(Level& lv, int realm) {
  int n = 0;
  for (auto& e : lv.entities()) if (e && !e->removed && e->realm == realm && e->type == "station_folk") n++;
  return n;
}

struct FolkSystem : LevelSystem {
  double clock = 0; bool cleaned = false;
  std::map<int, double> emptySince;
  const char* name() const override { return "station folk"; }
  void tick(Level& lv, double dt) override {
    if (lv.isRemote()) return;
    clock += dt;
    if (!cleaned) {   // (any a save kept: they come again fresh)
      cleaned = true;
      for (auto& e : lv.entities()) if (e && e->type == "station_folk") e->removed = true;
    }
    if (std::fmod(clock, 1.0) > dt) return;   // (once a second)
    std::map<int, int> aboard;
    for (auto& e : lv.entities()) if (e && !e->removed && e->isPlayer() && isStationRealm(e->realm)) aboard[e->realm]++;
    for (auto& [realm, n] : aboard) {
      emptySince.erase(realm);
      if (folkCount(lv, realm) > 0) continue;
      const std::string key = stationKeyOfRealm(realm);
      if (key.empty() || !lv.worldIfOpen(realm)) continue;
      const int base = dimBase(DIM_OVERWORLD);
      for (const Folk& f : roster(key, (i32)lv.info.seed)) {
        Creature* c = spawnCreature(lv, realm, "station_folk", f.at + vec3(0, (float)base, 0));
        if (!c) continue;
        c->yaw = c->prevYaw = f.yaw; c->persistent = false;
        json F = {{"k", f.kind}, {"s", f.seed}, {"pi", (int)(f.seed >> 5)}, {"n", npcName(f.seed)}, {"at", {f.at.x, f.at.y + base, f.at.z}}, {"yaw", f.yaw}};
        if (f.walk >= 0) { F["w"] = f.walk; F["ti"] = (int)(f.seed % 7); }
        if (f.sit) F["sit"] = true;
        c->data["folk"] = F;
      }
    }
    // a station nobody's aboard: its folk go after a while
    for (auto& e : lv.entities()) {
      if (!e || e->removed || e->type != "station_folk" || aboard.count(e->realm)) continue;
      double& since = emptySince.try_emplace(e->realm, clock).first->second;
      if (clock - since > 10) e->removed = true;
    }
  }
};

// how a folk moves: a keeper at its post, facing the walkway (or whoever comes up to the counter); a traveller from spot
// to spot along its walk, a pause at each; one sat in the crew rest stays sat
OptMove folkBrain(Level& lv, Creature& c, Entity* p, float dist, float, float, float dt) {
  if (!c.data.contains("folk") || !c.data["folk"].is_object()) return Move{0, c.yaw};
  json& F = c.data["folk"];
  const std::string k = F.value("k", std::string());
  auto spot = [](const json& a) { return a.is_array() && a.size() == 3 ? vec3(a[0].get<float>(), a[1].get<float>(), a[2].get<float>()) : vec3(0); };
  if (k != "traveller" || F.value("sit", false)) {
    const vec3 at = spot(F["at"]);
    if (glm::distance(vec2(c.pos.x, c.pos.z), vec2(at.x, at.z)) > 0.6f && !F.value("sit", false)) return Move{c.T->speed * 0.4f, hdg(c.pos, at)};
    if (p && dist < 4.5f && p->realm == c.realm) return Move{0, hdg(c.pos, p->pos)};
    return Move{0, F.value("yaw", c.yaw)};
  }
  const auto& W = stationWalks();
  const int w = F.value("w", 0);
  if (w < 0 || w >= (int)W.size() || W[w].empty()) return Move{0, c.yaw};
  const int base = dimBase(DIM_OVERWORLD);
  int ti = F.value("ti", 0) % (int)W[w].size();
  float wait = F.value("wt", 0.f);
  if (wait > 0) { F["wt"] = wait - dt; return Move{0, c.yaw}; }
  const vec3 t = W[w][ti] + vec3(0, (float)base, 0);
  const float d = glm::distance(vec2(c.pos.x, c.pos.z), vec2(t.x, t.z));
  // stuck against something: give up on that spot
  float stuck = F.value("st", 0.f);
  const float lastD = F.value("ld", 1e9f);
  stuck = d < lastD - 0.02f ? 0.f : stuck + dt;
  F["ld"] = d;
  if (d < 0.7f || stuck > 3.f) {
    const u32 h = hash32((i32)F.value("s", 0u), ti, (int)c.id, 5);
    F["ti"] = (int)((ti + 1 + (h % 3)) % W[w].size());
    F["wt"] = 2.f + (h >> 8) % 7;
    F["st"] = 0.f; F["ld"] = 1e9f;
    return Move{0, c.yaw};
  }
  F["st"] = stuck;
  return Move{c.T->speed * 0.45f, hdg(c.pos, t)};
}
}  // namespace

const json* folkOf(const Entity& e) { return e.data.is_object() && e.data.contains("folk") && e.data["folk"].is_object() ? &e.data["folk"] : nullptr; }
int stationFolkCount(Level& lv, int realm) { return folkCount(lv, realm); }

std::string folkRoleName(const std::string& k) {
  static const std::map<std::string, std::string> N = {{"depot", "the fuel depot's keeper"}, {"shipyard", "the ship parts trader"}, {"suit", "the suit outfitter"},
    {"blueprints", "the blueprint vendor"}, {"tools", "the tool trader"}, {"terminal", "the trade terminal's clerk"}, {"jobs", "the job board's clerk"},
    {"tech", "the tech merchant"}, {"goods", "the goods trader"}, {"med", "the medic"}, {"workshop", "the mechanic"}, {"lounge", "the rare goods trader"}};
  auto it = N.find(k);
  return it != N.end() ? it->second : "a traveller";
}

json folkApps(const std::string& k) {
  json A = json::array();
  auto add = [&](const char* app, const std::string& stall) { A.push_back(json{{"app", app}, {"stall", stall}}); };
  if (k == "jobs") add("jobs", "");
  else if (k == "blueprints") add("blueprints", "");
  else if (k == "terminal") { add("market", "terminal"); add("trade", "terminal"); }
  else if (k == "depot" || k == "shipyard" || k == "suit" || k == "tools" || k == "tech" || k == "goods" || k == "lounge" || k == "workshop" || k == "med") add("trade", k);
  return A;   // (the bank goes with every one: ui_main)
}

std::string folkLine(Level& lv, const Entity& e, int k) {
  const json* F = folkOf(e);
  if (!F) return std::string();
  const json& T = stationData().value("talk", json::object());
  const std::string kind = F->value("k", std::string());
  const StationKind* sk = stationKind(stationKeyOfRealm(e.realm), (i32)lv.info.seed);
  std::string sys = "the home system";
  if (sk && sk->systemKey != "home") if (const StarSystem* st = starSystem(sk->systemKey)) sys = st->name;
  auto pick = [&](const json& list, u32 h) -> std::string {
    if (!list.is_array() || list.empty()) return std::string();
    std::string s = list[h % list.size()].get<std::string>();
    auto sub = [&](const std::string& a, const std::string& b) { size_t at; while ((at = s.find(a)) != std::string::npos) s.replace(at, a.size(), b); };
    sub("{system}", sys); sub("{station}", sk ? sk->name : std::string("the station"));
    sub("{sells}", sk ? economySells(sk->economy) : "goods"); sub("{wants}", sk ? economyWants(sk->economy) : "goods");
    sub("{economy}", sk ? economyName(sk->economy) : "trading"); sub("{name}", F->value("n", std::string()));
    return s;
  };
  const u32 h = hash32((i32)F->value("s", 0u), k, (int)lv.info.day, 11);
  // the first: a greeting by what they do; then about the system (its economy, its wealth, its trouble); then small talk
  if (k % 3 == 0) {
    const json& byKind = T.value("keeper", json::object());
    std::string s = pick(byKind.value(kind, json::array()), h);
    return s.empty() ? pick(T.value("greet", json::array()), h) : s;
  }
  if (k % 3 == 1 && sk) {
    const json& E = T.value("economy", json::object()), &Wl = T.value("wealth", json::array()), &C = T.value("conflict", json::array());
    switch (h % 3) {
      case 0: return pick(E.value(economyName(sk->economy), json::array()), h >> 4);
      case 1: return Wl.is_array() && (int)Wl.size() > sk->wealth ? pick(Wl[sk->wealth], h >> 4) : std::string();
      default: return C.is_array() && (int)C.size() > sk->conflict ? pick(C[sk->conflict], h >> 4) : std::string();
    }
  }
  return pick(T.value("small", json::array()), h);
}

void registerStationFolk() {
  CreatureHooks H;
  H.brain = folkBrain;
  H.beforeHurt = [](Level&, Creature&, float&, const DamageSrc&) { return false; };   // (the station's people aren't to be hurt)
  H.onUse = [](Level& lv, Player& p, Creature& c, bool) {
    if (!lv.isRemote()) openScreen(lv, p, "folk", json{{"id", c.id}});
    return true;
  };
  setCreatureHooks("station_folk", H);
  registerLevelSystem([](Level&) -> std::shared_ptr<LevelSystem> { return std::make_shared<FolkSystem>(); });
}

} // namespace dq
