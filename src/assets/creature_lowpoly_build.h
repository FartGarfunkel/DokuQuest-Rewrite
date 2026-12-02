// assets/creature_lowpoly_build.h — the pieces a species' low-poly shaper builds its parts from (assets/creature_lowpoly.h).
// Internal to assets/creature_lowpoly*.cpp. All sizes in model pixels (1/16 block), in the part's own space (the rig
// part's box is min..max x 16 about its pivot), models facing -z.
//
//   loft  the part's box, bevelled along its long edges and shaped by a profile of cross-sections along one axis (a
//         barrel of a body, a tapering leg with a hoof, a muzzle), its planes painted from the part's own six pictures
//         exactly where the box's faces have them; its ends capped flat or domed out.
//   tube  rings joined by straight sides, in one colour a segment (horns, a curly tail, toes, teats, a flat flap of an
//         ear when its rings are wide and thin)
//   plate an outline (a few points round a flat shape, in order) given a thickness, in one colour (a comb)
#pragma once
#include "assets/creature_lowpoly.h"
#include <functional>

namespace dq::lpc {

// one cross-section of a loft at t along its axis: scaled (su, sv) about the box's middle line and moved (ou, ov); the
// half toward +v this much wider (wTop) or narrower at its edge, the half toward -v by wBot (a back narrower than the
// belly, a beak's top). Straight between keys; before the first and after the last, as those.
struct Key { float t, su = 1, sv = 1, ou = 0, ov = 0, wTop = 1, wBot = 1; };
struct Loft {
  int axis = 2;                 // the axis the keys run along: 0 x, 1 y, 2 z. The cross axes (u, v): z->(x, y), y->(x, z), x->(z, y)
  std::vector<Key> keys;
  float bevU = 0, bevV = 0;     // the long edges cut in this far across u and across v (0: a square edge)
  float round = 0;              // 0: one flat bevel at 45 degrees; 1: two facets, near a quarter circle
  float dome[2] = {0, 0};       // the end caps' middles pushed out this far (the end at the axis' low side, then high)
  float puff = 0;               // the middle of each long face pushed out this far (a crease down it: rounder, woolly)
  bool cap[2] = {true, true};   // close the ends
  bool ownBox = false; vec3 mn{0}, mx{0};   // a box of its own instead of the part's (its pictures stretched onto it)
  bool keepPicture = false;     // with ownBox: painted where the part's box has its pictures, not stretched (a cube's slab)
  // see-through (the part's first loft sets it for its whole picture): 0 solid (clear texels take the part's colour);
  // 1 cut where its pictures are clear (a cobweb); 2 a membrane: only its edge and its veins (texels well off the
  // picture's own tone) kept, clear between (an insect's wing)
  int sheer = 0;
  // the part's pictures laid on its faces again and again, one whole picture every `tile` model pixels (0: each face's
  // picture stretched once over it): a great creature in its material at the pack's own density (a picture a block), not
  // one picture blown up over a face as big as a house. The part's first loft decides (its picture is kept whole then).
  float tile = 0;
};
// a ring of a tube: its centre, the way its width lies (w, any length), half its width and half its thickness, the colour
// of the segment from it to the next
struct Ring { vec3 c; vec3 w; float rw, rt; u32 col = 0; };

class Build;
class Part {
public:
  Part(Build& b, int index);
  const RigPart& rig() const;
  int index() const { return idx; }
  vec3 mn, mx;                  // the part's box
  float side() const;           // +1 the right of the creature (+x), -1 the left: which way "out" is
  // its pictures: face f (0 +x, 1 -x, 2 top, 3 bottom, 4 back +z, 5 front -z) at (s, t) 0..1 across and down it
  u32 colour(int f, float s, float t) const;
  u32 texel(int f, float s, float t) const;   // the same, but 0 where the picture is clear (or it has none)
  u32 mean() const;             // the mean of all its pictures (a voxel list's commonest colour)
  void loft(const Loft& L);
  void tube(const std::vector<Ring>& rings, int sides, bool capStart = true, bool capEnd = true);
  void plate(const std::vector<vec3>& outline, vec3 normal, float thick, u32 col);
  void flat(const vec3 q[4], u32 col, vec3 hint, int shade = 3);
  // how far along d (any length: in its units) a ray from p first meets the planes built on this part so far; -1: none
  // (to set a piece on a shaped surface: moss on a shell, a crest on a head)
  float hit(vec3 p, vec3 d) const;
private:
  Build& B; int idx;
  friend class Build;
};

// the creature being built: its parts by name (null if it has none, or the skin puts it away)
class Build {
public:
  Build(const RigModel& M, const std::vector<CreaturePics>& pics, const std::vector<u8>& hidden, LowPolyCreature& out);
  ~Build();
  const RigModel& M;
  Part* part(const std::string& name);
  // shape every part whose name passes (a family of parts: every leg), each with fn
  void each(const std::function<bool(const RigPart&)>& which, const std::function<void(Part&)>& fn);
  u32 meanOf(const std::string& name, u32 fallback) const;   // a part's mean colour (it may be hidden or absent)
  bool isShaped(int part) const;                              // shaped already (part() was called for it)
  float calm = 0;   // each part's picture eased this far toward its mean colour (a busy pattern calmed); set before shaping
  struct Impl; std::unique_ptr<Impl> I;
};

// a joint (assets/creature_lowpoly_kit.cpp): a rounded piece filling the box lo..hi (part space, model pixels; it may
// reach out of the part's own box into the part it joins), painted from the part's picture where its box has it (its
// nearest edge beyond): what joins a limb to the body it grows from where their boxes only meet at an edge or a corner
// (a frog's haunch, a flipper's root, a block-footed walker's hip)
void joint(Part& P, vec3 lo, vec3 hi);

// colour helpers
u32 shadeCol(u32 c, float k);                // darker (k < 1) or lighter
u32 mixCol(u32 a, u32 b, float k);
inline u32 rgbCol(int r, int g, int b) { return voxRGBA(r, g, b); }
inline u32 glowCol(u32 c) { return (c & 0xFFFFFFu) | (u32)VOXEL_GLOW << 24; }   // a sculpted piece in this colour glows (unlit)

// A species: its name (a model key; variants find it by packBase), its triangle budget, its shaper; prefix: also every
// model keyed "<name>_..." (looks that are models of their own: horse_black, cat_black); babyHead / babyLegs: a baby's
// head this much bigger and its legs this much shorter (0: a baby is the grown model, smaller: LowPolyCreature::baby)
// rig: only models of this rig (null: any; an imported body of another rig keeps its voxels)
// baby: a baby's proportions of its own (per part, as LowPolyCreature::baby; for a rig babyHead / babyLegs do not fit: a dragon)
// always: drawn low-poly in the voxel look too (a body that was only ever sculpted: the fragment guardians; set positionally, 9th)
// anyOfRig: every model of its rig that no other species shapes (the creature import's: creature_lowpoly_import.cpp; set by name)
struct Species { const char* name; size_t budget; void (*shape)(Build&); bool prefix = false; float babyHead = 0, babyLegs = 0; const char* rig = nullptr;
                 void (*baby)(const RigModel&, std::vector<mat4>&) = nullptr; bool always = false; bool anyOfRig = false; };
// a baby's proportions over the grown rig: the head `head` times bigger, the root legs it stands on `legs` as long, the body
// lowered onto them (assets/creature_lowpoly.cpp; a species' own baby can start from it)
void babyTransforms(const RigModel& M, float head, float legs, std::vector<mat4>& out);
void farmSpecies(std::vector<Species>& out);   // assets/creature_lowpoly_farm.cpp: pig, cow, sheep, chicken
void quadSpecies(std::vector<Species>& out);   // assets/creature_lowpoly_quads.cpp: every other four-legged animal
void dragonSpecies(std::vector<Species>& out); // assets/creature_lowpoly_dragons.cpp: the dragons and drakes of every element
void smallSpecies(std::vector<Species>& out);  // assets/creature_lowpoly_small*.cpp, _sea.cpp, _crawl.cpp: birds, fish, squid, snakes, insects, bats, turtle, frog, spiders, aerwhale
void guardianSpecies(std::vector<Species>& out); // assets/creature_lowpoly_guardians*.cpp: the fragment guardians, the Rift-Crowned
void importSpecies(std::vector<Species>& out);  // assets/creature_lowpoly_import.cpp: the creature import's (rig "beast", "geo"), from their cubed parts
// the import's voxel parts' six pictures, what its voxels show on each side (a voxel list has no pictures of its own)
void importPictures(const RigModel& M, std::vector<CreaturePics>& pics);
void monsterSpecies(std::vector<Species>& out); // assets/creature_lowpoly_monsters.cpp, _spirits.cpp, _fuse.cpp, _wither.cpp, _bipeds.cpp: slimes, the ghast, shulker, end crystal, wisps, zephyr, wraiths, fuselings, the wither, golems and the other two-legged ones

} // namespace dq::lpc
