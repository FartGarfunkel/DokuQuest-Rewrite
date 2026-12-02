// tools/test_wallet.cpp — the bank account (sim/wallet.h): coins cashed in from the bags and drawn out again, paying and
// being paid, the station's stalls and its job board dealing in the account, a guest's own account (asked of the host,
// the host's record sent back), and an old save keeping its coins where they were. No GL, no chunks.
#include "sim/wallet.h"
#include "sim/station.h"
#include "sim/ship_workshop.h"
#include "gen/station_realm.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/events.h"
#include "sim/crafting.h"
#include "core/init.h"
#include "core/registry.h"
#include "common/threadpool.h"
#include "world/dims.h"
#include <cstdio>

using namespace dq;
static int passes = 0, fails = 0;
static void check(bool ok, const std::string& what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str()); (ok ? passes : fails)++; }
struct RecFx : LevelFx {
  std::vector<std::string> msgs;
  void message(u32, const std::string& t, const std::string&) override { msgs.push_back(t); }
  void sound(const std::string&, vec3, float, float, float) override {}
  void soundUi(u32, const std::string&) override {}
  void material(const std::string&, const std::string&, vec3) override {}
  void particles(const std::string&, vec3, int, const json&) override {}
};
static int coins(Player& p) { Bags b{&p.inv, nullptr}; return b.count("gold_coin"); }

