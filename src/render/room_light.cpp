// render/room_light.cpp — the light in rooms (render/room_light.h): the copy, the bake on a worker, and the CPU's copy of
// what the shaders do with it (common.glsl roomShape), which the tests read.
#include "render/room_light.h"
#include "world/light_color.h"
#include <algorithm>
#include <cmath>

namespace dq {

namespace {
constexpr int V = ROOM_V, M = ROOM_M, N = ROOM_N, R = ROOM_POOL_R;
inline size_t ci(int x, int y, int z) { return ((size_t)z * N + y) * N + x; }
inline size_t vi(int x, int y, int z) { return ((size_t)z * V + y) * V + x; }
float smooth01(float a, float b, float x) { const float t = std::clamp((x - a) / (b - a), 0.f, 1.f); return t * t * (3 - 2 * t); }
}

// A lamp's pool: bright by it, half as bright a few steps off, faint across a big room; a stronger light reaches further.
// (d: the distance it has come, the way round anything in its way)
float roomPoolFalloff(int level, float d) {
  const float r0 = 0.4f + 0.13f * (float)level;   // (half as bright here: a lantern's 2.1, a candle's 1.7, a hearth's 2.35)
  const float l = std::min(1.f, (float)level / 15.f), i0 = l * std::sqrt(l);
  return i0 / (1.f + (d / r0) * (d / r0)) * (1.f - smooth01((float)R - 4.f, (float)R, d));
}

const RoomBlockInfo& roomBlockInfo() {
  static RoomBlockInfo I;
  const Registry& Rg = reg();
  if (I.solid.size() != Rg.blocks.size()) {
    const size_t n = Rg.blocks.size();
    I.solid.assign(n, 0); I.level.assign(n, 0); I.col.assign(n, vec3(1));
    for (size_t b = 1; b < n && b < MAX_BLOCKS; b++) {
      I.solid[b] = Rg.tOpaque[b] ? 1 : Rg.blocks[b].has("farShell") ? 2 : 0;   // (an outpost's dome: a roof the light comes through)
      I.level[b] = Rg.tLight[b] || Rg.tLMeta[b] ? 1 : 0;   // (1: it may give light: its level by its meta, Registry::metaLight)
      if (I.level[b]) I.col[b] = blockLightColour((BlockId)b);
    }
  }
  return I;
}

RoomJob roomCopy(ivec3 lo, ivec3 cam, const std::function<BlockId(int, int, int)>& blockAt,
                 const std::function<LightRgb(int, int, int)>& lightAt, const std::function<bool(int)>& hasSky) {
  const RoomBlockInfo& I = roomBlockInfo();
  const Registry& Rg = reg();
  RoomJob J; J.lo = lo; J.cam = cam;
  J.solid.assign((size_t)N * N * N, 0); J.sky.assign(N, 0); J.rgb.assign((size_t)V * V * V, LightRgb{});
  const ivec3 c0 = lo - ivec3(M);
  for (int y = 0; y < N; y++) J.sky[y] = hasSky(c0.y + y) ? (u8)(1 + ((c0.y + y) >> 8)) : 0;
  for (int z = 0; z < N; z++) for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) {
    const BlockId b = blockAt(c0.x + x, c0.y + y, c0.z + z);
    if (b >= I.solid.size()) continue;
    J.solid[ci(x, y, z)] = I.solid[b];
    if (I.level[b]) { const u8 l = Rg.metaLight(b, 0); if (l) J.lights.push_back({ivec3(x, y, z), l, I.col[b]}); }
  }
  for (int z = 0; z < V; z++) for (int y = 0; y < V; y++) for (int x = 0; x < V; x++) J.rgb[vi(x, y, z)] = lightAt(lo.x + x, lo.y + y, lo.z + z);
  return J;
}

