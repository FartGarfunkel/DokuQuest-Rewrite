// sim/deeds.h — the deeds a character is remembered by: each chapter of the story finished (the side branches too), each
// kind of boss beaten for the first time (each player their own, everyone close by when it falls), the harder
// achievements. A toast says what, and a chapter leaves a keepsake of it in the bag. Kept in the player's data "deeds"
// {got: {"ch:village": 1, "boss:wither": 1, "ach:diamond": 1}}: granted by the world's own game (the host), saved with the
// player. They count toward how far you have come (sim/balance.h progressTier: what the world gives and asks); they buy
// nothing (progression is by gear: sim/gear_stats.h).
#pragma once
#include "sim/level.h"
#include "sim/player.h"
#include "core/itemstack.h"

namespace dq {

bool deedDone(const Player& p, const std::string& key);
// once per key: the record, the keepsake (if any) into the bag, a toast "<why>". false: had it already
bool deedGrant(Level& lv, Player& p, const std::string& key, const std::string& why, const ItemStack& keepsake = {});
void deedsCheckStory(Level& lv, Player& p);                               // each chapter done and not yet marked
void deedsOnAchievement(Level& lv, Player& p, const std::string& id);     // (sim/achievements.cpp grant)
bool deedHardAchievement(const std::string& id);                          // one that counts as a deed
ItemStack deedKeepsake(const std::string& chapter, const std::string& title);
void registerDeeds();                                                      // the checker: the story, bosses

} // namespace dq
