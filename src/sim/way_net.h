// sim/way_net.h — the waystones' network across the universe: every waystone in every realm (the home world's villages and
// the ones players set down, one in every station, one aboard a ship, any on the Moon, a far star's worlds or a derelict)
// is a place you can step to from any other you know, through a gate that opens beside the stone: a true portal with a live
// window onto the far side (its real land, sky and light: render/portal_view.cpp), walked through without a pause.
//
// The network (the open-space reference's teleporters, their numbers and rules):
//   - a waystone you set down is in your network at once (and named for you); a station's is in it the first time you're
//     aboard that station (the reference: every station you've visited); a village's, or another player's, when you
//     touch it. Your network is Player::stats["ways"] {id: {x, y, z, dim, realm, place, name}} (the home world's
//     waystones kept theirs: old saves' attunements still hold).
//   - the world knows every waystone that stands: lv.info.data["wayNet"] {id: {r, x, y, z, f (its front), g (its gate's
//     side), name, place, kind, owner}} (sent to friends with the story's state).
//   - one waystone to a base: none closer than WAY_SPACING blocks to another in the same realm (the reference: one
//     teleporter a base, one aboard a corvette); the ship's realm holds one.
//   - a hop to another world, the ship or a station costs nothing (the reference's teleporters are free); a hop across one
//     land (the same realm and layer) costs what the home world's waystones always did: a level of experience per 600
//     blocks, at most 5 (a village's Hero goes free).
//   - building one: four plates, two carbon weaves and four salt crystals at the fabricator (the reference: 4 metal
//     plating, 2 carbon nanotubes, 40 sodium; our salt at a tenth), or the old stone-brick recipe at a crafting table.
// A gate: lv.info.data["wayGates"] {fromId: {a, b, ra, pa:[x,y,z], ya, rb, pb, yb, by}}: a pair of free-standing round
// portals (sim/portals.h VirtualPortal "way:<fromId>>" at the stone it was opened from, "way:<fromId><" at the far one),
// each leading to the other's spot; open while anyone is within WAY_GATE_NEAR of either end and WAY_GATE_IDLE seconds
// after. Guests' games set the same pair up from the synced record; a guest's touch goes to the host (contentAction "way").
// The address: twelve glyphs (sixteen kinds) the reference's way: the world's number in its system, eight for its star,
// three for the stone's own spot (shown on the holo, the same for everyone in that world).
#pragma once
#include "sim/level.h"
#include "sim/player.h"
#include <array>

