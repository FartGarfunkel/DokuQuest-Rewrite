// gen/far_sites.h — the places to find on a rolled far world (stream 8): sites on a grid round its landing ground, each
// a reason to walk out there and something to take away (data/space/far_life.json "sites" and "tables", written by
// tools/port/far_life.py; the world's own numbers on its land, "sites", put there by gen/far_life.cpp):
//   outposts (an abandoned shelter: a low-poly dome over a deck floor, its locker shut), signal beacons (a relay mast and
//   its console, which points you to the next site), supply depots (sealed crates on a pad), monoliths (a lit slab in a
//   ring of broken pillars, an offering at its foot), hidden caches (dug into the ground, lamps still lit below), probe
//   wrecks, drop pods and crashed ships (a broken hull in a scatter of its plates, its cargo pods sealed);
//   the first always a beacon in sight of the landing ground, the second within a few minutes' walk, the rest a site to a
//   grid cell at the world's chance (higher the more grows there), kinds by the reference's densities;
//   every crate filled the first time it is opened (sim/far_sites.cpp), from its table by its own seed: the crash
//   containers, the abandoned building's crate and lootbox, the little wreck (half the time a locator to the next site),
//   the drop pod's suit slot.
// Shells are low-poly (render/mesh_sites.cpp) over invisible "far_shell" cells where they must be solid or walked on.
#pragma once
#include "common/common.h"
#include "core/registry.h"
#include <functional>
#include <string>
#include <vector>

namespace dq {

struct FarSite {
  std::string kind;   // outpost, beacon, depot, monolith, cave, wreck, pod, crash
  int x = 0, z = 0;   // its middle
  int order = 2;      // 0 the first (the beacon by the landing ground), 1 the second, 2 any other
  u32 h = 0;          // its own numbers (facing, what lies about)
};
std::string farSiteId(const FarSite& s);   // "x,z": how a save remembers it found

// the sites whose middles lie in [x0, x1] x [z0, z1], on land the onLand test passes (not in a sea, not on a cliff)
// (inSight: whether a site there is seen from the landing ground; the first site is put where it is, if anywhere it can be)
void farSitesIn(const json& spec, int padX, int padZ, int x0, int z0, int x1, int z1, const std::function<bool(int, int)>& onLand,
                std::vector<FarSite>& out, const std::function<bool(int, int)>* inSight = nullptr);
// how far a site reaches from its middle (a chunk builds any site whose middle is this close)
constexpr int FAR_SITE_REACH = 16;

// a site built into whatever part of it a chunk holds: put() and be() keep to that chunk; ground(x, z) is the land's top
struct SiteWriter {
  std::function<void(int, int, int, BlockId, u8)> put;
  std::function<void(int, int, int, json)> be;
  std::function<int(int, int)> ground;
  std::function<BlockId(int, int, int)> get;   // (what is there now: the cache's tunnel keeps to the ground)
  u64 seed = 0;                                // the world's (each crate's own seed is made from it and its place)
};
void buildFarSite(const FarSite& s, const json& spec, SiteWriter& W);

// the names, reasons and loot of a kind (far_life.json "sites" "kindsInfo")
const json& farSiteInfo(const std::string& kind);

// the crashed hull's shape (render/mesh_sites.cpp draws it, buildFarSite makes its shell cells to match): along its
// length t (-5.4 its torn tail .. 5.6 its nose), its half width and the height of its middle over the ground
float farHullHalfWidth(float t);
float farHullMidY(float t);
constexpr float FAR_HULL_SQUASH = 0.78f;   // (its height to its width)
constexpr float FAR_DOME_R = 4.0f, FAR_DOME_H = 3.4f;

}  // namespace dq
