// sim/ship_hold.h — the ship's hold: one store for the whole ship, kept in the ship's record (its "hold": the slots, its
// "holdSlots": storage slot tokens salvaged). Its size comes from the ship's modules, the open-space reference's way
// (data/space/salvage.json "hold", tools/port/ship_salvage.py): 40 slots on the scout, one more for each cargo point the
// modules add above the scout's, one more for each storage slot token, up to the class's cap (C: 60); 16 more for each
// cargo rack fitted (up to 10: 160); and only 6 in the broken scout's locker till the cargo repair is done.
//
// Opened by hand where it stands: aboard the ship each kit locker holds a page of 27 of the hold on its shelves (the crates'
// hands-on scene, sim/chest_work.h: its doors swung open, a thing put on a shelf by hand, struck to take it); sneak + use
// (or Hands-on Stations off) opens the whole hold as its page. A guest's changes go to the host slot by slot (sim/content.cpp "shipHold": each slot's before and
// after, taken only if the host's slot still holds what the guest saw), the hold back to everyone with the ship's record.
// Old saves: a kit locker aboard that held things of its own empties them into its page the first time it's opened.
#pragma once
#include "common/common.h"
#include "core/itemstack.h"
#include <string>
#include <vector>

namespace dq {

class Level;
class World;
class Player;
struct BlockDef;
struct ShipAssembly;

struct ShipHoldSizes { int base = 40, least = 20, cap = 60, perRack = 16, racksMost = 10, broken = 6; std::string rackModule = "cargo_rack"; };
const ShipHoldSizes& shipHoldSizes();
// the slots an assembly gives (the cargo repair done; tokens: storage slot tokens salvaged)
int shipHoldSlotsOf(const ShipAssembly& a, int tokens);
// the world's ship's hold now (the broken scout's locker before the cargo repair)
int shipHoldSlots(Level& lv);
// the hold's slots in the ship's record, at least shipHoldSlots long (never cut short of a thing still in it)
json& shipHoldItems(Level& lv);
// storage slot tokens: the hold gains n slots (up to the class's cap); the tokens taken
int shipHoldAddSlots(Level& lv, int n);
// using that block there opens the hold (a kit locker aboard the world's ship)
bool shipHoldAt(Level& lv, const BlockDef& b, int realm);
// a change made to the hold (the screen's): a guest's goes to the host slot by slot (before -> after)
void shipHoldChanged(Level& lv, Player& p, const json& before, const json& after);
// the host takes a guest's: each slot whose before still stands; the slots taken
int shipHoldApply(Level& lv, Player& p, const json& changes);
// the lockers aboard: each holds a page of 27 of the hold on its shelves, its page kept in its record ("holdPage", given
// when it's first opened: the lowest page no other locker aboard has; the ship's record keeps which locker has which)
int shipHoldPageOf(World& w, ivec3 locker);
void shipHoldOpened(Level& lv, Player& p, ivec3 locker);   // opened (by hand or its page): its page given, an old save's things moved in
ItemStack shipHoldItem(Level& lv, int idx);                // one slot (empty past the end)
void shipHoldSetSlot(Level& lv, Player& p, int idx, const ItemStack& s);   // one slot set; a guest's goes to the host
// put a stack in the first slots that take it (tests, the salvage); what's left over
ItemStack shipHoldPut(Level& lv, ItemStack s);
int shipHoldCount(Level& lv, const std::string& item);

} // namespace dq
