// sim/visitor_ships.h — a traveller's own ship in a friend's world (sim/traveller.h). When a world takes a traveller
// with their ship, the host gives the ship a realm of its own for its rooms (REALM_VISIT0 + a slot), made from its design
// and the chunks it brought (what its owner built aboard), and a pose in the world like the world's own ship has
// (sim/ship_flight.h): it comes down beside the host's ship when that stands in a world, else on the land under it, and
// lands by itself with its owner aboard. Its owner flies it from its helm (take-off, the air, landing: the same model as
// the world's ship); anyone walks up its ramp and aboard (sim/ship_fly.h shipCrossingOf). It is its owner's alone: others
// may board, look and sit, but only its owner breaks or builds in it, opens what's aboard or takes the helm.
//
// Kept on the host in the world's record (lv.info.data["visitors"][owner]: its realm, design, assembly, record; never
// saved: LevelInfo::toJson leaves it out) and sent to guests with the world's state; its pose 20 times a second with the
// world ship's ("vf"). When its owner goes (by leaving, a lost line or a crash) the ship goes with them: its record is
// dropped and its realm closed and wiped from the host's disk.
#pragma once
#include "common/common.h"
#include "sim/ship_flight.h"
#include "sim/ship_fly.h"
#include <string>
#include <vector>

namespace dq {

class Level; class Player; struct PlayerInput; struct ShipLayout; struct ShipAssembly;

constexpr int REALM_VISIT0 = 96, VISIT_SLOTS = 16;   // (free realm ids: the far stars' worlds end at 80, the open galaxy's start at 1024)
inline bool isVisitorRealm(int r) { return r >= REALM_VISIT0 && r < REALM_VISIT0 + VISIT_SLOTS; }

// ---- the host ----
// a traveller's ship comes in (ship: the traveller's "ship": design, assembly, seed, rec, chunks). Its realm (-1: none
// free, or no ship), and where its owner starts: aboard it, beside its pad
int visitorArrive(Level& lv, const std::string& owner, const json& ship, int* standRealm = nullptr, vec3* standAt = nullptr);
// the ship goes with its owner: the record dropped, its realm closed and its folder wiped
void visitorLeave(Level& lv, const std::string& owner);
// a host starting: any visiting ship's realm left on its disk by a crash is wiped (it never belonged to this world)
void visitorWipeLeftovers(Level& lv);

// ---- both sides ----
std::vector<std::string> visitorOwners(Level& lv);
const json* visitorRecord(Level& lv, const std::string& owner);   // {realm, design, assembly, seed, rec, chunks-free}
int visitorRealmOf(Level& lv, const std::string& owner);            // -1: no ship of theirs here
std::string visitorOwnerOf(Level& lv, int realm);                   // "": not a visiting ship's realm
// may that player change things in that realm (break, build, open what's aboard)? False only in another's visiting ship
bool visitorMayChange(Level& lv, const Player& p, int realm);
// the ship's design for its realm's maker (Level::world): "" when none is known yet
std::string visitorDesignOfRealm(const json& data, int realm);
const ShipLayout& visitorLayout(Level& lv, const std::string& owner);
ShipFootprint visitorFootprint(Level& lv, const std::string& owner);
bool visitorAssembly(Level& lv, const std::string& owner, ShipAssembly& out);
ShipPose visitorPose(Level& lv, const std::string& owner);          // now (host: this tick's; a guest: as last heard)
ShipPose visitorPoseDrawn(Level& lv, const std::string& owner, double now);
bool visitorXform(Level& lv, const std::string& owner, ShipXform& out, const ShipPose* pose = nullptr);
// the ship's record now (its hold, fuel...): the host's, or as the guest last heard it
json visitorShipRec(Level& lv, const std::string& owner);

// ---- the helm (its owner, sat in its captain's seat) ----
bool visitorAtHelm(Level& lv, const Player& p);
bool visitorHelmInput(Level& lv, Player& p, const PlayerInput& in, float dt, bool* ownsSneak = nullptr);
bool visitorHelmSteers(Level& lv, const Player& p);
// walking between any visiting ship and the world it stands in (the controller, after each move)
void visitorCrossing(Level& lv, Player& p, float dt);
// its owner went through a waystone (sim/way_net.h's hook): their ship follows, coming down by the far stone on a world (at:
// the stone, front: the way out in front of it); it stays (and says why) when someone else is aboard or it can't go there
// (a station, a pocket realm). True: the hop was this ship's to answer (the world's own ship is left alone)
bool visitorFollow(Level& lv, const std::string& owner, int realm, const std::string& place, glm::dvec3 at, vec3 front, std::string& said);
// coming down by itself and still looking for ground: where it looks round (the host streams that, not every spot it tries)
bool visitorSearching(Level& lv, const std::string& owner, glm::dvec3& centre);
// (tests: set down at once where it would land; true once it stands)
bool visitorLandNow(Level& lv, const std::string& owner);

// ---- the network ----
json visitorPosesNet(Level& lv);                 // host: {owner: pose} while any is here (null: none)
void visitorPosesFromNet(Level& lv, const json& j);

void registerVisitorShips();

} // namespace dq
