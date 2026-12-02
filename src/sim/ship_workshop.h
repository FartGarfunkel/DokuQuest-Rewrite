// sim/ship_workshop.h — building and upgrading your ship at a station: the station side of it. Your ship sits on the
// hangar's build pad while it's docked (gen/station_realm.h STATION_BUILD_PAD); the ship workshop's terminal on the floor
// behind the pad opens the builder for it; the blueprint vendor's stall on the left deck sells ship-part blueprints from
// the modules registry (sim/ship_modules.h) for your bank account (sim/wallet.h). The builder itself (its screen, the
// placement rules, the part making) is the ship parts' (it registers itself with setShipBuilderOpen); until it does, the
// terminal says what it will do.
//
// Blueprints known are kept on your character (Player::data "blueprints": module keys); the modules of the ship you
// started with count as known.
#pragma once
#include "common/common.h"
#include <functional>
#include <string>
#include <vector>

namespace dq {

class Level;
class Player;

// where a station's build pad is: its realm, the pad's centre on the hangar floor (band-local: x, the floor's top y, z), its
// size (x across, z along), and where a docked ship's deck stands over it (its design's origin, band-local) facing yaw
// (radians about y: 0 its bow toward -z, the mouth; pi toward the concourse)
struct ShipBuildSite { std::string station; int realm = -1; ivec3 padCentre{0}; ivec2 padSize{22, 30}; vec3 shipOrigin{0}; float yaw = 0; };
bool stationBuildSite(const std::string& stationKey, ShipBuildSite& out);
// the ship docked at a station (its orbit there, not under way): that station's key; "" if not
std::string shipDockedStation(Level& lv);

// the builder's hook: called when someone uses the workshop terminal at the station the ship is docked at, with its build
// site; true when it opened. The ship parts' builder sets it (sim/ship_modules.h's side)
using ShipBuilderOpen = std::function<bool(Level&, Player&, const ShipBuildSite&)>;
void setShipBuilderOpen(ShipBuilderOpen f);
// the workshop terminal's use (sim/station.cpp): the builder for the docked ship, or why not (the ship isn't docked here; the
// builder isn't there yet). True when the builder opened
bool stationOpenShipBuilder(Level& lv, Player& p);

// blueprints
int blueprintPrice(const std::string& module);         // what the vendor asks for it (0: no such module)
bool blueprintKnown(const Player& p, const std::string& module);
std::vector<std::string> blueprintsKnown(const Player& p);
std::vector<std::string> blueprintStock();             // every module the vendor has, in the registry's order
bool buyBlueprint(Level& lv, Player& p, const std::string& module);   // from the account; false (and why, said) if not
void buyBlueprintOrSend(Level& lv, Player& p, const std::string& module);   // a guest's goes to the host (sim/content.cpp)

} // namespace dq
