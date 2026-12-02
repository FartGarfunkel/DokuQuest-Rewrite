// tools/test_ship_net.cpp — the ship's assembly with a guest aboard (sim/ship_builder.h shipBuilderAct): a guest at the
// station's ship workshop fits a part from their bags and takes one off, the builder's three sent to the host (sim/content.cpp
// "shipBuild") and done there once checked; the ship's record of its assembly reaches the guest with the world's state, the
// part leaves their bags and comes back to them. A guest not at the station is refused. Headless: a dedicated server and
// one guest on this machine.
//   test_ship_net [--userdir DIR] [--port N]       exit code 0 = everything passed
#include "core/init.h"
#include "core/registry.h"
#include "server/server.h"
#include "net/client.h"
#include "net/server_host.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/ship_builder.h"
#include "sim/ship_modules.h"
#include "sim/ship_hold.h"
#include "sim/ship_workshop.h"
#include "sim/ship_fly.h"
#include "sim/ship_combat.h"
#include "sim/space_traffic.h"
#include "sim/ship.h"
#include "sim/content.h"
#include "gen/ship_realm.h"
#include "world/world.h"
#include "gen/station_realm.h"
#include "world/dims.h"
#include <atomic>
#include <cstdio>
#include <functional>
#include <mutex>
#include <thread>

using namespace dq;

static int fails = 0, passes = 0;
static void check(bool ok, const std::string& what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str()); (ok ? passes : fails)++; }

static std::mutex g_mx;
static std::vector<std::function<bool(Level&)>> g_tasks;
static void onServer(std::function<bool(Level&)> f) { std::lock_guard<std::mutex> lk(g_mx); g_tasks.push_back(std::move(f)); }

