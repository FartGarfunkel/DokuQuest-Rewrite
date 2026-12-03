// assets/ship_parts.h — the ship-parts kit: the corvette-style pieces a ship's outside is assembled from (the scout first:
// assets/ship_hull.cpp; later the parts found or made over time, and ship building). Each part covers a whole section of a
// ship's cells (the frame ring round its rooms) and is built in the game's low-poly style: chunky faceted shapes, plates a
// block across laid a picture a cell (tools/port/ship_hull_paint.py: the Base pack's metal hand), proud plates and dark
// grooves between them, glowing parts unlit. docs/research/CORVETTE_PARTS_NOTES.md says what each takes from the study.
//
// Hull space: x across (0 the ship's middle line, port -x), y up from the deck you stand on, z along (the bow -z); a block a
// unit. A part is told its span (the cells it covers, their outer faces) and adds planes to a Builder.
//
//   panels    sidePanel: a flank of plate columns over its backing, with openings cut (windows, a doorway) and its
//             greebles (vents, small lit screens, rust-framed panels); roofRun: a row of raised stepped roof segments;
//             shoulder: the chamfered edge between a flank and the roof; belly: the underside's plates
//   canopy    the glazed cockpit round a faceted glass bay (gen/canopy_bay.h): the chin under the glass, the pillars and
//             brow round it, frames between the side panes, a low canopy roof
//   doorway   the big octagonal portal: a thick bevelled frame, its reveal in to the room, a warm lit lip
//   ramp      short and wide: slatted tread, raised side rails, amber corner markers; hinged at a doorway's sill
//   engine    the cowl (a raked wedge rising over the engines and overhanging them), a thruster stack (drums with glow
//             rings, bells, white-hot throats), plumes (drawn while the drive burns), the stern housing, a skeg
//   gear      a squat landing leg: a strut, a piston, a wide pad with its light
//   wing      a swept, bevelled fin with a lit leading edge
//   greebles  vent, pipe run, small screen, antenna mast, nav light, hatch
#pragma once
#include "common/common.h"
#include <string>
#include <vector>

namespace dq::hull {

// what a plane is painted with: a plate picture (laid one a cell, its bevel on the cell's edges), a fill (by position, a
// picture a block, repeating), a rim (along an edge), a glow (unlit), or a plume (drawn after the rest, added to it)
enum Mat : u8 {
  M_PLATE, M_PLATE_B, M_PLATE_C, M_PLATE_D, M_PLATE_E, M_LIGHT, M_STENCIL, M_FRAME,                    // plates
  M_TALL_T, M_TALL_M, M_TALL_F, M_LIGHT_T, M_LIGHT_F,                                                  // (a tall plate's pieces: top, middle, foot)
  M_MID, M_MID_B, M_DARK, M_SEAM, M_BRONZE, M_DRUM, M_LOUVRE, M_VENT, M_TREAD, M_HAZARD,                // fills
  M_RIM_LIGHT, M_RIM_MID, M_RIM_DARK,                                                                    // rims
  M_GLOW_AZURE, M_GLOW_HOT, M_GLOW_AMBER, M_GLOW_SCREEN, M_GLOW_GREEN, M_NAV_RED, M_NAV_GREEN, M_NAV_WHITE, // glows
  M_PLUME,                                                                                               // a flame
  M_COUNT };
// a family's own picture or glow, added at run time (its id from M_COUNT up; the same tile and kind give the same id): a
// plate picture (laid a cell at a time), a fill (by position), or a glow (unlit, `colour`). Call it from a builder.
// MK_GLASS: a pane seen through (drawn blended after the rest, both its faces, `colour` its tint; its picture only its
// sheen's place), the glass of a module's own windows (gen/module_shape.h)
enum MatKind : u8 { MK_PLATE, MK_FILL, MK_GLOW, MK_GLASS };
int registerHullMaterial(const std::string& tile, u32 colour, MatKind kind);
int hullMaterialCount();       // M_COUNT and the families' own
bool matGlows(int m);          // unlit (a plume too)
bool matGlass(int m);          // a pane seen through
bool matPlate(int m);          // a plate picture (laid a cell at a time)
const char* matTile(int m);    // its picture's tile (null: a glow or a plume)
constexpr u32 PAINTED = 1u << 24;   // (Quad::paint's flag)
u32 matColour(int m);          // a glow's colour; a picture's mean, for a pack without the picture (r | g << 8 | b << 16)

enum Part : u8 { P_BODY = 0, P_PLUME = 1, P_MOVER = 2 };   // (a moving part i: P_MOVER + i, assets/ship_parts/families.h)
// a plane: its corners counter-clockwise seen from outside (a triangle repeats its last), each corner's place in the
// picture (in blocks for a fill; 0..1 across a cell for a plate) and its shade (a vertical value step, a bevel's lift; a
// plume's: how bright it burns there)
struct Quad {
  vec3 p[4]; vec2 uv[4]; float shade[4] = {1, 1, 1, 1};
  u8 mat = M_MID, part = P_BODY;
  u32 paint = 0;   // its paint over its picture (assets/ship_hull.cpp: r | g << 8 | b << 16 | PAINTED; 0 its own; a glow: its light)
  bool tri() const { return p[2] == p[3]; }
  vec3 normal() const;   // outward, unit
};

const vec3 AX(1, 0, 0), AY(0, 1, 0), AZ(0, 0, 1);

// ---------------------------------------------------------------- the builder
struct Builder {
  std::vector<Quad>& out;
  explicit Builder(std::vector<Quad>& o) : out(o) {}
  u8 part = P_BODY;
  bool detail = true;               // false: the far silhouette (the masses only: no plates' sides, no greebles)
  float yLo = -1.4f, yHi = 5.5f;    // the vertical value step: 0.86 at the keel to 1.0 at the roof line
  float kMul = 1.f;                 // a brightness on the next planes (a lighter lip in a frame)
  vec2 uvOff{0};
  vec3 vHint{0};                    // a fill picture's "down" on the next planes (0: down the hull, or aft on a flat)
  u32 seed = 1;

