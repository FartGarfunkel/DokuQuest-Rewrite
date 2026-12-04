// world/shapes.h — blocks that aren't full cubes (port of the original world/shapes.js plus the
// SHAPES model table of world/mesher.js and game/*.js).
//
// One function describes every non-cube block as a list of boxes in 1/16-block "pixels", and the
// same boxes drive drawing (render/mesher), collision (sim/physics) and the selection outline, so
// what you see is what you bump into. Shapes that join their neighbours (fences, walls, panes,
// stairs' corners, chorus stems, redstone dust, tripwire) look at them through a ShapeNb.
//
// Meta bits are exactly the original's (see the table at the top of shapes.cpp).
// No GL here: this is dqcore, the dedicated server uses it too.
#pragma once
#include "world/dirs.h"
#include "world/world.h"

namespace dq {

// What each block does in a redstone circuit (the original RS table, core/blocks.js)
enum class RsRole : u8 { None = 0, Wire, Torch, TorchOff, Block, Lever, Button, Plate, Repeater, Comparator, Observer, Lamp, Piston,
  Dispenser, Dropper, Hopper, Note, Tnt, Door, Trapdoor, Gate, Daylight, Target, PRail, DRail, Bell, Bulb, Hook };

// Pre-parsed per-block facts the mesher and the shapes need in hot loops (built from BlockDef.props).
struct BlockTraits {
  RsRole rs = RsRole::None;
  u8 cullGroup = 0;             // blocks of one group ("cullWith") hide the faces between them, as one does with itself
  bool cond = false;            // a full solid block that redstone can power (T_COND)
  u8 rail = 0;                  // 0 not a rail, 1 normal (10 shapes), 2 powered/detector/activator (6 shapes)
  u8 tint = 0;                  // climate tint: 0 none, 1 grass, 2 foliage
  u8 cloth = 0;                 // 1 flag, 2 banner, 3 bunting, 4 washing line, 5 shop sign
  u8 campfire = 0;              // 1 campfire, 2 soul campfire
  bool brazier = false;         // dungeon brazier: always-lit campfire_fire planes in the bowl
  bool branch = false, logLike = false;   // a tree branch (shape Branch) and what it grows from
  bool pickle = false, chorus = false, chorusFlower = false, tripwire = false, door = false, candle = false, cauldron = false, pot = false;
  bool lowpolyProp = false;   // drawn as a low-poly prop (assets/prop_lowpoly.h): its boxes are for standing on and picking only
  bool endRod = false, facingModel = false, lantern = false, bamboo = false, pile = false, backpack = false, hive = false;
  bool axis = false, hasFront = false, f6 = false, sideAll = false, selfCull = false, leaves = false;
  bool crop = false, dbl = false, altTile = false, hash = false, fire = false, flower = false, hangs = false, stackPlant = false;
  bool emitsParticles = false;  // fire, torches, portals, candles... (for the particles engine)
  int model = -1, modelHang = -1, modelOut = -1;   // index into modelShapes() (def.shape, its "_hang" and campfire "_out" variants)
  int upperTile = -1;           // doors (upper half), double plants (upper), alt tile
  int bodyTile = -1;            // stacked vines: the strand's body picture (<key>_plant) above/below the tip
  int bedTop = -1;              // the bed's top tile (for the folded blanket edge)
  int clothTex = -1;
  int f6t[6] = {-1, -1, -1, -1, -1, -1};   // frontV, front, back, backOn, top, side
  std::vector<u16> stageTiles;  // crops
};
void initBlockTraits();                 // after the registry is final; World's constructor calls it (cheap if done)
const BlockTraits& traits(BlockId id);

struct ShapeBox {
  float b[6] = {0, 0, 0, 16, 16, 16};   // x0 y0 z0 x1 y1 z1 in pixels
  int side = -1, end = -1, xt = -1;     // tile layers (-1 = the block's own side / top+bottom tiles)
  int zt = -1;                          // model boxes: the tile on the two z faces ("z"), like xt
  bool fit = false;                     // model boxes: the xt/zt faces show their whole picture (log ends)
  u8 grain = 0;                         // model boxes: the top and bottom picture's rows run along x (1) or z (2)
  int faces[6] = {-1, -1, -1, -1, -1, -1};   // per-face tiles (+x -x +y -y +z -z) when hasFaces
  bool hasFaces = false;
  bool nocol = false;                   // drawn but nothing to bump into
  bool link = false;                    // model boxes: a bar of a chain link (a hanging light's chain: the mesher hangs more above)
  bool spin = false;                    // a part that turns (the stonecutter's blade): left out of the world's mesh, a render layer turns it (the item keeps it)
  u8 only = 63;                         // faces drawn (bit per face)
  float tu = 0;                         // shape boxes: shift the picture across (with tv: down); uvT swaps its axes
  bool uvT = false;
  u8 kind = 0;                          // cloth sway: 0 none, 1 len, 2 depth, 3 pen, 4 rope, 5 hang
  u8 glow = 0;                          // light the part gives itself (lit torches on repeaters)
  float tv = 0, lift = 0;               // model: shift down the picture; cloth: lift (pixels)
  // model boxes turned (data/shapes.json "rot": {"axis", "angle", "origin", "then": {"axis", "angle"}}: a campfire's logs
  // leaned in to a teepee): drawn turned, each turn right-handed about its axis through the origin (pixels), in the box's
  // own frame before the facing's quarters (fq, kept by rotBox). Collision and aiming leave them out: a shape with them
  // gives a box of its own for that (only 0)
  u8 turnAx[2] = {0, 0};                // 1 x, 2 y, 3 z; 0 none
  float turnDeg[2] = {0, 0};
  float pivot[3] = {8, 0, 8};
  u8 fq = 0;
  ShapeBox() = default;
  ShapeBox(float x0, float y0, float z0, float x1, float y1, float z1) { b[0] = x0; b[1] = y0; b[2] = z0; b[3] = x1; b[4] = y1; b[5] = z1; }
};

// Neighbour access relative to the block being shaped.
struct ShapeNb {
  virtual ~ShapeNb() = default;
  virtual BlockId id(int dx, int dy, int dz) const = 0;
  virtual u8 meta(int dx, int dy, int dz) const = 0;
  virtual u8 carve(int dx, int dy, int dz) const { return 0; }   // chisel octant mask (0 where no carve channel exists)
  virtual bool at(ivec3& p) const { (void)p; return false; }      // where the block stands, when known (world blocks)
  virtual const World* world() const { return nullptr; }            // the world it stands in, when known (world blocks)
  // the neighbour is a whole cube as drawn, so a face against it is out of sight. The mesher's answer is stricter than
  // fullSolid: a chest, furnace or anvil drawn from its model, or a chest standing open, is solid but leaves its cell open
  virtual bool fills(int dx, int dy, int dz) const;
};
struct WorldShapeNb : ShapeNb {
  const World& w; int x, y, z;
  WorldShapeNb(const World& w, int x, int y, int z) : w(w), x(x), y(y), z(z) {}
  BlockId id(int dx, int dy, int dz) const override { return w.getBlock(x + dx, y + dy, z + dz); }
  u8 meta(int dx, int dy, int dz) const override { return w.getMeta(x + dx, y + dy, z + dz); }
  u8 carve(int dx, int dy, int dz) const override { return w.getCarve(x + dx, y + dy, z + dz); }
  bool at(ivec3& p) const override { p = ivec3(x, y, z); return true; }
  const World* world() const override { return &w; }
};

namespace ShapePurpose { enum : int { Draw = 0, Collide = 1, Select = 2 }; }

// The boxes of block `id` with `meta` (pixels). Returns false for a plain full cube ("null" in the
// original); true with `out` possibly empty for "nothing" (an open gate, dust's collision).
bool shapeBoxes(BlockId id, u8 meta, const ShapeNb& nb, int purpose, std::vector<ShapeBox>& out);
int sinkOffset(BlockId id, const ShapeNb& nb);          // pixels: -8 when it sits on a bottom half slab
void restShift(BlockId id, const ShapeNb& nb, int& ox, int& oy, int& oz);  // sit on a bottom half and nestle into a vertical slab gap
float torchSetBack(u8 meta, const ShapeNb& nb);          // how far a wall torch steps back onto the face it leans on
bool slabGap(BlockId id, u8 meta, int side, u8 carve = 0);   // carve: a chiseled slab counts too

// World-space boxes of the block at (x,y,z), sink and torch set-back applied. false = full cube.
// This is what collision (purpose Collide), picking and the outline (Select) should use.
struct BoxF { vec3 lo, hi; };
bool blockShapeBoxes(const World& w, int x, int y, int z, int purpose, std::vector<BoxF>& out);

// ---- helpers shared with the mesher and gameplay ----
// DIRX / DIRZ: world/dirs.h
extern const int D6X[6], D6Y[6], D6Z[6], OPP6[6], H2D6[4], D62H[6], D6_FACE[6], FACE_D6[6];
#ifndef DQ_WLOG_DEFINED
#define DQ_WLOG_DEFINED
constexpr u8 WLOG = 0x80;   // waterlogged meta bit
#endif
inline bool isWaterlogged(BlockId id, u8 meta);
void rotBox(ShapeBox& b, int f);                       // north-facing box turned to face f (0 N, 1 E, 2 S, 3 W)
inline bool shapeBoxTurned(const ShapeBox& b) { return b.turnAx[0] || b.turnAx[1]; }
vec3 shapeBoxTurn(const ShapeBox& b, vec3 p);           // a corner of a turned box (pixels, as b.b is) where it's drawn
// a block model's element (its "from", "to", "rotation"): the box round it as drawn, turned if it turns (turned: whether)
std::array<float, 6> modelElementBox(const json& element, bool* turned = nullptr);
u8 rotOnly(u8 only, int f);                            // ShapeBox::only, turned the same way rotBox turns the box
// One-block model placed as a bed (a coffin, a sleeping bag). Low Z is the head end; flipZ when the
// authored head (the bag's pillow) sits at high Z. Each cell gets its half, stretched to fill the cell.
// A face the cut made is cleared in ShapeBox::only (pre-rotation: bit 4 is +Z, bit 5 is -Z).
void bedHalfBoxes(const std::vector<ShapeBox>& model, bool head, bool flipZ, std::vector<ShapeBox>& out);
// an open coffin's lid, swung up off the left rim (call after bedHalfBoxes, before rotBox)
void hingeCoffinLid(std::vector<ShapeBox>& boxes);
void flipBox(ShapeBox& b);                             // upside down
ShapeBox attachBox(const ShapeBox& b, u8 meta);        // levers/buttons: floor/ceiling/wall
vec3 attachPoint(vec3 p, u8 meta, bool vec);
ShapeBox box6(const ShapeBox& b, int dir);             // modelled facing up, turned to a six-way facing
enum StairShape { STAIR_STRAIGHT = 0, STAIR_OUTER_L, STAIR_OUTER_R, STAIR_INNER_L, STAIR_INNER_R };
int stairShape(u8 meta, const ShapeNb& nb);
void wireConnects(const ShapeNb& nb, int out[4]);      // per side N/E/S/W: 0 none, 1 runs that way, 2 climbs the next block
int railShape(BlockId id, u8 meta);                    // 0..9 (see RAIL_EXITS)
extern const int RAIL_EXITS[10][2][3];
bool fullSolid(BlockId id);
bool isPathTopped(BlockId id);   // a path stair or slab: tops out a sixteenth low, as the path does
bool joinsFence(BlockId id), joinsWall(BlockId id), joinsPane(BlockId id);
bool hangingLantern(BlockId id, u8 meta);
// Torches, lanterns, chains and the small things that can sit on one corner of a chiseled face.
bool seatsOnOctant(BlockId id);
// Where a seated attachment moves, in pixels. micro is false when it stays centred.
struct SeatShift { float x = 0, y = 0, z = 0; bool micro = false, hang = false; int hy = 0; };
SeatShift seatShiftOf(BlockId id, u8 meta, u8 carve, const ShapeNb& nb);
// 0 = centred (whole face or a clean slab). packSeat(oct) = the corner under the crosshair.
// 0xFF = that corner is open, so the item must not be placed.
u8 faceSeat(const World& w, vec3 point, bool aimed, int sx, int sy, int sz, int nx, int ny, int nz);
// A chain or lantern under one that already chose a column uses that column (hy kept 0).
u8 inheritColumn(const World& w, int x, int y, int z, u8 seat);

// The stations drawn from their hands-on models (data/local_models/hands, local only: assets/local_models.h draws them).
bool handsPorted(const std::string& key);   // its hands-on port is whole (docs/HANDS_ON.md): drawn from its model
// The bounds (pixels) of the hands-on model block `id` is drawn with, at `meta`'s facing: what you bump and pick.
// false: none (no local models, or not one of them)
bool stationBounds(BlockId id, u8 meta, float out[6]);
// Something besides the table above that knows a block's boxes by where it stands (sim/fallen.cpp: the remains' bones,
// posed by their place). Returns true when it answered.
// (w: the world it stands in, when known; a ship's hull cells are cut back to the hull as drawn there: sim/ship_collide.h)
using PlacedShapeFn = bool (*)(BlockId id, u8 meta, ivec3 at, int purpose, std::vector<ShapeBox>& out, const World* w);
void setPlacedShapes(BlockId id, PlacedShapeFn fn);
bool hasPlacedShapes(BlockId id);   // (one set: its boxes are its own, bumped and picked by them)

// Where each tile's picture is opaque (pixels 0..16: u0, v0, u1, v1; v down), set by the client whenever its tiles are
// (re)built: plants and other picture-drawn blocks are picked by what their picture shows. Unset: their old boxes.
void setTileOpaqueBounds(std::vector<std::array<float, 4>> bounds);
bool tileOpaqueBounds(int tile, float out[4]);

// n full-size chain links (as the chain block's: data/shapes.json "chain") going up from y0 (pixels), 8 apart, each hooked
// a pixel into the one below; the first faces front-back (zyFirst: a quarter turn round), each next turned from the last
void chainLinks(float y0, int n, bool zyFirst, std::vector<ShapeBox>& out);

// static block models (data/shapes.json): name -> boxes
const std::vector<ShapeBox>* modelShape(int index);
int modelShapeIndex(const std::string& name);
void clothBoxes(BlockId id, u8 meta, std::vector<ShapeBox>& out);   // flags, banners, bunting, washing lines, shop signs (game/townlife.js)

inline bool isWaterlogged(BlockId id, u8 meta) { return reg().tWlog[id] && (meta & WLOG); }

} // namespace dq

