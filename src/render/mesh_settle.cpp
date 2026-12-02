// render/mesh_settle.cpp — the settlements' roofs as low-poly shapes (gen/settlements.h lays them; blocks.json
// "organicShape" settle_roof, one block to a roof picture: roof tiles, dark tiles, thatch, moss, copper, slate, clay, sea
// stone). A roof cell is one cell of a pitched roof: its slope (a block up a block across, or half that) falling the way
// its meta says, a board's thickness under it with the roof's boards seen from inside, a fascia board along the eave, a
// ridge cap along the top, and at the building's two gable ends the slope carried a little past the wall with a barge
// board, the gable's triangle closed under it in the boards. The roof's picture is laid a block to a picture, as the
// pack's blocks are; the cell's own light is none (it keeps the sky out), so its top takes the light over it and its
// underside the room's.
#include "render/mesh_organic.h"
#include "render/mesh_organic_kit.h"
#include "gen/settlements.h"
#include "world/dirs.h"

namespace dq {

using namespace okit;

namespace {

// a quad facing nOut (its corners in any order round it), each corner's place in the picture
void quadOut(Plant& P, vec3 p[4], vec2 uv[4], vec3 nOut, float shadeK = 1.f) {
  const vec3 cr = glm::cross(p[1] - p[0], p[3] - p[0]);
  if (glm::dot(cr, nOut) > 0) { std::swap(p[1], p[3]); std::swap(uv[1], uv[3]); }   // (the kit's order: its cross product into the solid)
  MV v[4];
  const vec3 n = glm::normalize(nOut + vec3(1e-6f));
  for (int k = 0; k < 4; k++) v[3 - k] = {p[k], uv[k], P.L.sk, P.L.bl, shadeOf(n) * shadeK, (u8)0};
  P.c.quad(P.d, v, P.tile, NORMAL_NONE, (u8)Mat::NoRelief);
}
constexpr float E = 0.5f / 32.f;
vec2 tuv(float u, float v) { return vec2(E + (1 - 2 * E) * std::clamp(u, 0.f, 1.f), E + (1 - 2 * E) * std::clamp(v, 0.f, 1.f)); }

}  // namespace

bool settleShapeKnown(const std::string& s) { return s == "settle_roof"; }

bool emitSettleShape(MeshCtx& c, std::vector<ChunkVertex>& d, const BlockDef& b, const std::string& shape, int x, int y, int z) {
  if (shape != "settle_roof") return false;
  const int under = b.faces[0], roof = b.faces[2] >= 0 ? b.faces[2] : under, trim = b.faces[3] >= 0 ? b.faces[3] : under;
  const u8 m = c.metaAt(x, y, z);
  const int fall = m & 3, piece = (m >> 2) & 3;
  const bool eave = m & ROOF_EAVE, endL = m & ROOF_END_L, endR = m & ROOF_END_R, half = m & ROOF_HALF;
  const vec3 f((float)DIRX[fall], 0, (float)DIRZ[fall]);                        // toward the low side
  const vec3 l((float)DIRX[(fall + 3) & 3], 0, (float)DIRZ[(fall + 3) & 3]);   // its left
  const vec3 up(0, 1, 0), o(x + 0.5f, (float)y, z + 0.5f);
  // its light: the top's from over it (and the low side's, where the sky comes in under the next cell's eave); the
  // underside's from the room under it
  const Lit Ltop{(float)std::max(c.skyAt(x, y + 1, z), c.skyAt(x + DIRX[fall], y, z + DIRZ[fall])), (float)std::max(c.blAt(x, y + 1, z), c.blAt(x + DIRX[fall], y, z + DIRZ[fall]))};
  const Lit Lund{(float)std::max(c.skyAt(x, y - 1, z), c.skyAt(x - DIRX[fall], y, z - DIRZ[fall])), (float)std::max(c.blAt(x, y - 1, z), c.blAt(x - DIRX[fall], y, z - DIRZ[fall]))};
  Plant T{c, d, roof, Ltop, (float)y}, U{c, d, under, Lund, (float)y}, Tr{c, d, trim, Ltop, (float)y};
  const float th = 0.16f;                                                // the roof's thickness, upright
  const float ext = 0.28f;                                               // past the gable wall
  const float tL = endL ? 0.5f + ext : 0.5f, tR = endR ? -0.5f - ext : -0.5f;   // (t: across, + to its left)
  auto P = [&](float s, float t, float h) { return o + f * s + l * t + up * h; };
  // the slope's height at s (-0.5 its high edge, +0.5 its low edge)
  auto H = [&](float s) -> float {
    switch (piece) {
      case ROOF_FULL: return 0.5f - s;
      case ROOF_LOW: return (0.5f - s) * 0.5f;
      case ROOF_HIGH: return 0.5f + (0.5f - s) * 0.5f;
      default: { const float base = half ? 0.5f : 0.f, cap = eave ? 0.25f : 0.5f; return base + cap * (1 - 2 * std::fabs(s)); }
    }
  };
  const float sLow = 0.5f + (eave && piece != ROOF_RIDGE ? 0.12f : 0.f);   // (an eave reaches a little further out)
  const float slope = piece == ROOF_FULL ? 1.f : piece == ROOF_RIDGE ? (eave ? 0.5f : 1.f) : 0.5f;
  auto Hx = [&](float s) { return s > 0.5f ? H(0.5f) - (s - 0.5f) * slope : H(s); };
  // one sloping plate from s0 to s1 (s0 above s1): its top in the roof's picture, its underside in the boards
  auto plate = [&](float s0, float s1, bool capEdge) {
    const vec3 nTop = glm::normalize(up + f * (s1 > s0 ? slope : -slope));
    vec3 q[4] = {P(s0, tR, Hx(s0)), P(s0, tL, Hx(s0)), P(s1, tL, Hx(s1)), P(s1, tR, Hx(s1))};
    const float v0 = (s0 + 0.5f), v1 = (s1 + 0.5f);
    const float a0 = std::min(v0, v1), a1 = std::max(v0, v1);
    vec2 uv[4] = {tuv(0, a0), tuv(1, a0), tuv(1, a1), tuv(0, a1)};
    if (s1 < s0) { uv[0] = tuv(0, a1); uv[1] = tuv(1, a1); uv[2] = tuv(1, a0); uv[3] = tuv(0, a0); }
    quadOut(T, q, uv, nTop);
    vec3 w[4] = {P(s0, tR, Hx(s0) - th), P(s0, tL, Hx(s0) - th), P(s1, tL, Hx(s1) - th), P(s1, tR, Hx(s1) - th)};
    vec2 uw[4] = {tuv(0, 0), tuv(1, 0), tuv(1, 1), tuv(0, 1)};
    quadOut(U, w, uw, -nTop, 0.9f);
    // its edges: the barge boards at the gable ends, the fascia at the eave
    if (endL || endR) for (const float t : {tL, tR}) {
      if ((t == tL && !endL) || (t == tR && !endR)) continue;
      vec3 e[4] = {P(s0, t, Hx(s0) + 0.03f), P(s1, t, Hx(s1) + 0.03f), P(s1, t, Hx(s1) - th - 0.06f), P(s0, t, Hx(s0) - th - 0.06f)};
      vec2 ue[4] = {tuv(0, 0.4f), tuv(1, 0.4f), tuv(1, 0.6f), tuv(0, 0.6f)};
      quadOut(Tr, e, ue, l * (t > 0 ? 1.f : -1.f));
    }
    if (capEdge) {
      const float s = s1;
      vec3 e[4] = {P(s, tR, Hx(s) + 0.02f), P(s, tL, Hx(s) + 0.02f), P(s, tL, Hx(s) - th - 0.05f), P(s, tR, Hx(s) - th - 0.05f)};
      vec2 ue[4] = {tuv(0, 0.3f), tuv(1, 0.3f), tuv(1, 0.7f), tuv(0, 0.7f)};
      quadOut(Tr, e, ue, f * (s1 > s0 ? 1.f : -1.f));
    }
  };
  if (piece == ROOF_RIDGE) {
    plate(0.f, 0.5f, false); plate(0.f, -0.5f, false);
    // the ridge cap: a board along its top, a little proud of it
    const float hp = H(0.f) + 0.05f;
    vec3 a[4] = {P(-0.09f, tR, hp - 0.05f), P(-0.09f, tL, hp - 0.05f), P(0.f, tL, hp + 0.02f), P(0.f, tR, hp + 0.02f)};
    vec2 ua[4] = {tuv(0, 0.2f), tuv(1, 0.2f), tuv(1, 0.5f), tuv(0, 0.5f)};
    quadOut(Tr, a, ua, glm::normalize(up - f));
    vec3 bq[4] = {P(0.09f, tR, hp - 0.05f), P(0.09f, tL, hp - 0.05f), P(0.f, tL, hp + 0.02f), P(0.f, tR, hp + 0.02f)};
    vec2 ub[4] = {tuv(0, 0.5f), tuv(1, 0.5f), tuv(1, 0.8f), tuv(0, 0.8f)};
    quadOut(Tr, bq, ub, glm::normalize(up + f));
  } else {
    plate(-0.5f, sLow, eave);
  }
  // the gable closed under the slope at the building's end (not over the eave: no wall stands there): this cell is the
  // gable wall's, so its outer face on the end's side and its inner face on the other, each lit from its own side
  if ((endL || endR) && !(eave && piece != ROOF_RIDGE)) for (const int side : {1, -1}) {
    if ((side > 0 && !endL) || (side < 0 && !endR)) continue;
    const int ox = (int)l.x * side, oz = (int)l.z * side;
    const Lit Lout{(float)c.skyAt(x + ox, y, z + oz), (float)c.blAt(x + ox, y, z + oz)}, Lin{(float)c.skyAt(x - ox, y, z - oz), (float)std::max(c.blAt(x - ox, y, z - oz), c.blAt(x, y - 1, z))};
    Plant Go{c, d, under, Lout, (float)y}, Gi{c, d, under, Lin, (float)y};
    const int n = piece == ROOF_RIDGE ? 2 : 1;
    for (int k = 0; k < n; k++) {
      const float s0 = piece == ROOF_RIDGE ? (k ? 0.f : -0.5f) : -0.5f, s1 = piece == ROOF_RIDGE ? (k ? 0.5f : 0.f) : 0.5f;
      const float h0 = std::max(0.f, H(s0) - th * 0.5f), h1 = std::max(0.f, H(s1) - th * 0.5f);
      if (h0 < 0.01f && h1 < 0.01f) continue;
      for (const bool outer : {true, false}) {
        const float t = outer ? 0.5f * side : -0.5f * side;
        vec3 q[4] = {P(s0, t, 0), P(s1, t, 0), P(s1, t, h1), P(s0, t, h0)};
        vec2 uq[4] = {tuv(s0 + 0.5f, 1), tuv(s1 + 0.5f, 1), tuv(s1 + 0.5f, 1 - h1), tuv(s0 + 0.5f, 1 - h0)};
        quadOut(outer ? Go : Gi, q, uq, l * (float)(outer ? side : -side), outer ? 1.f : 0.85f);
      }
    }
  }
  return true;
}

}  // namespace dq
