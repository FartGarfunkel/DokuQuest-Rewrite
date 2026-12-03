// sim/content.cpp — the content features' shared helpers and the ContentSystem that drives them.
#include "sim/space_places.h"
#include "sim/derelict.h"
#include "sim/space_traffic.h"
#include "sim/trail.h"
#include "sim/ship_hold.h"
#include "sim/ship_builder.h"
#include "sim/ship_lift.h"
#include "sim/heat.h"
#include "sim/pit_kiln.h"
#include "sim/charcoal_pit.h"
#include "sim/forge.h"
#include "sim/bloomery.h"
#include "sim/barrel.h"
#include "sim/panning.h"
#include "sim/station_sync.h"
#include "sim/firepit.h"
#include "sim/content.h"
#include "sim/fabricator.h"
#include "sim/suit.h"
#include "sim/air_lines.h"
#include "sim/station.h"
#include "sim/ship_damage.h"
#include "sim/ship.h"
#include "sim/shipcomp.h"
#include "sim/maps.h"
#include "sim/gear_level.h"
#include "sim/wallet.h"
#include "sim/ship_workshop.h"
#include "sim/market.h"
#include "sim/station_kind.h"
#include "sim/multitool.h"
#include "sim/tool_bench.h"
#include "sim/refiner.h"
#include "sim/hazard_packs.h"
#include <random>

