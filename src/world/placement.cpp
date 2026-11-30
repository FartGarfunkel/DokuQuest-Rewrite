// world/placement.cpp — where a thing sits in its cell (world/placement.h)
#include "world/placement.h"
#include "world/shapes.h"
#include "world/world.h"
#include <cmath>

namespace dq {

namespace {
constexpr float TURN = 6.2831853f / 16.f;
inline void turnXZ(float a, float cx, float cz, float& x, float& z) {
  const float s = std::sin(a), c = std::cos(a), dx = x - cx, dz = z - cz;
  x = cx + dx * c + dz * s; z = cz - dx * s + dz * c;
}
}  // namespace

void placeRecApply(const PlaceRec& r, std::vector<PixBox>& boxes) {
  if (r.empty()) return;
  const float a = r.yaw * TURN;
  for (PixBox& b : boxes) {
    if (r.yaw) {
      float lo[2] = {1e9f, 1e9f}, hi[2] = {-1e9f, -1e9f};
      for (int k = 0; k < 4; k++) {
        float x = (k & 1) ? b.x1 : b.x0, z = (k & 2) ? b.z1 : b.z0;
        turnXZ(a, 8.f, 8.f, x, z);
        lo[0] = std::min(lo[0], x); hi[0] = std::max(hi[0], x); lo[1] = std::min(lo[1], z); hi[1] = std::max(hi[1], z);
      }
      b.x0 = lo[0]; b.x1 = hi[0]; b.z0 = lo[1]; b.z1 = hi[1];
    }
    b.x0 += r.dx; b.x1 += r.dx; b.y0 += r.dy; b.y1 += r.dy; b.z0 += r.dz; b.z1 += r.dz;
  }
}

PlaceRec placeRecClamp(PlaceRec r, const std::vector<PixBox>& boxes) {
  if (boxes.empty()) return r;
  PlaceRec t = r; t.dx = t.dy = t.dz = 0;
  std::vector<PixBox> turned = boxes; placeRecApply(t, turned);
  float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f};
  for (auto& b : turned) {
    lo[0] = std::min(lo[0], b.x0); hi[0] = std::max(hi[0], b.x1); lo[1] = std::min(lo[1], b.y0); hi[1] = std::max(hi[1], b.y1);
    lo[2] = std::min(lo[2], b.z0); hi[2] = std::max(hi[2], b.z1);
  }
  auto clampI = [](int v, float a, float b) { return (i8)std::clamp(v, (int)std::ceil(std::min(a, b)), (int)std::floor(std::max(a, b))); };
  r.dx = clampI(r.dx, -lo[0], 16.f - hi[0]);
  r.dz = clampI(r.dz, -lo[2], 16.f - hi[2]);
  r.dy = clampI(r.dy, -lo[1] - 8.f, 16.f - hi[1] + 8.f);   // (half a block down or up: onto a Smooth world's land, which can sit that far either way in a cell)
  return r;
}

bool freePlaceBlock(BlockId id) {
  const Registry& R = reg();
  if (!id || R.tLiquid[id]) return false;
  const BlockTraits& T = traits(id);
  const u8 r = R.tRender[id];
  if (r == (u8)Render::Cross) return !T.crop && !T.dbl && !T.stackPlant;
  if (r == (u8)Render::Torch) return true;   // (on the floor only: placeRecFor's caller)
  if (R.tShape[id] == ShapeKind::Candle) return true;
  if (r == (u8)Render::Model) return !T.door && !T.cloth && !T.hangs && !R.block(id).has("bed");
  float sb[6];
  if (stationBounds(id, 0, sb)) return true;   // chests, furnaces, anvils, tables... drawn from their own models, smaller than a block
  return false;
}

PlaceRec placeRecFor(BlockId id, vec3 hitPoint, ivec3 cell, float lookYaw, bool facing) {
  PlaceRec r;
  const float fx = hitPoint.x - (cell.x + 0.5f), fz = hitPoint.z - (cell.z + 0.5f);
  r.dx = (i8)std::clamp((int)std::lround(fx * 16.f), -8, 8);
  r.dz = (i8)std::clamp((int)std::lround(fz * 16.f), -8, 8);
  const float step = TURN;
  if (facing) {   // what the four-way facing leaves of the look
    const float quarter = 1.5707963f;
    const float rest = lookYaw - std::round(lookYaw / quarter) * quarter;
    r.yaw = (u8)(((int)std::lround(rest / step)) & 15);
  } else r.yaw = (u8)(((int)std::lround(lookYaw / step)) & 15);
  (void)id;
  return r;
}

