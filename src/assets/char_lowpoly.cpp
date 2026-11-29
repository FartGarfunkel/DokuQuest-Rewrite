// assets/char_lowpoly.cpp — the low-poly character body (see char_lowpoly.h). All of the geometry is made here:
// a part is its skin box cut into one cell per pixel, the outer faces coloured by their pixels, and every corner
// moved by the part's Shape. Ends (hands, boots) are a second profile below a row found in the skin, joined to the
// limb by a small ledge (a cuff over a wrist, a boot top round a trouser leg).
#include "assets/char_lowpoly.h"
#include <cmath>
#include <algorithm>
#include <functional>

namespace dq {
namespace {
int g_look = 1;

// one key of a profile: at model height y the cross-section is scaled (sx, sz) about the box's middle, moved ox outward
struct Key { float y, sx, sz, ox; };
struct Shape {
  vec3 mn{0}, mx{0};             // the skin box (model pixels)
  std::vector<Key> prof[2];      // 0 the part, 1 its end (hand / boot): rows below endRows
  int endRows = 0;               // skin rows from the bottom shaped by prof[1] (0: none)
  bool ledge = false;            // the two profiles differ where they meet: close the step
  float chamfer = 0;             // how far the box's upright corners are cut in (pixels)
  float toe = 0, toeTop = 0;     // the front pushed forward this far at the sole, from this height down
  float side = 1;                // +1 the right limb, -1 the left (which way "outward" is)
  // sloped shoulders: above slopeY the top comes down by slope0 at the inner edge (the middle, for the torso) and by
  // slope0 + slope1 at the outer edge
  float slopeY = 1e9f, slope0 = 0, slope1 = 0; bool slopeMid = false;
  float facet = 0;               // how far the surface wanders in and out between facets (a share of its width)
};

// a value in -1..1 at a lattice point (the same on both sides of the body: x mirrored)
float latticeAt(int x, int y, int z) {
  u32 h = (u32)x * 374761393u + (u32)y * 668265263u + (u32)z * 2147483647u;
  h = (h ^ (h >> 13)) * 1274126177u; h ^= h >> 16;
  return (float)(h & 0xFFFF) / 32767.5f - 1.f;
}
// facets: the surface pushed in and out on a lattice two pixels wide, straight between its points
float facetNoise(vec3 p) {
  vec3 q(std::fabs(p.x) * 0.5f, p.y * 0.5f + 0.25f, p.z * 0.5f);
  ivec3 i = ivec3(glm::floor(q)); vec3 f = q - vec3(i);
  float v = 0;
  for (int c = 0; c < 8; c++) {
    ivec3 o(c & 1, c >> 1 & 1, c >> 2 & 1);
    v += latticeAt(i.x + o.x, i.y + o.y, i.z + o.z) * (o.x ? f.x : 1 - f.x) * (o.y ? f.y : 1 - f.y) * (o.z ? f.z : 1 - f.z);
  }
  return v;
}

Key keyAt(const std::vector<Key>& P, float y) {
  if (P.empty()) return {y, 1, 1, 0};
  if (y <= P.front().y) return P.front();
  if (y >= P.back().y) return P.back();
  for (size_t i = 1; i < P.size(); i++) if (y <= P[i].y) {
    const Key& a = P[i - 1]; const Key& b = P[i];
    float k = (y - a.y) / std::max(1e-5f, b.y - a.y);
    return {y, a.sx + (b.sx - a.sx) * k, a.sz + (b.sz - a.sz) * k, a.ox + (b.ox - a.ox) * k};
  }
  return P.back();
}

// a point of the box (or of the shell round it) -> where the shaped part has it
vec3 deform(const Shape& S, vec3 p, int seg) {
  const vec3 c = (S.mn + S.mx) * 0.5f, h = (S.mx - S.mn) * 0.5f;
  float x = p.x - c.x, z = p.z - c.z;
  if (S.chamfer > 0) {   // the corner column of pixels on each side turns in: an eight-sided section
    float eu = clampv(std::fabs(x) - (h.x - 1), 0.f, 1.5f), ev = clampv(std::fabs(z) - (h.z - 1), 0.f, 1.5f);
    float pull = S.chamfer * eu * ev;
    x -= (x < 0 ? -pull : pull); z -= (z < 0 ? -pull : pull);
  }
  const Key k = keyAt(S.prof[seg], p.y);
  x *= k.sx; z *= k.sz;
  if (S.facet > 0) { float w = 1 + S.facet * facetNoise(p); x *= w; z *= w; }
  float y = p.y;
  if (p.y > S.slopeY) {
    float up = clampv((p.y - S.slopeY) / std::max(0.01f, S.mx.y - S.slopeY), 0.f, 1.3f);
    float out = S.slopeMid ? std::min(1.2f, std::fabs(p.x - c.x) / h.x) : clampv(((p.x - c.x) * S.side / h.x + 1) * 0.5f, 0.f, 1.f);
    y -= up * (S.slope0 + S.slope1 * out);
  }
  if (S.toe > 0 && p.y < S.toeTop && z < 0) {   // a toe cap one pixel high, the instep sloping back up to the ankle
    float t = clampv((S.toeTop - p.y) / std::max(0.01f, S.toeTop - 1), 0.f, 1.f);
    z -= S.toe * t * std::min(1.2f, -z / (h.z * k.sz));
  }
  return vec3(c.x + x + k.ox * S.side, y, c.z + z);
}

struct Out {
  LowPolyMesh* m; vec3 pivot;
  void quad(const vec3 q[4], u32 col) {
    for (int i = 0; i < 4; i++) {
      vec3 g = (q[i] - pivot - m->origin) / m->voxel;
      VoxelVertex v;
      v.x = (u16)clampv((int)std::lround(g.x), 0, 65535); v.y = (u16)clampv((int)std::lround(g.y), 0, 65535); v.z = (u16)clampv((int)std::lround(g.z), 0, 65535);
      v.nao = (u8)(VOXEL_FACE_FLAT | 3 << 3); v.pad = 0; v.rgba = col | 0xFF000000u;
      m->md.verts.push_back(v);
    }
  }
};

// the corners of face f (0..5 = +x -x +y -y +z -z) of the box a..b, counter-clockwise from outside
void faceCorners(vec3 a, vec3 b, int f, vec3 q[4]) {
  switch (f) {
    case 0: q[0] = {b.x, a.y, a.z}; q[1] = {b.x, b.y, a.z}; q[2] = {b.x, b.y, b.z}; q[3] = {b.x, a.y, b.z}; break;
    case 1: q[0] = {a.x, a.y, a.z}; q[1] = {a.x, a.y, b.z}; q[2] = {a.x, b.y, b.z}; q[3] = {a.x, b.y, a.z}; break;
    case 2: q[0] = {a.x, b.y, a.z}; q[1] = {a.x, b.y, b.z}; q[2] = {b.x, b.y, b.z}; q[3] = {b.x, b.y, a.z}; break;
    case 3: q[0] = {a.x, a.y, a.z}; q[1] = {b.x, a.y, a.z}; q[2] = {b.x, a.y, b.z}; q[3] = {a.x, a.y, b.z}; break;
    case 4: q[0] = {a.x, a.y, b.z}; q[1] = {b.x, a.y, b.z}; q[2] = {b.x, b.y, b.z}; q[3] = {a.x, b.y, b.z}; break;
    default: q[0] = {a.x, a.y, a.z}; q[1] = {a.x, b.y, a.z}; q[2] = {b.x, b.y, a.z}; q[3] = {b.x, a.y, a.z}; break;
  }
}
const ivec3 DIR[6] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};

struct PartBuild {
  const SkinImage& s; const SkinPartDef& d; const Shape& S;
  ivec3 n;
  std::array<SkinRect, 6> RB, RO;
  float t;                                  // the shell's thickness (pixels)
  float tFront = -1;                        // ... over the front face, if different (the head: a fringe lies close on the face)
  std::vector<u32> shell;                   // (n + 2)^3: the outer layer's cells, 0 = none