namespace dq {
void wayNetAction(Level& lv, Player& p, const json& a);   // sim/way_net.cpp

ContentHooks& contentHooks() { static ContentHooks h; return h; }

// ------------------------------------------------------------------ helpers
std::vector<Player*> levelPlayers(Level& lv, bool withGhosts) {
  std::vector<Player*> out;
  for (auto& e : lv.entities()) if (e && !e->removed && e->isPlayer() && (withGhosts || !e->ghost)) if (auto p = dynamic_cast<Player*>(e.get())) out.push_back(p);
  return out;
}
Player* findPlayer(Level& lv, const std::string& name) {
  for (Player* p : levelPlayers(lv)) if (p->name == name) return p;
  return nullptr;
}
float frand() {
  static thread_local std::mt19937 rng{std::random_device{}()};
  return std::uniform_real_distribution<float>(0.f, 1.f)(rng);
}
vec3 lookVec(const Player& p) { return vec3(-std::sin(p.yaw) * std::cos(p.pitch), std::sin(p.pitch), -std::cos(p.yaw) * std::cos(p.pitch)); }

void hurtPlayer(Level& lv, Player& p, float amount, const std::string& type) {
  if (amount <= 0 || p.dead) return;
  if (type == "fall" && countItem(p, "golden_feather") > 0) {   // places.js: the golden feather makes every fall gentle
    lv.fx->particles("white", p.pos + vec3(0, 0.2f, 0), 8, {{"spread", 0.6}});
    return;
  }
  if (auto& h = contentHooks().hurtPlayer) { h(lv, p, amount, type); return; }
  p.hp = std::max(0.f, p.hp - amount); p.hurtTime = 0.5f;
}
void grantXp(Level& lv, Player& p, int xp, vec3 at) {
  if (auto& h = contentHooks().grantXp) { h(lv, p, xp, at); return; }
  p.xp += xp;
}
Entity* dropItem(Level& lv, int realm, const ItemStack& s, vec3 pos, vec3 vel) {
  if (s.empty()) return nullptr;
  if (auto& h = contentHooks().dropItem) return h(lv, realm, s, pos, vel);
  auto e = createEntity("item");
  e->type = "item"; e->realm = realm; e->pos = pos; e->vel = vel; e->w = 0.125f; e->h = 0.25f;
  e->data["stack"] = s.toJson();
  return lv.spawn(std::move(e));
}
void giveOrDrop(Level& lv, Player& p, const ItemStack& s) {
  int left = p.give(s);
  if (left > 0) { ItemStack r = s; r.n = left; dropItem(lv, p.realm, r, p.pos + vec3(0, 1.2f, 0)); }
}
void useUpHeld(Player& p, int n) {
  if (creativeOf(p)) return;
  ItemStack& h = p.held();
  h.n -= n; if (h.n <= 0) h.clear();
}
int countItem(const Player& p, const std::string& id) {
  int n = 0;
  for (auto& s : p.inv) if (!s.empty() && s.id == id) n += s.n;
  for (auto& s : p.offhand) if (!s.empty() && s.id == id) n += s.n;
  return n;
}
int findSafeY(World& w, int x, int z, int dim, int top) {
  const Registry& R = reg();
  int base = dimBase(dim), hi = top >= 0 ? std::min(top, base + DIM_H - 2) : base + DIM_H - 2;
  for (int y = hi; y > base; y--) {
    BlockId b = w.getBlock(x, y - 1, z);
    if (!R.tSolid[b] || R.tLiquid[b]) continue;
    BlockId a = w.getBlock(x, y, z), c = w.getBlock(x, y + 1, z);
    if ((a == AIR || !R.tSolid[a]) && !R.tLiquid[a] && (c == AIR || !R.tSolid[c]) && !R.tLiquid[c]) return y;
  }
  return -1;
}
std::string jsDimName(int d) {
  static const char* N[] = {"Overworld", "Ember Depths", "Skylands", "Pocket Dimension", "His Realm", "The End"};
  return d >= 0 && d < 6 ? N[d] : "Somewhere";
}
int jsDimOf(int realm, int y) {
  if (realm == REALM_POCKET) return JS_POCKET;
  if (realm == REALM_HIS) return JS_REALM;
  return jsFromDim(dimOfY(y));
}
int jsDimOf(const Entity& e) { return jsDimOf(e.realm, ifloor(e.pos.y)); }
std::string capFirst(std::string s) { if (!s.empty()) s[0] = (char)toupper((unsigned char)s[0]); return s; }
std::string newId(const char* prefix) {
  static const char* D = "0123456789abcdefghijklmnopqrstuvwxyz";
  std::string t; u64 ms = (u64)unixMillis();
  while (ms) { t.insert(t.begin(), D[ms % 36]); ms /= 36; }
  if (t.size() > 6) t = t.substr(t.size() - 6);
  std::string r = prefix;
  r += t;
  for (int i = 0; i < 4; i++) r += D[(int)(frand() * 36) % 36];
  return r;
}
double playTime(Level& lv) {
  if (!lv.info.data.is_object()) lv.info.data = json::object();
  auto it = lv.info.data.find("playTime");
  return it != lv.info.data.end() && it->is_number() ? it->get<double>() : 0.0;
}

void openContentScreen(Level& lv, const Player& p, const std::string& id, const json& args) {
  if (lv.events) lv.events->emit("contentScreen", json::array({p.name, id, args}));
}
void contentAction(Level& lv, Player& p, const std::string& kind, const json& args) {
  json a = args.is_object() ? args : json::object();
  a["k"] = kind;
  if (lv.isRemote() && lv.net) { lv.net->action(p, "content", a); return; }
  if (kind == "stable") stableAction(lv, p, a);
}

// ------------------------------------------------------------------ the system
namespace {
class ContentSystem : public LevelSystem {
public:
  explicit ContentSystem(Level& l) : lv(l) {
    if (!lv.events) return;
    // itemUse [playerName, itemKey, x, y, z, face] — before the default action; false = used up
    hUse = lv.events->on("itemUse", [this](const json& a) {
      if (!a.is_array() || a.size() < 6) return true;
      Player* p = findPlayer(lv, a[0].is_string() ? a[0].get<std::string>() : "");
      if (!p || p->dead) return true;
      UseCtx u{lv, *p, a[1].is_string() ? a[1].get<std::string>() : "", ivec3(a[2].get<int>(), a[3].get<int>(), a[4].get<int>()), a[5].get<int>()};
      bool used = toolBenchUse(u) || refinerUse(u) || hazardPackUse(u) || multitoolUse(u) || shipUse(u) || airLineUse(u) || suitModuleUse(u) || spaceToolUse(u) || planetToolUse(u) || stableUse(u) || fishingUse(u) || elytraUse(u) || farmingUse(u) || campingUse(u) || travelUse(u) || mapsUse(u);
      return !used;
    });
    // blockBreak [player, x, y, z, key] — before the block goes
    hBreak = lv.events->on("blockBreak", [this](const json& a) {
      if (!a.is_array() || a.size() < 5) return true;
      Player* p = findPlayer(lv, a[0].is_string() ? a[0].get<std::string>() : "");
      if (!p) return true;
      World& w = lv.world(p->realm);
      int x = a[1], y = a[2], z = a[3];
      if (reg().block(w.getBlock(x, y, z)).has("toolBench")) toolBenchBreak(lv, w, x, y, z, p->realm);   // (what lay on it drops)
      if (reg().block(w.getBlock(x, y, z)).has("refiner")) refinerBreak(lv, w, x, y, z);   // (what's in its hoppers and on its tray drops: sim/refiner.h)
      return campingBreak(lv, *p, x, y, z, w.getBlock(x, y, z), w.getMeta(x, y, z));
    });
    // blockPlace [player, x, y, z, key]: a block put down by hand levels no tool when broken again (sim/gear_level.h)
    hPlace = lv.events->on("blockPlace", [this](const json& a) {
      if (!a.is_array() || a.size() < 4 || !a[1].is_number_integer() || !a[2].is_number_integer() || !a[3].is_number_integer()) return true;
      Player* p = findPlayer(lv, a[0].is_string() ? a[0].get<std::string>() : "");
      if (p) blockNotePlaced(lv, p->realm, a[1].get<int>(), a[2].get<int>(), a[3].get<int>());
      return true;
    }, -1000);
    // netAction [player, name, args] — the host does what a client asked
    hAct = lv.events->on("netAction", [this](const json& a) {
      if (!a.is_array() || a.size() < 3 || a[1] != "content") return true;
      // (the guest's body here: a ghost the network moves, which findPlayer leaves out, so every guest's ask had gone
      // unanswered: their deals, the bank, the market, blueprints, the nav table, the ship computer, the workshop)
      Player* p = nullptr;
      const std::string who = a[0].is_string() ? a[0].get<std::string>() : std::string();
      for (Player* q : levelPlayers(lv, true)) if (q->name == who) { p = q; if (!q->ghost) break; }
      if (!p) return true;
      const json& args = a[2];
      if (args.is_object() && args.value("k", "") == "stable") stableAction(lv, *p, args);
      if (args.is_object() && args.value("k", "") == "way") wayNetAction(lv, *p, args);   // a guest at a waystone (sim/way_net.h: checked there)
      // a guest's print at a fabricator, or the part taken off its bed (sim/fabricator.h: checked there, near it)
      if (args.is_object() && args.value("k", "") == "fab" && args.contains("x") && args["x"].is_number_integer() && args.contains("y") && args.contains("z")) {
        const ivec3 at(args["x"].get<int>(), args.value("y", 0), args.value("z", 0));
        if (glm::distance(vec3(at) + vec3(0.5f), p->pos) < 6.f) {
          if (args.value("op", std::string()) == "start" && args.contains("r") && args["r"].is_number_integer()) fabStart(lv, *p, at, args["r"].get<int>());
          else if (args.value("op", std::string()) == "take") fabTake(lv, *p, at);
        }
      }
      // a guest's multitool bolt or beam on a creature (sim/multitool.h: checked there, in its reach)
      if (args.is_object() && args.value("k", "") == "mtHit" && args.contains("e") && args["e"].is_number_integer()) multitoolHostHit(lv, *p, (u32)args["e"].get<i64>(), args.value("burn", false));
      // a guest's bolt on a raiding pirate (sim/space_traffic.h: checked there)
      if (args.is_object() && args.value("k", "") == "pirate" && args.contains("i") && args["i"].is_number_integer() && p->realm == REALM_SHIP)
        pirateHit(lv, *p, args["i"].get<int>(), std::clamp(args.value("d", 0.f), 0.f, 20.f));
      // a guest's beam or bolt on a derelict's floater or turret (sim/derelict.h: checked there)
      if (args.is_object() && args.value("k", "") == "dhz" && args.contains("id") && args["id"].is_number_integer())
        derelictHazardHit(lv, *p, args["id"].get<u32>(), std::clamp(args.value("dt", 0.f), 0.f, 1.f));
      // a guest's beam on an asteroid (sim/space_places.h: checked there, in its reach, at most a second at a time)
      if (args.is_object() && args.value("k", "") == "rock" && args.contains("f") && args["f"].is_string() && args.contains("i") && args["i"].is_number_integer())
        spaceRockBeamHost(lv, *p, args["f"].get<std::string>(), args["i"].get<int>(), std::clamp(args.value("dt", 0.f), 0.f, 1.f));
      // a guest's deal or job at the waystation (sim/station.h): only aboard it, and checked
      if (args.is_object() && args.value("k", "") == "stationDeal" && isStationRealm(p->realm) && args.contains("stall") && args["stall"].is_string() && args.contains("item") && args["item"].is_string()) {
        const int i = stationLineIndex(lv, args["stall"].get<std::string>(), args["item"].get<std::string>(), args.value("sells", true));
        if (i >= 0) stationDeal(lv, *p, args["stall"].get<std::string>(), i);
      }
      if (args.is_object() && args.value("k", "") == "bank" && args.contains("op") && args["op"].is_string() && args.contains("n") && args["n"].is_number_integer())
        walletAct(lv, *p, args["op"].get<std::string>(), args["n"].get<int>());   // (a guest at a station's bank: checked there)
      if (args.is_object() && args.value("k", "") == "market" && args.contains("item") && args["item"].is_string() && args.contains("n") && args["n"].is_number_integer())
        marketDeal(lv, *p, stationKeyOfRealm(p->realm), args["item"].get<std::string>(), std::clamp(args["n"].get<int>(), 1, 640), args.value("buy", true));   // (a guest at the trade terminal: checked there)
      if (args.is_object() && args.value("k", "") == "blueprint" && args.contains("module") && args["module"].is_string())
        buyBlueprint(lv, *p, args["module"].get<std::string>());   // (a guest at the blueprint vendor: checked there)
      if (args.is_object() && args.value("k", "") == "comp") compAct(lv, *p, args);   // (a guest at a ship computer: checked there)
      if (args.is_object() && args.value("k", "") == "shipHold" && args.contains("changes")) shipHoldApply(lv, *p, args["changes"]);   // (a guest at the ship's hold: checked there)
      if (args.is_object() && args.value("k", "") == "shipHatch") shipLiftHatchAct(lv, *p, args.value("open", false));   // (a guest riding the ship's lift: checked there)
      if (args.is_object() && args.value("k", "") == "shipBuild") {   // a guest at the station's ship workshop (sim/ship_builder.h): checked there
        std::string w;
        const bool done = shipBuilderAct(lv, *p, args, &w);
        if (lv.fx) lv.fx->message(p->id, done ? std::string("The workshop has done it") : (w.empty() ? std::string("The workshop couldn't do that") : w), done ? "good" : "warn");
      }
      if (args.is_object() && args.value("k", "") == "shipAbort" && p->realm == REALM_SHIP) shipTravelAbort(lv, p);
      if (args.is_object() && args.value("k", "") == "padBeam" && p->realm == REALM_SHIP && args.contains("i") && args["i"].is_number_integer())
        shipPadBeam(lv, *p, args["i"].get<int>());   // (a guest at the teleporter's menu: checked again there)   // (a guest calling the trip off at the nav: aboard)
      if (args.is_object() && args.value("k", "") == "techFix" && args.contains("key") && args["key"].is_string()) shipTechRepairOrSend(lv, *p, args["key"].get<std::string>());   // (a guest's repair of a damaged part, sim/ship_damage.h)
      if (args.is_object() && args.value("k", "") == "shipTravel" && p->realm == REALM_SHIP && args.contains("to") && args["to"].is_string())
        shipTravel(lv, *p, args["to"].get<std::string>());   // (a guest at the nav table: aboard, checked)
      if (args.is_object() && args.value("k", "") == "coilBooster" && p->realm == REALM_SHIP)
        { if (trailIsDrive(p->held().id)) trailFitDrive(lv, *p); else shipFitBooster(lv, *p); }   // (a guest's jump coil booster or colour drive: aboard, the one in their hand, checked)
      if (args.is_object() && args.value("k", "") == "stationJob" && isStationRealm(p->realm) && args.contains("id") && args["id"].is_string())
        stationJobAct(lv, *p, args["id"].get<std::string>());
      if (args.is_object() && args.value("k", "") == "firepitSticks") {   // a guest's firestarter on sticks (sim/firestarter.cpp)
        auto num = [&](const char* k) { return args.contains(k) && args[k].is_number_integer(); };
        if (!num("x") || !num("y") || !num("z")) return false;   // (a guest's message: checked, never trusted)
        const ivec3 at(args["x"].get<int>(), args["y"].get<int>(), args["z"].get<int>());
        if (glm::distance(vec3(at) + vec3(0.5f), p->pos) > REACH + 2) return false;   // within their reach
        if (firepitFromSticks(lv, lv.world(p->realm), at.x, at.y, at.z) && lv.fx) lv.fx->sound("ignite", vec3(at) + vec3(0.5f), 16);
      }
      return false;
    });
  }
  // (its handlers come off the bus with it: a bus shared by several levels, as the tests' are, must not call a gone one)
  ~ContentSystem() override { if (lv.events) { lv.events->off(hUse); lv.events->off(hBreak); lv.events->off(hAct); lv.events->off(hPlace); } }
  const char* name() const override { return "content"; }
  void tick(Level& l, double dt) override {
    if (!l.isRemote()) l.info.data["playTime"] = playTime(l) + dt;
    mapsTick(l, dt);
    fishingTick(l, dt);
    campingTick(l, dt);
    heatTick(l, dt);   // sim/heat.h: hot things in your bag cool
    pitKilnTick(l, dt);   // sim/pit_kiln.h
    charcoalTick(l, dt);  // sim/charcoal_pit.h
    forgeTick(l, dt);     // sim/forge.h
    bloomeryTick(l, dt);  // sim/bloomery.h
    barrelTick(l, dt);    // sim/barrel.h
    sluiceTick(l, dt);    // sim/panning.h
    stationSyncTick(l);   // sim/station_sync.h: stations a guest lit or sealed join the host's lists
    travelTick(l, dt);
    elytraTick(l, dt);
    stableTick(l, dt);
    placesTick(l, dt);
  }
  void save(Level& l) override { mapsSave(l); }
private:
  Level& lv;
  int hUse = 0, hBreak = 0, hAct = 0, hPlace = 0;
};
}

void registerFishingEntities();
void registerPlacesNearHook();   // sim/places.cpp
void registerCampingEntities();

void registerContent() {
  static bool done = false;
  if (done) return;
  done = true;
  registerFishingEntities();
  registerCampingEntities();
  registerLevelSystem([](Level& lv) { return std::make_shared<MapStore>(lv); });
  registerLevelSystem([](Level& lv) { return std::make_shared<ContentSystem>(lv); });
  registerPlacesNearHook();   // sim/places.cpp: finding places needs the structure plans
}

} // namespace dq
