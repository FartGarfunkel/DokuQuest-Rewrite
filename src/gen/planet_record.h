// gen/planet_record.h — a planet's record (docs/superpowers/specs/2026-12-01-procgen-design.md, step 2): everything a
// world is, rolled once from its address and kept in memory, never saved (only what players change is). Each roll draws
// from its own seed (common/seeds.h: Purpose::Biome, ::TerrainKind, ::Palette...), so a change to one table leaves every
// other roll as it was:
//   kind (a biome kind and its sub-type, weighted by the star's colour; the rare colour's own sub-type weights),
//   terrain kind (one of our ten, data/space/terrain_kinds.json; "rich": taller land), sea class and level, flora and life
//   levels (dead, low, mid, full), weather and storms, hazards, one swatch of every palette (data/space/palettes.json:
//   the world's plants, creatures and rocks agree in colour), resources by the study's rules (iron everywhere, the kind's
//   two groups by depth, the star's metal, the world's fuel, rarer finds where it's harder, one tier dominant), and a
//   difficulty that rises toward the galaxy's core.
// From it, the world's card (gen/space_bodies.h): its land for gen/planet_gen.cpp (the terrain kind's layers scaled by the
// biome, its ground by temperature and height bands, rock, caves, ores, sea) and its place (air, warmth, gravity, sky,
// life) from the biome's archetype (data/space/archetypes.json).
// Named worlds are hand-made: an override file (data/space/worlds/<key>.json) replaces the roll, and their land stays the
// card's own (data/space/bodies.json): Home, the Moon, Rust, Thane, Brimstone.
// Data: data/space/planet_kinds.json (the tables), terrain_kinds.json, palettes.json, worlds/.
#pragma once
#include "common/common.h"
#include "common/fs.h"
#include <map>
#include <string>
#include <vector>

namespace dq {

struct PlanetAddress {
  i32 worldSeed = 0;
  std::string key;               // "s3p1"; a home-system world's own key ("moon")
  std::string system = "home";   // "s3", "home"
  int systemIndex = -1, body = 0, moon = -1;
  std::string starClass = "amber";   // amber, red, green, blue, violet (data/space/planet_kinds.json starClasses)
  int ring = 0;                  // the near stars' ring (1..3; 0 the home system; -1 out in the open galaxy)
  double coreLy = 45000;         // light-years from the galaxy's core (the home system sits out on the rim)
  json force;                    // rolls forced by hand, for tests, sheets and a debug command: {"biome", "subType",
                                 // "terrain", "sea" (none low standard high ocean), "rich"}; every other roll as it falls
};
// the address of a world the game knows ("s3p1", "moon"); false: none
bool planetAddressOf(const std::string& key, i32 worldSeed, PlanetAddress& out);

struct PaletteChoice {
  std::string from;              // the palette kind it was picked from (a world may take its leaves from leaf_alien)
  int index = -1;                // in that kind's swatches
  std::string name;              // the swatch's (its picture's) name: what a save would keep
  std::vector<vec3> ramp;        // dark to light, 0..1
  int climateT = -1, climateH = -1;   // grass, foliage, leaf: the colour maps' bytes that give it
};

struct PlanetResource { std::string block; int from = 0, to = 255; double per = 1; int size = 4; int tier = 1; bool craterFloor = false; };

struct PlanetRecord {
  std::string key, source = "rolled";   // "rolled", or the override file's name
  u64 seed = 0;
  int version = 1;
  std::string starClass;
  std::string biome, subType, terrain;
  bool rich = false, rare = false;
  std::string sea = "none"; int seaLevel = -1; std::string fluid;
  int floraLevel = 0, lifeLevel = 0;       // 0 dead, 1 low, 2 mid, 3 full
  float floraDensity = 0, lifeDensity = 0;
  std::string weather, storms; float stormy = 0;
  std::vector<std::string> hazards;
  std::map<std::string, PaletteChoice> palette;   // every palette kind's pick
  std::vector<PlanetResource> resources; int dominantTier = 1;
  float difficulty = 0; int tier = 1;
  json land = json::object();   // the land for gen/planet_gen.cpp (a rolled world's; an override's is its card's own)
  json card = json::object();   // the rest of its card (air, gravity, temp, sky, life...): the biome's archetype, resolved
  json toJson() const;          // (for tests, sheets and the nav map's notes: never saved)
};

// a world's record: rolled from its address (or read from its override). Pure: the same address, the same record.
PlanetRecord rollPlanet(const PlanetAddress& a);
// the record of a world the game knows, made once and kept in memory (never saved); null: no such world
const PlanetRecord* planetRecord(const std::string& key, i32 worldSeed);
// the difficulty field: 0 out on the rim .. 1 at the core
float galaxyDifficulty(double coreLy);
const json& planetKinds();   // data/space/planet_kinds.json
const json& terrainKinds();  // data/space/terrain_kinds.json
const json& paletteKinds();  // data/space/palettes.json "kinds"

}  // namespace dq
