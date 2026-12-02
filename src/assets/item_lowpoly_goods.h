// assets/item_lowpoly_goods.h — the materials and goods in the low-poly look (internal to assets/item_lowpoly_goods*.cpp;
// the entry points are in item_lowpoly.h: goodsItemKey, buildGoodsItem). Every item that isn't a block, a tool, a weapon,
// armour, the space kit's or a food, potion, egg or drink: ingots, gems, ores, dusts, dyes, sticks, bones, books, hides,
// paper, keys, charms, gadgets, the pottery, the music discs...
//
// Each item has a shape family and its parameters in data/items.json ("lpGoods", tools/port/items_lowpoly_goods.py: from
// its name, its picture and a hand table), and its family's builder fits the shape to the item's own picture as the game
// has it (the pack's sprite when there is one, else ours) and paints it from that picture texel for texel, the planes cut
// where the shape bends:
//   relief   the picture's outline, traced and straightened, raised to a slab (bevelled), a pillow (rounded in rings), a
//            tent (ridged to its middle line: shards, stars, scales) or a thin sheet (paper, hides, cloth: curled or
//            waved); each piece of the picture its own (a crushed ore's lumps, a nugget's grains)
//   lathe    turned: the picture cut in slices across an axis, each slice a ring as wide as the picture is there (cut where
//            the profile bends): upright (a gem seen from the side, a vessel, a bucket, a heap of dust) or along the
//            picture's long line (sticks, bones, rods, horns, a frost shard)
//   ingot    a bar: a frustum along the picture's long line, chamfered; bricks the same, squarer
//   gem      a cut stone seen face on: a crown of facets to its table, a pavilion behind to the culet
//   book     two boards and the page block between, a rounded spine
//   disc     a music disc: turned, its grooves stepped, the label raised
//   dial     a compass or clock case: turned, a bezel, the crown and its loop (the live face lies on it)
//   pouch    a dye: its cloth square, cupped, the heap of dye on it
//   arrow    a shaft down its middle, the head and fletching a flat ridged plate
//   vehicle  a minecart, a boat, a ship, the carriage: the boxes it rides the world as, in planes painted from their tiles
//   pottery  the thrown pots, jugs, bowls, pans, crucibles, whorls (their profiles), and the molds (a clay block, the
//            pattern's cavity cut in its top), painted from the pack's clay and terracotta
#pragma once
#include "assets/item_lowpoly_kit.h"
#include "assets/tileset.h"
#include "core/registry.h"