json placeRecToJson(const PlaceRec* r) {
  const PlaceRec z = r ? *r : PlaceRec{};
  return json::array({z.dx, z.dy, z.dz, z.yaw, z.tiltX, z.tiltZ});
}
PlaceRec placeRecFromJson(const json& j) {
  PlaceRec r;
  if (!j.is_array() || j.size() < 6) return r;
  for (auto& e : j) if (!e.is_number_integer()) return r;
  r.dx = (i8)std::clamp(j[0].get<int>(), -127, 127); r.dy = (i8)std::clamp(j[1].get<int>(), -127, 127); r.dz = (i8)std::clamp(j[2].get<int>(), -127, 127);
  r.yaw = (u8)(j[3].get<int>() & 15); r.tiltX = (i8)std::clamp(j[4].get<int>(), -90, 90); r.tiltZ = (i8)std::clamp(j[5].get<int>(), -90, 90);
  return r;
}

void placeRecPoint(const PlaceRec& r, float& x, float& y, float& z) {
  if (r.empty()) return;
  if (r.tiltX || r.tiltZ) {   // lean about the cell's bottom middle
    const float ax = r.tiltX * 0.0174533f, az = r.tiltZ * 0.0174533f;
    float dy = y, dz = z - 0.5f, dx = x - 0.5f;
    { const float c = std::cos(ax), s = std::sin(ax); const float ny = dy * c - dz * s, nz = dy * s + dz * c; dy = ny; dz = nz; }
    { const float c = std::cos(az), s = std::sin(az); const float nx = dx * c - dy * s, ny = dx * s + dy * c; dx = nx; dy = ny; }
    x = 0.5f + dx; y = dy; z = 0.5f + dz;
  }
  if (r.yaw) turnXZ(r.yaw * TURN, 0.5f, 0.5f, x, z);
  x += r.dx / 16.f; y += r.dy / 16.f; z += r.dz / 16.f;
}

mat4 placeRecMatrix(const PlaceRec& r) {
  if (r.empty()) return mat4(1);
  // placeRecPoint step by step: about the bottom middle, x's lean then z's (each a right-handed turn), then the yaw (turnXZ
  // is a right-handed turn about +y), then the offset
  mat4 m = glm::translate(mat4(1), vec3(0.5f + r.dx / 16.f, r.dy / 16.f, 0.5f + r.dz / 16.f));
  if (r.yaw) m = glm::rotate(m, r.yaw * TURN, vec3(0, 1, 0));
  if (r.tiltZ) m = glm::rotate(m, r.tiltZ * 0.0174533f, vec3(0, 0, 1));
  if (r.tiltX) m = glm::rotate(m, r.tiltX * 0.0174533f, vec3(1, 0, 0));
  return glm::translate(m, vec3(-0.5f, 0, -0.5f));
}

mat4 placeMatrixAt(const World& w, ivec3 at) {
  const PlaceRec* r = w.placeRec(at.x, at.y, at.z);
  return r ? placeRecMatrix(*r) : mat4(1);
}

float placeYaw(const World& w, ivec3 at) {
  const PlaceRec* r = w.placeRec(at.x, at.y, at.z);
  return r ? r->yaw * TURN : 0.f;
}

vec3 placeLocal(const World& w, ivec3 at, vec3 p) {
  const PlaceRec* r = w.placeRec(at.x, at.y, at.z);
  if (!r || r->empty()) return p - vec3(at);
  return vec3(glm::inverse(placeRecMatrix(*r)) * vec4(p - vec3(at), 1));
}

vec3 placeWorld(const World& w, ivec3 at, vec3 local) {
  const PlaceRec* r = w.placeRec(at.x, at.y, at.z);
  if (!r || r->empty()) return vec3(at) + local;
  return vec3(at) + vec3(placeRecMatrix(*r) * vec4(local, 1));
}

} // namespace dq
