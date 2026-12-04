// assets/creature_lowpoly.cpp — the low-poly creature builder (see creature_lowpoly.h, creature_lowpoly_build.h).
// A part's pictures are laid out in one small picture of its own (each face at two texels a model pixel, so a resource
// pack's skin lands texel for texel; one if that would not fit), and its planes carry their places in it for the shader
// (assets/shaders/voxel.glsl, creature.glsl: face 6, sampled texel-exact); sculpted pieces are planes in one colour
// (face 7). Both are lit as flat facets.
#include "assets/creature_lowpoly_build.h"
#include "assets/creature_lowpoly_small.h"
#include "assets/creature_lowpoly_kit.h"   // (lpc::finishKitCreature: a kit creature's own parts)
#include <cmath>
#include <algorithm>

namespace dq {
namespace lpc {
namespace {
constexpr int PIC = 32;          // a face picture's side (render/creature_models TILE)
constexpr int ATLAS_MAX = 128;   // a part's picture at most this many texels each way (voxelPackUV: 12 bits of 1/32)
const vec3 AX[3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};

float lum(u32 c) { return (c & 255) * 0.299f + ((c >> 8) & 255) * 0.587f + ((c >> 16) & 255) * 0.114f; }

struct TV { vec3 p; u8 nao; u32 rgba; };
struct Rect { int x = 0, y = 0, w = 1, h = 1; };

// the face's picture size in model pixels (across, down) for a box of size n
vec2 faceSize(int f, vec3 n) { return f < 2 ? vec2(n.z, n.y) : f < 4 ? vec2(n.x, n.z) : vec2(n.x, n.y); }
// a point of the box (q: 0..1 each way) on face f -> (s, t) across and down that face's picture (as render/creature_models
// voxelPart reads them)
vec2 faceST(int f, vec3 q) {
  switch (f) {
    case 0: return {1 - q.z, 1 - q.y};
    case 1: return {q.z, 1 - q.y};
    case 2: return {q.x, q.z};
    case 3: return {1 - q.x, q.z};
    case 4: return {q.x, 1 - q.y};
    default: return {1 - q.x, 1 - q.y};
  }
}
} // namespace

u32 shadeCol(u32 c, float k) { return voxRGBA((int)((c & 255) * k + 0.5f), (int)(((c >> 8) & 255) * k + 0.5f), (int)(((c >> 16) & 255) * k + 0.5f)); }
u32 mixCol(u32 a, u32 b, float k) {
  auto ch = [&](int s) { return (int)(((a >> s) & 255) * (1 - k) + ((b >> s) & 255) * k + 0.5f); };
  return voxRGBA(ch(0), ch(8), ch(16));
}

struct PartData {
  bool used = false;
  std::vector<TV> v;
  std::shared_ptr<VoxelTexture> tex;
  Rect rect[6];
  u32 mean = 0;
  int sheer = 0;   // Loft::sheer, as its first loft set it
  bool tiled = false;  // Loft::tile, as its first loft set it: each face's picture kept whole (32 x 32), laid again and again
  bool glow = false;   // the rig part glows (RigPart glow / unlit): its picture's texels marked so (LOWPOLY_GLOW_TEXEL)
  std::unique_ptr<Part> obj;
};

struct Build::Impl {
  const std::vector<CreaturePics>& pics;
  const std::vector<u8>& hidden;
  LowPolyCreature& out;
  std::vector<PartData> P;
  Impl(const std::vector<CreaturePics>& p, const std::vector<u8>& h, LowPolyCreature& o) : pics(p), hidden(h), out(o) {}
};

namespace {
const CreaturePics& picsOf(const Build& B, int i) { static const CreaturePics none; return i >= 0 && i < (int)B.I->pics.size() ? B.I->pics[i] : none; }
u32 picAt(const std::vector<u32>& pic, float s, float t) {
  if (pic.size() != (size_t)PIC * PIC) return 0;
  return pic[(size_t)clampv((int)std::floor(t * PIC), 0, PIC - 1) * PIC + clampv((int)std::floor(s * PIC), 0, PIC - 1)];
}
// the mean of a part's pictures; a voxel list's commonest colour; else a mid grey
u32 meanColour(const RigPart& rp, const CreaturePics& F) {
  u64 r = 0, g = 0, b = 0, k = 0;
  for (auto& f : F) for (u32 c : f) if (c) { r += c & 255; g += (c >> 8) & 255; b += (c >> 16) & 255; k++; }
  if (k) return voxRGBA((int)(r / k), (int)(g / k), (int)(b / k));
  if (rp.vox.is_object() && rp.vox.contains("c") && rp.vox["c"].is_array()) {
    std::unordered_map<u32, int> n; u32 best = 0; int bn = 0;
    for (auto& c : rp.vox["c"]) if (c.is_array() && c.size() >= 7) {
      const u32 rgb = c[6].get<u32>(); const int cnt = std::max(1, c[3].get<int>() * c[4].get<int>() * c[5].get<int>());
      if ((n[rgb] += cnt) > bn) { bn = n[rgb]; best = rgb; }
    }
    if (bn) return voxRGBA((int)((best >> 16) & 255), (int)((best >> 8) & 255), (int)(best & 255));
  }
  return voxRGBA(200, 200, 200);
}
} // namespace

// ------------------------------------------------------------------ the part's picture
// each face's picture resampled to the face's own size (texel-exact for a 32-a-block picture), clear texels the part's
// mean (its planes are solid), a dark feature thinner than a texel kept where a picture is shrunk (a pair of eyes)
static void makeAtlas(PartData& D, const CreaturePics& F, vec3 boxN, float calm = 0) {
  if (D.tex) return;
  Rect rc[6]; int W = 0, H = 0;
  for (int R2 : {4, 2, 1}) {   // texels per model pixel x 2: two (a 32-a-block picture texel for texel), else one, else half
    int x = 0, y = 0, rowH = 0; W = 0;
    int order[6] = {0, 1, 2, 3, 4, 5};
    for (int i = 0; i < 6; i++) {
      const vec2 s = faceSize(order[i], boxN);
      Rect& r = rc[order[i]];
      r.w = std::max(1, (int)std::lround(s.x * R2 * 0.5f)); r.h = std::max(1, (int)std::lround(s.y * R2 * 0.5f));
      if (D.tiled) r.w = r.h = PIC;   // (laid again and again: the picture whole)
      if (x + r.w > ATLAS_MAX) { x = 0; y += rowH; rowH = 0; }
      r.x = x; r.y = y; x += r.w; rowH = std::max(rowH, r.h); W = std::max(W, x);
    }
    H = y + rowH;
    if (W <= ATLAS_MAX && H <= ATLAS_MAX) break;
  }
  auto T = std::make_shared<VoxelTexture>();
  T->w = std::max(1, W); T->h = std::max(1, H); T->px.assign((size_t)T->w * T->h * 4, 0);
  for (int f = 0; f < 6; f++) {
    D.rect[f] = rc[f];
    const std::vector<u32>& pic = F[f];
    float med = 0;
    if (pic.size() == (size_t)PIC * PIC) { std::vector<float> ls; for (u32 c : pic) if (c) ls.push_back(lum(c)); if (!ls.empty()) { std::nth_element(ls.begin(), ls.begin() + ls.size() / 2, ls.end()); med = ls[ls.size() / 2]; } }
    const Rect& r = rc[f];
    for (int j = 0; j < r.h; j++) for (int i = 0; i < r.w; i++) {
      u32 c = picAt(pic, (i + 0.5f) / r.w, (j + 0.5f) / r.h);
      if (c && med >= 50 && (r.w < PIC || r.h < PIC)) {   // shrunk: the darkest of the texels it covers when that one is a dark feature
        const int x0 = i * PIC / r.w, x1 = std::max(x0 + 1, (i + 1) * PIC / r.w), y0 = j * PIC / r.h, y1 = std::max(y0 + 1, (j + 1) * PIC / r.h);
        u32 dark = 0; float dl = 1e9f;
        for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) { const u32 q = pic[(size_t)y * PIC + x]; if (q && lum(q) < dl) { dl = lum(q); dark = q; } }
        if (dark && dl < med * 0.55f) c = dark;
      }
      const bool clear = !c, lit = (c >> 24) == VOXEL_GLOW;   // (lit: a texel its picture marks glowing, lava in a seam: data/creature_glow.json)
      if (!c) c = D.mean;
      if (calm > 0) c = mixCol(c, D.mean, calm);   // (Build::calm: a busy picture eased toward the part's mean)
      u8* t = T->px.data() + ((size_t)(r.y + j) * T->w + r.x + i) * 4;
      t[0] = (u8)(c & 255); t[1] = (u8)((c >> 8) & 255); t[2] = (u8)((c >> 16) & 255); t[3] = clear && D.sheer ? 0 : D.glow || lit ? LOWPOLY_GLOW_TEXEL : 255;
    }
    if (D.sheer < 2) continue;
    // a membrane: of what is not clear, only its edge (a texel by a clear one or the face's border) and its veins (texels
    // well off the face's own tone) are kept
    std::vector<u8> keep((size_t)r.w * r.h, 0);
    std::vector<float> ls;
    auto at = [&](int i, int j) { return T->px.data() + ((size_t)(r.y + j) * T->w + r.x + i) * 4; };
    for (int j = 0; j < r.h; j++) for (int i = 0; i < r.w; i++) if (at(i, j)[3]) ls.push_back(at(i, j)[0] * 0.3f + at(i, j)[1] * 0.59f + at(i, j)[2] * 0.11f);
    if (ls.empty()) continue;
    std::nth_element(ls.begin(), ls.begin() + ls.size() / 2, ls.end());
    const float tone = std::max(1.f, ls[ls.size() / 2]);
    for (int j = 0; j < r.h; j++) for (int i = 0; i < r.w; i++) {
      const u8* p = at(i, j);
      if (!p[3]) continue;
      bool edge = r.w < 3 || r.h < 3;   // (a thin face, the wing's edge: all of it)
      const int nb[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
      for (auto& d : nb) { const int a = i + d[0], b = j + d[1]; if (a < 0 || b < 0 || a >= r.w || b >= r.h || !at(a, b)[3]) edge = true; }
      const float l = p[0] * 0.3f + p[1] * 0.59f + p[2] * 0.11f;
      keep[(size_t)j * r.w + i] = edge || std::fabs(l - tone) > tone * 0.12f;
    }
    for (int j = 0; j < r.h; j++) for (int i = 0; i < r.w; i++) if (!keep[(size_t)j * r.w + i]) at(i, j)[3] = 0;
  }
  D.tex = T;
}

// ------------------------------------------------------------------ emitting
namespace {
void put(PartData& D, vec3 p, u8 nao, u32 rgba) { D.v.push_back({p, nao, rgba}); }
// a quad turned to face `hint`; textured (uv in the part's picture) or one colour
void quadOut(PartData& D, const vec3 q[4], const vec2* uv, u32 col, vec3 hint, int shade) {
  const vec3 n = glm::cross(q[1] - q[0], q[2] - q[0]) + glm::cross(q[2] - q[0], q[3] - q[0]);
  if (glm::dot(n, n) < 1e-8f) return;
  const bool flip = glm::dot(n, hint) < 0;
  vec2 c(0); if (uv) c = (uv[0] + uv[1] + uv[2] + uv[3]) * 0.25f;
  for (int k = 0; k < 4; k++) {
    const int i = flip ? (4 - k) & 3 : k;
    if (uv) {
      vec2 t = uv[i];   // (a hair inside its own texels, so an edge never takes its neighbour's)
      t.x += t.x > c.x + 0.02f ? -1.f / 32 : t.x < c.x - 0.02f ? 1.f / 32 : 0;
      t.y += t.y > c.y + 0.02f ? -1.f / 32 : t.y < c.y - 0.02f ? 1.f / 32 : 0;
      put(D, q[i], (u8)(VOXEL_FACE_TEX | clampv(shade, 0, 3) << 3), voxelPackUV(t));
    } else put(D, q[i], (u8)(VOXEL_FACE_FLAT | clampv(shade, 0, 3) << 3), (col & 0xFFFFFFu) | ((col >> 24) == VOXEL_GLOW ? (u32)VOXEL_GLOW << 24 : 0xFF000000u));   // (glowCol: unlit)
  }
}
Key keyAt(const std::vector<Key>& K, float t) {
  if (K.empty()) return Key{t};
  if (t <= K.front().t) return K.front();
  if (t >= K.back().t) return K.back();
  for (size_t i = 1; i < K.size(); i++) if (t <= K[i].t) {
    const Key& a = K[i - 1]; const Key& b = K[i];
    const float k = (t - a.t) / std::max(1e-5f, b.t - a.t);
    auto L = [&](float x, float y) { return x + (y - x) * k; };
    return {t, L(a.su, b.su), L(a.sv, b.sv), L(a.ou, b.ou), L(a.ov, b.ov), L(a.wTop, b.wTop), L(a.wBot, b.wBot)};
  }
  return K.back();
}
} // namespace

// ------------------------------------------------------------------ Part
Part::Part(Build& b, int index) : B(b), idx(index) {
  const RigPart& p = b.M.parts[index];
  mn = p.min * 16.f; mx = p.max * 16.f;
}
const RigPart& Part::rig() const { return B.M.parts[idx]; }
float Part::side() const {
  const RigPart& p = rig();
  if (p.side) return (float)p.side;
  vec3 piv(0); for (int q = idx; q >= 0; q = B.M.parts[q].parent) piv += B.M.parts[q].pivot;
  return piv.x + (p.min.x + p.max.x) * 0.5f < 0 ? -1.f : 1.f;
}
u32 Part::colour(int f, float s, float t) const { const u32 c = picAt(picsOf(B, idx)[clampv(f, 0, 5)], s, t); return c ? c : mean(); }
u32 Part::texel(int f, float s, float t) const { return picAt(picsOf(B, idx)[clampv(f, 0, 5)], s, t); }
float Part::hit(vec3 o, vec3 d) const {
  const PartData& D = B.I->P[idx];
  float best = -1;
  for (size_t q = 0; q + 3 < D.v.size(); q += 4) for (int k = 0; k < 2; k++) {   // (each plane as its two triangles)
    const vec3 a = D.v[q].p, b = D.v[q + 1 + k].p, c = D.v[q + 2 + k].p, e1 = b - a, e2 = c - a, pv = glm::cross(d, e2);
    const float det = glm::dot(e1, pv);
    if (std::fabs(det) < 1e-9f) continue;
    const vec3 tv = o - a; const float u = glm::dot(tv, pv) / det;
    if (u < 0 || u > 1) continue;
    const vec3 qv = glm::cross(tv, e1); const float w = glm::dot(d, qv) / det;
    if (w < 0 || u + w > 1) continue;
    const float s = glm::dot(e2, qv) / det;
    if (s >= 0 && (best < 0 || s < best)) best = s;
  }
  return best;
}
u32 Part::mean() const { return B.I->P[idx].mean; }
void Part::flat(const vec3 q[4], u32 col, vec3 hint, int shade) { quadOut(B.I->P[idx], q, nullptr, col, hint, shade); }

void Part::loft(const Loft& L) {
  PartData& D = B.I->P[idx];
  const vec3 bmn = L.ownBox ? L.mn : mn, bmx = L.ownBox ? L.mx : mx;
  const vec3 n = glm::max(bmx - bmn, vec3(1e-3f));
  if (!D.tex) { D.sheer = L.sheer; D.tiled = L.tile > 0; }
  makeAtlas(D, picsOf(B, idx), glm::max(mx - mn, vec3(1e-3f)), B.calm);
  const float tl = D.tiled && L.tile > 0 ? std::max(L.tile, 0.25f) : 0;   // (a picture every tl px along each face)
  const int a = clampv(L.axis, 0, 2), u = a == 0 ? 2 : 0, v = a == 1 ? 2 : 1;
  const vec3 c = (bmn + bmx) * 0.5f, h = n * 0.5f;
  const float bu = std::min(L.bevU, h[u] * 0.9f), bv = std::min(L.bevV, h[v] * 0.9f);
  const bool bev = bu > 0.01f && bv > 0.01f, mid = L.puff > 0;
  auto lines = [&](int ax, float b) {
    std::vector<float> r{bmn[ax], bmx[ax]};
    if (bev) { r.push_back(bmn[ax] + b); r.push_back(bmx[ax] - b); }
    if (mid) r.push_back(c[ax]);
    if (tl > 0) for (float x = bmn[ax] + tl; x < bmx[ax] - 0.05f && r.size() < 80; x += tl) r.push_back(x);   // (a cut where each picture ends)
    std::sort(r.begin(), r.end()); r.erase(std::unique(r.begin(), r.end(), [](float x, float y) { return std::fabs(x - y) < 0.01f; }), r.end());
    return r;
  };
  const std::vector<float> U = lines(u, bu), V = lines(v, bv);
  std::vector<float> T{bmn[a], bmx[a]};
  for (const Key& k : L.keys) { const float t = bmn[a] + k.t * n[a]; if (t > bmn[a] + 0.01f && t < bmx[a] - 0.01f) T.push_back(t); }
  if (tl > 0) for (float x = bmn[a] + tl; x < bmx[a] - 0.05f && T.size() < 120; x += tl) T.push_back(x);
  std::sort(T.begin(), T.end()); T.erase(std::unique(T.begin(), T.end(), [](float x, float y) { return std::fabs(x - y) < 0.01f; }), T.end());
  const float pull = 0.5f * (1 - 0.45f * clampv(L.round, 0.f, 1.f));
  auto deform = [&](vec3 p) {
    const Key k = keyAt(L.keys, (p[a] - bmn[a]) / n[a]);
    const float du0 = p[u] - c[u], dv0 = p[v] - c[v];
    float du = du0, dv = dv0;
    if (bev) {
      const float eu = clampv((std::fabs(du0) - (h[u] - bu)) / bu, 0.f, 1.f), ev = clampv((std::fabs(dv0) - (h[v] - bv)) / bv, 0.f, 1.f), kk = eu * ev * pull;
      du -= (du0 < 0 ? -1.f : 1.f) * bu * kk; dv -= (dv0 < 0 ? -1.f : 1.f) * bv * kk;
    }
    const bool onU = std::fabs(std::fabs(du0) - h[u]) < 1e-3f, onV = std::fabs(std::fabs(dv0) - h[v]) < 1e-3f;
    if (mid) {   // the crease down the middle of each long face
      if (std::fabs(du0) < 1e-3f && onV) dv += (dv0 < 0 ? -1.f : 1.f) * L.puff;
      if (std::fabs(dv0) < 1e-3f && onU) du += (du0 < 0 ? -1.f : 1.f) * L.puff;
    }
    const float w = dv0 >= 0 ? 1 + (k.wTop - 1) * clampv(dv0 / h[v], 0.f, 1.f) : 1 + (k.wBot - 1) * clampv(-dv0 / h[v], 0.f, 1.f);
    du *= k.su * w; dv *= k.sv;
    vec3 o;
    o[u] = c[u] + k.ou + du; o[v] = c[v] + k.ov + dv; o[a] = p[a];
    // an end cap's middle (inside its bevel ring) pushed out
    const int end = std::fabs(p[a] - bmn[a]) < 1e-3f ? 0 : std::fabs(p[a] - bmx[a]) < 1e-3f ? 1 : -1;
    if (end >= 0 && L.dome[end] != 0 && std::fabs(du0) < h[u] - 1e-3f && std::fabs(dv0) < h[v] - 1e-3f) {
      float d = L.dome[end];
      if (mid && std::fabs(du0) < 1e-3f && std::fabs(dv0) < 1e-3f) d *= 1.3f;
      o[a] += end ? d : -d;
    }
    return o;
  };
  // (keepPicture: where the part's own box has its picture, a slab of a cube taking its own band of it)
  const vec3 pmn = L.ownBox && L.keepPicture ? mn : bmn, pn = L.ownBox && L.keepPicture ? glm::max(mx - mn, vec3(1e-3f)) : n;
  auto uvOf = [&](int f, vec3 p) {
    const vec3 q0 = (p - pmn) / pn, q = glm::clamp(q0, vec3(0), vec3(1));
    vec2 st = faceST(f, q);
    const Rect& r = D.rect[f];
    // (a point past the picture's box, as a joint reaching into the body is: held half a texel inside the face's own
    // picture, so a plane all of whose corners are held to one edge reads that edge's texel, not its neighbour's in the
    // atlas, or a gap)
    if (q != q0) st = glm::clamp(st, vec2(0.5f / r.w, 0.5f / r.h), vec2(1 - 0.5f / r.w, 1 - 0.5f / r.h));
    return vec2(r.x + st.x * r.w, r.y + st.y * r.h);
  };
  // laid again and again: where on its face a point of the box is, in pictures (s, t); a cell takes the picture its middle
  // is in, its corners at that picture's edges
  auto tileAt = [&](int f, vec3 p) {
    const vec3 q = glm::clamp((p - bmn) / n, vec3(0), vec3(1));
    return faceST(f, q) * faceSize(f, n) / tl;
  };
  auto cell = [&](int f, vec3 p0, vec3 p1, vec3 p2, vec3 p3, vec3 hint) {
    const vec3 b[4] = {p0, p1, p2, p3};
    vec3 q[4]; vec2 uv[4];
    for (int i = 0; i < 4; i++) { q[i] = deform(b[i]); uv[i] = uvOf(f, b[i]); }
    if (tl > 0) {
      const vec2 k = glm::floor(tileAt(f, (p0 + p1 + p2 + p3) * 0.25f));
      const Rect& r = D.rect[f];
      for (int i = 0; i < 4; i++) { const vec2 l = glm::clamp(tileAt(f, b[i]) - k, vec2(0), vec2(1)); uv[i] = vec2(r.x + l.x * r.w, r.y + l.y * r.h); }
    }
    quadOut(D, q, uv, 0, hint, 3);
  };
  // the four long faces
  for (int side = 0; side < 4; side++) {
    const int nAx = side < 2 ? u : v, oAx = side < 2 ? v : u;
    const float sg = side & 1 ? -1.f : 1.f;
    const int f = nAx * 2 + (sg > 0 ? 0 : 1);
    const std::vector<float>& W = side < 2 ? V : U;
    const float at = sg > 0 ? bmx[nAx] : bmn[nAx];
    for (size_t i = 0; i + 1 < T.size(); i++) for (size_t j = 0; j + 1 < W.size(); j++) {
      auto P = [&](float t, float w) { vec3 p; p[a] = t; p[oAx] = w; p[nAx] = at; return p; };
      cell(f, P(T[i], W[j]), P(T[i + 1], W[j]), P(T[i + 1], W[j + 1]), P(T[i], W[j + 1]), AX[nAx] * sg);
    }
  }
  // the ends: a flat end is one plane, a fan from its middle to its outline (every line's end round its edge, so the
  // picture is laid on it as on the box); a domed one the grid
  for (int e = 0; e < 2; e++) {
    if (!L.cap[e]) continue;
    const int f = a * 2 + (e ? 0 : 1);
    const float at = e ? bmx[a] : bmn[a];
    const vec3 hint = AX[a] * (e ? 1.f : -1.f);
    auto P = [&](float x, float y) { vec3 p; p[a] = at; p[u] = x; p[v] = y; return p; };
    if (L.dome[e] == 0 && tl <= 0) {
      std::vector<vec3> ring;
      for (size_t i = 0; i + 1 < U.size(); i++) ring.push_back(P(U[i], V.front()));
      for (size_t j = 0; j + 1 < V.size(); j++) ring.push_back(P(U.back(), V[j]));
      for (size_t i = U.size() - 1; i > 0; i--) ring.push_back(P(U[i], V.back()));
      for (size_t j = V.size() - 1; j > 0; j--) ring.push_back(P(U.front(), V[j]));
      const size_t m = ring.size();
      const vec3 mid = P(c[u], c[v]);
      for (size_t k = 0; k < m; k += 2) cell(f, mid, ring[k], ring[(k + 1) % m], ring[(k + 2) % m], hint);
      continue;
    }
    for (size_t i = 0; i + 1 < U.size(); i++) for (size_t j = 0; j + 1 < V.size(); j++)
      cell(f, P(U[i], V[j]), P(U[i + 1], V[j]), P(U[i + 1], V[j + 1]), P(U[i], V[j + 1]), hint);
  }
}

void Part::tube(const std::vector<Ring>& R, int sides, bool capStart, bool capEnd) {
  if (R.size() < 2) return;
  PartData& D = B.I->P[idx];
  const int ns = clampv(sides, 3, 12);
  const float k = 1.f / std::cos(PI / ns);
  std::vector<std::vector<vec3>> pts(R.size());
  std::vector<vec3> dirs(R.size());
  for (size_t i = 0; i < R.size(); i++) {
    vec3 d = R[std::min(i + 1, R.size() - 1)].c - R[i > 0 ? i - 1 : 0].c;
    if (glm::dot(d, d) < 1e-10f) d = vec3(0, 1, 0);
    d = glm::normalize(d); dirs[i] = d;
    vec3 w = R[i].w - d * glm::dot(R[i].w, d);
    if (glm::dot(w, w) < 1e-8f) w = std::fabs(d.y) < 0.9f ? glm::cross(d, vec3(0, 1, 0)) : glm::cross(d, vec3(1, 0, 0));
    w = glm::normalize(w);
    const vec3 t = glm::normalize(glm::cross(d, w));
    for (int s = 0; s < ns; s++) {
      const float th = 2 * PI * s / ns + PI / ns;
      pts[i].push_back(R[i].c + w * (R[i].rw * std::cos(th) * k) + t * (R[i].rt * std::sin(th) * k));
    }
  }
  for (size_t i = 0; i + 1 < R.size(); i++) {
    const vec3 mc = (R[i].c + R[i + 1].c) * 0.5f;
    for (int s = 0; s < ns; s++) {
      const vec3 q[4] = {pts[i][s], pts[i][(s + 1) % ns], pts[i + 1][(s + 1) % ns], pts[i + 1][s]};
      const vec3 m = (q[0] + q[1] + q[2] + q[3]) * 0.25f;
      vec3 hint = m - mc; hint -= dirs[i] * glm::dot(hint, dirs[i]) * 0.5f;
      quadOut(D, q, nullptr, R[i].col, hint, 3);
    }
  }
  auto cap = [&](size_t i, vec3 hint, u32 col) {
    for (int s = 1; s + 1 < ns; s += 2) {
      const vec3 q[4] = {pts[i][0], pts[i][s], pts[i][s + 1], pts[i][std::min(s + 2, ns - 1)]};
      quadOut(D, q, nullptr, col, hint, 2);
    }
  };
  if (capStart) cap(0, -dirs.front(), R.front().col);
  if (capEnd) cap(R.size() - 1, dirs.back(), R[R.size() - 2].col);
}

void Part::plate(const std::vector<vec3>& O, vec3 nrm, float thick, u32 col) {
  if (O.size() < 3) return;
  PartData& D = B.I->P[idx];
  const vec3 N = glm::normalize(nrm) * (thick * 0.5f);
  vec3 ctr(0); for (auto& p : O) ctr += p / (float)O.size();
  const size_t m = O.size();
  for (int s = 0; s < 2; s++) {   // the two faces, as a fan of quads
    const vec3 off = s ? -N : N;
    for (size_t k = 1; k + 1 < m; k += 2) {
      const vec3 q[4] = {O[0] + off, O[k] + off, O[k + 1] + off, O[std::min(k + 2, m - 1)] + off};
      quadOut(D, q, nullptr, col, off, 3);
    }
  }
  for (size_t k = 0; k < m; k++) {   // its edge
    const vec3 a = O[k], b = O[(k + 1) % m];
    const vec3 q[4] = {a + N, b + N, b - N, a - N};
    quadOut(D, q, nullptr, shadeCol(col, 0.92f), (a + b) * 0.5f - ctr, 2);
  }
}

// ------------------------------------------------------------------ Build
Build::Build(const RigModel& m, const std::vector<CreaturePics>& pics, const std::vector<u8>& hidden, LowPolyCreature& out)
    : M(m), I(std::make_unique<Impl>(pics, hidden, out)) {
  I->P.resize(M.parts.size());
  static const CreaturePics none;
  for (size_t i = 0; i < M.parts.size(); i++) {
    I->P[i].mean = meanColour(M.parts[i], i < pics.size() ? pics[i] : none);
    I->P[i].glow = M.parts[i].glow || M.parts[i].unlit;
  }
}
Build::~Build() = default;

Part* Build::part(const std::string& name) {
  const int i = M.find(name);
  if (i < 0 || (i < (int)I->hidden.size() && I->hidden[i])) return nullptr;
  PartData& D = I->P[i];
  if (!D.obj) D.obj = std::make_unique<Part>(*this, i);
  D.used = true;
  return D.obj.get();
}
void Build::each(const std::function<bool(const RigPart&)>& which, const std::function<void(Part&)>& fn) {
  for (const RigPart& p : M.parts) if (which(p)) if (Part* q = part(p.name)) fn(*q);
}
bool Build::isShaped(int part) const { return part >= 0 && part < (int)I->P.size() && I->P[part].used; }
u32 Build::meanOf(const std::string& name, u32 fallback) const {
  const int i = M.find(name);
  return i < 0 ? fallback : I->P[i].mean;
}

} // namespace lpc

// ------------------------------------------------------------------ the species
static const std::vector<lpc::Species>& speciesList() {
  static const std::vector<lpc::Species> S = [] {
    std::vector<lpc::Species> v;
    lpc::farmSpecies(v);
    lpc::quadSpecies(v);
    lpc::dragonSpecies(v);
    lpc::smallSpecies(v);
    lpc::monsterSpecies(v);
    lpc::guardianSpecies(v);
    lpc::importSpecies(v);
    return v;
  }();
  return S;
}
static const lpc::Species* speciesFor(const RigModel& M) {
  auto fits = [&](const lpc::Species& s) { return !s.rig || M.rig == s.rig; };
  for (const auto& s : speciesList()) if (M.key == s.name && fits(s)) return &s;
  if (!M.lowPolyAs.empty()) for (const auto& s : speciesList()) if (M.lowPolyAs == s.name && fits(s)) return &s;   // (a kit creature: its plan's shaper)
  if (!M.packBase.empty()) for (const auto& s : speciesList()) if (M.packBase == s.name && fits(s)) return &s;
  for (const auto& s : speciesList()) if (s.prefix && M.key.rfind(std::string(s.name) + "_", 0) == 0 && fits(s)) return &s;
  for (const auto& s : speciesList()) if (s.anyOfRig && s.rig && M.rig == s.rig) return &s;   // (an imported creature: its own cubed parts)
  return nullptr;
}
std::string lowPolySpeciesOf(const RigModel& M) { const lpc::Species* s = speciesFor(M); return s ? s->name : ""; }
// (a kit creature carries pieces its plan's own animal has none of, plates, horns, spikes, crystals: its plan's budget and a third)
size_t lowPolyCreatureBudget(const RigModel& M) { const lpc::Species* s = speciesFor(M); return !s ? 0 : M.lowPolyAs.empty() ? s->budget : s->budget * 4 / 3; }
bool lowPolyCreatureFor(const RigModel& M, int look) { const lpc::Species* s = speciesFor(M); return s && (look == 1 || s->always); }

// every part built: its planes on the mesh grid (part space, model pixels), its picture
static void finishParts(lpc::Build& B, LowPolyCreature& out) {
  for (size_t i = 0; i < B.M.parts.size(); i++) {
    lpc::PartData& D = B.I->P[i];
    if (!D.used) continue;
    out.shaped[i] = 1;
    LowPolyMesh& m = out.part[i];
    m.voxel = 1.f / 64.f;
    m.md.verts.clear();
    if (D.v.empty()) continue;
    vec3 lo(1e9f);
    for (const lpc::TV& t : D.v) lo = glm::min(lo, t.p);
    m.origin = glm::floor(lo) - vec3(1);
    bool tex = false;
    for (const lpc::TV& t : D.v) {
      const vec3 g = (t.p - m.origin) / m.voxel;
      VoxelVertex vv;
      vv.x = (u16)clampv((int)std::lround(g.x), 0, 65535); vv.y = (u16)clampv((int)std::lround(g.y), 0, 65535); vv.z = (u16)clampv((int)std::lround(g.z), 0, 65535);
      vv.nao = t.nao; vv.pad = 0; vv.rgba = t.rgba;
      tex = tex || (t.nao & 7) == VOXEL_FACE_TEX;
      m.md.verts.push_back(vv);
    }
    if (tex) m.md.tex = D.tex;
  }
}

// a baby's proportions: the rig's root legs shortened to `legs` along themselves, every other root (the body) lowered
// onto them by as much, the head `head` times bigger about its neck; each part's change carried down to it in its own
// part space from its parent's (what hangs from the head grows with it, a shin shortens with its thigh)
void lpc::babyTransforms(const RigModel& M, float head, float legs, std::vector<mat4>& out) {
  const size_t n = M.parts.size();
  out.assign(n, mat4(1));
  auto isLeg = [](const RigPart& p) { return p.parent < 0 && (p.role == "qleg" || p.role == "bleg"); };
  // (the hips of the legs it stands on: a kangaroo's arms, held up off the ground, aren't what it's lowered onto)
  float hip = 0, anyHip = 0;
  for (const RigPart& p : M.parts) if (isLeg(p)) {
    anyHip = std::max(anyHip, p.pivot.y);
    float low = p.pivot.y + p.min.y;
    for (const RigPart& q : M.parts) if (q.parent >= 0 && &M.parts[q.parent] == &p) low = std::min(low, p.pivot.y + q.pivot.y + q.min.y);   // (a shin under it)
    if (low < 0.06f) hip = std::max(hip, p.pivot.y);
  }
  if (hip <= 0) hip = anyHip;
  const float drop = hip * (1 - legs);
  for (size_t i = 0; i < n; i++) {
    const RigPart& p = M.parts[i];
    mat4 B(1);
    if (p.parent < 0 || p.parent >= (int)i) {
      B = glm::translate(mat4(1), vec3(0, -drop, 0));
      if (isLeg(p)) B = B * glm::scale(mat4(1), vec3(1, legs, 1));
    } else {
      mat4 A = glm::translate(mat4(1), p.pivot);
      if (p.rest.y) A = glm::rotate(A, p.rest.y, vec3(0, 1, 0));
      if (p.rest.x) A = glm::rotate(A, p.rest.x, vec3(1, 0, 0));
      if (p.rest.z) A = glm::rotate(A, p.rest.z, vec3(0, 0, 1));
      B = glm::inverse(A) * out[p.parent] * A;
    }
    // (a frog's, a turtle's, a spider's head too)
    if (p.role == "qhead" || p.role == "bhead" || p.role == "fhead" || p.role == "thead" || p.role == "shead") B = B * glm::scale(mat4(1), vec3(head));
    out[i] = B;
  }
}

bool buildLowPolyCreature(const RigModel& M, const std::vector<CreaturePics>& pics, const std::vector<u8>& hidden, LowPolyCreature& out) {
  const lpc::Species* sp = speciesFor(M);
  out.part.assign(M.parts.size(), LowPolyMesh());
  out.shaped.assign(M.parts.size(), 0);
  out.baby.clear();
  if (!sp) return false;
  std::vector<CreaturePics> own;   // (an imported creature's voxel parts: their pictures from their voxels)
  if (sp->anyOfRig) { own = pics; lpc::importPictures(M, own); }
  lpc::Build B(M, sp->anyOfRig ? own : pics, hidden, out);
  sp->shape(B);
  // a look's ring or band round a body, a neck or a limb (a cow's white belt, a bell's collar, a ghoul's wraps) left
  // unshaped by its species: a rounded band hugging what it goes round (as a box it stood out of the rounded body, a
  // white slab through the cow)
  lpc::sm::shapeTrappings(B, true);   // (hugging what it goes round: creature_lowpoly_trappings.cpp band)
  for (const RigPart& rp : M.parts) {
    if (rp.name.rfind("v_ring", 0) != 0 && rp.name.rfind("v_band", 0) != 0) continue;
    const int idx = M.find(rp.name);
    if (idx < 0 || B.isShaped(idx)) continue;
    lpc::Part* T = B.part(rp.name);
    if (!T) continue;
    const vec3 e = T->mx - T->mn, h = e * 0.5f;
    lpc::Loft L;
    L.axis = e.x <= e.y && e.x <= e.z ? 0 : e.y <= e.z ? 1 : 2;   // (round its thinnest way: the band's width)
    const int u = L.axis == 0 ? 2 : 0, v = L.axis == 1 ? 2 : 1;
    L.bevU = h[u] * 0.46f; L.bevV = h[v] * 0.46f; L.round = 1;
    L.ownBox = true; L.mn = T->mn; L.mx = T->mx; L.keepPicture = true;
    L.keys = {{0, 0.97f, 0.97f}, {0.2f, 1, 1}, {0.8f, 1, 1}, {1, 0.97f, 0.97f}};
    T->loft(L);
  }
  if (!M.lowPolyAs.empty()) lpc::finishKitCreature(B);   // (a kit creature: the parts the kit put on it that its plan's shaper doesn't know)
  finishParts(B, out);
  if (sp->babyHead > 0 && sp->babyLegs > 0) lpc::babyTransforms(M, sp->babyHead, sp->babyLegs, out.baby);
  else if (sp->baby) sp->baby(M, out.baby);   // (a rig of its own kind: the species' own proportions)
  return true;
}

void buildLowPolyBox(const CreaturePics& pics, vec3 n, LowPolyMesh& out) {
  RigModel M; M.key = "box";
  RigPart p; p.name = "box"; p.min = -n / 32.f; p.max = n / 32.f;
  M.parts.push_back(p); M.index["box"] = 0;
  LowPolyCreature C; C.part.assign(1, LowPolyMesh()); C.shaped.assign(1, 0);
  const std::vector<CreaturePics> P{pics}; const std::vector<u8> H{0};
  lpc::Build B(M, P, H, C);
  if (lpc::Part* q = B.part("box")) {
    lpc::Loft L;
    L.axis = n.z >= n.x && n.z >= n.y ? 2 : n.y >= n.x ? 1 : 0;
    const int u = L.axis == 0 ? 2 : 0, v = L.axis == 1 ? 2 : 1;
    L.bevU = std::min(1.2f, n[u] * 0.18f); L.bevV = std::min(1.2f, n[v] * 0.18f); L.round = 0.5f;
    L.keys = {{0, 0.94f, 0.94f}, {std::min(0.3f, 1.f / std::max(1.f, n[L.axis])), 1, 1}, {1 - std::min(0.3f, 1.f / std::max(1.f, n[L.axis])), 1, 1}, {1, 0.94f, 0.94f}};
    q->loft(L);
  }
  finishParts(B, C);
  out = std::move(C.part[0]);
}

} // namespace dq
