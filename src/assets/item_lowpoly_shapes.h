// assets/item_lowpoly_shapes.h — what the low-poly tool and weapon builders share (internal to assets/item_lowpoly*.cpp):
// the item being built, and the pieces most of them are made of.
#pragma once
#include "assets/item_lowpoly_kit.h"
#include "assets/tileset.h"
#include "core/registry.h"

namespace dq::lpi {

struct Ctx {
  Kit& K;
  const SpriteInfo& I;
  const TileSet& ts;
  const std::string& base;   // the item (a mixed tool's: the one it is drawn as)
  const ItemDef* def;
  Kit::Finish fin;
  int tile(const std::string& n) const { auto it = ts.index.find(n == "white_wool" ? "wool" : n); return it == ts.index.end() ? 0 : it->second; }
};

constexpr int HAFT_GROUP = -100;   // the planes of a haft (haft()): what a loose head leaves off
std::vector<vec3> tangents(const std::vector<vec3>& p);
// a loft along points (each its own section; paints per segment), its frames following the path (across: in the plane
// square to ref)
void pathLoft(Kit& K, const std::vector<vec3>& p, const std::vector<std::vector<vec2>>& secs, const std::vector<int>& paints, bool cap0, bool cap1, vec3 ref = vec3(0, 0, 1));
// a haft along the diagonal (u -0.045 .. to): a butt, a grip wrapped between two binding rings, the shaft tapering
void haft(Kit& K, float to, float w = 0.09f, bool wood = false, float wrap0 = 0.1f, float wrap1 = 0.36f);
void sleeve(Kit& K, float u0, float u1, float r, int paint, float rd = 0, int sides = 6);          // a chamfered sleeve round the haft
void spike(Kit& K, vec3 a, vec3 b, float r, float rd, int paint, int sides = 4);                  // a point from a to b
// a closed loop round c in the plane of X, Y (radii rx, ry; straight: a stadium's straight sides' half length)
void loop(Kit& K, vec3 c, vec3 X, vec3 Y, float rx, float ry, int segs, float ra, float rd, int paint, int sides, float straight = 0);
void card(Kit& K, vec3 a, vec3 b, vec3 c, vec3 d, int paint);                                     // a thin piece seen from both sides
void woodAndHead(const SpriteInfo& I, vec3& wood, vec3& head);                                    // a picture's wooden and other colours

// an axe's blade off the haft at uc (sc: its size; side +1 / -1: which way it faces off the haft; thick: half thickness at the eye)
void axeBladeFor(Ctx& C, float uc, float sc, float side, float thick);
bool buildWeapon(const std::string& kind, Ctx& C);   // assets/item_lowpoly_weapons.cpp

} // namespace dq::lpi
