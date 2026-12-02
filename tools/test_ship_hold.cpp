// tools/test_ship_hold.cpp — the ship's hold (sim/ship_hold.h) and wreck salvage by the open-space reference's own tables
// (sim/ship_salvage.h, data/space/salvage.json). The hold: 40 slots on the scout, one more for each cargo point above
// the scout's and each storage slot token, up to the class's cap (60), 16 for each cargo rack fitted (up to 10), 6 in the
// broken scout's locker; a kit locker aboard opens it, nothing else does; things stowed and taken; kept through a save
// and a reload; an old save's locker emptied into it; a guest's change taken slot by slot, a stale one refused. Salvage:
// 10,000 rolls of each table match the reference's numbers within 2 points (the little wreck's one pick of four, the
// corvette wreck's 10/40/100, the crashed containers' picks, the classes by wealth and each class's slot token).
//   test_ship_hold [--userdir DIR]       exit code 0 = everything passed
#include "core/init.h"
#include "core/registry.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/ship.h"
#include "sim/ship_builder.h"
#include "sim/ship_hold.h"
#include "sim/ship_modules.h"
#include "sim/ship_salvage.h"
#include "common/seeds.h"
#include "core/tech_modules.h"
#include "world/dims.h"
#include "world/world.h"
#include <cstdio>
#include <map>
#include <thread>

using namespace dq;

static int fails = 0, passes = 0;
static void check(bool ok, const std::string& what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str()); (ok ? passes : fails)++; }
static EventBus bus;

static bool near2(double got, double want) { return std::fabs(got - want) <= 0.02; }
static std::string pct(double v) { return strFormat("%.1f%%", v * 100); }

// the share of 10,000 rolls in which each line of a table was given
static std::map<std::string, double> shares(const std::string& table, int n = 10000) {
  std::map<std::string, double> m;
  for (int i = 0; i < n; i++) for (const std::string& l : salvageRoll(table, seeds::child(0xC0FFEE, (u64)i, Purpose::Loot)).lines) m[l] += 1.0 / n;
  return m;
}

static void holdSizes() {
  printf("-- the hold's size\n");
  ShipAssembly S; const bool scout = shipAssembly("scout", 0, S);
  check(scout && shipHoldSlotsOf(S, 0) == 40, "the scout's hold: 40 slots, the reference's corvette at its least (" + std::to_string(shipHoldSlotsOf(S, 0)) + ")");
  ShipAssembly P = S; PlacedModule m;
  if (shipPlace("cargo_pod_box", 0, m, 0, 2, "top")) P.mounts.push_back(m);
  check(shipHoldSlotsOf(P, 0) == 46, "a box cargo pod more (cargo 6): 46 slots (" + std::to_string(shipHoldSlotsOf(P, 0)) + ")");
  check(shipHoldSlotsOf(P, 3) == 49 && shipHoldSlotsOf(P, 100) == 60, "storage slot tokens add one each, up to the class's cap of 60");
  ShipAssembly R = S; PlacedModule r;
  for (int i = 0; i < 2; i++) if (shipPlace("cargo_rack", 0, r, 0, 2, "top")) R.mounts.push_back(r);
  check(shipHoldSlotsOf(R, 0) == 46 + 32, "two cargo racks: 16 slots each over the ship's own (" + std::to_string(shipHoldSlotsOf(R, 0)) + ")");
  for (int i = 0; i < 12; i++) R.mounts.push_back(r);
  check(shipHoldSlotsOf(R, 100) == 60 + 160, "racks count up to ten: 160 over the class's 60 (" + std::to_string(shipHoldSlotsOf(R, 100)) + ")");
}

