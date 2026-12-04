// gen/ship_volume.cpp — see ship_volume.h.
#include "gen/ship_volume.h"
#include "gen/canopy_bay.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace dq {
namespace {

constexpr float LEDGE = 0.1f;   // a span whose foot is this near its room's floor stands on the floor (a slope's first hair)
constexpr float DECK = 0.15f;   // a room's floor this near the deck is the deck's top (the room cells' own floor)

void push(std::vector<vec2>& out, float a, float b) { if (b > a + 1e-4f) out.push_back(vec2(a, b)); }

// a measured room's spans on the upright line at (x, z), its own frame: the room's inner section there, and its round
// doorway through the bulkhead
void roomSpans(const mshape::Shape& s, float x, float z, float dy, std::vector<vec2>& out) {
  std::vector<vec2> half;
  if (mshape::sectionAt(s, z, true, half) && half.size() >= 2) {
    const std::vector<vec2> P = mshape::fullSection(half);
    float ys[64]; int n = 0;
    for (size_t i = 0, j = P.size() - 1; i < P.size() && n < 64; j = i++) {
      const vec2 a = P[i], b = P[j];
      if ((a.x > x) != (b.x > x)) ys[n++] = a.y + (x - a.x) * (b.y - a.y) / (b.x - a.x);
    }
    std::sort(ys, ys + n);
    const float floorY = half[0].y;   // (the bottom facet, across between the keel's corners)
    for (int k = 0; k + 1 < n; k += 2) {
      if (ys[k] > floorY + LEDGE) continue;   // (up a wall's slope from the floor's edge: the wall's)
      push(out, (floorY <= DECK ? 0.f : ys[k]) + dy, ys[k + 1] + dy);
    }
  }
  if (s.door) {   // (mshape::insideDoor's: the round doorway through the bulkhead, over the deck)
    const float a = (z - s.zFlange) * s.dir;
    if (a >= -1e-4f && a <= s.bulkhead + 1e-4f && std::fabs(x) < s.doorR) {
      const float h = std::sqrt(s.doorR * s.doorR - x * x);
      float lo = s.doorY - h;
      if (lo < LEDGE) lo = 0;   // (its sill on the deck)
      push(out, lo + dy, s.doorY + h + dy);
    }
  }
}

// the canopy bay's spans (gen/canopy_bay.h: its room behind the glass and over the dash ledge, its cells only): its shape
// is a point's test, so the line is walked and each change of side found closely
void baySpans(float bz, float x, float z, std::vector<vec2>& out) {
  const float fz = z - bz - 0.5f;   // (the bay's frame: z inward from its anchor cell's middle)
  if (std::fabs(x) > bay::CELLS_X + 0.5f || fz < -0.5f || fz > bay::CELLS_Z + 0.5f) return;
  auto open = [&](float y) { return !bay::solidCell(vec3(x, y, fz)); };
  const float top = bay::CELLS_Y + 1.f, step = 1.f / 32.f;
  float runLo = 0; bool in = open(0.001f);
  auto edge = [&](float a, float b) { const bool wa = open(a); for (int k = 0; k < 10; k++) { const float m = (a + b) * 0.5f; (open(m) == wa ? a : b) = m; } return (a + b) * 0.5f; };
  for (float y = step; y <= top + 1e-4f; y += step) {
    const bool o = open(std::min(y, top - 0.001f));
    if (o == in) continue;
    const float e = edge(y - step, y);
    if (o) runLo = e;
    else if (runLo <= LEDGE) push(out, 0.f, e);   // (a run up from the deck; one over the dash ledge is the dash's)
    in = o;
  }
  if (in && runLo <= LEDGE) push(out, 0.f, top);
}

} // namespace

