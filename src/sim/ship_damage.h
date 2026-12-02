// sim/ship_damage.h — the ship's shields, hull and parts, the open-space reference's way (data/space/ship_damage.json,
// written by tools/port/ship_damage.py from its own damage table, globals and technology table):
//   - a hit takes the shields first, then the hull. The shields come back by themselves a minute after the last hit, six a
//     second; the hull is mended docked at a station, or patched by hand at the drive core with ship's scrap
//   - each source of damage may break ONLY the parts its row lists: a pirate's or the police's fire the cannon, the pulse
//     drive, the jump coil or the shields; a bump (a rock, a ship, a hull) only the launch thrusters. The chance, a hit:
//     its row's chance x the difficulty's (0.33) x the shields' factor (0.01 at full to 0.75 empty, never over 0.5 while
//     they hold). An upgrade module fitted for that part is picked over the core part nine times in ten
//   - a broken part stops only itself: the pulse drive no pulse and no charted hop (but the crawl home on the generator);
//     the jump coil no jump; the shields none; the launch thrusters no take-off; the cannon no fire. Nothing stalls a trip
//     under way, ever. It's repaired anywhere (the ship's status screen, the drive's panel, /ship fix) for half its build
//     bill (the reference's), taken from the bag
//   - a bump is never an attack: the reference's collision response (pushed out, thrown back, its way damped: rocks 0.6,
//     ships 0.9), the damage its row gives (a rock's by its size), once a collision (the deflect time)
// The old whole-ship faults (the breaker, the drive coil, the fuel leak) are gone: a save that has one opens with it turned
// into the part it was (breaker: the shields; coil: the pulse drive; leak: none).
// Kept in the ship's record ("shield", "hull", "shieldHit": the stations' clock at the last hit; "damaged": the broken parts
// and upgrade modules), sent to guests with it.
#pragma once
#include "common/common.h"
#include <map>
#include <string>
#include <vector>

namespace dq {
class Level;
class Player;
struct ShipPose;

struct ShipHealth { float shield = 0, shieldMax = 0, hull = 0, hullMax = 0; };
ShipHealth shipHealth(Level& lv);

// the parts: launcher, pulse, hyperdrive, shield, weapons
const std::vector<std::string>& shipTechKeys();
std::string shipTechName(const std::string& key);           // "Pulse Drive"
bool shipTechFitted(Level& lv, const std::string& key);
bool shipTechDamaged(Level& lv, const std::string& key);     // a part, or an upgrade module's id
std::vector<std::string> shipDamagedTech(Level& lv);         // the broken parts (core keys first, then modules' ids)
void shipTechBreak(Level& lv, const std::string& key);       // broken now (a hit's; the debug's)
std::map<std::string, int> shipTechRepairBill(const std::string& key);   // half its build bill, ours
std::string shipTechBillText(const std::string& key);        // "5 iron ingots, 1 bonding gel"
// repaired from the bag (creative: free): false and why when it can't be (not broken, short of something)
bool shipTechRepair(Level& lv, Player& p, const std::string& key, std::string* why = nullptr);
void shipTechRepairOrSend(Level& lv, Player& p, const std::string& key);   // a guest's goes to the host (content "techFix")

// a hit on the ship from a source (data: "bump", "rockSmall", "pirateGun" ...; damage < 0: the source's own): shields,
// then hull, and maybe a part of the source's broken. roll: the hit's own seed. Returns the part broken ("" none)
struct ShipHit { float toShield = 0, toHull = 0; std::string broke; };
ShipHit shipDamage(Level& lv, const std::string& source, float damage, u64 roll);
float shipSourceDamage(const std::string& source);
float shipGunDamage();   // the reference's base ship cannon, a shot (what a raider's hull and shields are measured in)

struct BumpResult { bool hit = false; std::string what, source; float damage = 0; std::string broke; };
// the ship flying free in space (the pose's body land frame) against what's round it: its fields' rocks, the ships going
// about, a station's hull, a derelict's. Pushed out and thrown back, the bump's damage; host only
BumpResult shipBumpSpace(Level& lv, ShipPose& pose, double dt);
float shipBumpDamageMax();

// an old save's whole-ship fault turned into the part it was (true: there was one)
bool shipFaultMigrate(Level& lv);

void registerShipDamage();   // the shields coming back, the hull mended while docked (core/init.cpp through registerSpacePlaces)

} // namespace dq
