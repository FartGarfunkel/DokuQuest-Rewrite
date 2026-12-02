// tools/test_oxygen.cpp — air off the home world (sim/suit.h, sim/air_lines.h; tools/port/oxygen_tethers.py): each world's
// air (home breathes, the Moon none, Rust thin), the helmet's tank drained and filled at its rates, the ship's air line by
// its beam-down point, tether posts linking up to 16 blocks apart and carrying it down the chain (within 8 of a linked one
// you're on the line), a post broken cutting the line past it, the oxygenator running on redstone power as a source and
// filling its sealed room, the tanks and tech in the suit's numbers and the stats panel, and the crew's air warnings.
// Headless (no GL). Run: build/test_oxygen
#include "core/init.h"
#include "core/registry.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/suit.h"
#include "sim/air_lines.h"
#include "sim/visor.h"
#include "sim/gear_stats.h"
#include "sim/ship_alerts.h"
#include "sim/tech.h"
#include "sim/rooms.h"
#include "gen/space_bodies.h"
#include "world/world.h"
#include "world/dims.h"
#include <cstdio>
#include <thread>

using namespace dq;
static int passes = 0, fails = 0;
static void check(bool ok, const std::string& what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str()); (ok ? passes : fails)++; }
static std::string F(float v) { char b[32]; snprintf(b, sizeof b, "%.2f", v); return b; }
static bool near(float a, float b, float e = 0.05f) { return std::fabs(a - b) <= e; }

