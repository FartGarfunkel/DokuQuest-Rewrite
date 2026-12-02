// sim/ship_paint.h — the ships' paint (data/space/ship_paint.json, tools/port/ship_paint.py): a scheme's colours for a hull's
// main plates (its rooms'), the parts bolted on, the trim (rims and frames), a stripe (along the flanks, across the wing tips)
// and the trim lights. A ship's assembly carries its scheme (ShipAssembly::paint: "" or "bare" its plates' own gunmetal) and
// a part may carry its own colour ("paint" in its params: a dye's, laid on by hand at the build pad). The starship families
// pick theirs by seed (sim/starships.h); the player's ship is repainted at the workshop's paint rack, a part at a time with a
// dye in hand (sim/ship_build_hands.h). Drawn over the plates' own pictures (assets/ship_hull.cpp, the hull shaders).
#pragma once
#include "common/common.h"
#include "common/fs.h"
#include <string>
#include <vector>

namespace dq {

class Level; class Player;
struct ShipAssembly;

struct ShipPaint { std::string id, name; bool bare = false; u32 primary = 0, secondary = 0, trim = 0, stripe = 0, light = 0; };   // (0xRRGGBB)
const ShipPaint* shipPaint(const std::string& id);              // null: no such scheme ("" too)
std::vector<std::string> shipPaintsOf(const std::string& family); // a family's schemes ("pirate", "player": the paint rack's)
std::string shipPaintPick(const std::string& family, u64 seed);   // "" when the family has none
u32 shipDyeColour(const std::string& item);                       // a dye's paint (0: not a dye)

// the paint rack by the build pad: the ship's next scheme (the host's; a guest's sent to it); true when it changed
bool shipPaintNextOrSend(Level& lv, Player& p, std::string* said = nullptr);
// a dye on one part (spine or a mount, its index): painted that colour (the same dye again: back to the scheme's)
bool shipPaintPartOrSend(Level& lv, Player& p, bool spine, int index, const std::string& dye, std::string* said = nullptr);
// the host's side of both (a guest's content action "shipBuild" op "paint" lands here)
bool shipPaintAct(Level& lv, Player& p, const json& a, std::string* said = nullptr);

} // namespace dq
