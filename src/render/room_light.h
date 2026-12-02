// render/room_light.h — the light in rooms: a volume of 64 cells a side round the camera that the world's shaders read
// (common.glsl roomShape / lightingAt), so the low-poly props, fittings and creatures take the same light as the blocks
// they stand among (its colour and level, read between cells: smooth), and a room under a roof is lit as a room is:
//   - the light engine's own block light (RGB) and sun round each cell, so a prop is lit as the floor beside it is;
//   - each light's pool: from every light-giving block a flood out through what isn't opaque, its brightness falling off
//     with the distance the way a lamp's does (bright by the lamp, dim across the room; round, and dimmer round a corner);
//   - how indoors each cell is (under a roof, softened across a doorway): there the light engine's even spread of lamp
//     light gives way to the pools, and daylight through a window or a door falls away within a few steps, so a room is
//     dark where no lamp reaches and warm in its lamps' pools. Under the open sky nothing changes.
// The copy of the blocks is made on the main thread (roomCopy), the rest on a worker (roomBake); no GL here (tests use it).
#pragma once
#include "common/common.h"
#include "core/registry.h"
#include "world/chunk.h"
#include <functional>
#include <vector>

namespace dq {

constexpr int ROOM_V = 64;        // the volume's cells a side
constexpr int ROOM_M = 12;        // the copy's margin: a light this far outside still reaches in
constexpr int ROOM_N = ROOM_V + 2 * ROOM_M;
constexpr int ROOM_POOL_R = 12;   // a light's pool reaches this many steps
constexpr int ROOM_MAX_LIGHTS = 640;   // (the nearest so many; the rest light by the engine's own spread)

struct RoomJob {
  ivec3 lo{0};                    // the volume's low corner (global cells)
  ivec3 cam{0};
  std::vector<u8> solid;          // ROOM_N^3 (copy order x fastest, then y, then z): bit 0 opaque (stops light), bit 1 a roof
                                  // that lets light through (an outpost's shell): either over a cell makes it a room
  std::vector<u8> sky;            // ROOM_N: per copy row y, 1 = its band has a sky (a roof there makes a room)
  struct Light { ivec3 p; u8 level; vec3 col; };
  std::vector<Light> lights;      // light-giving blocks in the copy (copy coordinates)
  std::vector<LightRgb> rgb;      // ROOM_V^3: the light engine's light in the volume
};

// the volume as it goes up: 2 * ROOM_V x ROOM_V x ROOM_V RGBA8, x < ROOM_V the engine's block RGB with its sun's level in
// alpha, x >= ROOM_V the pools' RGB (half scale: 255 = 2.0) with how indoors in alpha
struct RoomVolume { ivec3 lo{0}; std::vector<u8> tex; bool ok() const { return !tex.empty(); } };

// copy what the bake needs from the world round `lo` (blockAt / lightAt in global cells; blockAt returns AIR where nothing
// is loaded); hasSky(y) says whether the band at global y has a sky
RoomJob roomCopy(ivec3 lo, ivec3 cam, const std::function<BlockId(int, int, int)>& blockAt,
                 const std::function<LightRgb(int, int, int)>& lightAt, const std::function<bool(int)>& hasSky);
void roomBake(const RoomJob& J, RoomVolume& out);

// what the shaders read at a point (global position, the surface's normal): the CPU's copy of common.glsl, for the tests
struct RoomTap { vec3 engine{0}; float sun = 0; vec3 pool{0}; float indoor = 0; bool inside = false; };
RoomTap roomTap(const RoomVolume& v, vec3 pos, vec3 n);
// a lamp's pool: how bright a light of this level is at this distance (the way round what's in its way)
float roomPoolFalloff(int level, float d);
// common.glsl roomShape: how a point indoors (k) takes the sun and the lamps (in the shaders' 0..31 units)
void roomShapeCpu(vec3& sun31, vec3& block31, float k, vec3 pool);
// the light a surface there takes (0..1 RGB before the face's own shade), as common.glsl lightingAt does with the volume
// (ambient: the sky's light now, 1 by day; minLight: the floor)
vec3 roomLit(const RoomVolume& v, vec3 pos, vec3 n, vec3 ambient = vec3(1), float minLight = 0.05f);

// the per-block tables the copy reads (built once from the registry)
struct RoomBlockInfo { std::vector<u8> solid, level; std::vector<vec3> col; };   // solid: bit 0 opaque, bit 1 a shell (roofs, lets light by)
const RoomBlockInfo& roomBlockInfo();

} // namespace dq
