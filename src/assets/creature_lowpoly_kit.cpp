// assets/creature_lowpoly_kit.cpp — see creature_lowpoly_kit.h. Sizes in model pixels, profiles along a part's box from
// its low end (t 0) to its high end (t 1); along z the front is the low end, along y the foot.
#include "assets/creature_lowpoly_kit.h"
#include "assets/creature_lowpoly_small.h"
#include <cmath>
#include <algorithm>

namespace dq::lpc {
namespace {
bool starts(const std::string& s, const char* p) { return s.rfind(p, 0) == 0; }
bool startsAny(const std::string& s, std::initializer_list<const char*> ps) { for (const char* p : ps) if (starts(s, p)) return true; return false; }
void crossAxes(int a, int& u, int& v) { u = a == 0 ? 2 : 0; v = a == 1 ? 2 : 1; }
} // namespace

u32 colAt(const Part& P, int f, vec3 p) {
  const vec3 q = (p - P.mn) / glm::max(P.mx - P.mn, vec3(1e-3f));
  vec2 s;
  switch (f) {
    case 0: s = {1 - q.z, 1 - q.y}; break;
    case 1: s = {q.z, 1 - q.y}; break;
    case 2: s = {q.x, q.z}; break;
    case 3: s = {1 - q.x, q.z}; break;
    case 4: s = {q.x, 1 - q.y}; break;
    default: s = {1 - q.x, 1 - q.y}; break;
  }
  return P.colour(f, clampv(s.x, 0.02f, 0.98f), clampv(s.y, 0.02f, 0.98f));
}

void flap(Part& P, vec3 root, vec3 mid, vec3 tip, vec3 w, float wRoot, float wMid, float thick, u32 col) {
  P.tube({{root, w, wRoot, thick, col}, {mid, w, wMid, thick * 0.9f, shadeCol(col, 0.96f)}, {tip, w, 0.12f, thick * 0.6f, shadeCol(col, 0.96f)}}, 4, true, true);
}

// ------------------------------------------------------------------ any piece
// a thin piece (an eye painted on, a blaze, a patch of mud or snow): a flat eight-sided slab across its thin side, in its
// colour, a little thicker than its box if that is next to nothing
static bool thin(const vec3& n) {
  float a = n.x, b = n.y, c = n.z;
  if (a > b) std::swap(a, b); if (b > c) std::swap(b, c); if (a > b) std::swap(a, b);
  return a <= 1.2f && a <= 0.35f * b;
}
void decal(Part& P) {
  const vec3 n = glm::max(P.mx - P.mn, vec3(1e-3f)), c = (P.mn + P.mx) * 0.5f;
  int a = 0; for (int k = 1; k < 3; k++) if (n[k] < n[a]) a = k;
  const int u = a == 0 ? 2 : 0, v = a == 1 ? 2 : 1;
  vec3 A(0), W(0); A[a] = 1; W[u] = 1;
  const float h = std::max(n[a] * 0.5f, 0.11f);
  const u32 col = P.mean();
  P.tube({{c - A * h, W, n[u] * 0.5f, n[v] * 0.5f, col}, {c + A * h, W, n[u] * 0.5f, n[v] * 0.5f, col}}, 8, true, true);
}

void joint(Part& P, vec3 lo, vec3 hi) {
  const vec3 n = glm::max(hi - lo, vec3(0.05f));
  int a = 1; for (int k : {2, 0}) if (n[k] > n[a] * 1.08f) a = k;
  int u, v; crossAxes(a, u, v);
  Loft L; L.axis = a; L.ownBox = true; L.keepPicture = true; L.mn = lo; L.mx = lo + n;
  L.bevU = 0.38f * n[u]; L.bevV = 0.38f * n[v]; L.round = 1;
  L.keys = {{0, 0.86f, 0.86f}, {0.3f, 1, 1}, {0.7f, 1, 1}, {1, 0.86f, 0.86f}};
  L.dome[0] = L.dome[1] = std::min(0.5f, n[a] * 0.1f);
  P.loft(L);
}

static Loft genericLoft(const Part& P, const Gen& g, int* axisOut = nullptr, bool* farOut = nullptr);
void generic(Part& P, const Gen& g) { P.loft(genericLoft(P, g)); }
void ear(Part& P, const Gen& g) { rooted(P, g); }
void rooted(Part& P, const Gen& g) {
  int a = 1; bool far = true;
  Loft L = genericLoft(P, g, &a, &far);
  const float n = std::max(P.mx[a] - P.mn[a], 1e-3f), sink = std::max(1.f, 0.3f * n);
  L.ownBox = true; L.mn = P.mn; L.mx = P.mx;
  if (far) L.mn[a] -= sink; else L.mx[a] += sink;   // (the root, down into the head)
  P.loft(L);
}
static Loft genericLoft(const Part& P, const Gen& g, int* axisOut, bool* farOut) {
  const vec3 n = glm::max(P.mx - P.mn, vec3(1e-3f));
  int a = g.axis;
  if (a < 0) {   // its longest side (near ties: upright, then front to back)
    a = 1;
    for (int k : {2, 0}) if (n[k] > n[a] * 1.08f) a = k;
    if (a == 0 && n[2] >= n[0] / 1.08f) a = 2;
  }
  int u, v; crossAxes(a, u, v);
  Loft L; L.axis = a;
  L.bevU = clampv(g.bev * n[u], 0.18f, 3.f); L.bevV = clampv(g.bev * n[v], 0.18f, 3.f);
  L.round = g.round; L.puff = g.puff > 0 ? std::min(g.puff, std::min(n[u], n[v]) * 0.12f) : 0;
  const bool far = std::fabs(P.mx[a]) >= std::fabs(P.mn[a]);   // its far end: away from its pivot
  if (g.tip >= 0) {
    // root -> far end: full at the root, scaled tip at the far end, a little full between; bending as it goes
    const float m = (1 + g.tip) * 0.5f * g.mid + 0.05f;
    const float S[4] = {0, 0.4f, 0.75f, 1}, K[4] = {0.96f, std::max(m, g.tip), (m + g.tip) * 0.5f, g.tip};
    for (int i = 0; i < 4; i++) {
      const float s = S[i], t = far ? s : 1 - s;
      L.keys.push_back({t, K[i], K[i], g.curve.x * s * s, g.curve.y * s * s});
    }
    std::sort(L.keys.begin(), L.keys.end(), [](const Key& x, const Key& y) { return x.t < y.t; });
  } else {
    const float e = n[a] < 1.6f ? 0.5f : 0.22f;
    L.keys = {{0, g.ends, g.ends}, {e, g.mid, g.mid}, {1 - e, g.mid, g.mid}, {1, g.ends, g.ends}};
    if (n[a] >= 2) L.dome[0] = L.dome[1] = std::min(0.4f, n[a] * 0.06f);
  }
  if (g.openFront && a == 2) L.cap[0] = false;
  if (axisOut) *axisOut = a;
  if (farOut) *farOut = far;
  return L;
}

// ------------------------------------------------------------------ bodies, heads, legs
void body(Part& P, const BodyStyle& s) {
  const vec3 n = P.mx - P.mn;
  Loft L; L.bevU = std::min(3.5f, s.bev * std::min(n.x, n.y)); L.bevV = std::min(3.2f, s.bev * std::min(n.x, n.y) * 0.92f);
  L.round = s.round; L.puff = s.puff; L.dome[1] = s.rumpDome;
  L.keys = {{0, s.chest, s.chest + 0.02f, 0, 0.1f}, {0.12f, 0.98f, 0.98f}, {0.5f, 1.02f, 1.03f, 0, -s.belly, s.wTop, s.wBot},
            {0.84f, 1.0f, 1.0f, 0, -s.belly * 0.3f, s.wTop, 1}, {0.95f, 0.94f, 0.94f}, {1, s.rump, s.rump + 0.02f, 0, 0.1f}};
  P.loft(L);
}

void head(Part& P, const HeadStyle& s) {
  const vec3 n = P.mx - P.mn;
  Loft L; L.bevU = L.bevV = clampv(s.bev * std::min(n.x, n.y), 0.4f, 2.f); L.round = 0.7f;
  const float tp = clampv(s.taper, 0.1f, 0.65f), dv = -s.drop * n.y * 0.5f;
  L.keys = {{0, s.front * s.muzzle, s.front, 0, dv}, {tp, std::max(s.muzzle, 0.98f), 1}, {std::max(0.7f, tp + 0.05f), 1, 1, 0, 0, 1, s.jowl}, {1, s.back, s.back - 0.02f, 0, -0.1f}};
  if (tp > 0.2f) L.keys.insert(L.keys.begin() + 1, Key{tp * 0.5f, (s.front * s.muzzle + 1) * 0.5f, (s.front + 1) * 0.5f, 0, dv * 0.45f});   // (a muzzle: narrowing all along it)
  P.loft(L);
}

float legRise(const RigModel& M) {
  const int b = M.find("body");
  return b < 0 ? 1.5f : clampv((M.parts[b].max.y - M.parts[b].min.y) * 16 * 0.5f * 0.55f, 1.f, 3.5f);
}

static Loft legBase(const Part& P, const LegStyle& s, float rise, float& tTop) {
  Loft L; L.axis = 1; L.ownBox = true; L.mn = P.mn; L.mx = P.mx; L.mx.y += rise;
  const float h = std::max(0.1f, P.mx.y - P.mn.y);
  tTop = h / (h + rise);
  L.bevU = L.bevV = clampv(s.bev * std::min(P.mx.x - P.mn.x, P.mx.z - P.mn.z), 0.2f, 1.6f); L.round = 0.6f;
  return L;
}
static void topOff(Loft& L, const LegStyle& s, float tTop, float top, float rise) {
  L.keys.push_back({tTop, top, top + 0.03f});
  if (rise > 0) L.keys.push_back({1, top * 0.86f, top * s.flare});   // the shoulder or haunch, in under the body
}
// the joint's offset front to back: a hind leg's hock behind (+z), a front leg's knee a little forward
static float jointOffset(const Part& P, const LegStyle& s) { return (P.rig().front ? -0.75f : 1.f) * s.bend * std::max(0.1f, P.mx.y - P.mn.y); }
// a leg bent where it meets the next: a thigh slants back down to its hock (or forward to its knee), its shin back up to it
// from the foot; a leg in one piece bows at its middle. (key t: 0 the foot end; tTop the leg's own top, above it the
// shoulder grown into the body, never bent)
enum class Seg { Thigh, Shin, Whole };
static void bendKeys(Loft& L, float tTop, float J, Seg seg) {
  for (Key& k : L.keys) {
    const float u = std::min(1.f, k.t / std::max(1e-3f, tTop));
    if (k.t > tTop + 1e-4f) continue;
    k.ov += seg == Seg::Thigh ? J * (1 - u) : seg == Seg::Shin ? J * u : J * std::sin(PI * u);
  }
}

Loft thighLoft(const Part& P, const LegStyle& s, float rise) {
  float tTop; Loft L = legBase(P, s, rise, tTop);
  L.keys = {{0, s.knee, s.knee + 0.04f}, {tTop * 0.55f, (s.knee + s.top) * 0.5f, (s.knee + s.top) * 0.5f + 0.04f}};
  topOff(L, s, tTop, s.top, rise);
  bendKeys(L, tTop, jointOffset(P, s), Seg::Thigh);
  return L;
}
void thigh(Part& P, const LegStyle& s, float rise) { P.loft(thighLoft(P, s, rise)); }

Loft lowerLegLoft(const Part& P, const LegStyle& s, float rise) {
  float tTop; Loft L = legBase(P, s, rise, tTop);
  const float h = std::max(0.1f, P.mx.y - P.mn.y), ft = s.footT * tTop, up = rise > 0 ? s.top : s.knee;
  const float px = 1.f / (h + rise);   // (one model pixel in t)
  switch (s.kind) {
    case Foot::Hoof:   // a hoof: a ledge where it flares from the ankle
      L.keys = {{0, s.foot, s.foot + 0.04f}, {ft, s.foot - 0.02f, s.foot + 0.02f}, {ft + 0.3f * px, s.ankle, s.ankle + 0.04f}};
      break;
    case Foot::Paw:    // a paw: wider front to back, the toes forward, rounding up into the wrist
      L.keys = {{0, s.foot, s.foot * 1.15f, 0, -0.3f}, {ft, s.foot * 1.02f, s.foot * 1.12f, 0, -0.25f}, {ft + 0.6f * px, s.ankle, s.ankle + 0.04f}};
      break;
    case Foot::Pad:    // a pad: a pillar on a flat round foot
      L.keys = {{0, s.foot, s.foot}, {ft, s.foot * 1.03f, s.foot * 1.03f}, {ft + 0.5f * px, s.ankle, s.ankle}};
      break;
    default:
      L.keys = {{0, s.foot * 0.95f, s.foot * 0.95f}, {ft, s.foot, s.foot}, {ft + 0.4f * px, s.ankle, s.ankle}};
      break;
  }
  if (tTop * 0.6f > L.keys.back().t + 0.02f) L.keys.push_back({tTop * 0.6f, (s.ankle + up) * 0.5f, (s.ankle + up) * 0.5f + 0.04f});
  topOff(L, s, tTop, up, rise);
  // a shin (a leg's lower half) bends up to its knee; a leg in one piece bows
  const bool shin = P.rig().role == "qshin" || P.rig().parent >= 0;
  bendKeys(L, tTop, jointOffset(P, s), shin ? Seg::Shin : Seg::Whole);
  return L;
}
void lowerLeg(Part& P, const LegStyle& s, float rise) { P.loft(lowerLegLoft(P, s, rise)); }

// a look's band round a leg (a cuff, a hoof's feathering): hugging the leg as it is shaped, a little proud of it
static Key keyAtT(const std::vector<Key>& K, float t) {
  if (K.empty()) return Key{t};
  if (t <= K.front().t) return K.front();
  if (t >= K.back().t) return K.back();
  for (size_t i = 1; i < K.size(); i++) if (t <= K[i].t) {
    const Key& a = K[i - 1]; const Key& b = K[i];
    const float k = (t - a.t) / std::max(1e-5f, b.t - a.t);
    auto Lp = [&](float x, float y) { return x + (y - x) * k; };
    return {t, Lp(a.su, b.su), Lp(a.sv, b.sv), Lp(a.ou, b.ou), Lp(a.ov, b.ov), Lp(a.wTop, b.wTop), Lp(a.wBot, b.wBot)};
  }
  return K.back();
}
void fitBands(Build& B, const LegStyle& s, float rise) {
  for (const RigPart& r : B.M.parts) {
    if (r.name.rfind("v_band", 0) != 0 || r.parent < 0 || B.isShaped(B.M.find(r.name))) continue;
    const RigPart& lp = B.M.parts[r.parent];
    if (lp.role != "qleg" && lp.role != "qshin") continue;
    Part* leg = B.part(lp.name); Part* band = B.part(r.name);
    if (!leg || !band) continue;
    const bool knee = lp.role == "qleg" && B.M.find("shin" + lp.name.substr(3)) >= 0, root = lp.parent < 0;
    const Loft LL = knee ? thighLoft(*leg, s, root ? rise : 0) : lowerLegLoft(*leg, s, root ? rise : 0);
    const vec3 lh = (LL.mx - LL.mn) * 0.5f, bh = glm::max((band->mx - band->mn) * 0.5f, vec3(1e-3f));
    Loft L; L.axis = 1; L.ownBox = true; L.mn = band->mn; L.mx = band->mx;
    L.bevU = L.bevV = LL.bevU + 0.15f; L.round = 0.7f;
    for (float t : {0.f, 0.5f, 1.f}) {
      const float y = band->mn.y + (band->mx.y - band->mn.y) * t;
      const Key K = keyAtT(LL.keys, (y - LL.mn.y) / std::max(1e-3f, LL.mx.y - LL.mn.y));
      L.keys.push_back({t, (lh.x * K.su + 0.25f) / bh.x, (lh.z * K.sv + 0.25f) / bh.z, K.ou, K.ov});
    }
    band->loft(L);
  }
}
void udder(Part& P) {
  Loft L; L.bevU = 0.9f; L.bevV = 0.6f; L.round = 1;
  L.keys = {{0, 0.82f, 0.85f, 0, 0, 1, 0.9f}, {0.3f, 1, 1, 0, 0, 1, 0.9f}, {0.7f, 1, 1, 0, 0, 1, 0.9f}, {1, 0.82f, 0.85f, 0, 0, 1, 0.9f}};
  P.loft(L);
  const u32 c = shadeCol(P.mean(), 0.92f);
  const vec3 n = P.mx - P.mn, ctr = (P.mn + P.mx) * 0.5f;
  for (float sx : {-1.f, 1.f}) for (float sz : {-1.f, 1.f}) {
    const vec3 top(ctr.x + sx * n.x * 0.22f, P.mn.y + 0.2f, ctr.z + sz * n.z * 0.22f);
    P.tube({{top, vec3(1, 0, 0), 0.34f, 0.34f, c}, {top - vec3(0, 1.0f, 0), vec3(1, 0, 0), 0.24f, 0.24f, c}}, 4, false, true);
  }
}

// ------------------------------------------------------------------ a look's own pieces
bool isCoat(const RigPart& p) { return starts(p.name, "v_coat") || starts(p.name, "v_puff") || starts(p.name, "v_fringe"); }
void coat(Part& P) {
  const vec3 n = P.mx - P.mn;
  Loft L; L.axis = n.z >= n.x && n.z >= n.y ? 2 : n.x >= n.y ? 0 : 1;
  int u, v; crossAxes(L.axis, u, v);
  L.bevU = std::min(3.f, n[u] * 0.3f); L.bevV = std::min(3.f, n[v] * 0.3f); L.round = 1;
  L.dome[0] = L.dome[1] = std::min(0.6f, n[L.axis] * 0.08f);
  L.keys = {{0, 0.86f, 0.86f}, {0.18f, 1, 1}, {0.82f, 1, 1}, {1, 0.86f, 0.86f}};
  P.loft(L);
}

bool doubledHorn(const RigModel& M, const std::string& n) {
  auto has = [&](const char* k) { return M.find(k) >= 0; };
  if (startsAny(n, {"v_horn", "v_lhorn"}) && (has("hornL") || has("hornR"))) return true;   // a long-horned look over the head's own horns
  if (starts(n, "v_ant") && (has("antL") || has("antR"))) return true;                     // a look's antlers over the head's own
  if (starts(n, "ant") && !starts(n, "antler") && (has("antlerL") || has("hornL"))) return true;   // the deer's stag antlers over a moose's palms or a gazelle's horns
  return false;
}
void dropDoubles(Build& B) {
  for (const RigPart& p : B.M.parts) if (doubledHorn(B.M, p.name)) B.part(p.name);   // (shaped as nothing: not drawn)
}

// a ram's horn, the look's three pieces (back, down, forward) as one: a thick ridged horn curling back from the top of the
// head, round and down past the ear and forward under it, thinning as it goes, built in the first piece's frame (the
// others stay empty). Shaped as three cones it had looked like three spikes
static void ramHorns(Build& B) {
  for (const RigPart& r : B.M.parts) {
    if (r.name.rfind("v_horn", 0) != 0 || r.parent < 0 || B.M.parts[r.parent].name != "head") continue;
    int c1 = -1, c2 = -1;
    for (size_t i = 0; i < B.M.parts.size(); i++) if (B.M.parts[i].parent >= 0 && B.M.parts[B.M.parts[i].parent].name == r.name) c1 = (int)i;
    for (size_t i = 0; c1 >= 0 && i < B.M.parts.size(); i++) if (B.M.parts[i].parent == c1) c2 = (int)i;
    if (c1 < 0 || c2 < 0) continue;
    Part* P[3] = {B.part(r.name), B.part(B.M.parts[c1].name), B.part(B.M.parts[c2].name)};
    if (!P[0] || !P[1] || !P[2]) continue;
    // (each piece's frame from the first's: the pieces hang from one another unturned, each at its pivot)
    const vec3 off[3] = {vec3(0), B.M.parts[c1].pivot * 16.f, (B.M.parts[c1].pivot + B.M.parts[c2].pivot) * 16.f};
    const float out = std::fabs(P[0]->mx.x) >= std::fabs(P[0]->mn.x) ? 1.f : -1.f;
    const u32 col = P[0]->mean();
    std::vector<Ring> rings;
    const int N = 24;
    for (int k = 0; k <= N; k++) {
      const float u = k / (float)N, a = glm::radians(-35.f + 335.f * u), rad = 1.6f + 0.55f * u;
      const vec3 c(out * (0.4f + 2.7f * u), -1.4f + rad * std::cos(a), 0.9f + rad * std::sin(a));
      const float w = (1.05f - 0.8f * u) * ((k & 1) ? 0.9f : 1.f);   // (thinning, ridged)
      rings.push_back({c, vec3(1, 0, 0), w, w * 0.85f, (k & 1) ? shadeCol(col, 0.9f) : col});
    }
    // a third of the curl in each piece, the rings where they meet shared (one horn, no seam)
    for (int sgm = 0; sgm < 3; sgm++) {
      std::vector<Ring> part;
      const u32 own = P[sgm]->mean();   // (each piece in its own picture's colour)
      for (int k = sgm * 8; k <= std::min(N, sgm * 8 + 8); k++) { Ring q = rings[k]; q.c -= off[sgm]; q.col = (k & 1) ? shadeCol(own, 0.9f) : own; part.push_back(q); }
      P[sgm]->tube(part, 6, sgm == 0, sgm == 2);
    }
  }
}

void shapeRest(Build& B) {
  if (B.M.key.rfind("sheep", 0) == 0) ramHorns(B);
  const float rise = legRise(B.M);
  const LegStyle leg;
  for (size_t i = 0; i < B.M.parts.size(); i++) {
    if (B.isShaped((int)i)) continue;
    const RigPart& r = B.M.parts[i];
    if (r.vox.is_object() || r.vox.is_array()) continue;   // (a voxel list keeps its voxels)
    if (r.parent >= 0 && startsAny(r.name, {"v_ring", "v_band"})) continue;   // (hugging what it goes round, after: buildLowPoly)
    Part* P = B.part(r.name);
    if (!P) continue;
    const std::string& n = r.name;
    if (isCoat(r)) coat(*P);
    else if (thin(r.max * 16.f - r.min * 16.f) && r.role.empty() && !startsAny(n, {"wing", "ear", "gill", "saddle", "v_saddle", "girth", "band", "v_band", "v_ring", "v_strap", "v_drape", "antler", "tail"})) decal(*P);
    else if (r.role == "qbody" || n == "body") body(*P, BodyStyle());
    else if (r.role == "qhead" || n == "head") head(*P, HeadStyle());
    else if (r.role == "neck" || n == "neck") generic(*P, {0.4f, 1, 0.85f, 0.88f, 0, 1, vec2(0), 1});
    else if (r.role == "qleg") {
      const bool knee = B.M.find("shin" + n.substr(3)) >= 0, root = r.parent < 0;
      if (knee) thigh(*P, leg, root ? rise : 0); else lowerLeg(*P, leg, root ? rise : 0);
    }
    else if (r.role == "qshin") lowerLeg(*P, leg, 0);
    else if (n == "snout") generic(*P, {0.3f, 0.9f, 0.86f, 0.88f, 0, 1.04f, vec2(0), 2});
    else if (r.role == "jaw" || n == "jaw") generic(*P, {0.25f, 0.8f, 0.8f, 0.88f, 0, 1, vec2(0), 2});
    else if (starts(n, "hoof")) generic(*P, {0.22f, 0.7f, 1.08f, 0.95f, 0, 1, vec2(0), 1});
    else if (r.role == "tail" || starts(n, "tail")) generic(*P, {0.35f, 0.9f, 0.45f});
    else if (r.role == "ear" || starts(n, "ear")) ear(*P, {0.3f, 0.8f, 0.32f});
    else if (startsAny(n, {"hornTip", "horn", "v_horn", "v_lhorn"})) rooted(*P, {0.45f, 1, 0.18f});
    else if (startsAny(n, {"antler"})) rooted(*P, {0.35f, 1, -1, 0.75f, 0.15f});
    else if (startsAny(n, {"ant", "tine", "v_ant"})) rooted(*P, {0.45f, 1, 0.3f});
    else if (starts(n, "tusk")) rooted(*P, {0.45f, 1, 0.22f, 0.88f, 0, 1, vec2(0, 0.9f)});
    else if (n == "trunk") generic(*P, {0.45f, 1, 0.72f});
    else if (n == "trunkTip") generic(*P, {0.45f, 1, 0.78f});
    else if (n == "mane" || starts(n, "v_ruff")) generic(*P, {0.42f, 1, -1, 0.82f, 0.3f});
    else if (n == "hump") generic(*P, {0.45f, 1, 0.55f, 0.88f, 0, 1.04f, vec2(0), 1});
    else if (n == "udder") udder(*P);
    else if (n == "beard" || starts(n, "v_beard")) rooted(*P, {0.35f, 1, 0.35f});
    else if (starts(n, "wing")) rooted(*P, {0.3f, 1, 0.35f, 0.88f, 0, 1.05f, vec2(0), 0});
    else if (starts(n, "gill")) generic(*P, {0.3f, 1, 0.3f});
    else if (startsAny(n, {"saddle", "v_saddle"})) generic(*P, {0.3f, 0.8f, -1, 0.95f, 0, 1, vec2(0), 2});
    else if (startsAny(n, {"girth", "band", "v_band", "v_ring", "v_strap", "v_drape"})) generic(*P, {0.22f, 0.8f, -1, 0.97f});
    else if (startsAny(n, {"bell", "v_bell"})) generic(*P, {0.4f, 1, 1.18f, 0.88f, 0, 0.7f, vec2(0), 1});
    else if (starts(n, "v_crest")) generic(*P, {0.35f, 1, 0.4f});
    else if (starts(n, "v_plate")) decal(*P);   // (the creature kit's back plates, tools/port/life_kit.py: oval scutes shingled down the back)
    else if (starts(n, "v_hood")) { Gen g; g.bev = 0.3f; g.openFront = true; g.axis = 2; generic(*P, g); }
    else if (n == "ball") generic(*P, {0.45f, 1, -1, 0.8f, 0.2f});
    else generic(*P, {0.4f, 1});   // mud, moss, snow, a patch, a mask, a blaze, a pack, an eye: a rounded piece
  }
}

void finishKitCreature(Build& B) {
  sm::shapeTrappings(B);
  shapeRest(B);
}

} // namespace dq::lpc
