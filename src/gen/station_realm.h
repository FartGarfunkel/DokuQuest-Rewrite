// gen/station_realm.h — a station's rooms (world type "station", the side realms REALM_STATION and REALM_FAR_STATION0 + n;
// gen/station_realm.cpp builds them, sim/station.cpp runs their services; its outside: assets/station_hull.h). One long
// axis (docs/research/SHIPS_AND_STATIONS_NOTES.md 4.5, 6c): the mouth at the front (-z) where ships fly in, the tube, the
// hangar with its pads and the side decks above them, the concourse across its back, the core's well behind; side rooms
// off the decks. The numbers here are the rooms' air (band-local blocks; the frame walls one block outside them).
#pragma once
#include "common/common.h"
#include <string>
#include <vector>

namespace dq {

constexpr int STATION_DECK_Y = 128;                     // band-local y you stand at on the pad floor (its blocks at y - 1)
// the tube: from the mouth's field back to the hangar
constexpr int ST_MOUTH_Z = -96, ST_TUBE_Z1 = -57, ST_TUBE_HX = 22, ST_TUBE_H = 24;      // x -22..21, y D..D+23
// the hangar: the pads on its floor, the side decks along its long walls
constexpr int ST_HANGAR_Z0 = -56, ST_HANGAR_Z1 = 23, ST_HANGAR_HX = 36, ST_HANGAR_H = 24;   // x -36..35
constexpr int ST_DECK_W = 8, ST_DECK_UP = 5;            // the side decks: 8 wide, their floor 5 over the pads'
// the concourse across the hangar's back (two levels: its floor and a mezzanine at the decks' height)
constexpr int ST_CONC_Z0 = 24, ST_CONC_Z1 = 47, ST_CONC_HX = 24, ST_CONC_H = 12;
// the core's well behind the concourse's back window: the reactor's sphere in it
constexpr int ST_CORE_Z0 = 48, ST_CORE_Z1 = 65, ST_CORE_HX = 10, ST_CORE_DOWN = 8, ST_CORE_H = 24;
// the side rooms (12 x 12, 5 tall) off the decks through corridors 6 long, two each side, their middles at these z
constexpr int ST_ROOM_X0 = 42, ST_ROOM_W = 12, ST_ROOM_H = 5, ST_ROOM_Z[2] = {-31, -1};
// the four pads: 22 x 30, centred at x +-16, z (from the hangar's front) 22 and 58 in
constexpr int ST_PAD_W = 22, ST_PAD_L = 30;
// the body's middle (its place in the system is here: sim/station_kind.h; the outside is built round it)
inline vec3 stationBodyCentre() { return vec3(0, STATION_DECK_Y + 7.5f, -15.f); }
inline ivec3 stationPadCentre(int i) { return ivec3(i % 2 ? 16 : -16, STATION_DECK_Y, ST_HANGAR_Z0 + (i < 2 ? 22 : 58)); }
// the whole station's air and walls (for the outside to wrap: assets/station_hull.cpp keeps a margin past it)
inline ivec3 stationRoomsLo() { return ivec3(-(ST_ROOM_X0 + ST_ROOM_W) - 1, STATION_DECK_Y - ST_CORE_DOWN - 2, ST_MOUTH_Z - 1); }
inline ivec3 stationRoomsHi() { return ivec3(ST_ROOM_X0 + ST_ROOM_W, STATION_DECK_Y + ST_HANGAR_H, ST_CORE_Z1 + 1); }
// each room's box, its walls and floor included (inclusive cells): the tube, the hangar, the concourse, the core's well,
// the side rooms with their corridors
struct StationBox { ivec3 lo, hi; };
inline std::vector<StationBox> stationRoomBoxes() {
  const int D = STATION_DECK_Y;
  std::vector<StationBox> B = {
    {{-ST_TUBE_HX - 1, D - 2, ST_MOUTH_Z - 1}, {ST_TUBE_HX, D + ST_TUBE_H, ST_TUBE_Z1}},
    {{-ST_HANGAR_HX - 1, D - 2, ST_HANGAR_Z0 - 1}, {ST_HANGAR_HX, D + ST_HANGAR_H, ST_HANGAR_Z1}},
    {{-ST_CONC_HX - 1, D - 2, ST_CONC_Z0}, {ST_CONC_HX, D + ST_CONC_H, ST_CONC_Z1}},
    {{-ST_CORE_HX - 1, D - ST_CORE_DOWN - 2, ST_CORE_Z0}, {ST_CORE_HX, D + ST_CORE_H, ST_CORE_Z1 + 1}}};
  for (int s : {-1, 1}) for (int zc : ST_ROOM_Z) {
    const int y0 = D + ST_DECK_UP - 2, y1 = D + ST_DECK_UP + ST_ROOM_H;
    const int xa = s > 0 ? ST_HANGAR_HX : -ST_ROOM_X0 - ST_ROOM_W - 1, xb = s > 0 ? ST_ROOM_X0 + ST_ROOM_W : -ST_HANGAR_HX - 1;
    B.push_back({{xa, y0, zc - ST_ROOM_W / 2 - 1}, {xb, y1, zc + ST_ROOM_W / 2}});
  }
  return B;
}

// the build pad (pad 2, the back left: your ship sits there while docked: sim/ship_workshop.h); the arrival teleporter on the
// floor behind it, where you step out beside your ship (and beam back aboard), the ship workshop's terminal three to its left
constexpr int STATION_BUILD_PAD = 2;
constexpr int STATION_PAD_X = -20, STATION_PAD_Z = 19;
// the station's waystone (sim/way_net.h): on the concourse's floor before the window onto the core, its front toward the
// hangar (the block's quarter turn 2), its gate opening on its right as you face it
constexpr int ST_WAYSTONE_X = -3, ST_WAYSTONE_Z = 42, ST_WAYSTONE_FACING = 2;
inline vec3 stationStand() { return vec3(STATION_PAD_X + 0.5f, (float)STATION_DECK_Y, STATION_PAD_Z + 1.5f); }   // (band-local)
// the stalls and the rooms' keepers (sim/station_folk.cpp puts a keeper at each): what it is ("depot", "shipyard", "suit",
// "blueprints", "tools", "terminal", "jobs", "tech", "goods", "med", "workshop", "lounge"), where its keeper stands (band-local,
// the floor they stand on) and the way they face (the game's yaw: 0 toward -z)
struct StationStall { std::string kind; vec3 keeper{0}; float yaw = 0; };
const std::vector<StationStall>& stationStalls();
// the travellers' walks: each a run of spots on one floor (a deck's walkway, the concourse, the hangar's floor by the pads,
// the crew rest's seats), band-local
const std::vector<std::vector<vec3>>& stationWalks();
ivec3 stationLo();
u16 stationPlanBlock(int x, int y, int z, u8* meta = nullptr);   // the block the plan has in a cell (band-local; 0: air)
ivec3 stationHi();
void registerStationWorldGen();

} // namespace dq
