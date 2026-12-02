// gen/trail.h — the story's fragment trail to the centre of the galaxy: where its ten fragments lie (the plan). The rift
// wants ten Realm Fragments (sim/endstory.h RIFT_NEED). All ten are out among the stars: one in a system of each of the
// nine bands on the way in (gen/galaxy.h galaxyBand: band 1 just in from home, band 9 round the core), never two in one
// system, and the tenth at the Centre itself, where he waits.
//
// The plan follows from the world's seed alone (and the galaxy's numbers), so every game in a world agrees; a save keeps
// the plan it was first given (sim/trail.cpp pins it), so later changes to the galaxy's numbers never move a save's trail.
//
//   step 1      home -> 3 or 4 hops of a base jump -> F1, an amber star in band 1
//   step k 2-9  the rift well F(k-1)'s fragment tuned throws the ship to an arrival star at band k's outer edge; from it,
//               4 to 6 hops of a base jump -> Fk, a star of step k's colour in band k
//   step 10     the Heart Drive (F9's guardian's) jumps from band 9 to the Centre
// Every hop of every route is within a base jump (the scout's mended coil, no boosters) and lands only on stars of a colour
// the drives open by then: amber always, red from step 3 (the Ember drive, F2's), green from 5 (the Verdant drive, F4's),
// blue from 7 (the Azure drive, F6's), violet from 9 (the Violet drive, F8's). So nothing on the way asks for what the steps
// before it haven't given (tools/test_fragments.cpp proves it seed by seed). The galaxy stays free: the routes are only
// one way there; the player may jump anywhere the drives reach.
#pragma once
#include "gen/galaxy.h"
#include <string>
#include <vector>

namespace dq {

constexpr int TRAIL_SYSTEMS = 9;    // the bands' fragment systems
constexpr int TRAIL_CENTRE = 10;    // the Centre's step (the tenth fragment)

struct TrailStep {
  int k = 0;                        // 1..9 a band's system, 10 the Centre
  std::string star;                 // its star's key
  std::string cls;                  // its colour
  int band = 0;
  std::string entry;                // where the way to it starts: "home" (1), the last well's far mouth (2..9), F9 (10)
  std::vector<std::string> route;   // entry, the stars between, star: each hop within a base jump (none for the Centre's)
  std::string arrival;              // the far mouth of the rift well its fall tunes (the next step's entry); "" for 9 and 10
  std::string guardian;             // its guardian (data/mobs.json)
  std::string opens;                // the drive its guardian's fall teaches ("ember", "verdant", "azure", "violet", "heart"; "")
};
struct TrailPlan {
  i32 seed = 0;
  std::vector<TrailStep> steps;     // steps[k - 1]; ten when made
  bool ok() const { return steps.size() == (size_t)TRAIL_CENTRE; }
  const TrailStep* step(int k) const { return k >= 1 && k <= (int)steps.size() ? &steps[(size_t)k - 1] : nullptr; }
  int stepOf(const std::string& starKey) const;          // 1..10 the step whose fragment lies there, 0 none
  int arrivalOf(const std::string& starKey) const;       // the step k whose well comes out there (its far mouth), 0 none
  json toJson() const;
  static TrailPlan fromJson(const json& j);
};

TrailPlan trailPlanMake(i32 seed);           // made now from the seed (tests; the cache below calls it)
const TrailPlan& trailPlan(i32 seed);        // the pinned plan when it's this seed's, else made once and kept
void setTrailPlan(const json& plan);         // the save's / the host's plan (null or empty: none pinned)
bool trailPlanPinned(i32 seed);              // a plan is pinned for this seed

// the colours: what each step's fragment star is, which drive a colour needs, from which step a colour is open
const char* trailStepColour(int k);          // amber amber red red green green blue blue violet, violet (the Centre)
std::string trailDriveOf(const std::string& cls);    // "ember" for red, "verdant" green, "azure" blue, "violet" violet; "" amber
int trailColourStep(const std::string& cls); // the first step a colour is open at (amber 1, red 3, green 5, blue 7, violet 9)
const char* trailGuardianOf(int k);          // its guardian's mob key
const char* trailOpensOf(int k);             // the drive its guardian teaches ("" none)
std::string trailDriveName(const std::string& drive);   // "the Ember Drive"
std::string trailDriveItem(const std::string& drive);   // "ember_drive"

// a fragment system's arena: on which of its worlds, where (blocks from the world's middle), how wide
struct TrailArena { int step = 0, world = 0, x = 0, z = 0, r = 22; std::string guardian; };
bool trailArenaOf(i32 seed, const std::string& starKey, int nWorlds, TrailArena& out);   // false: no fragment there
// a system's planets (its worlds less its moons: the arena stands on a planet), the count to give trailArenaOf
int trailPlanetsOf(const struct StarSystem& S);
json trailArenaPlace(const TrailArena& a);   // as a card's place: {kind: "arena", x, z, r, step, guardian}
// the kind of world its guardian belongs on, forced on the arena's world's record (gen/planet_record.h PlanetAddress force):
// the Dune Maw's dunes, the Hollow Mother's glacier, the Forge Titan's lava plains, the Swarm Mother's egg-fields, the Bloom
// Queen's mushroom forest, the Geode Choir's crystal spikes, the Pale Colossus's dead craters, the Lantern Stalker's jungle,
// the Starheart Engine's shards; the Centre's bone spires
json trailWorldForce(int k);

} // namespace dq
