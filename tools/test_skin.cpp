// tools/test_skin.cpp — the rooms' low-poly skin (render/skin_mesh.h): a room of frame cells round open air gets panels on
// every face that looks into the room and nowhere else, runners along the floor, strips on the walls at waist height,
// chamfered fillets along every floor and ceiling edge; a wall knocked through loses its panel and the hole's sides get
// theirs. No GL: the quads as built.
#include "render/skin_mesh.h"
#include <cmath>
#include <cstdio>
#include <set>
#include <string>

using namespace dq;
static int passes = 0, fails = 0;
static void check(bool ok, const std::string& what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str()); (ok ? passes : fails)++; }

static vec3 mid(const SkinQuad& q) { return (q.p[0] + q.p[1] + q.p[2] + q.p[3]) * 0.25f; }
static vec3 normal(const SkinQuad& q) { vec3 n = glm::cross(q.p[1] - q.p[0], q.p[2] - q.p[0]); if (glm::length(n) < 1e-6f) n = glm::cross(q.p[2] - q.p[0], q.p[3] - q.p[0]); return glm::normalize(n); }

int main() {
  // a 5 x 4 x 7 room: frame cells 0..6 x 0..5 x 0..8, the floor's frame (y 0) a floor, the inside open air
  std::set<std::tuple<int, int, int>> holes;
  auto room = [&](ivec3 c) {
    if (c.x < 0 || c.y < 0 || c.z < 0 || c.x > 6 || c.y > 5 || c.z > 8) return (int)SKIN_AIR;   // (outside it: open)
    if (holes.count({c.x, c.y, c.z})) return (int)SKIN_AIR;
    const bool inside = c.x >= 1 && c.x <= 5 && c.y >= 1 && c.y <= 4 && c.z >= 1 && c.z <= 7;
    if (inside) return (int)SKIN_AIR;
    return c.y == 0 ? (int)SKIN_FLOOR : (int)SKIN_WALL;
  };
  auto isAir = [&](ivec3 c) { return room(c) == SKIN_AIR; };
  auto insideAir = [&](ivec3 c) { return c.x >= 1 && c.x <= 5 && c.y >= 1 && c.y <= 4 && c.z >= 1 && c.z <= 7 && !holes.count({c.x, c.y, c.z}); };
  std::vector<SkinQuad> Q;
  buildSkin(room, ivec3(0), ivec3(6, 5, 8), Q);
  check(!Q.empty(), "the room has a skin (" + std::to_string(Q.size()) + " quads)");

  // every face of a frame cell that looks into the room has quads on it
  static const ivec3 DIRS[6] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
  int faces = 0, bare = 0;
  for (int x = 0; x <= 6; x++) for (int y = 0; y <= 5; y++) for (int z = 0; z <= 8; z++) {
    const ivec3 c(x, y, z);
    if (room(c) <= 0) continue;
    for (const ivec3& d : DIRS) {
      if (!insideAir(c + d)) continue;
      faces++;
      const vec3 fc = vec3(c) + vec3(0.5f) + vec3(d) * 0.5f;   // the face's middle
      bool any = false;
      for (auto& q : Q) { const vec3 m = mid(q), r = m - fc; if (std::fabs(glm::dot(r, vec3(d))) < 0.12f && std::fabs(r.x * (1 - std::abs(d.x))) <= 0.5f && std::fabs(r.y * (1 - std::abs(d.y))) <= 0.5f && std::fabs(r.z * (1 - std::abs(d.z))) <= 0.5f) { any = true; break; } }
      if (!any) bare++;
    }
  }
  check(faces == 166 && bare == 0, "every one of the room's 166 inside faces is panelled (" + std::to_string(faces) + " faces, " + std::to_string(bare) + " bare)");
  // nothing inside the frame: every quad's middle is in the room's air (or on its boundary)
  int buried = 0;
  for (auto& q : Q) { const vec3 m = mid(q) + normal(q) * 0.01f; if (!isAir(ivec3(glm::floor(m)))) buried++; }
  check(buried == 0, "no panel faces into the frame (" + std::to_string(buried) + ")");
  // runners: glowing quads lying on the floor
  int runners = 0, strips = 0, fillets = 0;
  std::set<int> filletSides;
  for (auto& q : Q) {
    const vec3 m = mid(q), n = normal(q);
    if (q.glow && std::fabs(n.y) > 0.9f && m.y >= 1.0f && m.y < 1.1f) runners++;
    if (q.glow && std::fabs(n.y) < 0.1f && m.y >= 2.f && m.y < 3.f) strips++;
    const bool sloped = std::fabs(n.y) > 0.3f && std::fabs(n.y) < 0.95f;
    if (sloped) {
      fillets++;
      const int side = m.x < 1.5f ? 0 : m.x > 5.5f ? 1 : m.z < 1.5f ? 2 : m.z > 7.5f ? 3 : -1;
      if (side >= 0) filletSides.insert(side + (m.y < 3.f ? 0 : 4));
    }
  }
  check(runners >= 4, "glowing runners on the floor (" + std::to_string(runners) + ")");
  check(strips >= 4, "accent strips on the walls at waist height (" + std::to_string(strips) + ")");
  check(filletSides.size() == 8, "chamfered fillets along all four floor edges and all four ceiling edges (" + std::to_string(filletSides.size()) + " of 8, " + std::to_string(fillets) + " quads)");

  // a hole through the wall at x = 0: its inside face goes, the hole's own sides are panelled
  holes.insert({0, 2, 3});
  std::vector<SkinQuad> H;
  buildSkin(room, ivec3(0), ivec3(6, 5, 8), H);
  bool gone = true, sides = false;
  for (auto& q : H) {
    const vec3 m = mid(q);
    if (normal(q).x > 0.9f && std::fabs(m.x - 1.f) < 0.12f && m.y > 2.f && m.y < 3.f && m.z > 3.f && m.z < 4.f) gone = false;   // the old inside face (facing into the room)
    if (m.x > 0.f && m.x < 1.f && ((std::fabs(m.y - 2.f) < 0.12f || std::fabs(m.y - 3.f) < 0.12f) || (std::fabs(m.z - 3.f) < 0.12f || std::fabs(m.z - 4.f) < 0.12f)) && m.y > 1.9f && m.y < 3.1f && m.z > 2.9f && m.z < 4.1f) sides = true;
  }
  check(gone, "a wall knocked through has no panel left where its face was");
  check(sides, "the hole's sides are panelled");
  printf("%d passed, %d failed\n", passes, fails);
  return fails ? 1 : 0;
}
