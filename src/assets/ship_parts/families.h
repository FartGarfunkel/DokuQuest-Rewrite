// assets/ship_parts/families.h — the ship-part families: each module (sim/ship_modules.h) is dressed by a builder named in
// its data ("build", default its key), registered here by its family's file (one file a family: cockpits.cpp, habs.cpp,
// engines.cpp, thrusters.cpp, wings.cpp, legs.cpp, ...). A builder reads its module's params, adds planes with the kit
// (assets/ship_parts.h) and declares its moving parts: each has a landed state (as built) and a flight state (turned and
// moved back in), so gear, ramps and lifts let down when the ship lands and stow when it flies (render/hull_layer.cpp).
//
// Adding a family (each in its own files, so families are built side by side without touching each other's):
//   1. its modules: tools/port/ship_parts/<family>.py (MODULES = {...}, and PICTURES(P) for pictures of its own, painted
//      with the hull's helpers in the Base pack's hand); then run python3 tools/port/ship_modules.py data, and for new
//      pictures python3 tools/port/ship_kit.py data and python3 tools/port/space_faces.py data (each alone)
//   2. its builders: src/assets/ship_parts/<family>.cpp with `void register<Family>Parts()` calling registerPartBuilder for
//      each (a module's "build" names its builder, default its key); its own pictures by registerHullMaterial; its
//      moving parts by PartCtx::mover; the shared kit in assets/ship_parts.h
//   3. one line each: its declaration below and its call in families.cpp
//   4. tools/test_ship_parts.cpp builds and checks every module on its own with no change; add checks of its own there
//      if the family needs them (a lift reaching the ground, a turret's arc).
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
void registerAddonParts();   // the add-on mounts: scanners, shields, turrets, generators, hoppers, cargo pods, lights, decoration (mounts.h)
void registerCockpitParts();
void registerHabParts();
void registerEngineParts();
void registerThrusterParts();
void registerDriveParts();     // drives.cpp: the stern engine section, rear engines, back and manoeuvring thrusters
void registerWingSetParts();   // wingsets.cpp: pod, delta, blade and nacelle wings
void registerWingParts();
void registerLegParts();
void registerLiftParts();
void registerMeasuredMounts();   // measured_mounts.cpp: the wings, side boosters, thrusters and rear engines measured from the reference
// a measured mount's frame on its host's face ("port", "starboard", "top", "belly", "aft"): the reference's metres (its
// part's own frame) into hull space
mat4 measuredMountFrame(const Section& host, const std::string& face);
// a cut's own placement in that frame: its offset (the cut's "offset", else the module's: metres) after its turn about its
// up ("turn", degrees: a hull fairing measured with its tall end at z 0 turned to stand out from a side)
mat4 measuredCutLocal(const json& params, const json& cut);

Outline outlineOf(const json& p);   // a module's "outline" param: [keel half width, flank x, flank foot, flank top, roof edge x, roof y]

} // namespace dq::hull
