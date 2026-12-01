// sim/land_physics.h — walking on a Smooth world's land (world/land.h). The land's cells have no boxes; instead its
// shape is the distances blended between the cell centres round a point (each cube left out: its boxes are its own), the
// same surface the land is drawn as to within a little. Bodies stand on it, step up its slopes as they come (no jumps), are
// stopped by land steeper than they can step, and by its ceilings (sim/physics.cpp moveEntity calls landResolve).
#pragma once
#include "world/world.h"

namespace dq {

// is the point inside the land? (Classic worlds: never)
bool landInsideAt(const World& w, float x, float y, float z);
// the walked land's value at a point (negative inside), its slope there (pointing out), and the land cell a point on its
// surface belongs to (the land cell nearest it among the 27 round it)
float landField(const World& w, float x, float y, float z);
vec3 landNormalAt(const World& w, vec3 p);
bool landCellOf(const World& w, vec3 p, ivec3& cell);
// the first point along the ray (from o, unit d, between t0 and t1) where it goes into the land; false if it doesn't
bool landRayHit(const World& w, glm::dvec3 o, glm::dvec3 d, double t0, double t1, double& t);
// the height of the land's top under (x, z) at or below y, looking down at most `depth` blocks; -INFINITY if none
float landSurfaceBelow(const World& w, float x, float y, float z, float depth = 3.f);
// the land's top a thing in the cell holding (x, y - a hair, z) RESTS on: as landSurfaceBelow, but -INFINITY when a block
// that isn't the land (a plank floor, a dungeon's bricks, a placed cube) lies under that cell, over that top: the thing
// rests on that block instead. (The
// land under a floor of blocks had been taken for the ground: a torch set on planks sank half into them, a fallen
// adventurer lay inside a dungeon's floor)
float landRestBelow(const World& w, float x, float y, float z, float depth = 3.f);
// the same of the land AS DRAWN (the surface net's triangles, render/land_mesh.h): where the stored distances are rough
// it can lie most of a block from the blend above. What a player's body stands on and its feet are planted on
float landDrawnTopBelow(const World& w, float x, float y, float z, float depth = 3.f);
// the height of the land's underside over (x, z) at or above y, looking up at most `height` blocks; +INFINITY if none
float landSurfaceAbove(const World& w, float x, float y, float z, float height = 3.f);
// the ground a foot is planted on at (x, z): the highest top there within 0.6 of the feet (a block's box, or in a Smooth
// world the land), as a height over (or under) feetY; -0.6 if there's none that near
float landFootingAt(const World& w, float x, float feetY, float z);
// the block an entity stands on: in a Smooth world the land cell whose top is under its feet (that top can be up to half a
// block into the cell over it), else the cell just under the feet
BlockId groundUnder(const World& w, vec3 feet, ivec3* cell = nullptr, float below = 0.05f);   // below: how far under the feet a Classic world looks

// room for a body h tall at (x, y, z) in a Smooth world's land: its middle clear from knee height to its top (a slope's
// side by its feet is no ceiling). Classic worlds: always
bool landHeadroom(const World& w, double x, double y, double z, double h);
// any of the body's sides or its middle in the land, from `low` over its feet to its top (Classic worlds: never)
bool landBodyHit(const World& w, double x, double y, double z, double hw, double h, double low);

// After a step of the box sweep: the body (centre x, z; feet y; half-width hw; height h) against the land. `from`: where the
// step started. step: how high it may step up; grounded: it was on the ground (it keeps to a slope going down). Moves the
// body back out of land it walked into, onto the land's top it stands on, under a ceiling it rose into. Returns what it met.
// snapDown false: it stands on a block's box (a snow layer, a slab) over the land: going down a slope it doesn't drop through
// drawn: it stands on the land as drawn where that is the higher (landDrawnTopBelow; players: it costs a few hundred cells read)
struct LandHit { bool floor = false, wallX = false, wallZ = false, ceiling = false; };
LandHit landResolve(const World& w, double& x, double& y, double& z, double hw, double h, double fromX, double fromY, double fromZ,
                    double step, bool grounded, bool rising, bool snapDown = true, bool drawn = false);
// A Smooth world: how far over (or under) the floor of cell (x, y, z) the land's top is, when the land runs under that open
// cell (the cell under it land); NaN if it doesn't. What lies on the land there (a snow layer, a carpet, a plant) lies on it.
float landTopInCell(const World& w, int x, int y, int z);
// the cell whose light lights something at p: its own, or in a Smooth world, when p is inside land (lying on land whose top
// is under its cell's top), the first open cell over that land
ivec3 lightCellOf(const World& w, vec3 p);

} // namespace dq