int main(int argc, char** argv) {
  std::string ud = "build/scratch/dq-test-oxygen";
  for (int i = 1; i < argc; i++) if (std::string(argv[i]) == "--userdir" && i + 1 < argc) ud = argv[++i];
  fs::remove_all(ud);
  CoreOptions co; co.server = true; co.userDirOverride = ud;
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }
  const Registry& R = reg();
  for (const char* k : {"tether_post", "oxygenator", "oxygenator_on"}) check(R.blockId(k) != 0, std::string("the block ") + k);
  for (const char* k : {"tether_post", "oxygenator", "mod_o2_tank", "mod_o2_tank_large", "mod_o2_tank_hp", "tech_rebreather", "tech_emergency_air"})
    check(R.item(k) != nullptr, std::string("the item ") + k);

  printf("[each world's air]\n");
  check(realmAir(REALM_MAIN) == PlaceAir::Breathable, "the home world breathes");
  check(bodyOfRealm(5) && bodyOfRealm(5)->key == "moon" && realmAir(5) == PlaceAir::None, "the Moon has no air");
  check(realmAir(6) == PlaceAir::Thin, "Rust's is thin");
  check(realmAir(REALM_SHIP) == PlaceAir::None, "open space round the ship has none");

  ThreadPool pool(2); EventBus bus;
  fs::create_directories(fs::path(ud) / "saves");
  LevelInfo li; li.name = "Oxy"; li.seedText = "oxygen"; li.mode = "survival";
  auto lv = Level::create(fs::path(ud) / "saves", li, &pool, &bus);
  lv->info.data["ship"] = json{{"power", true}, {"orbit", "moon"}, {"level", 4}};
  const int MOON = 5;
  World& w = lv->world(MOON);
  const int Y = dimBase(DIM_OVERWORLD) + 230;   // (a platform high over the land: nothing in the way)
  auto loaded = [&] { for (int cx = -2; cx <= 8; cx++) for (int cz = -2; cz <= 2; cz++) if (!w.chunk(DIM_OVERWORLD, cx, cz)) return false; return true; };
  const double t0 = nowSeconds();
  while (!loaded() && nowSeconds() - t0 < 180) { w.stream({{vec3(60, Y, 0), 6, false}}, 20); w.pumpMain(20); std::this_thread::sleep_for(std::chrono::milliseconds(5)); }
  check(loaded(), "the Moon's land round the landing site loads");
  const BlockId stone = R.blockId("stone");
  for (int x = -6; x <= 120; x++) for (int z = -6; z <= 6; z++) { w.setBlock(x, Y, z, stone); for (int y = Y + 1; y < Y + 8; y++) w.setBlock(x, y, z, AIR); }
  auto pl = std::make_unique<Player>();
  pl->name = "Tester"; pl->realm = MOON; pl->pos = vec3(60.5f, Y + 1, 0.5f);
  Player& p = *static_cast<Player*>(lv->spawn(std::move(pl)));
  p.realm = MOON; p.suit.resize(3);
  p.suit[0] = ItemStack("patchwork_helmet", 1); p.suit[1] = ItemStack("patchwork_suit", 1);
  auto at = [&](float x) { p.pos = vec3(x, Y + 1, 0.5f); };
  auto breathe = [&](float secs) { bool own = false; for (int i = 0; i < (int)(secs * 20 + 0.5f); i++) own = suitBreathe(*lv, p, 0.05f, false); return own; };

  printf("[the tank: drained and filled]\n");
  at(60.5f); p.suitTank = -1; breathe(0.05f); p.suitTank = 120;
  breathe(10);
  check(near(p.suitTank, 110, 0.1f) && p.visorDown && (p.airFlags & AIR_VISOR) && !(p.airFlags & AIR_LINE), "on the Moon away from any air: a second a second (" + F(p.suitTank) + " of 120 left after 10 s), the visor down");
  p.suit[1].clear(); p.suitTank = 100; breathe(10);
  check(near(p.suitTank, 80, 0.1f), "a helmet with no sealed suit under it leaks: twice as fast (" + F(p.suitTank) + ")");
  p.suit[1] = ItemStack("patchwork_suit", 1);
  {
    p.realm = 6; p.suitTank = 100; breathe(10);
    check(near(p.suitTank, 97.5f, 0.1f), "Rust's thin air: a quarter as fast (" + F(p.suitTank) + " after 10 s)");
    p.realm = REALM_MAIN; p.suitTank = 20; breathe(1);
    check(near(p.suitTank, 50, 0.2f), "home: good air fills the tank a quarter of it a second (" + F(p.suitTank) + ")");
    p.realm = MOON;
  }
  p.suitTank = 90; breathe(30.5f);
  check(p.airFlags & AIR_HALF, "under half: the others are told");
  p.suitTank = 29; breathe(0.1f);
  check((p.airFlags & AIR_LOW) && near(p.airPct, 24, 1.5f), "under a quarter: AIR LOW (" + std::to_string(p.airPct) + "%)");
  {   // the helmet shows it (sim/visor.h): on its visor in first person, on the light bar on its back to everyone
    printf("[the helmet's visor and its O2 light bar]\n");
    const VisorReadout V = visorReadout(lv.get(), p, 0.25);
    check(V.on && V.band == O2_RED && V.lit && V.sealed && V.place == "NONE" && V.warn == "AIR LOW" && near(V.air, 0.24f, 0.02f) && !V.line,
          "the visor: the tank under a quarter, red, AIR LOW across the top, sealed, no air out here (" + F(V.air) + ")");
    check(!visorReadout(lv.get(), p, 0.75).lit && visorReadout(lv.get(), p, 0.25).warnGlow > 0.95f && visorReadout(lv.get(), p, 2.25).warnGlow < 0.65f,
          "low, its cells pulse once a second; the warning swells with the chime, every four seconds");
    const O2Bar b0 = o2Bar(p.airPct, p.airFlags, 0.25), b1 = o2Bar(p.airPct, p.airFlags, 0.75);
    check(b0.cells == 2 && b0.band == O2_RED && b0.lit && !b1.lit, "the light bar on its back from what the others are told: 2 of 5 cells, red, blinking once a second");
    const O2Bar full = o2Bar(100, 0, 0.75), half = o2Bar(45, AIR_VISOR | AIR_HALF, 0.75), line = o2Bar(20, AIR_VISOR | AIR_LINE, 0.75), dry = o2Bar(0, AIR_HELD, 0.25);
    check(full.cells == 5 && full.band == O2_GOOD && full.lit && half.cells == 3 && half.band == O2_AMBER && half.lit, "full: five green; under half: amber, steady");
    check(line.band == O2_GOOD && line.lit && dry.cells == 0 && dry.band == O2_RED, "on an air line it's filling, never red; the tank dry: none lit");
    check(o2Band(0.6f, false) == O2_GOOD && o2Band(0.49f, false) == O2_AMBER && o2Band(0.24f, false) == O2_RED && o2Band(0.1f, true) == O2_GOOD, "the bands: amber under half, red under a quarter (as the suit's warnings)");
    Player bare; bare.suit.resize(3);
    check(!visorReadout(lv.get(), bare, 0).on, "no helmet: no visor (the plain HUD)");
  }
  p.suitTank = 0.02f; const bool own = breathe(0.5f);
  check(own && (p.airFlags & AIR_HELD), "the tank dry: your own breath, the held breath before choking");
  p.mode = "creative"; p.suitTank = 50; breathe(5); p.mode = "survival";
  check(p.suitTank >= 50, "creative: nothing drawn");

  printf("[the ship's air line]\n");
  const auto ship = shipAirPoints(*lv, MOON);
  check(ship.size() == 1 && std::hypot(ship[0].x - 0.5f, ship[0].z - 0.5f) < 0.01f && near(ship[0].y, Y + 2.f, 0.01f),
        "in orbit over the Moon: its beam-down point at the landing site's ground (" + (ship.empty() ? std::string("none") : F(ship[0].x) + " " + F(ship[0].y) + " " + F(ship[0].z)) + ")");
  at(10.5f); p.suitTank = 50; breathe(1);
  check(near(p.suitTank, 60, 0.2f) && (p.airFlags & AIR_LINE) && tetherOf(*lv, p).kind == AirKind::Ship, "10 blocks from it: on the line, the tank fills 10 s of air a second (" + F(p.suitTank) + ")");
  at(15.5f); p.suitTank = 119; breathe(3);
  check(near(p.suitTank, 120, 0.01f), "...and holds full, not a breath drawn");
  at(17.5f); breathe(0.05f);
  check(!tetherOf(*lv, p).on() && !(p.airFlags & AIR_LINE), "17 blocks out: off the line");
  lv->info.data["ship"]["orbit"] = "rust";
  at(5.5f); breathe(0.05f);
  check(shipAirPoints(*lv, MOON).empty() && !tetherOf(*lv, p).on(), "the ship gone to Rust: no line from it on the Moon");
  lv->info.data["ship"]["orbit"] = "moon";

  printf("[tether posts]\n");
  const BlockId post = R.blockId("tether_post");
  auto setPost = [&](int x) { w.setBlock(x, Y + 1, 0, post); };
  for (int x : {14, 28, 42, 56}) setPost(x);
  setPost(56 + 17);   // (too far from the last)
  auto liveAt = [&](int x) { for (const AirNode& n : airNet(*lv, MOON).nodes) if (n.kind == AirKind::Post && n.cell == ivec3(x, Y + 1, 0)) return n.live; return false; };
  check(liveAt(14) && liveAt(28) && liveAt(42) && liveAt(56), "posts 14 apart from the ship's point: every one linked down the chain");
  check(!liveAt(73), "a post 17 past the last: not linked (16 at most)");
  {
    const AirNet& N = airNet(*lv, MOON); int fromOk = 0;
    for (const AirNode& n : N.nodes) if (n.kind == AirKind::Post && n.live && n.from >= 0 && glm::distance(N.nodes[n.from].at, n.at) <= airline::LINK + 0.01f) fromOk++;
    check(fromOk == 4, "each linked post's cord runs back to the one it takes its air from, within 16");
  }
  at(62.5f); p.suitTank = 70; breathe(1);
  check((p.airFlags & AIR_LINE) && near(p.suitTank, 80, 0.2f), "6 blocks past the last post: on the line, filling (" + F(p.suitTank) + ")");
  at(66.5f); breathe(0.05f);
  check(!tetherOf(*lv, p).on(), "10 blocks past it: off");
  at(62.5f); breathe(0.05f);
  w.setBlock(28, Y + 1, 0, AIR);   // broken
  breathe(0.05f);
  check(!liveAt(42) && !liveAt(56) && liveAt(14), "a post broken: the line past it is cut, the one before it still linked");
  check(!(p.airFlags & AIR_LINE), "...and the player out at its end is off the line");
  const float cutAt = p.suitTank; breathe(2);
  check(p.suitTank < cutAt - 1.5f, "...drawing on the tank again (" + F(p.suitTank) + ")");

  printf("[the oxygenator]\n");
  const BlockId oxy = R.blockId("oxygenator"), oxyOn = R.blockId("oxygenator_on");
  w.setBlock(50, Y + 1, 0, oxy);
  for (int i = 0; i < 20; i++) lv->tick(0.05);
  check(w.getBlock(50, Y + 1, 0) == oxy && !liveAt(56), "an oxygenator with no power: idle, no source");
  w.setBlock(50, Y + 1, 1, R.blockId("redstone_block"));
  for (int i = 0; i < 20; i++) lv->tick(0.05);
  check(w.getBlock(50, Y + 1, 0) == oxyOn, "a redstone block beside it: it runs");
  check(liveAt(42) && liveAt(56), "running: the posts near it carry its air again");
  at(62.5f); breathe(0.5f);
  check((p.airFlags & AIR_LINE), "...and the player at the line's end is back on it");
  w.setBlock(50, Y + 1, 1, AIR);
  for (int i = 0; i < 20; i++) lv->tick(0.05);
  check(w.getBlock(50, Y + 1, 0) == oxy && !liveAt(56), "its power taken away: idle again");
  // a sealed room on the Moon with an oxygenator in it, powered through its wall
  {
    const int x0 = 100, x1 = 106, z0 = -3, z1 = 3, y0 = Y, y1 = Y + 5;
    for (int x = x0; x <= x1; x++) for (int y = y0; y <= y1; y++) for (int z = z0; z <= z1; z++)
      w.setBlock(x, y, z, (x == x0 || x == x1 || y == y0 || y == y1 || z == z0 || z == z1) ? stone : AIR);
    w.setBlock(102, Y + 1, 0, oxy);
    w.setBlock(101, Y + 1, 0, R.blockId("redstone_block"));   // (its power, beside it)
    for (int i = 0; i < 20; i++) lv->tick(0.05);
    p.pos = vec3(104.5f, Y + 1, 1.5f);
    check(w.getBlock(102, Y + 1, 0) == oxyOn && placeAir(*lv, p) == PlaceAir::Breathable, "a sealed room with an oxygenator running in it: good air");
    p.suitTank = 60; breathe(1);
    check(near(p.suitTank, 90, 0.5f), "...the tank fills as in any good air (" + F(p.suitTank) + ")");
    w.setBlock(103, Y + 5, 0, AIR);   // a hole in the roof
    check(placeAir(*lv, p) == PlaceAir::None, "a hole in its roof: the room's air gone");
    w.setBlock(103, Y + 5, 0, stone);
    w.setBlock(101, Y + 1, 0, AIR);
    for (int i = 0; i < 20; i++) lv->tick(0.05);
    check(w.getBlock(102, Y + 1, 0) == oxy && placeAir(*lv, p) == PlaceAir::None, "sealed again but the oxygenator without power: no air");
  }

  printf("[bigger tanks and tech]\n");
  at(60.5f);
  const float base = suitOf(p).airMax;
  p.suit[1].tag = json{{"mods", json::array({"mod_o2_tank"})}};
  check(near(suitOf(p).airMax, base + 60), "an Oxygen Tank in the suit's socket: 60 s more (" + F(suitOf(p).airMax) + ")");
  auto hasSrc = [&](const StatLine& L, const std::string& what, float v) { for (auto& s : L.src) if (s.what.find(what) != std::string::npos && near(s.v, v)) return true; return false; };
  check(hasSrc(statAir(p), "Oxygen Tank", 60) && hasSrc(statAir(p), "Helmet's tank", base) && near(statAir(p).total, AIR_MAX + base + 60), "the stats panel shows where the air comes from: the helmet's and the tank's");
  p.suit[1].tag = json{{"mods", json::array({"mod_o2_tank_large"})}};
  check(near(suitOf(p).airMax, base + 120), "a Large Oxygen Tank: 120 s more");
  p.suit[1].tag = json{{"mods", json::array({"mod_o2_tank_hp", "mod_air_reserve"})}};
  check(near(suitOf(p).airMax, (base + 180) * 1.5f) && hasSrc(statAir(p), "Air Reserve", (base + 180) * 0.5f), "a Pressure Oxygen Tank with the Air Reserve Module: (120 + 180) x 1.5 (" + F(suitOf(p).airMax) + ")");
  p.suit[1].tag = json();
  p.suit[0].clear();
  p.suit[1].tag = json{{"mods", json::array({"mod_o2_tank"})}};
  check(suitOf(p).airMax == 0, "a tank with no helmet holds nothing");
  p.suit[0] = ItemStack("patchwork_helmet", 1); p.suit[1].tag = json();
  p.tech.resize(TECH_SLOTS);
  p.tech[TECH_HEAD] = ItemStack("tech_rebreather", 1);
  check(techFitted(p, TECH_HEAD) && near(suitOf(p).airUse, 0.7f), "the Rebreather in the head slot: 30% less air used");
  p.suitTank = 100; breathe(10);
  check(near(p.suitTank, 93, 0.1f), "...10 s on the Moon draws 7 s of air (" + F(p.suitTank) + ")");
  check(hasSrc(statAir(p), "Rebreather", base / 0.7f - base), "...and the panel counts the seconds it adds");
  p.tech[TECH_HEAD] = ItemStack("tech_emergency_air", 1);
  check(near(suitOf(p).reserveMax, 45) && hasSrc(statAir(p), "Emergency Air", 45), "Emergency Air: a 45 s reserve, on the panel");
  p.suitReserve = -1; p.suitTank = 0.04f; breathe(0.2f);
  check(p.suitTank > 40 && p.suitReserve < 1 && !(p.airFlags & AIR_HELD), "the tank runs dry: the reserve opens by itself (" + F(p.suitTank) + " in the tank)");
  p.realm = REALM_MAIN; breathe(4); p.realm = MOON;
  check(near(p.suitReserve, 45, 0.1f), "good air fills the reserve again");
  p.suitTank = 100; techHeadPress(*lv, p);
  check(near(p.suitTank, 120, 0.01f) && near(p.suitReserve, 25, 0.1f), "its button: the reserve into the tank now, what fits (" + F(p.suitReserve) + " left)");
  p.tech[TECH_HEAD].clear();

  printf("[the crew's warnings]\n");
  {
    auto q = std::make_unique<Player>(); q->name = "Crewmate"; q->realm = MOON; q->pos = vec3(200, Y + 1, 0);
    Player& c = *static_cast<Player*>(lv->spawn(std::move(q)));
    c.airFlags = AIR_VISOR | AIR_HALF | AIR_LOW; c.airPct = 20;
    bool helm = false, tablet = false;
    for (const ShipAlert& a : shipAlerts(*lv, nullptr)) helm |= a.key == "crewair" && a.level == SHIP_WARNING && a.text.find("CREWMATE") != std::string::npos;
    for (const ShipAlert& a : shipAlerts(*lv, &p)) tablet |= a.key == "crewair";
    check(helm && tablet, "a crewmate's air low: on the helm's alerts and every other tablet");
    c.airFlags |= AIR_LINE;
    helm = false; for (const ShipAlert& a : shipAlerts(*lv, nullptr)) helm |= a.key == "crewair";
    check(!helm, "...not while they're on the line, filling");
  }

  printf("TEST DONE passes=%d fails=%d\n", passes, fails);
  return fails;
}
