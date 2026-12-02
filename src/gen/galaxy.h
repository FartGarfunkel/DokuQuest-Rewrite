// gen/galaxy.h — the endless galaxy (data/space/galaxy.json, tools/port/galaxy.py): every star a real place the ship can
// jump to, all of it following from the world's seed and nothing of it stored but what players change.
//
// The galaxy is a disc 100,000 light-years across (its frame: light-years, the core at the origin, x and z in its
// plane, y its north), thin at the rim and swelling round the core. Its stars stand in cells 50 light-years on a side:
// every cell inside the disc holds one star kept a little in from its sides (so every star has others within a base jump
// all round)
// and up to three more where the field is dense (two spiral arms, the core). A star's address is its cell and its place
// in it, packed into its key: "s" + (1000 + packed) ("s1048923745"); the worlds of a star are its key + "p" + n, its
// station its key + "st", as the near stars' always were.
//   Home sits on the rim, 45,000 light-years from the core. The six near stars every save already has ("s0".."s5",
// gen/space_bodies.h) keep their names, worlds and realms and stand round home in their three rings, 32, 64 and 96
// light-years out toward the core. The Centre is a star of its own at the core.
//   The way in is cut into nine bands of 5,000 light-years (band 1 just in from home, band 9 round the Centre): the
// story's trail (later) sets one system in each.
//
// A star's system (its worlds, its station, its people) is rolled when first asked for (gen/space_systems.cpp). A
// system's worlds and station get realms of their own the first time the ship sets off for it (the realm allocator,
// kept in the save's lv.info.data["galaxy"], sent to friends with the ship's record): REALM_GALAXY0 on, sixteen to a
// star (its worlds from the first, its station the last), so the ids never collide.
#pragma once
#include "common/common.h"
#include "common/fs.h"
#include <map>
#include <string>
#include <vector>

namespace dq {

constexpr int GALAXY_KEY0 = 1000;   // an open star's key number is this + its packed address
struct GalaxyStar {
  std::string key;                  // "home", "s3" (a near star), "s1048923745" (an open star's)
  u32 packed = 0;                   // the open star's address (its cell and its place in it); 0 for home and the near ones
  glm::dvec3 pos{0};                // light-years, in the galaxy's frame
  std::string cls = "amber";        // amber red green blue violet
  float size = 1;                   // its dot on the map (the reference's per-colour range)
  bool home = false, nearStar = false, centre = false;
  double coreLy() const { return glm::length(pos); }
};

const json& galaxyData();                          // data/space/galaxy.json
glm::dvec3 galaxyHomePos();                        // home's place (the same in every galaxy: on the rim)
glm::dvec3 galaxyNearPos(i32 seed, int i);         // near star i's place (s0..s5: ring 1 + i/2, toward the core)
int galaxyBand(double coreLy);                     // 0 out on the rim (home and outward), 1..9 inward, 9 round the Centre
std::string galaxyCentreKey();                     // the Centre's star key
// every star within radiusLy of `at` (home, the near stars and the Centre among them), nearest first
std::vector<GalaxyStar> galaxyStarsNear(i32 seed, const glm::dvec3& at, double radiusLy);
// a star by its key ("home", "s3", "s1048923745"); false: no such star in this galaxy
bool galaxyStar(i32 seed, const std::string& key, GalaxyStar& out);
// the star a place is at: "home" for the home system's worlds and the waystation, "s3" for "s3p1" / "s3st", "" none
std::string galaxySystemKeyOf(const std::string& placeKey);
// an open star's key from its address and back (the near stars and home have none)
std::string galaxyKeyOf(u32 packed);
bool galaxyPackedOf(const std::string& starKey, u32& packed);
// a value off a piecewise line ([[x, y], ...]) between its points (past its ends: the end's)
double galaxyCurve(const json& pts, double x);
// what a jump of `ly` light-years costs in fuel cells, and how long it takes (seconds of cruise after the charge)
int galaxyJumpFuel(double ly);
float galaxyJumpSeconds(double ly);
// the hyperdrive's reach from the ship's summed stats (sim/ship_modules.h shipAssemblyStats, the fitted boosters and tech
// added in): baseLy for the first "jump" point, perJumpPoint for each further one, plus "jumpLy" (boosters and rolled
// tech add it), the whole times 1 + "jumpPct" / 100. No "jump" point at all: no hyperdrive (0)
double galaxyJumpRange(const std::map<std::string, float>& stats);

// ---- the realm allocator (the host's; a friend's game is told: setGalaxyRealms) ----
// rec is the save's lv.info.data["galaxy"]: {"realms": {starKey: first realm}, "next": the next free, "visited": {starKey: day}}
void setGalaxyRealms(const json& rec);             // the table this game knows (the level opening, the host's word)
int galaxyAllocate(json& rec, const std::string& starKey);   // the star's first realm, made now if it has none
int galaxyRealmBase(const std::string& starKey);   // -1: none yet (the near stars and home: their own fixed realms, -1 here)
std::string galaxyStarOfRealm(int realm);          // "" when the realm is no open star's
bool galaxyVisited(const json& rec, const std::string& starKey);
void galaxyMarkVisited(json& rec, const std::string& starKey, i64 day);

} // namespace dq