void ShipVolume::addRoom(const mshape::Shape& s, ivec3 off) {
  if (s.st.size() < 2) return;
  Room r; r.s = s; r.off = vec2((float)off.x, (float)off.y);
  r.zlo = std::min({s.zBack(), s.zNose(), s.zFlange}); r.zhi = std::max({s.zBack(), s.zNose(), s.zFlange});
  for (const mshape::Station& t : s.st) for (const vec2& q : t.out) { r.xr = std::max(r.xr, std::fabs(q.x)); r.ytop = std::max(r.ytop, q.y); }
  lo = glm::min(lo, vec3(r.off.x - r.xr, r.off.y, r.zlo)); hi = glm::max(hi, vec3(r.off.x + r.xr, r.off.y + r.ytop, r.zhi));
  rooms.push_back(std::move(r));
}

void ShipVolume::addBay(int z) {
  Bay b; b.z = (float)z;
  bays.push_back(b);
  lo = glm::min(lo, vec3(-bay::CELLS_X - 0.5f, 0.f, b.z)); hi = glm::max(hi, vec3(bay::CELLS_X + 0.5f, bay::CELLS_Y + 1.f, b.z + bay::CELLS_Z + 1.f));
}

void ShipVolume::spans(float x, float z, std::vector<vec2>& out) const {
  out.clear();
  if (z < lo.z - 0.01f || z > hi.z + 0.01f || x < lo.x - 0.01f || x > hi.x + 0.01f) return;
  for (const Room& r : rooms) {
    if (z < r.zlo - 0.01f || z > r.zhi + 0.01f || std::fabs(x - r.off.x) > r.xr + 0.01f) continue;
    roomSpans(r.s, x - r.off.x, z, r.off.y, out);
  }
  for (const Bay& b : bays) baySpans(b.z, x, z, out);
  if (out.size() < 2) return;
  std::sort(out.begin(), out.end(), [](vec2 a, vec2 b) { return a.x < b.x; });
  size_t k = 0;
  for (size_t i = 1; i < out.size(); i++) {
    if (out[i].x <= out[k].y + 1e-4f) out[k].y = std::max(out[k].y, out[i].y);
    else out[++k] = out[i];
  }
  out.resize(k + 1);
}

bool ShipVolume::inside(vec3 p) const {
  static thread_local std::vector<vec2> sp;
  spans(p.x, p.z, sp);
  for (const vec2& s : sp) if (p.y >= s.x && p.y <= s.y) return true;
  return false;
}

bool ShipVolume::insideDrawn(vec3 p) const {
  for (const Room& r : rooms) {
    const vec3 q = p - vec3(r.off.x, r.off.y, 0.f);
    if (mshape::insideRoom(r.s, q) || mshape::insideDoor(r.s, q)) return true;
  }
  for (const Bay& b : bays) {
    const vec3 f(p.x, p.y, p.z - b.z - 0.5f);
    if (std::fabs(f.x) <= bay::CELLS_X + 0.5f && f.y >= 0 && f.y <= bay::CELLS_Y + 1.f && f.z >= -0.5f && f.z <= bay::CELLS_Z + 0.5f && !bay::solidCell(f)) return true;
  }
  return false;
}

std::string ShipVolume::describe(float x, float z) const {
  std::vector<vec2> sp;
  spans(x, z, sp);
  std::string o = "spans";
  char b[96];
  for (const vec2& v : sp) { std::snprintf(b, sizeof b, " [%.2f %.2f]", v.x, v.y); o += b; }
  for (size_t i = 0; i < rooms.size(); i++) {
    const Room& r = rooms[i];
    std::vector<vec2> half;
    if (z < r.zlo || z > r.zhi || !mshape::sectionAt(r.s, z, true, half)) continue;
    std::snprintf(b, sizeof b, "; room %d (z %.2f..%.2f, off %.1f %.1f):", (int)i, r.zlo, r.zhi, r.off.x, r.off.y); o += b;
    for (const vec2& q : half) { std::snprintf(b, sizeof b, " (%.2f %.2f)", q.x, q.y); o += b; }
  }
  return o;
}

} // namespace dq
