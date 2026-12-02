// sim/wallet.h — your bank account: a balance of gold coins kept on your character (Player::data "bank"), not carried.
// Gold coins stay a real item: the villages, keepers, treasure, fishing and thieves deal in the coins you carry, as ever.
// At a station's terminals the bank cashes the coins from your bags into the account and draws them out again as coins
// (so the money is good in the villages too). The space economy deals in the account: the trade terminal, the stalls'
// keepers, the shipyard's parts and the job board's pay. Each player has their own account (a guest's is kept by the host
// and sent back to them with the rest of their record: walletSync / walletApply). Shown on the tablet (its header and
// the Stats page: ui/wallet_ui.cpp).
//
// The record: {"bal": n, "log": [{"d": day, "n": +in / -out, "w": what}, ... the last WALLET_LOG entries, newest last]}.
#pragma once
#include "common/common.h"
#include "common/fs.h"
#include <string>

namespace dq {

class Level;
class Player;

constexpr const char* WALLET_COIN = "gold_coin";
constexpr int WALLET_LOG = 16;

i64 walletBalance(const Player& p);
const json& walletLog(const Player& p);            // the account's last entries (an empty array: none)
int coinsCarried(Player& p);                       // the gold coins in your bags
// pay from the account: false (nothing taken) when it holds less than the amount
bool walletPay(Level& lv, Player& p, i64 amount, const std::string& what);
void walletEarn(Level& lv, Player& p, i64 amount, const std::string& what);
// the bank: n coins from the bags into the account (n < 0: all of them) / out of it as coins into the bags (what doesn't
// fit dropped at your feet). Each returns how many moved (0: none: nothing to cash in, or the account is short)
int walletDeposit(Level& lv, Player& p, int n);
int walletWithdraw(Level& lv, Player& p, int n);
// the bank used from a terminal: done here (single player, the host), or asked of the host by a guest ("deposit" or
// "withdraw"); the host does it only while the player is at a station (sim/content.cpp)
void walletOrSend(Level& lv, Player& p, const std::string& op, int n);
bool walletAct(Level& lv, Player& p, const std::string& op, int n);   // the host's side of a guest's ask (checked)
// a guest's account as the host keeps it, and applied on the guest's side (net/server_host.cpp "bk", net/client.cpp)
json walletSync(const Player& p);
void walletApply(Player& p, const json& j);
std::string coinText(i64 n);                       // "1 coin", "1,234 coins"
std::string coinNumber(i64 n);                     // "1,234"

} // namespace dq
