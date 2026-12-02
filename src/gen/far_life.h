// gen/far_life.h — a rolled world's own land and life (stream 7), from its record (gen/planet_record.h) and the far life
// table (data/space/far_life.json, tools/port/far_life.py), all by the world's seed, nothing stored:
//   its colours: a ground family (its sward, moss, fungal sward, crust) and a plant family by its kind of world, its sands;
//     the home world's Nether and End tiles never stand on it (they become the world's own ground);
//   its plants: a few of its kind's species (more kinds and thicker the higher its flora level), trees in woods, each in its
//     family, a sub-type's leaning on top (a jungle's trees, a flower world's blooms);
//   its decor: the rock kit's densities for its kind, in the rock it is made of, crystals in its family;
//   its creatures: a roster by its kind's ecosystem (grazers, small kinds, giants, hunters, crawlers, fliers, swimmers when
//     it has a sea, cave kinds, drifters, rooted ones), each a home animal's body we animate (anatomy, joints, a face shaped
//     in 3D) with its own pictures turned to the world's palettes, the kit's parts on its back and head, its size and its
//     health and bite by size class and the world's danger tier; registered as creature kinds ("far_<world>_<n>") the
//     first time anything asks for one (sim/creature.cpp, sim/creature_rig.cpp), on host and guest alike;
//   its boss: any world may have one or not, by its seed (the owner's rule), a great one of the kit's boss tier sleeping at
//     its lair (a ring of spires some way from where you come down) till someone comes into its circle;
//   its weather: storms by the reference's timings (calm worlds wait 900-2,400 s between 120-180 s storms, stormy ones
//     120-620 s between 150-320 s, a 25 s warning) and its hazard events (sim/far_hazards.cpp).
// The landing site (where the ship sets you down): gen/planet_gen.cpp's landingSpot (flat, open, out of any crevasse).
#pragma once
#include "gen/planet_record.h"

namespace dq {

const json& farLifeTable();   // data/space/far_life.json
// a rolled world's own: its grounds swapped in, its flora, decor and lair on its land, its roster and boss on its card
// ("life", "farLife"); called by rollPlanet for every rolled world
void farLifeApply(PlanetRecord& R, const PlanetAddress& a);
// tests only: records rolled with it off are the planet records as the generation core made them (tools/test_galaxy.cpp
// checks the near stars against what they were before the galaxy that way); on by default
void setFarLifeEnabled(bool on);
// while one lives, records rolled on this thread have no far life (a far world an older save set foot on before it: its land
// kept whole as it was made then)
struct NoFarLife { NoFarLife(); ~NoFarLife(); NoFarLife(const NoFarLife&) = delete; NoFarLife& operator=(const NoFarLife&) = delete; };

// a species of a far world ("far_<world key>_<n>", "far_<world key>_boss"): its creature kind (mobs.json form) and its
// model (models.json form); false: no such species (no such world, or its roster has no such)
bool farSpeciesJson(const std::string& key, i32 worldSeed, json& mob, json& model);
// the same, put in the registry (reg().mobs, reg().models) if it isn't there yet; true when it's there. Main thread only.
bool ensureFarSpecies(const std::string& key);
// the seed the far species are made against (the open world's; gen/space_systems.cpp setGalaxySeed sets it too)
void setFarLifeSeed(i32 seed);
i32 farLifeSeed();
bool isFarSpeciesKey(const std::string& key);

// a rolled world's storm now: how hard (0..1), its kind (1 dust, 2 snow, 3 lightning; 0 none), and the warning before it
// (seconds till it comes, 0 when none is coming within the warning)
float farStorm(const PlanetRecord& R, i64 day, double time, int& kind, float* warnIn = nullptr);
int farStormKind(const PlanetRecord& R);

}  // namespace dq
