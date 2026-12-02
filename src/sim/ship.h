// sim/ship.h — the ship's state the screens read and the trips they start (sim/ship.cpp): where it orbits, its fuel, the
// places it can go and what each costs (the nav table's screen, ui/nav_screen.cpp).
#pragma once
#include "common/common.h"
#include <string>
#include <vector>

namespace dq {

class Level; struct LevelInfo;
class Player;

constexpr int SHIP_FUEL_MAX = 40;   // fuel cells the tank holds (two tanks' worth)
constexpr int SHIP_FUEL_RESERVE = 12;   // what its reserve bay holds while the tank is cracked (before the tank repair)

struct NavDest {
  std::string key, name, kind, notes;   // "home" or a world's key (gen/space_bodies.h)
  int tier = 0, rad = 0;
  float gravity = 1, tempDay = 15, tempNight = 5;
  std::string air = "breathable";
  int cost = 0;          // fuel cells there
  int costBack = 0;      // and from there home
  float seconds = 0;     // the cruise
  bool here = false;     // where the ship is now
  bool can = false;      // it can go (fuel enough, the systems mended, nobody left below)
  bool crawl = false;    // home on the generator alone, slowly (no fuel)
  bool jump = false;     // a jump to another star (or home from one): the jump coil (repair 8)
  std::string star;      // the star a far world goes round ("Velor, a red dwarf")
  std::string why;       // why not, or a warning
};

std::string shipOrbitKey(Level& lv);         // "home", "moon", ...
std::string shipOrbitName(Level& lv);
int shipOrbitRealm(Level& lv);               // the realm under the ship: the home world's or the world's
int shipFuel(Level& lv);
int shipRepairNo(const std::string& key);    // a repair's number in the order (data/space/repairs.json: "cargo" is 4), 99 unknown
int shipFuelCap(Level& lv);                  // what it can hold now: the reserve bay till the tank is mended, then the tank
bool shipInTransit(Level& lv);
bool shipDriveMended(Level& lv);
// the ship's modules summed (sim/ship_modules.h), for the systems that read them: a stat's sum ("cargo", "scan", "shield",
// "agility", "jump", "power", "crew", "firepower"; 0 none), and the scanners', the turn's and the jump drive's reach
// against the scout's (1: the scout's own; the jump's for the galaxy's jumps to read)
float shipStat(Level& lv, const std::string& key);
float shipScanScale(Level& lv);
float shipAgilityScale(Level& lv);
float shipJumpScale(Level& lv);             // the drive's repair done: it can burn (the hull's plumes idle; full in transit)
bool shipDriveMendedInfo(const LevelInfo& info);   // (the same from a save's record, no world open)
float shipTransitLeft(Level& lv);            // seconds till it arrives
std::vector<NavDest> navDestinations(Level& lv);
// set off (the nav table's engage): false and a message to the player if it can't
bool shipTravel(Level& lv, Player& p, const std::string& to);
// for testing (sim/ship_debug.cpp: /ship and the computer's DEBUG page in creative): every repair up to n done at once as if
// fitted by hand (the breaker thrown first), the tank filled; returns the repairs done. The tank set; a trip under way over
// at once; beamed down to the world it's over; brought aboard
int shipDebugRepair(Level& lv, Player* p, int upTo);
void shipDebugFuel(Level& lv, int n);
void shipDebugArriveNow(Level& lv);
void shipDebugBeamDown(Level& lv, Player& p);
void shipDebugBoard(Level& lv, Player& p);
void shipTravelOrSend(Level& lv, Player& p, const std::string& to);   // a guest's course goes to the host (sim/content.cpp)
// a fault in flight (sim/ship.cpp): "breaker", "coil", "leak"; "" when none
std::string shipFaultKind(Level& lv);
// the repairs in their order, for the ship's screens (ui/screen_apps.cpp): each one's name, done or not; the next one's
// still-wanted parts from that player's bags ("" when they have it all; p null: not looked at)
struct RepairLine { int n = 0; std::string key, name, fixed, needs; bool done = false, next = false, locked = false; };
std::vector<RepairLine> shipRepairs(Level& lv, Player* p);
bool shipRepairAt(Level& lv, Player* p, ivec3 at, RepairLine& out);   // the repair a burnt-out panel there (global y) stands for
int shipRepairsDone(Level& lv);
bool shipPowered(Level& lv);
void shipStartFault(Level& lv, const std::string& kind);
// woken aboard (a bed on the ship, sim/beds.h) before its deck is in: held where the bed is till it is
void shipHoldAt(Level& lv, Player& p, vec3 at);

// the keel (sim/ship_keel.cpp; data/space/keels.json): its Mk, the build zone round the hull (global y), a refit one Mk up
// (the ship grows its piece for the new Mk; false and a message to the player, if one's given, when it can't)
int shipKeel(Level& lv);
int shipKeelMax();
void shipZone(Level& lv, ivec3& lo, ivec3& hi);
bool shipInZone(Level& lv, ivec3 p);
bool shipRefit(Level& lv, Player* p, int mk);
bool keelKitUse(struct UseCtx& u);
// a ship of your own (sim/ship_commission.cpp): the Ship Keel surveyed and the hull commissioned; carried out aboard
bool shipKeelUse(struct UseCtx& u);
void commissionTick(Level& lv);

} // namespace dq
