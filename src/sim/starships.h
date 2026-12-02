// sim/starships.h — the starship families as part trees (data/parts/starship.json, tools/port/starships.py): fighter,
// hauler, explorer, shuttle, solar, exotic, living, interceptor, each the open-space reference's procedural family's slots
// filled with our ship parts. One seeded pick of a family's tree puts a ship together from the same modules the builder fits:
// its cockpit, its body's rooms, the engine room aft of them, and its outside parts on their faces (a part a face won't take
// is left off, never forced). The AI ships going about a system draw on them (sim/space_traffic.h), and later the found and
// starter ships; the same family and seed always give the same ship.
#pragma once
#include "common/common.h"
#include "sim/ship_modules.h"
#include <string>
#include <vector>

namespace dq {

std::vector<std::string> starshipFamilies();   // the families with a tree ("fighter", "hauler", ...)
// a family's ship from a seed: its assembly (design "starship_<family>"), nose to tail centred on z 0; false: no such family
bool starshipAssembly(const std::string& family, u64 seed, ShipAssembly& out);
// what was picked, slot by slot (a save keeps it, the picker's ids by path): the same pick rebuilds the same ship
json starshipPick(const std::string& family, u64 seed);

} // namespace dq
