// assets/creature_lowpoly_small.h — the pieces the small animals' shapers share (assets/creature_lowpoly_small.cpp:
// birds, bees and bats; _sea.cpp: fish, squid and jellyfish, the turtle, the aerwhale; _crawl.cpp: snakes, the stone
// mite, spiders, scorpions, the lobster, the frog). Internal to those files. Sizes in model pixels, in a part's own
// space, models facing -z (see creature_lowpoly_build.h).
#pragma once
#include "assets/creature_lowpoly_build.h"

namespace dq::lpc::sm {

// the species a model is shaped as: its packBase, else its key (a variant shapes as its base)
std::string kindOf(const Build& B);
// where a point of the part's box lies across face f's picture, and that picture's colour there
vec2 stOf(const Part& P, int f, vec3 p);
u32 colAt(const Part& P, int f, vec3 p);
// a loft along an axis through these keys, its long edges bevelled this far
Loft loftOf(int axis, std::vector<Key> keys, float bevU, float bevV, float round = 1);
// the same profile run from the other end (a left fin from a right one: its box runs the other way along x)
std::vector<Key> flipped(std::vector<Key> K);
// a profile's cross-section at t (straight between the keys, as the builder runs them)
Key keyAt(const std::vector<Key>& K, float t);

// sculpted pieces in one colour:
// a thin limb through points, its radius running from r0 to r1 (legs, feelers, toes, fangs)
void limb(Part& P, const std::vector<vec3>& pts, float r0, float r1, u32 col, int sides = 4);
// a flat leaf from root to tip, widest (half width w) a fraction `at` along, lying across the plane with normal n
// (a feather, a fin ray, a web between toes, a moth's feeler)
void leaf(Part& P, vec3 root, vec3 tip, vec3 n, float w, float thick, u32 col, float at = 0.45f);
// a bird's foot: toes from the ankle out to each tip
void toes(Part& P, vec3 from, const std::vector<vec3>& tips, float r, u32 col);

// a species on its rig: a model of the name on another rig (one imported on this computer, data/local_models) is not it,
// and keeps its own look in both looks
// babyHead / babyLegs: a baby's own proportions (Species): its head this much bigger, its legs this much shorter
inline Species on(const char* rig, const char* name, size_t budget, void (*shape)(Build&), float babyHead = 0, float babyLegs = 1) {
  Species s{name, budget, shape}; s.rig = rig;
  if (babyHead > 0) { s.babyHead = babyHead; s.babyLegs = babyLegs; }
  return s;
}
// a look's own trappings ("v_" parts: moss, barnacles, crystals, an egg sac...), each set on the shaped surface of the
// part it grows from (assets/creature_lowpoly_trappings.cpp): call after that part is shaped
void shapeTrappings(Build& B, bool onlyBands = false);   // (onlyBands: a ring or band round a body only, after any species)

// the species of each file (all listed by smallSpecies, creature_lowpoly_build.h)
void birdSpecies(std::vector<Species>& out);
void seaSpecies(std::vector<Species>& out);
void crawlSpecies(std::vector<Species>& out);

} // namespace dq::lpc::sm