namespace dq {

constexpr int WAY_SPACING = 32;            // no two waystones closer than this in one realm (one to a base)
constexpr float WAY_REACH = 6.f;           // how near the stone you must be to open its gate
constexpr float WAY_GATE_W = 2.4f, WAY_GATE_H = 3.4f;   // the gate's opening
constexpr float WAY_GATE_SIDE = 2.6f;      // its middle this far beside the stone
constexpr float WAY_GATE_NEAR = 10.f;      // someone this near either end keeps it open
constexpr float WAY_GATE_IDLE = 30.f;      // ... and it stays open this long after the last one leaves

struct WayStone {
  std::string id, name;
  int realm = REALM_MAIN;
  ivec3 pos{0};                 // its lower block (global y)
  int facing = 0;               // its front, the block's quarter turn (its back toward -z, +x, +z, -x: assets/prop_lowpoly.h)
  int side = 1;                 // where its gate opens: 1 on its right as you face it, -1 its left, 0 in front of it
  int size = 0;                 // its gate: 0 full (WAY_GATE_W x WAY_GATE_H), 1 compact (where there's less room: aboard a ship)
  float floor = 0;              // its gate's foot over (or under) the stone's: on the ground where it stands (a slope)
  std::string place;            // "home", "moon", "s3p1", "s1048923745p2", "waystation", "s3st", "ship", "pocket"...
  std::string kind = "built";   // built, village, station, ship
  std::string owner;
  bool known = false;           // (filled by wayStone: the world holds its record)
};

// where a realm is (its place key) and what star that is at; names for the holo
std::string wayPlaceOfRealm(Level& lv, int realm);
std::string wayStarOfPlace(Level& lv, const std::string& place);
std::string wayPlaceTitle(Level& lv, const std::string& place);    // "the home world", "the Moon", "Velor Station", "your ship"
std::string wayStarTitle(Level& lv, const std::string& star);      // "the home system", "Velor"
// the stone's front and its right as you face it
vec3 wayFront(int facing);
vec3 wayRight(int facing);
// its holo: a sheet of light leaning back over a console's height before the shaft (from the lower block's low corner: its
// middle, half its width along `right`, half its height along `up`; it faces up toward the eyes of whoever stands before it)
void wayHoloFace(int facing, vec3& c, vec3& right, vec3& up);

// the address: twelve glyphs 0..15
using WayAddress = std::array<u8, 12>;
WayAddress wayAddress(Level& lv, const WayStone& s);
std::string wayAddressText(const WayAddress& a);   // the glyphs as hex digits, "1 00000003 a7f"

// records
std::string wayStoneId(int realm, ivec3 pos);                       // a stone's id where it stands ("p:x,y,z" on the home world)
bool wayStone(Level& lv, const std::string& id, WayStone& out, const Player* p = nullptr);   // the world's record (else p's)
void wayRegister(Level& lv, const WayStone& s);
void wayForget(Level& lv, const std::string& id);                  // gone: its record, its gates
bool wayKnows(const Player& p, const std::string& id);
void wayLearn(Level& lv, Player& p, const WayStone& s, bool quiet = false);   // in p's network now
// the stone a station has, its plan's spot (band-local; gen/station_realm.cpp puts it there) and its record
ivec3 wayStationSpot();
int wayStationFacing();
bool wayStationStone(Level& lv, int realm, WayStone& out);
// room for a stone's gate where it stands: the side it can open on (1 right, -1 left, 0 front) and its size (0 full, 1
// compact), the first of those with its opening clear and room to step out before it; false none
bool wayGateRoom(World& w, ivec3 pos, int facing, int& side, int& size, float* floor = nullptr);
// a stone's gate fitted where it stands: its side, size and foot (false: no room anywhere: beside it, compact)
bool wayFitGate(World& w, WayStone& s);
vec2 wayGateDims(int size);   // its opening's width and height
// where a stone's gate stands: the middle of its foot and its yaw (VirtualPortal: its face toward (sin yaw, 0, cos yaw))
void wayGateSpot(const WayStone& s, glm::dvec3& bottom, float& yaw);
// a new stone set down by p at pos (its block already there): named, registered, in p's network; "" or why not
std::string wayPlaced(Level& lv, Player& p, ivec3 pos);
// "" or why a stone can't go there (facing >= 0: and its gate must have room there, the world loaded)
std::string wayCanPlace(Level& lv, const Player& p, int realm, ivec3 pos, int facing = -1);

// the places a stone's holo lists: every stone p knows but this one, the nearest first (this land, this system, by light-years)
struct WayDest {
  WayStone s;
  std::string placeTitle, starTitle;
  double ly = 0;                // light-years between the two stars (0: the same system)
  float blocks = -1;            // across the same land (-1: another land)
  int cost = 0;                 // levels of experience (a hop across one land)
  bool can = false;
  std::string why;              // what stops it (or a word about it)
  WayAddress addr{};
};
std::vector<WayDest> wayDests(Level& lv, Player& p, const std::string& hereId);

// gates
bool wayOpenGate(Level& lv, Player& p, const std::string& hereId, const std::string& toId, std::string* why = nullptr);
void wayCloseGate(Level& lv, const std::string& fromId);
std::string wayGateAt(Level& lv, const std::string& stoneId);       // the gate open at this stone (its key), "" none
std::string wayGateTo(Level& lv, const std::string& stoneId);       // the stone at its other end, "" none
// your ship comes along (the reference: a teleport brings your ship): when a player steps through a gate into another
// world or a station (the host sees it: their realm changes by a gate's far end, a guest's too), the world's ship follows
// them there: down onto the land by the stone (free flight's landing: sim/ship_fly.h shipFlightTouchdown, it finds a flat
// clear spot), or docked on the station's pad. It stays (and says why) while it's under way, can't fly yet, or someone
// else is aboard; a hop aboard the ship itself leaves it where it is. "said": what the player is told.
bool wayShipFollow(Level& lv, Player& p, const WayStone& to, std::string* said = nullptr);
// a ship of a player's own other than the world's (a traveller's visiting ship, sim/visitor_ships.h) follows them by this
// hook when it's set: true when it took the hop (its own words in `said`); the world's ship is left alone then
using WayShipHook = std::function<bool(Level&, Player&, const WayStone& to, std::string& said)>;
void setWayShipHook(WayShipHook h);

// a refit and the ship's waystones (sim/ship_builder.cpp shipApplyAssembly): the stones aboard before it, then after it each
// followed to where its row moved it; one whose cell the new shell took (or whose gate lost its room) set down again at the
// nearest good spot aboard; with none, back in its owner's bag (or the hold). Whoever's aboard (and its owner) is told
std::vector<WayStone> wayShipStones(Level& lv);
void wayAfterShipRefit(Level& lv, const std::vector<WayStone>& before, int z0, int dz);

// a guest's ask goes to the host; the host's game does it at once
void wayOpenOrSend(Level& lv, Player& p, const std::string& hereId, const std::string& toId);
void wayCloseOrSend(Level& lv, Player& p, const std::string& hereId);

void registerWayNet();   // the level system (core/init.cpp) and /way

} // namespace dq
