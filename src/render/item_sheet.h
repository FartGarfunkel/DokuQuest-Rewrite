// render/item_sheet.h — a sheet of item models side by side, for looking at them (smoke scripts: {"do":"itemSheet", ...},
// client/test_script.cpp). Each cell is one model key built in a look (0 voxel, 1 low-poly; default the current one), seen
// from a turn about it, lit as the world lights things at noon, drawn the way the world draws items, into a PNG.
//   {"do":"itemSheet", "path":"sheet.png", "cell":[256,256],
//    "rows":[[{"key":"iron_pickaxe","look":1,"yaw":-30,"pitch":15}, {"key":"pt:pickaxe:diamond;gold;copper:stick:"}]]}
// yaw / pitch in degrees (0, 0: face on to its picture); glint: the enchantment's shimmer; zoom: closer (> 1);
// icon: lit as the icons are. Armour, shields and mount armour take their "lpa:" key in the low-poly look (or ask for one).
#pragma once
#include "common/fs.h"

namespace dq {
class GameSession;
bool renderItemSheet(GameSession& s, const json& spec, const std::string& path);
} // namespace dq
