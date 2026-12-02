// tools/test_station_life.cpp — a station with people in it (a level, the waystation's realm loaded round a player):
// its folk (sim/station_folk.h) come when someone's aboard, a keeper at every stall facing the walkway, travellers walking
// their walks, all of them talking and none hurt; they go when everyone's left. The stalls they keep have stock.
#include "sim/station_folk.h"
#include "sim/station_traffic.h"
#include "sim/station.h"
#include "sim/market.h"
#include "sim/wallet.h"
#include "sim/crafting.h"
#include "sim/station_kind.h"
#include "gen/space_bodies.h"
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
struct NoFx : LevelFx {   // (it keeps the sounds raised, for the traffic's)
  std::vector<std::pair<std::string, vec3>> heard;
  void sound(const std::string& name, vec3 pos, float, float, float) override { heard.push_back({name, pos}); }
};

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

  // ---- the galaxy trade terminal's market (sim/market.h)
  {
    const auto M0 = marketLines(L, "waystation");
    check(M0.size() >= 20, "the terminal lists the market's goods (" + std::to_string(M0.size()) + ")");
    bool spread = true; for (auto& l : M0) spread &= l.buy < l.sell && l.buy >= 1;
    check(spread, "every good: the terminal pays less for it than it sells it for");
    // the waystation trades: commodities cheap, exotics wanted
    const MarketGood* com = nullptr; const MarketGood* exo = nullptr;
    for (auto& g : marketGoods()) { if (g.cat == "commodities" && !com) com = &g; if (g.cat == "exotics" && !exo) exo = &g; }
    const MarketLine* lc = com ? marketLine(M0, com->item) : nullptr; const MarketLine* le = exo ? marketLine(M0, exo->item) : nullptr;
    check(lc && lc->cheap && lc->sell < com->base, "a trading post sells commodities cheap (" + (com ? com->item : std::string("?")) + ")");
    check(le && le->wanted && le->buy > exo->base * 0.9f, "...and pays well for exotics (" + (exo ? exo->item : std::string("?")) + ")");
    // selling moves the price: a raw good a little, a made one a lot
    const MarketGood* raw = nullptr; const MarketGood* made = nullptr;
    for (auto& g : marketGoods()) { if (g.raw && !raw && g.base >= 3) raw = &g; if (!g.raw && !made && g.base >= 6) made = &g; }
    check(raw && made, "the market has raw goods and made ones");
    if (raw && made) {
      const int rb0 = marketLine(M0, raw->item)->buy, mb0 = marketLine(M0, made->item)->buy;
      P->inv.assign(P->inv.size(), ItemStack());
      for (int i = 0; i < 4; i++) { P->give(ItemStack(raw->item, 25)); P->give(ItemStack(made->item, 25)); }
      const i64 bal0 = walletBalance(*P);
      check(marketDeal(L, *P, "waystation", raw->item, 100, false), "a hundred " + raw->item + " sold at the terminal");
      check(walletBalance(*P) > bal0, "...paid into your account");
      check(marketDeal(L, *P, "waystation", made->item, 100, false), "a hundred " + made->item + " sold");
      const auto M1 = marketLines(L, "waystation");
      const int rb1 = marketLine(M1, raw->item)->buy, mb1 = marketLine(M1, made->item)->buy;
      const float rd = 1.f - rb1 / (float)rb0, md = 1.f - mb1 / (float)mb0;
      check(rd >= 0 && rd < 0.1f && md > 0.15f, "the raw good's price eased a little (" + std::to_string((int)(rd * 100)) + "%), the made one's a lot (" + std::to_string((int)(md * 100)) + "%)");
      check(marketLine(M1, made->item)->trend < 0, "...and the terminal shows it below its usual");
      check(!marketDeal(L, *P, "waystation", made->item, 5, false), "none left to sell: refused");
      L.info.day += 6;
      const int mb2 = marketLine(marketLines(L, "waystation"), made->item)->buy;
      check(mb2 > mb1 && mb2 >= mb0 * 0.95f, "days on, the price has come back (" + std::to_string(mb1) + " -> " + std::to_string(mb2) + " of " + std::to_string(mb0) + ")");
      // buying from it through the account
      walletEarn(L, *P, 1000, "a test");
      const MarketLine* s1 = marketLine(marketLines(L, "waystation"), raw->item);
      const i64 b1 = walletBalance(*P);
      Bags bags{&P->inv, nullptr};
      const int had = bags.count(raw->item);
      check(marketDeal(L, *P, "waystation", raw->item, 10, true) && walletBalance(*P) == b1 - 10 * s1->sell && bags.count(raw->item) == had + 10, "ten bought: paid from the account, into the bags");
      Player& Poor = *static_cast<Player*>(L.spawn(std::make_unique<Player>()));
      Poor.name = "Poor"; Poor.realm = REALM_STATION;
      check(!marketDeal(L, Poor, "waystation", raw->item, 1, true), "an empty account can't buy");
      Poor.realm = REALM_MAIN; walletEarn(L, Poor, 100, "a test");
      check(!marketDeal(L, Poor, "waystation", raw->item, 1, true), "away from the station there's no terminal");
    }
    // another economy, other prices
    setGalaxySeed((i32)L.info.seed);
    for (const StarSystem& st : starSystems()) if (st.station) {
      const StationKind* k = stationKind(st.stationKey(), (i32)L.info.seed);
      if (!k || k->economy == EC_TRADING) continue;
      const auto MF = marketLines(L, st.stationKey());
      int differ = 0; for (auto& l : MF) if (const MarketLine* h = marketLine(M0, l.item)) if (h->sell != l.sell || h->buy != l.buy) differ++;
      check(differ > 5, st.stationKey() + " (" + economyName(k->economy) + ", " + wealthName(k->wealth) + "): its own prices (" + std::to_string(differ) + " differ)");
      break;
    }
  }

  // ---- the traffic heard (sim/station_traffic.h): a touchdown as each ship settles, a lift-off as it goes, thrusters inside
  {
    P->realm = REALM_STATION;
    fx.heard.clear();
    tick(2 * TRAFFIC_ROUND);   // (a ship's stay varies round to round: two rounds see every pad's arrive and go)
    int down = 0, up = 0, puffs = 0, atPad = 0;
    for (auto& [name, at] : fx.heard) {
      if (name == "ship_touchdown") {
        down++;
        for (int pad = 0; pad < 4; pad++)
          if (pad != STATION_BUILD_PAD && std::fabs(at.x - stationPadCentre(pad).x) < 1.5f && std::fabs(at.z - stationPadCentre(pad).z) < 1.5f) atPad++;
      }
      if (name == "ship_liftoff") up++;
      if (name == "ship_thruster_puff") puffs++;
    }
    check(down >= 3 && atPad == down, "a touchdown heard as each ship settles, on its pad (" + std::to_string(down) + " in two rounds)");
    check(up >= 3, "a lift-off as each goes (" + std::to_string(up) + ")");
    check(puffs > 10, "their thrusters inside as they steer (" + std::to_string(puffs) + ")");
    fx.heard.clear();
    P->realm = REALM_MAIN;
    tick(30);
    int played = 0; for (auto& h : fx.heard) if (h.first.rfind("ship_", 0) == 0) played++;
    check(played == 0, "nobody aboard: nothing played");
  }

  printf("\n%d passed, %d failed\n", passes, fails);
  return fails ? 1 : 0;
}
