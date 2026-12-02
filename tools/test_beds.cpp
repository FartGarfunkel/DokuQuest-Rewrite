// tools/test_beds.cpp — a bed anywhere (sim/beds.h; the owner: "we should be able to sleep anywhere and set our spawn
// anywhere, like our ships or any planet we are on"). Beds and bunks are two blocks long. A bed works in every realm — the
// home world, its Ember Depths, the ship, the Moon, a station, the pocket: used by day it sets your spawn there; by night
// (the place's own night under its own sun, the home world's hours where there's no sky of your own) you lie down and the
// night passes to the morning where you lie. Dying brings you back to that bed: aboard the ship wherever it has flown and
// wherever the builder moved the bed's row, on the Moon from the home world. The spawn is kept through a save and a
// reload. And a guest's bed aboard the host's ship: the host keeps it, gives it back when they join again, and they wake
// there after dying. Headless (the sim and the network, no GL).
//   test_beds [--userdir DIR] [--port N]       exit code 0 = everything passed
#include "core/init.h"
#include "core/registry.h"
#include "sim/beds.h"
#include "sim/blockfx.h"
#include "sim/combat.h"
#include "sim/controller.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/rules.h"
#include "sim/ship.h"
#include "gen/space_bodies.h"
#include "server/server.h"
#include "net/client.h"
#include "net/server_host.h"
#include "world/dims.h"
#include "world/dirs.h"
#include <cstdio>
#include <atomic>
#include <functional>
#include <mutex>
#include <thread>

using namespace dq;
namespace dq { bool sleepingBagSleep(Level& lv, Player& p, int x, int y, int z); }   // (sim/camping.h: its header and the controller's clash)

static int fails = 0, passes = 0;
static void check(bool ok, const std::string& what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str()); (ok ? passes : fails)++; }
static EventBus bus;
static Level* L; static Player* P;

// the land round a place in a realm, loaded
static World& loaded(int realm, ivec3 at) {
  World& w = L->world(realm);
  const double t0 = nowSeconds();
  while (nowSeconds() - t0 < 60 && !w.isLoaded(at.x, at.y, at.z)) {
    w.stream({{vec3(at), 2, false}}, 20);
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
  }
  return w;
}
// a room: a stone floor under `at`, air over it
static void room(World& w, ivec3 at) {
  const BlockId stone = reg().blockId("stone");
  for (int x = at.x - 4; x <= at.x + 4; x++) for (int z = at.z - 4; z <= at.z + 4; z++) {
    w.setBlock(x, at.y - 1, z, stone);
    for (int y = at.y; y <= at.y + 3; y++) w.setBlock(x, y, z, AIR);
  }
}
// a bed set down the way a player does (looking along +z... whatever way they face): its foot at `at`
static bool layBed(PlayerController& pc, World& w, const char* key, ivec3 at, int* cells = nullptr) {
  const BlockId id = reg().blockId(key);
  RayHit hit; hit.hit = true; hit.block = at - ivec3(0, 1, 0); hit.normal = ivec3(0, 1, 0); hit.id = w.getBlock(at.x, at.y - 1, at.z); hit.dist = 2;
  Placement pl;
  if (!id || !pc.placement(hit, id, pl)) return false;
  w.setBlock(pl.x, pl.y, pl.z, id, pl.meta);
  for (const auto& a : pl.also) w.setBlock(a[0], a[1], a[2], (BlockId)a[3], (u8)a[4]);
  if (cells) *cells = 1 + (int)pl.also.size();
  return pl.x == at.x && pl.y == at.y && pl.z == at.z;
}
// the clock moved on till `want` holds where the bed is (at most `days` days)
static bool clockTill(int realm, bool night, double days = 10) {
  for (int i = 0; i < (int)(days * DAY_LEN / 10); i++) {
    if (bedNightAt(*L, realm) == night) return true;
    L->info.time += 10;
    while (L->info.time >= DAY_LEN) { L->info.time -= DAY_LEN; L->info.day++; }
  }
  return bedNightAt(*L, realm) == night;
}
static void sleepTicks(double secs) { for (double t = 0; t < secs; t += TICK_DT) tickSleep(*L, TICK_DT); }
static void die() { P->hp = 0; DamageSource s; s.type = "attack"; playerDie(*L, *P, s); }
static double clockNow() { return (double)L->info.day * DAY_LEN + L->info.time; }

struct Place { const char* name; int realm; int dim; ivec3 at; };

