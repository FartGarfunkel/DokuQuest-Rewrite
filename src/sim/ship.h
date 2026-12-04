// sim/ship.h — the ship's state the screens read and the trips they start (sim/ship.cpp): where it orbits, its fuel, the
// places it can go and what each costs (the nav table's screen, ui/nav_screen.cpp).
#pragma once
#include "common/common.h"
#include "common/fs.h"
#include <functional>
#include <map>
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
  // a jump's star (gen/galaxy.h): its key ("home", "s3", "s1048923745"), colour, how far, how far from the core, been there
  std::string starKey, cls;
  double ly = 0, coreLy = 0;
  bool visited = false;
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
// a jump to that star from where the ship is (its first world's key in out.key; "home" for home), judged: in reach, fuel,
// the coil mended, nobody left below. False: no such star (or the ship is at it). The galaxy map's JUMP and shipTravel
// take any star this way (the nav list keeps only the nearest few)
bool shipJumpDest(Level& lv, const std::string& starKey, NavDest& out);
// the ship's numbers summed: its modules' (sim/ship_modules.h shipAssemblyStats; a ship of the older designs, with no
// assembly, the scout's), the jump coil's boosters fitted (shipRec "boosters": item keys, each its "coilBooster" light-years
// as "jumpLy"), and the tech fitted to the ship (shipRec "tech": the bench's rolled upgrades, "template#seed", summed by
// core/tech_modules.h techSums: a family with "jumpLy" or "jumpPct" reaches the hyperdrive; an object's own "stats" added as
// they are)
std::map<std::string, float> shipStats(Level& lv);
// the rolled ship tech's own numbers (the tech modules: "template#seed" entries, or whatever it keeps in shipRec "tech"):
// set once at start-up, it adds each entry's stats in (its "jumpLy" / "jumpPct" reach the hyperdrive); without one, an
// entry's own "stats" object is added as it is
using ShipTechStatsFn = std::function<void(const json& entry, std::map<std::string, float>& stats)>;
void setShipTechStats(ShipTechStatsFn f);
// the hyperdrive's reach in light-years (gen/galaxy.h galaxyJumpRange over shipStats): 0 till the jump coil is mended
double shipJumpRange(Level& lv);
// the star the ship is at ("home", "s3", "s1048923745"): where the galaxy map is centred; under way, where it left from
std::string shipStarKey(Level& lv);
bool shipHasJumped(Level& lv);             // the jump coil has taken her to another star at least once
// the jump coil booster in that player's hand fitted to the ship (aboard, the coil mended, one of each Mk); false and a
// message to the player when it can't be
bool shipFitBooster(Level& lv, Player& p);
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
void shipTravelOrSend(Level& lv, Player& p, const std::string& to);
// main power back up (the ship's mind rebooted, sim/ship_mind.cpp): the lamps, the emergency lights out, the debris sites
void shipPowerUp(Level& lv, Player& p);
// standing on the teleporter pad at cell c (global y): your feet on its plate (its use and its beam ask for it)
bool standingOnPad(const Player& p, ivec3 c);
// the teleporter pad's menu (ui/teleport_screen.cpp): beam down to its choice (beamTargets' order, the world below first)
void shipPadBeam(Level& lv, Player& p, int choice);
void shipPadBeamOrSend(Level& lv, Player& p, int choice);   // a guest's goes to the host   // a guest's course goes to the host (sim/content.cpp)
// the trip under way called off: the drive spools down where it is and the ship holds over the place it set out from (its
// fuel spent). False: none under way. A guest's goes to the host
bool shipTravelAbort(Level& lv, Player* p);
void shipTravelAbortOrSend(Level& lv, Player& p);
// an old save's fault (sim/ship.cpp: "breaker", "coil", "leak"; "" none): read only, turned into a damaged part as the
// world opens (sim/ship_damage.h shipFaultMigrate). Nothing makes one any more
std::string shipFaultKind(Level& lv);
// the repairs in their order, for the ship's screens (ui/screen_apps.cpp): each one's name, done or not; the next one's
// still-wanted parts from that player's bags ("" when they have it all; p null: not looked at)
struct RepairLine { int n = 0; std::string key, name, fixed, needs; bool done = false, next = false, locked = false; };
std::vector<RepairLine> shipRepairs(Level& lv, Player* p);
bool shipRepairAt(Level& lv, Player* p, ivec3 at, RepairLine& out);   // the repair a burnt-out panel there (global y) stands for
int shipRepairsDone(Level& lv);
// where someone new to this world starts: in a world begun aboard the ship (the rule shipStart), aboard it by the pad
// (false: elsewhere). A guest's body is put there as they join, so their first word can't set them down on the home world
bool shipNewcomerSpot(Level& lv, int& realm, vec3& at);
bool shipPowered(Level& lv);
// the next repair, item by item (sim/first_hour.h reads it): its number and name, its lost part (and whether you carry it),
// that part's wreck (where it lies, and whether its crate has been reached), what it still needs from the bags
struct RepairNext {
  int n = 0; std::string key, name, part; bool partHeld = false, locked = false;
  int site = 0; bool siteKnown = false, siteFound = false; ivec3 siteAt{0};
  std::vector<std::pair<std::string, int>> missing;
};
bool shipNextRepair(Level& lv, Player* p, RepairNext& out);   // false: all eight done
// the debris sites' rings (the open-space reference's opening: the crash 150-600 blocks out, the shelter 500-1000): site n's
// spot round where you first came down (the world's seed, its spawn; dry land when the generator is given)
class DimGenerator;
bool shipSiteSpot(i32 seed, vec3 spawn, int n, const DimGenerator* g, int& x, int& z);
float shipSiteRingMax(int n);
void makeSites(Level& lv);   // (made once the world's start is known; an older world's unbuilt far sites come in once)
void shipStartFault(Level& lv, const std::string& kind);   // (the old names, for the debug: "breaker" the shields, "coil" the pulse drive, or a part's key)
void shipLampsRestore(Level& lv);                          // (the lamps up and the emergency lights off: an old breaker fault turned)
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
