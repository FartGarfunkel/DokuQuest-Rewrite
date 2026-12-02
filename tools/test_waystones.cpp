// tools/test_waystones.cpp — the waystones' network across the universe (sim/way_net.h): the address and the network's
// rules (one to a base, what a hop costs, the stones you know, the nearest first), a gate opened from the home world to a
// stone on the Moon and walked through both ways (another realm, the far side loaded, a step seamless), the gate shut once
// nobody's near, a broken stone leaving the network, the station's own stone (in every station's plan, its gate with room,
// in your network once you're aboard), one aboard the ship, and the records kept over a save.
//   test_waystones [--userdir DIR]      exit code 0 = everything passed
#include "core/init.h"
#include "core/registry.h"
#include "sim/way_net.h"
#include "sim/portals.h"
#include "sim/content.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/station_kind.h"
#include "gen/station_realm.h"
#include "gen/space_bodies.h"
#include "gen/galaxy.h"
#include "world/world.h"
#include <cstdio>
#include <set>
#include <thread>

using namespace dq;
static int passes = 0, fails = 0;
static void check(bool ok, const std::string& what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str()); (ok ? passes : fails)++; }

// the chunks round `at` in that world loaded
static bool streamUntil(World& w, vec3 at, double secs = 90) {
  const double t0 = nowSeconds();
  while (nowSeconds() - t0 < secs) {
    w.stream({{at, 2, false}}, 20);
    bool all = true;
    for (int cx = -1; cx <= 1; cx++) for (int cz = -1; cz <= 1; cz++) if (!w.chunk(dimOfY(ifloor(at.y)), (ifloor(at.x) >> 4) + cx, (ifloor(at.z) >> 4) + cz)) all = false;
    if (all) return true;
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  return false;
}
// a waystone set down by hand where the land is (two blocks tall), facing `facing`; its gate's side worked out
static ivec3 setStone(Level& lv, Player& p, int realm, int x, int z, int facing) {
  World& w = lv.world(realm);
  int y = findSafeY(w, x, z, DIM_OVERWORLD);
  if (y < 0) y = dimBase(DIM_OVERWORLD) + SEA_LEVEL + 2;   // (no dry ground there: a platform over the water)
  const ivec3 at(x, y, z);
  // its ground cleared round it for the gate, a floor under it
  for (int dz = -5; dz <= 5; dz++) for (int dx = -5; dx <= 5; dx++) {
    w.setBlock(x + dx, y - 1, z + dz, reg().blockId("stone"), 0);
    for (int dy = 0; dy < 5; dy++) w.setBlock(x + dx, y + dy, z + dz, AIR, 0);
  }
  w.setBlock(x, y, z, reg().blockId("waystone"), (u8)facing);
  w.setBlock(x, y + 1, z, reg().blockId("waystone_upper"), (u8)facing);
  const int was = p.realm; p.realm = realm;
  const std::string e = wayPlaced(lv, p, at);
  p.realm = was;
  if (!e.empty()) printf("     (wayPlaced: %s)\n", e.c_str());
  return at;
}
static float f2(float v) { return std::round(v * 100) / 100; }

int main(int argc, char** argv) {
  std::string ud = (fs::temp_directory_path() / "dq-test-waystones").string();
  for (int i = 1; i < argc; i++) if (std::string(argv[i]) == "--userdir" && i + 1 < argc) ud = argv[++i];
  std::error_code ec; fs::remove_all(ud, ec);
  CoreOptions co; co.server = true; co.userDirOverride = ud;
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }

  ThreadPool pool(3); EventBus bus;
  LevelInfo li; li.name = "WayTest"; li.seedText = "hello"; li.rules = json{{"commands", true}};
  auto lvp = Level::create(userSub("saves"), li, &pool, &bus);
  Level& lv = *lvp;
  const std::string folder = lv.info.folder;
  auto pl = std::make_unique<Player>(); pl->name = "Walker"; pl->realm = REALM_MAIN;
  Player& P = *static_cast<Player*>(lv.spawn(std::move(pl)));
  PortalSystem* ps = portalSystem(lv);
  check(ps != nullptr, "the portal system runs");

  printf("[the stone's frame and its address]\n");
  {
    bool frames = true;
    for (int f = 0; f < 4; f++) {
      const vec3 a = wayFront(f), r = wayRight(f);
      frames &= std::fabs(glm::dot(a, r)) < 1e-5f && std::fabs(glm::length(a) - 1) < 1e-5f && std::fabs(glm::length(r) - 1) < 1e-5f && std::fabs(r.y) < 1e-6f;
    }
    check(frames && wayFront(0) == vec3(0, 0, 1) && wayRight(0) == vec3(1, 0, 0) && wayFront(2) == vec3(0, 0, -1),
          "a stone's front by its turn (+z, -x, -z, +x), its right as you face it square to it");
    WayStone h; h.realm = REALM_MAIN; h.pos = ivec3(10, 600, -20); h.place = "home";
    WayStone m = h; m.realm = 5; m.place = "moon";
    WayStone st; const bool stOk = wayStationStone(lv, REALM_STATION, st);
    WayStone sh = h; sh.realm = REALM_SHIP; sh.place = "ship";
    const WayAddress ah = wayAddress(lv, h), am = wayAddress(lv, m), ah2 = wayAddress(lv, h), ash = wayAddress(lv, sh);
    check(ah == ah2 && ah != am, "an address is the same each time, another world's another (" + wayAddressText(ah) + " / " + wayAddressText(am) + ")");
    bool glyphs = true; for (u8 g : am) glyphs &= g < 16;
    check(glyphs && am.size() == 12, "twelve glyphs of sixteen kinds");
    check(ah[0] == 1 && am[0] == 2 && ash[0] == 0, "its first glyph the world's number in its system: home 1, the Moon 2, the ship 0");
    check(stOk && st.id == "st:waystation" && st.realm == REALM_STATION && wayAddress(lv, st)[0] == 15, "the waystation's stone: " + st.name + ", its world glyph 15");
    // an open star's world: its star's packed address in glyphs 1..8
    GalaxyStar home; galaxyStar((i32)lv.info.seed, "home", home);
    std::string openKey;
    for (const GalaxyStar& g : galaxyStarsNear((i32)lv.info.seed, home.pos, 400)) if (g.packed) { openKey = g.key; break; }
    u32 packed = 0;
    if (!openKey.empty() && galaxyPackedOf(openKey, packed)) {
      WayStone o = h; o.realm = 2000; o.place = openKey + "p1";
      const WayAddress ao = wayAddress(lv, o);
      u32 back = 0; for (int i = 0; i < 8; i++) back = back << 4 | ao[1 + (size_t)i];
      check(back == packed && ao[0] == 2, "an open star's world carries its star's address (" + openKey + ": " + wayAddressText(ao) + ")");
    } else check(false, "an open star near home to address");
    check(wayPlaceOfRealm(lv, REALM_MAIN) == "home" && wayPlaceOfRealm(lv, 5) == "moon" && wayPlaceOfRealm(lv, REALM_SHIP) == "ship" && wayPlaceOfRealm(lv, REALM_STATION) == "waystation",
          "each realm its place: home, the Moon, the ship, the waystation");
    check(wayStarOfPlace(lv, "moon") == "home" && wayStarOfPlace(lv, "waystation") == "home" && wayStarOfPlace(lv, "s3p1") == "s3", "and its star");
  }

  printf("[the network: one to a base, what you know, the nearest first, what a hop costs]\n");
  ivec3 homeStone, moonStone;
  WayStone H, M;
  {
    World& w = lv.world(REALM_MAIN);
    const vec3 sp(8.5f, (float)(dimBase(DIM_OVERWORLD) + 100), 8.5f);
    check(streamUntil(w, sp), "the home world's land loaded");
    homeStone = setStone(lv, P, REALM_MAIN, 8, 8, 0);
    check(wayStone(lv, wayStoneId(REALM_MAIN, homeStone), H, &P) && H.known && H.kind == "built" && H.owner == "Walker" && H.name == "Walker's Waystone",
          "a stone set down is in the world's network, named for whoever set it");
    check(wayKnows(P, H.id), "and in their own network at once");
    check(!wayCanPlace(lv, P, REALM_MAIN, homeStone + ivec3(10, 0, 5)).empty(), "another within " + std::to_string(WAY_SPACING) + " blocks is refused (one to a base)");
    check(wayCanPlace(lv, P, REALM_MAIN, homeStone + ivec3(40, 0, 0)).empty(), "one 40 blocks off may go");
    check(wayCanPlace(lv, P, 5, homeStone + ivec3(10, 0, 5)).empty(), "and one at the same spot on another world");
    // the Moon's (another realm)
    World& mw = lv.world(5);
    check(streamUntil(mw, vec3(0.5f, (float)(dimBase(DIM_OVERWORLD) + 120), 0.5f)), "the Moon's land loaded");
    moonStone = setStone(lv, P, 5, 0, 0, 1);
    check(wayStone(lv, wayStoneId(5, moonStone), M, &P) && M.realm == 5 && M.place == "moon" && M.id != H.id, "a stone on the Moon: its own id (" + M.id + "), realm and place");
    int side = 9, size = 9;
    const bool room = wayGateRoom(mw, moonStone, 1, side, size);
    check(room && M.side == side && M.size == size && size == 0, "its gate's side chosen where there's room: full size on open ground (side " + std::to_string(side) + ")");
    // a far one (another star) and a home one far across the land, known by record
    WayStone far; far.id = "p:1100:5,600,5"; far.realm = 1100; far.pos = ivec3(5, 600, 5); far.place = "s3p0"; far.name = "Far Stone"; far.kind = "built";
    wayRegister(lv, far); wayLearn(lv, P, far, true);
    WayStone across; across.id = "p:1300,600,0"; across.realm = REALM_MAIN; across.pos = ivec3(1300, 600, 0); across.place = "home"; across.name = "Across Stone";
    wayRegister(lv, across); wayLearn(lv, P, across, true);
    WayStone unknown; unknown.id = "p:5:400,600,400"; unknown.realm = 5; unknown.pos = ivec3(400, 600, 400); unknown.place = "moon"; unknown.name = "Unknown";
    wayRegister(lv, unknown);
    P.pos = vec3(homeStone) + vec3(0.5f, 0, 2.f); P.level = 0;
    const auto D = wayDests(lv, P, H.id);
    std::vector<std::string> order; for (const WayDest& d : D) order.push_back(d.s.name);
    check(D.size() == 3 && D[0].s.id == across.id && D[1].s.id == M.id && D[2].s.id == far.id,
          "the list: this land's first, then this system's, then the stars' by light-years (" + std::to_string(D.size()) + ")");
    bool noUnknown = true; for (const WayDest& d : D) noUnknown &= d.s.id != unknown.id && d.s.id != H.id;
    check(noUnknown, "only stones you know, not the one you're at");
    check(D[0].cost == 3 && !D[0].can && D[1].cost == 0 && D[1].can && D[2].cost == 0 && D[2].ly > 0,
          "across this land a level per 600 blocks (" + std::to_string(D[0].cost) + "); to another world or star free (" + std::to_string((int)D[2].ly) + " ly)");
    std::string why;
    check(!wayOpenGate(lv, P, H.id, unknown.id, &why), "a stone you haven't found can't be reached (" + why + ")");
    check(!wayOpenGate(lv, P, H.id, across.id, &why), "nor one across the land without the levels (" + why + ")");
    P.pos = vec3(homeStone) + vec3(0.5f, 0, 30.f);
    check(!wayOpenGate(lv, P, H.id, M.id, &why), "a gate is opened standing by the stone (" + why + ")");
    wayForget(lv, across.id); wayForget(lv, far.id); wayForget(lv, unknown.id);
  }

  printf("[a gate from home to the Moon, walked through both ways]\n");
  {
    P.pos = vec3(homeStone) + vec3(0.5f, 0, 1.6f); P.prevPos = P.pos;
    std::string why;
    check(wayOpenGate(lv, P, H.id, M.id, &why), "the gate opens at the home stone to the Moon's" + (why.empty() ? std::string() : " (" + why + ")"));
    check(wayGateAt(lv, H.id) == H.id && wayGateTo(lv, H.id) == M.id && wayGateTo(lv, M.id) == H.id, "the gate's record: from home, to the Moon, both ways");
    lv.tick(0.05);
    const PortalWindow* wa = nullptr; const PortalWindow* wb = nullptr;
    for (auto& w : ps->windows(REALM_MAIN)) if (w.key == "rift:way:" + H.id + ">") wa = &w;
    for (auto& w : ps->windows(5)) if (w.key == "rift:way:" + H.id + "<") wb = &w;
    check(wa && wb && wa->round && wb->round && wa->walk, "a true portal at each end: a round window at home, its twin on the Moon");
    glm::dvec3 ga, gb; float ya, yb;
    wayGateSpot(H, ga, ya); wayGateSpot(M, gb, yb);
    const float beside = glm::distance(vec2(ga.x, ga.z), vec2(homeStone.x + 0.5f, homeStone.z + 0.5f));
    check(beside > 2.f && beside < 3.5f && std::fabs(ga.y - homeStone.y) < 0.01, "the gate opens beside the stone (" + std::to_string(f2(beside)) + " blocks), its foot on the stone's floor");
    if (wa && wb) {
      const PortalDest d = ps->dest(*wa);
      check(d.linked && d.realm == 5 && glm::distance(d.c, gb + glm::dvec3(0, WAY_GATE_H * 0.5, 0)) < 0.01, "the home window looks out of the Moon's gate");
      check(d.ready, "the Moon's side is loaded: the window is live");
      // walk in: from before it, through its plane
      const vec3 n(std::sin(ya), 0, std::cos(ya));
      P.pos = vec3(ga) + n * 1.2f; P.vel = -n * 4.f;
      ps->track(P, 0.05, true); ps->track(P, 0.5, true);
      P.pos = vec3(ga) - n * 0.3f;
      const bool crossed = ps->track(P, 0.05, true);
      const vec3 nb(std::sin(yb), 0, std::cos(yb));
      check(crossed && P.realm == 5, "walked through: on the Moon (realm " + std::to_string(P.realm) + ")");
      check(glm::distance(vec2(P.pos.x, P.pos.z), vec2(gb.x, gb.z)) < 1.5f && std::fabs(P.pos.y - gb.y) < 0.6f && glm::dot(P.pos - vec3(gb), nb) > 0,
            "come out of the Moon's gate on its open side, on its floor");
      check(glm::length(P.vel) > 3.5f && glm::dot(glm::normalize(P.vel), nb) > 0.9f, "still walking, out of it (the step carried through)");
      // and back home
      P.vel = -nb * 4.f;
      ps->track(P, 0.5, true);
      P.pos = vec3(gb) + nb * 1.2f; ps->track(P, 0.05, true);
      P.pos = vec3(gb) - nb * 0.3f;
      const bool back = ps->track(P, 0.05, true);
      check(back && P.realm == REALM_MAIN && glm::distance(vec2(P.pos.x, P.pos.z), vec2(ga.x, ga.z)) < 1.5f, "and back through the Moon's window: home by the stone");
    }
    // nobody near: it shuts after a while
    P.pos = vec3(homeStone) + vec3(60, 0, 60);
    for (int i = 0; i < (int)(WAY_GATE_IDLE / 0.25f) + 8; i++) lv.tick(0.25);
    bool anyWay = false; for (auto& w : ps->windows(REALM_MAIN)) anyWay |= w.key.rfind("rift:way:", 0) == 0;
    check(wayGateAt(lv, H.id).empty() && !anyWay, "with nobody near either end it shuts after " + std::to_string((int)WAY_GATE_IDLE) + " s, both windows gone");
  }

  printf("[the station's own stone]\n");
  {
    u8 meta = 0;
    const u16 b = stationPlanBlock(ST_WAYSTONE_X, STATION_DECK_Y, ST_WAYSTONE_Z, &meta);
    const u16 t = stationPlanBlock(ST_WAYSTONE_X, STATION_DECK_Y + 1, ST_WAYSTONE_Z);
    check(b == reg().blockId("waystone") && t == reg().blockId("waystone_upper") && (meta & 3) == ST_WAYSTONE_FACING, "every station's plan holds a waystone on the concourse");
    World& sw = lv.world(REALM_STATION);
    WayStone st; wayStationStone(lv, REALM_STATION, st);
    check(streamUntil(sw, vec3(st.pos) + vec3(0.5f)), "the waystation's rooms loaded");
    int side = 9, size = 9;
    const bool room = wayGateRoom(sw, st.pos, st.facing, side, size);
    check(sw.getBlock(st.pos.x, st.pos.y, st.pos.z) == reg().blockId("waystone") && room && side == st.side && size == st.size,
          "it stands there, its gate's side clear to the ceiling (side " + std::to_string(side) + ", size " + std::to_string(size) + ")");
    check(!wayKnows(P, st.id), "not in your network till you've been aboard");
    P.realm = REALM_STATION; P.pos = stationStand() + vec3(0, (float)dimBase(DIM_OVERWORLD), 0);
    for (int i = 0; i < 30; i++) lv.tick(0.05);
    check(wayKnows(P, st.id) && lv.info.data["wayNet"].contains(st.id), "aboard it once: its stone is in your network (and the world's)");
    // a gate from the station to the Moon
    P.pos = vec3(st.pos) + vec3(0.5f, 0, 0.5f) + wayFront(st.facing) * 1.6f;
    std::string why;
    check(wayOpenGate(lv, P, st.id, M.id, &why), "the station's gate opens to the Moon" + (why.empty() ? std::string() : " (" + why + ")"));
    wayCloseGate(lv, wayGateAt(lv, st.id));
    lv.tick(0.05);
    bool anyWay = false; for (auto& w : ps->windows(REALM_STATION)) anyWay |= w.key.rfind("rift:way:", 0) == 0;
    check(!anyWay && wayGateAt(lv, st.id).empty(), "closed by hand: its window goes");
  }

  printf("[one aboard the ship]\n");
  ivec3 shipStone(0);
  {
    World& sw = lv.world(REALM_SHIP);
    const vec3 at(200.5f, (float)(dimBase(DIM_OVERWORLD) + 120), 200.5f);
    streamUntil(sw, at);
    // a deck to stand it on
    const int y = dimBase(DIM_OVERWORLD) + 120;
    for (int dz = -6; dz <= 6; dz++) for (int dx = -6; dx <= 6; dx++) { sw.setBlock(dx + 200, y - 1, dz + 200, reg().blockId("stone")); for (int dy = 0; dy < 5; dy++) sw.setBlock(dx + 200, y + dy, dz + 200, AIR); }
    check(wayCanPlace(lv, P, REALM_SHIP, ivec3(200, y, 200)).empty(), "a waystone may go aboard the ship");
    sw.setBlock(200, y, 200, reg().blockId("waystone"), 0); sw.setBlock(200, y + 1, 200, reg().blockId("waystone_upper"), 0);
    P.realm = REALM_SHIP;
    check(wayPlaced(lv, P, ivec3(200, y, 200)).empty(), "set down aboard");
    shipStone = ivec3(200, y, 200);
    WayStone s;
    check(wayStone(lv, wayStoneId(REALM_SHIP, shipStone), s, &P) && s.kind == "ship" && s.place == "ship" && s.name == "The Ship's Waystone", "the ship's waystone: it goes where the ship goes");
    check(!wayCanPlace(lv, P, REALM_SHIP, ivec3(204, y, 204)).empty(), "a second aboard is refused (one to a ship)");
  }

  printf("[a broken stone leaves the network]\n");
  {
    WayStone tmp; tmp.id = wayStoneId(5, moonStone + ivec3(100, 0, 0));
    World& mw = lv.world(5);
    streamUntil(mw, vec3(moonStone + ivec3(100, 0, 0)));
    const ivec3 at = setStone(lv, P, 5, moonStone.x + 100, moonStone.z, 0);
    const std::string id = wayStoneId(5, at);
    check(lv.info.data["wayNet"].contains(id) && wayKnows(P, id), "a second stone on the Moon, far from the first");
    mw.setBlock(at.x, at.y, at.z, AIR); mw.setBlock(at.x, at.y + 1, at.z, AIR);
    for (int i = 0; i < 30; i++) lv.tick(0.05);
    WayStone g;
    check(!lv.info.data["wayNet"].contains(id) && !wayKnows(P, id) && !wayStone(lv, id, g, &P), "broken: out of the world's network and yours");
  }

  printf("[kept over a save]\n");
  {
    // a gate left open over the save
    P.realm = REALM_MAIN; P.pos = vec3(homeStone) + vec3(0.5f, 0, 1.6f);
    wayOpenGate(lv, P, H.id, M.id);
    const json mine = P.save();
    lv.savePlayer(P.name, mine);
    lv.save(); lv.close();
    lvp.reset();
    auto lv2 = Level::open(userSub("saves") / folder, &pool, &bus);
    check(lv2 != nullptr, "the world opens again");
    if (lv2) {
      auto pl2 = std::make_unique<Player>(); pl2->name = "Walker";
      Player& Q = *static_cast<Player*>(lv2->spawn(std::move(pl2)));
      Q.load(lv2->loadPlayer("Walker"));
      WayStone h2, m2, s2;
      check(wayStone(*lv2, H.id, h2, &Q) && h2.known && h2.pos == homeStone && wayStone(*lv2, M.id, m2, &Q) && m2.realm == 5 && m2.facing == M.facing && m2.side == M.side,
            "the stones' records: their places, realms, fronts and gates' sides");
      check(wayKnows(Q, H.id) && wayKnows(Q, M.id) && wayKnows(Q, "st:waystation") && wayKnows(Q, wayStoneId(REALM_SHIP, shipStone)), "the player's network: home, the Moon, the waystation, the ship");
      check(wayGateTo(*lv2, H.id) == M.id, "the open gate");
      lv2->tick(0.05);
      PortalSystem* ps2 = portalSystem(*lv2);
      bool a = false, b = false;
      if (ps2) { for (auto& w : ps2->windows(REALM_MAIN)) a |= w.key == "rift:way:" + H.id + ">"; for (auto& w : ps2->windows(5)) b |= w.key == "rift:way:" + H.id + "<"; }
      check(a && b, "and its windows are there again");
      lv2->close();
    }
  }

  printf("\n%d passed, %d failed\n", passes, fails);
  return fails ? 1 : 0;
}