// ---------------------------------------------------------------- multiplayer: a guest's bed aboard the host's ship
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
    fs::path dir = userSub("cache") / "test-beds" / name;
    std::error_code ec; fs::remove_all(dir, ec); fs::create_directories(dir, ec);
    lv = std::make_unique<Level>(nc->levelInfo(), dir, pool, &bus);
    nc->attach(*lv); lv->net = nc; lv->fx = &fx;
    auto p = std::make_unique<Player>(); p->load(nc->playerRecord()); p->name = name;
    me = static_cast<Player*>(lv->spawn(std::move(p)));
    return true;
  }
  void step(double dt) { if (!lv) return; lv->net->update(*lv, dt); lv->tick(dt); lv->world(me->realm).stream({{me->pos, 3, false}}, 4); }
  void leave() { if (nc) { nc->close(); for (int i = 0; i < 30; i++) { nc->poll(); std::this_thread::sleep_for(std::chrono::milliseconds(10)); } } me = nullptr; lv.reset(); nc.reset(); }
};
template <class F> static bool pump(Guest& g, double seconds, F done) {
  const double t0 = nowSeconds();
  while (nowSeconds() - t0 < seconds) { g.step(1.0 / 30); if (done()) return true; std::this_thread::sleep_for(std::chrono::milliseconds(10)); }
  return done();
}

static void multiplayer(ThreadPool& pool, int port) {
  printf("-- multiplayer: a guest's bed aboard the host's ship\n");
  ServerConfig cfg; cfg.world = "BedsNet"; cfg.seed = "beds"; cfg.port = port; cfg.viewDistance = 3; cfg.upnp = false; cfg.lan = false;
  cfg.plugins = false; cfg.shipStart = false; cfg.mode = "creative"; cfg.motd = "";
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
  const std::string addr = "127.0.0.1:" + std::to_string(port);
  const ivec3 bed(8, dimBase(DIM_OVERWORLD) + 200, 8);
  Guest g; g.name = "Sleeper";
  if (up && g.join(addr, &pool)) {
    // the host takes them aboard its ship and lays a bed there (its night, so they sleep)
    std::atomic<bool> ready{false};
    onServer([&](Level& lv) {
      World& w = lv.world(REALM_SHIP);
      if (!w.isLoaded(bed.x, bed.y, bed.z)) { w.requestChunk(DIM_OVERWORLD, bed.x >> 4, bed.z >> 4, 1000); return false; }
      const BlockId stone = reg().blockId("stone"), b = reg().blockId("white_bed");
      for (int x = bed.x - 4; x <= bed.x + 4; x++) for (int z = bed.z - 4; z <= bed.z + 4; z++) { w.setBlock(x, bed.y - 1, z, stone, 0, SetFlags::Urgent); for (int y = bed.y; y <= bed.y + 3; y++) w.setBlock(x, y, z, AIR, 0, SetFlags::Urgent); }
      w.setBlock(bed.x, bed.y, bed.z, b, 0, SetFlags::Urgent); w.setBlock(bed.x + DIRX[0], bed.y, bed.z + DIRZ[0], b, 4, SetFlags::Urgent);
      for (int i = 0; i < 2000 && !bedNightAt(lv, REALM_SHIP); i++) { lv.info.time += 10; while (lv.info.time >= DAY_LEN) { lv.info.time -= DAY_LEN; lv.info.day++; } }
      ready = true;
      return true;
    });
    pump(g, 30, [&] { return ready.load(); });
    for (int tries = 0; tries < 3 && g.me->realm != REALM_SHIP; tries++) {   // then they're taken aboard (once their game is in step)
      onServer([&](Level& lv) { auto* h = dynamic_cast<net::ServerHost*>(lv.net.get()); return h && h->teleport(g.name, vec3(bed) + vec3(2.5f, 0, 0.5f), REALM_SHIP); });
      pump(g, 8, [&] { return g.me->realm == REALM_SHIP; });
    }
    const bool there = pump(g, 30, [&] { return ready && g.me->realm == REALM_SHIP && g.lv->world(REALM_SHIP).getBlock(bed.x, bed.y, bed.z) == reg().blockId("white_bed"); });
    check(there, "the guest is aboard the host's ship, its bed there in their game" + (there ? std::string() : strFormat(" (host ready %d, guest in realm %d at %.1f %.1f %.1f, the bed's cell %s, holds %s)", (int)ready.load(), g.me->realm,
          g.me->pos.x, g.me->pos.y, g.me->pos.z, g.lv->world(REALM_SHIP).isLoaded(bed.x, bed.y, bed.z) ? "loaded" : "not loaded", reg().block(g.lv->world(REALM_SHIP).getBlock(bed.x, bed.y, bed.z)).key.c_str())));
    if (there) {
      pump(g, 3, [&] { return bedNightAt(*g.lv, REALM_SHIP); });
      PlayerController pc(*g.lv, *g.me);
      pc.sleep(bed.x, bed.y, bed.z, 0);
      check(g.me->spawnRealm == REALM_SHIP && glm::distance(g.me->spawnPoint, vec3(bed) + vec3(0.5f, 0.6f, 0.5f)) < 0.1f, "the guest's bed aboard sets their spawn aboard (their game)");
      riseFromBed(*g.me); g.me->sleeping = false;
      // dying down on the home world: back aboard at their bed
      g.me->realm = REALM_MAIN; g.me->pos = vec3(0.5f, dimBase(DIM_OVERWORLD) + 120, 0.5f);
      g.me->dead = true; respawnPlayer(*g.lv, *g.me);
      check(g.me->realm == REALM_SHIP && glm::distance(vec2(g.me->pos.x, g.me->pos.z), vec2(bed.x + 0.5f, bed.z + 0.5f)) < 2.5f, "the guest dies below and wakes aboard the ship by their bed");
      g.leave();   // (leaving politely sends their latest: the host saves it)
      std::atomic<int> hostRealm{-1};
      onServer([&](Level& lv) { json j = lv.loadPlayer("Sleeper"); hostRealm = j.is_object() ? j.value("spawnRealm", -2) : -3; return true; });
      { const double t0 = nowSeconds(); while (nowSeconds() - t0 < 10 && hostRealm == -1) std::this_thread::sleep_for(std::chrono::milliseconds(20)); }
      check(hostRealm == REALM_SHIP, "the host keeps the guest's spawn aboard its ship (saved: realm " + std::to_string(hostRealm.load()) + ")");
      Guest g2; g2.name = "Sleeper";
      const bool back = g2.join(addr, &pool);
      check(back && g2.me->spawnRealm == REALM_SHIP && glm::distance(g2.me->spawnPoint, vec3(bed) + vec3(0.5f, 0.6f, 0.5f)) < 0.1f, "joining again, the guest's spawn is still their bed aboard");
      if (back) g2.leave();
    }
  } else check(false, "the guest joins");
  srv.stop();
}

