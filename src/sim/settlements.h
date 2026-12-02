// sim/settlements.h — life in the settlements (gen/settlements.h makes them; data/space/settlements.json): their folk,
// their day, their talk, their trade, their quests and your standing with each people.
//
// The folk: creatures "settler", one for each of a plan's folk (a role, a people of the creator's, a bed, a place of
// work), come when someone is near the settlement and gone when everyone has left (not saved: the same ones come back,
// from the plan). Their record (Entity::data "folk", so the station folk's look draws them: render/folk_look.cpp):
//   k "settle_<role>", s their seed, pk their people, n their name, v the settlement's id, site its site record (any
//   machine makes the plan from it), i their place among the plan's folk, cl their people's cloth colours, p their pose
//   (sim/villagers.h NP_*), wk the work their hands do.
// Their day by the world's own sun (sim/beds.h): asleep in their beds at night (a guard keeps watch), at work by day
// (the smith at the anvil, the trader behind the stall, the innkeeper behind the bar), the tavern at dusk; the rest
// about the plaza and their doors. They find their way (sim/npc_path.cpp), sit in the seats and lie in the beds.
// Talk: used, a settler turns to you and its words come up beside it on a sheet you touch where it stands (its TALK,
// TRADE and WORK: ui/settle_talk.cpp, through the screens in the world: ui/world_screens.h), pad and mouse alike.
//
// Trade: their lines priced from the market's bases (tools/port/settlements.py), your standing taking 5% a step off what
// you pay and adding it to what you're paid; paid in the coins you carry, the rest from your account. The innkeeper rents
// a bed for the night (the tavern's beds: sleep there and your spawn is set there; anyone else's bed is theirs).
// Quests (data "quests"): fetch (the world's basics), hunt (a beast marked out on the land), deliver (a sealed parcel to
// another settlement's folk, or to someone across town), defend (a raid comes at the settlement; it's done when the
// raiders are down), find (a far site out on the land); each pays coins, standing with the giver's people, XP, and by
// your standing gear or a rolled tech module. None can't be done: every fetch is of what every world gives, every hunt
// and raid is made when it's taken, a delivery always has someone to take it, a find a site that's there.
// Standing (data "standing"): Stranger, Visitor, Friend, Trusted, Honoured, Hero, with each people.
// What's yours: Player::data "settle" {rep: {people: n}, q: {qid: quest}, room: {v, day}}; kept on the host for a guest
// and sent to their game (net/server_host.cpp "sl"); a guest's acts go to the host (netAction "settle").
#pragma once
#include "common/common.h"
#include "common/fs.h"
#include "gen/settlements.h"
#include <memory>
#include <string>
#include <vector>

namespace dq {

class Level;
class Player;
class Entity;
class Creature;

// ---- the settlements about ----
struct SettleRef { std::shared_ptr<const SettlePlan> plan; SettleSite site; int realm = 0; };
// the settlements on a far world within pad of a place (the land's own generator asks: the host's side)
std::vector<SettleRef> settlementsNear(Level& lv, int realm, vec3 at, float pad);
SettleRef settlementAtPos(Level& lv, int realm, vec3 at);   // the one whose ground you're on (within its reach)
json settleSiteJson(const SettleSite& s);
bool settleSiteFrom(const json& j, SettleSite& s);
SettleRef settlementOf(const Entity& e);   // a settler's (from its record; anywhere)

// ---- the folk ----
const json* settlerOf(const Entity& e);   // data "folk" when it's a settler's
int settlersIn(Level& lv, int realm);
// what a role does now: sleep | work | tavern | wander | patrol | watch (sun: the sun's height, -1..1; rising: the
// morning's)
std::string settleActivity(const std::string& role, float sun, bool rising, u32 seed);
std::string settleRoleTitle(const std::string& role);
std::string settleLine(Level& lv, const Entity& npc, int k);   // what they say (k: which of their lines)

// ---- standing with a people ----
double settleRep(const Player& p, const std::string& people);
int settleStep(double rep);                         // 0 Stranger .. 5 Hero
const char* settleStepName(int step);
void settleRepAdd(Level& lv, Player& p, const std::string& people, double n);

// ---- trade ----
struct SettleLine { std::string item, shown; int n = 1, price = 1; bool sells = true; int standing = 0; bool locked = false; std::string roll; u64 rollSeed = 0; };
std::vector<SettleLine> settleLines(Level& lv, const Player& p, const SettlePlan& s, int folk);
int settlePurse(Player& p);   // the coins you carry and your account's
bool settleDeal(Level& lv, Player& p, const SettlePlan& s, int folk, int line, std::string& said);

// ---- quests ----
json settleOffer(Level& lv, const Player& p, const SettlePlan& s, int folk, int realm);   // today's from them (null: none)
json* settleQuest(Player& p, const std::string& qid);
std::vector<std::string> settleQuestsFrom(const Player& p, const std::string& settleId, int folk);   // taken from them, not yet turned in
bool settleQuestReady(Level& lv, const Player& p, const json& q);
std::string settleQuestStatus(Level& lv, const Player& p, const json& q);   // "bring 6 more biomass", "done: go back"...
bool settleTake(Level& lv, Player& p, const SettlePlan& s, int folk, int realm, std::string& said);
bool settleTurnIn(Level& lv, Player& p, const SettlePlan& s, int folk, const std::string& qid, std::string& said);
bool settleHandOver(Level& lv, Player& p, const SettlePlan& s, int folk, std::string& said);   // a parcel for them
bool settleRentRoom(Level& lv, Player& p, const SettlePlan& s, std::string& said);
bool settleHasRoom(Level& lv, const Player& p, const std::string& settleId);

// a player's act at a settler (the talk sheet's buttons): {op: deal|take|turnin|parcel|room, v, site, i, line, q};
// done here on the host or single player, sent to the host from a guest
void settleActOrSend(Level& lv, Player& p, const json& act);
bool settleAct(Level& lv, Player& p, const json& act, std::string* said = nullptr);

// a settlement's own air: within its reach its people keep the air sweet (their air wards), on worlds whose own air is thin
// or worse (sim/suit.cpp placeAir asks); read from the folk about, so a guest's game agrees with the host's
bool settleAirAt(Level& lv, const Player& p);

void registerSettlements();   // core/init.cpp: the system, the settler's hooks

}  // namespace dq
