// gen/asteroids.h — asteroid fields (stream 10; data/space/space_places.json "asteroids", tools/port/space_places_kit.py): the
// rocks of a field, the open-space reference's way: each kind of rock (common, fuel-rich, the large landmarks, the rare)
// gathered in clusters on its own grid at its own spacing, a cluster wherever a slow field noise (two octaves) sits in that
// kind's window, each rock's size its kind's scale over a rock's radius with a spread leaning to the small end; none within
// the reference's clear zone of a world. A field is a place the ship can go (sim/space_places.h puts it in its system: off
// one of the worlds, in that world's land frame), with a clear spot where the ship parks and a few rocks a short spacewalk
// from it. What a rock gives when it is mined, and how long the beam takes, are the reference's numbers on our things.
//
// Also here: the places' keys (an asteroid field "<star>af<n>", a derelict freighter "<star>dr"; the home system's star is
// "home"), which the galaxy, the system model and the ship read.
//
// Frame: a field's rocks are in blocks from its parking spot, along its world's land axes (x east, y up through its
// landing ground, z south): the frame the ship's free flight keeps a ship's place in when it is in space near a world.
#pragma once
#include "common/common.h"
#include "common/fs.h"
#include <string>
#include <vector>

namespace dq {

constexpr double SPACE_BLOCKS_PER_UNIT = 1538461.5384615385;   // one system unit in blocks: the stations' scale (sim/station_kind.h, 6.5e-7 units a block), free flight's too

// ---- the places' keys
struct SpacePlaceKey { std::string system; char kind = 0; int index = 0; };   // kind 'f' a field, 'd' a derelict
bool parseSpacePlace(const std::string& key, SpacePlaceKey& out);
bool isSpacePlaceKey(const std::string& key);
std::string spaceFieldKey(const std::string& system, int n);   // "homeaf0", "s3af1"
std::string derelictKey(const std::string& system);            // "homedr", "s3dr"

const json& spacePlacesData();   // data/space/space_places.json

// ---- the rocks
enum RockKind : u8 { RK_COMMON = 0, RK_FUEL, RK_LARGE, RK_RARE, RK_COUNT };
const char* rockKindName(int k);   // "common", "fuel", "large", "rare"

struct Rock {
  vec3 at{0};        // blocks from the field's parking spot (its world's land axes)
  float r = 5;       // its radius (blocks)
  u8 kind = RK_COMMON;
  u32 seed = 1;      // its shape and its paint
};

// what a field is made from (sim/space_places.h fills it: where its world lies, how big that world is)
struct FieldSpec {
  std::string key;
  u64 seed = 1;
  glm::dvec3 centre{0};     // its parking spot, blocks in its world's land frame
  double worldRadius = 0;   // its world's radius (blocks): no rocks within it plus the clear zone
  bool fuelRich = false;    // a field leaning to fuel rocks
  int rares = 0;            // 0 none, 1 some, 2 lots (the system's roll)
};
// every rock of the field, nearest the parking spot first (cut to the data's drawMost); the same spec, the same rocks
std::vector<Rock> fieldRocks(const FieldSpec& f);
// its clusters: each kind's on its own grid at its spacing, where the field noise sits in its window (a kind, its middle in
// the field's frame: blocks from the parking spot)
struct RockCluster { int kind = 0; glm::dvec3 at{0}; ivec3 cell{0}; int count = 0; u64 seed = 0; };
std::vector<RockCluster> fieldClusters(const FieldSpec& f);

// a rock's numbers: its health, whether a beam mines it (the landmarks don't), seconds of a tool of this speed's beam
float rockHealth(int kind);
bool rockMineable(int kind);
float rockBeamSeconds(int kind, float toolSpeed);
// what it gives when it breaks (the same rock, the same things): items, and the trade goods' kinds to make into goods
// (data/space/market.json, picked by the game: "minerals", "exotics")
struct RockYield { std::vector<std::pair<std::string, int>> items; std::vector<std::string> goods; bool locator = false; };
RockYield rockYield(const Rock& r);

// its look: the Base pack's pictures a facet of it shows (its body's and its ore's), a facet's share that shows ore, and
// the colour it falls back to without the pack
struct RockLook { std::vector<std::string> body, vein; float veins = 0; u32 col = 0x6d89ab; };
const RockLook& rockLook(int kind);
// a rock's facets (low-poly: a faceted ball pushed in and out by its seed, squashed its own way): triangles, each corner's
// place (blocks, about the rock's middle) and the facet's picture index (0..body-1 its body's, body.. its ore's)
struct RockTri { vec3 p[3]; u8 pic = 0; bool vein = false; };
std::vector<RockTri> rockFacets(const Rock& r, int detail = 1);   // detail 0: 20 facets (far), 1: 80

} // namespace dq
