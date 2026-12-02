// assets/creature_lowpoly.h — rig creatures (data/models.json) in the low-poly look (Options -> Character Look,
// charLook() == 1), the look of the low-poly character body (assets/char_lowpoly.h). The same rig: the same parts,
// pivots, boxes (so the same hit boxes), the same animation (sim/creature_rig.cpp) and the same pictures (the resource
// pack's skin cut up per box, else our own tiles: render/creature_models creaturePartPics), but each part shaped like
// the animal instead of a box of voxels: big flat planes cut only where the shape bends, bevelled and tapered, painted
// texel for texel from the part's six face pictures (one small picture per part, each face at two texels a model pixel,
// the voxel creatures' own density), and a few sculpted pieces in one colour taken from those pictures (ears, horns,
// toes, a comb).
//
// The builder (assets/creature_lowpoly.cpp) is general; the shaping is per species (assets/creature_lowpoly_*.cpp:
// the farm animals first). A species shapes the parts it knows by name; a part it leaves alone (a look's own
// trappings: a bell, a ring, mud) keeps its voxel model in both looks, and so does every creature with no shaper yet.
// To shape another animal: write its shaper (a function from part names to lofts, tubes and plates, see
// assets/creature_lowpoly_build.h), list it with its triangle budget in lowPolySpecies(), and add it to the test
// (tools/test/lowpoly_animals_test.cpp).
#pragma once
#include "assets/char_lowpoly.h"
#include "sim/creature_rig.h"

namespace dq {

using CreaturePics = std::array<std::vector<u32>, 6>;
// a texel of a glowing part's picture (its rig part glows, as the voxel model's voxels do): this alpha, under 255 but
// solid, and assets/shaders/creature.glsl draws it unlit (full bright); every other texel is 255 (or 0: a hole)
constexpr u8 LOWPOLY_GLOW_TEXEL = 200;   // a part's face pictures (+x -x top bottom back front), 32 x 32 voxel colours, 0 clear; empty: none

struct LowPolyCreature {
  std::vector<LowPolyMesh> part;   // RigModel::parts order; part space = model pixels from the part's pivot (the rig's min/max x 16)
  std::vector<u8> shaped;          // 1: built here (an empty mesh: nothing to draw); 0: not shaped, the voxel part stands
  // a baby's proportions (its species' Species::babyHead / babyLegs; empty: a baby is the grown model, smaller): per
  // part, part space (blocks) -> part space, applied before the posed part matrix: the head bigger, the legs shorter,
  // the body lowered onto them so the feet stay on the ground (creatureBase still makes the whole baby small)
  std::vector<mat4> baby;
  size_t triangles() const { size_t n = 0; for (auto& m : part) n += m.tris(); return n; }
};

// The species a model is shaped as (its key, or its packBase for a variant): "" if none yet
std::string lowPolySpeciesOf(const RigModel& M);
// That species' triangle budget (every part built, the whole creature); 0: none
size_t lowPolyCreatureBudget(const RigModel& M);
// Is this model drawn low-poly in this look? (look 1 and a species that is shaped; look 0 is the voxel model, but for the
// species that have no voxel body worth the name: the fragment guardians, sculpted in every look)
bool lowPolyCreatureFor(const RigModel& M, int look);
// Build it (any thread, no GL). pics: per part, as creaturePartPics gives them; hidden: parts the skin puts away
// (never shaped). False: no shaper for it.
bool buildLowPolyCreature(const RigModel& M, const std::vector<CreaturePics>& pics, const std::vector<u8>& hidden, LowPolyCreature& out);
// a box of gear (a saddle bag, a chest, a horse's armour) in the low-poly look: size in model pixels, centred on the
// origin, bevelled, painted from its six pictures (like a part's; one picture on all six is fine)
void buildLowPolyBox(const CreaturePics& pics, vec3 sizePx, LowPolyMesh& out);

} // namespace dq