  PartBuild(const SkinImage& s_, const SkinPartDef& d_, const Shape& S_, float t_) : s(s_), d(d_), S(S_), n(d_.sz), t(t_) {
    RB = skinRects(d.uv.x, d.uv.y, d.sz.x, d.sz.y, d.sz.z);
    RO = skinRects(d.ov.x, d.ov.y, d.sz.x, d.sz.y, d.sz.z);
    shell.assign((size_t)(n.x + 2) * (n.y + 2) * (n.z + 2), 0);
    for (int k = -1; k <= n.z; k++) for (int j = -1; j <= n.y; j++) for (int i = -1; i <= n.x; i++) {
      bool ox = i < 0 || i >= n.x, oy = j < 0 || j >= n.y, oz = k < 0 || k >= n.z;
      if (!ox && !oy && !oz) continue;
      // which face owns it: front/back reach round the sides, sides (and front/back) reach up and down
      int f = oz ? (k < 0 ? 5 : 4) : ox ? (i < 0 ? 1 : 0) : (j < 0 ? 3 : 2);
      const u8* q = px(RO, f, clampv(i, 0, n.x - 1), clampv(j, 0, n.y - 1), clampv(k, 0, n.z - 1));
      if (q[3] >= 100) shell[sidx(i, j, k)] = voxRGBA(q[0], q[1], q[2]);
    }
  }
  size_t sidx(int i, int j, int k) const { return ((size_t)(k + 1) * (n.y + 2) + (j + 1)) * (n.x + 2) + (i + 1); }
  bool inBox(int i, int j, int k) const { return (unsigned)i < (unsigned)n.x && (unsigned)j < (unsigned)n.y && (unsigned)k < (unsigned)n.z; }
  u32 shellAt(int i, int j, int k) const { return i < -1 || j < -1 || k < -1 || i > n.x || j > n.y || k > n.z ? 0 : shell[sidx(i, j, k)]; }
  const u8* px(const std::array<SkinRect, 6>& R, int f, int i, int j, int k) const {
    ivec2 p = skinFacePixel(R, f, vec3((i + 0.5f) / n.x, (j + 0.5f) / n.y, (k + 0.5f) / n.z));
    return s.at(p.x, p.y);
  }
  u32 base(int f, int i, int j, int k) const { const u8* q = px(RB, f, i, j, k); return voxRGBA(q[0], q[1], q[2]); }
  // what shows there: the outer layer's pixel where it has one, else the skin's
  u32 shown(int f, int i, int j, int k) const { const u8* q = px(RO, f, i, j, k); return q[3] >= 100 ? voxRGBA(q[0], q[1], q[2]) : base(f, i, j, k); }
  u32 inner(int i, int j, int k) const {   // a cell's own colour (seen only on a limb half's cut end): its nearest face's
    int dist[6] = {n.x - 1 - i, i, n.y - 1 - j, j, n.z - 1 - k, k};
    int f = 5; for (int q : {4, 0, 1, 2, 3}) if (dist[q] < dist[f]) f = q;
    return voxShade(base(f, i, j, k), 0.82f);
  }
  // a cell's corner on axis a at grid line g (-1 .. n + 1): the shell's cells are t thick, not a pixel
  float line(int a, int g) const { return g < 0 ? S.mn[a] - (a == 2 && tFront >= 0 ? tFront : t) : g > n[a] ? S.mx[a] + t : S.mn[a] + (float)g; }
  // a band standing out round the part between two heights (a sole, a turned cuff): thick pixels proud of the box
  void band(Out& o, float y0, float y1, float thick, int seg, const std::function<u32(int f, int i, int k)>& col) const {
    auto lx = [&](int a, int g) { return g < 0 ? S.mn[a] - thick : g > n[a] ? S.mx[a] + thick : S.mn[a] + (float)g; };
    auto in = [&](int i, int k) { return i >= 0 && i < n.x && k >= 0 && k < n.z; };
    auto ring = [&](int i, int k) { return i >= -1 && i <= n.x && k >= -1 && k <= n.z && !in(i, k); };
    for (int k = -1; k <= n.z; k++) for (int i = -1; i <= n.x; i++) {
      if (!ring(i, k)) continue;
      vec3 a(lx(0, i), y0, lx(2, k)), b(lx(0, i + 1), y1, lx(2, k + 1));
      for (int f = 0; f < 6; f++) {
        ivec3 q = ivec3(i, 0, k) + DIR[f];
        if (f != 2 && f != 3 && (ring(q.x, q.z) || in(q.x, q.z))) continue;
        vec3 c[4]; faceCorners(a, b, f, c);
        for (auto& v : c) v = deform(S, v, seg);
        int face = k < 0 ? 5 : k >= n.z ? 4 : i < 0 ? 1 : 0;
        o.quad(c, col(face, clampv(i, 0, n.x - 1), clampv(k, 0, n.z - 1)));
      }
    }
  }
  int segOf(int j) const { return j < S.endRows ? 1 : 0; }

