// sim/station.cpp — the waystation's services (gen/station_realm.cpp builds it): its fuel depot and trade terminal sell
// and buy through your bank account (sim/wallet.h: coins are cashed in at its bank first; data/space/station.json;
// ui/station_apps.cpp), its med bay heals you whole and clears the radiation you've taken in.
#include "sim/station.h"
#include "sim/content.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/crafting.h"
#include "core/registry.h"
#include "world/world.h"
#include "sim/villagers_internal.h"
#include "sim/wallet.h"
#include "sim/ship_workshop.h"

#include "core/tech_modules.h"
#include "core/tool_parts.h"
#include "common/seeds.h"

namespace dq {

void openScreen(Level& lv, const Player& p, const std::string& kind, const json& opts);   // sim/gameplay.h

namespace {
Level* g_tradeLevel = nullptr;   // (the open world, for lines that wait on something in it: stationTradeWorld)
const json& stock() { static const json S = readJson(dataDir() / "space" / "station.json").value_or(json::object()); return S; }
}

std::vector<TradeLine> stationTrade(const std::string& stall) {
  std::vector<TradeLine> out;
  const json& S = stock();
  if (!S.contains(stall)) return out;
  for (const char* side : {"sells", "buys"})
    for (const json& l : S[stall].value(side, json::array())) {
      TradeLine t; t.item = l.value("item", std::string()); t.n = l.value("n", 1); t.price = l.value("price", 1); t.stationSells = std::string(side) == "sells";
      t.flag = l.value("flag", std::string());
      t.roll = l.value("roll", std::string());
      if (!t.roll.empty()) {   // (today's: the world's seed, the day, the stall, the line)
        const i64 day = g_tradeLevel ? g_tradeLevel->info.day : 0;
        const i32 seed = g_tradeLevel ? g_tradeLevel->info.seed : 0;
        t.rollSeed = seeds::mix64(seeds::hashStr(stall) ^ ((u64)(u32)seed << 20) ^ ((u64)day * 0x9E3779B97F4A7C15ull) ^ (u64)out.size());
        t.shown = stackName(stationLineStack(t));
      }
      if (reg().item(t.item) && (t.flag.empty() || (g_tradeLevel && g_tradeLevel->info.data.is_object() && g_tradeLevel->info.data.value(t.flag, false)))) out.push_back(t);
    }
  return out;
}

void stationTradeWorld(Level* lv) { g_tradeLevel = lv; }

ItemStack stationLineStack(const TradeLine& t) {
  if (t.roll == "multitool") return rollMultitool(t.rollSeed, 1, 1 + (int)(seeds::mix64(t.rollSeed ^ 0x4D4Bull) % 2));   // (a Mk1 or Mk2, its class by the odds)
  if (t.roll == "tool" || t.roll == "suit" || t.roll == "ship") { const std::string id = rollTechModuleId(t.rollSeed, t.roll, 1); if (!id.empty()) return techModuleStack(id); }
  return ItemStack(t.item, t.n);
}

bool stationDeal(Level& lv, Player& p, const std::string& stall, int index) {
  stationTradeWorld(&lv);
  const auto T = stationTrade(stall);
  if (index < 0 || index >= (int)T.size()) return false;
  const TradeLine& t = T[index];
  Bags bags{&p.inv, nullptr};
  auto label = [](const std::string& k) { const ItemDef* d = reg().item(k); return d ? d->name : k; };
  const int price = stationPrice(p, t);   // (your standing here: sim/station.h)
  if (t.stationSells) {   // (paid from your account: sim/wallet.h)
    if (!walletPay(lv, p, price, label(t.item))) {
      lv.fx->message(p.id, "That's " + coinText(price) + ". Your account holds " + coinText(walletBalance(p)) + (coinsCarried(p) > 0 ? ": cash your coins in at the bank" : ""));
      return false;
    }
    giveOrDrop(lv, p, stationLineStack(t));   // (a rolled line: today's rolled one)
    lv.fx->message(p.id, "Bought " + std::to_string(t.n) + " " + (t.shown.empty() ? label(t.item) : t.shown) + " for " + coinText(price));
  } else {
    if (bags.count(t.item) < t.n) { lv.fx->message(p.id, "They want " + std::to_string(t.n) + " " + label(t.item)); return false; }
    bags.remove(t.item, t.n);
    walletEarn(lv, p, price, label(t.item));
    lv.fx->message(p.id, "Sold " + std::to_string(t.n) + " " + label(t.item) + " for " + coinText(price) + ", paid into your account");
  }
  lv.fx->sound("pop", p.pos, 8, 0.5f, 1.2f);
  return true;
}

int stationPurse(Player& p) { return (int)std::min<i64>(walletBalance(p), 2000000000); }

namespace { const int STEPS[6] = {0, 20, 60, 150, 300, 600}; const char* NAMES[6] = {"Stranger", "Visitor", "Friend", "Trusted", "Honoured", "Hero"}; }
int stationStanding(const Player& p) { return p.data.is_object() ? p.data.value("standing", 0) : 0; }
int stationStandingLevel(const Player& p) { const int s = stationStanding(p); int l = 0; while (l < 5 && s >= STEPS[l + 1]) l++; return l; }
const char* stationStandingName(const Player& p) { return NAMES[stationStandingLevel(p)]; }
int stationPrice(const Player& p, const TradeLine& t) {
  const int l = stationStandingLevel(p);
  return t.stationSells ? std::max(1, (int)std::lround(t.price * (1.0 - 0.05 * l))) : t.price + (t.price * l + 9) / 20;   // (and a little more for what you sell)
}

void stationDealOrSend(Level& lv, Player& p, const std::string& stall, int index) {
  if (lv.isRemote()) {   // (by what it is, not where it sits in the list: the host's list may differ from ours)
    stationTradeWorld(&lv);
    const auto T = stationTrade(stall);
    if (index < 0 || index >= (int)T.size()) return;
    contentAction(lv, p, "stationDeal", json{{"stall", stall}, {"item", T[index].item}, {"sells", T[index].stationSells}});
  } else stationDeal(lv, p, stall, index);
}
int stationLineIndex(Level& lv, const std::string& stall, const std::string& item, bool sells) {
  stationTradeWorld(&lv);
  const auto T = stationTrade(stall);
  for (int i = 0; i < (int)T.size(); i++) if (T[i].item == item && T[i].stationSells == sells) return i;
  return -1;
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
  if (b.has("blueprintVendor")) {   // the blueprint vendor's terminal (sim/ship_workshop.h)
    if (!lv.isRemote()) openScreen(lv, p, "terminal", {{"name", b.name}, {"apps", json::array({json{{"app", "blueprints"}}})}});
    return true;
  }
  if (b.has("shipWorkshop")) {   // the ship workshop's terminal by the build pad: the builder for your docked ship
    if (!lv.isRemote()) stationOpenShipBuilder(lv, p);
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