void roomBake(const RoomJob& J, RoomVolume& out) {
  const size_t VV = (size_t)V * V * V;
  // ---- how indoors: under a roof (an opaque block over it in its own band, where that band has a sky), softened
  std::vector<u8> roof(VV, 0);
  std::vector<u8> colRoof((size_t)V * V, 0);   // (a column with any roofed cell: for passing over lights nowhere near a room)
  for (int z = 0; z < V; z++) for (int x = 0; x < V; x++) {
    bool r = false; u8 band = 0;
    for (int cy = N - 1; cy >= 0; cy--) {
      if (J.sky[cy] != band) { band = J.sky[cy]; r = false; }   // (another band: its own sky)
      const u8 sv = J.solid[ci(x + M, cy, z + M)];
      if (sv) { r = true; if (sv & 1) continue; }
      const int vy = cy - M;
      if (vy >= 0 && vy < V && r && band) { roof[vi(x, vy, z)] = 1; colRoof[(size_t)z * V + x] = 1; }
    }
  }
  std::vector<u8> kin(VV, 0);
  for (int z = 0; z < V; z++) for (int y = 0; y < V; y++) for (int x = 0; x < V; x++) {
    if (J.solid[ci(x + M, y + M, z + M)] & 1) continue;
    int s = 0, n = 0;
    for (int dz = -1; dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++) {
      const int xx = x + dx, zz = z + dz;
      if (xx < 0 || zz < 0 || xx >= V || zz >= V || (J.solid[ci(xx + M, y + M, zz + M)] & 1)) continue;
      s += roof[vi(xx, y, zz)] * 2 + (dx == 0 && dz == 0 ? roof[vi(xx, y, zz)] * 2 : 0); n += 2 + (dx == 0 && dz == 0 ? 2 : 0);
    }
    kin[vi(x, y, z)] = n ? (u8)std::lround(255.f * (float)s / (float)n) : 0;
  }
  // (prefix sums of the roofed columns: is there any room within reach of a light)
  std::vector<int> sat((size_t)(V + 1) * (V + 1), 0);
  for (int z = 0; z < V; z++) for (int x = 0; x < V; x++)
    sat[(size_t)(z + 1) * (V + 1) + x + 1] = colRoof[(size_t)z * V + x] + sat[(size_t)z * (V + 1) + x + 1] + sat[(size_t)(z + 1) * (V + 1) + x] - sat[(size_t)z * (V + 1) + x];
  auto roomsNear = [&](int cx, int cz) {   // (volume x, z)
    const int x0 = std::clamp(cx - R, 0, V), x1 = std::clamp(cx + R + 1, 0, V), z0 = std::clamp(cz - R, 0, V), z1 = std::clamp(cz + R + 1, 0, V);
    if (x0 >= x1 || z0 >= z1) return false;
    return sat[(size_t)z1 * (V + 1) + x1] - sat[(size_t)z0 * (V + 1) + x1] - sat[(size_t)z1 * (V + 1) + x0] + sat[(size_t)z0 * (V + 1) + x0] > 0;
  };
  // ---- the pools: from each light, a flood through what isn't opaque, its brightness by the distance it has come
  std::vector<vec3> pool(VV, vec3(0)), poolMax(VV, vec3(0));   // (each light's sum, and the brightest one's: the nearest lamp's pool
                                                                // is its own, the others only lift it a little)
  std::vector<const RoomJob::Light*> ls;
  for (const RoomJob::Light& L : J.lights) if (roomsNear(L.p.x - M, L.p.z - M)) ls.push_back(&L);
  const ivec3 camC = J.cam - (J.lo - ivec3(M));
  std::sort(ls.begin(), ls.end(), [&](const RoomJob::Light* a, const RoomJob::Light* b) {
    const ivec3 da = a->p - camC, db = b->p - camC;
    return da.x * da.x + da.y * da.y + da.z * da.z < db.x * db.x + db.y * db.y + db.z * db.z;
  });
  if (ls.size() > (size_t)ROOM_MAX_LIGHTS) ls.resize(ROOM_MAX_LIGHTS);
  constexpr int S = 2 * R + 1;
  std::vector<i8> seen((size_t)S * S * S, -1);
  std::vector<size_t> touched;
  std::vector<ivec3> q, nq;
  static const ivec3 N6[6] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
  for (const RoomJob::Light* L : ls) {
    auto loc = [&](ivec3 c) { const ivec3 o = c - L->p + ivec3(R); return ((size_t)o.z * S + o.y) * S + o.x; };
    q.clear(); q.push_back(L->p); touched.clear();
    seen[loc(L->p)] = 0; touched.push_back(loc(L->p));
    for (int s = 0; s <= R && !q.empty(); s++) {
      nq.clear();
      for (const ivec3& c : q) {
        const ivec3 v = c - ivec3(M);
        if (v.x >= 0 && v.y >= 0 && v.z >= 0 && v.x < V && v.y < V && v.z < V) {
          const vec3 dv = vec3(c - L->p);
          const float d = std::max(std::sqrt(glm::dot(dv, dv)), 0.6f * (float)s);
          const float I = roomPoolFalloff(L->level, d);
          if (I > 0.f) { const size_t k = vi(v.x, v.y, v.z); pool[k] += L->col * I; poolMax[k] = glm::max(poolMax[k], L->col * I); }
        }
        if (s == R) continue;
        for (const ivec3& d : N6) {
          const ivec3 n = c + d;
          if (n.x < 0 || n.y < 0 || n.z < 0 || n.x >= N || n.y >= N || n.z >= N) continue;
          const size_t k = loc(n);
          if (seen[k] >= 0) continue;
          seen[k] = (i8)(s + 1); touched.push_back(k);
          if (J.solid[ci(n.x, n.y, n.z)] & 1) continue;   // (it lights the face; the copy into the wall below shows it there)
          nq.push_back(n);
        }
      }
      std::swap(q, nq);
    }
    for (size_t k : touched) seen[k] = -1;
  }
  for (size_t k = 0; k < VV; k++) pool[k] = poolMax[k] + 0.2f * (pool[k] - poolMax[k]);
  // ---- a wall, the floor, a solid prop's cell: the light of the open cells beside it, so a surface read between cells
  // takes the light of the air in front of it rather than half the dark inside the wall
  out.lo = J.lo;
  out.tex.assign((size_t)2 * V * V * V * 4, 0);
  auto texAt = [&](int half, int x, int y, int z) { return (((size_t)z * V + y) * (2 * V) + (size_t)half * V + x) * 4; };
  for (int z = 0; z < V; z++) for (int y = 0; y < V; y++) for (int x = 0; x < V; x++) {
    const size_t k = vi(x, y, z);
    vec3 eb(0), pl(0); float sun = 0, in = 0;
    if (!(J.solid[ci(x + M, y + M, z + M)] & 1)) {
      const LightRgb& L = J.rgb[k];
      eb = vec3(L.b[0], L.b[1], L.b[2]); sun = (float)max3u(L.s[0], L.s[1], L.s[2]); pl = pool[k]; in = kin[k];
    } else {
      int n = 0; float inMax = 0;
      for (const ivec3& d : N6) {
        const int xx = x + d.x, yy = y + d.y, zz = z + d.z;
        if (xx < 0 || yy < 0 || zz < 0 || xx >= V || yy >= V || zz >= V || (J.solid[ci(xx + M, yy + M, zz + M)] & 1)) continue;
        const size_t kk = vi(xx, yy, zz);
        const LightRgb& L = J.rgb[kk];
        eb += vec3(L.b[0], L.b[1], L.b[2]); sun += (float)max3u(L.s[0], L.s[1], L.s[2]); pl += pool[kk]; inMax = std::max(inMax, (float)kin[kk]);
        n++;
      }
      if (n) { eb /= (float)n; sun /= (float)n; pl /= (float)n; in = inMax; }
    }
    u8* e = &out.tex[texAt(0, x, y, z)];
    e[0] = (u8)std::lround(std::min(eb.x, 255.f)); e[1] = (u8)std::lround(std::min(eb.y, 255.f)); e[2] = (u8)std::lround(std::min(eb.z, 255.f)); e[3] = (u8)std::lround(std::min(sun, 255.f));
    u8* p = &out.tex[texAt(1, x, y, z)];
    for (int c = 0; c < 3; c++) p[c] = (u8)std::lround(std::clamp(pl[c] * 127.5f, 0.f, 255.f));
    p[3] = (u8)std::lround(in);
  }
}

