// assets/creature_lowpoly_monsters.h — the pieces the monsters' low-poly shapers share (assets/creature_lowpoly_monsters.cpp:
// slimes, the ghast, the zephyr, the shulker, the end crystal, wisps, whirlwinds and the skull; _spirits.cpp: wraiths,
// the ghost, the pumpkin creature, the aechor plant; _fuse.cpp: every fuseling; _wither.cpp: the wither and its storm;
// _bipeds.cpp: the two-legged ones of a shape of their own).
// Internal to those files. Sizes in model pixels, in a part's own space, models facing -z (see creature_lowpoly_build.h).
#pragma once
#include "assets/creature_lowpoly_small.h"

namespace dq::lpc::mon {

inline vec3 half(const Part& P) { return (P.mx - P.mn) * 0.5f; }
inline vec3 mid(const Part& P) { return (P.mn + P.mx) * 0.5f; }
inline bool starts(const std::string& s, const char* p) { return s.rfind(p, 0) == 0; }
// the axis a box is longest along (near ties: upright, then front to back), and the one it is thinnest along
int longAxis(vec3 n);
int thinAxis(vec3 n);
// the part's pictures' colours: the darkest, the lightest, the most vivid (a face's eyes, a glint, a glowing core);
// face: only that face's picture (-1: all six)
u32 darkest(const Part& P, int face = -1);
u32 lightest(const Part& P, int face = -1);
u32 vividest(const Part& P, int face = -1);

// a rounded lump of the part's box (or a box of its own) along an axis: its long edges bevelled `bev` of each half-size
// across, `round` (0 one facet, 1 two), its ends `ends` of the middle's size and domed out `dome` of the half-length
// (flat[e]: that end a flat plane, its picture whole: a face), the middle of each long face pushed out `puff` px
struct Lump {
  int axis = -1;                 // -1: its longest
  float bev = 0.4f, round = 1, ends = 0.9f, dome = 0.12f, puff = 0;
  bool flat[2] = {false, false};
  float wTop = 1, wBot = 1;      // the +v half / the -v half this much wider (a skull's narrower jaw)
};
Loft lumpLoft(const Part& P, const Lump& s);
void lump(Part& P, const Lump& s = Lump());
// a face-front head or body along z: its front a flat plane carrying the face picture whole, its edges bevelled and
// rounded back to a domed back
void faceLump(Part& P, float bev = 0.35f, float back = 0.9f, float dome = 0.6f, float puff = 0);
// a thin piece lying on a surface (an eye, a mouth, a slit, a crack, a stone of a face): a tile of its own picture,
// lightly bevelled, reaching `sink` px back into what it lies on along its thin axis (away from `out`, the way it faces);
// sheer: cut where its picture is clear (glowing slits)
void tile(Part& P, vec3 out, float sink, int sheer = 0);
// a flat cut-out of its picture across its thin axis (a vine curtain, a leafy sprig), waving `wave` px as it goes
void sheet(Part& P, float wave = 0);
// blades of grass or leaves fanning up out of the box's foot along its long axis, in its picture's colours (a tuft, a
// dead bush, a sprig of flowers: bloom = the tips a flower's colour)
void blades(Part& P, int n, bool bloom = false);
// a pointed spike from its root (the end at its pivot) out to a point
void spike(Part& P, float tip = 0.12f);
// a look's own growths ("v_": moss, stones, mud, snow, ore, crystals of ice, thorns, cactus spines, reeds, ferns, flowers,
// mushrooms on their stalks, a hanging strip of kelp, a vine, a tear, a rag), each set on the shaped surface of the part
// it grows from wherever on it (a side as well as a top: cast in along the way it faces out), in its picture's colours
// (glowing ones glowing), a crest standing up out of a crown. Call last.
void growths(Build& B);

// the species of each file (all listed by monsterSpecies, creature_lowpoly_build.h)
void spiritSpecies(std::vector<Species>& out);
void fuseSpecies(std::vector<Species>& out);
void witherSpecies(std::vector<Species>& out);
void bipedSpecies(std::vector<Species>& out);   // (_bipeds.cpp: the golems, the enderman, the witch, the raiders...)

} // namespace dq::lpc::mon