  void cellFace(Out& o, int i, int j, int k, int f, u32 col, bool ledgeBelow) const {
    vec3 a(line(0, i), line(1, j), line(2, k)), b(line(0, i + 1), line(1, j + 1), line(2, k + 1)), q[4];
    faceCorners(a, b, f, q);
    const int seg = segOf(j);
    vec3 w[4]; for (int c = 0; c < 4; c++) w[c] = deform(S, q[c], seg);
    o.quad(w, col);
    if (ledgeBelow && (f < 2 || f > 3)) {
      // the step between the limb and its end, under this face's bottom edge (both ways round: it can face up or down)
      vec3 e[2]; int ne = 0;
      for (int c = 0; c < 4 && ne < 2; c++) if (q[c].y == a.y) e[ne++] = q[c];
      vec3 r[4] = {deform(S, e[0], 0), deform(S, e[1], 0), deform(S, e[1], 1), deform(S, e[0], 1)};
      vec3 rr[4] = {r[3], r[2], r[1], r[0]};
      u32 c2 = voxShade(col, 0.72f);
      o.quad(r, c2); o.quad(rr, c2);
    }
  }

  // the skin's own layer between rows j0..j1 (a limb half); rows below skipLow are left to the fingers
  void emitBase(Out& o, int j0, int j1, int skipLow) const {
    auto solid = [&](int i, int j, int k) { return inBox(i, j, k) && j >= j0 && j < j1 && j >= skipLow; };
    for (int k = 0; k < n.z; k++) for (int j = std::max(j0, skipLow); j < j1; j++) for (int i = 0; i < n.x; i++) for (int f = 0; f < 6; f++) {
      ivec3 q = ivec3(i, j, k) + DIR[f];
      if (solid(q.x, q.y, q.z)) continue;
      u32 col = inBox(q.x, q.y, q.z) ? inner(i, j, k) : base(f, i, j, k);
      cellFace(o, i, j, k, f, col, S.ledge && j == S.endRows && solid(i, j - 1, k));
    }
  }
  // the outer layer between rows j0..j1 (+ its cap past a real end)
  void emitShell(Out& o, int j0, int j1, bool topEnd, bool botEnd, int skipLow) const {
    int ja = std::max(j0 - (botEnd ? 1 : 0), skipLow), jb = j1 + (topEnd ? 1 : 0);
    auto solid = [&](int i, int j, int k) { return j >= ja && j < jb && shellAt(i, j, k) != 0; };
    for (int k = -1; k <= n.z; k++) for (int j = ja; j < jb; j++) for (int i = -1; i <= n.x; i++) {
      if (!solid(i, j, k)) continue;
      u32 col = shellAt(i, j, k);
      for (int f = 0; f < 6; f++) {
        ivec3 q = ivec3(i, j, k) + DIR[f];
        if (inBox(q.x, q.y, q.z) || solid(q.x, q.y, q.z)) continue;
        cellFace(o, i, j, k, f, col, S.ledge && j == S.endRows && solid(i, j - 1, k));
      }
    }
  }
  // a loose box (a finger, a thumb) shaped by the end's profile; mask = which faces
  void box(Out& o, vec3 a, vec3 b, const u32 col[6], int mask) const {
    for (int f = 0; f < 6; f++) if (mask >> f & 1) {
      vec3 q[4]; faceCorners(a, b, f, q);
      for (auto& p : q) p = deform(S, p, 1);
      o.quad(q, col[f]);
    }
  }
};

void startMesh(LowPolyMesh& m, const Shape& S, vec3 pivot) {
  m.md.verts.clear(); m.voxel = 1.f / 64.f;
  m.origin = S.mn - vec3(6) - pivot;   // room for the shell, the toe, the fingers
}

// where the end of a limb starts: the row (lo..hi from the bottom) with the strongest change of colour round the limb
int endRow(const PartBuild& B, int lo, int hi, int thresh) {
  auto rowCol = [&](int j) {
    vec3 a(0); int cnt = 0;
    for (int f : {0, 1, 4, 5}) {
      int w = f < 2 ? B.n.z : B.n.x;
      for (int u = 0; u < w; u++) { u32 c = f < 2 ? B.shown(f, f == 0 ? B.n.x - 1 : 0, j, u) : B.shown(f, u, j, f == 4 ? B.n.z - 1 : 0); a += vec3(c & 255, (c >> 8) & 255, (c >> 16) & 255); cnt++; }
    }
    return a / (float)cnt;
  };
  int best = 0; float bd = (float)thresh;
  for (int j = lo; j <= hi; j++) {
    vec3 d = glm::abs(rowCol(j) - rowCol(j - 1));
    float dist = d.x + d.y + d.z;
    if (dist > bd) { bd = dist; best = j; }
  }
  return best;
}
// the skin's pixel noise gathered into patches of one colour (each part's face on its own; the face on the head's front
// is left pixel for pixel): neighbouring pixels close to a patch's first colour take the patch's mean
SkinImage facetColours(const SkinImage& s) {
  SkinImage out = s;
  auto& D = skinParts(s.slim);
  for (int pi = 0; pi < 6; pi++) for (int layer = 0; layer < 2; layer++) {
    const SkinPartDef& d = D[pi];
    auto R = skinRects(layer ? d.ov.x : d.uv.x, layer ? d.ov.y : d.uv.y, d.sz.x, d.sz.y, d.sz.z);
    for (int f = 0; f < 6; f++) {
      if (pi == 0 && f == 5) continue;
      const SkinRect& r = R[f];
      std::vector<int> reg((size_t)r.w * r.h, -1);
      auto on = [&](int x, int y) { return layer == 0 || s.at(r.x + x, r.y + y)[3] >= 100; };
      for (int y0 = 0; y0 < r.h; y0++) for (int x0 = 0; x0 < r.w; x0++) {
        if (reg[y0 * r.w + x0] >= 0 || !on(x0, y0)) continue;
        const u8* seed = s.at(r.x + x0, r.y + y0);
        std::vector<ivec2> st{{x0, y0}}, mem;
        reg[y0 * r.w + x0] = 1;
        vec3 sum(0);
        while (!st.empty()) {
          ivec2 p = st.back(); st.pop_back(); mem.push_back(p);
          const u8* c = s.at(r.x + p.x, r.y + p.y); sum += vec3(c[0], c[1], c[2]);
          for (int dq = 0; dq < 4; dq++) {
            ivec2 q = p + ivec2(dq == 0 ? 1 : dq == 1 ? -1 : 0, dq == 2 ? 1 : dq == 3 ? -1 : 0);
            if (q.x < 0 || q.y < 0 || q.x >= r.w || q.y >= r.h || reg[q.y * r.w + q.x] >= 0 || !on(q.x, q.y)) continue;
            const u8* e = s.at(r.x + q.x, r.y + q.y);
            if (std::abs(e[0] - seed[0]) + std::abs(e[1] - seed[1]) + std::abs(e[2] - seed[2]) > 46) continue;
            reg[q.y * r.w + q.x] = 1; st.push_back(q);
          }
        }
        vec3 mean = sum / (float)mem.size();
        for (ivec2 p : mem) { u8* c = out.at(r.x + p.x, r.y + p.y); c[0] = (u8)(mean.x + 0.5f); c[1] = (u8)(mean.y + 0.5f); c[2] = (u8)(mean.z + 0.5f); }
      }
    }
  }
  return out;
}
} // namespace