int main(int argc, char** argv) {
  std::string ud = (fs::temp_directory_path() / "dq-test-wallet").string();
  for (int i = 1; i < argc; i++) if (std::string(argv[i]) == "--userdir" && i + 1 < argc) ud = argv[++i];
  std::error_code ec; fs::remove_all(ud, ec);
  CoreOptions co; co.server = true; co.userDirOverride = ud;
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }
  ThreadPool pool(1); EventBus bus; RecFx fx;
  LevelInfo li; li.name = "WalletTest"; li.seedText = "wallet";
  auto lvp = Level::create(userSub("saves"), li, &pool, &bus);
  Level& L = *lvp; L.fx = &fx;
  auto spawn = [&](const char* name) { auto p = std::make_unique<Player>(); p->name = name; p->pos = vec3(0.5f, 900, 0.5f); return static_cast<Player*>(L.spawn(std::move(p))); };
  Player& P = *spawn("Banker");

  // ---- an empty account; coins cashed in and drawn out
  check(walletBalance(P) == 0, "a new character's account is empty");
  P.give(ItemStack("gold_coin", 50));
  check(walletDeposit(L, P, 20) == 20 && walletBalance(P) == 20 && coins(P) == 30, "20 coins cashed in: 20 in the account, 30 still carried");
  check(walletDeposit(L, P, -1) == 30 && walletBalance(P) == 50 && coins(P) == 0, "the rest cashed in (all): 50 in the account, none carried");
  check(walletDeposit(L, P, 5) == 0 && walletBalance(P) == 50, "nothing to cash in: nothing changes");
  check(walletWithdraw(L, P, 15) == 15 && walletBalance(P) == 35 && coins(P) == 15, "15 drawn out as coins into the bag");
  check(walletWithdraw(L, P, 100) == 0 && walletBalance(P) == 35 && coins(P) == 15, "more than the account holds: refused, nothing drawn");
  check(walletLog(P).is_array() && walletLog(P).size() >= 3, "the account keeps its entries");
  {   // a full bag: the coins drawn out that don't fit land at your feet, not lost
    Player& Q = *spawn("FullBags");
    for (auto& s : Q.inv) s = ItemStack("cobblestone", 64);
    walletEarn(L, Q, 10, "a test");
    const size_t before = L.entities().size();
    check(walletWithdraw(L, Q, 10) == 10 && walletBalance(Q) == 0 && L.entities().size() > before, "a full bag: the coins drawn out drop at your feet");
  }

  // ---- paying and being paid
  check(walletPay(L, P, 10, "a test") && walletBalance(P) == 25, "paid 10 from the account");
  check(!walletPay(L, P, 26, "too dear") && walletBalance(P) == 25, "a price over the balance: refused, nothing taken");
  check(coins(P) == 15, "...and the coins carried are never touched by a payment");
  walletEarn(L, P, 40, "a test");
  check(walletBalance(P) == 65, "40 earned into the account");
  check(coinText(1) == "1 coin" && coinText(1234) == "1,234 coins", "the balance written out (1 coin, 1,234 coins)");

  // ---- the station's stalls and job board deal in the account
  stationTradeWorld(&L);
  {
    const auto T = stationTrade("depot");
    int buy = -1, sell = -1;
    for (int i = 0; i < (int)T.size(); i++) { if (T[i].stationSells && buy < 0) buy = i; if (!T[i].stationSells && sell < 0) sell = i; }
    check(buy >= 0 && sell >= 0, "the depot sells and buys");
    if (buy >= 0 && sell >= 0) {
      const int price = stationPrice(P, T[buy]), bal = (int)walletBalance(P), c0 = coins(P);
      Bags b{&P.inv, nullptr};
      const int had = b.count(T[buy].item);
      check(stationDeal(L, P, "depot", buy) && walletBalance(P) == bal - price && b.count(T[buy].item) == had + T[buy].n && coins(P) == c0,
            "bought at the depot: paid from the account, the coins carried untouched");
      P.give(ItemStack(T[sell].item, T[sell].n));
      const int pay = stationPrice(P, T[sell]), bal2 = (int)walletBalance(P);
      check(stationDeal(L, P, "depot", sell) && walletBalance(P) == bal2 + pay && coins(P) == c0, "sold at the depot: paid into the account, no coins handed over");
      Player& Poor = *spawn("Poor");
      Poor.give(ItemStack("gold_coin", 500));
      check(!stationDeal(L, Poor, "depot", buy) && coins(Poor) == 500 && walletBalance(Poor) == 0, "coins in the bag don't pay at a stall: cash them in at the bank first");
    }
  }
  {   // a job turned in pays into the account
    const auto J = stationJobs(L, REALM_STATION);
    const StationJob* d = nullptr; for (auto& j : J) if (j.kind == "deliver") { d = &j; break; }
    if (!d) check(true, "(no delivery job today: the job pay check is skipped)");
    else {
      check(stationJobAct(L, P, d->id), "a delivery taken at the board");
      P.give(ItemStack(d->item, d->need));
      const i64 bal = walletBalance(P); const int c0 = coins(P);
      check(stationJobAct(L, P, d->id) && walletBalance(P) == bal + d->pay && coins(P) == c0, "the delivery turned in: its pay into the account");
    }
  }

  // ---- a guest's account: the host does what they ask, and sends their record back
  {
    Player& G = *spawn("Guest");
    G.realm = REALM_STATION;
    G.give(ItemStack("gold_coin", 12));
    bus.emit("netAction", json::array({"Guest", "content", json{{"k", "bank"}, {"op", "deposit"}, {"n", 12}}}));
    check(walletBalance(G) == 12 && coins(G) == 0 && walletBalance(P) != 12, "a guest's deposit at a station's bank: into their own account");
    bus.emit("netAction", json::array({"Guest", "content", json{{"k", "bank"}, {"op", "withdraw"}, {"n", 5}}}));
    check(walletBalance(G) == 7 && coins(G) == 5, "a guest's withdrawal: coins into their own bag");
    G.realm = REALM_MAIN;
    bus.emit("netAction", json::array({"Guest", "content", json{{"k", "bank"}, {"op", "deposit"}, {"n", 5}}}));
    check(walletBalance(G) == 7 && coins(G) == 5, "away from a station the bank isn't there: a guest's ask does nothing");
    Player copy; copy.name = "Guest";
    walletApply(copy, walletSync(G));
    check(walletBalance(copy) == 7 && walletLog(copy).size() == walletLog(G).size(), "the host's record of a guest's account reaches the guest whole");
  }

  // ---- ship blueprints from the vendor, and the workshop's builder for the docked ship (sim/ship_workshop.h)
  {
    Player& Bd = *spawn("Builder"); Bd.realm = REALM_STATION;
    const auto stock = blueprintStock();
    check(!stock.empty(), "the blueprint vendor's stock is the modules registry's (" + std::to_string(stock.size()) + ")");
    std::string want, other; int known = 0;
    for (auto& k : stock) { if (blueprintKnown(Bd, k)) known++; else if (want.empty()) want = k; else if (other.empty()) other = k; }
    check(known > 0, "the ship you started with: its own modules known (" + std::to_string(known) + ")");
    check(!want.empty() && blueprintPrice(want) > 0 && blueprintPrice("no_such_module") == 0, "the others for sale, each with a price (" + want + ": " + coinText(blueprintPrice(want)) + ")");
    check(!buyBlueprint(L, Bd, want) && blueprintsKnown(Bd).empty(), "an empty account: nothing bought");
    walletEarn(L, Bd, blueprintPrice(want) + 5, "a test");
    check(buyBlueprint(L, Bd, want) && blueprintKnown(Bd, want) && walletBalance(Bd) == 5, "bought: paid from the account, and known");
    check(!buyBlueprint(L, Bd, want) && walletBalance(Bd) == 5, "a blueprint known isn't sold twice");
    if (!other.empty()) {
      Bd.realm = REALM_MAIN; walletEarn(L, Bd, blueprintPrice(other), "a test");
      check(!buyBlueprint(L, Bd, other), "away from a station there's no vendor");
      Bd.realm = REALM_STATION;
      bus.emit("netAction", json::array({"Builder", "content", json{{"k", "blueprint"}, {"module", other}}}));
      check(blueprintKnown(Bd, other), "a guest's purchase is asked of the host and made there");
      Player copy; walletApply(copy, walletSync(Bd));
      check(blueprintKnown(copy, other) && blueprintKnown(copy, want), "...and their blueprints reach them with their account");
    }
    ShipBuildSite site;
    check(stationBuildSite("waystation", site) && site.realm == REALM_STATION && site.padCentre == stationPadCentre(STATION_BUILD_PAD), "the waystation's build pad, where its layout says");
    bool opened = false;
    setShipBuilderOpen([&](Level&, Player&, const ShipBuildSite& s) { opened = s.station == "waystation"; return true; });
    L.info.data["ship"] = json{{"orbit", "home"}};
    check(!stationOpenShipBuilder(L, Bd) && !opened, "the ship not docked here: the builder doesn't open");
    L.info.data["ship"] = json{{"orbit", "waystation"}};
    check(stationOpenShipBuilder(L, Bd) && opened, "docked on the build pad: the builder opens for it, with the pad's site");
    setShipBuilderOpen(nullptr);
    check(!stationOpenShipBuilder(L, Bd), "with no builder fitted the terminal says so");
    L.info.data.erase("ship");
  }

  // ---- an old save keeps its coins where they were
  {
    Player old; old.name = "Old";
    old.inv[3] = ItemStack("gold_coin", 37);
    json j = old.save();
    if (j.contains("data") && j["data"].is_object()) j["data"].erase("bank");
    Player back; back.load(j);
    check(coins(back) == 37 && walletBalance(back) == 0, "an old save loads with its 37 coins still in the bag and an empty account");
    walletEarn(L, back, 9, "a test");
    Player again; again.load(back.save());
    check(walletBalance(again) == 9 && coins(again) == 37, "the account is saved with the character");
  }

  printf("\n%d passed, %d failed\n", passes, fails);
  return fails ? 1 : 0;
}