static void salvageOdds() {
  printf("-- salvage by the reference's tables (10,000 rolls each)\n");
  {   // the little wreck: one pick of four, 100/100/100/50
    auto m = shares("little_wreck");
    const double t = 2.0 / 7, h = 1.0 / 7;
    check(near2(m["little_wreck#0"], t) && near2(m["little_wreck#1"], t) && near2(m["little_wreck#2"], t) && near2(m["little_wreck#3"], h),
          "a little wreck: tech, scrap goods, scrap tech each " + pct(t) + ", the locator " + pct(h) + " (" + pct(m["little_wreck#0"]) + " " + pct(m["little_wreck#1"]) + " " + pct(m["little_wreck#2"]) + " " + pct(m["little_wreck#3"]) + ")");
  }
  {   // the corvette wreck: every line on its own, 10 / 40 / 100
    auto m = shares("corvette_wreck");
    check(near2(m["corvette_wreck#0"], 0.10) && near2(m["corvette_wreck#1"], 0.40) && near2(m["corvette_wreck#2"], 1.0),
          "a corvette wreck: a salvage product 10%, working parts 40%, cosmetic parts always (" + pct(m["corvette_wreck#0"]) + " " + pct(m["corvette_wreck#1"]) + " " + pct(m["corvette_wreck#2"]) + ")");
  }
  for (const char* t : {"crash_container_s", "crash_container_m"}) {   // one pick weighted by the reference's chances
    auto j = readJson(dataDir() / "space" / "salvage.json");
    const json& L = (*j)["tables"][t]["lines"];
    double sum = 0; for (const json& l : L) sum += l.value("chance", 0.0);
    auto m = shares(t);
    bool ok = true; std::string worst;
    for (size_t i = 0; i < L.size(); i++) {
      const double want = L[i].value("chance", 0.0) / sum, got = m[std::string(t) + "#" + std::to_string(i)];
      if (!near2(got, want)) { ok = false; worst += " #" + std::to_string(i) + " " + pct(got) + "/" + pct(want); }
    }
    check(ok, std::string("a ") + t + ": each line as often as its weight (" + std::to_string(L.size()) + " lines)" + worst);
  }
  {   // a one-pick table gives one line of its own; our space-era goods come from their own pick beside it ("also")
    auto own = [](const std::string& t, u64 s) { int n = 0; for (const std::string& l : salvageRoll(t, s).lines) n += l.rfind(t + "#", 0) == 0; return n; };
    bool one = true; for (u64 s = 1; s < 200; s++) one = one && own("crash_container_s", s) == 1 && own("little_wreck", s) == 1 && own("crash_container_m", s) == 1;
    check(one, "a one-pick table gives one line of its own");
    auto m = shares("little_wreck"); double space = 0; for (auto& [k, v] : m) if (k.rfind("little_wreck_space#", 0) == 0 && k != "little_wreck_space#4") space += v;
    check(space > 0.20 && space < 0.32, "the space era's goods still turn up beside a little wreck's pick (" + pct(space) + ", about 120 of 470)");
  }
  {   // the reference's sums (its own numbers, not the data read back): the small container's 221, the medium's 154
    auto j = readJson(dataDir() / "space" / "salvage.json");
    double s = 0, m = 0; for (const json& l : (*j)["tables"]["crash_container_s"]["lines"]) s += l.value("chance", 0.0);
    for (const json& l : (*j)["tables"]["crash_container_m"]["lines"]) m += l.value("chance", 0.0);
    check(s == 221 && m == 154, "the crashed containers' weights are the reference's (" + std::to_string((int)s) + ", " + std::to_string((int)m) + ")");
  }
  {   // the classes by wealth
    const std::map<std::string, std::vector<double>> want = {{"poor", {.60, .30, .10, 0}}, {"average", {.49, .35, .15, .01}}, {"wealthy", {.30, .40, .28, .02}}};
    for (auto& [w, odds] : want) {
      std::map<char, double> got;
      for (int i = 0; i < 10000; i++) got[salvageClass(seeds::child(77, (u64)i, Purpose::Loot), w)] += 1e-4;
      check(near2(got['C'], odds[0]) && near2(got['B'], odds[1]) && near2(got['A'], odds[2]) && near2(got['S'], odds[3]),
            "a " + w + " system's found ships: C/B/A/S " + pct(got['C']) + " " + pct(got['B']) + " " + pct(got['A']) + " " + pct(got['S']));
    }
    check(salvageWealth(REALM_MAIN) == "poor" && salvageWealth(REALM_BODY0) == "poor", "the home system's wrecks are a poor system's");
  }
  {   // each class's storage slot token: C 20%, B 35%, A 65%, S always
    bool ok = true; std::string got;
    const std::map<std::string, double> want = {{"c", .20}, {"b", .35}, {"a", .65}, {"s", 1.0}};
    for (auto& [c, w] : want) { auto m = shares("ship_class_" + c); got += " " + c + " " + pct(m["ship_class_" + c + "#0"]); ok &= near2(m["ship_class_" + c + "#0"], w); }
    check(ok, "a scrapped ship's slot token by its class:" + got);
    // and its six tech modules, rolled of its own class: 80 / 30, 40, 45, 50 four times / 80
    const std::map<std::string, double> mid = {{"c", .30}, {"b", .40}, {"a", .45}, {"s", .50}};
    bool techOk = true, clsOk = true; std::string tg;
    for (auto& [c, w] : mid) {
      auto m = shares("ship_class_" + c);
      const std::string t = "ship_class_" + c + "#";
      techOk &= near2(m[t + "1"], .80) && near2(m[t + "6"], .80);
      for (int k = 2; k <= 5; k++) techOk &= near2(m[t + std::to_string(k)], w);
      tg += " " + c + " " + pct(m[t + "1"]) + "/" + pct(m[t + "3"]);
      for (int i = 0; i < 300; i++)
        for (const ItemStack& it : salvageRoll("ship_class_" + c, seeds::child(9, (u64)i, Purpose::Loot)).items) {
          const TechRoll r = rollTechModule(techModuleOf(it));
          if (!r.ok() || r.target != "ship" || techClassLetter(r.cls) != (char)std::toupper(c[0])) clsOk = false;
        }
    }
    check(techOk, "its tech modules as the reference's lines:" + tg);
    check(clsOk, "each a rolled ship module of the found ship's own class");
  }
  {   // the wrecks of the worlds: a lander's and a probe's are little wrecks, a crashed hull a ship's wreck with its class
    int little = 0, ship = 0, classed = 0, cockpits = 0;
    for (int i = 0; i < 2000; i++) {
      const ivec3 at(i * 13, 1650 + i % 5, -i * 29);
      const SalvageLoot a = wreckLoot(4242, REALM_BODY0, at, "little_wreck"), b = wreckLoot(4242, REALM_BODY0 + 1, at, "ship_wreck");
      int own = 0; for (const std::string& l : a.lines) own += l.rfind("little_wreck#", 0) == 0;
      little += own == 1;
      ship += !b.lines.empty(); classed += b.cls != 0;
      for (const ItemStack& it : b.items) { std::string mm, cc; if (shipPartOf(it, mm, cc) && shipModule(mm) && shipModule(mm)->kind == "cockpit") cockpits++; }
    }
    check(little == 2000 && ship == 2000 && classed == 2000 && cockpits == 0, "breaking each wreck kind: a little wreck one pick, a crashed hull its table and its class, no cockpits on the ground");
    int lander = 0, probe = 0, hull = 0;
    for (const BlockDef& b : reg().blocks) { if (b.key == "lander_wreck") lander = b.str("salvage") == "little_wreck"; if (b.key == "crashed_probe") probe = b.str("salvage") == "little_wreck"; if (b.key == "crashed_hull") hull = b.str("salvage") == "ship_wreck"; }
    check(lander && probe && hull, "the lander's and the probe's wreckage are little wrecks, the crashed hull a ship's");
  }
}

