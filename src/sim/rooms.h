// sim/rooms.h — is the air shut in here? (space, stage 3: sealed rooms; docs/research/SUIT_AIR_PACK_NOTES.md 2.2). One rule
// everywhere, the ship included: a flood fill from a cell through every cell air passes, stopped by what seals; a room
// is sealed when the fill closes within its bounds (at most ROOM_MAX_CELLS cells, ROOM_MAX_SPAN blocks from where it began
// on any axis). Running into open space, past those bounds or into a chunk that isn't loaded is a leak.
//
// What seals: whole solid blocks (glass too, and its panes in their frames), land, a closed door or trapdoor. What
// doesn't: air, liquids, an open door, and what doesn't fill its cell (a torch, a sign, a plant, leaves, fences, bars, a chain).
#pragma once
#include "common/common.h"

namespace dq {

class World;

constexpr int ROOM_MAX_CELLS = 4096, ROOM_MAX_SPAN = 64;   // (64 across: the waystation is 52 end to end; the cells still bound the work)
// a station's halls (its hangar and tube are one room: gen/station_realm.h): in a station's realm the fill may go this far
constexpr int ROOM_HALL_CELLS = 400000, ROOM_HALL_SPAN = 192;
int roomMaxCells(const World& w); int roomMaxSpan(const World& w);

struct RoomCheck { bool sealed = false; int cells = 0; ivec3 leak{0}; };
bool sealsAir(const World& w, int x, int y, int z);
bool blockSealsAir(u16 b, u8 meta, u8 lowerMeta);   // the same for a block (a BlockId) away from any world (a door: its lower half's meta)
RoomCheck roomAround(const World& w, ivec3 from);
// the same, kept until the world changes (World::editSerial): asked every tick for every player who needs air
bool inSealedRoom(const World& w, ivec3 cell);
// sealed, with a life support unit in its walls or floor, or breathleaf growing in it (a base on another world breathes: sim/suit.cpp)
bool inLifeSupportedRoom(const World& w, ivec3 cell);

} // namespace dq
