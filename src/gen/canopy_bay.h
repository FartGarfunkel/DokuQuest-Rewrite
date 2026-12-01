// gen/canopy_bay.h — the faceted canopy bay: a bridge's window (docs/research/DIRECTION_NOTES.md B4). Five facets in plan
// (a centre pane 3 wide, two quarter panes turned 30 degrees, two side panes turned 60), two bands in section (the lower
// raked 20 degrees back from upright, the upper 55, running back into the roof), the sill at 0.9 over the deck, a dash
// ledge 0.6 deep under the glass. One geometry for everything that needs it: the ship designs lay the cells by it (glass
// cells, invisible and solid, in front of the glass and under the ledge; air behind), the bay's low-poly model is built on
// it (assets/prop_hull.cpp), and the tests measure its glass from the captain's seat.
//
// The bay's own frame: x across (0 the middle of its anchor cell), y up from the deck, z inward (toward the cabin): the bay
// looks out along -z. The anchor cell is the one under the middle of the centre pane's sill; a cell (cx, cy, cz) of the
// world, the anchor at (ax, ay, az) looking -z, has its middle at (cx - ax, cy - ay + 0.5, cz - az) here.
#pragma once
#include "common/common.h"
#include <array>

namespace dq::bay {

constexpr float SILL = 0.9f, MID = 2.2f, TOP = 3.55f;   // the rings' heights: the sill, the band joint, the glass's top
constexpr float HALF = 3.5f;                            // the room's half width at the bay (it meets the side walls there)
constexpr float LEDGE = 0.6f;                           // the dash ledge's depth under the glass
constexpr float CEIL = 3.0f;                            // the bridge's ceiling behind the bay
constexpr float ROOF_BACK = 3.5f;                       // where the bay's roof meets the ceiling (z)
constexpr int N = 6;                                    // points per ring: left end, left quarter join, left centre join, and the right's

struct Ring { float y; std::array<vec2, N> p; };        // p: (x, z), left to right
inline const std::array<Ring, 3>& rings() {
  static const std::array<Ring, 3> R = [] {
    auto mirror = [](vec2 j1, vec2 j2, vec2 e) { return std::array<vec2, N>{vec2(-e.x, e.y), vec2(-j2.x, j2.y), vec2(-j1.x, j1.y), j1, j2, e}; };
    std::array<Ring, 3> r;
    r[0] = {SILL, mirror({1.5f, 0.f}, {2.75f, 0.75f}, {HALF, 1.9f})};     // 3 wide, then 31 and 57 degrees back
    r[1] = {MID, mirror({1.35f, 0.47f}, {2.5f, 1.2f}, {HALF, 2.45f})};     // 20 degrees back over 1.3
    r[2] = {TOP, mirror({1.0f, 2.4f}, {1.9f, 2.75f}, {2.9f, 3.4f})};       // 55 degrees back over 1.35, closing in
    return r;
  }();
  return R;
}
// a ring's z at x (along its facets; past its ends, its end's)
inline float ringZ(const Ring& r, float x) {
  if (x <= r.p[0].x) return r.p[0].y;
  for (int i = 0; i + 1 < N; i++)
    if (x <= r.p[i + 1].x) { const float t = (x - r.p[i].x) / std::max(1e-6f, r.p[i + 1].x - r.p[i].x); return r.p[i].y + (r.p[i + 1].y - r.p[i].y) * t; }
  return r.p[N - 1].y;
}
// the glass's z at (x, y), y between the sill and the top
inline float glassZ(float x, float y) {
  const auto& R = rings();
  const int b = y < MID ? 0 : 1;
  const float t = std::clamp((y - R[b].y) / (R[b + 1].y - R[b].y), 0.f, 1.f);
  return ringZ(R[b], x) + (ringZ(R[b + 1], x) - ringZ(R[b], x)) * t;
}
// what the cell whose middle is c (the bay's frame) is: false the room's air, true glass cell (in front of the glass,
// under the dash ledge, or the roof over the bay)
inline bool solidCell(vec3 c) {
  if (c.y > CEIL) return c.z < ROOF_BACK;
  if (c.y < SILL) return c.z < ringZ(rings()[0], c.x) + LEDGE;
  return c.z < glassZ(c.x, c.y);
}
// the cells the bay spans: x -3..3, y 0..3, z 0..3 from its anchor (its glass cells and the room's air among them)
constexpr int CELLS_X = 3, CELLS_Y = 3, CELLS_Z = 3;

} // namespace dq::bay
