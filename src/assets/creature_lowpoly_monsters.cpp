// assets/creature_lowpoly_monsters.cpp — the monsters in the low-poly look (see creature_lowpoly.h): the slimes (a soft
// rounded jelly round its core and face; the magma slime a stack of crust plates round a glowing core; the swets drops;
// the slider's and the sentry's stone a squarer block; the mimic a chest with teeth and a tongue), the ghast (a big
// rounded body, tentacles hanging and waving to their tips), the zephyr (a cloud of rounded puffs round its face), the
// shulker (a domed shell lid over a bowl, a round head inside), the end crystal (two frames of glowing bars round a
// faceted crystal, on a plinth), the wisps (a glowing rounded core among their rods), the whirlwinds (a funnel among
// rounded puffs of cloud) and the skull (a skull among bones); the helpers the monsters share
// (creature_lowpoly_monsters.h), and the list of every monster shaped (monsterSpecies: with the wraiths, the ghost, the
// pumpkin creature and the aechor plant in _spirits.cpp, the fuselings in _fuse.cpp, the wither in _wither.cpp).
// Each part is shaped from its rig box and painted from its own pictures; glowing parts keep glowing (their pictures'
// texels marked, creature_lowpoly.h LOWPOLY_GLOW_TEXEL, or their sculpted pieces in glowing colours). A look's own
// trappings ("v_": moss, crystals, a bone inside) are set on the shaped surface (creature_lowpoly_trappings.cpp).
#include "assets/creature_lowpoly_monsters.h"
#include "assets/creature_lowpoly_kit.h"
#include <cmath>
#include <algorithm>

