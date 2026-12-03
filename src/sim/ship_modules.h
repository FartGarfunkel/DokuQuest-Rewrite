// sim/ship_modules.h — the ship modules (data/space/ship_modules.json, written by tools/port/ship_modules.py): the units a
// ship is assembled from, the corvette builder's way. A spine module (cockpit, hab, corridor, cargo hold, engine section)
// is a run of the ship's cells along z with the exterior parts that dress it; a mount (wing, thruster stack, legs, scanner,
// shield, turret) bolts onto a spine module's face. Each module says which kinds it takes on each face (its snaps), its
// exterior measures (params, read by its builder: assets/ship_parts/), its cuts (variants of the same module, by id: a
// part tree of one slot, "cut", common/part_tree.h; a bought part is the cut you bought, a part salvaged from a wreck the
// seed's pick), and what it adds to the ship (stats). Each design starts as an assembly; the scout is the
// owner's example ship. No GL: the outside is built from it in assets/ship_hull.cpp.
//
// Hull space: x from the middle line (port -x), y from the deck you stand on, z along (the bow -z). A module's own z runs
// from its fore cell (a mount's from its host's), so modules move along a spine without their measures changing.
#pragma once
#include "common/common.h"
#include "common/fs.h"
#include "common/part_tree.h"
#include <map>
#include <string>
#include <vector>

namespace dq {

// mount: the faces it may sit on; branch: a spine kind's faces a room of it may branch onto (beside a spine module or on
// its roof: the corvette builder's grid, rooms side by side and decks stacked)
struct ShipModuleKind { std::string key, name; bool spine = false; std::vector<std::string> mount, branch; };

struct ShipModuleDef {
  std::string key, kind, name, build;   // build: its exterior builder (assets/ship_parts/; default: the key)
  bool spine = false;
  bool branch = false;                                    // a room that may branch off a spine module (in the mounts, on a face)
  int length = 0, halfWidth = 4, roof = 3;                // a spine module: its cells along z, its half width, its roof over the deck
  std::map<std::string, std::vector<std::string>> snaps;  // face -> the kinds it takes there
  json params;                                            // its exterior measures
  json interior;                                          // its cells' template (gen/ship_shell.h; null: none)
  std::vector<json> variants;                             // overrides of params (the first: none)
  std::vector<std::string> cutIds;                        // each variant's id (its "id", else "v<i>"), in order
  PartTree cuts;                                          // the variants as a tree: one slot, "cut" (each variant's params)
  std::map<std::string, float> stats;                     // what it adds to the ship
};

struct PlacedModule {
  const ShipModuleDef* def = nullptr;
  int z = 0;                  // a spine module: its fore cell's z (hull space)
  int on = -1;                // a mount: the spine module it's on (its index in the spine)
  std::string face;           // ... and the face
  int variant = 0;            // the variant picked
  std::string cut;            // ... its id (what a ship record keeps)
  json params;                // the module's params with the variant's and the entry's own merged over
  json own;                   // the entry's own params (what a record keeps of them)
};

struct ShipAssembly { std::string design; std::vector<PlacedModule> spine, mounts; std::string paint; };   // paint: its scheme (sim/ship_paint.h; "": its plates' own)

const ShipModuleKind* shipModuleKind(const std::string& key);
const ShipModuleDef* shipModule(const std::string& key);
std::vector<std::string> shipModuleKeys();
std::vector<std::string> shipAssemblyKeys();
// a design's starting assembly, each module's cut picked by the world's seed (seed 0: the first cut of each; the same
// module takes the same cut wherever it's used, so a pair of wings match), or fixed: cuts {module key: cut id} (a ship
// record's, a bought part's). False: no such design.
bool shipAssembly(const std::string& design, i32 seed, ShipAssembly& out, const json& cuts = json());
// the cuts an assembly carries, {module key: cut id}: what a ship record keeps
json shipAssemblyCuts(const ShipAssembly& a);
// a module's cut in a world: fixed {"cut": id} (a bought part's: exactly that part), else the seed's pick (pickParts over its
// tree, seeded seeds::child(seeds::root(worldSeed), key, Purpose::ShipParts): a part from a wreck rolls one); seed 0: the
// first. Returns the cut's index.
int shipModuleCut(const ShipModuleDef& d, i32 worldSeed, const json& fixed = json());
// every world's own starting corvette (sim/corvette_gen.cpp): the starter's rooms with the parts bolted onto them rolled from
// the seed by the builder's rules (wings, side boosters, reactor, gun, sensor, rear engine, paint); seed 0: the data's own
bool corvetteAssembly(i32 seed, ShipAssembly& out, const json& cuts = json());
// a world's ship's cuts, {module key: cut id}, for its record: the seed's picks; legacy: the old pick's (a ship saved
// before cuts were part trees keeps what it had)
json shipCutsFor(const std::string& design, i32 seed, bool legacy = false);
int shipCutIndex(const ShipModuleDef& d, const std::string& id);   // -1: no such cut
// a branch room (a spine-kind module in the mounts, on its host's port, starboard or top face: the builder's grid): where it
// stands, its fore cell's z (centred along its host) and its offset across and up from the spine's frame (a side room a
// room's width out, a deck above a room's height up), and the passage between them: [z0, z1) the cells along it it spans
// (a side doorway two wide; on top a holo-tube's single column at z0). False: not a branch.
struct ShipBranch { int z = 0, dx = 0, dy = 0, pz0 = 0, pz1 = 0; int side = 0; };   // side: -1 port, +1 starboard, 2 top
bool shipBranchOf(const ShipAssembly& a, const PlacedModule& m, ShipBranch& out);
// the attach rules: "" when the assembly holds together, else what's wrong (spine modules abut, each face takes what's on
// it, a mount sits on a face its kind may use)
std::string shipAssemblyProblem(const ShipAssembly& a);
// what the assembly adds up to (the modules' stats summed)
std::map<std::string, float> shipAssemblyStats(const ShipAssembly& a);
// what the sums drive (sim/ship.cpp), each against the scout's own (it keeps its numbers): the tank's cells once it's
// mended ("fuel": the engines' tanks, SHIP_FUEL_MAX for the scout's, never under the reserve bay's), and the cruise's
// seconds scaled ("speed": the drives' and thrusters' push; the scout's 1, a faster ship's less, a slower one's more)
int shipTankCells(const ShipAssembly& a);
float shipCruiseScale(const ShipAssembly& a);
// and the rest, each against the scout's own (1: the scout's) or summed: the scanners' reach (scan), the shields' points
// (shield), how it turns (agility), the jump drive's reach (jump: the galaxy's jumps read it; 1 the scout's)
float shipScanScale(const ShipAssembly& a);
float shipShieldPoints(const ShipAssembly& a);
float shipAgilityScale(const ShipAssembly& a);
float shipJumpScale(const ShipAssembly& a);
// the pick before cuts were part trees: ships saved before keep the cuts it gave them (stored in their record once)
int shipModuleVariant(const ShipModuleDef& d, i32 seed);
// a module placed by hand (a test bench, an upgrade): its variant's params merged in; false: no such module
bool shipPlace(const std::string& key, int variant, PlacedModule& out, int z = 0, int on = -1, const std::string& face = "");

} // namespace dq
