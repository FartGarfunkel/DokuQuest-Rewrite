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
#include <algorithm>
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
constexpr float FAR_HULL_SQUASH = 0.78f, FAR_HULL_ROLL = 0.22f;   // (its height to its width; how far it lies over)
// the outpost's dome: its outer and inner skins, rows (height over the floor, radius as a share of the skin's) from the floor up
constexpr float FAR_DOME_R = 4.0f, FAR_DOME_H = 3.4f, FAR_DOME_RI = FAR_DOME_R - 0.75f;
inline constexpr float FAR_DOME_OY[5] = {0, 2.3f, 3.0f, 3.3f, 3.4f}, FAR_DOME_OR[5] = {1, 0.86f, 0.6f, 0.32f, 0};
inline constexpr float FAR_DOME_IY[5] = {0, 2.15f, 2.6f, 2.8f, 2.9f}, FAR_DOME_IR[5] = {1, 0.82f, 0.55f, 0.28f, 0};
constexpr float FAR_DOOR_H = 2.15f, FAR_DOOR_HALF = 1.05f;
// the monolith: a straight shaft, tapering, its corners cut, a capstone point over it
constexpr float FAR_MONO_SHAFT = 6.6f, FAR_MONO_CAP = 1.0f, FAR_MONO_FOOT = -0.3f;
inline float farMonoHalfThick(float y) { const float f = std::clamp((y - FAR_MONO_FOOT) / (FAR_MONO_SHAFT - FAR_MONO_FOOT), 0.f, 1.f); return 0.40f + (0.30f - 0.40f) * f; }
inline float farMonoHalfWide(float y) { const float f = std::clamp((y - FAR_MONO_FOOT) / (FAR_MONO_SHAFT - FAR_MONO_FOOT), 0.f, 1.f); return 0.80f + (0.56f - 0.80f) * f; }

// the shell a site's middle block draws (its block's "organicShape" without the "site_"): dome, hull, monolith, mast, pod;
// "" for a kind with none
std::string farSiteShell(const std::string& kind);
// whether a point (from the site's middle at its floor: x and z across, y up) is in its shell's solid part (doors open,
// walls solid, an inside hollow), the shell turned by its facing (0..15)
bool farShellSolid(const std::string& shell, int facing, float x, float y, float z);
// which eighths of a cell (its low corner from the site's middle, as above) are solid: bit (ix | iy << 1 | iz << 2)
u8 farShellOctants(const std::string& shell, int facing, float x0, float y0, float z0);

}  // namespace dq
