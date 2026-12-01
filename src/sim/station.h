// sim/station.h — the waystation's services (sim/station.cpp): its trade, and the use of its depot, terminal and med bay
#pragma once
#include "common/common.h"
#include <string>
#include <vector>

namespace dq {

class Level;
class Player;
struct UseCtx;

struct TradeLine { std::string item; int n = 1, price = 1; bool stationSells = true; };
std::vector<TradeLine> stationTrade(const std::string& stall);   // "depot" or "terminal": what it sells, then what it buys
bool stationDeal(Level& lv, Player& p, const std::string& stall, int index);   // buy it (or sell it) once
bool stationUse(UseCtx& u);

} // namespace dq
