// tools/test_net_realms.cpp — everyone anywhere at once (docs/superpowers/specs/2026-12-01-universe-design.md, step 1):
// realm ids are 32 bits wide all the way through the network. First the guest's chunk keys on their own (every realm id
// round-trips, far worlds and the main world never share a key), then a dedicated server with two guests in different
// realms at the same coordinates: the first far world (32, which once shared the main world's keys) and the main world,
// then two realms past 1000 the test makes (1000 and 1016, which once shared one key). Each guest sees only its own
// realm's blocks and things, no chunk of one realm reaches the other, and coming back home brings what changed there.
//   test_net_realms [--userdir DIR] [--port N]       exit code 0 = everything passed
#include "core/init.h"
#include "test_ports.h"
#include "server/server.h"
#include "net/client.h"
#include "net/server_host.h"
#include "sim/level.h"
#include "sim/way_net.h"
#include "sim/portals.h"
#include "sim/content.h"
#include <atomic>
#include <cstdio>
#include <functional>
#include <mutex>
#include <set>
#include <thread>

using namespace dq;

static int fails = 0, passes = 0;
static void check(bool ok, const std::string& what) {
  printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
  (ok ? passes : fails)++;
}

// ---- the chunk keys on their own ----
static void chunkKeys() {
  const int realms[] = {0, 4, 32, 1000, 1016, 1000000, 2147483647};
  const int dims[] = {0, 2, 9};
  const int coords[][2] = {{0, 0}, {-1, -1}, {5, -7}, {-5, 7}, {123456, -98765}, {-134217728, 134217727}};
  struct In { int r, d, cx, cz; };
  std::vector<In> all;
  std::vector<decltype(net::packChunkKey(0, 0, 0, 0))> keys;
  int roundTrips = 0, total = 0;
  std::string firstBad;
  for (int r : realms) for (int d : dims) for (auto& c : coords) {
    auto k = net::packChunkKey(r, d, c[0], c[1]);
    int r2 = -1, d2 = -1, cx2 = 0, cz2 = 0;
    net::unpackChunkKey(k, r2, d2, cx2, cz2);
    total++;
    if (r2 == r && d2 == d && cx2 == c[0] && cz2 == c[1]) roundTrips++;
    else if (firstBad.empty()) firstBad = strFormat(" (realm %d dim %d %d,%d came back as realm %d dim %d %d,%d)", r, d, c[0], c[1], r2, d2, cx2, cz2);
    all.push_back({r, d, c[0], c[1]});
    keys.push_back(k);
  }
  check(roundTrips == total, strFormat("a chunk key gives back its realm, band and place: %d of %d", roundTrips, total) + firstBad);
  int same = 0;
  for (size_t i = 0; i < keys.size(); i++) for (size_t j = i + 1; j < keys.size(); j++) if (keys[i] == keys[j]) same++;
  check(same == 0, strFormat("no two chunks of different realms or places share a key (%d pairs did)", same));
  check(!(net::packChunkKey(32, 2, 3, -4) == net::packChunkKey(0, 2, 3, -4)), "the first far world (realm 32) and the main world never share a chunk key");
  check(!(net::packChunkKey(1000, 2, 0, 0) == net::packChunkKey(1016, 2, 0, 0)), "realms 1000 and 1016 never share a chunk key");
}