struct Guest {
  std::string name; EventBus bus; std::unique_ptr<Level> lv; std::shared_ptr<net::NetClient> nc; Player* me = nullptr; LevelFx fx;
  bool join(const std::string& addr, ThreadPool* pool) {
    nc = std::make_shared<net::NetClient>();
    net::JoinOptions o; o.address = addr; o.name = name; o.viewDistance = 3; o.timeout = 30; o.quiet = 90;
    bool ok = nc->begin(o);
    while (ok) {
      const auto st = nc->poll();
      if (st == net::NetClient::State::Ready) break;
      if (st != net::NetClient::State::Connecting && st != net::NetClient::State::Joining) ok = false;
      std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    if (!ok) { nc.reset(); return false; }
    fs::path dir = userSub("cache") / "test-ship-net" / name;
    std::error_code ec; fs::remove_all(dir, ec); fs::create_directories(dir, ec);
    lv = std::make_unique<Level>(nc->levelInfo(), dir, pool, &bus);
    nc->attach(*lv); lv->net = nc; lv->fx = &fx;
    auto p = std::make_unique<Player>(); p->load(nc->playerRecord()); p->name = name;
    me = static_cast<Player*>(lv->spawn(std::move(p)));
    me->flying = true;
    return true;
  }
  void step(double dt) { if (!lv) return; me->flying = true; me->vel = vec3(0); lv->net->update(*lv, dt); lv->tick(dt); lv->world(me->realm).stream({{me->pos, 3, false}}, 4); }
};
template <class F> static bool pump(Guest& g, double seconds, F done) {
  const double t0 = nowSeconds();
  while (nowSeconds() - t0 < seconds) { g.step(1.0 / 30); if (done()) return true; std::this_thread::sleep_for(std::chrono::milliseconds(10)); }
  return done();
}
static int partSlot(Player& p, const std::string& module) {
  for (size_t i = 0; i < p.inv.size(); i++) { std::string m, c; if (shipPartOf(p.inv[i], m, c) && m == module) return (int)i; }
  return -1;
}
static std::string firstCut(const std::string& m) { const ShipModuleDef* d = shipModule(m); return d && !d->cutIds.empty() ? d->cutIds[0] : std::string(); }
static int spineOf(Level& lv) { ShipAssembly A; return shipAssemblyOf(lv, A) ? (int)A.spine.size() : -1; }

int main(int argc, char** argv) {
  setvbuf(stdout, nullptr, _IOLBF, 0);
  std::string ud = (fs::current_path() / "build" / "tmp" / "dq-test-ship-net").string();
  int port = 25670;
  for (int i = 1; i < argc; i++) {
    std::string a = argv[i];
    if (a == "--userdir" && i + 1 < argc) ud = argv[++i];
    else if (a == "--port" && i + 1 < argc) port = std::atoi(argv[++i]);
  }
  std::error_code ec; fs::remove_all(ud, ec);
  CoreOptions co; co.server = true; co.userDirOverride = ud;
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }
  ThreadPool pool(2);
  ServerConfig cfg; cfg.world = "ShipNet"; cfg.seed = "ship net"; cfg.port = port; cfg.viewDistance = 3; cfg.upnp = false; cfg.lan = false;
  cfg.plugins = false; cfg.shipStart = true; cfg.mode = "creative"; cfg.motd = "";
  DedicatedServer srv(cfg);
  srv.onTick = [](Level& lv) {
    if (!lv.info.rules.is_object()) lv.info.rules = json::object();
    lv.info.rules["mobSpawning"] = false;
    std::vector<std::function<bool(Level&)>> todo, keep;
    { std::lock_guard<std::mutex> lk(g_mx); todo.swap(g_tasks); }
    for (auto& f : todo) if (!f(lv)) keep.push_back(std::move(f));
    std::lock_guard<std::mutex> lk(g_mx); for (auto& f : keep) g_tasks.push_back(std::move(f));
  };
  std::string err;
  const bool up = srv.start(&err);
  check(up, "the host is up " + err);
  { const double t0 = nowSeconds(); while (up && nowSeconds() - t0 < 90 && srv.status().tps <= 0) std::this_thread::sleep_for(std::chrono::milliseconds(100)); }
  Guest g; g.name = "Fitter";
  const bool in = up && g.join("127.0.0.1:" + std::to_string(port), &pool);
  check(in, "the guest joins");
  if (in) {
    {   // a newcomer joining a world begun aboard the ship starts aboard it too, on both sides (the host's ship put them
        // aboard before; their game's first word, from the world's spawn, put them back down on the home world, under it)
      std::atomic<int> seen{-1};
      auto hostRealm = [&] { seen = -1; onServer([&](Level& lv) { int r = -2; for (auto& e : lv.entities()) if (e->isPlayer() && static_cast<Player*>(e.get())->name == g.name) r = e->realm; seen = r; return true; }); pump(g, 5, [&] { return seen != -1; }); return seen.load(); };
      pump(g, 4, [] { return false; });
      const int r1 = hostRealm();
      pump(g, 2, [] { return false; });
      check(g.me->realm == REALM_SHIP && r1 == REALM_SHIP && hostRealm() == REALM_SHIP,
            "a newcomer guest starts aboard the ship (their game: realm " + std::to_string(g.me->realm) + ", the host's: " + std::to_string(r1) + ")");
    }
    // the ship docked at the waystation, the guest given a hab module, still aboard the ship (not at the workshop)
    std::atomic<int> hostSpine{-1};
    onServer([&](Level& lv) {
      lv.info.data["ship"]["orbit"] = "waystation"; lv.info.data["ship"].erase("travel");
      for (auto& e : lv.entities()) if (e->isPlayer() && static_cast<Player*>(e.get())->name == g.name) static_cast<Player*>(e.get())->give(shipPartItem("hab_portal", firstCut("hab_portal")));
      hostSpine = spineOf(lv);
      return true;
    });
    const bool given = pump(g, 30, [&] { return hostSpine >= 0 && partSlot(*g.me, "hab_portal") >= 0 && g.lv->info.data.value("ship", json::object()).value("orbit", std::string()) == "waystation"; });
    check(given && hostSpine == 3, "the ship docked at the waystation (" + std::to_string(hostSpine.load()) + " spine modules), a hab module in the guest's bags");
    ShipAssembly A; const bool has = shipAssemblyOf(*g.lv, A);
    int snap = -1; const auto S = has ? shipSnaps(A, "hab_portal") : std::vector<ShipSnap>();
    for (size_t i = 0; i < S.size() && snap < 0; i++) { ShipAssembly to; if (shipFitted(A, S[i], firstCut("hab_portal"), to)) snap = (int)i; }
    check(has && snap >= 0, "the guest's game knows the ship's assembly and a place the hab fits (" + std::to_string(S.size()) + " places)");
    if (given && snap >= 0) {
      // not at the workshop: refused
      shipBuilderFitOrSend(*g.lv, *g.me, "hab_portal", snap, partSlot(*g.me, "hab_portal"));
      pump(g, 3, [] { return false; });
      std::atomic<int> after{-1}; onServer([&](Level& lv) { after = spineOf(lv); return true; });
      pump(g, 5, [&] { return after >= 0; });
      check(after == 3, "a guest away from the station's workshop can't fit a part (the ship still " + std::to_string(after.load()) + " modules long)");
      // at the workshop: fitted on the host, the record back to them, the part gone from their bags
      const vec3 stand = stationStand() + vec3(0, (float)dimBase(DIM_OVERWORLD), 0);
      std::atomic<bool> there{false};
      onServer([&](Level& lv) { auto* h = dynamic_cast<net::ServerHost*>(lv.net.get()); there = h && h->teleport(g.name, stand, REALM_STATION); return true; });
      pump(g, 15, [&] { return there && g.me->realm == REALM_STATION; });
      // (and the host has them there: their game's last word on where they are, not one sent before the move)
      auto hostRealm = [&] { std::atomic<int> r{-1}; onServer([&](Level& lv) { for (auto& e : lv.entities()) if (e->isPlayer() && static_cast<Player*>(e.get())->name == g.name) r = e->realm; if (r < 0) r = -2; return true; }); pump(g, 5, [&] { return r != -1; }); return r.load(); };
      int seen = -1; for (int i = 0; i < 20 && (seen = hostRealm()) != REALM_STATION; i++) pump(g, 0.5, [] { return false; });
      pump(g, 1, [] { return false; });
      check(g.me->realm == REALM_STATION && seen == REALM_STATION, "the guest is at the waystation (the host has them in realm " + std::to_string(seen) + ")");
      shipBuilderFitOrSend(*g.lv, *g.me, "hab_portal", snap, partSlot(*g.me, "hab_portal"));
      const bool fitted = pump(g, 20, [&] { return spineOf(*g.lv) == 4 && partSlot(*g.me, "hab_portal") < 0; });
      std::atomic<int> host{-1}; onServer([&](Level& lv) { host = spineOf(lv); return true; });
      pump(g, 5, [&] { return host >= 0; });
      std::string why;
      if (host != 4) {   // (what the host sees of them: where, what's in that slot, the dock)
        std::atomic<bool> got{false}; const int slot = partSlot(*g.me, "hab_portal");
        onServer([&](Level& lv) {
          for (auto& e : lv.entities()) if (e->isPlayer() && static_cast<Player*>(e.get())->name == g.name) {
            Player& hp = *static_cast<Player*>(e.get());
            why = strFormat(" (host: realm %d, slot %d holds %s, docked at '%s')", hp.realm, slot, slot >= 0 && slot < (int)hp.inv.size() ? hp.inv[(size_t)slot].id.c_str() : "-", shipDockedStation(lv).c_str());
          }
          got = true; return true;
        });
        pump(g, 5, [&] { return got.load(); });
      }
      check(host == 4, "the guest's fit is done on the host: the ship " + std::to_string(host.load()) + " modules long" + why);
      check(fitted, "the guest's game has the new assembly, and the part has left their bags");
      // and off again: back in their bags
      ShipAssembly B; shipAssemblyOf(*g.lv, B);
      int idx = -1; for (size_t i = 0; i < B.spine.size(); i++) if (B.spine[i].def && B.spine[i].def->key == "hab_portal" && i != 1) idx = (int)i;
      if (idx < 0) for (size_t i = 0; i < B.spine.size(); i++) if (B.spine[i].def && B.spine[i].def->key == "hab_portal") idx = (int)i;
      shipBuilderRemoveOrSend(*g.lv, *g.me, true, idx);
      const bool back = pump(g, 20, [&] { return spineOf(*g.lv) == 3 && partSlot(*g.me, "hab_portal") >= 0; });
      check(back, "taken off by the guest: the ship three modules long again, the hab back in their bags");
    }
    // the ship's hold with a guest aboard (sim/ship_hold.h): the host stows, the guest sees it; the guest takes it out and
    // stows something of their own, slot by slot to the host; a stale change of theirs refused
    {
      std::atomic<bool> ok{false};
      onServer([&](Level& lv) { lv.info.data["ship"]["level"] = 8; shipHoldPut(lv, ItemStack("iron_ingot", 30)); ok = shipHoldCount(lv, "iron_ingot") == 30; return true; });
      onServer([&](Level& lv) { auto* h = dynamic_cast<net::ServerHost*>(lv.net.get()); return h && h->teleport(g.name, vec3(0.5f, (float)dimBase(DIM_OVERWORLD) + 170, 0.5f), REALM_SHIP); });
      const bool sees = pump(g, 30, [&] { return ok && g.me->realm == REALM_SHIP && shipHoldCount(*g.lv, "iron_ingot") == 30; });
      check(sees, "the host stows 30 iron in the hold: the guest's game has it");
      int seen = -1; for (int i = 0; i < 20 && seen != REALM_SHIP; i++) { std::atomic<int> r{-1}; onServer([&](Level& lv) { for (auto& e : lv.entities()) if (e->isPlayer() && static_cast<Player*>(e.get())->name == g.name) r = e->realm; return true; }); pump(g, 2, [&] { return r != -1; }); seen = r; }
      if (sees) {
        json before = shipHoldItems(*g.lv), after = before;
        int iron = -1; for (size_t i = 0; i < after.size(); i++) if (!after[i].is_null() && ItemStack::fromJson(after[i]).id == "iron_ingot") iron = (int)i;
        after[(size_t)iron] = nullptr; after[(size_t)iron + 1] = ItemStack("ship_scrap", 4).toJson();
        shipHoldChanged(*g.lv, *g.me, before, after);
        std::atomic<int> hostIron{-1}, hostScrap{-1};
        pump(g, 20, [&] {
          onServer([&](Level& lv) { hostIron = shipHoldCount(lv, "iron_ingot"); hostScrap = shipHoldCount(lv, "ship_scrap"); return true; });
          pump(g, 0.3, [] { return false; });
          return hostIron == 0 && hostScrap == 4;
        });
        check(hostIron == 0 && hostScrap == 4, "the guest takes the iron out and stows 4 scrap: done on the host (iron " + std::to_string(hostIron.load()) + ", scrap " + std::to_string(hostScrap.load()) + ")");
        check(pump(g, 20, [&] { return shipHoldCount(*g.lv, "ship_scrap") == 4 && shipHoldCount(*g.lv, "iron_ingot") == 0; }), "and their game has the hold as the host has it");
        json stale = after; stale[(size_t)iron] = ItemStack("diamond", 5).toJson();
        json staleBefore = before;   // (what they saw before: the iron, gone now)
        staleBefore[(size_t)iron] = before[(size_t)iron];
        shipHoldChanged(*g.lv, *g.me, before, stale);
        pump(g, 4, [] { return false; });
        std::atomic<int> dia{-1}; onServer([&](Level& lv) { dia = shipHoldCount(lv, "diamond"); return true; });
        pump(g, 5, [&] { return dia >= 0; });
        check(dia == 0, "a change made on a slot that has changed since is refused (no diamonds from nowhere)");
        // a thing put on a locker's shelf by hand (sim/chest_work.h: one slot, sim/ship_hold.h shipHoldSetSlot)
        const json& gh = shipHoldItems(*g.lv); int free = -1; for (size_t i = 0; i < gh.size() && free < 0; i++) if (gh[i].is_null()) free = (int)i;
        shipHoldSetSlot(*g.lv, *g.me, free, ItemStack("copper_ingot", 3));
        std::atomic<int> cu{-1};
        pump(g, 15, [&] { onServer([&](Level& lv) { cu = shipHoldCount(lv, "copper_ingot"); return true; }); pump(g, 0.3, [] { return false; }); return cu == 3; });
        check(cu == 3, "a guest's copper put on a locker's shelf by hand: in the host's hold");
      }
    }
  }
  if (in) {
    printf("-- free flight with a guest aboard (sim/ship_fly.h)\n");
    // the host flies the ship down to home's ground: the guest's game sees it in the air and moving
    std::atomic<bool> set{false};
    onServer([&](Level& lv) { shipDebugRepair(lv, nullptr, 8); shipDebugFuel(lv, 30); set = shipFlightTouchdown(lv, "home", 0, 0, false); return true; });
    pump(g, 10, [&] { return set.load(); });
    glm::dvec3 first(1e9);
    const bool moving = pump(g, 40, [&] {
      const ShipPose& s = shipPoseOf(*g.lv);
      if (s.mode != FlyMode::Air && s.mode != FlyMode::Landed) return false;
      if (first.x > 1e8) first = s.p;
      return s.mode == FlyMode::Landed || glm::distance(first, s.p) > 1.0;
    });
    check(set && moving, "the host sets the ship coming down over home: the guest's game has it in the air, moving (" + std::string(flyModeName(shipPoseOf(*g.lv).mode)) + ")");
    // the guest at the helm (sat there on the host) pushes the throttle in space: the host's ship flies, the guest sees it
    std::atomic<bool> seated{false};
    onServer([&](Level& lv) {
      shipFlightToOrbit(lv); shipFlightSpace(lv);
      Player* gp = nullptr; for (auto& e : lv.entities()) if (e->isPlayer() && static_cast<Player*>(e.get())->name == g.name) gp = static_cast<Player*>(e.get());
      if (!gp) return true;
      const ShipLayout& Ly = shipLayoutOf(lv); World& sw = lv.world(REALM_SHIP); const int base = dimBase(DIM_OVERWORLD);
      for (int y = Ly.lo.y; y <= Ly.hi.y; y++) for (int z = Ly.lo.z; z <= Ly.hi.z; z++) for (int x = Ly.lo.x; x <= Ly.hi.x; x++)
        if (!seated && reg().block(sw.getBlock(x, base + y, z)).has("helm")) {
          auto se = createEntity("seat"); se->realm = REALM_SHIP; se->pos = vec3(x + 0.5f, base + y + 0.5f, z + 0.5f);
          se->data = {{"bx", x}, {"by", base + y}, {"bz", z}, {"block", reg().block(sw.getBlock(x, base + y, z)).key}, {"rider", gp->id}};
          Entity* e = lv.spawn(std::move(se)); gp->riding = e->id; gp->realm = REALM_SHIP; seated = atHelm(lv, *gp);
        }
      return true;
    });
    pump(g, 10, [&] { return seated.load(); });
    float seen = 0;
    const bool flew = pump(g, 20, [&] {
      contentAction(*g.lv, *g.me, "helm", json{{"t", 1.0}, {"b", 0.0}, {"r", 0.0}, {"u", 0.0}, {"d", 0.0}, {"bo", false}, {"pu", false}, {"l", false}, {"ay", 0.0}, {"ap", 0.0}});
      const ShipPose& s = shipPoseOf(*g.lv); seen = s.speed;
      return s.mode == FlyMode::Space && s.speed > 20;
    });
    check(seated && flew, "a guest at the helm pushes the throttle: the host flies the ship, the guest sees it go (" + std::to_string((int)seen) + " b/s)");
    // her fight: a raid dropped on her shows on the guest's game, raiders and all; the guest at the helm fires, the host's
    // cannon fires and the guest sees the bolts go
    std::atomic<bool> raid{false};
    onServer([&](Level& lv) { raid = pirateRaidStart(lv, 2); return true; });
    pump(g, 10, [&] { return raid.load(); });
    const bool seenRaiders = pump(g, 20, [&] { return shipCombatOf(*g.lv).ships.size() >= 2; });
    check(raid && seenRaiders, "a raid dropped on her: the guest's game has the raiders round the ship (" + std::to_string(shipCombatOf(*g.lv).ships.size()) + ")");
    size_t bolts = 0; int fired = 0;
    const bool shot = pump(g, 20, [&] {
      contentAction(*g.lv, *g.me, "helm", json{{"t", 0.0}, {"b", 0.0}, {"r", 0.0}, {"u", 0.0}, {"d", 0.0}, {"bo", false}, {"pu", false}, {"l", false}, {"fi", true}, {"pd", true}, {"ay", 0.0}, {"ap", 0.0}});
      const CombatState& C = shipCombatOf(*g.lv); fired = C.fired;
      for (const Bolt& b : C.bolts) bolts += b.mine;
      return C.fired > 4 && bolts > 0;
    });
    check(shot, "the guest at the helm fires: the host's cannon fires and the guest sees her bolts (" + std::to_string(fired) + " fired)");
  }
  srv.stop();
  printf("\n%d passed, %d failed\n", passes, fails);
  return fails ? 1 : 0;
}
