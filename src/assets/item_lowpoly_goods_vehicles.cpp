// assets/item_lowpoly_goods_vehicles.cpp — goods built from more than their picture (see item_lowpoly_goods.h): an arrow
// (its round shaft through the flat head and fletching), and the vehicles and machines (minecarts, boats, the ships, the
// carriage, the waterwheel, the windmill): the very boxes they ride the world as (render/vehicle_parts.h), each face a
// plane painted from its tile texel for texel, the tile repeating once a block as it does on them in the world.
#include "assets/item_lowpoly_goods.h"
#include "render/vehicle_parts.h"
#include <algorithm>
#include <cmath>

namespace dq::lpg {

bool buildArrow(GCtx& C) {
  if (C.S.empty()) return false;
  const Piece& p = C.S.pieces[0];
  const Loops L = outlineOf(p, 0.55f, 44);
  if (L.empty()) return false;
  ReliefSpec s = reliefSpec("tent", p.thick, C);
  s.t = C.num("t", 0.016f); s.e = 0.004f; s.b = p.thick * 1.1f;
  relief(C, L, s, 0);
  // the shaft: round, the length of the arrow down its long line
  const float half = p.len * 0.47f, r = std::max(0.6f / p.R, C.num("shaft", 0.018f));
  C.K.shaft(vec3(p.mid - p.axis * half, 0), vec3(p.mid + p.axis * half, 0), r, r, C.face(), 6);
  return true;
}

bool buildVehicle(GCtx& C) {
  const std::vector<ModelPart> parts = vehicleItemParts(C.key);
  if (parts.empty()) return false;
  vec3 lo(1e9f), hi(-1e9f);
  for (const ModelPart& p : parts) for (int k = 0; k < 8; k++) {
    const vec3 c = p.c + p.R * (vec3(k & 4 ? 1 : -1, k & 2 ? 1 : -1, k & 1 ? 1 : -1) * p.h);
    lo = glm::min(lo, c); hi = glm::max(hi, c);
  }
  const float ext = std::max({hi.x - lo.x, hi.y - lo.y, hi.z - lo.z, 0.1f}), sc = 1.f / ext;   // (brought down to an item's size, as the voxel one)
  const vec3 mid = (lo + hi) * 0.5f;
  Kit& K = C.K;
  // a face pressed against another box's (a sail's cloth of many little boxes, a hull's planks side by side) is never
  // seen: left out
  auto straight = [](const ModelPart& p) { return p.R == mat3(1); };
  auto hidden = [&](size_t i, int f) {
    const ModelPart& p = parts[i];
    if (!straight(p)) return false;
    const int ax = f / 2; const bool pos = !(f & 1);
    const vec3 plo = p.c - p.h, phi = p.c + p.h;
    const float at = pos ? phi[ax] : plo[ax];
    for (size_t j = 0; j < parts.size(); j++) {
      if (j == i || !straight(parts[j])) continue;
      const vec3 qlo = parts[j].c - parts[j].h, qhi = parts[j].c + parts[j].h;
      if (std::fabs((pos ? qlo[ax] : qhi[ax]) - at) > 1e-4f) continue;
      bool covers = true;
      for (int a = 0; a < 3 && covers; a++) if (a != ax && (qlo[a] > plo[a] + 1e-4f || qhi[a] < phi[a] - 1e-4f)) covers = false;
      if (covers) return true;
    }
    return false;
  };
  auto lay = [&](bool big) {
  K.quads.clear();
  for (size_t pi = 0; pi < parts.size(); pi++) {
    const ModelPart& p = parts[pi];
    const vec3 h = glm::max(p.h, vec3(1e-3f));
    for (int f = 0; f < 6; f++) {
      if (big && hidden(pi, f)) continue;
      auto it = C.ts.index.find(p.tile[(size_t)f]);
      const int t = it == C.ts.index.end() ? 0 : it->second;
      const int paint = K.paint(tileP(t, vec4(0, 0, 16, 16)));
      // the face in the part's own frame (its corner at 0): a across, b up it, as render/vehicle_layer.cpp lays the tile
      const int ax = f / 2; const float sgn = (f & 1) ? -1.f : 1.f;
      const int ia = ax == 0 ? 2 : 0, ib = ax == 1 ? 2 : 1;
      const float A = 2 * h[ia], B = 2 * h[ib];
      vec3 nrm(0); nrm[ax] = sgn;
      auto world = [&](float a, float b) {
        vec3 l(0); l[ax] = sgn > 0 ? 2 * h[ax] : 0; l[ia] = a; l[ib] = b;
        return (p.c + p.R * (l - h) - mid) * sc;
      };
      // cut at each block's edge, so the tile repeats as it does in the world; a ship brought down from ten blocks long
      // to an item's size takes each face's tile once across it (a tile a block would be finer than its texels)
      if (big) {
        const float M = std::max({A, B, 1.f}), u = A / M, v = B / M;   // (the tile's own proportions kept)
        K.quad(world(0, 0), world(A, 0), world(A, B), world(0, B), paint, p.R * nrm, vec2(0, 1), vec2(u, 1), vec2(u, 1 - v), vec2(0, 1 - v));
        continue;
      }
      for (float a0 = 0; a0 < A - 1e-4f; a0 = std::floor(a0 + 1 + 1e-4f)) {
        const float a1 = std::min(A, std::floor(a0 + 1 + 1e-4f));
        for (float b0 = 0; b0 < B - 1e-4f; b0 = std::floor(b0 + 1 + 1e-4f)) {
          const float b1 = std::min(B, std::floor(b0 + 1 + 1e-4f));
          const float ca = std::floor(a0 + 1e-4f), cb = std::floor(b0 + 1e-4f);
          auto st = [&](float a, float b) { return vec2(a - ca, 1 - (b - cb)); };
          K.quad(world(a0, b0), world(a1, b0), world(a1, b1), world(a0, b1), paint, p.R * nrm, st(a0, b0), st(a1, b0), st(a1, b1), st(a0, b1));
        }
      }
    }
  }
  };
  lay(ext > 3.f);
  if (K.triangles() > LOWPOLY_ITEM_TRI_MAX) lay(true);      // (a sailboat's many small boxes: each face its tile once)
  if (K.triangles() > LOWPOLY_ITEM_TRI_MAX) return false;   // (still too many: its voxel model)
  C.fin.kind = VoxelModel::Block; C.fin.sz = 1;
  return true;
}

} // namespace dq::lpg
