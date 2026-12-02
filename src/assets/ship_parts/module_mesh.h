// assets/ship_parts/module_mesh.h — a module built as one low-poly mesh inside and out, lofted through its measured shape
// (gen/module_shape.h): any module with a room (a cockpit, a hab, a corridor, a hangar, a station's deck).
//   outside   each facet between two stations in plates laid a cell at a time (about a block each), its glass facets
//             panes of glass (seen through from both sides: assets/ship_parts.h MK_GLASS) in thin frames: a bar along
//             every edge where glass meets plate, across at the stations named, down the top's glass at the mullions
//   inside    the room's walls, floor and ceiling (the inner sections), painted in the rooms' own pictures (the skin's:
//             timber, plates, the carbon deck), the wall's thickness shown round every window (its reveal), light runs
//   back      the flange's face (where the next module joins) and the bulkhead's, a round doorway through both (a short
//             tunnel, a lit ring round its room side), or closed
//   nose      the last station's faces closed, outside and in
// The far silhouette (b.detail false): the outer masses alone, the glass dark.
//   ends      an end left open for the next module (gen/module_shape.h "open"): only the ring between its outer and room
//             sections there, the next module's bulkhead or room meeting it
#pragma once
#include "assets/ship_parts.h"
#include "gen/module_shape.h"

namespace dq::hull {

struct ModuleLook {
  std::vector<int> outer, inner;   // the plates per facet (0 the bottom .. n the top; the last given holds on)
  int glass = M_DARK;              // (a registered MK_GLASS material)
  int frame = M_RIM_DARK, reveal = M_DARK, flange = M_MID_B, nose = M_MID_B, tunnel = M_RIM_MID, bulkhead = -1;   // (fills: free polygons)
  int doorGlow = M_GLOW_AZURE;     // the lit ring round the doorway's room side (-1: none)
  float frameW = 0.1f;             // a frame bar's width
  std::vector<int> crossAt;        // stations where a frame bar crosses the glass (besides where it starts and ends)
  std::vector<float> mullions;     // x (blocks, each side) of frame bars down the top facet's glass
  int ceilingGlow = M_GLOW_AMBER;  // a light run down the ceiling's middle (-1: none), ceilingW wide
  float ceilingW = 0.3f;
  int sillGlow = M_GLOW_AZURE;     // a light run along the inside of each side window's foot (-1: none)
  int barGlow = -1, barPoint = 2;  // a light bar along the room's walls at that point of its section (the waist), each side
};
void moduleMesh(Builder& b, const mshape::Shape& s, const ModuleLook& L);

// a module's measured pieces beside its loft (a cockpit's sides, a turret's dome, a pod): each lofted through its
// n-sided sections, a section's support distance toward each of n directions evenly round (0 deg +x, then round to +y and
// on; the reference's metres and frame, measured on its right side), mirrored to the left when "mirror", plated a cell at
// a time, its ends closed. params "pieces": [{"mirror": bool, "axis": "z" (along the module; its sections across it in
// x, y) | "y" (up; sections in x, z) | "x" (across; sections in z, y), "st": [[a, h0..h(n-1)]...] (a along the axis),
// "mat": "plate"|"dark"|"mid"}].
// Built in the module's own hull space (its shape's).
void measuredPieces(Builder& b, const mshape::Shape& S, const json& pieces);
// the same in any frame: M takes the reference's metres (its frame) into hull space (a mount's: assets/ship_parts/
// measured_mounts.cpp)
void measuredPiecesAt(Builder& b, const mat4& M, const json& pieces);
// the n-sided section of a piece from its support distances (the n lines' consecutive corners), metres
std::vector<vec2> pieceSection(const float* h, int n);

// a plate laid a picture a cell over a four-sided patch (p00 p10 along its top edge, p01 p11 along its bottom), split into
// about a block each way, facing `out`
void platePatch(Builder& b, vec3 p00, vec3 p10, vec3 p11, vec3 p01, int mat, vec3 out, float cell = 1.f);

// the measured modules' shared looks: their glass, and the rooms' own pictures (the skin's: render/skin_mesh.h) on their
// inner faces (the carbon deck, plated skirts and walls under timber, the ceiling's panels, the bulkheads' fill)
struct RoomPics { int glass, deck, skirt, wall, timber, upper, ceiling, bulkhead; };
const RoomPics& roomPics();
// the outer section's roof and keel heights at z (hull space; 0 beyond the loft)
float shapeRoofAt(const mshape::Shape& s, float z);
float shapeKeelAt(const mshape::Shape& s, float z);
// a straight rod p..q, its square section h each way, its edges chamfered, its ends capped
void rod(Builder& b, vec3 p, vec3 q, float h, int mat);

// A room core's outside (a hab, an engine room: the reference's ring of a room) over its measured shape, whose flanks and
// roof chamfers the shape leaves open (its gaps) for the kit's language: plate columns on the flanks (assets/ship_parts.h
// flank, its holes cut: a doorway's span left bare, a vent framed), the kit's shoulders on the roof's chamfers, raised
// frame rings round the whole section, V grooves across the roof, the keel and its chamfers, hatch plates on the roof,
// two rails along under the keel. Inside: a timber rib round the room at each frame, beams across its ceiling at the
// grooves. Every z in hull space.
struct RingSpec {
  float zFore = 0, zBack = 0;                    // its span (zFore < zBack)
  std::vector<float> frames, grooves, hatches;   // where the frame rings, the grooves and the roof's hatch plates are
  std::vector<std::pair<int, Hole>> holes;       // a flank's openings (side, hole: open false leaves it bare for a part)
  float railX = 0, railW = 0, railY = 0;         // the rails under the keel: their middle's x, half width, foot (0: none)
  u32 seed = 7;
  float lightCols = 0.14f, louvreCols = 0.16f; bool screens = true;
  float frameW = 0.36f, frameProud = 0.14f;
  bool kitFlanks = true;                         // the kit's plate columns and shoulders on its flanks (false: its own loft's plates)
};
void ringOutside(Builder& b, const mshape::Shape& S, const RingSpec& r);
// a room core's ring from its params (frames, grooves, hatches in metres from its back; rails [x, half width, foot] in
// metres; flankSeed; frameProud, how far its frame rings stand out) over its shape
RingSpec ringSpecOf(const json& p, const mshape::Shape& S);
// a room core's look: plates outside where the kit's parts don't cover it (the keel, its chamfers, the roof), the rooms'
// own pictures inside (the carbon deck, plated skirts and walls, timber above them and up the ceiling's chamfers, the
// ceiling's panels), a warm light run down the ceiling and along the walls' waist
ModuleLook roomCoreLook();
// a band round a closed outline at z, grown out (or in: grow < 0) by `grow`, w long along z: its outer face and both sides
void ringBand(Builder& b, const std::vector<vec2>& P, float z, float w, float grow, int mat, int sideMat);
// the outline grown out by d (each corner along its two edges' outward normals, mitred)
std::vector<vec2> grownOutline(const std::vector<vec2>& P, float d, bool closed = true);

} // namespace dq::hull
