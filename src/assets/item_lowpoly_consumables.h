// assets/item_lowpoly_consumables.h — the foods, potions, spawn eggs, drinks and stews in the low-poly look (internal to
// assets/item_lowpoly_consumables*.cpp; see item_lowpoly.h). Each is built on its own picture (the pack's sprite when
// there is one, else ours) in planes like the low-poly tools, by the family tools/port/items_lowpoly_consumables.py gives
// it in data/items.json ("consumableShape": {"family": ...}):
//   round    turned on its own axis, each station as wide as the picture is there (an apple, a tomato, an onion); what
//            the body leaves of the picture (a stem, a leaf, a sprout) a small piece of its own
//   long     the same along the picture's long axis, its middle following the picture's (a carrot, a fish, a loaf, a banana)
//   slab     a thick piece of the picture's outline, flat faced, chamfered all round (a steak, a pie, a cookie)
//   gem      a cut stone of the picture's outline, bevelled down to a sharp rim (a shard)
//   cluster  balls where the picture's blobs are (berries, cherries, beans), stems and leaves as pieces
//   egg      a spawn egg: turned, its spots or its creature painted on from the picture
//   bottle   a potion, a bottle: clear glass turned on the picture's rows, the liquid inside in its own colour (glowing when
//            the potion is enchanted: voxel.glsl), a cork painted from the picture
//   bowl     a stew, a soup: a turned bowl, its contents' surface painted from the picture's
//   bucket   a filled bucket: tapered, banded, a handle over it, its contents at the brim
//   mug      a tankard: turned staves, a handle, a head of foam
// Every plane is painted from the picture texel for texel where it lies over it (the glass and a liquid excepted).
// A bite ("eat<n>:<item>", the eating frames) is cut from the finished model: what it reaches pressed back into the food,
// those planes its paler inside.
#pragma once
#include "assets/item_lowpoly_kit.h"
#include "assets/tileset.h"
#include "core/registry.h"

namespace dq::lpc {

using namespace lpi;

// the picture's pixels, in model space (x, y in -0.5..0.5, y up); m: those still to be built
struct Shape {
  int R = 16;
  float px = 1.f / 16;
  std::vector<u8> m;
  std::vector<u32> raw;
  std::vector<u8> outline;   // R*R: 1 = the picture's dark outline (dark, and reached from outside it through dark)
  vec2 at(int i, int j) const { return vec2((i + 0.5f) * px - 0.5f, 0.5f - (j + 0.5f) * px); }
  bool on(int i, int j) const { return i >= 0 && j >= 0 && i < R && j < R && m[(size_t)j * R + i]; }
  u32 col(int i, int j) const { return raw[(size_t)j * R + i]; }
  int count() const { int n = 0; for (u8 v : m) n += v ? 1 : 0; return n; }
  bool bounds(vec2& lo, vec2& hi) const;   // its pixels' extent (their corners)
};
Shape shapeOf(const SpriteInfo& I);
// the picture filled from its own colours under its outline only: its dark details inside (an egg's face, a spot, a band of
// nori) kept, where the shared fill takes every dark pixel for outline
void refill(SpriteInfo& I, const Shape& S);

// a colour's hue (degrees), saturation and value (0..1)
struct Hsv { float h, s, v; };
Hsv hsvOf(u32 c);
bool leafy(u32 c);   // a leaf's or a stalk's green
bool stalky(u32 c);  // a stem's brown

// a body along an axis over the picture: stations along e, each as wide as the picture is across there (the run of its
// pixels the last station's touches), its middle where the picture's is; a section round it (or a slab's chamfered one)
struct Body {
  vec2 e{0, 1};
  int stations = 8, sides = 8;
  float depth = 1, depthMax = 1;       // its depth (half) to its width (half), and at most
  bool slab = false; float chamfer = 0.4f;
  float tip0 = 0.6f, tip1 = 0.6f;      // its ends shrunk to this of their width (0: to a point)
  bool straight = false;               // turned on one straight axis (a vessel), its width each side of it
  const std::vector<u8>* only = nullptr;   // just these of the picture's pixels
  float phase = -1;                    // its sections' turn (< 0: a flat to the front)
};
// built into K (paint for its planes); the pixels it covered marked in covered; false: too little of the picture
bool body(Kit& K, Shape& S, const Body& b, int paint, std::vector<u8>* covered = nullptr);
// what's left of the picture after the bodies (each piece of minPix pixels or more): a stem or stalk round, a leaf flat
void parts(Kit& K, Shape& S, int paint, int minPix = 4);
// the principal axis of the shape's pixels (only: just those)
vec2 axisOf(const Shape& S, const std::vector<u8>* only = nullptr);
// the convex hull, counter-clockwise, thinned to at most n points
std::vector<vec2> hull(std::vector<vec2> P, size_t n);

// the item being built
struct Item {
  Kit& K;
  Shape& S;
  const SpriteInfo& I;
  const ItemDef* def;
  const json& shape;   // its "consumableShape"
  std::string key;
  Kit::Finish fin;
  float num(const char* k, float d) const { return shape.is_object() && shape.contains(k) && shape[k].is_number() ? shape[k].get<float>() : d; }
  bool flag(const char* k) const { return shape.is_object() && shape.contains(k) && shape[k].is_boolean() && shape[k].get<bool>(); }
  std::string str(const char* k) const { return shape.is_object() && shape.contains(k) && shape[k].is_string() ? shape[k].get<std::string>() : std::string(); }
};

bool buildFood(const std::string& family, Item& C);     // round, long, slab, gem, cluster, egg (item_lowpoly_consumables_food.cpp)
bool buildVessel(const std::string& family, Item& C);   // bottle, bowl, bucket, mug (item_lowpoly_consumables_vessels.cpp)

} // namespace dq::lpc