int main(int argc, char** argv) {
  setvbuf(stdout, nullptr, _IOLBF, 0);
  std::string ud = (fs::current_path() / "build" / "tmp" / "dq-test-ship-hold").string();
  for (int i = 1; i < argc; i++) if (std::string(argv[i]) == "--userdir" && i + 1 < argc) ud = argv[++i];
  std::error_code ec; fs::remove_all(ud, ec);
  CoreOptions co; co.server = true; co.userDirOverride = ud;
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }
  holdSizes();
  salvageOdds();

  printf("-- the hold in a world\n");
  ThreadPool pool(2);
  LevelInfo li; li.name = "HoldTest"; li.seedText = "hold";
  li.rules = json{{"shipStart", true}, {"shipDesign", "scout"}, {"mobSpawning", false}};
  fs::path folder;
  {
    auto L = Level::create(userSub("saves"), li, &pool, &bus);
    folder = L->folder;
    L->info.data["ship"]["level"] = 0;
    check(shipHoldSlots(*L) == 6, "the broken scout's locker holds 6 till the cargo repair (" + std::to_string(shipHoldSlots(*L)) + ")");
    L->info.data["ship"]["level"] = 8;
    check(shipHoldSlots(*L) == 40 && shipHoldItems(*L).size() == 40, "mended: the scout's 40 slots (" + std::to_string(shipHoldSlots(*L)) + ")");
    const BlockDef& locker = reg().block(reg().blockId("sk_kit_locker"));
    const BlockDef& crate = reg().block(reg().blockId("sk_cargo_crate"));
    check(shipHoldAt(*L, locker, REALM_SHIP) && !shipHoldAt(*L, locker, REALM_BODY0) && !shipHoldAt(*L, crate, REALM_SHIP),
          "a kit locker aboard opens the hold; on the Moon it's a locker of its own, and a cargo crate is a crate");
    check(shipHoldPut(*L, ItemStack("iron_ingot", 100)).empty() && shipHoldCount(*L, "iron_ingot") == 100 && shipHoldPut(*L, ItemStack("ship_scrap", 5)).empty(), "stowed: 100 iron, 5 scrap");
    // taken out again (as the screen does: a slot emptied)
    json& h = shipHoldItems(*L);
    for (json& j : h) if (!j.is_null() && ItemStack::fromJson(j).id == "ship_scrap") { j = nullptr; break; }
    check(shipHoldCount(*L, "ship_scrap") == 0 && shipHoldCount(*L, "iron_ingot") == 100, "taken: the scrap out, the iron still in");
    // an old save's locker aboard, with things of its own: emptied into the hold the first time it's opened
    World& w = L->world(REALM_SHIP);
    const int Y = dimBase(DIM_OVERWORLD) + 150;
    for (int t = 0; t < 600 && !w.isLoaded(60, Y, 60); t++) { w.stream({{vec3(60, Y, 60), 1, false}}, 8); std::this_thread::sleep_for(std::chrono::milliseconds(20)); }
    w.setBlock(60, Y, 60, reg().blockId("sk_kit_locker"));
    json e = {{"type", "chest"}, {"items", json::array()}}; for (int i = 0; i < 27; i++) e["items"].push_back(nullptr);
    e["items"][3] = ItemStack("copper_ingot", 7).toJson();
    w.setBlockEntity(60, Y, 60, e);
    Player me; me.name = "Tester"; me.realm = REALM_SHIP;
    shipHoldOpened(*L, me, ivec3(60, Y, 60));
    const json* after = w.blockEntity(60, Y, 60);
    const int page = shipHoldPageOf(w, ivec3(60, Y, 60));
    check(shipHoldCount(*L, "copper_ingot") == 7 && after && (*after)["items"][3].is_null(), "an old save's locker: its 7 copper moved into the hold");
    { bool onPage = false; const json& H0 = shipHoldItems(*L);
      for (int k = page * 27; k < page * 27 + 27 && k < (int)H0.size(); k++) onPage |= ItemStack::fromJson(H0[(size_t)k]).id == "copper_ingot";
      check(onPage, "  ...onto its own page's shelves (page " + std::to_string(page) + ")"); }
    // a second locker aboard gets the next page; the first broken, its page free again for the next
    w.setBlock(62, Y, 60, reg().blockId("sk_kit_locker"));
    shipHoldOpened(*L, me, ivec3(62, Y, 60));
    const int page2 = shipHoldPageOf(w, ivec3(62, Y, 60));
    w.setBlock(60, Y, 60, AIR); w.setBlockEntity(60, Y, 60, json());
    w.setBlock(64, Y, 60, reg().blockId("sk_kit_locker"));
    shipHoldOpened(*L, me, ivec3(64, Y, 60));
    check(page2 == page + 1 && shipHoldPageOf(w, ivec3(64, Y, 60)) == page, "each locker aboard its own page of 27 (" + std::to_string(page) + ", " + std::to_string(page2) + "); a locker taken away frees its page for the next");
    // tokens
    const int got = shipHoldAddSlots(*L, 5);
    check(got == 5 && shipHoldSlots(*L) == 45, "five storage slot tokens: 45 slots (" + std::to_string(shipHoldSlots(*L)) + ")");
    check(shipHoldAddSlots(*L, 100) == 15 && shipHoldSlots(*L) == 60, "more: up to the class's cap of 60");
    // a guest's change, as the host takes it: slot by slot, a stale one refused
    Player g; g.name = "Guest"; g.realm = REALM_SHIP;
    json& H = shipHoldItems(*L);
    json changes = json::array();   // (the iron fills two slots: a stack of 64 and 36)
    for (size_t i = 0; i < H.size(); i++) if (!H[i].is_null() && ItemStack::fromJson(H[i]).id == "iron_ingot") changes.push_back(json::array({(int)i, H[i], nullptr}));
    changes.push_back(json::array({40, nullptr, ItemStack("gold_coin", 3).toJson()}));
    check(shipHoldApply(*L, g, changes) == (int)changes.size() &&
          shipHoldCount(*L, "iron_ingot") == 0 && shipHoldCount(*L, "gold_coin") == 3, "a guest's change: the iron taken out, three coins put in");
    check(shipHoldApply(*L, g, json::array({json::array({40, nullptr, ItemStack("diamond", 9).toJson()})})) == 0 && shipHoldCount(*L, "diamond") == 0,
          "a stale one refused: slot 40 holds the coins now, not what the guest saw");
    g.realm = REALM_MAIN;
    check(shipHoldApply(*L, g, json::array({json::array({41, nullptr, ItemStack("diamond", 9).toJson()})})) == 0, "nor from a guest not aboard");
    L->save(true);
    L->close();
  }
  {
    auto L = Level::open(folder, &pool, &bus);
    check(L && shipHoldCount(*L, "copper_ingot") == 7 && shipHoldCount(*L, "gold_coin") == 3 && shipHoldSlots(*L) == 60, "saved and opened again: the hold and its slots as they were");
    if (L) L->close();
  }
  printf("\n%d passed, %d failed\n", passes, fails);
  return fails ? 1 : 0;
}