int charLook() { return g_look; }
void setCharLook(int look) { g_look = look ? 1 : 0; }

void buildLowPolyBody(const SkinImage& skin, const BodyShape& shape, LowPolyBody& out) {
  const SkinImage s = facetColours(skin);
  const float aw = s.slim ? 3.f : 4.f, ax = 4 + aw / 2;
  const vec3 P[CP_COUNT] = {{0, 24, 0}, {0, 12, 0}, {ax, 22, 0}, {ax, 18, 0}, {-ax, 22, 0}, {-ax, 18, 0}, {2, 12, 0}, {2, 6, 0}, {-2, 12, 0}, {-2, 6, 0}};
  for (int i = 0; i < CP_COUNT; i++) out.pivot[i] = P[i];
  out.headScale = LOWPOLY_HEAD_SCALE; out.headDrop = -8 * (LOWPOLY_HEAD_SCALE - 1);
  auto& D = skinParts(s.slim);
  const float FACET = 0.07f, SHOULDER = 1.2f;

  // ---- the head: the pixel face kept flat and square; the jaw a little narrower
  {
    Shape S; S.mn = D[0].mn; S.mx = D[0].mx;
    S.prof[0] = {{24, 0.88f, 1, 0}, {26.5f, 1, 1, 0}, {31, 1, 1, 0}, {32, 0.95f, 1, 0}};
    if (shape.headShape == "round") S.chamfer = 0.9f;
    PartBuild B(s, D[0], S, 0.75f);
    B.tFront = 0.4f;
    Out ob{&out.base[CP_HEAD], P[CP_HEAD]}, oo{&out.ovl[CP_HEAD], P[CP_HEAD]};
    startMesh(*ob.m, S, P[CP_HEAD]); startMesh(*oo.m, S, P[CP_HEAD]);
    B.emitBase(ob, 0, 8, 0); B.emitShell(oo, 0, 8, true, true, -1);
  }
  // ---- the torso: sloped shoulders, a chest, a waist, hips
  {
    Shape S; S.mn = D[1].mn; S.mx = D[1].mx; S.chamfer = 0.55f; S.facet = FACET * 0.6f;
    S.prof[0] = {{12, 0.96f, 1.0f, 0}, {14.5f, 0.82f, 0.9f, 0}, {19.5f, 1.04f, 1.14f, 0}, {22, 1.04f, 1.04f, 0}, {24, 0.94f, 0.8f, 0}};
    S.slopeY = 21.5f; S.slope0 = 0; S.slope1 = SHOULDER; S.slopeMid = true;
    PartBuild B(s, D[1], S, 0.5f);
    Out ob{&out.base[CP_BODY], P[CP_BODY]}, oo{&out.ovl[CP_BODY], P[CP_BODY]};
    startMesh(*ob.m, S, P[CP_BODY]); startMesh(*oo.m, S, P[CP_BODY]);
    B.emitBase(ob, 0, 12, 0); B.emitShell(oo, 0, 12, true, true, -1);
  }
  // ---- arms: a shoulder cap, the upper arm, elbow, a thick forearm narrowing to the wrist, then a mitt with a thumb
  for (int side = 0; side < 2; side++) {
    const SkinPartDef& d = D[2 + side];
    const int up = side ? CP_ARML_U : CP_ARMR_U, dn = up + 1;
    Shape S; S.mn = d.mn; S.mx = d.mx; S.chamfer = 0.5f; S.side = side ? -1.f : 1.f; S.facet = FACET;
    S.slopeY = 21.5f; S.slope0 = SHOULDER; S.slope1 = 0.7f;
    PartBuild probe(s, d, S, 0.5f);
    int cuff = endRow(probe, 2, 4, 60);
    const int rows = cuff ? cuff : 2;
    out.handRows[side] = rows;
    const float yh = 12.f + rows;
    S.endRows = rows; S.ledge = cuff != 0;
    S.prof[0] = {{yh, cuff ? 0.92f : 0.66f, cuff ? 0.94f : 0.78f, 0}, {16.6f, 1.04f, 1.06f, 0}, {18, 0.9f, 0.92f, 0}, {20.5f, 1.04f, 1.06f, 0}, {22.8f, 1.06f, 1.1f, 0}, {24, 0.86f, 0.86f, 0}};
    S.prof[1] = {{11.f, 0.5f, 0.78f, 0}, {12.4f, 0.72f, 1.0f, 0}, {yh, 0.66f, 0.78f, 0}};
    PartBuild B(s, d, S, 0.5f);
    Out ou{&out.base[up], P[up]}, od{&out.base[dn], P[dn]}, su{&out.ovl[up], P[up]}, sd{&out.ovl[dn], P[dn]};
    for (Out* o : {&ou, &od, &su, &sd}) startMesh(*o->m, S, o->pivot);
    // halves overlapping by two pixels at the elbow (a bent arm never opens a gap); the outer layer splits there
    B.emitBase(ou, 4, 12, 0); B.emitBase(od, 0, 8, 1);
    B.emitShell(su, 6, 12, true, false, -1); B.emitShell(sd, 0, 6, false, false, 1);
    // the mitt: the hand's last row drawn out a little past the arm's box (the grip is inside it)
    const int nx = B.n.x, nz = B.n.z;
    for (int k = 0; k < nz; k++) {
      u32 c[6] = {B.shown(0, nx - 1, 0, k), B.shown(1, 0, 0, k), 0, B.shown(3, nx / 2, 0, k), B.shown(4, nx / 2, 0, k), B.shown(5, nx / 2, 0, k)};
      B.box(od, vec3(d.mn.x, 11.f, d.mn.z + k), vec3(d.mx.x, 13.f, d.mn.z + k + 1), c, 0b001011 | (k == 0 ? 0b100000 : 0) | (k == nz - 1 ? 0b010000 : 0));
    }
    // the thumb: forward of the palm
    {
      u32 tc = B.shown(5, nx / 2, 1, 0), c[6] = {tc, tc, tc, tc, tc, tc};
      const float cx = (d.mn.x + d.mx.x) * 0.5f, hw = (d.mx.x - d.mn.x) * 0.3f;
      B.box(od, vec3(cx - hw, 12.1f, d.mn.z - 1.1f), vec3(cx + hw, std::min(yh - 0.1f, 13.7f), d.mn.z + 0.3f), c, 0b101111);
    }
    // a sleeve that ends at the wrist: its cuff turned back
    if (cuff) B.band(od, yh, yh + 0.9f, 0.3f, 0, [&](int f, int i, int k) { return voxShade(B.shown(f, i, rows, k), 0.86f); });
  }
  // ---- legs: thigh, a crease at the knee, calf, ankle, then a boot (when the skin has one) or a bare foot, both with a toe
  for (int side = 0; side < 2; side++) {
    const SkinPartDef& d = D[4 + side];
    const int up = side ? CP_LEGL_U : CP_LEGR_U, dn = up + 1;
    Shape S; S.mn = d.mn; S.mx = d.mx; S.chamfer = 0.5f; S.side = side ? -1.f : 1.f; S.facet = FACET;
    PartBuild probe(s, d, S, 0.5f);
    const int boot = endRow(probe, 1, 5, 60);
    out.bootRows[side] = boot;
    S.toe = 1.3f;
    const std::vector<Key> thigh = {{5.3f, 0.92f, 0.96f, 0.34f}, {6, 0.84f, 0.86f, 0.3f}, {6.9f, 0.95f, 1.0f, 0.26f}, {9.5f, 1.0f, 1.04f, 0.1f}, {12, 1, 1, 0}};
    if (boot) {
      const float yb = (float)boot;
      S.endRows = boot; S.ledge = true; S.toeTop = std::max(1.5f, std::min(yb, 3.f));
      S.prof[0] = {{yb, boot >= 5 ? 0.88f : 0.8f, boot >= 5 ? 0.9f : 0.84f, boot >= 5 ? 0.36f : 0.45f}};
      S.prof[1] = {{0, 0.98f, 1.0f, 0.45f}, {std::max(1.f, yb - 1), 0.92f, 0.94f, 0.45f}, {yb, 1.02f, 1.04f, 0.45f}};
    } else {
      S.toeTop = 2.f;
      S.prof[0] = {{0, 0.86f, 0.92f, 0.45f}, {1, 0.8f, 0.86f, 0.45f}, {2, 0.72f, 0.76f, 0.45f}, {4.4f, 0.92f, 0.96f, 0.38f}};
    }
    S.prof[0].insert(S.prof[0].end(), thigh.begin(), thigh.end());
    PartBuild B(s, d, S, 0.5f);
    Out ou{&out.base[up], P[up]}, od{&out.base[dn], P[dn]}, su{&out.ovl[up], P[up]}, sd{&out.ovl[dn], P[dn]};
    for (Out* o : {&ou, &od, &su, &sd}) startMesh(*o->m, S, o->pivot);
    B.emitBase(ou, 4, 12, 0); B.emitBase(od, 0, 8, 0);
    B.emitShell(su, 6, 12, true, false, -1); B.emitShell(sd, 0, 6, false, true, -1);
    if (boot) {   // a sole under it, and a tall boot's top turned down
      B.band(od, 0, 0.55f, 0.28f, 1, [&](int f, int i, int k) { return voxShade(B.shown(f, i, 0, k), 0.5f); });
      if (boot >= 3) B.band(od, (float)boot - 1.1f, (float)boot + 0.1f, 0.38f, 1, [&](int f, int i, int k) { return voxShade(B.shown(f, i, boot - 1, k), 1.16f); });
    }
  }
}

