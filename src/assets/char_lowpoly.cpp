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
// rf / rb: the front / the back pushed out this far along its middle line (a ridge: two planes instead of one); oz: moved back
struct Key { float y, sx, sz, ox, rf = 0, rb = 0, oz = 0; };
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
  float hemY = -1e9f, hemDrop = 0;   // below hemY the part is drawn down, by hemDrop at its bottom edge (a hem hanging over the hips)
};

Key keyAt(const std::vector<Key>& P, float y) {
  if (P.empty()) return {y, 1, 1, 0};
  if (y <= P.front().y) return P.front();
  if (y >= P.back().y) return P.back();
  for (size_t i = 1; i < P.size(); i++) if (y <= P[i].y) {
    const Key& a = P[i - 1]; const Key& b = P[i];
    float k = (y - a.y) / std::max(1e-5f, b.y - a.y);
    return {y, a.sx + (b.sx - a.sx) * k, a.sz + (b.sz - a.sz) * k, a.ox + (b.ox - a.ox) * k, a.rf + (b.rf - a.rf) * k, a.rb + (b.rb - a.rb) * k, a.oz + (b.oz - a.oz) * k};
  }
  return P.back();
}

// a point of the box (or of the shell round it) -> where the shaped part has it
vec3 deform(const Shape& S, vec3 p, int seg) {
  const vec3 c = (S.mn + S.mx) * 0.5f, h = (S.mx - S.mn) * 0.5f;
  float x = p.x - c.x, z = p.z - c.z;
  const float w = clampv(z / h.z, -1.3f, 1.3f);
  if (S.chamfer > 0) {   // the corner column of pixels on each side turns in: an eight-sided section
    float eu = clampv(std::fabs(x) - (h.x - 1), 0.f, 1.5f), ev = clampv(std::fabs(z) - (h.z - 1), 0.f, 1.5f);
    float pull = S.chamfer * eu * ev;
    x -= (x < 0 ? -pull : pull); z -= (z < 0 ? -pull : pull);
  }
  const Key k = keyAt(S.prof[seg], p.y);
  x *= k.sx; z *= k.sz;
  // (the ridge measured across the shaped part against one width, so each half of the front stays one plane as the part
  // widens and narrows up its height)
  z += w * (w < 0 ? k.rf : k.rb) * (1 - std::min(1.f, std::fabs(x) / (h.x * 1.15f)));
  float y = p.y;
  if (p.y > S.slopeY) {
    float up = clampv((p.y - S.slopeY) / std::max(0.01f, S.mx.y - S.slopeY), 0.f, 1.3f);
    float out = S.slopeMid ? std::min(1.2f, std::fabs(p.x - c.x) / h.x) : clampv(((p.x - c.x) * S.side / h.x + 1) * 0.5f, 0.f, 1.f);
    y -= up * (S.slope0 + S.slope1 * out);
  }
  if (p.y < S.hemY) y -= S.hemDrop * (S.hemY - p.y) / std::max(0.01f, S.hemY - S.mn.y);
  if (S.toe > 0 && p.y < S.toeTop && z < 0) {   // a toe cap one pixel high, the instep sloping back up to the ankle
    float t = clampv((S.toeTop - p.y) / std::max(0.01f, S.toeTop - 1), 0.f, 1.f);
    z -= S.toe * t * std::min(1.2f, -z / (h.z * k.sz));
  }
  return vec3(c.x + x + k.ox * S.side, y, c.z + z + k.oz);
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
  int brimRow = -99; float brimT = 0;       // a row of the shell that stands further out all round (a hat's brim)
  float tDown = -1;                         // the shell's thickness below the part, if different (hair and a beard hang past the jaw)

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
  float line(int a, int g, int j = -50) const {
    if (j == brimRow && a != 1) return g < 0 ? S.mn[a] - brimT : g > n[a] ? S.mx[a] + brimT : S.mn[a] + (float)g;
    return g < 0 ? S.mn[a] - (a == 2 && tFront >= 0 ? tFront : a == 1 && tDown >= 0 ? tDown : t) : g > n[a] ? S.mx[a] + t : S.mn[a] + (float)g;
  }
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
    vec3 a(line(0, i, j), line(1, j), line(2, k, j)), b(line(0, i + 1, j), line(1, j + 1), line(2, k + 1, j)), q[4];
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
        if (inBox(q.x, q.y, q.z) || (solid(q.x, q.y, q.z) && !((f == 2 || f == 3) && (j == brimRow || q.y == brimRow)))) continue;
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
      if (pi == 0 && f == 5) continue;   // (the face, and whatever lies over it: a fringe, glasses, a beard's edge)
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
// a hat on the head's outer layer: the rows from the crown down that go all the way round, over a face left open. Its
// lowest row is the brim (-1: no hat; hair comes down the back in its own colour, a hood covers the whole head)
int hatBrim(const PartBuild& B) {
  const ivec3 n = B.n;
  auto ring = [&](int j, const std::function<void(int f, int i, int k)>& fn) {
    for (int i = 0; i < n.x; i++) { fn(5, i, 0); fn(4, i, n.z - 1); }
    for (int k = 0; k < n.z; k++) { fn(0, n.x - 1, k); fn(1, 0, k); }
    (void)j;
  };
  auto on = [&](int f, int i, int j, int k) { return B.px(B.RO, f, i, j, k)[3] >= 100; };
  int top = 0;
  for (int k = 0; k < n.z; k++) for (int i = 0; i < n.x; i++) top += on(2, i, n.y - 1, k);
  if (top < n.x * n.z * 85 / 100) return -1;
  const int all = 2 * (n.x + n.z);
  int r = n.y - 1;
  for (; r >= 0; r--) { int c = 0; ring(r, [&](int f, int i, int k) { c += on(f, i, r, k); }); if (c < all * 85 / 100) break; }
  const int brim = r + 1;
  if (brim >= n.y || brim < 3) return -1;
  int same = 0;   // the row under it carrying on in the same colour: hair, not a brim
  ring(brim - 1, [&](int f, int i, int k) {
    if (!on(f, i, brim - 1, k)) return;
    const u8* a = B.px(B.RO, f, i, brim - 1, k); const u8* b = B.px(B.RO, f, i, brim, k);
    if (std::abs(a[0] - b[0]) + std::abs(a[1] - b[1]) + std::abs(a[2] - b[2]) < 70) same++;
  });
  return same > all * 40 / 100 ? -1 : brim;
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
  const float SHOULDER = 0.55f;

  // ---- the head: a block, the pixel face kept flat and square, the jaw narrower; a hat's brim stands out, hair and a
  // beard hang past the jaw
  {
    Shape S; S.mn = D[0].mn; S.mx = D[0].mx;
    S.prof[0] = {{24, 0.86f, 1, 0}, {26, 1, 1, 0}, {31, 1, 1, 0}, {32, 0.93f, 1, 0}};
    if (shape.headShape == "round") S.chamfer = 0.9f;
    PartBuild B(s, D[0], S, 0.8f);
    B.tFront = 0.45f; B.tDown = 1.3f;
    const int brim = hatBrim(B);
    if (brim >= 0) { B.brimRow = brim; B.brimT = 2.1f; }
    out.hatBrim = brim;
    Out ob{&out.base[CP_HEAD], P[CP_HEAD]}, oo{&out.ovl[CP_HEAD], P[CP_HEAD]};
    startMesh(*ob.m, S, P[CP_HEAD]); startMesh(*oo.m, S, P[CP_HEAD]);
    B.emitBase(ob, 0, 8, 0); B.emitShell(oo, 0, 8, true, true, -1);
  }
  // ---- the torso: a neck, shoulders, a chest with a ridge down its middle, a waist pulled in at the belt, and below it
  // a hem that flares and hangs over the hips
  {
    Shape S; S.mn = D[1].mn; S.mx = D[1].mx; S.chamfer = 0.5f;
    S.prof[0] = {{12, 1.13f, 1.42f, 0, 0.1f, 0.05f}, {13, 1.07f, 1.30f, 0, 0.1f, 0.05f}, {14, 0.93f, 1.08f, 0, 0.3f, 0.15f}, {15, 0.91f, 1.06f, 0, 0.3f, 0.15f},
                 {19, 1.03f, 1.22f, 0, 0.3f, 0.15f}, {22, 1.08f, 1.2f, 0, 0.3f, 0.15f}, {23, 1.07f, 1.1f, 0, 0.15f, 0.1f}, {24, 0.62f, 0.86f, 0, 0, 0}};
    S.slopeY = 22; S.slope0 = 0; S.slope1 = SHOULDER; S.slopeMid = true;
    S.hemY = 14; S.hemDrop = 1.0f;
    PartBuild B(s, D[1], S, 0.5f);
    Out ob{&out.base[CP_BODY], P[CP_BODY]}, oo{&out.ovl[CP_BODY], P[CP_BODY]};
    startMesh(*ob.m, S, P[CP_BODY]); startMesh(*oo.m, S, P[CP_BODY]);
    B.emitBase(ob, 0, 12, 0); B.emitShell(oo, 0, 12, true, true, -1);
  }
  // ---- arms, held a little out from the body: a shoulder cap, the upper arm narrowing to the elbow, a forearm that
  // opens into a cuff where the sleeve ends, then a hand: a palm, four fingers curled in, a thumb
  for (int side = 0; side < 2; side++) {
    const SkinPartDef& d = D[2 + side];
    const int up = side ? CP_ARML_U : CP_ARMR_U, dn = up + 1;
    Shape S; S.mn = d.mn; S.mx = d.mx; S.chamfer = 0.5f; S.side = side ? -1.f : 1.f;
    S.slopeY = 22; S.slope0 = SHOULDER; S.slope1 = 0.5f;
    PartBuild probe(s, d, S, 0.5f);
    int cuff = endRow(probe, 2, 4, 60);
    const int rows = cuff ? cuff : 2;
    out.handRows[side] = rows;
    const float yh = 12.f + rows;
    auto out_ = [](float y) { return (24 - y) / 12 * 0.7f; };   // how far out the arm hangs at a height
    S.endRows = rows; S.ledge = cuff != 0;
    S.prof[0] = {{yh, cuff ? 1.08f : 0.7f, cuff ? 1.12f : 0.8f, out_(yh)}, {yh + 1, cuff ? 0.98f : 0.84f, cuff ? 1.02f : 0.9f, out_(yh + 1)}, {17, 0.95f, 1.0f, out_(17)},
                 {18, 0.87f, 0.91f, out_(18)}, {19, 0.95f, 1.0f, out_(19)}, {21, 1.03f, 1.08f, out_(21)}, {23, 1.08f, 1.12f, out_(23)}, {24, 0.88f, 0.9f, 0}};
    S.prof[1] = {{11.1f, 0.42f, 0.84f, out_(12) - 0.35f}, {11.9f, 0.52f, 1.0f, out_(12) - 0.1f}, {12.8f, 0.64f, 1.06f, out_(12.8f)}, {13.7f, 0.58f, 0.78f, out_(13.7f)}};
    if (yh > 13.8f) S.prof[1].push_back({yh, 0.6f, 0.8f, out_(yh)});
    PartBuild B(s, d, S, 0.5f);
    Out ou{&out.base[up], P[up]}, od{&out.base[dn], P[dn]}, su{&out.ovl[up], P[up]}, sd{&out.ovl[dn], P[dn]};
    for (Out* o : {&ou, &od, &su, &sd}) startMesh(*o->m, S, o->pivot);
    // halves overlapping by two pixels at the elbow (a bent arm never opens a gap); the outer layer splits there
    B.emitBase(ou, 4, 12, 0); B.emitBase(od, 0, 8, 1);
    B.emitShell(su, 6, 12, true, false, -1); B.emitShell(sd, 0, 6, false, false, 1);
    auto hand = [&](Out& o) {
      const int nx = B.n.x, nz = B.n.z;
      // the palm: the hand's last row drawn out a little past the arm's box (the grip is inside it); then the fingers,
      // one a pixel of the skin, apart from each other
      for (int k = 0; k < nz; k++) {
        u32 c[6] = {B.shown(0, nx - 1, 0, k), B.shown(1, 0, 0, k), 0, B.shown(3, nx / 2, 0, k), B.shown(4, nx / 2, 0, k), B.shown(5, nx / 2, 0, k)};
        B.box(o, vec3(d.mn.x, 12.f, d.mn.z + k), vec3(d.mx.x, 13.f, d.mn.z + k + 1), c, 0b001011 | (k == 0 ? 0b100000 : 0) | (k == nz - 1 ? 0b010000 : 0));
        for (u32& q : c) q = voxShade(q, 0.93f);
        B.box(o, vec3(d.mn.x, 11.1f, d.mn.z + k + 0.08f), vec3(d.mx.x, 12.f, d.mn.z + k + 0.92f), c, 0b111011);
      }
      // the thumb: forward of the palm
      u32 tc = B.shown(5, nx / 2, 1, 0), c[6] = {tc, tc, tc, tc, tc, tc};
      const float cx = (d.mn.x + d.mx.x) * 0.5f, hw = (d.mx.x - d.mn.x) * 0.36f;
      B.box(o, vec3(cx - hw, 11.9f, d.mn.z - 1.2f), vec3(cx + hw, std::min(yh - 0.1f, 13.6f), d.mn.z + 0.3f), c, 0b101111);
      // a sleeve that ends at the wrist: its cuff turned back
      if (cuff) B.band(o, yh, yh + 1.0f, 0.3f, 0, [&](int f, int i, int k) { return voxShade(B.shown(f, i, rows, k), 0.86f); });
    };
    hand(od);
    if (side == 0) {   // the whole right arm in one piece, measured from the middle of its hand end: the first-person arm
      Out oa{&out.arm, vec3(ax, 12, 0)};
      startMesh(out.arm, S, oa.pivot);
      B.emitBase(oa, 0, 12, 1); B.emitShell(oa, 0, 12, true, false, 1);
      hand(oa);
    }
  }
  // ---- legs, a little apart: thigh, a crease at the knee, calf, then a boot (when the skin has one: a turned top, a
  // sole, a toe cap) or an ankle and a bare foot
  for (int side = 0; side < 2; side++) {
    const SkinPartDef& d = D[4 + side];
    const int up = side ? CP_LEGL_U : CP_LEGR_U, dn = up + 1;
    Shape S; S.mn = d.mn; S.mx = d.mx; S.chamfer = 0.5f; S.side = side ? -1.f : 1.f;
    PartBuild probe(s, d, S, 0.5f);
    const int boot = endRow(probe, 1, 5, 60);
    out.bootRows[side] = boot;
    S.toe = 1.7f;
    auto out_ = [](float y) { return 0.12f + (12 - y) / 12 * 0.5f; };   // how far apart the legs stand at a height
    const std::vector<Key> thigh = {{5, 0.97f, 1.04f, out_(5), 0.05f, 0.25f}, {6, 0.9f, 0.94f, out_(6), 0.2f, 0}, {7, 0.95f, 1.0f, out_(7), 0.25f, 0.05f},
                                    {10, 1.04f, 1.1f, out_(10), 0.3f, 0.2f}, {12, 1.0f, 1.06f, out_(12), 0.1f, 0.1f}};
    if (boot) {
      const float yb = (float)boot;
      S.endRows = boot; S.ledge = true; S.toeTop = std::max(1.5f, std::min(yb, 3.f));
      if (boot < 5) S.prof[0] = {{yb, 0.84f, 0.88f, out_(yb)}, {yb + 1, 0.9f, 0.96f, out_(yb + 1)}};
      else S.prof[0] = {{yb, 0.86f, 0.9f, out_(yb)}};
      S.prof[1] = {{0, 1.1f, 1.08f, out_(0)}, {1, 1.06f, 1.04f, out_(1)}, {std::max(1.5f, yb - 1.5f), 0.98f, 1.0f, out_(yb - 1.5f)}, {yb, 1.14f, 1.18f, out_(yb)}};
    } else {
      S.toeTop = 2.f;
      S.prof[0] = {{0, 0.98f, 1.02f, out_(0)}, {1, 0.9f, 0.96f, out_(1)}, {2, 0.76f, 0.8f, out_(2)}, {4, 0.92f, 0.98f, out_(4), 0, 0.2f}};
    }
    for (const Key& k : thigh) if (S.prof[0].empty() || k.y > S.prof[0].back().y) S.prof[0].push_back(k);
    PartBuild B(s, d, S, 0.5f);
    Out ou{&out.base[up], P[up]}, od{&out.base[dn], P[dn]}, su{&out.ovl[up], P[up]}, sd{&out.ovl[dn], P[dn]};
    for (Out* o : {&ou, &od, &su, &sd}) startMesh(*o->m, S, o->pivot);
    B.emitBase(ou, 4, 12, 0); B.emitBase(od, 0, 8, 0);
    B.emitShell(su, 6, 12, true, false, -1); B.emitShell(sd, 0, 6, false, true, -1);
    if (boot) {   // a sole under it, and a tall boot's top turned down
      B.band(od, 0, 0.7f, 0.32f, 1, [&](int f, int i, int k) { return voxShade(B.shown(f, i, 0, k), 0.5f); });
      if (boot >= 3) B.band(od, (float)boot - 1.3f, (float)boot + 0.15f, 0.5f, 1, [&](int f, int i, int k) { return voxShade(B.shown(f, i, boot - 1, k), 1.14f); });
    }
  }
}

void lowPolyArm(const SkinImage& skin, VoxelMeshData& md, VoxelFrame& frame) {
  LowPolyBody B; buildLowPolyBody(skin, BodyShape(), B);
  md = std::move(B.arm.md);
  frame.voxel = B.arm.voxel / 16.f;
  frame.origin = B.arm.origin / 16.f + vec3(0, -0.34375f, 0);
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
