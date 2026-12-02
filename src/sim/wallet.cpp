// sim/wallet.cpp — see wallet.h
#include "sim/wallet.h"
#include "sim/content.h"
#include "sim/crafting.h"
#include "sim/level.h"
#include "sim/player.h"
#include "world/dims.h"
#include "core/registry.h"

namespace dq {

namespace {
json& rec(Player& p) {
  if (!p.data.is_object()) p.data = json::object();
  json& b = p.data["bank"];
  if (!b.is_object()) b = json{{"bal", 0}, {"log", json::array()}};
  if (!b.contains("bal") || !b["bal"].is_number_integer()) b["bal"] = 0;
  if (!b.contains("log") || !b["log"].is_array()) b["log"] = json::array();
  return b;
}
void note(Level& lv, Player& p, i64 n, const std::string& what) {
  json& L = rec(p)["log"];
  L.push_back(json{{"d", lv.info.day}, {"n", n}, {"w", what}});
  while (L.size() > (size_t)WALLET_LOG) L.erase(L.begin());
}
void setBal(Player& p, i64 v) { rec(p)["bal"] = std::max<i64>(0, v); }
}  // namespace

i64 walletBalance(const Player& p) {
  if (!p.data.is_object() || !p.data.contains("bank") || !p.data["bank"].is_object()) return 0;
  const json& b = p.data["bank"];
  return b.contains("bal") && b["bal"].is_number_integer() ? std::max<i64>(0, b["bal"].get<i64>()) : 0;
}
const json& walletLog(const Player& p) {
  static const json E = json::array();
  if (!p.data.is_object() || !p.data.contains("bank") || !p.data["bank"].is_object()) return E;
  const json& b = p.data["bank"];
  return b.contains("log") && b["log"].is_array() ? b["log"] : E;
}
int coinsCarried(Player& p) { Bags b{&p.inv, nullptr}; return b.count(WALLET_COIN); }

bool walletPay(Level& lv, Player& p, i64 amount, const std::string& what) {
  if (amount <= 0) return true;
  const i64 bal = walletBalance(p);
  if (bal < amount) return false;
  setBal(p, bal - amount);
  note(lv, p, -amount, what);
  return true;
}
void walletEarn(Level& lv, Player& p, i64 amount, const std::string& what) {
  if (amount <= 0) return;
  setBal(p, walletBalance(p) + amount);
  note(lv, p, amount, what);
}

int walletDeposit(Level& lv, Player& p, int n) {
  const int have = coinsCarried(p);
  const int k = n < 0 ? have : std::min(n, have);
  if (k <= 0) return 0;
  Bags b{&p.inv, nullptr};
  const int left = b.remove(WALLET_COIN, k);
  const int moved = k - left;
  if (moved <= 0) return 0;
  setBal(p, walletBalance(p) + moved);
  note(lv, p, moved, "coins cashed in");
  return moved;
}
int walletWithdraw(Level& lv, Player& p, int n) {
  if (n <= 0 || walletBalance(p) < n) return 0;
  setBal(p, walletBalance(p) - n);
  note(lv, p, -(i64)n, "coins drawn out");
  int left = n;
  const int stack = std::max(1, reg().item(WALLET_COIN) ? reg().item(WALLET_COIN)->maxStack : 64);
  while (left > 0) { const int k = std::min(left, stack); giveOrDrop(lv, p, ItemStack(WALLET_COIN, k)); left -= k; }
  return n;
}

bool walletAct(Level& lv, Player& p, const std::string& op, int n) {
  if (!isStationRealm(p.realm)) return false;   // (the bank is at a station's terminals)
  if (op == "deposit") return walletDeposit(lv, p, n) > 0;
  if (op == "withdraw") return walletWithdraw(lv, p, n) > 0;
  return false;
}
void walletOrSend(Level& lv, Player& p, const std::string& op, int n) {
  if (lv.isRemote()) contentAction(lv, p, "bank", json{{"op", op}, {"n", n}});
  else {
    const i64 before = walletBalance(p);
    if (walletAct(lv, p, op, n) && lv.fx) {
      const i64 d = walletBalance(p) - before;
      lv.fx->message(p.id, d > 0 ? "Cashed in " + coinText(d) + ": the account holds " + coinText(walletBalance(p))
                                 : "Drew out " + coinText(-d) + ": the account holds " + coinText(walletBalance(p)), "good");
      lv.fx->sound("pop", p.pos, 8, 0.5f, 1.4f);
    }
  }
}

json walletSync(const Player& p) {   // (the ship blueprints bought ride along: sim/ship_workshop.h)
  if (!p.data.is_object() || !p.data.contains("bank")) return json();
  json j = p.data["bank"];
  if (j.is_object() && p.data.contains("blueprints")) j["_bp"] = p.data["blueprints"];
  return j;
}
void walletApply(Player& p, const json& j) {
  if (!p.data.is_object()) p.data = json::object();
  if (j.is_object()) {
    json b = j;
    if (b.contains("_bp")) { p.data["blueprints"] = b["_bp"]; b.erase("_bp"); }
    p.data["bank"] = b;
  } else p.data.erase("bank");
}

std::string coinNumber(i64 n) {
  std::string s = std::to_string(n < 0 ? -n : n), out;
  for (size_t i = 0; i < s.size(); i++) { if (i && (s.size() - i) % 3 == 0) out += ','; out += s[i]; }
  return (n < 0 ? "-" : "") + out;
}
std::string coinText(i64 n) { return coinNumber(n) + (n == 1 || n == -1 ? " coin" : " coins"); }

} // namespace dq