// gear3d's shapes (hair, beards, hats, ears, robes...) as faceted blocks: each six-sided shape drawn by its own faces, cut
// into facets about two pixels across, each one colour
bool buildLowPolyShapes(const std::vector<const GearShape*>& shapes, const std::function<u32(const GearShape&, vec3)>& col, vec3 pivot, LowPolyMesh& out) {
  out.md.verts.clear();
  if (shapes.empty()) return false;
  vec3 lo(1e9f);
  for (auto* g : shapes) for (auto& p : g->pts) lo = glm::min(lo, p);
  out.voxel = 1.f / 64.f; out.origin = lo - vec3(1) - pivot;
  Out o{&out, pivot};
  // the corners of each face as (corner index) x4, counter-clockwise from outside when the corners run +x +y +z
  static const int F[6][4] = {{4, 6, 7, 5}, {0, 1, 3, 2}, {2, 3, 7, 6}, {0, 4, 5, 1}, {1, 5, 7, 3}, {0, 2, 6, 4}};
  for (auto* g : shapes) {
    const auto& p = g->pts;
    vec3 mid(0); for (auto& q : p) mid += q * 0.125f;
    const bool flip = glm::dot(glm::cross(p[4] - p[0], p[2] - p[0]), p[1] - p[0]) < 0;   // corners run the other way round (a mirrored piece)
    for (int f = 0; f < 6; f++) {
      vec3 c[4] = {p[F[f][0]], p[F[f][1]], p[F[f][2]], p[F[f][3]]};
      if (flip) std::swap(c[1], c[3]);
      const int nu = clampv((int)std::ceil(std::max(glm::length(c[1] - c[0]), glm::length(c[2] - c[3])) / 2.2f), 1, 4);
      const int nv = clampv((int)std::ceil(std::max(glm::length(c[3] - c[0]), glm::length(c[2] - c[1])) / 2.2f), 1, 4);
      auto at = [&](float u, float v) { return glm::mix(glm::mix(c[0], c[1], u), glm::mix(c[3], c[2], u), v); };
      for (int j = 0; j < nv; j++) for (int i = 0; i < nu; i++) {
        vec3 q[4] = {at((float)i / nu, (float)j / nv), at((float)(i + 1) / nu, (float)j / nv), at((float)(i + 1) / nu, (float)(j + 1) / nv), at((float)i / nu, (float)(j + 1) / nv)};
        vec3 m = (q[0] + q[1] + q[2] + q[3]) * 0.25f;
        u32 cc = col(*g, m + (mid - m) * 0.08f);
        if (!cc) continue;
        o.quad(q, cc);
      }
    }
  }
  return !out.md.verts.empty();
}

} // namespace dq
