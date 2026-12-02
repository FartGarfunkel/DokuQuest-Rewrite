// assets/prop_hull.cpp — the hull pieces among the low-poly props (assets/prop_parts.h).
//   canopy_bay   the glass nose of the scout's cockpit tube (gen/canopy_bay.h): ten panes of glass, five facets in plan
//                by two bands in section, faintly tinted, each with a pale reflection streak, and the glass over the
//                nose running back flat to the tube's roof glass; thin light struts (the cockpit's frames) only at the
//                facets' joins, along the three rings (sill, band joint, top) and over the top, with a lit bar on each
//                join strut (amber the two flanking the centre pane, azure the rest: the paired warm and cool); the dash
//                ledge under the sill, its front a panel, a light lip.
//                Model space: the props' (its anchor cell's middle, the deck at y = -0.5), looking out along -z.
#include "assets/prop_parts.h"
#include "gen/canopy_bay.h"
#include "assets/tileset.h"

namespace dq::prop {

using namespace lpi;

int tilePaint(Kit& K, const char* tile, vec4 rect, u32 fallback, float k) {
  auto it = K.ts.index.find(tile);
  if (it == K.ts.index.end()) return K.paint(flatP(fallback, k));
  return K.paint(tileP(it->second, rect, k));
}

namespace {

vec3 at(vec2 p, float y) { return vec3(p.x, y - 0.5f, p.y); }   // the bay's frame (x, z on the floor; y up from the deck) -> model

// a ring's points moved d inward (mitred at its joins; its ends kept on the side walls' lines)
std::array<vec2, bay::N> inward(const bay::Ring& r, float d) {
  std::array<vec2, bay::N> o{};
  vec2 n[bay::N - 1], dir[bay::N - 1];
  for (int i = 0; i + 1 < bay::N; i++) { dir[i] = glm::normalize(r.p[i + 1] - r.p[i]); n[i] = vec2(-dir[i].y, dir[i].x); }
  for (int j = 1; j + 1 < bay::N; j++) o[j] = r.p[j] + d * (n[j - 1] + n[j]) / (1.f + glm::dot(n[j - 1], n[j]));
  auto end = [&](int j, int f) { const vec2 a = r.p[j] + d * n[f]; const float s = (r.p[j].x - a.x) / (std::fabs(dir[f].x) > 1e-5f ? dir[f].x : 1e-5f); return a + dir[f] * s; };
  o[0] = end(0, 0); o[bay::N - 1] = end(bay::N - 1, bay::N - 2);
  return o;
}

// a strut from a to b: across ca wide, deep along n (the glass's inward normal), chamfered
void strut(Kit& K, vec3 a, vec3 b, vec3 n, float wide, float deep, float ch, int paint, int ends) {
  const vec3 U = glm::normalize(b - a);
  const vec3 W = glm::normalize(n - U * glm::dot(n, U)), V = glm::cross(W, U);
  K.box((a + b) * 0.5f, V, W, U, vec3(wide * 0.5f, deep * 0.5f, glm::length(b - a) * 0.5f + wide * 0.3f), ch, paint, ends);   // (the kit box runs along its third axis: the strut's length; its ends the joints)
}
// a plane both ways
void both(Kit& K, vec3 a, vec3 b, vec3 c, vec3 d, int paint, vec3 n) { K.quad(a, b, c, d, paint, n); K.quad(a, b, c, d, paint, -n); }

} // namespace

void canopyBay(Kit& K) {
  using namespace bay;
  const auto& R = rings();
  const int glass = K.paint(glassP(voxRGBA(176, 212, 230))), streak = K.paint(glassP(voxRGBA(196, 216, 232)));
  const int strutP = tilePaint(K, "sk_skin_light", vec4(0, 0, 16, 16), voxRGBA(140, 147, 154));   // (light: the cockpit's frames)
  const int strutEnd = tilePaint(K, "sk_skin_light", vec4(0, 0, 16, 16), voxRGBA(169, 176, 182), 1.1f);
  const int amber = K.paint(glowP(voxRGBA(255, 180, 92))), azure = K.paint(glowP(voxRGBA(143, 214, 255)));
  const int dashFront = tilePaint(K, "sk_skin_lower_m", vec4(0, 0, 16, 16), voxRGBA(58, 64, 72));
  const int dashTop = tilePaint(K, "sk_skin_dark", vec4(0, 0, 16, 16), voxRGBA(43, 48, 54));
  const int lip = tilePaint(K, "sk_skin_light", vec4(0, 0, 16, 4), voxRGBA(169, 176, 182));
  const int roof = tilePaint(K, "sk_skin_ceil_ma", vec4(0, 0, 16, 16), voxRGBA(50, 55, 62), 0.8f);
  const int cheek = tilePaint(K, "sk_skin_dark", vec4(0, 0, 16, 16), voxRGBA(58, 64, 72));

  // ---- the glass: two bands of five panes, each a little tinted, a pale streak across it
  for (int b = 0; b < 2; b++) for (int i = 0; i + 1 < N; i++) {
    const vec3 a = at(R[b].p[i], R[b].y), c = at(R[b].p[i + 1], R[b].y), d = at(R[b + 1].p[i + 1], R[b + 1].y), e = at(R[b + 1].p[i], R[b + 1].y);
    vec3 n = glm::normalize(glm::cross(c - a, e - a)); if (n.z < 0) n = -n;   // (inward)
    both(K, a, c, d, e, glass, n);
    // the streak: a thin slanted band a fifth of the way across, a hair inside the glass
    auto P = [&](float u, float v) { return glm::mix(glm::mix(a, c, u), glm::mix(e, d, u), v) + n * 0.012f; };
    const float s0 = 0.18f + 0.07f * (float)((i * 3 + b) % 3);
    K.quad(P(s0, 0.08f), P(s0 + 0.04f, 0.08f), P(s0 + 0.29f, 0.9f), P(s0 + 0.25f, 0.9f), streak, n);
  }
  // ---- struts: up each join and each end (the joins lit), along each ring
  for (int i = 0; i < N; i++) for (int b = 0; b < 2; b++) {
    const vec3 a = at(R[b].p[i], R[b].y), c = at(R[b + 1].p[i], R[b + 1].y);
    const int f = std::min(i, N - 2);   // (a facet beside it, for its inward normal)
    const vec3 fa = at(R[b].p[f], R[b].y), fb = at(R[b].p[f + 1], R[b].y), fe = at(R[b + 1].p[f], R[b + 1].y);
    vec3 n = glm::normalize(glm::cross(fb - fa, fe - fa)); if (n.z < 0) n = -n;
    const bool join = i > 0 && i + 1 < N;
    strut(K, a, c, n, join ? 0.14f : 0.12f, 0.18f, join ? 0.03f : 0.f, strutP, strutEnd);
    {   // its lit bar on the room's side, bold, most of its length, in both bands (amber the two flanking the centre pane)
      const vec3 U = glm::normalize(c - a), W = glm::normalize(n - U * glm::dot(n, U)), V = glm::cross(W, U), m = (a + c) * 0.5f + W * 0.156f;
      const float h = glm::length(c - a) * 0.42f;
      K.quad(m - U * h - V * 0.045f, m + U * h - V * 0.045f, m + U * h + V * 0.045f, m - U * h + V * 0.045f, (i == 2 || i == 3) ? amber : azure, W);
    }
  }
  for (int b = 0; b < 3; b++) for (int i = 0; i + 1 < N; i++) {
    const vec3 a = at(R[b].p[i], R[b].y), c = at(R[b].p[i + 1], R[b].y);
    const int bb = std::min(b, 1);
    const vec3 fa = at(R[bb].p[i], R[bb].y), fb = at(R[bb].p[i + 1], R[bb].y), fe = at(R[bb + 1].p[i], R[bb + 1].y);
    vec3 n = glm::normalize(glm::cross(fb - fa, fe - fa)); if (n.z < 0) n = -n;
    // (the rings: the sill rail as deep as the joins; the band joint and the top beam slimmer, so the glass between reads as one)
    strut(K, a, c, n, b == 0 ? 0.16f : b == 1 ? 0.08f : 0.12f, b == 0 ? 0.2f : b == 1 ? 0.1f : 0.14f, 0.f, strutP, strutEnd);
    if (b != 1) {   // a lit bar along the sill rail (azure) and the top beam (amber), on the room's side
      const vec3 U = glm::normalize(c - a), W = glm::normalize(n - U * glm::dot(n, U)), V = glm::cross(W, U), m = (a + c) * 0.5f + W * (b == 0 ? 0.156f : 0.106f);
      const float h = glm::length(c - a) * 0.4f;
      K.quad(m - U * h - V * 0.035f, m + U * h - V * 0.035f, m + U * h + V * 0.035f, m - U * h + V * 0.035f, b == 0 ? azure : amber, W);
    }
  }
  // ---- the dash ledge under the sill: its top, its front down to the deck, a light lip along its edge
  {
    const auto Q = inward(R[0], LEDGE);
    for (int i = 0; i + 1 < N; i++) {
      const vec3 p0 = at(R[0].p[i], SILL), p1 = at(R[0].p[i + 1], SILL), q0 = at(Q[i], SILL), q1 = at(Q[i + 1], SILL);
      K.quad(p0, p1, q1, q0, dashTop, vec3(0, 1, 0));
      const vec3 n = glm::normalize(vec3(-(Q[i + 1].y - Q[i].y), 0, Q[i + 1].x - Q[i].x)) * (Q[i + 1].x > Q[i].x ? 1.f : -1.f);
      K.quad(q0, q1, at(Q[i + 1], 0.f), at(Q[i], 0.f), dashFront, n);
      K.quad(p0, p1, at(R[0].p[i + 1], 0.f), at(R[0].p[i], 0.f), dashFront, -n);   // (its outer face, seen from outside)
      const vec3 U = glm::normalize(q1 - q0), W = glm::normalize(n), V = glm::cross(W, U);
      K.box((q0 + q1) * 0.5f + vec3(0, 0.02f, 0) + W * 0.01f, U, V, W, vec3(glm::length(q1 - q0) * 0.5f, 0.03f, 0.035f), 0.f, lip);
    }
  }
  // ---- the glass over the nose: flat from the top ring back to the tube's roof glass, a light strut along its back edge
  // and one back from each join (the roof's frames carried on)
  {
    const float y = TOP, back = ROOF_BACK;
    for (int i = 0; i + 1 < N; i++) {
      const vec3 a = at(R[2].p[i], y), c = at(R[2].p[i + 1], y), d = at(vec2(R[2].p[i + 1].x, back), y), e = at(vec2(R[2].p[i].x, back), y);
      both(K, a, c, d, e, glass, vec3(0, -1, 0));
    }
    strut(K, at(vec2(-HALF_OUT, back), y), at(vec2(HALF_OUT, back), y), vec3(0, -1, 0), 0.12f, 0.14f, 0.f, strutP, strutEnd);
    for (int i = 0; i < N; i++) if (R[2].p[i].y < back - 0.1f)
      strut(K, at(R[2].p[i], y), at(vec2(R[2].p[i].x, back), y), vec3(0, -1, 0), 0.1f, 0.12f, 0.f, strutP, strutEnd);
  }
  // ---- the cheeks: a pane each side in the tube's side plane from the raked edge (the rings' ends, down to the deck under
  // the sill) back to the tube's glass walls, its frames: along its foot and back, a post on the cell joint between
  {
    for (int s : {0, N - 1}) {
      const float x = R[0].p[s].x, sg = x < 0 ? -1.f : 1.f;
      const vec2 e0 = R[0].p[s], e1 = R[1].p[s], e2 = R[2].p[s];
      const std::vector<vec3> P = {at(vec2(x, e0.y), 0.f), at(e0, SILL), at(e1, MID), at(e2, TOP), at(vec2(x, CHEEK_BACK), TOP), at(vec2(x, CHEEK_BACK), 0.f)};
      for (size_t i = 1; i + 1 < P.size(); i++) both(K, P[0], P[i], P[i + 1], P[i + 1], glass, vec3(sg, 0, 0));
      const vec3 n(-sg, 0, 0), up(0, 0.08f, 0);   // (the foot's struts kept on the deck)
      strut(K, P[0] + up, P[1], n, 0.12f, 0.14f, 0.f, strutP, strutEnd);
      strut(K, P[0] + up, P[5] + up, n, 0.12f, 0.14f, 0.f, strutP, strutEnd);
      strut(K, P[5] + up, P[4], n, 0.12f, 0.14f, 0.f, strutP, strutEnd);
      // (a post on the cell joint, from the deck up to the raked edge)
      const float zj = 1.5f;
      float yj = TOP;
      if (zj < e1.y) yj = SILL + (MID - SILL) * (zj - e0.y) / std::max(1e-3f, e1.y - e0.y);
      else if (zj < e2.y) yj = MID + (TOP - MID) * (zj - e1.y) / std::max(1e-3f, e2.y - e1.y);
      if (zj > e0.y) strut(K, at(vec2(x, zj), 0.08f), at(vec2(x, zj), yj), n, 0.1f, 0.12f, 0.f, strutP, strutEnd);
    }
  }
  (void)roof; (void)cheek;
}

} // namespace dq::prop
