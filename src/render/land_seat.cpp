// render/land_seat.cpp — see render/land_seat.h.
#include "render/land_seat.h"
#include "world/world.h"
#include "world/land.h"
#include "sim/land_physics.h"
#include <algorithm>
#include <cmath>

namespace dq {

float landSeatOffset(const World& w, ivec3 at) {
  if (!w.smooth) return 0;
  // (only where land runs under it, within a row or two of its floor, as the mesher finds it: on a block or a cube, as built)
  bool seated = false;
  for (int dy : {0, 1, -1, -2}) { const int y = at.y + dy; if (landInside(w.getDens(at.x, y - 1, at.z)) && w.getDens(at.x, y, at.z) > 0) { seated = true; break; } }
  if (!seated) return 0;
  const float cx = at.x + 0.5f, cz = at.z + 0.5f;
  const float b = landSurfaceBelow(w, cx, at.y + 1.5f, cz, 3.f);
  if (!(b > -INFINITY) || b < at.y - 2.f || b > at.y + 1.5f) return 0;
  auto under = [&](float qx, float qz) { const float t = landDrawnTopBelow(w, qx, b + 0.7f, qz, 1.4f); return t > -INFINITY ? t : b; };
  const float mid = under(cx, cz);
  float low = mid;
  for (int q = 0; q < 4; q++) low = std::min(low, under(at.x + (q & 1 ? 0.96f : 0.04f), at.z + (q & 2 ? 0.96f : 0.04f)));
  return std::max(low, mid - 0.5f) - at.y;
}

}
