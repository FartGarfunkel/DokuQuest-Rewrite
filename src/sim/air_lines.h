// sim/air_lines.h — the air line off the home world (the owner, 2026-12-01: on worlds that aren't green like home your suit
// holds the air; by your ship you're tethered, and a base's oxygenator and a trail of tether posts carry air out across the
// land; docs/research/SUIT_AIR_PACK_NOTES.md 6.2).
//
// The air sources: the ship (its beam-down point on the world it orbits — the landing site, and every beam pad there —
// or the ship itself where it has landed: the ship record's "landed" {r, x, y, z}), and every oxygenator running (it runs
// on redstone power, as a lamp does: tools/port/oxygen_tethers.py). Tether posts link to a source, or to a post already
// linked, up to LINK blocks apart, so the air goes down the chain; each post's cord runs back to the one it takes its air
// from. Within REACH of a linked post or an oxygenator (SHIP_REACH of the ship's point) you're on the line: your tank
// doesn't drain and fills FILL seconds of air a second, a cord drawn from the nearest one to your belt. Break a post and
// the line past it is cut (its cord snaps with a twang).
//
// Worked out from the blocks alone (and the ship's record), so the host and every guest agree without sending it: each
// world keeps the places of its posts and oxygenators (a WorldSystem fed by its chunks and block changes), and the network
// is made again when one of them changes or the ship moves.
#pragma once
#include "common/common.h"
#include <vector>

namespace dq {

class Level;
class Player;
struct UseCtx;

namespace airline {
constexpr float LINK = 16;          // posts link to each other and to a source this far apart (their lamps, centre to centre)
constexpr float REACH = 8;          // on the line within this far of a linked post or an oxygenator (from your belt)
constexpr float SHIP_REACH = 16;    // ...and this far of the ship's point, across the ground
constexpr float SHIP_RISE = 24;     // (the ship's point reaches this far up and down: the landing site's ground is found below it)
constexpr float FILL = 10;          // seconds of air a second into the tank on the line
}

// what the others are told of a player's air (Player::airFlags; net/ sends it, the warnings read it)
enum AirFlag : u8 { AIR_VISOR = 1, AIR_LINE = 2, AIR_HALF = 4, AIR_LOW = 8, AIR_HELD = 16, AIR_CHOKE = 32 };

enum class AirKind : u8 { Post, Oxygenator, Ship };
struct AirNode {
  vec3 at{0};          // where its air comes out (a post's lamp, the oxygenator's outlet, the ship's point)
  ivec3 cell{0};       // its block (the ship's: where its point is)
  AirKind kind = AirKind::Post;
  bool live = false;   // carrying air (a source always; a post linked to one)
  int from = -1;       // the node its air comes from (its cord), -1 for a source or a post that isn't linked
};
struct AirNet { std::vector<AirNode> nodes; int live = 0; u64 stamp = 0; };

// the air network of a realm now
const AirNet& airNet(Level& lv, int realm);
// the line a player is on: the nearest live node within reach of their belt (node -1: none)
struct Tether { int node = -1; vec3 at{0}; AirKind kind = AirKind::Post; bool on() const { return node >= 0; } };
Tether tetherAt(Level& lv, int realm, vec3 belt);
Tether tetherOf(Level& lv, const Player& p);
vec3 beltOf(const Player& p);   // where the cord clips on (the belt's front, by the body's turn)
// the ship's air in a realm: its beam-down points while it orbits that world (the landing site, its beam pads), or where it
// has landed
std::vector<vec3> shipAirPoints(Level& lv, int realm);
// a tether post or an oxygenator used: how its line is doing (true: the click was used)
bool airLineUse(UseCtx& u);
// a player's own ("") or a crewmate's air in a line for the screens ("AIR LOW", "ON THE LINE"...)
const char* airFlagText(u8 flags);

} // namespace dq
