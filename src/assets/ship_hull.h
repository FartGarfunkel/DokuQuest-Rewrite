// assets/ship_hull.h — a ship's outside: its design's block interior (gen/ship_designs.cpp) dressed in the ship-parts kit's
// pieces (assets/ship_parts.h), one mesh wrapped round its frame ring so nothing of the rooms shows through, with the
// openings the interior needs (the canopy bay's glass, gen/canopy_bay.h; the big doorway; the window strips). The scout is
// assembled to the owner's landed-ship shot (docs/research/CORVETTE_PARTS_NOTES.md): a long low hull in three sections, a
// glazed cockpit, the body with its big octagonal doorway and a short wide ramp, a taller engine section under a raked
// cowl with three glowing thruster drums a side. No GL: render/hull_layer.cpp draws it.
//
// Its space is the design's: band-local blocks (x, y, z), a cell's low corner at its coordinates (the ship realm puts the
// band's base under it; landed, it will be placed where the ship stands).
#pragma once
#include "assets/ship_parts.h"
#include <string>
#include <vector>

namespace dq::hull {

struct Model {
  std::string design;
  std::vector<Quad> quads;           // full detail (parts P_BODY, P_RAMP, P_PLUME)
  std::vector<Quad> far;             // the far silhouette: the masses alone (P_BODY), drawn beyond farFrom blocks
  float farFrom = 96.f;
  vec3 lo{0}, hi{0};                 // its box (the plumes too)
  // the ramp (part P_RAMP), built let down: hinged along a line across the doorway's sill (hinge, along z), let down by
  // rampAngle radians from level, rampLen long, off the side rampSide (-1 port); stowed it turns up level and slides in
  // under the deck (render/hull_layer.cpp). It comes down when there's ground under its foot (rampFoot: the middle of
  // its foot, let down) to rest on: landed, not in space.
  vec3 hinge{0}; float rampAngle = 0, rampLen = 0; int rampSide = -1;
  vec3 rampFoot{0};
  std::vector<ivec3> doorways;       // the doorway's cells (its air curtain): the ramp comes down from its sill
  size_t triangles() const;          // full detail, the plumes not counted
  size_t farTriangles() const;
};

const Model* shipHull(const std::string& design);   // null: a design without its outside yet (the scout has one)

} // namespace dq::hull

namespace dq { void registerHullLayer(); }   // render/hull_layer.cpp
