// sim/station.cpp — the waystation's services (gen/station_realm.cpp builds it): its fuel depot and trade terminal sell
// and buy for emeralds (data/space/station.json; ui/trade_screen.cpp), its med bay heals you whole and clears the radiation
// you've taken in.
#include "sim/station.h"
#include "sim/content.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/crafting.h"
#include "core/registry.h"
#include "world/world.h"

namespace dq {

void openScreen(Level& lv, const Player& p, const std::string& kind, const json& opts);   // sim/gameplay.h

namespace {
const json& stock() { static const json S = readJson(dataDir() / "space" / "station.json").value_or(json::object()); return S; }
std::string currency() { return stock().value("currency", std::string("emerald")); }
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
  const std::string money = currency();
  auto label = [](const std::string& k) { const ItemDef* d = reg().item(k); return d ? d->name : k; };
  if (t.stationSells) {
    if (bags.count(money) < t.price) { lv.fx->message(p.id, "That's " + std::to_string(t.price) + " " + label(money) + (t.price == 1 ? "" : "s")); return false; }
    bags.remove(money, t.price);
    p.give(ItemStack(t.item, t.n));
    lv.fx->message(p.id, "Bought " + std::to_string(t.n) + " " + label(t.item));
  } else {
    if (bags.count(t.item) < t.n) { lv.fx->message(p.id, "They want " + std::to_string(t.n) + " " + label(t.item)); return false; }
    bags.remove(t.item, t.n);
    p.give(ItemStack(money, t.price));
    lv.fx->message(p.id, "Sold " + std::to_string(t.n) + " " + label(t.item) + " for " + std::to_string(t.price) + " " + label(money) + (t.price == 1 ? "" : "s"));
  }
  lv.fx->sound("pop", p.pos, 8, 0.5f, 1.2f);
  return true;
}

bool stationUse(UseCtx& u) {
  if (!u.hasHit()) return false;
  Level& lv = u.lv; Player& p = u.p;
  const BlockDef& b = reg().block(u.world().getBlock(u.hit.x, u.hit.y, u.hit.z));
  if (b.has("fuelDepot") || b.has("tradeTerminal")) {
    if (!lv.isRemote()) openScreen(lv, p, "trade", {{"stall", b.has("fuelDepot") ? "depot" : "terminal"}, {"name", b.name}});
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