namespace dq::lpc::mon {

// ------------------------------------------------------------------ shared helpers
int longAxis(vec3 n) {
  int a = 1;
  for (int k : {2, 0}) if (n[k] > n[a] * 1.08f) a = k;
  if (a == 0 && n[2] >= n[0] / 1.08f) a = 2;
  return a;
}
int thinAxis(vec3 n) { return n.x <= n.y && n.x <= n.z ? 0 : n.y <= n.z ? 1 : 2; }

namespace {
float lumOf(u32 c) { return (c & 255) * 0.299f + ((c >> 8) & 255) * 0.587f + ((c >> 16) & 255) * 0.114f; }
float vividOf(u32 c) {
  const int r = c & 255, g = (c >> 8) & 255, b = (c >> 16) & 255;
  return (std::max({r, g, b}) - std::min({r, g, b})) * 1.5f + lumOf(c) * 0.5f;
}
template <class F> void eachTexel(const Part& P, int face, F fn) {
  for (int f = face < 0 ? 0 : face; f <= (face < 0 ? 5 : face); f++)
    for (int j = 0; j < 32; j++) for (int i = 0; i < 32; i++) {
      const u32 c = P.texel(f, (i + 0.5f) / 32, (j + 0.5f) / 32);
      if (c) fn(voxRGBA(c & 255, (c >> 8) & 255, (c >> 16) & 255));
    }
}
template <class K> u32 best(const Part& P, int face, K key) {
  u32 b = P.mean(); float bk = -1e9f;
  eachTexel(P, face, [&](u32 c) { const float k = key(c); if (k > bk) { bk = k; b = c; } });
  return b;
}
} // namespace
u32 darkest(const Part& P, int face) { return best(P, face, [](u32 c) { return -lumOf(c); }); }
u32 lightest(const Part& P, int face) { return best(P, face, [](u32 c) { return lumOf(c); }); }
u32 vividest(const Part& P, int face) { return best(P, face, [](u32 c) { return vividOf(c); }); }

Loft lumpLoft(const Part& P, const Lump& s) {
  const vec3 n = glm::max(P.mx - P.mn, vec3(1e-3f)), h = n * 0.5f;
  Loft L; L.axis = s.axis >= 0 ? s.axis : longAxis(n);
  const int a = L.axis, u = a == 0 ? 2 : 0, v = a == 1 ? 2 : 1;
  L.bevU = std::max(0.05f, s.bev * h[u]); L.bevV = std::max(0.05f, s.bev * h[v]); L.round = s.round;
  L.puff = s.puff;
  const float e = std::min(0.3f, std::max(0.12f, 1.2f / n[a]));   // (where the ends' rounding starts)
  const float e0 = s.flat[0] ? std::max(s.ends, 0.97f) : s.ends, e1 = s.flat[1] ? std::max(s.ends, 0.97f) : s.ends;
  L.keys = {{0, e0, e0, 0, 0, s.wTop, s.wBot}, {e, 1, 1, 0, 0, s.wTop, s.wBot}, {1 - e, 1, 1, 0, 0, s.wTop, s.wBot}, {1, e1, e1, 0, 0, s.wTop, s.wBot}};
  for (int k = 0; k < 2; k++) L.dome[k] = s.flat[k] ? 0 : s.dome * h[a];
  return L;
}
void lump(Part& P, const Lump& s) { P.loft(lumpLoft(P, s)); }

void faceLump(Part& P, float bev, float back, float dome, float puff) {
  const vec3 h = half(P);
  Loft L; L.axis = 2; L.round = 1;
  L.bevU = std::max(0.1f, bev * h.x); L.bevV = std::max(0.1f, bev * h.y); L.puff = puff;
  const float e = std::min(0.25f, 1.5f / std::max(0.5f, 2 * h.z));
  L.keys = {{0, 0.97f, 0.97f}, {e, 1, 1}, {0.78f, 1, 1}, {1, back, back}};
  L.dome[1] = dome * std::min({h.x, h.y, h.z}) * 0.3f;
  P.loft(L);
}

void tile(Part& P, vec3 out, float sink, int sheer) {
  const vec3 n = glm::max(P.mx - P.mn, vec3(1e-3f));
  const int k = thinAxis(n), u = k == 0 ? 2 : 0, v = k == 1 ? 2 : 1;
  Loft L; L.axis = k; L.ownBox = true; L.mn = P.mn; L.mx = P.mx; L.sheer = sheer;
  if (out[k] >= 0) L.mn[k] -= sink; else L.mx[k] += sink;
  L.bevU = std::min(0.3f, n[u] * 0.18f); L.bevV = std::min(0.3f, n[v] * 0.18f); L.round = 0.5f;
  L.keys = {{0, 1, 1}, {1, 1, 1}};
  P.loft(L);
}

void sheet(Part& P, float wave) {
  const vec3 n = glm::max(P.mx - P.mn, vec3(1e-3f));
  const int k = thinAxis(n);
  int l = (k + 1) % 3, w = (k + 2) % 3;
  if (n[w] > n[l]) std::swap(l, w);
  Loft L; L.axis = l; L.sheer = 1;
  const int u = l == 0 ? 2 : 0;
  L.bevU = u == k ? 0.02f : n[u] * 0.12f; L.bevV = u == k ? n[3 - l - u] * 0.12f : 0.02f; L.round = 0.5f;
  auto off = [&](float o) { Key q{0}; if (u == k) q.ou = o; else q.ov = o; return q; };
  const bool far = std::fabs(P.mx[l]) >= std::fabs(P.mn[l]);   // (narrowing to its free end, rounded at its root)
  for (float t : {0.f, 0.33f, 0.66f, 1.f}) {
    Key q = off(t == 0.33f ? wave : t == 0.66f ? -wave : 0);
    const float tf = far ? t : 1 - t, w = tf == 0 ? 0.9f : tf == 1 ? 0.7f : 1.f;   // (tf: from its root)
    q.t = t; q.su = u == k ? 1 : w; q.sv = u == k ? w : 1;
    L.keys.push_back(q);
  }
  L.cap[0] = L.cap[1] = true;
  P.loft(L);
}

void blades(Part& P, int nb, bool bloom) {
  const vec3 n = glm::max(P.mx - P.mn, vec3(1e-3f)), c = mid(P);
  const int l = longAxis(n), e1 = (l + 1) % 3, e2 = (l + 2) % 3;
  const bool far = std::fabs(P.mx[l]) >= std::fabs(P.mn[l]);   // (its root: the end at its pivot)
  vec3 root = c, d(0); root[l] = far ? P.mn[l] : P.mx[l]; d[l] = far ? 1.f : -1.f;
  const float len = n[l], spread = std::max(n[e1], n[e2]) * 0.5f;
  const u32 bl = bloom ? vividest(P) : 0;
  for (int i = 0; i < nb; i++) {
    const float a = 2 * PI * i / nb + 0.4f, k = 0.75f + 0.25f * ((i * 7) % 4) / 3.f;
    vec3 s(0); s[e1] = std::cos(a) * std::max(n[e1], 0.6f) * 0.5f; s[e2] = std::sin(a) * std::max(n[e2], 0.6f) * 0.5f;
    if (glm::length(s) < 1e-3f) s[e1] = 0.3f;
    const vec3 tip = root + d * (len * k) + s * 1.1f;
    vec3 t(0); t[e1] = -std::sin(a); t[e2] = std::cos(a);
    const vec3 dir = tip - root, nrm = glm::cross(dir, t);
    const u32 col = sm::colAt(P, e1 * 2, root + (tip - root) * 0.5f);
    sm::leaf(P, root - d * 0.2f, tip, glm::dot(nrm, nrm) > 1e-6f ? nrm : vec3(0, 0, 1), std::max(0.25f, spread * 0.45f), 0.14f, col, 0.4f);
    if (bloom) sm::limb(P, {tip - dir * 0.08f, tip + dir * 0.06f}, std::max(0.3f, spread * 0.4f), 0.2f, bl, 5);
  }
}

void spike(Part& P, float tip) { Gen g; g.bev = 0.45f; g.round = 1; g.tip = tip; generic(P, g); }

// ------------------------------------------------------------------ a look's own growths
namespace {
// a growth's space -> its parent's, as the rig poses it (y, then x, then z)
mat4 toParent(const RigPart& p) {
  mat4 r = glm::translate(mat4(1), p.pivot * 16.f);
  if (p.rest.y) r = glm::rotate(r, p.rest.y, vec3(0, 1, 0));
  if (p.rest.x) r = glm::rotate(r, p.rest.x, vec3(1, 0, 0));
  if (p.rest.z) r = glm::rotate(r, p.rest.z, vec3(0, 0, 1));
  return r;
}
struct Grow {
  Part& T; const Part* par; mat4 to; vec3 out; int k;   // the growth, what it grows from, out (a unit axis of its own space)
  // the parent's shaped surface under a point of the growth, cast in along -out (missed: the point itself)
  vec3 ground(vec3 p, bool* hit = nullptr) const {
    if (hit) *hit = false;
    if (!par) return p;
    const vec3 o = vec3(to * vec4(p + out * 6.f, 1)), d = glm::normalize(vec3(to * vec4(-out, 0)));
    const float s = par->hit(o, d);
    if (s < 0 || s > 9.5f) return p;
    if (hit) *hit = true;
    return p + out * (6.f - s);
  }
  int face() const { return k * 2 + (out[k] > 0 ? 0 : 1); }   // (its picture that looks out)
  float reach() const { return out[k] > 0 ? T.mx[k] : -T.mn[k]; }
  u32 col(u32 c) const { return T.rig().glow || T.rig().unlit ? glowCol(c) : c; }
};
// a lumpy cushion laid over the surface (moss, mud, snow, sand, ore, stones): a grid over the growth's footprint (a disc
// of it) each point set on the surface and raised by a dome `thick` high, its facets in its picture's colours there
void patch(const Grow& G, float thick, float bump, int n) {
  const int a = (G.k + 1) % 3, b = (G.k + 2) % 3;
  const vec3 c = mid(G.T);
  const float ha = (G.T.mx[a] - G.T.mn[a]) * 0.5f, hb = (G.T.mx[b] - G.T.mn[b]) * 0.5f;
  std::vector<vec3> V((size_t)(n + 1) * (n + 1)), base(V.size());
  for (int j = 0; j <= n; j++) for (int i = 0; i <= n; i++) {
    const float u = -1 + 2.f * i / n, v = -1 + 2.f * j / n;
    const float x = u * std::sqrt(std::max(0.f, 1 - v * v * 0.5f)), y = v * std::sqrt(std::max(0.f, 1 - u * u * 0.5f));   // (the square onto a disc)
    vec3 p(0); p[a] = c[a] + x * ha; p[b] = c[b] + y * hb;
    const float r2 = std::min(1.f, x * x + y * y), lump = 1 + bump * std::sin(i * 2.1f + j * 1.3f);
    V[(size_t)j * (n + 1) + i] = G.ground(p) + G.out * (thick * (1 - r2) * lump + 0.06f);
    base[(size_t)j * (n + 1) + i] = p;
  }
  for (int j = 0; j < n; j++) for (int i = 0; i < n; i++) {
    const size_t q0 = (size_t)j * (n + 1) + i, q1 = q0 + 1, q2 = q0 + n + 2, q3 = q0 + n + 1;
    const vec3 q[4] = {V[q0], V[q1], V[q2], V[q3]};
    G.T.flat(q, G.col(shadeCol(sm::colAt(G.T, G.face(), (base[q0] + base[q2]) * 0.5f), (i + j) & 1 ? 0.93f : 1.0f)), G.out);
  }
}
// a shard (ice, glass), a thorn (a cactus spine, flint, a twig) or a stalk (a mushroom's, an arrow's shaft) standing out
// of the surface
void shard(const Grow& G, int kind) {   // 0 a thorn, 1 a crystal, 2 a stalk
  const int a = (G.k + 1) % 3, b = (G.k + 2) % 3;
  const vec3 root = G.ground(vec3(0)), w = a == 0 || b == 0 ? vec3(1, 0, 0) : vec3(0, 1, 0);
  const float len = std::max(0.6f, G.reach()), r = std::max(0.2f, std::min(G.T.mx[a] - G.T.mn[a], G.T.mx[b] - G.T.mn[b]) * 0.5f);
  const u32 c = G.col(G.T.mean()), lit = G.col(shadeCol(G.T.mean(), kind == 1 ? 1.08f : 0.88f));
  if (kind == 1) G.T.tube({{root - G.out * 0.4f, w, r, r, c}, {root + G.out * (len * 0.72f), w, r, r, lit}, {root + G.out * len, w, 0.06f, 0.06f, lit}}, 6, false, false);
  else if (kind == 2) G.T.tube({{root - G.out * 0.3f, w, r, r, c}, {root + G.out * len, w, r * 0.85f, r * 0.85f, lit}}, 6, false, true);
  else G.T.tube({{root - G.out * 0.3f, w, r, r, c}, {root + G.out * (len * 0.45f), w, r * 0.72f, r * 0.72f, lit}, {root + G.out * len, w, 0.04f, 0.04f, lit}}, 5, false, false);
}
// a plant (a fern, reeds, seagrass, a flower, a dead bush): blades fanning out of the surface across its flat box
void sprig(const Grow& G, bool bloom) {
  const int a = (G.k + 1) % 3, b = (G.k + 2) % 3;
  const int wAx = G.T.mx[a] - G.T.mn[a] >= G.T.mx[b] - G.T.mn[b] ? a : b, tAx = wAx == a ? b : a;
  vec3 W(0), N(0); W[wAx] = 1; N[tAx] = 1;
  const float len = std::max(0.8f, G.reach()), spread = (G.T.mx[wAx] - G.T.mn[wAx]) * 0.5f;
  for (int i = 0; i < 3; i++) {
    const float s = (i - 1) * 0.85f, l = len * (i == 1 ? 1.f : 0.8f);
    const vec3 root = G.ground(W * (s * spread * 0.25f));
    const vec3 tip = root + G.out * l + W * (s * spread);
    const u32 c = G.col(shadeCol(sm::colAt(G.T, tAx * 2, (root + tip) * 0.5f), i == 1 ? 1.f : 0.9f));
    sm::leaf(G.T, root - G.out * 0.2f, tip, N, std::max(0.25f, spread * 0.35f), 0.14f, c, 0.4f);
    if (bloom && i == 1) sm::limb(G.T, {tip - G.out * 0.3f, tip + G.out * 0.3f}, std::max(0.35f, spread * 0.4f), 0.2f, G.col(vividest(G.T)), 6);
  }
}
// a strip hanging over the surface from its root (kelp, a vine, a tear, a rag): cast onto it all the way down,
// narrowing to its end
void strip(const Grow& G) {
  const vec3 n = G.T.mx - G.T.mn;
  const int l = G.k == 1 ? (n.x >= n.z ? 0 : 2) : 1, w = 3 - G.k - l;
  const bool down = std::fabs(G.T.mn[l]) > std::fabs(G.T.mx[l]);
  const float len = n[l], hw = n[w] * 0.5f, cw = mid(G.T)[w];
  const int N = std::max(4, std::min(9, (int)std::ceil(len / 0.8f)));
  std::vector<vec3> L, R, C, mids;   // (its edges on the surface, its middle standing a little off it: a shallow ridge)
  for (int i = 0; i <= N; i++) {
    const float t = (float)i / N, along = (down ? G.T.mx[l] - t * len : G.T.mn[l] + t * len), wid = hw * (1 - 0.6f * t * t) * (i & 1 ? 0.84f : 1.f);   // (its edges ragged, narrowing to its end)
    vec3 p(0), q(0), m(0); p[l] = q[l] = m[l] = along; p[w] = cw - wid; q[w] = cw + wid; m[w] = cw;
    L.push_back(G.ground(p) + G.out * 0.08f); R.push_back(G.ground(q) + G.out * 0.08f); C.push_back(G.ground(m) + G.out * (0.12f + 0.4f * wid / std::max(0.1f, hw) * (0.5f + 0.5f * std::sin(PI * t))));
    mids.push_back(m);
  }
  for (int i = 0; i < N; i++) {
    const u32 c = shadeCol(sm::colAt(G.T, G.face(), (mids[i] + mids[i + 1]) * 0.5f), i & 1 ? 0.93f : 1.f);
    const vec3 a[4] = {L[i], C[i], C[i + 1], L[i + 1]}, b[4] = {C[i], R[i], R[i + 1], C[i + 1]};
    G.T.flat(a, G.col(c), G.out); G.T.flat(b, G.col(shadeCol(c, 0.95f)), G.out);
  }
}
// a mushroom's cap on its stalk: domed out from its root, its rim overhanging
void capOn(const Grow& G) {
  const int a = (G.k + 1) % 3;
  const float r = (G.T.mx[a] - G.T.mn[a]) * 0.5f, len = std::max(0.5f, G.reach());
  const vec3 w = a == 0 ? vec3(1, 0, 0) : vec3(0, 1, 0);
  const u32 c = G.col(G.T.mean());
  G.T.tube({{vec3(0), w, r * 0.95f, r * 0.95f, shadeCol(c, 0.85f)}, {G.out * (len * 0.35f), w, r * 1.05f, r * 1.05f, c}, {G.out * (len * 0.75f), w, r * 0.72f, r * 0.72f, c},
            {G.out * len, w, r * 0.12f, r * 0.12f, c}}, 8, true, false);
}
// a crest: a blade standing out of the crown, swept back
void crest(const Grow& G) {
  const vec3 g = G.ground(vec3(0, 0, mid(G.T).z));
  const float H = std::max(0.8f, G.reach()), z0 = G.T.mn.z, z1 = G.T.mx.z;
  G.T.plate({{0, g.y - 0.5f, z0}, {0, g.y + H * 0.55f, z0 + 0.15f}, {0, g.y + H, (z0 + z1) * 0.5f + 0.25f}, {0, g.y + H * 0.45f, z1}, {0, g.y - 0.5f, z1}}, vec3(1, 0, 0),
            std::max(0.3f, (G.T.mx.x - G.T.mn.x) * 0.8f), G.col(G.T.mean()));
}
bool has(const std::string& s, std::initializer_list<const char*> ks) { for (const char* k : ks) if (s.find(k) != std::string::npos) return true; return false; }
} // namespace

void growths(Build& B) {
  for (const RigPart& r : B.M.parts) {
    const int i = B.M.find(r.name);
    if (!starts(r.name, "v_") || r.parent < 0 || B.isShaped(i) || r.vox.is_object() || r.vox.is_array()) continue;
    const Part* par = B.isShaped(r.parent) ? B.part(B.M.parts[r.parent].name) : nullptr;   // (shaped already: its planes to land on)
    Part* T = B.part(r.name);
    if (!T) continue;
    const vec3 n = glm::max(T->mx - T->mn, vec3(1e-3f));
    // the way it faces out: a hanging strip, across its thin side; anything else, the side of its box that stands out of
    // its pivot (a growth's box reaches out from where it is fixed, a crest's up)
    int k = thinAxis(n); float lop = -1;
    if (!starts(r.name, "v_drape")) for (int a = 0; a < 3; a++) { const float o = std::fabs(T->mn[a] + T->mx[a]) / n[a]; if (o > lop) { lop = o; k = a; } }
    vec3 out(0); out[k] = std::fabs(T->mx[k]) >= std::fabs(T->mn[k]) ? 1.f : -1.f;
    const Grow G{*T, par, toParent(r), out, k};
    const std::string tx = r.tex.is_string() ? r.tex.get<std::string>() : r.tex.is_object() ? r.tex.value("all", std::string()) : "";
    const float side = std::min(n[(k + 1) % 3], n[(k + 2) % 3]), outLen = n[k];
    if (starts(r.name, "v_drape")) strip(G);
    else if (starts(r.name, "v_crest")) crest(G);
    else if (starts(r.name, "v_crystal")) shard(G, 1);   // (the creature kit's crystals, a heart's too: not "v_c", a mushroom's cap)
    else if (starts(r.name, "v_c")) capOn(G);
    else if (side < 0.5f && outLen > 1.2f) sprig(G, has(tx, {"orchid", "cornflower", "tulip", "flower", "poppy", "dandelion"}));
    else if (outLen > 1.5f * std::max(n[(k + 1) % 3], n[(k + 2) % 3])) shard(G, has(tx, {"ice", "glass", "amethyst", "crystal", "quartz"}) ? 1 : tx == "mushroom_stem" || has(tx, {"planks", "stick"}) ? 2 : 0);   // (a stalk; an arrow's shaft)
    else {
      const bool rock = has(tx, {"cobble", "ore", "stone", "flint", "obsidian", "terracotta", "bone", "andesite", "gravel"});
      patch(G, std::max(0.35f, G.reach() * 0.9f), rock ? 0.4f : 0.22f, 4);
    }
  }
}

// ------------------------------------------------------------------ slimes
namespace {
// a crust of plates, stacked up its height a hair apart and not quite in line, each its own band of the picture (the
// magma slime: its glowing core shows between them)
void magmaPlates(Part& P) {
  const vec3 n = P.mx - P.mn, h = n * 0.5f;
  const int N = 4; const float gap = 0.5f;
  const float sh[N][2] = {{0.15f, -0.1f}, {-0.2f, 0.15f}, {0.1f, 0.2f}, {-0.1f, -0.15f}};
  for (int i = 0; i < N; i++) {
    Loft L; L.axis = 1; L.ownBox = true; L.keepPicture = true; L.mn = P.mn; L.mx = P.mx;
    L.mn.y = P.mn.y + n.y * i / N + (i ? gap * 0.5f : 0); L.mx.y = P.mn.y + n.y * (i + 1) / N - (i < N - 1 ? gap * 0.5f : 0);
    L.bevU = h.x * 0.2f; L.bevV = h.z * 0.2f; L.round = 0.6f;
    const float w = i == 0 || i == N - 1 ? 0.96f : 1.0f;
    L.keys = {{0, w * 0.96f, w * 0.96f, sh[i][0], sh[i][1]}, {0.5f, w, w, sh[i][0], sh[i][1]}, {1, w * 0.96f, w * 0.96f, sh[i][0], sh[i][1]}};
    if (i == N - 1) L.dome[1] = 0.5f;
    P.loft(L);
  }
}
// a row of teeth along an edge of a chest's mouth (z at the front), pointing up (+1) or down (-1)
void teeth(Part& P, float y, float z, float dir, float halfW, int n, float len, u32 col) {
  for (int i = 0; i < n; i++) {
    const float x = -halfW + 2 * halfW * i / std::max(1, n - 1), l = len * (i & 1 ? 0.8f : 1.f);
    P.tube({{vec3(x, y - dir * 0.3f, z), vec3(1, 0, 0), 0.5f, 0.45f, col}, {vec3(x, y + dir * l, z + 0.1f), vec3(1, 0, 0), 0.05f, 0.05f, col}}, 4, false, false);
  }
}
void shapeMimic(Build& B) {
  if (Part* P = B.part("cube")) {   // the chest: a bevelled box, its mouth's teeth along its front top edge
    Lump s; s.axis = 1; s.bev = 0.14f; s.round = 0.6f; s.ends = 0.97f; s.dome = 0;
    P->loft(lumpLoft(*P, s));
    teeth(*P, P->mx.y, P->mn.z + 0.8f, 1, half(*P).x * 0.72f, 6, 1.7f, lightest(*P, 5));
  }
  if (Part* P = B.part("lid")) {    // its lid, a little rounded over the top, teeth along its front lower edge
    Lump s; s.axis = 2; s.bev = 0.16f; s.round = 1; s.ends = 0.98f; s.dome = 0; s.wTop = 0.94f;
    P->loft(lumpLoft(*P, s));
    teeth(*P, P->mn.y, P->mn.z + 0.8f, -1, half(*P).x * 0.62f, 5, 1.5f, lightest(*P, 5));
  }
  if (Part* P = B.part("tongue")) { // a tongue lolling out, rounded to its tip
    const vec3 h = half(*P);
    Loft L = sm::loftOf(2, {{0, 0.55f, 0.75f, 0, -0.1f}, {0.3f, 0.95f, 1}, {1, 0.8f, 0.9f}}, h.x * 0.45f, h.y * 0.45f);
    L.dome[0] = 0.8f;
    P->loft(L);
  }
}
} // namespace

static void shapeSlime(Build& B) {
  const std::string k = sm::kindOf(B);
  if (k == "mimic") { shapeMimic(B); return; }
  const bool magma = k == "magma_slime", swet = k == "swet" || k == "golden_swet", stone = k == "slider" || k == "sentry";
  if (Part* P = B.part("cube")) {
    const vec3 h = half(*P);
    if (magma) magmaPlates(*P);
    else {   // a jelly settled on the ground: rounded all over, fullest low down; a swet a drop; stone a squarer block
      Loft L; L.axis = 1; L.round = 1;
      L.bevU = h.x * (stone ? 0.16f : 0.42f); L.bevV = h.z * (stone ? 0.16f : 0.42f); L.puff = stone ? 0 : h.x * 0.06f;
      if (swet) L.keys = {{0, 0.94f, 0.94f}, {0.1f, 1.02f, 1.02f}, {0.4f, 1.04f, 1.04f}, {0.72f, 0.86f, 0.86f}, {0.9f, 0.58f, 0.58f}, {1, 0.32f, 0.32f}};
      else if (stone) L.keys = {{0, 0.97f, 0.97f}, {0.08f, 1, 1}, {0.92f, 1, 1}, {1, 0.96f, 0.96f}};
      else L.keys = {{0, 0.92f, 0.92f}, {0.1f, 1.0f, 1.0f}, {0.45f, 1.04f, 1.04f}, {0.86f, 0.97f, 0.97f}, {1, 0.84f, 0.84f}};
      L.dome[1] = stone ? 0.4f : swet ? h.y * 0.12f : h.y * 0.18f;
      P->loft(L);
    }
  }
  if (Part* P = B.part("core")) faceLump(*P, stone ? 0.22f : 0.42f, 0.9f, 0.6f);
  for (const RigPart& r : B.M.parts) if (starts(r.name, "v_inner")) if (Part* P = B.part(r.name)) { Lump s; s.bev = 0.35f; lump(*P, s); }   // (a bone, a nugget inside)
  growths(B);
}

// ------------------------------------------------------------------ the ghast
static void tentacle(Part& P, int i) {
  const vec3 h = half(P);
  const float len = P.mx.y - P.mn.y, rise = 2.f, tt = len / (len + rise), w = (i & 1 ? 0.35f : -0.35f) * (1 + 0.3f * (i % 3));
  Loft L; L.axis = 1; L.ownBox = true; L.mn = P.mn; L.mx = P.mx; L.mx.y += rise;   // (its root up into the rounded body)
  L.bevU = h.x * 0.42f; L.bevV = h.z * 0.42f; L.round = 1;
  L.keys = {{0, 0.4f, 0.4f, w, -w * 0.5f}, {tt * 0.3f, 0.62f, 0.62f, -w * 0.8f, w * 0.4f}, {tt * 0.62f, 0.82f, 0.82f, w * 0.6f, 0}, {tt, 1, 1}, {1, 1.08f, 1.08f}};
  L.dome[0] = 0.35f;
  P.loft(L);
}
static void shapeGhast(Build& B) {
  if (Part* P = B.part("body")) faceLump(*P, 0.42f, 0.9f, 0.5f, 0.6f);
  B.each([](const RigPart& p) { return p.role == "tent"; }, [&](Part& P) { tentacle(P, P.rig().idx); });
  growths(B);
}

// ------------------------------------------------------------------ the zephyr
static void shapeZephyr(Build& B) {
  if (Part* P = B.part("core")) faceLump(*P, 0.45f, 0.88f, 0.8f, 0.5f);
  for (const RigPart& r : B.M.parts) {
    if (r.name == "core") continue;
    Part* P = B.part(r.name);
    if (!P) continue;
    Lump s; s.bev = 0.5f; s.round = 1; s.ends = 0.72f; s.dome = 0.3f; s.puff = std::min({half(*P).x, half(*P).y, half(*P).z}) * 0.1f;
    lump(*P, s);   // (a rounded puff of cloud)
  }
}

// ------------------------------------------------------------------ the shulker
static void shapeShulker(Build& B) {
  if (Part* P = B.part("base")) {   // a bowl, narrower to its foot
    const vec3 h = half(*P);
    Loft L = sm::loftOf(1, {{0, 0.86f, 0.86f}, {0.35f, 0.97f, 0.97f}, {0.8f, 1, 1}, {1, 1, 1}}, h.x * 0.2f, h.z * 0.2f, 0.7f);
    P->loft(L);
  }
  if (Part* P = B.part("head")) { Lump s; s.axis = 2; s.bev = 0.45f; s.ends = 0.88f; s.dome = 0.2f; lump(*P, s); }
  if (Part* P = B.part("lid")) {    // a domed shell, its rim standing a little proud, hollow underneath
    const vec3 h = half(*P);
    Loft L = sm::loftOf(1, {{0, 1.03f, 1.03f}, {0.1f, 1.03f, 1.03f}, {0.14f, 0.99f, 0.99f}, {0.75f, 0.98f, 0.98f}, {1, 0.86f, 0.86f}}, h.x * 0.3f, h.z * 0.3f, 1);
    L.dome[1] = h.y * 0.2f; L.dome[0] = -h.y * 1.1f;
    P->loft(L);
  }
}

// ------------------------------------------------------------------ the end crystal
static void barFrame(Part& P) {   // a cube of glowing bars, its corners knobbed
  const vec3 lo = P.mn, hi = P.mx, h = half(P);
  const float r = std::max(0.3f, h.x * 0.09f);
  const u32 col = glowCol(P.mean()), dark = glowCol(shadeCol(P.mean(), 0.85f));
  auto corner = [&](int c) { return vec3(c & 1 ? hi.x : lo.x, c & 2 ? hi.y : lo.y, c & 4 ? hi.z : lo.z); };
  int e = 0;
  for (int c = 0; c < 8; c++) for (int bit : {1, 2, 4}) if (!(c & bit)) {
    const vec3 a = corner(c), b = corner(c | bit), d = glm::normalize(b - a);
    P.tube({{a + d * r, vec3(0), r, r, (e++ & 1) ? dark : col}, {b - d * r, vec3(0), r, r, col}}, 4, true, true);   // (closed: their ends showed past the knobs)
  }
  for (int c = 0; c < 8; c++) { const vec3 p = corner(c); P.tube({{p - vec3(0, r * 1.3f, 0), vec3(1, 0, 0), r * 1.35f, r * 1.35f, col}, {p + vec3(0, r * 1.3f, 0), vec3(1, 0, 0), r * 1.35f, r * 1.35f, col}}, 4, true, true); }
}
static void crystalCore(Part& P) {   // a long faceted crystal, pointed at both ends, in its glowing colours
  const vec3 c = mid(P), h = half(P);
  const u32 v = vividest(P), a = glowCol(v), b = glowCol(mixCol(v, lightest(P), 0.5f)), m = glowCol(shadeCol(v, 0.82f));   // (its own pink, a lit band round it)
  P.tube({{c - vec3(0, h.y * 1.35f, 0), vec3(1, 0, 0), 0.03f, 0.03f, a}, {c - vec3(0, h.y * 0.3f, 0), vec3(1, 0, 0), h.x * 1.05f, h.z * 1.05f, b},
          {c + vec3(0, h.y * 0.3f, 0), vec3(1, 0, 0), h.x * 1.05f, h.z * 1.05f, m}, {c + vec3(0, h.y * 1.35f, 0), vec3(1, 0, 0), 0.03f, 0.03f, m}}, 6, false, false);
}
static void shapeCrystal(Build& B) {
  for (const char* f : {"frameA", "frameB"}) if (Part* P = B.part(f)) barFrame(*P);
  if (Part* P = B.part("core")) crystalCore(*P);
  if (Part* P = B.part("base")) {
    const vec3 h = half(*P);
    Loft L = sm::loftOf(1, {{0, 1, 1}, {0.5f, 1, 1}, {0.75f, 0.94f, 0.94f}, {1, 0.86f, 0.86f}}, h.x * 0.12f, h.z * 0.12f, 0.5f);
    L.dome[1] = 0.3f;
    P->loft(L);
  }
}

// ------------------------------------------------------------------ wisps, whirlwinds, the skull
static void shapeWisp(Build& B) {
  const std::string k = sm::kindOf(B);
  const bool wind = k.find("whirlwind") != std::string::npos, skull = k == "skull";
  if (Part* P = B.part("core")) {
    const vec3 h = half(*P);
    if (wind) {          // a funnel of wind, twisting as it widens up
      Loft L = sm::loftOf(1, {{0, 0.45f, 0.45f}, {0.3f, 1.0f, 1.0f, 0.3f, 0}, {0.65f, 1.7f, 1.7f, -0.4f, 0.2f}, {1, 2.6f, 2.6f, 0.4f, -0.2f}}, h.x * 0.45f, h.z * 0.45f);
      L.dome[0] = 0.4f;
      P->loft(L);
    } else if (skull) {  // a skull: a rounded crown, the jaw narrower under the face
      Loft L = sm::loftOf(2, {{0, 0.97f, 0.97f, 0, 0, 1, 0.84f}, {0.15f, 1, 1, 0, 0, 1, 0.84f}, {0.8f, 1, 1, 0, 0, 1, 0.9f}, {1, 0.86f, 0.9f}}, h.x * 0.38f, h.y * 0.38f);
      L.dome[1] = h.z * 0.25f;
      P->loft(L);
    } else faceLump(*P, 0.45f, 0.85f, 0.8f, 0.3f);   // a glowing rounded core, its face on its front
  }
  B.each([](const RigPart& p) { return p.role == "rod"; }, [&](Part& P) {
    const vec3 h = half(P);
    if (wind) { Lump s; s.axis = 1; s.bev = 0.5f; s.ends = 0.75f; s.dome = 0.3f; s.puff = 0.2f; lump(P, s); }   // a rounded puff of cloud
    else if (skull) {   // a bone, knobbed at both ends
      Loft L = sm::loftOf(1, {{0, 1, 1}, {0.14f, 0.62f, 0.62f}, {0.86f, 0.62f, 0.62f}, {1, 1, 1}}, h.x * 0.45f, h.z * 0.45f);
      L.dome[0] = L.dome[1] = 0.25f;
      P.loft(L);
    } else {            // a rod, rounded off at its ends
      Loft L = sm::loftOf(1, {{0, 0.8f, 0.8f}, {0.12f, 1, 1}, {0.88f, 1, 1}, {1, 0.8f, 0.8f}}, h.x * 0.4f, h.z * 0.4f, 0.5f);
      L.dome[0] = L.dome[1] = 0.2f;
      P.loft(L);
    }
  });
}

} // namespace dq::lpc::mon