// ---- a guest ----
struct Client {
  std::string name;
  EventBus bus;
  std::unique_ptr<Level> lv;
  std::shared_ptr<net::NetClient> nc;
  Player* me = nullptr;
  LevelFx fx;
  std::string err;
  // joining: the others already in go on meanwhile, or their links go quiet and the host lets them go
  bool join(const std::string& addr, ThreadPool* pool, const std::vector<Client*>& others = {}) {
    nc = std::make_shared<net::NetClient>();
    net::JoinOptions o; o.address = addr; o.name = name; o.viewDistance = 3; o.timeout = 30; o.quiet = 90;   // (a busy PC: the host's first start-up can be slow)
    bool ok = nc->begin(o);
    while (ok) {
      const auto st = nc->poll();
      if (st == net::NetClient::State::Ready) break;
      if (st != net::NetClient::State::Connecting && st != net::NetClient::State::Joining) ok = false;
      for (Client* c : others) c->step(1.0 / 30);
      std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    if (!ok) { err = nc->error(); nc.reset(); return false; }
    const double t0 = nowSeconds();
    fs::path dir = userSub("cache") / "test-realms" / name;
    std::error_code ec; fs::remove_all(dir, ec); fs::create_directories(dir, ec);
    lv = std::make_unique<Level>(nc->levelInfo(), dir, pool, &bus);
    nc->attach(*lv);
    lv->net = nc;
    lv->fx = &fx;
    auto p = std::make_unique<Player>();
    p->load(nc->playerRecord()); p->name = name;
    me = static_cast<Player*>(lv->spawn(std::move(p)));
    me->flying = true;   // (a creative world: they hang where they're put while the land comes)
    if (nowSeconds() - t0 > 2) printf("  (%s's level took %.1f s to make)\n", name.c_str(), nowSeconds() - t0);
    return true;
  }
  void step(double dt) {
    if (!lv) return;
    me->flying = true; me->vel = vec3(0);
    const double t0 = nowSeconds();
    lv->net->update(*lv, dt);
    const double t1 = nowSeconds();
    lv->tick(dt);
    const double t2 = nowSeconds();
    lv->world(me->realm).stream({{me->pos, 4, false}}, 4);   // (like the game: only the land you're in, as far as the host sends it)
    const double t3 = nowSeconds();
    if (t3 - t0 > 2) printf("  (%s's game took %.1f s for a step: net %.1f, tick %.1f, land %.1f)\n", name.c_str(), t3 - t0, t1 - t0, t2 - t1, t3 - t2);
  }
  // a thing the host made for the test, by its tag (any realm the copy has it in)
  Entity* marker(const std::string& tag) {
    for (auto& e : lv->entities()) if (!e->removed && e->ghost && e->type == "realm_marker" && e->data.is_object() && e->data.value("tag", std::string()) == tag) return e.get();
    return nullptr;
  }
  Entity* ghostPlayer(const std::string& who) {
    for (auto& e : lv->entities()) if (!e->removed && e->ghost && e->isPlayer() && static_cast<Player*>(e.get())->name == who) return e.get();
    return nullptr;
  }
  BlockId blockIn(int realm, ivec3 c) {
    World* w = lv->worldIfOpen(realm);
    return w && w->isLoaded(c.x, c.y, c.z) ? w->getBlock(c.x, c.y, c.z) : AIR;
  }
  bool loadedIn(int realm, ivec3 c) { World* w = lv->worldIfOpen(realm); return w && w->isLoaded(c.x, c.y, c.z); }
};

// the chunks the host sent a game: records (a changed chunk) and checksums (one its game makes from the seed)
static u64 got(const Client& c) { return c.nc ? c.nc->stats.records + c.nc->stats.sumsIn : 0; }
static std::string gotSince(const Client& c, u64 gotWas, u64 comparedWas) {
  if (!c.nc) return "-";
  return strFormat("%llu (%llu records and checksums in all, %llu checksums compared)", (unsigned long long)(got(c) - gotWas),
                   (unsigned long long)got(c), (unsigned long long)(c.nc->stats.sums - comparedWas));
}

static std::vector<Client*> g_clients;
template <class F> static bool pump(double seconds, F done) {
  double t0 = nowSeconds();
  while (nowSeconds() - t0 < seconds) {
    for (auto* c : g_clients) c->step(1.0 / 30);
    if (done()) return true;
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  return done();
}

// work for the server's own thread: a task stays queued until it says it's done
static std::mutex g_mx;
static std::vector<std::function<bool(Level&)>> g_tasks;
static void onServer(std::function<bool(Level&)> f) { std::lock_guard<std::mutex> lk(g_mx); g_tasks.push_back(std::move(f)); }
static bool serverIdle(double secs) { return pump(secs, [] { std::lock_guard<std::mutex> lk(g_mx); return g_tasks.empty(); }); }

// the host marks a realm: a block at `cell` (once that chunk is loaded there) and a thing tagged `tag` beside it
static void markRealm(int realm, ivec3 cell, const char* block, const std::string& tag) {
  onServer([=](Level& lv) {
    World& w = lv.world(realm);
    if (!w.isLoaded(cell.x, cell.y, cell.z)) return false;
    w.setBlock(cell.x, cell.y, cell.z, reg().blockId(block), 0, SetFlags::Urgent);
    auto e = createEntity("realm_marker");
    e->realm = realm; e->pos = vec3(cell) + vec3(3.5f, 0, 3.5f); e->data = json{{"tag", tag}};
    lv.spawn(std::move(e));
    return true;
  });
}
static void teleport(const std::string& who, int realm, vec3 to) {
  onServer([=](Level& lv) {
    auto* h = dynamic_cast<net::ServerHost*>(lv.net.get());
    return h && h->teleport(who, to, realm);
  });
}
// what the host has loaded round a place in a realm (opened there or not)
static std::atomic<int> g_hostLoaded{0};
static void probeHost(int realm, ivec3 at) {
  g_hostLoaded = 0;
  onServer([=](Level& lv) {
    World* w = lv.worldIfOpen(realm);
    g_hostLoaded = w && w->isLoaded(at.x, at.y, at.z) ? 1 : 0;
    return true;
  });
}

int main(int argc, char** argv) {
  setvbuf(stdout, nullptr, _IOLBF, 0);
  std::string ud = "/tmp/dq-test-net-realms";
  int port = -1;   // (--port N, else a block of free ports of this run's own: tools/test_ports.h)
  for (int i = 1; i < argc; i++) {
    std::string a = argv[i];
    if (a == "--userdir" && i + 1 < argc) ud = argv[++i];
    else if (a == "--port" && i + 1 < argc) port = std::atoi(argv[++i]);
  }
  if (port < 0) port = dq_test::freePortBlock(1, 25640);
  printf("(ports from %d)\n", port);
  chunkKeys();

  std::error_code ec;
  fs::remove_all(ud, ec);
  CoreOptions co; co.server = true; co.userDirOverride = ud;
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }
  ThreadPool pool(2);

  ServerConfig cfg; cfg.world = "RealmsTest"; cfg.seed = "many places"; cfg.port = port; cfg.viewDistance = 3; cfg.upnp = false; cfg.lan = false;
  cfg.plugins = false; cfg.shipStart = false; cfg.mode = "creative"; cfg.motd = "";
  DedicatedServer srv(cfg);
  srv.onTick = [](Level& lv) {
    if (!lv.info.rules.is_object()) lv.info.rules = json::object();
    lv.info.rules["mobSpawning"] = false;   // (only the test's own things about)
    lv.info.rules["portalsTakeEveryone"] = false;
    std::vector<std::function<bool(Level&)>> todo;
    { std::lock_guard<std::mutex> lk(g_mx); todo.swap(g_tasks); }
    std::vector<std::function<bool(Level&)>> keep;
    for (auto& f : todo) if (!f(lv)) keep.push_back(std::move(f));
    std::lock_guard<std::mutex> lk(g_mx);
    g_tasks.insert(g_tasks.begin(), keep.begin(), keep.end());
  };
  std::string err;
  const bool started = srv.start(&err);
  check(started, "the server starts " + err);
  if (!started) return 1;
  { const double t0 = nowSeconds(); while (nowSeconds() - t0 < 90 && srv.status().tps <= 0) std::this_thread::sleep_for(std::chrono::milliseconds(100)); }   // (its first ticks: it's warmed up)
  const std::string addr = "127.0.0.1:" + std::to_string(port);

  Client A, B; A.name = "Alice"; B.name = "Bob";
  check(A.join(addr, &pool), "Alice joins " + A.err);
  g_clients = {&A};
  pump(0.5, [] { return false; });
  check(B.join(addr, &pool, {&A}), "Bob joins " + B.err);
  g_clients = {&A, &B};
  if (!A.lv || !B.lv) { srv.stop(); printf("\n%d passed, %d failed\n", passes, fails); return 1; }
  check(pump(30, [&] { return A.ghostPlayer("Bob") && B.ghostPlayer("Alice"); }), "both start in the main world and see each other");

  // everyone high over the same place (the same chunk coordinates in every realm: where keys once collided)
  const int Y = dimBase(DIM_OVERWORLD) + 228;
  const vec3 at(ifloor(B.me->pos.x) + 0.5f, (float)Y, ifloor(B.me->pos.z) + 0.5f);
  const ivec3 cell(ifloor(at.x) + 2, Y + 3, ifloor(at.z) + 2);
  const BlockId gold = reg().blockId("gold_block"), diamond = reg().blockId("diamond_block");
  check(gold && diamond && gold != diamond, "the test's marker blocks exist");

  // ---- the first far world (32) and the main world (0) at once ----
  // Bob goes up in the main world (the host moves him); Alice walks into the first far world herself (her game says so)
  teleport("Bob", REALM_MAIN, at);
  serverIdle(20);
  pump(1.5, [] { return false; });
  const u64 aComparedBefore = A.nc->stats.sums, aGotBefore = got(A);
  A.me->realm = 32; A.me->pos = A.me->prevPos = at; A.me->vel = vec3(0);
  check(pump(30, [&] { return A.loadedIn(32, cell) && B.loadedIn(REALM_MAIN, cell); }), "Alice's game makes the far world round her; Bob's the main world round him");
  check(pump(30, [&] { probeHost(32, cell); serverIdle(5); return g_hostLoaded == 1; }), "the host keeps the far world loaded round Alice (nobody else is there)");
  markRealm(32, cell, "gold_block", "far32");
  markRealm(REALM_MAIN, cell, "diamond_block", "main0");
  serverIdle(30);
  check(pump(30, [&] { return A.blockIn(32, cell) == gold; }), "Alice sees the host's change in the far world");
  check(pump(30, [&] { return B.blockIn(REALM_MAIN, cell) == diamond; }), "Bob sees the host's change in the main world");
  check(pump(30, [&] { return A.marker("far32") && B.marker("main0"); }), "each sees the thing the host put in their own realm");
  pump(2, [] { return false; });
  check(!A.marker("main0") && !B.marker("far32"), "neither sees the thing put in the other's realm");
  check(!A.ghostPlayer("Bob") && !B.ghostPlayer("Alice"), "neither sees the other: they're in different realms");
  check(A.blockIn(REALM_MAIN, cell) != diamond, std::string("the main world's change isn't sent to Alice while she's away (her copy of that chunk ") + (A.loadedIn(REALM_MAIN, cell) ? "still loaded)" : "not loaded)"));
  check(B.lv->worldIfOpen(32) == nullptr, "nothing of the far world reached Bob (his game never opened it)");
  for (Client* c : {&A, &B}) {
    int wrong = 0; for (auto& e : c->lv->entities()) if (!e->removed && e->ghost && e->realm != c->me->realm) wrong++;
    check(wrong == 0, c->name + ": every copy of the host's things is in their own realm");
  }
  // the far world's chunks: sent, as records or checksums (its chunks queued while the realm wasn't open on the host yet were
  // once dropped), and each checksum compared with Alice's far-world chunk, not her main-world one at the same place (once
  // one key between them: a far world's checksum against the main world's chunk is a mismatch)
  check(pump(30, [&] { return A.nc->stats.sums >= aComparedBefore + 1; }), "the host's checksums of the far world reach Alice and are compared with her far-world chunks: " + gotSince(A, aGotBefore, aComparedBefore));
  check(A.nc->stats.mismatches == 0 && B.nc->stats.mismatches == 0, strFormat("the chunks each game made match the host's for that realm (mismatches: Alice %llu, Bob %llu; waiting %zu, %zu)",
        (unsigned long long)A.nc->stats.mismatches, (unsigned long long)B.nc->stats.mismatches, A.nc->sumsWaiting(), B.nc->sumsWaiting()));

  // ---- two realms past 1000, at once (1000 and 1016: one key between them once) ----
  const int R1 = 1000, R2 = 1016;
  const u64 aCmp = A.nc->stats.sums, bCmp = B.nc->stats.sums, aGot = got(A), bGot = got(B);
  teleport("Alice", R1, at);
  teleport("Bob", R2, at);
  serverIdle(20);
  check(pump(30, [&] { return A.me->realm == R1 && B.me->realm == R2; }), "the host moves Alice to realm 1000 and Bob to realm 1016");
  check(pump(40, [&] { return A.loadedIn(R1, cell) && B.loadedIn(R2, cell); }), "each game makes its new realm round them");
  check(pump(30, [&] { probeHost(R1, cell); serverIdle(5); const bool a = g_hostLoaded == 1; probeHost(R2, cell); serverIdle(5); return a && g_hostLoaded == 1; }),
        "the host has both new realms open and loaded round their players at once");
  markRealm(R1, cell, "gold_block", "r1000");
  markRealm(R2, cell, "diamond_block", "r1016");
  serverIdle(30);
  check(pump(30, [&] { return A.blockIn(R1, cell) == gold; }), "Alice sees the host's change in realm 1000");
  check(pump(30, [&] { return B.blockIn(R2, cell) == diamond; }), "Bob sees the host's change in realm 1016");
  check(pump(30, [&] { return A.marker("r1000") && B.marker("r1016"); }), "each sees the thing put in their own realm past 1000");
  pump(2, [] { return false; });
  check(!A.marker("r1016") && !B.marker("r1000"), "neither sees the thing put in the other's realm past 1000");
  check(!A.marker("far32") && !A.marker("main0") && !B.marker("main0"), "the things left behind in other realms are gone from their games");
  check(A.lv->worldIfOpen(R2) == nullptr && B.lv->worldIfOpen(R1) == nullptr, "no chunk of realm 1000 reached Bob, none of realm 1016 Alice");
  check(pump(30, [&] { return A.nc->stats.sums >= aCmp + 1 && B.nc->stats.sums >= bCmp + 1; }), "realms past 1000: their checksums reach each and are compared with that realm's chunks: Alice " + gotSince(A, aGot, aCmp) + ", Bob " + gotSince(B, bGot, bCmp));
  check(A.nc->stats.mismatches == 0 && B.nc->stats.mismatches == 0, strFormat("realms past 1000: each checked against the right realm's chunk (mismatches %llu/%llu, waiting %zu/%zu)",
        (unsigned long long)A.nc->stats.mismatches, (unsigned long long)B.nc->stats.mismatches, A.nc->sumsWaiting(), B.nc->sumsWaiting()));

  // ---- home again: what changed in the main world while Alice was away is there when she comes back ----
  teleport("Alice", REALM_MAIN, at);
  serverIdle(20);
  check(pump(40, [&] { return A.me->realm == REALM_MAIN && A.blockIn(REALM_MAIN, cell) == diamond; }), "back in the main world, Alice sees what the host changed there while she was away");
  check(pump(30, [&] { return A.marker("main0") != nullptr; }), "and the thing the host left there");
  check(!A.marker("r1000"), "realm 1000's thing went when she left it");

  // ---- a waystone's gate (sim/way_net.h): Bob, a guest in the main world, opens the gate of a stone by him onto a stone
  // in the first far world where Alice now is, sees it open in his own game with the far side's land and stone sent to
  // him, walks through, and is there with her ----
  {
    teleport("Alice", 32, at + vec3(6, 0, 0));
    teleport("Bob", REALM_MAIN, at);
    serverIdle(20);
    check(pump(40, [&] { return A.me->realm == 32 && B.me->realm == REALM_MAIN && B.loadedIn(REALM_MAIN, cell); }), "Alice in the far world, Bob in the main world");
    const ivec3 hs(ifloor(at.x) - 3, Y, ifloor(at.z)), fs(ifloor(at.x) + 2, Y, ifloor(at.z) - 3);
    std::string hid, fid;
    std::atomic<int> placed{0};
    auto stone = [&](int realm, ivec3 at3, std::string* id) {
      onServer([=, &placed](Level& lv) {
        World& w = lv.world(realm);
        if (!w.isLoaded(at3.x, at3.y, at3.z)) return false;
        for (int dz = -4; dz <= 4; dz++) for (int dx = -4; dx <= 4; dx++) w.setBlock(at3.x + dx, at3.y - 1, at3.z + dz, reg().blockId("stone"), 0, SetFlags::Urgent);
        w.setBlock(at3.x, at3.y, at3.z, reg().blockId("waystone"), 0, SetFlags::Urgent);
        w.setBlock(at3.x, at3.y + 1, at3.z, reg().blockId("waystone_upper"), 0, SetFlags::Urgent);
        WayStone s; s.id = wayStoneId(realm, at3); s.realm = realm; s.pos = at3; s.facing = 0; s.place = wayPlaceOfRealm(lv, realm); s.kind = "built";
        s.name = realm == REALM_MAIN ? "Home Stone" : "Far Stone";
        wayFitGate(w, s);
        wayRegister(lv, s);
        placed++;
        return true;
      });
      *id = wayStoneId(realm, at3);
    };
    stone(REALM_MAIN, hs, &hid);
    stone(32, fs, &fid);
    serverIdle(30);
    check(placed == 2, "the host sets a waystone down by each of them");
    // Bob stands by the home stone and touches its holo: his game asks the host
    B.me->pos = vec3(hs) + vec3(0.5f, 0, 2.2f);
    pump(1.0, [] { return false; });
    wayOpenOrSend(*B.lv, *B.me, hid, fid);
    check(pump(30, [&] { const json& G = B.lv->info.data.value("wayGates", json::object()); return G.contains(hid) && G[hid].value("b", std::string()) == fid; }),
          "Bob's ask reaches the host: the gate opens, and its record comes back to his game");
    PortalSystem* ps = portalSystem(*B.lv);
    const PortalWindow* win = nullptr;
    check(pump(10, [&] { win = nullptr; if (ps) for (auto& w : ps->windows(REALM_MAIN)) if (w.key == "rift:way:" + hid + ">") win = &w; return win != nullptr; }),
          "in his game a true portal stands beside the home stone");
    if (win && ps) {
      const PortalWindow w0 = *win;
      const PortalDest d = ps->dest(w0);
      // the far side as his game draws it: the host sends him the land round the far gate (its stone in it)
      const ivec3 farCell(ifloor(d.c.x), ifloor(d.y0), ifloor(d.c.z));
      check(d.linked && d.realm == 32, "it looks out of the far world");
      check(pump(40, [&] { B.lv->world(32).stream({{vec3(d.c), 2, false}}, 4); return B.blockIn(32, fs) == reg().blockId("waystone"); }),
            "the host sends Bob the far side's land round its gate, the far stone in it, while he stands by the window");
      check(pump(20, [&] { B.lv->world(32).stream({{vec3(d.c), 2, false}}, 4); return ps->dest(w0).ready && B.loadedIn(32, farCell); }), "the window is live in his game");
      // and walks through
      const vec3 n = w0.n;
      B.me->flying = false;
      B.me->pos = vec3(w0.c.x, (float)w0.y0, w0.c.z) + n * 1.2f; ps->track(*B.me, 0.5, true); ps->track(*B.me, 0.5, true);
      B.me->pos = vec3(w0.c.x, (float)w0.y0, w0.c.z) - n * 0.3f;
      const bool crossed = ps->track(*B.me, 0.05, true);
      check(crossed && B.me->realm == 32, "Bob walks through: in the far world in his game");
      std::atomic<int> hostRealm{-1};
      check(pump(30, [&] {
        onServer([&](Level& lv) { for (Player* q : levelPlayers(lv, true)) if (q->name == "Bob") hostRealm = q->realm; return true; });
        serverIdle(2);
        return hostRealm == 32;
      }), "the host has him in the far world too");
      check(pump(30, [&] { return B.ghostPlayer("Alice") != nullptr && A.ghostPlayer("Bob") != nullptr; }), "and there Bob and Alice see each other");
    }
  }

  { auto st = srv.status(); printf("(the server ran at %.0f ticks/s, %.1f ms a tick)\n", st.tps, st.mspt); }
  for (Client* c : {&A, &B}) { if (c->nc) c->nc->close(); c->lv.reset(); }
  srv.stop();
  printf("\n%d passed, %d failed\n", passes, fails);
  return fails ? 1 : 0;
}
