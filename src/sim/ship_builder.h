// sim/ship_builder.h — building and refitting your ship a module at a time, the way the corvette builder does it (the
// station workshop opens it: sim/ship_workshop.h). The ship is its assembly (sim/ship_modules.h), kept in its record once
// it's been changed (until then its design's starting one with the record's cuts). A part is an item ("ship_part", its
// tag the module and its cut): made from a blueprint at the workshop, exactly the blueprint's cut, from materials in the
// bags; salvaged from a wreck, its cut rolled. Fitting one takes it from the bags and lays its cells in the ship (a spine
// module goes in at a seam, the modules aft of it moving aft by its length, rooms and fittings with them; a mount on a
// free face of a spine module); taking one off gives it back. The limits are the reference builder's own: parts in all,
// the build pad's room, the attach rules.
#pragma once
#include "common/common.h"
#include "common/fs.h"
#include "core/itemstack.h"
#include "sim/ship_modules.h"
#include <string>
#include <vector>

namespace dq {

class Level;
class Player;

// the ship's assembly now: its record's ("assembly"), else the rule shipAssembly's (a showcase) or shipStarship's (a starship
// family's ship, "family:seed": sim/starships.h), else its design's starting one with the record's cuts
bool shipAssemblyOf(Level& lv, ShipAssembly& out);
struct LevelInfo;
bool shipAssemblyOfInfo(LevelInfo& info, const fs::path& folder, ShipAssembly& out);   // (the same from a save, no world open)
json shipAssemblyToJson(const ShipAssembly& a);
bool shipAssemblyFromJson(const json& j, ShipAssembly& out);

// a place a part can go: a seam in the spine (it goes in at spineAt: the modules from there on move aft by its length) or
// a mount's face (face on spine module `on`)
struct ShipSnap { std::string module; int spineAt = -1, on = -1; std::string face, label; };
std::vector<ShipSnap> shipSnaps(const ShipAssembly& a, const std::string& module);
// the assembly with a part fitted at a snap, or taken off (a spine module: spine, else a mount), checked against the attach
// rules and the limits; false and why
bool shipFitted(const ShipAssembly& a, const ShipSnap& s, const std::string& cut, ShipAssembly& out, std::string* why = nullptr);
bool shipRemoved(const ShipAssembly& a, bool spine, int index, ShipAssembly& out, std::string* why = nullptr);
// the reference builder's limits: parts in all (its complexity warning), the ship's length and half width (the pad), and by
// kind: landing gear, turrets, ways in, wing pairs, engines
struct ShipLimits {   // (the reference: 100 parts before its complexity warning, a 40 m build radius; the hangar beyond the pad)
  int parts = 100, length = 44, halfWidth = 16;
  int gear = 4, guns = 10, access = 4, wingPairs = 4, engines = 10;   // (its limits by kind)
};
std::string shipLimitsProblem(const ShipAssembly& a, const ShipLimits& L = {});

// ship parts as items
ItemStack shipPartItem(const std::string& module, const std::string& cut);
bool shipPartOf(const ItemStack& s, std::string& module, std::string& cut);
std::vector<std::pair<std::string, int>> shipPartMaterials(const std::string& module);   // what making one takes
// made from a blueprint known (sim/ship_workshop.h) with the materials from the bags: exactly the module's first cut (the
// blueprint's), into the bags; false and why
bool shipPartMake(Level& lv, Player& p, const std::string& module, std::string* why = nullptr);
// salvaged from a wreck: the module's cut rolled by the wreck's seed (a part tree pick)
ItemStack shipPartSalvaged(const std::string& module, u64 wreckSeed);

// the change made on the ship (the host's): the part in that bag slot fitted at the snap / a module taken off into the bags;
// the cells laid in the ship's realm, the record kept; false and why
bool shipBuilderFit(Level& lv, Player& p, const ShipSnap& s, int invSlot, std::string* why = nullptr);
bool shipBuilderRemove(Level& lv, Player& p, bool spine, int index, std::string* why = nullptr);
// a guest's builder (ui/ship_builder_screen.cpp): what they pressed, sent to the host (sim/content.cpp "shipBuild") and done
// there once checked (aboard the station the ship is docked at): {op: "fit", module, snap (its index in shipSnaps), slot},
// {op: "remove", spine, index}, {op: "make", module}. The ship's record (its assembly) reaches everyone with the world's
// state (net/server_sync.cpp "st"), the guest's bags with theirs
bool shipBuilderAct(Level& lv, Player& p, const json& a, std::string* why = nullptr);
// the screen's three: done here (the host, one player), or sent to the host (a guest); false only when it failed here
bool shipBuilderFitOrSend(Level& lv, Player& p, const std::string& module, int snap, int invSlot, std::string* why = nullptr);
bool shipBuilderRemoveOrSend(Level& lv, Player& p, bool spine, int index, std::string* why = nullptr);
bool shipPartMakeOrSend(Level& lv, Player& p, const std::string& module, std::string* why = nullptr);
// the cells laid when the ship changes from one assembly to another (the ship's realm): what the shells differ in, the
// rows aft of an inserted (or removed) spine module moved aft (or fore) first
void shipApplyAssembly(Level& lv, const ShipAssembly& from, const ShipAssembly& to);

// the ship's layout (gen/ship_realm.h) where it is now: its design's, its places moved with the rows the builder moved
const struct ShipLayout& shipLayoutOf(Level& lv);

void registerShipBuilder();   // (the workshop's hook: sim/ship_workshop.h setShipBuilderOpen)

} // namespace dq