// ---- gameplay compatibility (sim/physics, player, build...): the same shapes as pixel boxes ----------------
namespace dq {
struct PixBox { float x0, y0, z0, x1, y1, z1; };   // block-local, 1/16-block pixels
enum : int { SHAPE_DRAW = ShapePurpose::Draw, SHAPE_COLLIDE = ShapePurpose::Collide, SHAPE_SELECT = ShapePurpose::Select,
             SHAPE_UNPLACED = 0x100 };   // (or'ed in: the boxes as if set down square in the middle, world/placement.h not applied)
// boxes of block `id` at (x,y,z) (sinking onto bottom slabs and wall torches set back included); false = a plain full cube
bool carveBoxes(std::vector<ShapeBox>& out, u8 carve, const ShapeNb& nb);  // full block minus carved corners (meta>>4 = 8 corner bits)
bool worldBoxes(const World& w, int x, int y, int z, BlockId id, int purpose, std::vector<PixBox>& out);
bool hasShapeBoxes(BlockId id);                              // shaped or modelled (not a plain cube)
float liquidHeight(BlockId id, u8 meta, BlockId above);      // surface height of a liquid cell (mesher.js)
bool waterAt(const World& w, int x, int y, int z);           // water, counting waterlogged blocks as still sources
} // namespace dq