// ---------------------------------------------------------------- the shaders' side, on the CPU (common.glsl)
namespace {
vec4 texel(const RoomVolume& v, int half, int x, int y, int z) {
  x = std::clamp(x, 0, V - 1); y = std::clamp(y, 0, V - 1); z = std::clamp(z, 0, V - 1);
  const u8* p = &v.tex[(((size_t)z * V + y) * (2 * V) + (size_t)half * V + x) * 4];
  return vec4(p[0], p[1], p[2], p[3]) / 255.f;
}
vec4 trilinear(const RoomVolume& v, int half, vec3 c) {   // c in cells (texel centres at i + 0.5)
  c = glm::clamp(c - vec3(0.5f), vec3(0), vec3(V - 1));
  const ivec3 i = ivec3(glm::floor(c)); const vec3 f = c - vec3(i);
  vec4 r(0);
  for (int dz = 0; dz < 2; dz++) for (int dy = 0; dy < 2; dy++) for (int dx = 0; dx < 2; dx++)
    r += texel(v, half, i.x + dx, i.y + dy, i.z + dz) * ((dx ? f.x : 1 - f.x) * (dy ? f.y : 1 - f.y) * (dz ? f.z : 1 - f.z));
  return r;
}
vec3 curveBrightness(vec3 l, float b) { const vec3 inv = vec3(1) - glm::clamp(l, vec3(0), vec3(1)); return glm::mix(l, vec3(1) - inv * inv * inv * inv, std::clamp(b, 0.f, 1.f)); }
}

