// sim/station.h — the waystation's services (sim/station.cpp): its trade, and the use of its depot, terminal and med bay
#pragma once
#include "common/common.h"
#include <string>
#include <vector>

namespace dq {

class Level;
class Player;
struct UseCtx;

struct TradeLine {
  std::string item; int n = 1, price = 1; bool stationSells = true; std::string flag;   // flag: only once the world's data has it
  // a rolled line (tools/port/multitools.py "roll": multitool, tool, suit, ship): today's own multitool or upgrade module,
  // rolled from the world's seed, the day, the stall and the line (core/tech_modules.h); `shown` its name with its class
  std::string roll, shown; u64 rollSeed = 0;
};
struct ItemStack;
ItemStack stationLineStack(const TradeLine& t);   // what buying it gives (a rolled line: the rolled one)
std::vector<TradeLine> stationTrade(const std::string& stall);   // "depot", "terminal" or "shipyard": what it sells, then what it buys
void stationTradeWorld(Level* lv);   // the world whose data the lines with a flag wait on (the trade screen and a deal set it)
bool stationDeal(Level& lv, Player& p, const std::string& stall, int index);   // buy it (or sell it) once
int stationPurse(Player& p);   // what your bank account holds (sim/wallet.h): the station deals in it
// standing at the waystation (Player::data "standing", the host's; jobs done raise it): its name on the villages' ladder
// (Stranger, Visitor, Friend, Trusted, Honoured, Hero), and the share off the stalls' prices it brings (5% a step)
int stationStanding(const Player& p);
int stationStandingLevel(const Player& p);
const char* stationStandingName(const Player& p);
int stationPrice(const Player& p, const TradeLine& t);   // what it costs (or pays) you
bool stationUse(UseCtx& u);

// the job board (sim/station_jobs.cpp; data/space/jobs.json): today's jobs, the same for everyone; a player's own state of
// one; take it, or turn it in (a delivery's goods go from the bag, a bounty's kills are counted on its world)
struct StationJob { std::string id, kind, title, text, item, type, world; int need = 1, pay = 0, xp = 0; };
struct JobState { bool taken = false, done = false; int have = 0; };
std::vector<StationJob> stationJobs(Level& lv, int realm = 8);   // the station's (its realm: REALM_STATION, or a far star's)
JobState stationJobState(Player& p, const StationJob& j, i64 day);
bool stationJobAct(Level& lv, Player& p, const std::string& id);
// a guest's deal or job goes to the host (sim/content.cpp's "content" action); the host's own is done at once
void stationDealOrSend(Level& lv, Player& p, const std::string& stall, int index);
int stationLineIndex(Level& lv, const std::string& stall, const std::string& item, bool sells);   // -1: not on offer here
void stationJobOrSend(Level& lv, Player& p, const std::string& id);

} // namespace dq
