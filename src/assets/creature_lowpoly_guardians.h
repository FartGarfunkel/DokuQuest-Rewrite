// assets/creature_lowpoly_guardians.h — the pieces the fragment guardians are sculpted from (assets/creature_lowpoly_
// guardians.cpp; their rigs and materials: tools/port/guardian_bodies.py). Internal to those files. Sizes in model pixels,
// in a part's own space (assets/creature_lowpoly_build.h), the model facing -z.
#pragma once
#include "assets/creature_lowpoly_kit.h"

namespace dq::lpc::gd {

// model pixels to a block of this creature (its materials laid a picture a block: Loft::tile)
float blockPx(const Build& B);
// a loft of a part's own box along axis a, its long edges bevelled bev across (px), rounded `round`, a picture a block
Loft loft(const Build& B, int a, std::vector<Key> keys, float bev, float round = 0.6f, float puff = 0);
// the same over a box of its own (lo..hi), painted where the part's box has its pictures
Loft loftIn(const Build& B, int a, vec3 lo, vec3 hi, std::vector<Key> keys, float bev, float round = 0.6f, float puff = 0);
// a horn, a tooth, a claw, a spike: root (radius r) to tip, bending `bend` px toward `side` on the way
void spike(Part& P, vec3 root, vec3 tip, float r, u32 col, int sides = 5, vec3 side = vec3(0), float bend = 0);
// a crystal: pointed at both ends along `ax` (its length len), r across, its tip end longer
void gem(Part& P, vec3 c, vec3 ax, float r, float len, u32 col, int sides = 6);
// a faceted lump (a boulder, an egg, a sac): its middle c, its radii; `lop` shapes it lopsided (0 even)
void lump(Part& P, vec3 c, vec3 rad, u32 col, int sides = 7, float lop = 0.f);
// a seam: a thin band laid along a path of points over a surface, `w` wide, `out` the way off the surface
void seam(Part& P, const std::vector<vec3>& pts, vec3 out, float w, u32 col, float thick = 0.3f);
// a ring round a limb (a glowing joint, a band): its middle, the limb's axis, its radius, its height
void band(Part& P, vec3 c, vec3 ax, float r, float h, u32 col, int sides = 8);
// a flat piece: an outline in order, its thickness, its colour (a brow, a lid, a petal's blade)
inline void slab(Part& P, const std::vector<vec3>& o, vec3 n, float thick, u32 col) { P.plate(o, n, thick, col); }

// each guardian's shaper (creature_lowpoly_guardians.cpp)
void shapeDuneMaw(Build& B);
void shapeHollowMother(Build& B);
void shapeForgeTitan(Build& B);
void shapeSwarmMother(Build& B);
void shapeBloomQueen(Build& B);
void shapeGeodeChoir(Build& B);
void shapePaleColossus(Build& B);
void shapeLanternStalker(Build& B);
void shapeStarheartEngine(Build& B);
void shapeRiftCrowned(Build& B);

} // namespace dq::lpc::gd
