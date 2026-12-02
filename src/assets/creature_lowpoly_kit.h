// assets/creature_lowpoly_kit.h — the shapes the four-legged animals share (assets/creature_lowpoly_kit.cpp), used by the
// farm animals (creature_lowpoly_farm.cpp) and the rest (creature_lowpoly_quads.cpp): a body, a head, legs that grow out
// of the body and stand on hooves or paws, and any other piece shaped from its box by what it is (a horn, an ear, a
// tail, a mane, a saddle, a bell, a band, a patch of mud...), so every part of every look comes out in the one style.
#pragma once
#include "assets/creature_lowpoly_build.h"

namespace dq::lpc {

// the part's picture colour at a point of its box, on face f
u32 colAt(const Part& P, int f, vec3 p);
// a flat flap (an ear) through root -> mid -> tip, its width lying along w
void flap(Part& P, vec3 root, vec3 mid, vec3 tip, vec3 w, float wRoot, float wMid, float thick, u32 col);

// any piece from its box: along its longest side (axis: or this one), its long edges bevelled (bev: a fraction of its
// width), rounded at both ends, or (tip >= 0) running from its root (the end at its pivot) to its far end scaled tip
// (a point: 0.2; a bell's flared mouth: 1.3), bending curve px across (u, v) on the way
struct Gen {
  float bev = 0.28f, round = 0.85f, tip = -1, ends = 0.88f, puff = 0, mid = 1;
  vec2 curve{0};
  int axis = -1;
  bool openFront = false;   // no end over its front (a hood)
};
void generic(Part& P, const Gen& g = Gen());
// an ear: shaped as generic, its root reaching down into the head it stands on (the head is rounded under it: an ear left
// on the old square head's top floated over it)
void ear(Part& P, const Gen& g = Gen());
// any piece that stands out of the part it grows from (a horn, a tusk, an antler, a wing, a beard): shaped as generic, its
// root sunk into that part the same way (its square root face had stood on the part's rounded surface, a gap round it)
void rooted(Part& P, const Gen& g = Gen());
void decal(Part& P);   // a thin piece: a flat rounded slab in its colour (an eye, a blaze, a patch of mud)

// a barrel of a body along z: chest (its front end) and rump scaled down, the belly hanging lower in the middle, the back
// narrower than the belly
struct BodyStyle { float bev = 0.26f, round = 0.8f, chest = 0.84f, rump = 0.8f, belly = 0.3f, puff = 0.3f, wTop = 1, wBot = 0.94f, rumpDome = 0.5f; };
void body(Part& P, const BodyStyle& s);
// a head along z, its face (the front) a clean plane for its picture, narrower toward the neck
// taper: how far back from the front the head narrows to its front (a muzzle: a deer's half its head); drop: the front let
// down that much of the head's height (the forehead sloping down to the nose)
struct HeadStyle { float bev = 0.16f, front = 0.97f, back = 0.88f, jowl = 1.0f, muzzle = 1.0f, taper = 0.15f, drop = 0.f; };
void head(Part& P, const HeadStyle& s);

// legs: a thigh grows out of the body (rise px up into it, wider front to back there, tucked in at the sides), narrows to
// the knee; the lowest segment narrows to the ankle and stands on a foot
enum class Foot { Hoof, Paw, Pad, Plain };
// bend: how far the joint stands off (a fraction of the segment): a hind leg's hock behind, a front knee forward (0.75 as far)
struct LegStyle { float top = 1, knee = 0.8f, ankle = 0.72f, foot = 0.9f, footT = 0.14f, bev = 0.25f, flare = 1.2f; Foot kind = Foot::Hoof; float bend = 0.2f; };
void thigh(Part& P, const LegStyle& s, float rise);   // the upper half of a leg with a knee
void lowerLeg(Part& P, const LegStyle& s, float rise); // a whole leg (rise > 0: it grows out of the body too) or a shin (rise 0)
Loft thighLoft(const Part& P, const LegStyle& s, float rise);      // (the same, as lofts)
Loft lowerLegLoft(const Part& P, const LegStyle& s, float rise);
// a look's bands round the legs (v_band...), hugging the legs as this style shapes them (call before shapeRest)
void fitBands(Build& B, const LegStyle& s, float rise);
// how far a leg's top grows up into the body (model px): about half the body's lower half
float legRise(const RigModel& M);

void udder(Part& P);
// a look's coat, fluff or fringe: a puffy rounded shell over its box
bool isCoat(const RigPart& p);
void coat(Part& P);
// a look's horns or antlers that double the head's own: dropped (shaped as nothing)
bool doubledHorn(const RigModel& M, const std::string& name);
void dropDoubles(Build& B);
// every part not shaped yet, by what it is (call last)
void shapeRest(Build& B);
// a kit creature (RigModel::lowPolyAs, tools/port/home_beasts.py and planet_life.py) after its plan's shaper
// (assets/creature_lowpoly_home.cpp): its own "f_" pieces (a bill, horns, a cap, fins...), its trappings, then anything
// left, by what it is: none of it stays a box of voxels
void shapeFeatures(Build& B);
void finishKitCreature(Build& B);

// the farm shapers (creature_lowpoly_farm.cpp), for the looks built on a pig or a cow (a flying pig, a flying cow)
void shapePig(Build& B);
void shapeCow(Build& B);

} // namespace dq::lpc
