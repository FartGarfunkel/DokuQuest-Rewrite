// assets/creature_lowpoly_trappings.cpp — a look's own trappings on the small animals in the low-poly look (see
// creature_lowpoly_small.h): the moss on a turtle's or a spider's back, barnacles on a shell or a whale, ice and
// amethyst crystals, ferns, cobwebs, a spider's egg sac, a frog's lily pad, a cockatrice's stone crest, the harpoon in a
// scarred shark. Each is its own small piece (the rig's "v_" part: its place, its turn, its picture) set on the shaped
// surface it grows from, found by casting down onto the planes its parent was built with (Part::hit): the voxel box sat
// where its parent's box top was, which the rounded shape no longer reaches.
#include "assets/creature_lowpoly_small.h"
#include <cmath>

namespace dq::lpc::sm {
namespace {
// a trapping's frame: its own space (model pixels) to its parent's and back; its parent's up, in its own space
struct Frame { mat4 to, from; vec3 up; };
Frame frameOf(const RigPart& p) {
  mat4 r = glm::translate(mat4(1), p.pivot * 16.f);   // (as the rig poses it: y, then x, then z)
  if (p.rest.y) r = glm::rotate(r, p.rest.y, vec3(0, 1, 0));
  if (p.rest.x) r = glm::rotate(r, p.rest.x, vec3(1, 0, 0));
  if (p.rest.z) r = glm::rotate(r, p.rest.z, vec3(0, 0, 1));
  Frame F; F.to = r; F.from = glm::inverse(r); F.up = glm::normalize(vec3(F.from * vec4(0, 1, 0, 0)));
  return F;
}
// the parent's surface straight under a point of the trapping (both in the trapping's space); ok: there is some
vec3 groundUnder(const Part* parent, const Frame& F, vec3 p, bool* ok = nullptr) {
  if (ok) *ok = false;
  if (!parent) return p;
  const vec3 q = vec3(F.to * vec4(p, 1));
  const float s = parent->hit(q + vec3(0, 40, 0), vec3(0, -1, 0));
  if (s < 0) return p;
  if (ok) *ok = true;
  return vec3(F.from * vec4(q.x, q.y + 40 - s, q.z, 1));
}
int upAxis(const Frame& F) { const vec3 a = glm::abs(F.up); return a.x >= a.y && a.x >= a.z ? 0 : a.y >= a.z ? 1 : 2; }
// the face of the trapping's box that looks up (its picture is the one seen)
int upFace(const Frame& F) { const int k = upAxis(F); return (k == 0 ? 0 : k == 1 ? 2 : 4) + (F.up[k] < 0 ? 1 : 0); }
std::string texOf(const RigPart& p) { return p.tex.is_string() ? p.tex.get<std::string>() : p.tex.is_object() ? p.tex.value("all", std::string()) : ""; }

// a lumpy cushion laid over the surface (moss): a grid over the trapping's footprint (a disc of it), each point dropped
// onto the surface and raised by a dome of `thick`, its facets in the picture's colours there
void drape(Part& T, const Part* P, const Frame& F, float thick, int n) {
  const int k = upAxis(F), a = (k + 1) % 3, b = (k + 2) % 3, f = upFace(F);
  const vec3 c = (T.mn + T.mx) * 0.5f;
  const float ha = (T.mx[a] - T.mn[a]) * 0.5f, hb = (T.mx[b] - T.mn[b]) * 0.5f;
  std::vector<vec3> V((size_t)(n + 1) * (n + 1)), base(V.size());
  std::vector<u8> ok(V.size());
  for (int j = 0; j <= n; j++) for (int i = 0; i <= n; i++) {
    const float u = -1 + 2.f * i / n, v = -1 + 2.f * j / n;
    const float x = u * std::sqrt(std::max(0.f, 1 - v * v * 0.5f)), y = v * std::sqrt(std::max(0.f, 1 - u * u * 0.5f));   // (the square onto a disc)
    vec3 p = c; p[a] += x * ha; p[b] += y * hb;
    bool hit;
    const vec3 g = groundUnder(P, F, p, &hit);
    const float r2 = std::min(1.f, x * x + y * y), lump = 1 + 0.25f * std::sin(i * 2.1f + j * 1.3f);
    V[(size_t)j * (n + 1) + i] = g + F.up * (thick * (1 - r2) * lump - 0.06f);
    base[(size_t)j * (n + 1) + i] = p; ok[(size_t)j * (n + 1) + i] = hit;
  }
  for (int j = 0; j < n; j++) for (int i = 0; i < n; i++) {
    const size_t q0 = (size_t)j * (n + 1) + i, q1 = q0 + 1, q2 = q0 + n + 2, q3 = q0 + n + 1;
    if (!ok[q0] || !ok[q1] || !ok[q2] || !ok[q3]) continue;
    const vec3 q[4] = {V[q0], V[q1], V[q2], V[q3]};
    const u32 col = shadeCol(colAt(T, f, (base[q0] + base[q2]) * 0.5f), (i + j) & 1 ? 0.94f : 1.0f);
    T.flat(q, col, F.up);
  }
}
// a band round what it goes round (a cow's white belt, a collar, a wrap): a strap hugging the surface under it, found by
// looking in at it from all round its thin axis, standing a little proud of it
bool band(Part& T, const Part* P, const Frame& F) {
  if (!P) return false;
  const vec3 e = T.mx - T.mn, c = (T.mn + T.mx) * 0.5f;
  const int ax = e.x <= e.y && e.x <= e.z ? 0 : e.y <= e.z ? 1 : 2, u = (ax + 1) % 3, v = (ax + 2) % 3;
  constexpr int N = 24;
  const float off = 0.28f, rad = std::max(e[u], e[v]) * 2.f + 20.f;
  std::vector<vec3> ring[2]; int ok = 0;
  for (int side = 0; side < 2; side++) for (int i = 0; i < N; i++) {
    const float a = 6.2831853f * i / N;
    vec3 dirL(0); dirL[u] = std::cos(a); dirL[v] = std::sin(a);
    vec3 p = c; p[ax] = side ? T.mx[ax] - 0.05f : T.mn[ax] + 0.05f;
    const vec3 o = p + dirL * rad;
    const vec3 qo = vec3(F.to * vec4(o, 1)), qd = glm::normalize(vec3(F.to * vec4(-dirL, 0)));
    const float s = P->hit(qo, qd);
    vec3 hitL;
    if (s < 0) { hitL = c + dirL * vec3(e * 0.5f); hitL[ax] = p[ax]; }
    else { hitL = vec3(F.from * vec4(qo + qd * s, 1)); ok++; }
    ring[side].push_back(hitL + dirL * off);
  }
  if (ok < 2 * N) return false;   // (it doesn't go round anything: the loft instead)
  const int f = 0;
  for (int i = 0; i < N; i++) {
    const int j = (i + 1) % N;
    const vec3 q[4] = {ring[0][i], ring[0][j], ring[1][j], ring[1][i]};
    const vec3 mid = (q[0] + q[1] + q[2] + q[3]) * 0.25f;
    T.flat(q, shadeCol(colAt(T, f, mid), (i & 1) ? 0.95f : 1.f), glm::normalize(mid - c));
    // (its edges: a thin rim folded back in to the surface)
    for (int sd = 0; sd < 2; sd++) {
      const vec3 a = ring[sd][i], b = ring[sd][j], in = -glm::normalize(a - c) * off;
      const vec3 r[4] = {a, b, b + in, a + in};
      vec3 n(0); n[ax] = sd ? 1.f : -1.f;
      T.flat(r, shadeCol(colAt(T, f, a), 0.85f), n);
    }
  }
  return true;
}
// barnacles: little cones, open at the top, standing on the surface
void barnacles(Part& T, const Part* P, const Frame& F) {
  const int k = upAxis(F), a = (k + 1) % 3, b = (k + 2) % 3, f = upFace(F);
  const vec3 c = (T.mn + T.mx) * 0.5f;
  const float ha = (T.mx[a] - T.mn[a]) * 0.5f, hb = (T.mx[b] - T.mn[b]) * 0.5f, r = std::max(0.3f, std::min(ha, hb) * 0.45f);
  const float at[3][3] = {{0, 0, 1}, {0.55f, 0.35f, 0.75f}, {-0.35f, -0.5f, 0.8f}};   // where (of the footprint), how big
  for (auto& s : at) {
    vec3 p = c; p[a] += s[0] * ha; p[b] += s[1] * hb;
    const vec3 g = groundUnder(P, F, p), w = std::fabs(F.up.x) < 0.9f ? vec3(1, 0, 0) : vec3(0, 1, 0);
    const float rr = r * s[2];
    const u32 col = colAt(T, f, p);
    T.tube({{g - F.up * 0.25f, w, rr, rr, col}, {g + F.up * (rr * 1.3f), w, rr * 0.55f, rr * 0.55f, shadeCol(col, 0.8f)}}, 6, false, true);
  }
}
// crystals: pointed six-sided shards along the box's long way, out of the surface (a big one and two small)
void crystals(Part& T, const Part* P, const Frame& F) {
  const vec3 n = T.mx - T.mn;
  const int L = n.x >= n.y && n.x >= n.z ? 0 : n.y >= n.z ? 1 : 2;
  vec3 dir(0); dir[L] = F.up[L] >= 0 ? 1.f : -1.f;
  const float len = dir[L] > 0 ? T.mx[L] : -T.mn[L], r = std::min(n[(L + 1) % 3], n[(L + 2) % 3]) * 0.5f;
  const vec3 side = glm::normalize(glm::cross(dir, std::fabs(dir.x) < 0.9f ? vec3(1, 0, 0) : vec3(0, 1, 0)));
  const u32 col = T.mean(), lit = shadeCol(col, 1.06f);
  const float sz[3] = {1, 0.6f, 0.5f}, off[3] = {0, 1.4f, -1.3f};
  for (int i = 0; i < 3; i++) {
    const vec3 root = side * (r * off[i]);
    const vec3 d = glm::normalize(dir + side * (off[i] * 0.25f));
    const vec3 g = groundUnder(P, F, root);
    const float l = std::max(1.f, len * sz[i]), rr = r * sz[i];
    T.tube({{g - d * 0.4f, side, rr, rr, col}, {g + d * (l * 0.7f), side, rr, rr, lit}, {g + d * l, side, rr * 0.08f, rr * 0.08f, lit}}, 6, false, false);
  }
}
// one of the creature kit's pointed parts (tools/port/life_kit.py): a horn, a spine or a feeler tapering to its tip, or a
// crystal (a six-sided prism with a pointed end) out of the surface along the box's long way. The kit lays a cluster out
// as parts of their own (three crystals or spines down the back, a pair of horns), so each part is one piece, not a
// cluster of three like a look's own ice or amethyst
void kitSpike(Part& T, const Part* P, const Frame& F, bool prism) {
  const vec3 n = T.mx - T.mn;
  const int L = n.x >= n.y && n.x >= n.z ? 0 : n.y >= n.z ? 1 : 2;
  vec3 dir(0); dir[L] = F.up[L] >= 0 ? 1.f : -1.f;
  const float len = std::max(1.f, dir[L] > 0 ? T.mx[L] : -T.mn[L]), r = std::min(n[(L + 1) % 3], n[(L + 2) % 3]) * 0.5f;
  const vec3 side = glm::normalize(glm::cross(dir, std::fabs(dir.x) < 0.9f ? vec3(1, 0, 0) : vec3(0, 1, 0)));
  const u32 col = T.mean(), lit = shadeCol(col, 1.06f);
  bool hit;
  vec3 g = groundUnder(P, F, vec3(0), &hit);
  if (P && (!hit || glm::length(g) > std::max(1.5f, len * 0.5f))) {
    // set where the rounded body isn't (the kit's place is its box's corner: past a round bell's or head's side, the cast
    // straight down misses it or falls to its lower rim): onto the surface toward the body's middle instead
    const vec3 at = vec3(F.to * vec4(0, 0, 0, 1)), mid = (P->mn + P->mx) * 0.5f;
    if (glm::length(mid - at) > 1e-3f) {
      const vec3 d = glm::normalize(mid - at), from = at - d * 20.f;
      const float s = P->hit(from, d);
      if (s >= 0) g = vec3(F.from * vec4(from + d * s, 1));
    }
  }
  if (prism) T.tube({{g - dir * 0.4f, side, r, r, col}, {g + dir * (len * 0.7f), side, r, r, lit}, {g + dir * len, side, r * 0.08f, r * 0.08f, lit}}, 6, false, false);
  else T.tube({{g - dir * 0.4f, side, r, r, col}, {g + dir * (len * 0.5f), side, r * 0.62f, r * 0.62f, shadeCol(col, 0.95f)}, {g + dir * len, side, r * 0.06f, r * 0.06f, lit}}, 6, false, false);
}
// the kit's frill: a ribbed fan standing up behind the head across its thin box (scalloped at its rim), its foot in the head
void kitFrill(Part& T) {
  const vec3 n = T.mx - T.mn;
  const int thin = n.x <= n.y && n.x <= n.z ? 0 : n.y <= n.z ? 1 : 2, wa = thin == 0 ? 2 : 0, ha = thin == 1 ? 2 : 1;
  const float cw = (T.mn[wa] + T.mx[wa]) * 0.5f, hw = n[wa] * 0.5f, foot = T.mn[ha] + n[ha] * 0.12f, top = T.mx[ha] - n[ha] * 0.04f, mid = (T.mn[thin] + T.mx[thin]) * 0.5f;
  auto at = [&](float u, float v) { vec3 p(0); p[wa] = cw + u; p[ha] = v; p[thin] = mid; return p; };
  std::vector<vec3> O{at(0, foot)};
  const int N = 10;
  for (int i = 0; i <= N; i++) {   // (from one side round over the top to the other; every other point a rib's tip)
    const float a = PI * (0.08f + 0.84f * i / N), k = (i & 1) ? 0.84f : 0.97f;
    O.push_back(at(-std::cos(a) * hw * k, foot + std::sin(a) * (top - foot) * k));
  }
  vec3 nrm(0); nrm[thin] = 1;
  T.plate(O, nrm, std::max(0.15f, n[thin] * 0.5f), T.mean());
}
// a fern: three fronds out of the surface along the box's long way
void fern(Part& T, const Part* P, const Frame& F) {
  const vec3 n = T.mx - T.mn;
  const int thin = n.x <= n.y && n.x <= n.z ? 0 : n.y <= n.z ? 1 : 2, L = n.x >= n.y && n.x >= n.z ? 0 : n.y >= n.z ? 1 : 2, W = 3 - thin - L;
  vec3 dir(0), across(0), nrm(0); dir[L] = F.up[L] >= 0 ? 1.f : -1.f; across[W] = 1; nrm[thin] = 1;
  const float len = dir[L] > 0 ? T.mx[L] : -T.mn[L], w = n[W] * 0.5f;
  const vec3 g = groundUnder(P, F, vec3(0));
  const u32 col = T.mean();
  leaf(T, g - dir * 0.3f, g + dir * len, nrm, w * 0.45f, 0.2f, col, 0.45f);
  for (float s : {-1.f, 1.f}) leaf(T, g - dir * 0.2f, g + dir * (len * 0.75f) + across * (s * w * 0.9f), nrm, w * 0.32f, 0.2f, shadeCol(col, 0.9f), 0.45f);
}
// a cobweb: a thin sheet across the surface, cut from its picture (clear between the threads)
void cobweb(Part& T, const Part* P, const Frame& F) {
  const int k = upAxis(F), ax = (k + 1) % 3, u = ax == 0 ? 2 : 0, v = ax == 1 ? 2 : 1;
  const vec3 c = (T.mn + T.mx) * 0.5f, g = groundUnder(P, F, c);
  Loft L = loftOf(ax, {{0, 0.9f, 0.9f}, {0.5f, 1, 1}, {1, 0.9f, 0.9f}}, 0, 0, 0.5f);
  const float hb = (T.mx[u == k ? v : u] - T.mn[u == k ? v : u]) * 0.5f;
  L.bevU = u == k ? 0.02f : hb * 0.35f; L.bevV = v == k ? 0.02f : hb * 0.35f;
  L.ownBox = true; L.mn = T.mn; L.mx = T.mx;
  const float lift = glm::dot(g - c, F.up) + 0.15f;
  L.mn[k] = c[k] + F.up[k] * lift - 0.05f; L.mx[k] = c[k] + F.up[k] * lift + 0.05f;
  L.sheer = 1;
  T.loft(L);
}
// a lily pad: a flat round leaf with a notch, lying on the head
void lilyPad(Part& T, const Part* P, const Frame& F) {
  const vec3 c = (T.mn + T.mx) * 0.5f, g = groundUnder(P, F, c);
  const float R = std::min(T.mx.x - T.mn.x, T.mx.z - T.mn.z) * 0.5f, y = g.y + 0.12f;
  std::vector<vec3> O{{c.x, y, c.z}};
  for (int i = 0; i <= 11; i++) { const float a = 0.35f + (2 * PI - 0.7f) * i / 11; O.push_back({c.x + std::sin(a) * R, y, c.z + std::cos(a) * R}); }
  T.plate(O, vec3(0, 1, 0), 0.22f, T.mean());
  T.tube({{vec3(c.x, y + 0.13f, c.z), vec3(1, 0, 0), 0.08f, 0.04f, shadeCol(T.mean(), 0.85f)}, {vec3(c.x, y + 0.13f, c.z + R * 0.85f), vec3(1, 0, 0), 0.06f, 0.03f, shadeCol(T.mean(), 0.85f)}}, 3, false, true);   // (its vein)
}
// an egg sac: a round silken ball sunk a little into the back it is fixed to
void eggSac(Part& T, const Part* P, const Frame& F) {
  const vec3 c = (T.mn + T.mx) * 0.5f, h = (T.mx - T.mn) * 0.5f;
  vec3 bottom = c - F.up * glm::dot(h, glm::abs(F.up));
  const vec3 g = groundUnder(P, F, bottom);
  const vec3 shift = F.up * (glm::dot(g - bottom, F.up) - std::min(1.f, h.y * 0.4f));
  Loft L = loftOf(2, {{0, 0.7f, 0.7f}, {0.3f, 1, 1}, {0.7f, 1, 1}, {1, 0.7f, 0.7f}}, h.x * 0.7f, h.y * 0.7f);
  L.ownBox = true; L.mn = T.mn + shift; L.mx = T.mx + shift;
  L.dome[0] = L.dome[1] = 0.6f; L.puff = 0.3f;
  T.loft(L);
}
// a crest: a stone blade standing out of the crown. It spans only as far along as the surface it stands on goes (the kit
// sets three back plates along one short segment: their boxes hang past its ends), and each end's foot goes down to the
// lowest of the surface under it, across its thickness too (set by its middle alone it stood clear of a rounded body at
// its corners)
void crestBlade(Part& T, const Part* P, const Frame& F) {
  float z0 = T.mn.z, z1 = T.mx.z;
  const float th = std::max(0.3f, (T.mx.x - T.mn.x) * 0.8f);
  if (P) {   // (where along it there is surface under its middle)
    const int K = 8; float a = 1e9f, b = -1e9f;
    for (int i = 0; i <= K; i++) { const float z = z0 + (z1 - z0) * i / K; bool hit; groundUnder(P, F, vec3(0, T.mn.y, z), &hit); if (hit) { a = std::min(a, z); b = std::max(b, z); } }
    if (b - a > 0.6f) { z0 = a; z1 = b; }
  }
  const vec3 g = groundUnder(P, F, vec3(0, T.mn.y, (z0 + z1) * 0.5f));
  auto footAt = [&](float z) {
    float low = g.y - 0.6f + 0.1f;
    for (float x : {-th * 0.5f, 0.f, th * 0.5f}) { bool hit; const vec3 c = groundUnder(P, F, vec3(x, T.mn.y, z), &hit); if (hit) low = std::min(low, c.y); }
    return low - 0.1f;
  };
  const float H = T.mx.y - g.y;
  T.plate({{0, footAt(z0), z0}, {0, g.y + H * 0.55f, z0 + 0.15f}, {0, g.y + H, (z0 + z1) * 0.5f + 0.2f}, {0, g.y + H * 0.5f, z1}, {0, footAt(z1), z1}}, vec3(1, 0, 0), th, T.mean());
}
// a harpoon: an iron shaft driven into the body (its point inside), sticking out
void harpoon(Part& T, const Part* P, const Frame& F) {
  const vec3 n = T.mx - T.mn;
  const int L = n.x >= n.y && n.x >= n.z ? 0 : n.y >= n.z ? 1 : 2;
  vec3 in(0); in[L] = F.up[L] <= 0 ? 1.f : -1.f;   // (into the body: against its up)
  vec3 out = -in * (in[L] > 0 ? -T.mn[L] : T.mx[L]);
  float inner = in[L] > 0 ? T.mx[L] : -T.mn[L];
  if (P) {   // the shaft's point a little way under the surface, wherever the surface is along it
    const float s = P->hit(vec3(F.to * vec4(out, 1)), glm::normalize(vec3(F.to * vec4(in, 0))));
    if (s >= 0) inner = s - glm::length(out) + 1.2f;
  }
  const u32 col = T.mean();
  T.tube({{in * inner, vec3(0), 0.24f, 0.24f, col}, {out, vec3(0), 0.24f, 0.24f, col}}, 6, true, true);
  T.tube({{out - in * 0.0f, vec3(0), 0.34f, 0.34f, shadeCol(col, 0.85f)}, {out + in * 0.6f, vec3(0), 0.34f, 0.34f, shadeCol(col, 0.85f)}}, 6, true, true);   // (a collar)
}
// a harpoon's flights: a flat vane along the shaft, broad at the back
void flight(Part& T) {
  const vec3 n = T.mx - T.mn;
  const int thin = n.x <= n.y && n.x <= n.z ? 0 : n.y <= n.z ? 1 : 2, L = n.x >= n.y && n.x >= n.z ? 0 : n.y >= n.z ? 1 : 2, W = 3 - thin - L;
  vec3 a(0), b(0), nrm(0); a[L] = T.mx[L] - 0.1f; b[L] = T.mn[L] + 0.1f; nrm[thin] = 1;
  leaf(T, a, b, nrm, n[W] * 0.48f, std::max(0.15f, n[thin] * 0.6f), T.mean(), 0.7f);
}
} // namespace

void shapeTrappings(Build& B, bool onlyBands) {
  for (const RigPart& rp : B.M.parts) {
    if (rp.name.rfind("v_", 0) != 0 || rp.parent < 0) continue;
    if (onlyBands && rp.name.rfind("v_ring", 0) != 0 && rp.name.rfind("v_band", 0) != 0) continue;
    if (B.isShaped(B.M.find(rp.name))) continue;   // (shaped already: a kit creature's plan shaper may have called this first)
    const RigPart& par = B.M.parts[rp.parent];
    Part* T = B.part(rp.name);
    if (!T) continue;
    if (par.name.rfind("v_", 0) == 0) { flight(*T); continue; }   // (a piece of another trapping: the harpoon's flights)
    const Part* P = B.part(par.name);   // (shaped already: its planes are there to land on)
    const Frame F = frameOf(rp);
    const std::string tx = texOf(rp);
    const bool kit = !B.M.lowPolyAs.empty();   // (a kit creature: its parts known by name, tools/port/life_kit.py)
    if (kit && (rp.name.rfind("v_horn", 0) == 0 || rp.name.rfind("v_spine", 0) == 0 || rp.name.rfind("v_feeler", 0) == 0)) kitSpike(*T, P, F, false);
    else if (kit && rp.name.rfind("v_crystal", 0) == 0) kitSpike(*T, P, F, true);
    else if (kit && rp.name.rfind("v_frill", 0) == 0) kitFrill(*T);
    else if (tx.find("iron") != std::string::npos) harpoon(*T, P, F);
    else if (tx.find("moss") != std::string::npos) drape(*T, P, F, 0.7f, 4);
    else if (tx.find("prismarine") != std::string::npos || tx.find("calcite") != std::string::npos) barnacles(*T, P, F);
    else if (tx.find("ice") != std::string::npos || tx.find("amethyst") != std::string::npos || rp.name.rfind("v_crystal", 0) == 0) crystals(*T, P, F);
    else if (tx.find("fern") != std::string::npos) fern(*T, P, F);
    else if (tx.find("cobweb") != std::string::npos) cobweb(*T, P, F);
    else if (tx.find("lily") != std::string::npos) lilyPad(*T, P, F);
    else if ((rp.name.rfind("v_ring", 0) == 0 || rp.name.rfind("v_band", 0) == 0) && band(*T, P, F)) {}
    else if (rp.name.rfind("v_sac", 0) == 0) eggSac(*T, P, F);
    else if (rp.name.rfind("v_crest", 0) == 0) crestBlade(*T, P, F);
    // the creature kit's other parts: shoulder crystals pointed; back plates and sails blades along the back; a cap of
    // fungus or a tail's club draped round what holds it
    else if (kit && tx.find("crystal") != std::string::npos) kitSpike(*T, P, F, true);
    else if (kit && (rp.name.rfind("v_plate", 0) == 0 || rp.name.rfind("v_sail", 0) == 0)) crestBlade(*T, P, F);
    else drape(*T, P, F, 0.6f, 3);
  }
}

} // namespace dq::lpc::sm
