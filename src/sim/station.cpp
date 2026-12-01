// sim/station.cpp — the waystation's services (gen/station_realm.cpp builds it): its fuel depot and trade terminal sell
// and buy for gold coins as the villages do (data/space/station.json; ui/trade_screen.cpp), its med bay heals you whole and clears the radiation
// you've taken in.
#include "sim/station.h"
#include "sim/content.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/crafting.h"
#include "core/registry.h"
#include "world/world.h"
#include "sim/villagers_internal.h"

namespace dq {

void openScreen(Level& lv, const Player& p, const std::string& kind, const json& opts);   // sim/gameplay.h

namespace {
const json& stock() { static const json S = readJson(dataDir() / "space" / "station.json").value_or(json::object()); return S; }
}

std::vector<TradeLine> stationTrade(const std::string& stall) {
  std::vector<TradeLine> out;
  const json& S = stock();
  if (!S.contains(stall)) return out;
  for (const char* side : {"sells", "buys"})
    for (const json& l : S[stall].value(side, json::array())) {
      TradeLine t; t.item = l.value("item", std::string()); t.n = l.value("n", 1); t.price = l.value("price", 1); t.stationSells = std::string(side) == "sells";
      if (reg().item(t.item)) out.push_back(t);
    }
  return out;
}

bool stationDeal(Level& lv, Player& p, const std::string& stall, int index) {
  const auto T = stationTrade(stall);
  if (index < 0 || index >= (int)T.size()) return false;
  const TradeLine& t = T[index];
  Bags bags{&p.inv, nullptr};
  auto label = [](const std::string& k) { const ItemDef* d = reg().item(k); return d ? d->name : k; };
  auto coins = [](int n) { return std::to_string(n) + " gold coin" + (n == 1 ? "" : "s"); };
  const int price = stationPrice(p, t);   // (your standing here: sim/station.h)
  if (t.stationSells) {   // (paid as at a village's shop: coins first, emeralds at their worth)
    if (!payCoins(lv, p, price)) { lv.fx->message(p.id, "That's " + coins(price) + ". You haven't enough."); return false; }
    p.give(ItemStack(t.item, t.n));
    lv.fx->message(p.id, "Bought " + std::to_string(t.n) + " " + label(t.item) + " for " + coins(price));
  } else {
    if (bags.count(t.item) < t.n) { lv.fx->message(p.id, "They want " + std::to_string(t.n) + " " + label(t.item)); return false; }
    bags.remove(t.item, t.n);
    p.give(ItemStack("gold_coin", price));
    lv.fx->message(p.id, "Sold " + std::to_string(t.n) + " " + label(t.item) + " for " + coins(price));
  }
  lv.fx->sound("pop", p.pos, 8, 0.5f, 1.2f);
  return true;
}

int stationPurse(Player& p) { return purseOf(p); }

namespace { const int STEPS[6] = {0, 20, 60, 150, 300, 600}; const char* NAMES[6] = {"Stranger", "Visitor", "Friend", "Trusted", "Honoured", "Hero"}; }
int stationStanding(const Player& p) { return p.data.is_object() ? p.data.value("standing", 0) : 0; }
int stationStandingLevel(const Player& p) { const int s = stationStanding(p); int l = 0; while (l < 5 && s >= STEPS[l + 1]) l++; return l; }
const char* stationStandingName(const Player& p) { return NAMES[stationStandingLevel(p)]; }
int stationPrice(const Player& p, const TradeLine& t) {
  const int l = stationStandingLevel(p);
  return t.stationSells ? std::max(1, (int)std::lround(t.price * (1.0 - 0.05 * l))) : t.price + (t.price * l + 9) / 20;   // (and a little more for what you sell)
}

void stationDealOrSend(Level& lv, Player& p, const std::string& stall, int index) {
  if (lv.isRemote()) contentAction(lv, p, "stationDeal", json{{"stall", stall}, {"index", index}});
  else stationDeal(lv, p, stall, index);
}
void stationJobOrSend(Level& lv, Player& p, const std::string& id) {
  if (lv.isRemote()) contentAction(lv, p, "stationJob", json{{"id", id}});
  else stationJobAct(lv, p, id);
}

bool stationUse(UseCtx& u) {
  if (!u.hasHit()) return false;
  Level& lv = u.lv; Player& p = u.p;
  const BlockDef& b = reg().block(u.world().getBlock(u.hit.x, u.hit.y, u.hit.z));
  if (b.has("fuelDepot") || b.has("tradeTerminal") || b.has("shipyard")) {
    const char* stall = b.has("fuelDepot") ? "depot" : b.has("shipyard") ? "shipyard" : "terminal";
    if (!lv.isRemote()) openScreen(lv, p, "trade", {{"stall", stall}, {"name", b.name}});
    return true;
  }
  if (b.has("jobBoard")) {
    if (!lv.isRemote()) openScreen(lv, p, "jobs", json::object());
    return true;
  }
  if (b.has("medBay")) {
    if (lv.isRemote()) return true;
    const bool dosed = p.dose > 0;
    p.dose = 0; p.exposure = 0; p.recalcMax(); p.hp = p.maxHp;
    lv.fx->particles("heart", p.pos + vec3(0, 1.6f, 0), 6);
    lv.fx->sound("levelup", p.pos, 10, 0.4f, 1.6f);
    lv.fx->message(p.id, dosed ? "The med bay hums over you: healed, and the radiation is out of you" : "The med bay hums over you: healed", "good");
    return true;
  }
  return false;
}

} // namespace dq
