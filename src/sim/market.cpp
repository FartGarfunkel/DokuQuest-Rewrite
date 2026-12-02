// sim/market.cpp — see market.h. The prices:
//   the terminal sells at base x economy (its own goods 0.8, the ones it wants 1.45) x wealth (poor 1.1, average 1, wealthy
//   0.95) x what it's short of (bought from it lately: up to +60%); it pays 0.72 of base x economy (own 0.7, wanted 1.6) x
//   wealth (poor 0.88, wealthy 1.12) x what it's flush with (sold to it lately: a raw good 3% less a hundred, a made one 30%,
//   down to half). What's been traded eases back by half every day.
#include "sim/market.h"
#include "sim/station_kind.h"
#include "sim/wallet.h"
#include "sim/content.h"
#include "sim/crafting.h"
#include "sim/level.h"
#include "sim/player.h"
#include "core/registry.h"
#include "world/dims.h"

namespace dq {

namespace {
const std::vector<MarketGood>& goods() {
  static const std::vector<MarketGood> G = [] {
    std::vector<MarketGood> v;
    if (auto j = readJson(dataDir() / "space" / "market.json"); j && j->contains("goods"))
      for (const json& g : (*j)["goods"]) {
        MarketGood m; m.item = g.value("item", std::string()); m.cat = g.value("cat", std::string()); m.base = std::max(1, g.value("base", 1)); m.raw = g.value("raw", true);
        if (reg().item(m.item)) v.push_back(m);
      }
    return v;
  }();
  return G;
}
json& rec(Level& lv, const std::string& station) {
  if (!lv.info.data.is_object()) lv.info.data = json::object();
  json& M = lv.info.data["market"];
  if (!M.is_object()) M = json::object();
  json& r = M[station];
  if (!r.is_object()) r = json{{"sold", json::object()}, {"bought", json::object()}, {"day", lv.info.day}};
  // what's been traded eases back by half every day
  const i64 day = r.value("day", lv.info.day);
  if (lv.info.day > day) {
    const double k = std::pow(0.5, (double)(lv.info.day - day));
    for (const char* side : {"sold", "bought"}) {
      json& S = r[side]; json out = json::object();
      if (S.is_object()) for (auto& [it, n] : S.items()) { const double v = n.get<double>() * k; if (v >= 0.5) out[it] = v; }
      S = out;
    }
    r["day"] = lv.info.day;
  }
  return r;
}
double traded(const json& r, const char* side, const std::string& item) { return r.contains(side) && r[side].contains(item) ? r[side][item].get<double>() : 0.0; }
}  // namespace

const std::vector<MarketGood>& marketGoods() { return goods(); }
const char* marketCategoryName(const std::string& c) {
  if (c == "minerals") return "Minerals"; if (c == "energy") return "Energy"; if (c == "tech") return "Tech"; if (c == "components") return "Components";
  if (c == "commodities") return "Commodities"; if (c == "exotics") return "Exotics"; if (c == "alloys") return "Alloys";
  return "Goods";
}

std::vector<MarketLine> marketLines(Level& lv, const std::string& station) {
  std::vector<MarketLine> out;
  const StationKind* k = stationKind(station, (i32)lv.info.seed);
  if (!k) return out;
  json& r = rec(lv, station);
  const std::string own = economySells(k->economy), want = economyWants(k->economy);
  const double wS = k->wealth == 0 ? 1.1 : k->wealth == 2 ? 0.95 : 1.0, wB = k->wealth == 0 ? 0.88 : k->wealth == 2 ? 1.12 : 1.0;
  for (const MarketGood& g : goods()) {
    MarketLine l; l.item = g.item; l.cat = g.cat; l.cheap = g.cat == own; l.wanted = g.cat == want;
    const double per = g.raw ? 0.0003 : 0.003;   // (a hundred sold: 3% raw, 30% made)
    const double sold = traded(r, "sold", g.item), bought = traded(r, "bought", g.item);
    const double eS = l.cheap ? 0.8 : l.wanted ? 1.45 : 1.0, eB = l.cheap ? 0.7 : l.wanted ? 1.6 : 1.0;
    const double flush = std::max(0.5, 1.0 - per * sold), short_ = std::min(1.6, 1.0 + per * 0.5 * bought);
    l.sell = std::max(1, (int)std::lround(g.base * eS * wS * short_));
    l.buy = std::max(1, (int)std::floor(g.base * 0.72 * eB * wB * flush));   // (its offer rounded down)
    if (l.buy >= l.sell) l.sell = l.buy + 1;   // (the terminal never pays what it charges)
    l.trend = flush < 0.97 ? -1 : short_ > 1.03 ? 1 : 0;
    out.push_back(l);
  }
  return out;
}
const MarketLine* marketLine(const std::vector<MarketLine>& L, const std::string& item) { for (auto& l : L) if (l.item == item) return &l; return nullptr; }

bool marketDeal(Level& lv, Player& p, const std::string& station, const std::string& item, int n, bool buy) {
  auto say = [&](const std::string& t) { if (lv.fx) lv.fx->message(p.id, t); };
  if (n <= 0 || stationKeyOfRealm(p.realm) != station) return false;   // (at the station's own terminal)
  const auto L = marketLines(lv, station);
  const MarketLine* l = marketLine(L, item);
  if (!l) return false;
  const ItemDef* d = reg().item(item);
  const std::string name = d ? d->name : item;
  Bags bags{&p.inv, nullptr};
  json& r = rec(lv, station);
  if (buy) {
    const i64 cost = (i64)l->sell * n;
    if (!walletPay(lv, p, cost, std::to_string(n) + " " + name)) { say(std::to_string(n) + " " + name + " is " + coinText(cost) + "; your account holds " + coinText(walletBalance(p))); return false; }
    int left = n; const int stack = std::max(1, d ? d->maxStack : 64);
    while (left > 0) { const int k = std::min(left, stack); giveOrDrop(lv, p, ItemStack(item, k)); left -= k; }
    r["bought"][item] = traded(r, "bought", item) + n;
    say("Bought " + std::to_string(n) + " " + name + " for " + coinText(cost));
  } else {
    if (bags.count(item) < n) { say("You have " + std::to_string(bags.count(item)) + " " + name); return false; }
    bags.remove(item, n);
    // (each one sold at the price as it falls)
    i64 pay = 0;
    for (int i = 0; i < n; i++) {
      const MarketLine* now = marketLine(marketLines(lv, station), item);
      pay += now ? now->buy : l->buy;
      r["sold"][item] = traded(r, "sold", item) + 1;
    }
    walletEarn(lv, p, pay, std::to_string(n) + " " + name + " sold");
    say("Sold " + std::to_string(n) + " " + name + " for " + coinText(pay) + ", paid into your account");
  }
  if (lv.fx) lv.fx->sound("pop", p.pos, 8, 0.5f, 1.3f);
  return true;
}

void marketDealOrSend(Level& lv, Player& p, const std::string& item, int n, bool buy) {
  if (lv.isRemote()) contentAction(lv, p, "market", json{{"item", item}, {"n", n}, {"buy", buy}});
  else marketDeal(lv, p, stationKeyOfRealm(p.realm), item, n, buy);
}

} // namespace dq
