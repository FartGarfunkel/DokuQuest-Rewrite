// sim/ship_salvage.h — wreck salvage by the open-space reference's own tables (data/space/salvage.json, written by
// tools/port/ship_salvage.py): a table is either one pick weighted by its lines' chances ("one") or every line rolled on
// its own ("all"), and may name a second table rolled "also" beside it (our own finds, kept out of the reference's pick so
// its odds stay its own); a line gives our things (an item, a made trade good of a kind, ship parts by module kind, storage slot
// tokens for the ship's hold). The wrecks on the other worlds name their kind (a block's "salvage"): a lander's or a
// probe's wreckage is a little wreck, a crashed hull a ship's wreck (the corvette wreck's table, no cockpits on the
// ground) whose class is rolled by its system's wealth and adds its class's table. Everything a wreck gives is its own
// (seeded by the world and where it lies), so the same wreck always gives the same.
#pragma once
#include "common/common.h"
#include "core/itemstack.h"
#include <string>
#include <vector>

namespace dq {

struct SalvageLoot { std::vector<ItemStack> items; int holdSlots = 0; char cls = 0; std::vector<std::string> lines; };   // lines: "table#i" given (tests)

u64 wreckSeed(i32 worldSeed, int realm, ivec3 at);                     // a wreck's own seed: the world's, the realm, the place
SalvageLoot salvageRoll(const std::string& table, u64 seed, bool cockpits = true);   // one roll of a table
char salvageClass(u64 seed, const std::string& wealth);                 // 'C' 'B' 'A' 'S' by the wealth's odds
std::string salvageWealth(int realm);                                   // poor (home), average (near ring), wealthy (beyond)
SalvageLoot wreckLoot(i32 worldSeed, int realm, ivec3 at, const std::string& kind);   // what that wreck gives up
std::vector<std::string> salvageTables();                               // (tests: every table's name)
std::vector<std::string> salvageModulesOfKind(const std::string& kind, bool cockpits);
std::string salvageGoodOf(const std::string& cat, u64 seed);            // a made trade good of the market's of a kind ("" none)
void registerShipSalvage();                                             // the drops hook (core/init.cpp)

} // namespace dq
