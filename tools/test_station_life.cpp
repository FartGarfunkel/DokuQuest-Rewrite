// tools/test_station_life.cpp — a station with people in it (a level, the waystation's realm loaded round a player):
// its folk (sim/station_folk.h) come when someone's aboard, a keeper at every stall facing the walkway, travellers walking
// their walks, all of them talking and none hurt; they go when everyone's left. The stalls they keep have stock.
#include "sim/station_folk.h"
#include "sim/station.h"
#include "sim/creature.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/events.h"
#include "gen/station_realm.h"
#include "core/init.h"
#include "core/registry.h"
#include "common/threadpool.h"
#include "world/world.h"
#include <chrono>
#include <cstdio>
#include <thread>

using namespace dq;
static int passes = 0, fails = 0;
static void check(bool ok, const std::string& what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str()); (ok ? passes : fails)++; }
struct NoFx : LevelFx {};

int main(int argc, char** argv) {
  std::string ud = (fs::temp_directory_path() / "dq-test-station-life").string();
  for (int i = 1; i < argc; i++) if (std::string(argv[i]) == "--userdir" && i + 1 < argc) ud = argv[++i];
  std::error_code ec; fs::remove_all(ud, ec);
  CoreOptions co; co.server = true; co.userDirOverride = ud;
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }
  ThreadPool pool(2); EventBus bus; NoFx fx;
  LevelInfo li; li.name = "StationLife"; li.seedText = "life";
  auto lvp = Level::create(userSub("saves"), li, &pool, &bus);
  Level& L = *lvp; L.fx = &fx;
  const int base = dimBase(DIM_OVERWORLD);
  Player* P = nullptr;
  { auto p = std::make_unique<Player>(); p->name = "Visitor"; p->realm = REALM_STATION; p->pos = stationStand() + vec3(0, (float)base, 0); P = static_cast<Player*>(L.spawn(std::move(p))); }
  World& w = L.world(REALM_STATION);
  auto loadAround = [&](vec3 at, int r) {
    const double t0 = nowSeconds();
    while (nowSeconds() - t0 < 90) {
      w.stream({{at, r, false}}, 40);
      bool all = true;
      for (int cx = -r + 2; cx <= r - 2; cx++) for (int cz = -r + 2; cz <= r - 2; cz++) if (!w.chunk(DIM_OVERWORLD, ifloor(at.x / 16) + cx, ifloor(at.z / 16) + cz)) all = false;
      if (all) return true;
      std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    return false;
  };
  check(loadAround(vec3(0, (float)(base + STATION_DECK_Y), -10), 5), "the station's rooms load round the player");
  auto tick = [&](double secs) { for (double t = 0; t < secs; t += TICK_DT) L.tick(TICK_DT); };
  tick(2);
  const int n = stationFolkCount(L, REALM_STATION);
  check(n >= (int)stationStalls().size() + 6, "people come aboard with you: " + std::to_string(n) + " (a keeper at each of " + std::to_string(stationStalls().size()) + " stalls and rooms, and travellers)");
  // a keeper at every stall, at its spot, facing its way; each with a name, a people and something to say
  int keepers = 0, placed = 0, talk = 0, named = 0;
  for (const StationStall& s : stationStalls()) {
    for (auto& e : L.entities()) {
      const json* F = e && !e->removed ? folkOf(*e) : nullptr;
      if (!F || F->value("k", std::string()) != s.kind) continue;
      keepers++;
      if (glm::distance(vec2(e->pos.x, e->pos.z), vec2(s.keeper.x, s.keeper.z)) < 1.2f) placed++;
      if (!folkLine(L, *e, 0).empty() && !folkLine(L, *e, 1).empty() && !folkLine(L, *e, 2).empty()) talk++;
      if (!F->value("n", std::string()).empty()) named++;
      break;
    }
  }
  const int S = (int)stationStalls().size();
  check(keepers == S, "every stall and room has its keeper (" + std::to_string(keepers) + " of " + std::to_string(S) + ")");
  check(placed == S, "...standing at their posts (" + std::to_string(placed) + ")");
  check(talk == S && named == S, "...each named, with a greeting, the system's news and small talk");
  // what the keepers sell: their stalls' stock
  int stocked = 0, apps = 0;
  for (const StationStall& s : stationStalls()) {
    const json A = folkApps(s.kind);
    bool ok = !A.empty();
    for (const json& a : A) if (a.value("app", std::string()) == "trade") ok &= !stationTrade(a.value("stall", std::string())).empty();
    if (!A.empty()) apps++;
    if (ok) stocked++;
  }
  check(apps == S && stocked == S, "each keeper opens their stall's apps, and every stall has stock (" + std::to_string(stocked) + " of " + std::to_string(S) + ")");
  // the travellers walk
  std::map<u32, vec3> was;
  for (auto& e : L.entities()) if (const json* F = e && !e->removed ? folkOf(*e) : nullptr) if (F->value("k", std::string()) == "traveller" && !F->value("sit", false)) was[e->id] = e->pos;
  tick(20);
  int moved = 0, onFloor = 0;
  for (auto& [id, p0] : was) if (Entity* e = L.entity(id)) {
    if (glm::distance(e->pos, p0) > 2.f) moved++;
    const int y = ifloor(e->pos.y) - base;
    if (y == STATION_DECK_Y || y == STATION_DECK_Y + ST_DECK_UP) onFloor++;
  }
  check(!was.empty() && moved * 2 >= (int)was.size(), "the travellers walk their walks (" + std::to_string(moved) + " of " + std::to_string(was.size()) + " moved in 20 s)");
  check(onFloor == (int)was.size(), "...on the floors and decks, not through them (" + std::to_string(onFloor) + ")");
  // not to be hurt
  Creature* any = nullptr; for (auto& e : L.entities()) if (auto* c = dynamic_cast<Creature*>(e.get()); c && !c->removed && folkOf(*c)) { any = c; break; }
  if (any) { const float hp = any->hp; DamageSrc ds; ds.attacker = P->id; any->hurt(L, 10, ds); check(any->hp == hp, "the station's people aren't hurt"); }
  // everyone gone: they go after a while
  P->realm = REALM_MAIN;
  tick(14);
  check(stationFolkCount(L, REALM_STATION) == 0, "with nobody aboard, they're gone");
  P->realm = REALM_STATION;
  tick(2);
  check(stationFolkCount(L, REALM_STATION) == n, "back aboard: the same number come again");

  printf("\n%d passed, %d failed\n", passes, fails);
  return fails ? 1 : 0;
}