namespace dq::lpg {

using namespace lpi;

// ------------------------------------------------------------------ the picture as shapes
struct Piece {
  int R = 16;
  std::vector<u8> m;                // R*R: this piece's texels (its holes filled)
  int n = 0;                        // texels
  vec2 lo{1e9f}, hi{-1e9f};         // model space box
  vec2 mid{0};                      // centroid (model space)
  vec2 axis{1, 0};                  // its long line (unit, model space)
  float len = 0, wid = 0;           // extent along / across that line (model units)
  float thick = 0;                  // its largest inner distance (model units): half its width at the widest
};
struct Shape {
  int R = 16;
  std::vector<u8> m;                // R*R: every opaque texel
  std::vector<Piece> pieces;        // biggest first
  vec2 lo{1e9f}, hi{-1e9f};
  bool empty() const { return pieces.empty(); }
};
// minPx: pieces smaller than this go (and specks under a twelfth of the biggest), unless they are all there is; holes:
// a hole of this many texels or more stays one (-1: a few texels, by the picture's size)
Shape shapeOf(const SpriteInfo& I, int minPx = 2, int holes = -1);
// the picture's colours spread over its clear texels and its rim's dark outline (as SpriteInfo::of does), but a dark
// texel inside it stays: only the rim's outline goes (a star chart's night, a book's dark cover, a clock's hands)
void refill(SpriteInfo& I, bool deep = true);   // deep: a dark texel just inside the rim's outline goes too
Piece pieceOfMask(int R, std::vector<u8> m, int keepHoles = 4);   // a piece of its own (holes under keepHoles texels filled)
// a piece's outline: traced round its texels' edges (through the edges' middles, so a staircase is a straight line),
// straightened to within tol texels, model space: the outer loop first (counter-clockwise), then its holes (clockwise),
// the inside always on a loop's left; at most maxPts points in all (the tolerance grows to fit)
using Loops = std::vector<std::vector<vec2>>;
Loops outlineOf(const Piece& p, float tol = 0.55f, int maxPts = 48);
float distToLoops(vec2 p, const Loops& L);
bool insideLoops(vec2 p, const Loops& L);
float polyArea(const std::vector<vec2>& poly);
// each point of a loop moved in along its corner's bisector till it lies d from the outline (or stops at the middle line)
std::vector<vec2> insetLoop(const std::vector<vec2>& P, const Loops& all, float d);
// a simple polygon cut in triangles (ear clipping; a degenerate one still closes): index triples
std::vector<std::array<int, 3>> triangulate(const std::vector<vec2>& poly);
std::vector<vec2> bridged(const Loops& L);   // an outer loop and its holes as one polygon (each hole joined by a seam)
std::vector<vec2> convexHull(std::vector<vec2> P, size_t maxPts = 12);

// ------------------------------------------------------------------ building
struct GCtx {
  Kit& K;
  const SpriteInfo& I;
  const TileSet& ts;
  const std::string& key;
  const ItemDef* def;
  const json& P;                    // its "lpGoods" parameters
  Kit::Finish fin;
  Shape S;
  std::string metal;                // a filled mold's metal ("mf:<mold>:<material>": its material)
  float num(const char* k, float d) const { return P.contains(k) && P[k].is_number() ? P[k].get<float>() : d; }
  std::string str(const char* k, const std::string& d = "") const { return P.contains(k) && P[k].is_string() ? P[k].get<std::string>() : d; }
  bool flag(const char* k) const { return P.contains(k) && P[k].is_boolean() && P[k].get<bool>(); }
  int tile(const std::string& n) const { auto it = ts.index.find(n); return it == ts.index.end() ? -1 : it->second; }
  // the usual paints: the picture lit on the faces, darker on the bevels, darkest on the walls
  int face() { return K.paint(pic(1.04f)); }
  int bevel() { return K.paint(pic(0.88f)); }
  int wall() { return K.paint(pic(0.76f)); }
};

// a profile for relief: rings in from the outline, each (inset as a share of the bevel, height as a share of the way from the
// edge's half thickness e to the face's t)
struct Ring { float in, up; };
struct ReliefSpec {
  float t = 0.06f, e = 0.02f, b = 0.04f;   // half thickness of the face, of the very edge, the bevel's width (model units)
  std::vector<Ring> rings{{1, 1}};
  float back = 1;                          // the back's depth as a share of the front's (a tent drawn flat behind: 0.4)
  int face = -1, bevel = -1, wall = -1;    // paints (-1: the usual)
  float tol = 0.55f; int maxPts = 48;
  float fine = 0;                          // the face cut into triangles no longer than this (a sheet that curls or folds: 0 = as few as can be)
};
// a piece (its outline and holes) raised as the spec says, in the picture's plane; z0: where its middle plane lies
void relief(GCtx& C, const Loops& L, const ReliefSpec& s, float z0 = 0);
// the profile names: "slab", "pillow", "tent", "thin", "dome"; size: the piece's thickness (thick) its spec scales to
ReliefSpec reliefSpec(const std::string& profile, float thick, const GCtx& C);

// a lathe: slices across an axis through the picture (upright: y; along: the piece's long line); each slice a ring of
// `sides` as wide as the piece is there, depth k times that; the profile straightened to tol texels; caps closed
struct LatheSpec {
  bool upright = true; int sides = 8; float depthK = 1; float tol = 0.6f; float phase = 0;
  bool tips = false;            // its ends drawn to points (a shard, a horn's tip)
  bool open = false; float wall = 0.04f, floor = 0.3f;   // open at the top (a bowl, a basket): its wall, its floor's height (a share)
  int maxStations = 14;
  int paint = -1, capPaint = -1;
};
bool lathe(GCtx& C, const Piece& p, const LatheSpec& s);

// the families (assets/item_lowpoly_goods_*.cpp); false: couldn't (the caller falls back to relief)
bool buildRelief(GCtx& C);       // "relief" (and the fallback)
bool buildLathe(GCtx& C);        // "lathe"
bool buildIngot(GCtx& C);        // "ingot"
bool buildGem(GCtx& C);          // "gem"
bool buildBook(GCtx& C);         // "book"
bool buildDisc(GCtx& C);         // "disc"
bool buildDial(GCtx& C);         // "dial"
bool buildPouch(GCtx& C);        // "pouch"
bool buildPottery(GCtx& C);      // "pottery"
bool buildBall(GCtx& C);         // "ball"
bool buildBox(GCtx& C);          // "box"
bool buildBucket(GCtx& C);       // "bucket"
bool buildHeap(GCtx& C);         // "heap"
bool buildArrow(GCtx& C);        // "arrow"
bool buildVehicle(GCtx& C);      // "vehicle": a minecart, a boat, a ship, the carriage: its own box model in planes

} // namespace dq::lpg
