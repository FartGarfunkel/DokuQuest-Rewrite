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
#include "sim/ship_workshop.h"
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
  }
  srv.stop();
  printf("\n%d passed, %d failed\n", passes, fails);
  return fails ? 1 : 0;
}