namespace dq::lpc {
// budgets: the whole creature, every part built, in every look of it (a look's own pieces count), about 10% over what it
// is now. For scale: the low-poly character body is about 2,000 with a plain skin.
void monsterSpecies(std::vector<Species>& out) {
  using sm::on;
  const std::pair<const char*, size_t> slimes[] = {{"slime", 430}, {"magma_slime", 540}, {"swet", 345}, {"golden_swet", 345}, {"end_slime", 310}, {"slider", 230}, {"sentry", 230}, {"mimic", 400}};
  for (auto& [k, n] : slimes) out.push_back(on("slime", k, n, mon::shapeSlime));   // (its looks' moss, crystals, a bone inside)
  out.push_back(on("ghast", "ghast", 1460, mon::shapeGhast));
  out.push_back(on("zephyr", "zephyr", 1570, mon::shapeZephyr));
  out.push_back(on("shulker", "shulker", 370, mon::shapeShulker));
  out.push_back(on("crystal", "end_crystal", 670, mon::shapeCrystal));   // (its frame's bars closed at their ends)
  out.push_back(on("wisp", "cinder_wisp", 1590, mon::shapeWisp));
  for (const char* k : {"whirlwind", "evil_whirlwind"}) out.push_back(on("wisp", k, 1520, mon::shapeWisp));
  out.push_back(on("wisp", "skull", 1540, mon::shapeWisp));
  mon::spiritSpecies(out);
  mon::fuseSpecies(out);
  mon::witherSpecies(out);
  mon::bipedSpecies(out);
}
} // namespace dq::lpc
