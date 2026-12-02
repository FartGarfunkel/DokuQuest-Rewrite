// sim/space_basics.h — the four basics on every world off home: plants give biomass, rock iron dust, sand salt, now and
// then (data/space/basics.json; their deposits: gen/planet_gen.cpp "basics"). See space_basics.cpp.
#pragma once
#include "common/common.h"
#include "core/itemstack.h"
#include "core/registry.h"
#include <string>
#include <vector>

namespace dq {

std::string basicKindOf(BlockId id);   // "plant", "leaves", "rock", "sand" or "" (none: an ore, a deposit, a made block)
// what breaking block `id` on `realm` adds of the basics (r0, r1: two random numbers 0..1); nothing at home
void basicsDrops(int realm, BlockId id, std::vector<ItemStack>& out, float r0, float r1);
void registerSpaceBasics();            // the drops hook (core/init.cpp)
} // namespace dq
