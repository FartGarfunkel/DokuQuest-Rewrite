// assets/ship_parts/families.h — the ship-part families: each module (sim/ship_modules.h) is dressed by a builder named in
// its data ("build", default its key), registered here by its family's file (one file a family: cockpits.cpp, habs.cpp,
// engines.cpp, thrusters.cpp, wings.cpp, legs.cpp, ...). A builder reads its module's params, adds planes with the kit
// (assets/ship_parts.h) and declares its moving parts: each has a landed state (as built) and a flight state (turned and
// moved back in), so gear, ramps and lifts let down when the ship lands and stow when it flies (render/hull_layer.cpp).
//
// Adding a family: write src/assets/ship_parts/<family>.cpp with `void register<Family>Parts()` that calls
// registerPartBuilder for each of its builders; add its declaration below and its call in families.cpp; add its modules in
// tools/port/ship_modules.py (run it alone); tools/test_ship_parts.cpp then builds and checks every module on its own.
#pragma once
#include "assets/ship_parts.h"
#include "sim/ship_modules.h"
#include <functional>
#include <string>
#include <vector>

namespace dq::hull {

struct Model;

// a moving part: built in its landed state; in flight it's turned by `angle` (radians) about `axis` through `pivot`, then
// moved by `stow`. The landing runs it within t0..t1 of the whole (gear first, then the ramp): out along `stow` over the
// first half of its window, turned down over the second. `probe`: a point under it that finds the ground (landed when
// any part's probe has ground under it).
struct Mover {
  std::string name;
  vec3 pivot{0}, axis{0, 0, 1};
  float angle = 0;
  vec3 stow{0};
  float t0 = 0, t1 = 1;
  bool hasProbe = false; vec3 probe{0};
};

// a spine module's span in hull space and its outline across the ship
struct Section { float z0 = 0, z1 = 0; Outline o{}; const ShipModuleDef* def = nullptr; };

struct PartCtx {
  const PlacedModule& placed;
  const json& p;                          // its params (the variant's merged in)
  Model& M;
  const std::vector<Section>& sections;   // the spine, nose first
  int index = -1;                         // a spine module: its index in the spine (else its host's)
  int side = 0;                           // a mount: -1 port, +1 starboard (top and belly: 0)
  float z0 = 0;                           // its own z origin in hull space: its fore cell (a mount: its host's)
  float ground = -1.95f;                  // where the ship's legs stand it, landed (hull space y)
  const Section& host() const { return sections[(size_t)index]; }
  // reading params: a number, a list of numbers, an outline
  float num(const char* k, float d) const;
  std::vector<float> nums(const char* k) const;
  std::vector<std::vector<float>> rows(const char* k) const;
  // a moving part: the part id its planes take (set it on the Builder while building them)
  u8 mover(const Mover& m);
};

using PartBuilder = std::function<void(Builder&, PartCtx&)>;
void registerPartBuilder(const std::string& name, PartBuilder fn);
const PartBuilder* partBuilder(const std::string& name);
void registerPartFamilies();   // every family below, once

// the families (one file each)
void registerCockpitParts();
void registerHabParts();
void registerEngineParts();
void registerThrusterParts();
void registerWingParts();
void registerLegParts();

Outline outlineOf(const json& p);   // a module's "outline" param: [keel half width, flank x, flank foot, flank top, roof edge x, roof y]

} // namespace dq::hull