  float sh(float y) const;
  float rnd();                      // 0..1, repeatable
  // a plane, corners in order round it, turned to face `face` (its outward way); k: brighter or darker than its height's
  void quad(vec3 a, vec3 b, vec3 c, vec3 d, int mat, vec3 face, float k = 1.f);
  void tri(vec3 a, vec3 b, vec3 c, int mat, vec3 face, float k = 1.f) { quad(a, b, c, c, mat, face, k); }
  // a plane with its picture places given (corners counter-clockwise from outside)
  void quadUV(vec3 a, vec3 b, vec3 c, vec3 d, vec2 ua, vec2 ub, vec2 uc, vec2 ud, int mat, float k = 1.f);
  // a plate cell: tl, tr, br, bl as seen from outside (top left first), the picture laid across it whole
  void cell(vec3 tl, vec3 tr, vec3 br, vec3 bl, int mat, float k = 1.f);
  // a convex polygon (or one whose reflex corner is first), fanned; bands between two outlines of the same count
  void poly(const std::vector<vec3>& P, int mat, vec3 face, float k = 1.f);
  void bands(const std::vector<vec3>& A, const std::vector<vec3>& B, int mat, vec3 c, bool closed, float k = 1.f);
  // a box chamfered along its four edges round W (an eight-sided prism along W), the ends capped (cap0: the -W end)
  void cbox(vec3 c, vec3 U, vec3 V, vec3 W, vec3 h, float ch, int mat, int endMat = -1, bool cap0 = true);
  void box(vec3 c, vec3 h, int mat, int endMat = -1) { cbox(c, AX, AY, AZ, h, 0.f, mat, endMat); }
  // a block standing out of a surface at p along N (its foot there, no face against the surface)
  void stud(vec3 p, vec3 N, vec3 U, float hu, float hv, float out, int mat, float ch = 0.f);
  // a raised plate: its face a rectangle (o its bottom-left seen from outside, U right, V up, N out; w by h), standing
  // `proud` out of the surface, its sides bevelled in by `bev`; the face laid with plate pictures a cell each (cols x rows
  // cells; mats picks each cell's picture, by column and row), the sides with a rim picture
  void plate(vec3 o, vec3 U, vec3 V, vec3 N, float w, float h, int cols, int rows, const int* mats, int nMats, float proud, float bev = 0.04f, int rim = M_RIM_MID);
  void plate1(vec3 o, vec3 U, vec3 V, vec3 N, float w, float h, int mat, float proud, float bev = 0.04f, int rim = M_RIM_MID) { plate(o, U, V, N, w, h, 1, 1, &mat, 1, proud, bev, rim); }
  // an n-sided loft along an axis (a drum, a bell): stations (along, radius, the band's material up to it); a step (two
  // stations at the same place) makes an annulus
  struct St { float t, r; int mat; };
  void drum(vec3 c, vec3 axis, vec3 up, int n, const std::vector<St>& S, int cap0, int cap1, float phase = 0.f);
};

// ---------------------------------------------------------------- the parts
// a section's outline across the ship (both sides): the keel flat to xb at yKeel, the chine up to the flank (x, yFoot), the
// flank up to yTop, the shoulder in to (xr, yRoof), the roof across; a step between two sections at z is the ring between
// their outlines (facing -z where the bigger one is behind, +z where it's in front)
struct Outline { float xb, yKeel, x, yFoot, yTop, xr, yRoof; std::vector<vec2> pts() const; };
void ringFace(Builder& b, float z, const Outline& outer, const Outline& inner, float facing);

// a rectangle on a flank cut out of a panel (a window, a doorway): along (z) and up (y), in the flank's plane
struct Hole { float a0, a1, y0, y1; bool open = true; };   // open: a reveal in to the frame ring and a rust frame round it
                                                          // (else only left bare: another part fills it)

// A flank: the side of a section at x = side * x (side -1 port, +1 starboard), from z0 to z1, y0 (its foot) to y1 (its top),
// laid as plate columns a block wide (their seams on whole blocks, so the columns line up section to section), every
// column a little proud with dark grooves between; holes cut (their reveals in to the frame ring at xIn); the column
// pattern from `seed` (plain plates, louvred columns, a stacked light pair, a rust-framed panel, a small lit screen).
struct FlankSpec {
  int side = -1; float x = 4.9f, xIn = 4.5f;
  float z0 = 0, z1 = 1, y0 = -0.6f, y1 = 3.0f;
  std::vector<Hole> holes;
  u32 seed = 1;
  float lightCols = 0.12f, louvreCols = 0.15f;   // how often a column is the light pair, or louvred
  bool screens = true;                           // small lit screens now and then
};
void flank(Builder& b, const FlankSpec& f);

// The shoulder: a 45-degree chamfer from the flank's top (x, yTop) in to the roof's edge (xr, yRoof), z0..z1, panelled in
// plates a block long with hatches and vents in rust frames now and then.
struct ShoulderSpec { int side = -1; float x = 4.9f, yTop = 3.6f, xr = 3.9f, yRoof = 4.6f, z0 = 0, z1 = 1; u32 seed = 1; bool hatches = true; };
void shoulder(Builder& b, const ShoulderSpec& s);

// A roof run: the flat roof between the shoulders (|x| <= xr at y), z0..z1, carrying raised stepped segments (each a
// chamfered slab a block or two higher than the last or lower, a block-scale plate on its top, louvres down its ends).
struct RoofSpec { float xr = 3.9f, y = 4.6f, z0 = 0, z1 = 1; std::vector<float> steps; float segW = 2.6f; u32 seed = 1; };
void roofRun(Builder& b, const RoofSpec& r);

// The belly: the underside at y (|x| <= xb), z0..z1, a chine up to the flanks' foot (x, yFoot); dark plates.
struct BellySpec { float xb = 3.9f, y = -1.35f, x = 4.9f, yFoot = -0.6f, z0 = 0, z1 = 1; };
void belly(Builder& b, const BellySpec& s);

// The canopy: a glass box running out ahead of the body round the faceted bay (gen/canopy_bay.h, its anchor's middle at
// (0, 0, zBay) in hull space): a slim underside (the dash panel under the glass's sill, a thin band round the deck, a light
// strip), slim pillars where the bay meets the box's sides, the brow over the glass's top; the sides glass in thin dark
// frames (posts on the cells' joints, a sill and a top rail; cells left solid in it closed by a framed panel) from gy0 up to
// gy1: up through the roof's edge (gy1 at edge: the glass box) or a band under a plated header and shoulder; the roof in
// glass panes in a dark frame (ribs, spine bars), or plated (rx 0).
struct CanopySpec { float zBay = -9.5f, zFront = -8.f, z1 = -3.f, xSide = 4.65f, xIn = 4.5f, yRoof = 4.1f, yFoot = -0.6f, yKeel = -1.35f;
                    float gz0 = 0.f, gz1 = 0.f, gy0 = 0.f, gy1 = 3.f, edge = 4.f; // the side glass: rows gz0..gz1, from gy0 up to gy1 (edge: the roof cells' top)
                    std::vector<vec2> solid;                                  // cells left solid in it: (z, y) of their low corner
                    float rx = 0.f, rz0 = 0.f, rz1 = 0.f, yGlass = 4.f;      // the roof panes, |x| <= rx over rz0..rz1 (rx 0: none), their tops at yGlass
                    float ribs = 1.f, spines = 1.5f; int chinGlow = M_GLOW_AMBER;     // the frames' spacing and the roof's spine bars (0: none), the chin's light
                    bool glassNose = false; int frame = M_RIM_DARK; };                 // the bay glazed over its top (only a thin brow, no roof over it); the frames' material
void canopy(Builder& b, const CanopySpec& c);

// The doorway: a big octagonal portal on a flank (side, its plane at x), its aperture (z a0..a1, y 0..y1, the top corners
// cut by cutTop, the bottom by cutFoot) open straight in to the room at xIn; the frame `thick` wide all round, standing
// `proud` out of the flank, bevelled both sides; its reveal in to the room, a warm lit lip down the inner edge; a threshold
// plate at the sill and the ramp's slot under it.
struct DoorSpec { int side = -1; float x = 4.9f, xIn = 4.5f, a0 = -2.f, a1 = 2.f, y1 = 3.f, cutTop = 1.f, cutFoot = 0.3f, thick = 0.85f, proud = 0.35f;
                  float yF0 = -0.6f, yF1 = 3.6f;    // (the flank's foot and top: it leaves the frame's z span bare over them)
                  float thickFoot = -1.f; };        // the frame's width under the sill (< 0: thick; a shallow hull under its deck: less)
void doorway(Builder& b, const DoorSpec& d);

// The ramp (its planes take the builder's part: a moving part), let down from a doorway's sill: hinged along z at (hinge), width w across the door, length L,
// let down `angle` radians; a slatted tread between raised side rails, a lip at its foot, amber corner markers.
struct RampSpec { vec3 hinge{0}; int side = -1; float w = 4.4f, L = 4.4f, angle = 0.42f, thick = 0.18f, rail = 0.16f;
                  vec3 out{0}; };   // out: the way it runs out (unit, level; 0: off the side `side`, along x)
void ramp(Builder& b, const RampSpec& r);

// The cowl: a raked wedge over a section's stern, full width (|x| <= hw), rising from (z0, yBase..yFront) to its top at
// (z1, yTop), its back face raked down and forward to (zUnder, yUnder) so it overhangs what's under it; its sides plated
// with one big light slab (slab: its material, a fill laid a picture a block), its top in a row of plates, a nav light at
// each aft tip.
struct CowlSpec { float hw = 5.0f, z0 = 4.5f, yBase = 4.0f, yFront = 4.8f, z1 = 13.6f, yTop = 6.9f, zUnder = 12.1f, yUnder = 4.0f, xInset = 0.f; int slab = M_LIGHT; };
void cowl(Builder& b, const CowlSpec& c);

// A thruster stack: n drums stacked up (axis along +z, aft), centred at (x, y0 + i * pitch), from z0 to z1, radius r: a
// front cap, a bright glow ring near the front and a thin one aft, the drum, a bell at the back with its white-hot throat;
// the plumes (part P_PLUME, drawn while the drive burns) behind each, plumeLen long.
struct ThrusterSpec { float x = 4.3f, y0 = 0.f, pitch = 1.55f, r = 0.74f, z0 = 8.6f, z1 = 12.8f; int n = 3; float plumeLen = 3.6f; };
void thrusters(Builder& b, const ThrusterSpec& t);

// The stern housing between the stacks (|x| <= hw, y0..y1 at z = zBack, from the section's back wall at zWall): a dark
// plate face with a recessed grille and three small bells, glowing.
struct SternSpec { float hw = 3.5f, y0 = -1.2f, y1 = 4.0f, zWall = 11.f, zBack = 12.15f; };
void stern(Builder& b, const SternSpec& s);

// A landing leg under the belly at (x, z): from the belly (yBelly) to the ground (yGround), a strut, a piston and a pad.
void leg(Builder& b, float x, float z, float yBelly, float yGround);

// A wing on a side strip (side -1 port): its root along the hull at (x, y) from z0 to z1, swept back to a tip `span` out
// whose chord runs tz0..tz1, dropping `droop` (anhedral), thick at its root and thinner at the tip; a fairing where it meets
// the hull, its top in raised plates a block across, a lit leading edge, a tip pod with its nav light (red to port, green to
// starboard) and a white tail light.
struct WingSpec { int side = -1; float x = 4.7f, y = -1.0f, z0 = 3.5f, z1 = 11.f, span = 3.4f, tz0 = 8.5f, tz1 = 10.8f, droop = 0.3f, thick = 0.4f, tipThick = 0.16f; };
void wing(Builder& b, const WingSpec& w);

// Greebles: a louvred vent in a rust frame (o its bottom-left on a surface, U along, V up, N out); a pipe run with clamps
// (a to b, standing off the surface along N); a small lit screen in a dark bezel; an antenna mast with a dish; a nav light.
void vent(Builder& b, vec3 o, vec3 U, vec3 V, vec3 N, float w, float h, int fill = M_VENT);
void pipes(Builder& b, vec3 a, vec3 c, vec3 N, int n, float r);
void screen(Builder& b, vec3 o, vec3 U, vec3 V, vec3 N, float w, float h, int glow = M_GLOW_SCREEN);
void mast(Builder& b, vec3 base, float h);
void navLight(Builder& b, vec3 p, vec3 N, int glow);

} // namespace dq::hull
