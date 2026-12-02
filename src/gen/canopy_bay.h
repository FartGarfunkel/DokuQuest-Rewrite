// gen/canopy_bay.h — the faceted canopy bay: the glass nose of the scout's cockpit tube (the reference's corvette cockpit
// c7 head: docs/research/CORVETTE_PARTS_NOTES.md), the tube's whole width: five facets in plan (a wide centre pane, its
// corners turned back), two bands in section raked back (about 20 degrees, then 33), the sill low (0.55 over the deck) on
// a slim dash ledge, the top band's glass running on flat over the nose to the tube's roof glass, and a cheek pane each
// side from the raked edge back to the tube's glass walls (its side glass raked with the nose). The room inside is 3
// wide; the cells beside it under the cheeks are glass cells. One geometry for everything that needs it: the cockpit's template lays the cells by it (glass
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

constexpr float SILL = 0.55f, MID = 2.0f, TOP = 3.9f;  // the rings' heights: the sill, the band joint, the glass's top
constexpr float HALF = 1.5f;                            // the room's half width at the bay
constexpr float HALF_OUT = 2.5f;                        // the glass's: the tube's outer sides (its cheeks there)
constexpr float CHEEK_BACK = 2.5f;                      // where the cheeks meet the tube's glass walls (z)
constexpr float LEDGE = 0.5f;                           // the dash ledge's depth under the glass
constexpr float CEIL = 3.0f;                            // the tube's roof row's foot behind the bay
constexpr float ROOF_BACK = 2.5f;                       // where the glass over the nose meets the tube's roof glass (z)
constexpr int N = 6;                                    // points per ring: left end, left quarter join, left centre join, and the right's

struct Ring { float y; std::array<vec2, N> p; };        // p: (x, z), left to right
inline const std::array<Ring, 3>& rings() {
  static const std::array<Ring, 3> R = [] {
    auto mirror = [](vec2 j1, vec2 j2, vec2 e) { return std::array<vec2, N>{vec2(-e.x, e.y), vec2(-j2.x, j2.y), vec2(-j1.x, j1.y), j1, j2, e}; };
    std::array<Ring, 3> r;
    r[0] = {SILL, mirror({0.8f, 0.f}, {1.9f, 0.25f}, {HALF_OUT, 0.7f})};      // 1.6 wide, its corners turned back to the sides
    r[1] = {MID, mirror({0.75f, 0.55f}, {1.8f, 0.75f}, {HALF_OUT, 1.15f})};   // 21 degrees back over 1.45
    r[2] = {TOP, mirror({0.6f, 1.75f}, {1.6f, 1.9f}, {HALF_OUT, 2.2f})};      // 33 degrees back over 1.9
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
  if (std::fabs(c.x) > HALF + 0.01f) return true;        // (beside the room: under the cheeks)
  if (c.y > CEIL) return c.z < ROOF_BACK;
  if (c.y < SILL) return c.z < ringZ(rings()[0], c.x) + LEDGE;
  return c.z < glassZ(c.x, c.y);
}
// the cells the bay spans: x -2..2, y 0..3, z 0..2 from its anchor (its glass cells and the room's air among them; the
// tube's glass walls at x +-2 from z 3)
constexpr int CELLS_X = 2, CELLS_Y = 3, CELLS_Z = 2;

} // namespace dq::bay
