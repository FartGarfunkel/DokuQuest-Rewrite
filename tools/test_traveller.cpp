// tools/test_traveller.cpp — travellers (sim/traveller.h) and their ships in a friend's world (sim/visitor_ships.h).
//   1. the file: every part's round trip, the masks, atomic writes (the one before kept; a damaged file read from it)
//   2. a home world on disk: the traveller made from it (body, ship record, hold, a chest built aboard), the home marked
//      away, a trip's changes taken back exactly, a check-in cut short finished without doubling, a missing file
//   3. the host's side: sanitized (counts, chunks outside the ship, size), the world's own copy blanked
//   4. over the network (a dedicated server and a guest here): the guest comes with their ship; it lands beside the host's
//      (two assemblies, two hulls in one world); only its owner flies it or changes it; anyone walks aboard; the file is
//      written before anything of theirs is sent; a crash and a clean leave each bring exactly everything home, and the
//      host keeps nothing of theirs (its saves, its records, the ship's rooms on its disk)
//   test_traveller [--userdir DIR] [--port N] [--quick]      exit code 0 = everything passed
#include "core/init.h"
#include "test_ports.h"
#include "core/registry.h"
#include "server/server.h"
#include "net/client.h"
#include "net/server_host.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/traveller.h"
#include "sim/visitor_ships.h"
#include "sim/ship.h"
#include "sim/ship_builder.h"
#include "sim/ship_hold.h"
#include "sim/ship_modules.h"
#include "sim/ship_fly.h"
#include "sim/content.h"
#include "sim/way_net.h"
#include "gen/space_bodies.h"
#include "sim/wallet.h"
#include "sim/clothing.h"
#include "gen/ship_realm.h"
#include "world/world.h"
#include "world/region.h"
#include "world/dims.h"
#include <atomic>
#include <cstdio>
#include <functional>
#include <mutex>
#include <thread>
#if !defined(_WIN32)
#include <unistd.h>
#endif

using namespace dq;

static int fails = 0, passes = 0;
static void check(bool ok, const std::string& what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str()); (ok ? passes : fails)++; }

static std::mutex g_mx;
static std::vector<std::function<bool(Level&)>> g_tasks;
static void onServer(std::function<bool(Level&)> f) { std::lock_guard<std::mutex> lk(g_mx); g_tasks.push_back(std::move(f)); }

static const char* NAME = "Wanderer";
static int itemsIn(const std::vector<ItemStack>& v, const std::string& id) { int n = 0; for (auto& s : v) if (s.id == id) n += s.n; return n; }
static int bodyCount(const Player& p, const std::string& id) {
  int n = 0;
  for (auto* v : {&p.inv, &p.armor, &p.offhand, &p.back, &p.hook, &p.charm, &p.cape, &p.quiver, &p.ender, &p.suit, &p.clothes, &p.tech}) n += itemsIn(*v, id);
  return n;
}
static int homeCount(const fs::path& home, const std::string& id) {   // the home world's own copy of the character and ship, on disk
  int n = 0;
  json t = travellerFromHome(home, NAME);
  return t.is_object() ? travellerCount(t, id) : n;
}

// a body with something in every part
static void kit(Player& p) {
  p.inv[0] = ItemStack("diamond", 10); p.inv[1] = ItemStack("iron_ingot", 20);
  ItemStack tool("iron_pickaxe", 1); tool.tag = json{{"name", "Old Faithful"}, {"mt", {{"s", 4821}, {"c", "B"}, {"mk", 2}, {"mods", json::array({"beam_b#04821"})}}}}; p.inv[2] = tool;
  p.armor[0] = ItemStack("iron_helmet", 1);
  if (p.suit.size() < 3) p.suit.resize(3);
  p.suit[0] = ItemStack("patchwork_helmet", 1);
  if (p.tech.size() < 3) p.tech.resize(3);
  p.tech[0] = ItemStack("diamond", 1);   // (a stand-in for a fitted chip: it only has to come back)
  if (p.clothes.size() < CL_COUNT) p.clothes.resize(CL_COUNT);
  p.clothes[CL_SHIRT] = ItemStack("leather_chestplate", 1);
  if (!p.ender.empty()) p.ender[0] = ItemStack("emerald", 6);
  p.xp = 120; p.level = 5; p.stats["shards"] = 3; p.stats["echoes"] = json::array({"F1", "F2", "F3"});
  p.data["bank"] = {{"bal", 500}, {"log", json::array()}};
  p.data["standing"] = {{"traders", 2}};
}

// a home world: a ship world whose ship is `design`, with the character, a hold and a chest built aboard
static fs::path makeHome(ThreadPool* pool, const std::string& design) {
  EventBus bus;
  LevelInfo li; li.name = "Home"; li.seedText = "a home of my own";
  li.rules = json{{"shipStart", true}, {"shipDesign", design}};
  auto L = Level::create(userSub("saves"), li, pool, &bus);
  const fs::path folder = L->folder;
  shipDesignOf(*L);
  json& rec = L->info.data["ship"];
  rec["level"] = 4; rec["fuel"] = 20;   // (the cargo repair done: the hold is open)
  shipHoldPut(*L, ItemStack("gold_ingot", 4));
  shipHoldPut(*L, ItemStack("diamond", 7));
  // a chest built aboard, beside the pad
  const ShipLayout& Ly = shipLayoutOf(*L);
  const int base = dimBase(DIM_OVERWORLD);
  World& sw = L->world(REALM_SHIP);
  const vec3 stand = Ly.stand() + vec3(0, (float)base, 0);
  const double t0 = nowSeconds();
  while (!sw.isLoaded((int)stand.x, (int)stand.y, (int)stand.z) && nowSeconds() - t0 < 30) { sw.stream({{stand, 2, false}}, 8); std::this_thread::sleep_for(std::chrono::milliseconds(5)); }
  const int cx = (int)std::floor(stand.x) + 1, cy = (int)std::floor(stand.y), cz = (int)std::floor(stand.z);
  sw.setBlock(cx, cy, cz, reg().blockId("chest"), 0);
  if (json* be = sw.blockEntity(cx, cy, cz, true)) { (*be)["type"] = "chest"; (*be)["items"] = json::array({ItemStack("diamond", 3).toJson()}); sw.blockEntityChanged(cx, cy, cz); }
  auto p = std::make_unique<Player>(); p->name = NAME; kit(*p);
  p->realm = REALM_SHIP; p->pos = stand;
  L->savePlayer(NAME, p->save());
  L->save(true);
  L->close();
  return folder;
}

