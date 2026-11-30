// render/item_sheet.h — a sheet of item models side by side, for looking at them (smoke scripts: {"do":"itemSheet", ...},
// client/test_script.cpp). Each cell is one model key built on the spot (assets/item_models.h buildItemModel: "lpa:..."
// keys are the low-poly look's, assets/item_lowpoly_armour.h), turned as an icon is (or yaw / pitch in degrees), lit as
// the world lights things at noon ("icon": true lit as the icons are), fitted to the cell, into a PNG.
//   {"do":"itemSheet", "path":"sheet.png", "cell":[256,256], "rows":[[{"key":"lpa:iron_helmet"}, {"key":"shield","yaw":150}]]}
#pragma once
#include "common/fs.h"

namespace dq {
class GameSession;
bool renderItemSheet(GameSession& s, const json& spec, const std::string& path);
} // namespace dq
