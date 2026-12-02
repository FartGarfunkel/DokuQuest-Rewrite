// gen/derelict_realm.h — a derelict freighter's insides (stream 10; world type "derelict"; data/space/space_places.json
// "derelict", tools/port/space_places_kit.py). Laid out the open-space reference's way (its freighter-dungeon table): a grid
// of cells 8 x 8 blocks (its corridor and room pieces' own size), 13 x 13 of them; the hangar first at the way in, then
// along the main way, a corridor of a cell or two (straight on a little likelier than a turn) and a room, seven rooms in
// all with the captain's room last; rooms branching off the main way by each kind's odds; the kinds each layout needs
// (barracks, a small one, the medical bays or the cargo holds). Its walls the ships' low-poly skin (sk_frame), dressed with
// the space kit's low-poly props: bunks and lockers, cryo pods, cargo racks and crates, the captain's seat; mostly dark,
// red emergency beacons burning here and there; no air, a killing cold (sim/derelict.h). Its stores are the hands-on
// crates, cases and lockers, each holding its table's roll (sim/derelict.h fills them as you come near). What went wrong
// aboard (its layout's hazard) is in the plan too: where the bugs lurk, the floaters drift, the turrets hang, the slime lies.
//
// Realms: the home system's derelict REALM_DERELICT_HOME; a near star's the last of its eight (REALM_FAR0 + index * 8 + 7);
// an open star's the fifteenth of its sixteen (only while it has room for it: its worlds and moons fewer than fifteen).
#pragma once
#include "common/common.h"
#include "common/fs.h"
#include <string>
#include <vector>

namespace dq {

constexpr int DERELICT_DECK_Y = 128;         // band-local y you stand at on its decks (their blocks at y - 1)
constexpr int DERELICT_CELL = 8;             // a grid cell, blocks
constexpr int DERELICT_GRID = 13;            // cells across and along
constexpr int DERELICT_X0 = -52;             // cell 0's low x (cell 6 is round x 0)
constexpr int DERELICT_Z0 = 0;               // cell 0's low z (the way in faces -z)
constexpr int REALM_DERELICT_HOME = 10;

int derelictRealmOf(const std::string& systemKey);   // -1: none (an open star not reached, or one with no room for it)
std::string derelictSystemOfRealm(int realm);        // "" for a realm that's no derelict's
inline bool isDerelictRealm(int realm) { return !derelictSystemOfRealm(realm).empty(); }

struct DerelictRoom {
  std::string kind;      // hangar, barracks, barracks_s, medical, medical_s, cargo, cargo_s, supply, end
  int index = 0;         // its place along the main way (0 the hangar), or the room it branches off (branch)
  bool branch = false;
  ivec3 lo{0}, hi{0};    // its air (band-local, inclusive)
  ivec2 cell{0}, cells{1};   // its cells on the grid
};
struct DerelictStore { ivec3 at{0}; std::string block, table; u64 seed = 0; int room = 0; };
struct DerelictHazard { std::string kind; vec3 at{0}; int room = 0; u32 id = 0; };
struct DerelictPlan {
  std::string layout, hazard;
  std::vector<DerelictRoom> rooms;           // the main way in order, then the branches
  std::vector<DerelictStore> stores;
  std::vector<DerelictHazard> hazards;
  std::vector<std::pair<ivec2, ivec2>> links;   // cells joined (a doorway or the corridor on)
  vec3 arrival{0};                           // where you beam in (band-local feet), the beam pad beside it
  ivec3 pad{0};
  ivec3 lo{0}, hi{0};                        // its blocks' box (band-local)
  int mainRooms() const { int n = 0; for (const DerelictRoom& r : rooms) n += !r.branch; return n; }
};
// a derelict's plan by its seed and layout (made once, kept); the same seed, the same freighter
const DerelictPlan& derelictPlan(u64 seed, const std::string& layout);
// the block the plan has in a cell (band-local; 0 air) and its meta, and the stores' and pad's block entities
u16 derelictPlanBlock(u64 seed, const std::string& layout, int x, int y, int z, u8* meta = nullptr);
void registerDerelictWorldGen();   // gen/register.cpp: world type "derelict" (its options' extra: {"seed", "layout"})

} // namespace dq
