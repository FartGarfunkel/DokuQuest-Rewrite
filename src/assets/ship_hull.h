// assets/ship_hull.h — a ship's outside: its design's block interior (gen/ship_designs.cpp) dressed in the ship-parts kit's
// pieces, assembled module by module (sim/ship_modules.h: each module's builder in assets/ship_parts/), one mesh wrapped
// round its frame ring so nothing of the rooms shows through, with the openings the interior needs (the canopy's glass,
// the big doorway, the window strips). The scout is assembled to the owner's landed-ship shot (docs/research/
// CORVETTE_PARTS_NOTES.md): a long low hull in three sections, a glass cockpit, the body with its big octagonal doorway and
// a short wide ramp, a taller engine section under a raked cowl with three glowing thruster drums a side, swept wings.
// Its modules' variants are picked by the world's seed. No GL: render/hull_layer.cpp draws it.
//
// Its space is the design's: band-local blocks (x, y, z), a cell's low corner at its coordinates (the ship realm puts the
// band's base under it; landed, it will be placed where the ship stands).
#pragma once
#include "assets/ship_parts/families.h"
#include <string>
#include <vector>

namespace dq { class Level; }
namespace dq::hull {

struct Model {
  std::string design;
  i32 seed = 0;
  std::vector<Quad> quads;           // full detail: P_BODY, P_PLUME, and each moving part's (P_MOVER + its index)
  std::vector<Quad> far;             // the far silhouette: the masses alone (P_BODY), drawn beyond farFrom blocks
  float farFrom = 96.f;
  vec3 lo{0}, hi{0};                 // its box (the plumes too)
  std::vector<Mover> movers;         // its moving parts (gear, ramp, lift), built landed (render/hull_layer.cpp moves them)
  // the ramp (the mover "ramp"): hinged along a line across the doorway's sill (hinge, along z), let down by rampAngle
  // radians from level, rampLen long, off the side rampSide (-1 port); stowed it turns up level and slides in under the deck.
  vec3 hinge{0}; float rampAngle = 0, rampLen = 0; int rampSide = -1;
  vec3 rampDir{0};                   // the way it runs out, level (0: off its side, rampSide along x)
  vec3 rampFoot{0};
  std::vector<ivec3> doorways;       // the doorway's cells (its air curtain): the ramp comes down from its sill
  std::map<std::string, float> stats;   // what its modules add up to (sim/ship_modules.h)
  int mover(const std::string& name) const;   // a moving part's index (-1: none)
  size_t triangles() const;          // full detail, the plumes not counted
  size_t farTriangles() const;
  // a moving part's place at a stage of the landing (0 in flight, 1 landed): the transform from its built (landed) pose
  static mat4 moverMatrix(const Mover& m, float deploy);
};

// a design's outside, its modules' variants picked by the world's seed (0: the first of each); null: a design without its
// outside yet (the scout has one)
const Model* shipHull(const std::string& design, i32 seed = 0, const json& cuts = json());   // cuts: the ship record's (sim/ship_modules.h)
// an assembly's outside (cached by what it is), and the world's ship's as it stands (sim/ship_builder.h: its record's
// assembly), or the builder's preview while one is set (a part being placed: the ship with it fitted)
const Model* shipHullOf(const ShipAssembly& a);
const Model* shipHullFor(::dq::Level& lv);
void setShipHullPreview(const ShipAssembly* a);   // null: none
// any assembly's outside (built fresh, not kept): a design's assembly changed by upgrades, or a test bench
std::unique_ptr<Model> buildHull(const ShipAssembly& a);

} // namespace dq::hull

namespace dq { void registerHullLayer(); }   // render/hull_layer.cpp
