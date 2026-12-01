// assets/ship_hull.h — a ship's sculpted low-poly hull: the outside of a design's block interior (gen/ship_designs.cpp),
// one mesh wrapped round its frame ring so nothing of the rooms shows through, with the openings the interior needs (the
// canopy bay's glass, gen/canopy_bay.h; the airlock's outer door; the cabin's window strips). Built by the rules of
// docs/research/DIRECTION_NOTES.md B2-B3 and SHIPS_AND_STATIONS_NOTES 6.0/6a: three stepped masses (a glazed nose, the
// body, a taller engine block), cut-rectangle sections with chined corners, raised plates with dark gaps between them,
// greebles in clusters at the mass joins, stacked engine pods with two glow bands each, fin slabs over them, a thick
// octagonal lit door frame, low gear and a ramp. Painted from the hull's own pictures at the game's 32 pixels a block
// (tools/port/ship_hull_paint.py: the Base pack's metals), glowing parts unlit. No GL: render/hull_layer.cpp draws it.
//
// Its space is the design's: band-local blocks (x, y, z), a cell's low corner at its coordinates (the ship realm puts the
// band's base under it; landed, it will be placed where the ship stands).
#pragma once
#include "common/common.h"
#include <string>
#include <vector>

namespace dq::hull {

// what a plane is painted with: a picture (the hull's own, sampled at a block a picture and repeated), or a glow (unlit)
enum Mat : u8 { M_LIGHT, M_MID, M_MID_B, M_DARK, M_SEAM, M_LOUVRE, M_BRONZE, M_TREAD, M_HAZARD, M_VENT, M_STENCIL, M_NOZZLE,
                M_RIM_LIGHT, M_RIM_MID, M_RIM_DARK,   // (a plate's rim: its uv runs along the edge, a quarter picture across)
                M_GLOW_AZURE, M_GLOW_HOT, M_GLOW_AMBER, M_NAV_RED, M_NAV_GREEN, M_NAV_WHITE, M_COUNT };
bool matGlows(int m);
const char* matTile(int m);   // its picture's tile (null: a glow)
u32 matColour(int m);         // a glow's colour; a picture's mean (B3's value), for a pack without the picture (r | g << 8 | b << 16)

enum Part : u8 { P_BODY = 0, P_RAMP = 1 };
// a plane: its corners counter-clockwise seen from outside (a triangle repeats its last), each corner's place in the
// picture (in blocks: one picture a block, repeating) and its shade (B3's vertical value step, a bevel's lift)
struct Quad {
  vec3 p[4]; vec2 uv[4]; float shade[4] = {1, 1, 1, 1};
  u8 mat = M_MID, part = P_BODY;
  bool tri() const { return p[2] == p[3]; }
  vec3 normal() const;   // outward, unit
};

struct Model {
  std::string design;
  std::vector<Quad> quads;
  vec3 lo{0}, hi{0};                 // its box
  // the ramp (part P_RAMP), built let down: hinged along a line across the door's sill (hinge, along +z), let down by
  // rampAngle radians from level, rampLen long. Stowed, it turns up level and slides in under the deck (render/hull_layer.cpp)
  vec3 hinge{0}; float rampAngle = 0, rampLen = 0;
  ivec3 outerDoor{0};                // the airlock's outer door (its lower half): the ramp follows it
  size_t triangles() const;
};

const Model* shipHull(const std::string& design);   // null: a design without a sculpted hull yet (the scout has one)

} // namespace dq::hull

namespace dq { void registerHullLayer(); }   // render/hull_layer.cpp
