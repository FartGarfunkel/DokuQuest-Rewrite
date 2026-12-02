// sim/ship_modules.h — the ship modules (data/space/ship_modules.json, written by tools/port/ship_modules.py): the units a
// ship is assembled from, the corvette builder's way. A spine module (cockpit, hab, corridor, cargo hold, engine section)
// is a run of the ship's cells along z with the exterior parts that dress it; a mount (wing, thruster stack, legs, scanner,
// shield, turret) bolts onto a spine module's face. Each module says which kinds it takes on each face (its snaps), its
// exterior measures (params, read by its builder: assets/ship_parts/), its variants (other cuts of the same module, one
// picked per world by its seed), and what it adds to the ship (stats). Each design starts as an assembly; the scout is the
// owner's example ship. No GL: the outside is built from it in assets/ship_hull.cpp.
//
// Hull space: x from the middle line (port -x), y from the deck you stand on, z along (the bow -z). A module's own z runs
// from its fore cell (a mount's from its host's), so modules move along a spine without their measures changing.
#pragma once
#include "common/common.h"
#include "common/fs.h"
#include <map>
#include <string>
#include <vector>

namespace dq {

struct ShipModuleKind { std::string key, name; bool spine = false; std::vector<std::string> mount; };   // mount: the faces it may sit on

struct ShipModuleDef {
  std::string key, kind, name, build;   // build: its exterior builder (assets/ship_parts/; default: the key)
  bool spine = false;
  int length = 0, halfWidth = 4, roof = 3;                // a spine module: its cells along z, its half width, its roof over the deck
  std::map<std::string, std::vector<std::string>> snaps;  // face -> the kinds it takes there
  json params;                                            // its exterior measures
  json interior;                                          // its cells' template (gen/ship_shell.h; null: none)
  std::vector<json> variants;                             // overrides of params (the first: none)
  std::map<std::string, float> stats;                     // what it adds to the ship
};

struct PlacedModule {
  const ShipModuleDef* def = nullptr;
  int z = 0;                  // a spine module: its fore cell's z (hull space)
  int on = -1;                // a mount: the spine module it's on (its index in the spine)
  std::string face;           // ... and the face
  int variant = 0;            // the variant picked
  json params;                // the module's params with the variant's and the entry's own merged over
};

struct ShipAssembly { std::string design; std::vector<PlacedModule> spine, mounts; };

const ShipModuleKind* shipModuleKind(const std::string& key);
const ShipModuleDef* shipModule(const std::string& key);
std::vector<std::string> shipModuleKeys();
std::vector<std::string> shipAssemblyKeys();
// a design's starting assembly, each module's variant picked by the world's seed (seed 0: the first variant of each; the
// same module takes the same variant wherever it's used, so a pair of wings match). False: no such design.
bool shipAssembly(const std::string& design, i32 seed, ShipAssembly& out);
// the attach rules: "" when the assembly holds together, else what's wrong (spine modules abut, each face takes what's on
// it, a mount sits on a face its kind may use)
std::string shipAssemblyProblem(const ShipAssembly& a);
// what the assembly adds up to (the modules' stats summed)
std::map<std::string, float> shipAssemblyStats(const ShipAssembly& a);
// a variant's pick, the same for a module wherever it's used in one world
int shipModuleVariant(const ShipModuleDef& d, i32 seed);
// a module placed by hand (a test bench, an upgrade): its variant's params merged in; false: no such module
bool shipPlace(const std::string& key, int variant, PlacedModule& out, int z = 0, int on = -1, const std::string& face = "");

} // namespace dq
