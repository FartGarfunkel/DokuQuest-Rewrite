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

} // namespace dq::hull
