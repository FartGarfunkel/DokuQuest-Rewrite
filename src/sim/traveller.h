// sim/traveller.h — the traveller: your character and your ship as a record of their own, kept with your profile
// (userDir()/travellers/<name>.json), so they can come with you into a friend's world and back home again.
//
// Where things live. Your home is the world you play on your own (the newest one holding your character): its land, its
// bases and its story stay there. What travels is personal: the look, the bags, worn gear and the suit's tech, the
// multitools (bag items), levels and stats (the story's echoes too), the bank account and standing, and the ship: its
// record (assembly, cuts, fittings and tech, fuel, the hold) and the chunks of its rooms you changed (what you built
// aboard). The friend's world keeps only where you stood in it.
//
// A world chooses what a visiting traveller may bring, its rule "travellers": off (the default: the world keeps its own
// characters, as every older world does), looks (the look only), gear (worn gear, tech, levels, the account and the ship;
// the bags stay home), all (everything, the bags too). "on" or true is all.
//
// One owner at a time (the rules that keep anything from being doubled or lost):
//   - a trip opens (check-out) when a friend's world takes you in: your home is marked away for the parts that went, and
//     its own copy of them is frozen till the trip closes
//   - while away, your game is the traveller's keeper: it writes the file (atomically: a temporary file made whole and
//     renamed over it, the one before kept as .bak) whenever what you carry changes, BEFORE anything of yours can leave
//     your computer (net/client.cpp writes it ahead of sending), so a crash never brings back what you gave away
//   - the friend's world keeps nothing of yours: when you go (by leaving, a lost line or a crash) its copy of your things
//     and your ship are dropped; its saves never hold them
//   - the trip closes (check-in) when you leave the friend's world, or, after a crash, the next time your home opens: the
//     traveller's parts go back into the home's records and the away mark is cleared. Never both copies at once.
//   - a visiting ship is its owner's alone: others may board and walk it, but only its owner changes it or takes from it
//     (sim/visitor_ships.h), so nothing aboard can be in two places if its owner's game goes down
#pragma once
#include "common/common.h"
#include "common/fs.h"
#include <string>
#include <vector>

namespace dq {

class Level;
class Player;

constexpr int TRAVELLER_VERSION = 1;

// ---- what a world lets a traveller bring ----
enum class TravelMask : u8 { Off, Looks, Gear, All };
TravelMask travelMaskOf(const json& rules);          // the world's rule "travellers"
TravelMask travelMaskFrom(const std::string& s);
const char* travelMaskName(TravelMask m);
inline bool travelCarriesBag(TravelMask m) { return m == TravelMask::All; }
inline bool travelCarriesGear(TravelMask m) { return m == TravelMask::Gear || m == TravelMask::All; }
inline bool travelCarriesShip(TravelMask m) { return travelCarriesGear(m); }

// ---- the character ----
// everything a character carries, from a body (all the parts; the mask chooses what is put back on)
json travellerBodyOf(const Player& p);
// the parts the mask carries put on a body (the rest of it untouched)
void travellerBodyTo(Player& p, const json& body, TravelMask m);
// a world's own record of a visiting traveller (Player::save's form) with the parts the mask carries blanked: the world
// keeps where they stood and nothing they brought
void travellerBlank(json& rec, TravelMask m);
// the parts the mask carries, in short (what changed is what gets written)
std::string travellerSig(const json& t, TravelMask m);
// how many of an item the record holds in all (bags, gear, the hold, containers aboard): the tests' ledger
int travellerCount(const json& t, const std::string& item);

// ---- the ship ----
// the ship's record as it travels (its place left out: orbit, a trip under way, a landing... stay with the world it was in)
json travellerShipRecOf(const json& shipRec);
// back home: the carried record's keys over the home's, the home's place kept
void travellerShipRecInto(json& homeRec, const json& carried);
// a chunk of the ship's rooms as a record (the save codec, base64 in the file)
struct ShipChunkRec { int dim = 0, cx = 0, cz = 0; std::vector<u8> rec; };
json shipChunksToJson(const std::vector<ShipChunkRec>& v);
std::vector<ShipChunkRec> shipChunksFromJson(const json& j);
// the chunk keys round a ship's build zone (its layout's bounds and its zone's margin), band-local
std::vector<ivec3> shipZoneChunks(const ivec3& lo, const ivec3& hi);

// ---- the file ----
fs::path travellerPath(const std::string& name);       // userDir()/travellers/<name>.json
// written whole: seq + 1, saved time, a temporary file made whole and renamed over it, the one before kept as .bak.
// sync: flushed to the disk before the rename (a power cut can't lose it; slower on a busy disk): the trip's own frequent
// writes skip it (a crash of the game itself never loses a renamed file), its last one and the trip's ends sync
bool travellerWrite(const std::string& name, json& t, bool sync = true);
json travellerRead(const std::string& name);           // the file (else its .bak when it's broken); null: none

// ---- home and trips ----
// the traveller's home: its note, else the newest world (by last played) holding that character
fs::path travellerHomeFor(const std::string& name);
// the traveller as the home world (closed, on disk) has it: the body, and the world's ship if it has one; null: no
// character of that name there. Read only.
json travellerFromHome(const fs::path& home, const std::string& name);
// a trip opened: the home marked away for what the mask takes (its player record, its ship), the traveller's note of
// it ("away": {trip, to, mask, since}) written. False: the home is already away (another trip open) or not there
bool travellerCheckOut(json& t, const fs::path& home, TravelMask m, const std::string& to);
// a trip closed: the traveller's parts back into its home (the player's record; the ship's record and its rooms' chunks),
// the away marks cleared, the traveller's note cleared. Nothing to do (no trip open): true. log: what was done
bool travellerCheckIn(const std::string& name, std::string* log = nullptr);
// is the home marked away for that character (a trip still open)
bool travellerAway(const fs::path& home, const std::string& name);
// a world opened on its own (the game, before it builds the player): any trip still open for one of its characters is
// closed first (the crash that never said goodbye)
void travellerReturnHome(const fs::path& home);

// ---- the host's side ----
// a traveller as a host takes it: items kept as they are (lenient), counts clamped to a stack, oversized records and
// chunk records that won't decode or lie outside the ship's zone left out; null and why when it can't be taken at all
json travellerSanitize(const json& t, TravelMask m, std::string* why = nullptr);

} // namespace dq
