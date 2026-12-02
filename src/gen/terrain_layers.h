// gen/terrain_layers.h — a world's land as a list of layers (docs/superpowers/specs/2026-12-01-procgen-design.md, step 4;
// docs/research/PROCGEN_OPEN_SPACE_NOTES.md 2.2-2.3): the ground's height is a datum plus every 2D layer in order (noise
// layers, canyons and river trenches, craters); over it, 3D layers add or cut spans of a column (scattered shapes: spheres,
// hemispheres, cones, cubes, star-shaped lumps; arches; floating blobs). The same list for every world: a hand-made
// world's old fields (base, amp, scale, detail, canyons, craters) are read as layers and give the same land block for
// block; a rolled world's kind (data/space/terrain_kinds.json) is a list of its own. Every number a pure function of the
// world's seed and the place: chunks come out the same in any order on any thread.
//
// A card's "layers" (each {"type": ..., fields}; band-local heights, widths in blocks):
//   noise    height, width, octaves (1-8), gain (0.5), mode ("signed": -1..1, "lift": 0..1 up only, "cut": 0..1 down only),
//            shape ("smooth", "ridged", "billow"), patches {ratio: share of the land it's active on, size: their width},
//            terraces {steps, sharp: the share of each step that climbs: 0.1 flat treads and cliff risers .. 1 no steps},
//            erode (0..1: flattens its tops), warp {amp, width}, role (a name
//            the biome scales: base, hills, mountains, rock, elevation, continent)
//   canyons  scale, width (0..1 of the noise), depth: smooth-walled cuts along a ridged noise's zero line (rivers too)
//   craters  cell, count, rMin, rMax, depth, rim: bowls with raised rims, a few to a cell
//   shapes   shape (sphere, hemisphere, cone, cube, superformula), cell, chance, w [lo, hi] (half width), h [lo, hi] (height,
//            or a sphere's half height), sink [lo, hi] (its centre over the ground; minus: sunk), subtract (cut a hollow),
//            rough (how ragged its edge), m (superformula's lobes)
//   arches   cell, chance, span [lo, hi] (the arch's radius), thick [lo, hi] (its tube's), sink
//   blobs    cell, chance, r [lo, hi] (across), h [lo, hi] (half height), lift [lo, hi] (its middle over the ground), rough
//   rise     r, top: dry ground at least `top` high round the landing ground (0, 0), easing back to the land by r (a world
//            under a high sea still has somewhere to stand where the ship sets you down)
// A layer's "role" lets a world's kind scale it ("scale": {"mountains": 0.5}); "legacy" layers read the old noises.
#pragma once
#include "common/common.h"
#include "common/fs.h"
#include "common/noise.h"
#include <memory>
#include <vector>

namespace dq {

struct LandSpan { int y0 = 0, y1 = -1; bool floating = false; };   // inclusive; floating: clear of the ground under it
struct ColumnSpans { std::vector<LandSpan> add, cut; void clear() { add.clear(); cut.clear(); } };

class TerrainLayers {
public:
  // from a card's land: its "layers", or its old fields made layers (base, amp, scale, detail, canyons, craters)
  void build(const json& land, i32 seed);
  bool empty() const { return layers.empty(); }
  double datum() const { return base; }
  // the ground: the datum and every 2D layer, clamped to 12..240; inCrater: how far into a crater's bowl (0 rim .. 1 its
  // middle; -1 none)
  double height(int x, int z, double* inCrater = nullptr) const;
  // the 3D layers over (x, z), given the ground's height there: spans of land added (arches, blobs, shapes) and cut
  // (hollows); false: none here
  bool spans(int x, int z, int ground, ColumnSpans& out) const;
  bool has3D() const { return any3D; }
  int layerCount() const { return (int)layers.size(); }

  struct Layer;
  ~TerrainLayers();
  TerrainLayers();
  TerrainLayers(const TerrainLayers&) = delete;
  TerrainLayers& operator=(const TerrainLayers&) = delete;

private:
  i32 seed = 0;
  u32 build_ = 0;   // (this build's number: the per-thread cache of shapes' grounds knows whose they are)
  double base = 150;
  bool any3D = false;
  std::vector<std::unique_ptr<Layer>> layers;
  SimplexNoise n1{1}, n2{1}, n3{1};   // the old cards' noises (gen/planet_gen.cpp's own, seeded the same way)
  double height2D(int x, int z, double* inCrater) const;
  double groundAt(double x, double z) const;   // (a shape's centre's ground: the 2D layers only)
};

}  // namespace dq
