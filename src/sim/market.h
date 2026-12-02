// sim/market.h — the galaxy trade terminal's market (docs/research/OPEN_SPACE_NOTES.md 3.8): goods in seven categories
// (data/space/market.json: each an item, its category, its base value, raw or made), priced at each station by its
// system's economy (sim/station_kind.h: it sells its own category cheap and pays well for the one it wants), its wealth
// (poor dearer to buy from and meaner to sell to, wealthy the other way), and what's been sold to it and bought from it
// lately (a raw good sold by the hundred moves its price a little, a made one a lot; it eases back over the days). Deals
// go through your bank account (sim/wallet.h). What's been traded is kept per station in the world's data ("market").
#pragma once
#include "common/common.h"
#include "common/fs.h"
#include <string>
#include <vector>

namespace dq {

class Level;
class Player;

struct MarketGood { std::string item, cat; int base = 1; bool raw = true; };
const std::vector<MarketGood>& marketGoods();
const char* marketCategoryName(const std::string& cat);   // "Minerals", ...

struct MarketLine {
  std::string item, cat;
  int sell = 1;       // what the terminal sells one for (you pay)
  int buy = 1;        // what it pays for one (you get)
  int trend = 0;      // -1: below its usual here (much sold lately), +1 above (much bought), 0 steady
  bool cheap = false, wanted = false;   // the system's own goods / the ones it wants
};
// the terminal's prices at a station now
std::vector<MarketLine> marketLines(Level& lv, const std::string& station);
const MarketLine* marketLine(const std::vector<MarketLine>& L, const std::string& item);
// n bought from the terminal (buy) or sold to it; false (and why, said) if not
bool marketDeal(Level& lv, Player& p, const std::string& station, const std::string& item, int n, bool buy);
void marketDealOrSend(Level& lv, Player& p, const std::string& item, int n, bool buy);   // at the station you're aboard; a guest's goes to the host

} // namespace dq
