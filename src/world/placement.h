// world/placement.h — where a thing sits in its cell (any world): set down where it was aimed, not at the cell's middle,
// turned by its setter's look, tilted to the land under it. Kept per cell (Chunk::placeRecs), saved with the chunk ("pr"),
// sent with block changes, cleared when the block changes; the shapes' boxes (world/shapes_compat.cpp) and the mesher
// (render/mesher.cpp) both apply it, so it is drawn, collides and is aimed at where it sits.
#pragma once
#include "common/common.h"
#include "common/fs.h"
#include "core/registry.h"
#include <vector>

namespace dq {

struct PixBox;

struct PlaceRec {
  i8 dx = 0, dy = 0, dz = 0;   // offset, sixteenths of a block
  u8 yaw = 0;                  // turn about the cell's upright middle, sixteenths of a turn (22.5 degrees), counter-clockwise seen from above
  i8 tiltX = 0, tiltZ = 0;     // lean, degrees (about x, about z: to a slope under it)
  bool empty() const { return !dx && !dy && !dz && !yaw && !tiltX && !tiltZ; }
  bool operator==(const PlaceRec& o) const { return dx == o.dx && dy == o.dy && dz == o.dz && yaw == o.yaw && tiltX == o.tiltX && tiltZ == o.tiltZ; }
};

// turn a cell's boxes (pixels) by the record about the cell's middle (each turned box's bounds), then move them
void placeRecApply(const PlaceRec& r, std::vector<PixBox>& boxes);
// the record, its offset cut back so the turned boxes stay inside the cell
PlaceRec placeRecClamp(PlaceRec r, const std::vector<PixBox>& boxes);
// a point of the cell (block units, 0..1 in the cell) as the record places it
void placeRecPoint(const PlaceRec& r, float& x, float& y, float& z);
// the same as a matrix over the cell (block units, 0..1): lean about the bottom middle, turn about the upright middle,
// then the offset (identity when the record is empty). Everything drawn or aimed at on a thing set down goes through it,
// so its parts, slots and lids stay on it however it was turned
mat4 placeRecMatrix(const PlaceRec& r);
class World;
mat4 placeMatrixAt(const World& w, ivec3 at);   // the cell's (identity where nothing is recorded)
float placeYaw(const World& w, ivec3 at);        // its turn, radians (counter-clockwise seen from above; 0 where nothing is recorded)
// a world point -> the cell's own frame before it was placed (block units, 0..1 over the cell), and back
vec3 placeLocal(const World& w, ivec3 at, vec3 worldPoint);
vec3 placeWorld(const World& w, ivec3 at, vec3 local);
// Things set down where they're aimed (any world): models (furniture, lanterns, pots, anvils, campfires...), plants and
// saplings (not crops, not two-tall plants), candles, a torch on the floor
bool freePlaceBlock(BlockId id);
// the record for one set on the floor: offset from the hit point (sixteenths), turned to the setter's look — a facing thing
// by what its four-way facing leaves (-2..2 sixteenths), anything else to the nearest sixteenth of a turn
PlaceRec placeRecFor(BlockId id, vec3 hitPoint, ivec3 cell, float lookYaw, bool facing);
// for the network: [dx, dy, dz, yaw, tiltX, tiltZ] (none: all 0)
json placeRecToJson(const PlaceRec* r);
PlaceRec placeRecFromJson(const json& j);

} // namespace dq