int main(int argc, char** argv) {
  setvbuf(stdout, nullptr, _IOLBF, 0);
  std::string ud = (fs::current_path() / "build" / "tmp" / "dq-test-beds").string();
  int port = 25660;
  for (int i = 1; i < argc; i++) {
    std::string a = argv[i];
    if (a == "--userdir" && i + 1 < argc) ud = argv[++i];
    else if (a == "--port" && i + 1 < argc) port = std::atoi(argv[++i]);
  }
  std::error_code ec; fs::remove_all(ud, ec);
  CoreOptions co; co.server = true; co.userDirOverride = ud;
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }
  ThreadPool pool(2);
  LevelInfo li; li.name = "BedsTest"; li.seedText = "beds";
  li.rules = json{{"mobSpawning", false}, {"nightmares", false}};
  auto lvp = Level::create(userSub("saves"), li, &pool, &bus);
  L = lvp.get();
  const int OY = dimBase(DIM_OVERWORLD) + 200;
  { auto p = std::make_unique<Player>(); p->name = "Tester"; p->pos = vec3(8.5f, OY + 1, 8.5f); P = static_cast<Player*>(L->spawn(std::move(p))); }
  P->mode = "survival";

  // ---------------------------------------------------------------- beds and bunks: two blocks long
  printf("-- beds and bunks are two blocks long\n");
  {
    World& w = loaded(REALM_MAIN, ivec3(8, OY, 8));
    room(w, ivec3(8, OY, 8));
    PlayerController pc(*L, *P);
    P->realm = REALM_MAIN; P->pos = vec3(8.5f, OY, 4.5f); P->yaw = 0;
    int bad = 0, n = 0; std::string which;
    for (const BlockDef& b : reg().blocks) {
      if (!b.has("bed") || b.has("bunkBase") || !reg().item(b.key)) continue;   // (the upper berth comes with its bunk)
      for (int x = 4; x <= 12; x++) for (int z = 4; z <= 12; z++) for (int y = OY; y <= OY + 2; y++) w.setBlock(x, y, z, AIR);
      int cells = 0; n++;
      const bool ok = layBed(pc, w, b.key.c_str(), ivec3(8, OY, 8), &cells);
      const int want = b.has("bunkTop") ? 4 : 2;
      if (!ok || cells != want) { bad++; which += " " + b.key + "(" + std::to_string(cells) + ")"; }
    }
    check(n >= 17 && !bad, "every bed is two blocks long, a bunk two berths of two (" + std::to_string(n) + " beds" + which + ")");
  }

  // ---------------------------------------------------------------- a bed in every realm
  const Place places[] = {
    {"the home world", REALM_MAIN, DIM_OVERWORLD, ivec3(8, OY, 8)},
    {"the Ember Depths", REALM_MAIN, DIM_NETHER, ivec3(40, dimBase(DIM_NETHER) + 200, 8)},
    {"the ship", REALM_SHIP, DIM_OVERWORLD, ivec3(40, OY, 40)},
    {"the Moon", REALM_BODY0, DIM_OVERWORLD, ivec3(8, OY, 8)},
    {"the waystation", REALM_STATION, DIM_OVERWORLD, ivec3(72, OY, 72)},
    {"the pocket", REALM_POCKET, DIM_OVERWORLD, ivec3(8, OY, 8)},
  };
  check(bedSkyOf(*L, REALM_BODY0) == "moon" && bedSkyOf(*L, REALM_MAIN).empty() && bedSkyOf(*L, REALM_SHIP).empty() && bedSkyOf(*L, REALM_STATION).empty(),
        "the Moon's beds lie under its own sun; the home world's, the ship's and the station's keep the home world's hours");
  {   // the Moon's own day: its sun goes round in its own time, not the home world's
    float lo = 2, hi = -2; for (int k = 0; k < 40; k++) { const float h = bedSunHeight(*L, REALM_BODY0, k * DAY_LEN * 8.3 / 40); lo = std::min(lo, h); hi = std::max(hi, h); }
    check(lo < -0.3f && hi > 0.3f, "the Moon's sun rises and sets over its long day (" + std::to_string(lo) + " .. " + std::to_string(hi) + ")");
  }
  for (const Place& pl : places) {
    printf("-- a bed on %s\n", pl.name);
    World& w = loaded(pl.realm, pl.at);
    room(w, pl.at);
    P->realm = pl.realm; P->pos = vec3(pl.at) + vec3(2.5f, 0, 0.5f); P->yaw = 0; P->dead = false; P->hp = P->maxHp;
    P->spawnPoint = vec3(0, -1, 0); P->spawnRealm = 0;
    PlayerController pc(*L, *P);
    const bool laid = layBed(pc, w, pl.realm == REALM_SHIP ? "sk_bunk" : "white_bed", pl.at);
    check(laid, std::string("a bed set down on ") + pl.name);
    if (!laid) continue;
    const u8 meta = w.getMeta(pl.at.x, pl.at.y, pl.at.z);
    const vec3 want = vec3(pl.at) + vec3(0.5f, 0.6f, 0.5f);
    // by day: the spawn set, no sleep
    check(clockTill(pl.realm, false), std::string("day comes on ") + pl.name);
    pc.sleep(pl.at.x, pl.at.y, pl.at.z, meta);
    check(!P->sleeping && P->spawnRealm == pl.realm && glm::distance(P->spawnPoint, want) < 0.1f, std::string("by day the bed sets your spawn on ") + pl.name + ", and you don't sleep");
    // by night: asleep, and the night passes to the morning there
    check(clockTill(pl.realm, true), std::string("night comes on ") + pl.name);
    const double before = clockNow();
    pc.sleep(pl.at.x, pl.at.y, pl.at.z, meta);
    check(P->sleeping && P->spawnRealm == pl.realm, std::string("by night you sleep on ") + pl.name + " (no \"only in the Overworld\")");
    sleepTicks(4);
    check(!P->sleeping && clockNow() > before && !bedNightAt(*L, pl.realm), std::string("the night passes on ") + pl.name + ": you wake in its morning (" + std::to_string((clockNow() - before) / DAY_LEN) + " days on)");
    // dying anywhere else brings you back here
    P->realm = pl.realm == REALM_MAIN ? REALM_BODY0 : REALM_MAIN; P->pos = vec3(200.5f, OY + 1, 200.5f);
    die(); respawnPlayer(*L, *P);
    check(!P->dead && P->realm == pl.realm && glm::distance(vec2(P->pos.x, P->pos.z), vec2(want.x, want.z)) < 2.5f && std::fabs(P->pos.y - pl.at.y) < 1.5f,
          std::string("dying elsewhere you wake by your bed on ") + pl.name);
    if (pl.realm == REALM_SHIP) {
      // the ship flies on: you still wake aboard it, by your bunk, wherever it is
      json& rec = L->info.data["ship"];
      rec["orbit"] = "rust"; rec["travel"] = json{{"to", "thane"}, {"from", "rust"}, {"t", 0.0}, {"left", 20.0}};
      P->realm = REALM_BODY0 + 1; P->pos = vec3(0.5f, OY + 1, 0.5f);
      die(); respawnPlayer(*L, *P);
      check(P->realm == REALM_SHIP && glm::distance(vec2(P->pos.x, P->pos.z), vec2(want.x, want.z)) < 2.5f, "the ship under way to Thane: you still wake aboard, by your bunk");
      rec.erase("travel"); rec["orbit"] = "home";
      // the station's builder fits a module fore of the bunk: its row moves aft three, and so does your spawn
      const int dz = 3, z0 = pl.at.z - 2;
      if (!rec["rowShifts"].is_array()) rec["rowShifts"] = json::array();
      for (int z = pl.at.z + 5; z >= z0; z--) for (int y = pl.at.y - 1; y <= pl.at.y + 2; y++) for (int x = pl.at.x - 4; x <= pl.at.x + 4; x++) {
        w.setBlock(x, y, z + dz, w.getBlock(x, y, z), w.getMeta(x, y, z)); w.setBlock(x, y, z, AIR);
      }
      for (int x = pl.at.x - 4; x <= pl.at.x + 4; x++) for (int z = z0; z < z0 + dz; z++) w.setBlock(x, pl.at.y - 1, z, reg().blockId("stone"));
      rec["rowShifts"].push_back(json::array({z0, dz}));
      P->realm = REALM_MAIN; P->pos = vec3(0.5f, OY + 1, 0.5f);
      die(); respawnPlayer(*L, *P);
      check(P->realm == REALM_SHIP && std::fabs(P->pos.z - (want.z + dz)) < 2.5f && std::fabs(P->spawnPoint.z - (want.z + dz)) < 0.1f,
            "the builder moved the bunk's row aft: you wake by the bunk where it is now (" + std::to_string(P->spawnPoint.z) + ")");
      // the upper berth is a bed too
      const ivec3 top = ivec3(pl.at.x, pl.at.y + 1, pl.at.z + dz);
      pc.sleep(top.x, top.y, top.z, w.getMeta(top.x, top.y, top.z));
      check(P->spawnRealm == REALM_SHIP && std::fabs(P->spawnPoint.y - (top.y + 0.6f)) < 0.1f, "the bunk's upper berth sets your spawn too");
      riseFromBed(*P); P->sleeping = false;
    }
  }

  // ---------------------------------------------------------------- the sleeping bag: anywhere too
  printf("-- the sleeping bag\n");
  {
    const ivec3 at(20, OY, 20);
    World& w = loaded(REALM_BODY0, at);
    room(w, at);
    P->realm = REALM_BODY0; P->pos = vec3(at) + vec3(2.5f, 0, 0.5f); P->yaw = 0; P->spawnPoint = vec3(0, -1, 0); P->spawnRealm = 0;
    PlayerController pc(*L, *P);
    const bool laid = layBed(pc, w, "sleeping_bag", at);
    check(laid, "a sleeping bag laid out on the Moon");
    if (laid && clockTill(REALM_BODY0, true)) {
      check(sleepingBagSleep(*L, *P, at.x, at.y, at.z), "on the Moon by night you can settle down in a sleeping bag");
      pc.sleep(at.x, at.y, at.z, w.getMeta(at.x, at.y, at.z));
      check(P->sleeping && P->spawnRealm == REALM_BODY0, "  ...and sleep there, your spawn with it");
      riseFromBed(*P); P->sleeping = false;
    }
  }

  // ---------------------------------------------------------------- kept through a save and a reload
  printf("-- saved and loaded\n");
  {
    P->spawnPoint = vec3(40.5f, OY + 0.6f, 43.5f); P->spawnRealm = REALM_SHIP; P->stats["bedRows"] = 1;
    L->savePlayer("Tester", P->save());
    Player q; q.load(L->loadPlayer("Tester"));
    check(q.spawnRealm == REALM_SHIP && glm::distance(q.spawnPoint, P->spawnPoint) < 0.01f && q.stats.value("bedRows", 0) == 1, "a bed aboard the ship is kept through a save and a reload");
    P->spawnRealm = REALM_FAR0 + 9; P->spawnPoint = vec3(3.5f, OY + 0.6f, 4.5f);
    Player r; r.load(P->save());
    check(r.spawnRealm == REALM_FAR0 + 9 && glm::distance(r.spawnPoint, P->spawnPoint) < 0.01f, "a bed on a far star's world too");
  }

  multiplayer(pool, port);

  printf("\n%d passed, %d failed\n", passes, fails);
  lvp.reset();
  return fails ? 1 : 0;
}