RoomTap roomTap(const RoomVolume& v, vec3 pos, vec3 n) {
  RoomTap t;
  if (!v.ok()) return t;
  const vec3 c = pos + n * 0.5f - vec3(v.lo);
  if (c.x < 0 || c.y < 0 || c.z < 0 || c.x > V || c.y > V || c.z > V) return t;
  t.inside = true;
  const vec4 e = trilinear(v, 0, c), p = trilinear(v, 1, c);
  const float edge = std::clamp(std::min({c.x, c.y, c.z, V - c.x, V - c.y, V - c.z}) / 4.f, 0.f, 1.f);
  t.engine = vec3(e) * 31.875f; t.sun = e.w * 31.875f; t.pool = vec3(p) * 2.f; t.indoor = p.w * edge;
  return t;
}

// common.glsl roomShape: daylight in a room falls away from its window, the lamps light in their pools
void roomShapeCpu(vec3& sun31, vec3& block31, float k, vec3 pool) {
  if (k <= 0.004f) return;
  const float s = std::max({sun31.x, sun31.y, sun31.z}) / 31.f;
  const float d = std::max(0.f, 1.f - s) * 31.875f;
  sun31 *= glm::mix(1.f, 1.f / (1.f + d * d / 4.f), k);
  const float bm = std::max({block31.x, block31.y, block31.z}) / 31.f;
  const vec3 tail = block31 * (bm * bm * bm * 0.3f);
  block31 = glm::mix(block31, glm::max(pool * 31.f, tail), k);
}

vec3 roomLit(const RoomVolume& v, vec3 pos, vec3 n, vec3 ambient, float minLight) {
  const RoomTap t = roomTap(v, pos, n);
  vec3 sun31 = vec3(t.sun), block31 = t.engine;
  roomShapeCpu(sun31, block31, t.indoor, t.pool);
  const vec3 amb = sun31 * ambient;
  const vec3 q = glm::sqrt(amb * amb + block31 * block31);
  return glm::max(curveBrightness(glm::min(q, vec3(31.f)) / 31.f, 0.f), vec3(minLight));
}

} // namespace dq
