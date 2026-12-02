// sim/first_hour.h — the first hours' guidance in a world begun aboard the ship (the first-hour pass): the objective the
// helmet's visor shows (the HUD's corner with no helmet on), read from where the ship's story stands (the breaker, the
// repair n of 8 with what it still needs and where, the first jump, the next fragment and the way back to its guide stars),
// and the scanner's ping toward what the next repair still wants (its wreck's lost part, the nearest seam of its metal).
#pragma once
#include "sim/level.h"
#include <string>
#include <utility>
#include <vector>

namespace dq {
class Player;

struct Objective {
  bool on = false;
  std::string head;   // "MEND THE SHIP 5/8: DRIVE COILS"
  std::string line;   // "6 Moonsilver Ingot, 2 Coolant Cell: the Moon"
};
Objective shipObjective(Level& lv, Player& p);

// the blocks whose breaking gives `item`, or what smelts, refines or is made into it (a few steps back), rarest first
const std::vector<std::string>& sourceBlocksOf(const std::string& item);

// the scanner's pulse in a ship world: a line (and motes along the way) for the next repair's lost part's wreck, then for
// the nearest block within `range` that gives what it still needs; how many lines were told
int shipRepairPing(Level& lv, Player& p, int range);

} // namespace dq
