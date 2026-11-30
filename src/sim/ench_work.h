// sim/ench_work.h — the enchanting table worked in the world (the enchanting scene, ui/cinematic_table.cpp; after
// the enchant scene's): the item hovers over the table and the lapis lies on it (block entity
// {type:"enchwork", items:[item, lapis]}, synced, spilt when it breaks); the offers and the enchanting are the enchanting
// screen's own (sim/enchanting.h enchOffers / enchApplyOffer: the shelves round it, your levels, the lapis).
#pragma once
#include "sim/level.h"
#include "core/itemstack.h"
#include "sim/enchanting.h"
#include <array>

namespace dq {
class Player;

std::vector<ItemStack> enchWorkItems(World& w, ivec3 at);                                  // [item, lapis]
bool enchWorkPut(Level& lv, Player& p, World& w, ivec3 at, ItemStack& held);               // lapis goes by the table, anything else over it
bool enchWorkTake(Level& lv, Player& p, World& w, ivec3 at, int slot);                     // 0 the item, 1 the lapis
bool enchWorkOffers(World& w, ivec3 at, Player& p, std::array<EnchOffer, 3>& out);         // false: nothing to offer
std::string enchWorkApply(Level& lv, Player& p, World& w, ivec3 at, int offer);            // "" = enchanted, else why not

// the hands-on table's three offers, floating over it in the world while something lies on it (no screen): each a card
// ENCH_CARD_W x ENCH_CARD_H facing whoever looks, the middle one highest and set back, the others to either side
// (render/station_cards.cpp draws them, a little bobbing); an empty hand aimed at one and used enchants with it
constexpr float ENCH_CARD_W = 0.4f, ENCH_CARD_H = 0.32f;
vec3 enchCardPos(ivec3 at, vec3 eye, int k);                                               // its middle, world
int enchCardHit(ivec3 at, vec3 eye, vec3 dir, float* t = nullptr);                          // the card the look meets (-1 none)
// along a look from eye: the nearest card of a table with something on it, within maxT
bool enchCardAlong(World& w, vec3 eye, vec3 dir, float maxT, ivec3& table, int& card);

} // namespace dq