struct Guest {
  std::string name = NAME; EventBus bus; std::unique_ptr<Level> lv; std::shared_ptr<net::NetClient> nc; Player* me = nullptr; LevelFx fx;
  bool join(const std::string& addr, ThreadPool* pool) {
    // as the game does it (client/netplay.cpp): an open trip closed, the traveller made from home, offered
    travellerCheckIn(name);
    const fs::path home = travellerHomeFor(name);
    json t = travellerFromHome(home, name);
    nc = std::make_shared<net::NetClient>();
    net::JoinOptions o; o.address = addr; o.name = name; o.viewDistance = 3; o.timeout = 30; o.quiet = 90; o.traveller = t;
    bool ok = nc->begin(o);
    while (ok) {
      const auto st = nc->poll();
      if (st == net::NetClient::State::Ready) break;
      if (st != net::NetClient::State::Connecting && st != net::NetClient::State::Joining) ok = false;
      std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    if (!ok) { nc.reset(); return false; }
    if (nc->travelMask() != TravelMask::Off) {
      if (!travellerCheckOut(t, home, nc->travelMask(), "the test host")) { printf("     (the home couldn't be marked away)\n"); return false; }
      nc->startTrip(t);
    }
    fs::path dir = userSub("cache") / "test-traveller" / name;
    std::error_code ec; fs::remove_all(dir, ec); fs::create_directories(dir, ec);
    lv = std::make_unique<Level>(nc->levelInfo(), dir, pool, &bus);
    nc->attach(*lv); lv->net = nc; lv->fx = &fx;
    auto p = std::make_unique<Player>(); p->load(nc->playerRecord()); p->name = name;
    me = static_cast<Player*>(lv->spawn(std::move(p)));
    return true;
  }
  void step(double dt) {
    if (!lv || !nc) return;
    me->vel = vec3(0);
    const double t0 = nowSeconds(); lv->net->update(*lv, dt);
    const double t1 = nowSeconds(); lv->tick(dt);
    const double t2 = nowSeconds(); lv->world(me->realm).stream({{me->pos, 3, false}}, 4);
    const double t3 = nowSeconds();
    if (t3 - t0 > 1.0) printf("     (the guest's step took %.1f s: net %.1f, tick %.1f, stream %.1f; realm %d at %.0f %.0f %.0f)\n", t3 - t0, t1 - t0, t2 - t1, t3 - t2, me->realm, me->pos.x, me->pos.y, me->pos.z);
  }
  void leave() { if (nc) { nc->close(); travellerCheckIn(name); } lv.reset(); nc.reset(); me = nullptr; }
  void crash() { if (nc) nc->testCrash(); lv.reset(); nc.reset(); me = nullptr; }
};
template <class F> static bool pump(Guest& g, double seconds, F done) {
  const double t0 = nowSeconds();
  while (nowSeconds() - t0 < seconds) { g.step(1.0 / 30); if (done()) return true; std::this_thread::sleep_for(std::chrono::milliseconds(10)); }
  return done();
}
template <class T> static T onHost(Guest& g, std::function<T(Level&)> f, T none) {
  std::atomic<bool> got{false}; T out = none;
  onServer([&](Level& lv) { out = f(lv); got = true; return true; });
  // (waited for, up to 60 s: on a busy computer the server's thread can be seconds late, and a 10 s wait gave back `none`)
  if (g.lv) pump(g, 60, [&] { return got.load(); });
  else { const double t0 = nowSeconds(); while (!got && nowSeconds() - t0 < 60) std::this_thread::sleep_for(std::chrono::milliseconds(10)); }
  return out;
}
static Player* hostPlayer(Level& lv, const std::string& n) {
  for (auto& e : lv.entities()) if (!e->removed && e->isPlayer() && static_cast<Player*>(e.get())->name == n) return static_cast<Player*>(e.get());
  return nullptr;
}

// ---------------------------------------------------------------------------------------------------------------------
static void fileTests() {
  printf("-- the file\n");
  Player p; p.name = NAME; kit(p);
  json t = {{"body", travellerBodyOf(p)}, {"ship", nullptr}, {"away", nullptr}};
  check(travellerWrite("RoundTrip", t) && t.value("seq", 0) == 1, "written (seq 1)");
  json r = travellerRead("RoundTrip");
  Player q; q.name = NAME;
  travellerBodyTo(q, r["body"], TravelMask::All);
  check(net::playerInvSig(q) == net::playerInvSig(p), "every slot back as it was (bags, armour, suit, tech, clothes, ender)");
  check(q.xp == 120 && q.level == 5 && q.stats.value("shards", 0) == 3 && q.stats["echoes"].size() == 3, "levels, stats and the story's echoes back");
  check(walletBalance(q) == 500 && q.data["standing"].value("traders", 0) == 2, "the bank account and standing back");
  check(q.inv[2].tag.is_object() && q.inv[2].tag.value("name", std::string()) == "Old Faithful" && q.inv[2].tag["mt"].value("s", 0) == 4821, "a multitool's roll and name kept on the stack");
  Player g1; g1.name = NAME; g1.inv[5] = ItemStack("stick", 3);
  travellerBodyTo(g1, r["body"], TravelMask::Gear);
  check(itemsIn(g1.inv, "diamond") == 0 && itemsIn(g1.inv, "stick") == 3 && itemsIn(g1.armor, "iron_helmet") == 1 && g1.xp == 120, "mask 'gear': worn gear and levels come, the bags stay home");
  check(g1.inv[2].tag.is_object() && g1.inv[2].tag.contains("mt"), "mask 'gear': the multitool comes too, though it's in the bags (to its own slot)");
  { Player g2; g2.name = NAME; g2.inv[2] = ItemStack("stick", 5); g2.inv[7] = ItemStack("iron_pickaxe", 1); g2.inv[7].tag = json{{"mt", {{"s", 1}}}};   // (its slot taken; a tool of the host's copy)
    travellerBodyTo(g2, r["body"], TravelMask::Gear);
    int tools = 0; for (auto& st : g2.inv) if (st.tag.is_object() && st.tag.contains("mt")) tools++;
    check(itemsIn(g2.inv, "stick") == 5 && tools == 1 && itemsIn(g2.inv, "iron_pickaxe") == 1, "mask 'gear': its slot taken, the multitool goes to a free one; the other copy's own tool goes out (one tool, not two)"); }
  { json rec = p.save(); travellerBlank(rec, TravelMask::Gear); Player b; b.load(rec); int tools = 0; for (auto& st : b.inv) if (st.tag.is_object() && st.tag.contains("mt")) tools++;
    check(tools == 0 && itemsIn(b.inv, "diamond") == 10, "mask 'gear': the host's record keeps the bags but not the multitool (it went home)"); }
  check(travelMaskOf(json{{"travellers", false}}) == TravelMask::Off && travelMaskOf(json{{"travellers", true}}) == TravelMask::All, "the world's switch: off, or on = everything");
  Player l1; l1.name = NAME;
  travellerBodyTo(l1, r["body"], TravelMask::Looks);
  check(bodyCount(l1, "diamond") == 0 && l1.xp == 0, "mask 'looks': nothing but the look");
  check(travelMaskOf(json{{"travellers", "all"}}) == TravelMask::All && travelMaskOf(json{{"travellers", true}}) == TravelMask::All &&
        travelMaskOf(json::object()) == TravelMask::Off && travelMaskOf(json{{"travellers", "gear"}}) == TravelMask::Gear, "the world's rule read (absent: off, as every older world)");
  // atomic writes: the one before kept; a damaged file read from it
  t["body"]["xp"] = 999;
  check(travellerWrite("RoundTrip", t) && travellerRead("RoundTrip")["body"].value("xp", 0) == 999 && travellerRead("RoundTrip").value("seq", 0) == 2, "written again (seq 2)");
  { fs::path bak = travellerPath("RoundTrip"); bak += ".bak"; check(fs::exists(bak) && readJson(bak)->value("seq", 0) == 1, "the one before kept as .bak"); }
  { std::string s = *readFile(travellerPath("RoundTrip")); writeFileAtomic(travellerPath("RoundTrip"), s.substr(0, s.size() / 2)); }
  check(travellerRead("RoundTrip").value("seq", 0) == 1, "a damaged file (cut off half way): its last whole copy read");
  { fs::path tmp = travellerPath("RoundTrip"); tmp += ".tmp"; check(!fs::exists(tmp), "no half-written file left about"); }
}

static void homeTests(ThreadPool* pool) {
  printf("-- a home world\n");
  const fs::path home = makeHome(pool, "scout");
  json t = travellerFromHome(home, NAME);
  check(t.is_object() && t["ship"].is_object(), "the traveller made from the home world, with its ship");
  const int dia0 = travellerCount(t, "diamond");
  check(dia0 == 10 + 1 + 7 + 3, "every diamond counted: 10 in the bag, 1 in the tech, 7 in the hold, 3 in a chest aboard (" + std::to_string(dia0) + ")");
  check(t["ship"]["rec"].contains("hold") && !t["ship"]["rec"].contains("orbit") && t["ship"].contains("assembly") && !t["ship"]["chunks"].empty(),
        "the ship travels as its record (the hold, no orbit), its assembly and its changed rooms (" + std::to_string(t["ship"]["chunks"].size()) + " chunks)");
  check(!travellerAway(home, NAME), "the home is not away yet");
  check(travellerCheckOut(t, home, TravelMask::All, "a friend's world") && travellerAway(home, NAME), "a trip opens: the home marked away");
  json t2 = t; check(!travellerCheckOut(t2, home, TravelMask::All, "another"), "a second trip can't open while one is (one keeper at a time)");
  // the trip: 3 diamonds given away, 5 coal found, 2 gold taken from the hold into the bag, the chest aboard emptied into it
  {
    Player p; p.name = NAME; travellerBodyTo(p, t["body"], TravelMask::All);
    p.inv[0].n -= 3; p.inv[6] = ItemStack("coal", 5); p.inv[7] = ItemStack("gold_ingot", 2); p.inv[8] = ItemStack("diamond", 3);
    t["body"] = travellerBodyOf(p);
    json& hold = t["ship"]["rec"]["hold"];
    for (json& s : hold) if (s.is_object() && s.value("id", std::string()) == "gold_ingot") s["n"] = s.value("n", 0) - 2;
    std::vector<ShipChunkRec> cs = shipChunksFromJson(t["ship"]["chunks"]);
    for (ShipChunkRec& c : cs) { Chunk ch(c.dim, c.cx, c.cz); decodeChunk(ch, c.rec.data(), c.rec.size()); for (auto& [k, e] : ch.blockEntities) if (e.contains("items")) e["items"] = json::array(); c.rec = encodeChunk(ch); }
    t["ship"]["chunks"] = shipChunksToJson(cs);
    travellerWrite(NAME, t);
  }
  const int diaTrip = travellerCount(travellerRead(NAME), "diamond");
  check(diaTrip == dia0 - 3, "the trip's file: 3 diamonds fewer in all (" + std::to_string(diaTrip) + ")");
  // a check-in cut short: the body taken back but the crash came before the ship
  {
    auto pj = readJson(home / "players" / (std::string(NAME) + ".json"));
    json body = travellerRead(NAME)["body"];
    Player hp; hp.load(*pj); travellerBodyTo(hp, body, TravelMask::All);
    json rec = hp.save(); rec.erase("away"); writeJson(home / "players" / (std::string(NAME) + ".json"), rec);
  }
  check(travellerCheckIn(NAME), "the trip closes (the ship's part finished after a check-in cut short)");
  const int home1 = homeCount(home, "diamond");
  check(home1 == dia0 - 3, "home: exactly what came back, nothing doubled by the cut-short check-in (" + std::to_string(home1) + " diamonds)");
  check(homeCount(home, "gold_ingot") == 4 && homeCount(home, "coal") == 5, "home: the gold moved from the hold to the bag, the coal found");
  check(!travellerAway(home, NAME) && travellerRead(NAME)["away"].is_null(), "the marks cleared");
  auto lj = readJson(home / "level.json");
  check(lj && !(*lj)["data"].contains("shipAway") && (*lj)["data"]["ship"].value("orbit", std::string("home")) == "home" && (*lj)["data"]["ship"].contains("sites") == (*lj)["data"]["ship"].contains("sites"),
        "the ship home in its record, at its own place");
  check(travellerCheckIn(NAME) && homeCount(home, "diamond") == home1, "closing again does nothing");
  // a 'gear' trip: the multitool goes (the bags stay); the host put it in another slot; home has it once, the bags as they were
  {
    json tg = travellerFromHome(home, NAME);
    const int pick0 = travellerCount(tg, "iron_pickaxe"), coal0 = homeCount(home, "coal");
    check(travellerCheckOut(tg, home, TravelMask::Gear, "a friend's world"), "a 'gear' trip opens");
    Player p; p.name = NAME; travellerBodyTo(p, tg["body"], TravelMask::All);
    ItemStack tool = p.inv[2]; p.inv[2].clear(); p.inv[20] = tool; p.inv[21] = ItemStack("coal", 9);   // (moved; coal found there stays there)
    tg["body"] = travellerBodyOf(p); travellerWrite(NAME, tg);
    travellerCheckIn(NAME);
    check(homeCount(home, "iron_pickaxe") == pick0 && homeCount(home, "coal") == coal0, "home after a 'gear' trip: the multitool once (" + std::to_string(homeCount(home, "iron_pickaxe")) + "), the bags as they were");
  }
  // a world opened with a trip open (the crash that never said goodbye): the trip closed first
  {
    json t3 = travellerFromHome(home, NAME);
    travellerCheckOut(t3, home, TravelMask::All, "a friend's world");
    Player p; p.name = NAME; travellerBodyTo(p, t3["body"], TravelMask::All); p.inv[9] = ItemStack("emerald", 2);
    t3["body"] = travellerBodyOf(p); travellerWrite(NAME, t3);
    travellerReturnHome(home);
    check(!travellerAway(home, NAME) && homeCount(home, "emerald") == 6 + 2, "opening the home after a crash: the trip closed, what it found home");
  }
  // the traveller's file gone (deleted by hand): the home's own copy is all there is
  {
    json t4 = travellerFromHome(home, NAME);
    travellerCheckOut(t4, home, TravelMask::All, "a friend's world");
    std::error_code ec; fs::path p0 = travellerPath(NAME), p1 = p0; p1 += ".bak";
    fs::remove(p0, ec); fs::remove(p1, ec);
    travellerReturnHome(home);
    check(!travellerAway(home, NAME) && homeCount(home, "emerald") == 8, "the file gone: the home's own copy taken as it stands");
  }
}

static void hostSideTests() {
  printf("-- the host's side\n");
  Player p; p.name = NAME; kit(p); p.inv[3] = ItemStack("diamond", 5000); p.inv[4] = ItemStack("no_such_thing_here", 2);
  json t = {{"name", NAME}, {"body", travellerBodyOf(p)}, {"ship", {{"design", "scout"}, {"rec", {{"fuel", 3}}}, {"chunks", json::array({{{"d", DIM_OVERWORLD}, {"cx", 400}, {"cz", 0}, {"r", "AAAA"}}})}}}};
  std::string why;
  json s = travellerSanitize(t, TravelMask::All, &why);
  check(s.is_object(), "taken");
  Player q; travellerBodyTo(q, s["body"], TravelMask::All);
  check(q.inv[3].n == q.inv[3].maxStack(), "a stack bigger than a stack clamped (" + std::to_string(q.inv[3].n) + ")");
  check(q.inv[4].id == "no_such_thing_here" && q.inv[4].n == 2, "an item this world doesn't know kept as it is (lenient)");
  check(s["ship"]["chunks"].empty(), "a chunk outside the ship's rooms (or one that won't read) left out");
  json g = travellerSanitize(t, TravelMask::Gear, &why);
  Player r; travellerBodyTo(r, g["body"], TravelMask::All);
  check(itemsIn(r.inv, "diamond") == 0 && itemsIn(r.armor, "iron_helmet") == 1, "mask 'gear': the bags left out of what the host takes");
  json big = t; big["pad"] = std::string((size_t)9 << 20, 'x');
  const bool refused = travellerSanitize(big, TravelMask::All, &why).is_null();
  check(refused, "an oversized traveller refused (" + why + ")");
  json rec = p.save(); travellerBlank(rec, TravelMask::All);
  Player b; b.load(rec);
  check(bodyCount(b, "diamond") == 0 && b.xp == 0 && !b.data.contains("bank"), "the world's own record of a traveller keeps nothing they brought");
}

// ---------------------------------------------------------------------------------------------------------------------
static void netTests(ThreadPool* pool, int port) {
  printf("-- over the network\n");
  const fs::path home = makeHome(pool, "scout_c9");
  const int dia0 = homeCount(home, "diamond");
  ServerConfig cfg; cfg.world = "TravelHost"; cfg.seed = "a friend's world"; cfg.port = port; cfg.viewDistance = 3; cfg.upnp = false; cfg.lan = false;
  cfg.plugins = false; cfg.shipStart = true; cfg.mode = "survival"; cfg.motd = "";
  DedicatedServer srv(cfg);
  srv.onTick = [](Level& lv) {
    if (!lv.info.rules.is_object()) lv.info.rules = json::object();
    lv.info.rules["mobSpawning"] = false; lv.info.rules["travellers"] = "all";
    // (the ship's crash sites round home are laid in all at once when their land first loads, a stall of seconds on a busy
    // machine: the ships coming down and looking for ground load that land. Not what's tested here: taken as laid already)
    if (json& sh = lv.info.data["ship"]; sh.is_object() && sh.contains("sites") && sh["sites"].is_array()) for (json& st : sh["sites"]) st["placed"] = true;
    std::vector<std::function<bool(Level&)>> todo, keep;
    { std::lock_guard<std::mutex> lk(g_mx); todo.swap(g_tasks); }
    for (auto& f : todo) if (!f(lv)) keep.push_back(std::move(f));
    std::lock_guard<std::mutex> lk(g_mx); for (auto& f : keep) g_tasks.push_back(std::move(f));
  };
  std::string err;
  const bool up = srv.start(&err);
  check(up, "the host is up " + err);
  { const double t0 = nowSeconds(); while (up && nowSeconds() - t0 < 90 && srv.status().tps <= 0) std::this_thread::sleep_for(std::chrono::milliseconds(100)); }
  if (!up) return;
  // the port it really took (another test on this computer may hold the one asked for: then the next free one)
  { const int bound = srv.status().port; if (bound > 0 && bound != port) { printf("     (port %d was taken: the host is on %d)\n", port, bound); port = bound; } }
  // the host's own ship set down at home first: the traveller's comes down beside it
  Guest none;
  const bool hostDown = onHost<bool>(none, [](Level& lv) {
    shipDebugRepair(lv, nullptr, 8); return shipFlightTouchdown(lv, "home", 0, 0, false); }, false);
  { const double t0 = nowSeconds(); while (nowSeconds() - t0 < 120 && onHost<int>(none, [](Level& lv) { return (int)shipPoseOf(lv).mode; }, -1) != (int)FlyMode::Landed) std::this_thread::sleep_for(std::chrono::milliseconds(200)); }
  check(hostDown && onHost<int>(none, [](Level& lv) { return (int)shipPoseOf(lv).mode; }, -1) == (int)FlyMode::Landed, "the host's ship has landed at home");

  Guest g;
  const std::string addr = "127.0.0.1:" + std::to_string(port);
  const bool in = g.join(addr, pool);
  check(in && g.nc->travelMask() == TravelMask::All && g.nc->onTrip(), "the guest comes as a traveller (the host's rule 'all'); the trip opens");
  if (!in) { srv.stop(); return; }
  check(travellerAway(home, NAME), "their home marked away");
  check(itemsIn(g.me->inv, "diamond") == 10 && g.me->xp == 120 && walletBalance(*g.me) == 500 && g.me->inv[2].tag.is_object(),
        "their own bags, levels, account and multitool in the friend's world");
  pump(g, 3, [] { return false; });
  { int beacons = 0, tools = 0; for (auto& st : g.me->inv) { if (st.id == "ship_beacon") beacons++; if (st.tag.is_object() && st.tag.contains("mt")) tools++; }
    check(beacons == 0 && tools == 1 && isVisitorRealm(g.me->realm), "not taken for a newcomer to the host's ship: no beacon or second multitool given, still aboard their own"); }
  const int hostDia = onHost<int>(g, [](Level& lv) { Player* p = hostPlayer(lv, NAME); return p ? itemsIn(p->inv, "diamond") : -1; }, -1);
  check(hostDia == 10, "the host has them as they came (" + std::to_string(hostDia) + " diamonds)");
  const int vr = onHost<int>(g, [](Level& lv) { return visitorRealmOf(lv, NAME); }, -2);
  check(isVisitorRealm(vr) && g.me->realm == vr, "their ship came with them: its own rooms (realm " + std::to_string(vr) + "), them aboard");
  check(visitorRealmOf(*g.lv, NAME) == vr, "the guest's game knows its ship from the start");
  // it comes down beside the host's
  const bool landed = pump(g, 90, [&] { return visitorPose(*g.lv, NAME).mode == FlyMode::Landed; });
  struct Two { int hostMode = -1, mineMode = -1, hostRealm = -1, mineRealm = -1; double apart = 0, need = 0, along = 1; std::string hostDesign, mineDesign, minePaint; size_t hostMods = 0, mineMods = 0; };
  auto readTwo = [&] { return onHost<Two>(g, [](Level& lv) {
    Two o; const ShipPose a = shipPoseOf(lv), b = visitorPose(lv, NAME);
    o.hostMode = (int)a.mode; o.mineMode = (int)b.mode; o.hostRealm = a.realm; o.mineRealm = b.realm;
    o.apart = glm::distance(glm::dvec2(a.p.x, a.p.z), glm::dvec2(b.p.x, b.p.z));
    const ShipFootprint fa = shipFootprint(lv), fb = visitorFootprint(lv, NAME);
    o.need = std::max(std::fabs(fa.lo.x), std::fabs(fa.hi.x)) + std::max(std::fabs(fb.lo.x), std::fabs(fb.hi.x));
    ShipAssembly A, B; shipAssemblyOf(lv, A); visitorAssembly(lv, NAME, B);
    o.hostDesign = A.design; o.mineDesign = B.design; o.hostMods = A.spine.size() + A.mounts.size(); o.mineMods = B.spine.size() + B.mounts.size();
    o.minePaint = B.paint;
    // the nearest the two hulls' footprints come (their boxes on the ground, each turned to its yaw), by their edges
    auto edge = [](const ShipPose& s, const ShipFootprint& f) {
      std::vector<glm::dvec2> pts; const glm::dmat3 R = airTurn(s.yaw, 0, 0);
      for (double t = 0; t <= 1.0001; t += 0.02) for (const glm::dvec3& q : {glm::dvec3(f.lo.x + (f.hi.x - f.lo.x) * t, 0, f.lo.z), glm::dvec3(f.lo.x + (f.hi.x - f.lo.x) * t, 0, f.hi.z),
                                                                          glm::dvec3(f.lo.x, 0, f.lo.z + (f.hi.z - f.lo.z) * t), glm::dvec3(f.hi.x, 0, f.lo.z + (f.hi.z - f.lo.z) * t)}) {
        const glm::dvec3 w = s.p + R * q; pts.push_back(glm::dvec2(w.x, w.z)); }
      return pts;
    };
    o.along = 1e9;
    for (const glm::dvec2& p1 : edge(a, fa)) for (const glm::dvec2& p2 : edge(b, fb)) o.along = std::min(o.along, glm::distance(p1, p2));
    return o; }, Two()); };
  Two two = readTwo();
  // (the host's own view of it landing comes a little after the guest's: on a busy computer, seconds after)
  for (const double t1 = nowSeconds(); landed && !(two.mineMode == (int)FlyMode::Landed && two.hostMode == (int)FlyMode::Landed) && nowSeconds() - t1 < 30;) { pump(g, 0.5, [] { return false; }); two = readTwo(); }
  check(landed && two.mineMode == (int)FlyMode::Landed && two.hostMode == (int)FlyMode::Landed && two.mineRealm == two.hostRealm,
        "their ship lands in the host's world, beside the host's (both landed in realm " + std::to_string(two.hostRealm) + ")");
  check(two.apart > two.need, strFormat("two hulls apart: %.0f blocks between them (%.0f would touch)", two.apart, two.need));
  check(two.hostDesign != two.mineDesign && two.mineMods > 0, "two assemblies: the host's " + two.hostDesign + " and the traveller's " + two.mineDesign);
  check(two.along >= 8, strFormat("parked with a clear gap between the hulls (%.1f blocks at the nearest)", two.along));
  check(!two.minePaint.empty() && two.minePaint != "bare", "the traveller's ship in its owner's livery (" + two.minePaint + ")");
  // only its owner changes it: another player in its rooms can't break or build there, the owner can
  const bool guard = onHost<bool>(g, [&](Level& lv) {
    auto o = std::make_unique<Player>(); o->name = "Other"; o->realm = vr; o->pos = vec3(0, 200, 0); o->ghost = false;
    Player* op = static_cast<Player*>(lv.spawn(std::move(o)));
    const bool other = lv.events->emit("blockBreak", json::array({"Other", 1, 200, 1, "stone"}));
    const bool owner = lv.events->emit("blockBreak", json::array({NAME, 1, 200, 1, "stone"}));
    const bool may = !visitorMayChange(lv, *op, vr) && visitorMayChange(lv, *op, REALM_MAIN);
    op->removed = true;
    return !other && owner && may; }, false);
  check(guard, "a visiting ship is its owner's: another can't break or build in it; its owner can");
  // anyone walks aboard: up its ramp from the world, into its rooms
  const bool boards = onHost<bool>(g, [&](Level& lv) {
    const ShipLayout& L = visitorLayout(lv, NAME); const ShipFootprint fp = visitorFootprint(lv, NAME);
    if (L.doorways.empty()) return false;
    int xmin = 1 << 30, xmax = -(1 << 30), zmin = 1 << 30, zmax = -(1 << 30);
    for (const ivec3& c : L.doorways) { xmin = std::min(xmin, c.x); xmax = std::max(xmax, c.x); zmin = std::min(zmin, c.z); zmax = std::max(zmax, c.z); }
    const int side = (xmin + xmax + 1) * 0.5 < fp.anchor.x ? -1 : 1;
    const double xOut = side < 0 ? xmin : xmax + 1.0, sill = dimBase(DIM_OVERWORLD) + SHIP_DECK_Y, drop = std::max(0.5, sill - fp.anchor.y);
    ShipXform X; if (!visitorXform(lv, NAME, X)) return false;
    const glm::dvec3 q(xOut + side * 1.6, sill - drop * 0.45, (zmin + zmax + 1) * 0.5);
    auto o = std::make_unique<Player>(); o->name = "Host"; o->realm = X.realm; o->pos = vec3(X.toOuter(q)); o->ghost = false;
    Player* hp = static_cast<Player*>(lv.spawn(std::move(o)));
    visitorCrossing(lv, *hp, 1.f / 30);
    const bool aboard = hp->realm == vr;
    hp->removed = true;
    return aboard; }, false);
  check(boards, "the host walks up its ramp and aboard the traveller's ship");
  // flown by its owner alone: sat at its helm (on the host), the lift: it takes off; the host's own ship stays put
  const bool seated = onHost<bool>(g, [&](Level& lv) {
    Player* gp = hostPlayer(lv, NAME); if (!gp) return false;
    const ShipLayout& L = visitorLayout(lv, NAME); World& sw = lv.world(vr); const int base = dimBase(DIM_OVERWORLD);
    for (int y = L.lo.y; y <= L.hi.y; y++) for (int z = L.lo.z; z <= L.hi.z; z++) for (int x = L.lo.x; x <= L.hi.x; x++)
      if (reg().block(sw.getBlock(x, base + y, z)).has("helm")) {
        auto se = createEntity("seat"); se->realm = vr; se->pos = vec3(x + 0.5f, base + y + 0.5f, z + 0.5f);
        se->data = {{"bx", x}, {"by", base + y}, {"bz", z}, {"block", reg().block(sw.getBlock(x, base + y, z)).key}, {"rider", gp->id}};
        Entity* e = lv.spawn(std::move(se)); gp->riding = e->id; gp->realm = vr;
        auto o = std::make_unique<Player>(); o->name = "Other"; o->realm = vr; o->riding = e->id; o->ghost = false;
        Player* op = static_cast<Player*>(lv.spawn(std::move(o)));
        const bool otherHelm = visitorAtHelm(lv, *op); op->removed = true;
        return visitorAtHelm(lv, *gp) && !otherHelm;
      }
    return false; }, false);
  check(seated, "its owner sits at its helm (another in the same seat has no helm)");
  ShipPose hostBefore = onHost<ShipPose>(g, [](Level& lv) { return shipPoseOf(lv); }, ShipPose());
  const bool flew = seated && pump(g, 25, [&] {
    contentAction(*g.lv, *g.me, "vhelm", json{{"t", 0.0}, {"b", 0.0}, {"r", 0.0}, {"u", 1.0}, {"d", 0.0}, {"bo", false}, {"l", false}, {"ay", 0.0}, {"ap", 0.0}});
    return visitorPose(*g.lv, NAME).mode == FlyMode::Air;
  });
  ShipPose hostAfter = onHost<ShipPose>(g, [](Level& lv) { return shipPoseOf(lv); }, ShipPose());
  check(flew, std::string("its owner lifts off from its helm: the guest's game sees it in the air (") + flyModeName(visitorPose(*g.lv, NAME).mode) + ")");
  check(hostAfter.mode == FlyMode::Landed && glm::distance(hostBefore.p, hostAfter.p) < 0.01, "the host's own ship didn't move: each flown by its own");
  // set it down again and get up
  onHost<bool>(g, [&](Level& lv) { visitorLandNow(lv, NAME); Player* gp = hostPlayer(lv, NAME); if (gp) gp->riding = 0; return true; }, false);
  pump(g, 2, [] { return false; });
  // a waystone hop (sim/way_net.h): their own ship follows them to the Moon, coming down by the stone; the host's stays
  struct Hop { bool took = false; int realm = -1, mode = -1; bool hostSame = false; std::string said; };
  const Hop hop = onHost<Hop>(g, [&](Level& lv) {
    Hop o; Player* gp = hostPlayer(lv, NAME); const ShipPose hb = shipPoseOf(lv);
    const BodyCard* moon = bodyOfRealm(REALM_BODY0);
    WayStone to; to.realm = REALM_BODY0; to.place = moon ? moon->key : std::string("moon"); to.pos = ivec3(10, dimBase(DIM_OVERWORLD) + 90, 10); to.facing = 0;
    std::string said;
    o.took = gp && wayShipFollow(lv, *gp, to, &said); o.said = said;
    const ShipPose v = visitorPose(lv, NAME); o.realm = v.realm; o.mode = (int)v.mode;
    const ShipPose ha = shipPoseOf(lv); o.hostSame = ha.mode == hb.mode && ha.realm == hb.realm && glm::distance(ha.p, hb.p) < 0.01;
    return o; }, Hop());
  check(hop.took && hop.realm == REALM_BODY0 && hop.mode == (int)FlyMode::Air && hop.hostSame,
        "through a waystone to the Moon: their own ship follows them, coming down by the stone; the host's stays put (" + hop.said + ")");
  check(pump(g, 45, [&] { return visitorPose(*g.lv, NAME).realm == REALM_BODY0; }), "and the guest's game sees their ship over the Moon");
  // write-ahead: 4 diamonds thrown down; the file has them gone before the host can have them
  const int before = g.nc->stats.travellerWrites;
  g.me->inv[0].n -= 4;
  dropItem(*g.lv, g.me->realm, ItemStack("diamond", 4), g.me->pos + vec3(0, 1, 0));
  g.step(1.0 / 30);
  const int fileDia = travellerCount(travellerRead(NAME), "diamond");
  check(g.nc->stats.travellerWrites > (u64)before && fileDia == dia0 - 4, "the drop written to the file before it was sent (" + std::to_string(fileDia) + " diamonds in the file)");
  const bool hostGot = pump(g, 45, [&] { return onHost<int>(g, [](Level& lv) { int n = 0; for (auto& e : lv.entities()) if (!e->removed && e->type == "item") n += travellerCount(json{{"body", e->data}}, "diamond"); return n; }, 0) == 4; });
  check(hostGot, "the 4 diamonds lie in the friend's world");
  // the crash: no goodbye. The host lets them go when the line times out, keeping nothing; home takes back the file
  g.crash();
  printf("     (waiting for the host to notice the crash: up to 35 s)\n");
  const double t0 = nowSeconds(); bool gone = false;
  while (!gone && nowSeconds() - t0 < 40) { gone = onHost<bool>(g, [](Level& lv) { return hostPlayer(lv, NAME) == nullptr && visitorOwners(lv).empty(); }, false); if (!gone) std::this_thread::sleep_for(std::chrono::milliseconds(500)); }
  check(gone, "the host let them go, their ship with them");
  travellerReturnHome(home);   // (the game opening its own world after the crash)
  const int homeDia = homeCount(home, "diamond");
  const int hostKept = onHost<int>(g, [](Level& lv) { auto j = lv.loadPlayer(NAME); Player p; p.load(j); int n = 0; for (auto* v : {&p.inv, &p.armor, &p.tech, &p.ender}) n += itemsIn(*v, "diamond"); return n; }, -1);
  check(!travellerAway(home, NAME) && homeDia == dia0 - 4, "after the crash: home has everything but the 4 thrown down (" + std::to_string(homeDia) + ")");
  check(hostKept == 0, "the host's record of them keeps nothing they brought");
  check(homeDia + 4 + hostKept == dia0, "the ledger: home + the friend's world = what set out (nothing doubled, nothing lost)");
  // the host's disk: no visiting ship in its saves, its rooms wiped
  pump(g, 0, [] { return true; });
  std::this_thread::sleep_for(std::chrono::milliseconds(3500));
  const bool clean = onHost<bool>(g, [&](Level& lv) {
    lv.save(true);
    auto j = readJson(lv.folder / "level.json");
    std::error_code ec;
    return j && !(*j)["data"].contains("visitors") && !fs::exists(lv.folder / ("realm" + std::to_string(vr)), ec); }, false);
  check(clean, "the host's save holds no visiting ship, and its rooms are gone from the host's disk");
  // and again, leaving properly this time: the hold and the chest aboard come home exactly
  Guest g2;
  const bool in2 = g2.join(addr, pool);
  check(in2 && g2.nc->onTrip(), "back to the friend's world (a second trip)");
  if (in2) {
    const int start = homeCount(home, "diamond");
    pump(g2, 60, [&] { return visitorPose(*g2.lv, NAME).mode == FlyMode::Landed; });
    g2.me->inv[1].n -= 5;   // (5 iron thrown away: the host gets them)
    dropItem(*g2.lv, g2.me->realm, ItemStack("iron_ingot", 5), g2.me->pos + vec3(0, 1, 0));
    pump(g2, 2, [] { return false; });
    const int ironHome0 = homeCount(home, "iron_ingot");
    g2.leave();
    const int ironHome1 = homeCount(home, "iron_ingot");
    const int ironThere = onHost<int>(none, [](Level& lv) { int n = 0; for (auto& e : lv.entities()) if (!e->removed && e->type == "item") n += travellerCount(json{{"body", e->data}}, "iron_ingot");
                                                             Player p; p.load(lv.loadPlayer(NAME)); return n + bodyCount(p, "iron_ingot"); }, -1);
    check(!travellerAway(home, NAME) && homeCount(home, "diamond") == start, "a clean leave: home again, every diamond back (hold and chest aboard too)");
    check(ironHome0 == 20 && ironHome1 + ironThere == 20, strFormat("the iron thrown down: %d home, %d lying in the friend's world (picked up again or not, never both)", ironHome1, ironThere));
    check(homeCount(home, "gold_ingot") == 4, "the hold's gold home");
    const bool gone2 = [&] { const double t1 = nowSeconds(); bool ok = false; while (!ok && nowSeconds() - t1 < 10) { ok = onHost<bool>(g2, [](Level& lv) { return visitorOwners(lv).empty(); }, false); if (!ok) std::this_thread::sleep_for(std::chrono::milliseconds(200)); } return ok; }();
    check(gone2, "their ship left the host's world with them");
  }
  srv.stop();
}

int main(int argc, char** argv) {
  setvbuf(stdout, nullptr, _IOLBF, 0);
  std::string ud = (fs::current_path() / "build" / "tmp" / "dq-test-traveller").string();
  int port = -1; bool quick = false;   // (--port N, else a free port of this run's own: tools/test_ports.h)
  for (int i = 1; i < argc; i++) {
    std::string a = argv[i];
    if (a == "--userdir" && i + 1 < argc) ud = argv[++i];
    else if (a == "--port" && i + 1 < argc) port = std::atoi(argv[++i]);
    else if (a == "--quick") quick = true;
  }
  if (port < 0) port = dq_test::freePortBlock(1, 25690);
  std::error_code ec; fs::remove_all(ud, ec);
  CoreOptions co; co.server = true; co.userDirOverride = ud;
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }
  ThreadPool pool(2);
  fileTests();
  homeTests(&pool);
  hostSideTests();
  if (!quick) { std::error_code e2; for (auto& e : fs::directory_iterator(userSub("saves"), e2)) fs::remove_all(e.path(), e2); fs::remove_all(userSub("travellers"), e2); netTests(&pool, port); }
  printf("\n%d passed, %d failed\n", passes, fails);
  return fails ? 1 : 0;
}
