// gen/settlements.h — settlements on the rolled worlds (data/space/settlements.json, tools/port/settlements.py): hamlets,
// villages and towns of the creator's thirteen peoples, block-built in each people's own way (their walls, posts, floors,
// plaza and streets from the DokuQuest Base pack; low-poly roofs in their roof's picture: render/mesh_settle.cpp) and
// furnished with the low-poly furniture kit (data/space/props_settle.json) from baked room plans: a tavern with its inn
// beds, the leader's hall, a workshop, a storehouse, a shrine or a crypt, an alchemist's or a mage's room, and houses
// with a bed, a seat at a table and a light for everyone who lives there.
//
// Where: a world is lived on by its record (its life level: the inhabited chance; dead worlds never), its people by its
// kind of world; the first settlement a few minutes' walk from the landing ground, more on a grid of 900-block cells
// round it at the world's chance, each on land flat enough for it (its ground levelled, the land eased to it round its
// edge), out of the sea, clear of the far sites and the boss's lair. All by seed: the same world the same settlements.
//
// The plan (settlePlan): a plaza with its well, notice board, stalls, benches and lamp posts; four streets out from it;
// the buildings on plots along them, their doors to the street, their rooms turned and mirrored from the plans; and what
// the sim needs: every bed, seat and work spot, the stalls' places, the guards' posts, and the folk (each a role, a
// people, a bed and a place of work). A chunk builds whatever part of it falls in it (buildSettlement).
#pragma once
#include "common/common.h"
#include "core/registry.h"
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace dq {

struct PlanetRecord;
struct PlanetAddress;

const json& settleTable();   // data/space/settlements.json
const json& interiorTable(); // data/space/interiors.json (tools/port/interiors.py): how the rooms are dressed

// a rolled world's settlement numbers on its land ("settlements"), by its record: lived on or not, its main people and
// the others by its kind of world, its grid; called by rollPlanet after the far life (gen/far_life.h)
void settlementsApply(PlanetRecord& R, const PlanetAddress& a);

struct SettleSite {
  int x = 0, z = 0;          // its plaza's middle
  int F = 0;                 // its ground (the top block's y, band-local)
  std::string size, people;  // hamlet | village | town; the people who built it (data "cultures")
  int order = 2;             // 0 the first (near the landing ground), 2 any other
  u32 h = 0;                 // its own numbers
};
std::string settleId(const SettleSite& s);   // "x,z": how a save names it
int settleRadius(const std::string& size);   // how far its buildings reach from its middle

// the settlements whose middles lie in [x0, x1] x [z0, z1]: ok(x, z, r, F, rough) says whether a settlement of radius r
// can stand there (land flat enough, out of the sea, clear of other places), its ground F and how much the land rises and
// falls there (of the places a cell tries, the flattest is taken)
using SettleLandOk = std::function<bool(int x, int z, int r, int& F, int& rough)>;
void settleSitesIn(const json& spec, int padX, int padZ, int x0, int z0, int x1, int z1, const SettleLandOk& ok, std::vector<SettleSite>& out);
// how far from its middle a settlement can reach (its buildings, streets and the land eased round it): a chunk builds
// any whose middle is this close
constexpr int SETTLE_REACH = 50 + 4 + 16;   // (its radius, its lamps past it, the land eased round it)

// ---- the plan ----
struct SettleCell { int x, y, z; BlockId id; u8 meta; };   // (y band-local)
struct SettleSpot {
  ivec3 at{0};               // the cell a body stands, sits or lies in (y band-local: the floor's cell over the ground)
  int face = 0;              // which way they face (N E S W)
  std::string kind;          // bed | seat | work | stall | guard | plaza | inn
  int bld = -1;              // its building (-1: the street)
};
struct SettleBld {
  std::string kind;          // tavern, tavern_small, hall, hall_small, workshop, storehouse, shrine, crypt, alchemy, mage, house, house_l
  int x0 = 0, z0 = 0, x1 = 0, z1 = 0;   // its outer walls (inclusive)
  int h = 4;                 // its walls' height over the floor
  int door = 0;              // the way its door faces out (N E S W)
  ivec3 doorAt{0};           // the doorway's lower cell (band-local)
  int plan = 0; bool mirror = false;
  std::string worker;        // the role that works here ("" a house)
  int work = -1;             // its work spot
};
struct SettleFolk {
  std::string role, people;  // a role of data "roles"; a people of the creator's
  int bed = -1, work = -1;   // spots (-1: none: a guard keeps watch at night)
  int home = -1;             // the building their bed is in
  u32 seed = 0;
};
struct SettlePlan {
  std::string id, name, size, people; bool mixed = false;
  int cx = 0, cz = 0, F = 0, plaza = 6, reach = 30;   // reach: its streets', buildings' and lamps' farthest
  u32 seed = 0;
  std::vector<SettleBld> blds;
  std::vector<SettleSpot> spots;
  std::vector<SettleFolk> folk;
  std::vector<SettleCell> cells;                   // everything it sets, in order (later over earlier)
  std::vector<std::pair<ivec3, json>> bes;         // its block entities (a sign's words)
  std::vector<ivec2> paved;                        // the plaza's and the streets' ground (x, z)
  int spotOf(const std::string& kind, int bld = -2) const;   // the first spot of a kind (in a building; -2 any)
  const SettleBld* bldOf(const std::string& kind) const;
};
// the plan of a site (made once and kept: pure, from the site and the tables)
std::shared_ptr<const SettlePlan> settlePlan(const SettleSite& s);   // (its own numbers, s.h, come from the world's seed)
std::shared_ptr<const SettlePlan> settlePlanFresh(const SettleSite& s);   // made anew, not kept (the tests: the same twice)

// a settlement built into whatever part of it a chunk holds: put() keeps to that chunk; ground(x, z) is the land's own
// top there; top (the chunk's 16 x 16 land heights, may be null) set level under it
struct SettleWriter {
  std::function<void(int, int, int, BlockId, u8)> put;
  std::function<void(int, int, int, json)> be;
  std::function<int(int, int)> ground;
  std::function<BlockId(int, int, int)> get;
  std::function<BlockId(int, int, int)> groundBlock;   // the land's own ground block at a depth under its top (x, z, depth)
  int bx = 0, bz = 0;        // the chunk's corner
  BlockId fluid = 0; int fluidLevel = -1;
};
void buildSettlement(const SettlePlan& p, SettleWriter& W, double (*top)[16]);

// a roof cell's meta (render/mesh_settle.cpp draws it): which way its slope falls, its piece, an eave, its gable ends
enum : u8 { ROOF_FULL = 0, ROOF_LOW = 1, ROOF_HIGH = 2, ROOF_RIDGE = 3 };
constexpr u8 ROOF_EAVE = 16, ROOF_END_L = 32, ROOF_END_R = 64, ROOF_HALF = 128;   // (on a ridge: ROOF_HALF its base half a block up, ROOF_EAVE a low roof's low cap)
inline u8 roofMeta(int fall, int piece, bool eave, bool endL, bool endR, bool half) {
  return (u8)((fall & 3) | ((piece & 3) << 2) | (eave ? ROOF_EAVE : 0) | (endL ? ROOF_END_L : 0) | (endR ? ROOF_END_R : 0) | (half ? ROOF_HALF : 0));
}

}  // namespace dq
