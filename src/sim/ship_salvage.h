// sim/ship_salvage.h — wreckage on the other worlds salvaged for ship parts (sim/ship_salvage.cpp): a wreck block's
// "salvage" chance, the wreck's own seed picking whether it holds a part, which module, and its cut.
#pragma once
#include "common/common.h"
#include "core/itemstack.h"
#include <string>
#include <vector>

namespace dq {

u64 wreckSeed(i32 worldSeed, int realm, ivec3 at);              // a wreck's own seed: the world's, the realm, where it lies
std::vector<std::string> salvageModules();                       // the modules a wreck can hold (any but a cockpit)
ItemStack wreckSalvage(i32 worldSeed, int realm, ivec3 at, float chance);   // the part it gives up (empty: none)
void registerShipSalvage();                                      // the drops hook (core/init.cpp)

} // namespace dq
