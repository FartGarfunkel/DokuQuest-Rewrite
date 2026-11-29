// assets/char_lowpoly.cpp — the low-poly character body (see char_lowpoly.h). All of the geometry is made here:
// a part is its skin box cut into one cell per pixel, the outer faces coloured by their pixels, and every corner
// moved by the part's Shape. Ends (hands, boots) are a second profile below a row found in the skin, joined to the
// limb by a small ledge (a cuff over a wrist, a boot top round a trouser leg).
#include "assets/char_lowpoly.h"
#include <cmath>
#include <algorithm>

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
};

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
  if (S.toe > 0 && p.y < S.toeTop && z < 0) {   // a toe cap one pixel high, the instep sloping back up to the ankle
    float t = clampv((S.toeTop - p.y) / std::max(0.01f, S.toeTop - 1), 0.f, 1.f);
    z -= S.toe * t * std::min(1.2f, -z / (h.z * k.sz));
  }
  return vec3(c.x + x + k.ox * S.side, p.y, c.z + z);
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
  float line(int a, int g) const { return g < 0 ? S.mn[a] - t : g > n[a] ? S.mx[a] + t : S.mn[a] + (float)g; }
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
} // namespace

int charLook() { return g_look; }
void setCharLook(int look) { g_look = look ? 1 : 0; }

void buildLowPolyBody(const SkinImage& s, const BodyShape& shape, LowPolyBody& out) {
  const float aw = s.slim ? 3.f : 4.f, ax = 4 + aw / 2;
  const vec3 P[CP_COUNT] = {{0, 24, 0}, {0, 12, 0}, {ax, 22, 0}, {ax, 18, 0}, {-ax, 22, 0}, {-ax, 18, 0}, {2, 12, 0}, {2, 6, 0}, {-2, 12, 0}, {-2, 6, 0}};
  for (int i = 0; i < CP_COUNT; i++) out.pivot[i] = P[i];
  out.headScale = LOWPOLY_HEAD_SCALE; out.headDrop = -8 * (LOWPOLY_HEAD_SCALE - 1);
  auto& D = skinParts(s.slim);

  // ---- the head: the pixel face kept flat and square; the jaw a little narrower, the crown's corners eased
  {
    Shape S; S.mn = D[0].mn; S.mx = D[0].mx;
    S.prof[0] = {{24, 0.9f, 1, 0}, {26.5f, 1, 1, 0}, {32, 1, 1, 0}};
    if (shape.headShape == "round") S.chamfer = 0.9f;
    PartBuild B(s, D[0], S, 0.75f);
    Out ob{&out.base[CP_HEAD], P[CP_HEAD]}, oo{&out.ovl[CP_HEAD], P[CP_HEAD]};
    startMesh(*ob.m, S, P[CP_HEAD]); startMesh(*oo.m, S, P[CP_HEAD]);
    B.emitBase(ob, 0, 8, 0); B.emitShell(oo, 0, 8, true, true, -1);
  }
  // ---- the torso: shoulders and chest, a waist, hips
  {
    Shape S; S.mn = D[1].mn; S.mx = D[1].mx; S.chamfer = 0.5f;
    S.prof[0] = {{12, 0.94f, 1.0f, 0}, {14.5f, 0.84f, 0.9f, 0}, {20, 1.02f, 1.12f, 0}, {22.5f, 1.03f, 1.06f, 0}, {24, 0.9f, 0.82f, 0}};
    PartBuild B(s, D[1], S, 0.5f);
    Out ob{&out.base[CP_BODY], P[CP_BODY]}, oo{&out.ovl[CP_BODY], P[CP_BODY]};
    startMesh(*ob.m, S, P[CP_BODY]); startMesh(*oo.m, S, P[CP_BODY]);
    B.emitBase(ob, 0, 12, 0); B.emitShell(oo, 0, 12, true, true, -1);
  }
  // ---- arms: a shoulder cap, the upper arm, elbow, forearm, then the hand (a palm, four fingers, a thumb)
  for (int side = 0; side < 2; side++) {
    const SkinPartDef& d = D[2 + side];
    const int up = side ? CP_ARML_U : CP_ARMR_U, dn = up + 1;
    Shape S; S.mn = d.mn; S.mx = d.mx; S.chamfer = 0.5f; S.side = side ? -1.f : 1.f;
    PartBuild probe(s, d, S, 0.5f);
    int cuff = endRow(probe, 2, 4, 60);
    const int rows = cuff ? cuff : 2;
    out.handRows[side] = rows;
    const float yh = 12.f + rows;
    S.endRows = rows; S.ledge = cuff != 0;
    S.prof[0] = {{yh, cuff ? 0.86f : 0.62f, cuff ? 0.86f : 0.74f, 0}, {16.5f, 0.92f, 0.94f, 0}, {18, 0.86f, 0.88f, 0}, {20.5f, 1.02f, 1.04f, 0}, {22.8f, 1.05f, 1.08f, 0}, {24, 0.8f, 0.8f, 0}};
    if (yh >= 16.f) S.prof[0].erase(S.prof[0].begin() + 1);
    S.prof[1] = {{11.f, 0.48f, 0.84f, 0}, {13, 0.66f, 0.98f, 0}, {yh, 0.62f, 0.74f, 0}};
    PartBuild B(s, d, S, 0.5f);
    Out ou{&out.base[up], P[up]}, od{&out.base[dn], P[dn]}, su{&out.ovl[up], P[up]}, sd{&out.ovl[dn], P[dn]};
    for (Out* o : {&ou, &od, &su, &sd}) startMesh(*o->m, S, o->pivot);
    // halves overlapping by two pixels at the elbow (a bent arm never opens a gap); the outer layer splits there
    B.emitBase(ou, 4, 12, 0); B.emitBase(od, 0, 8, 1);
    B.emitShell(su, 6, 12, true, false, -1); B.emitShell(sd, 0, 6, false, false, 1);
    // fingers: one per pixel across the hand, hanging a little past the arm's box (the grip is among them)
    const int nx = B.n.x, nz = B.n.z;
    for (int k = 0; k < nz; k++) {
      u32 c[6] = {B.shown(0, nx - 1, 0, k), B.shown(1, 0, 0, k), 0, B.shown(3, nx / 2, 0, k), 0, 0};
      c[4] = k == nz - 1 ? B.shown(4, nx / 2, 0, k) : voxShade(c[0], 0.7f);
      c[5] = k == 0 ? B.shown(5, nx / 2, 0, k) : voxShade(c[0], 0.7f);
      B.box(od, vec3(d.mn.x, 11.f, d.mn.z + k + 0.1f), vec3(d.mx.x, 13.f, d.mn.z + k + 0.9f), c, 0b111011);
    }
    // the thumb: forward of the palm
    {
      u32 tc = B.shown(5, nx / 2, 1, 0), c[6] = {tc, tc, tc, tc, tc, tc};
      const float cx = (d.mn.x + d.mx.x) * 0.5f, hw = (d.mx.x - d.mn.x) * 0.3f;
      B.box(od, vec3(cx - hw, 12.2f, d.mn.z - 1.0f), vec3(cx + hw, std::min(yh - 0.1f, 13.9f), d.mn.z + 0.3f), c, 0b101111);
    }
  }
  // ---- legs: thigh, knee, calf, ankle, then a boot (when the skin has one) or a bare foot, both with a toe
  for (int side = 0; side < 2; side++) {
    const SkinPartDef& d = D[4 + side];
    const int up = side ? CP_LEGL_U : CP_LEGR_U, dn = up + 1;
    Shape S; S.mn = d.mn; S.mx = d.mx; S.chamfer = 0.5f; S.side = side ? -1.f : 1.f;
    PartBuild probe(s, d, S, 0.5f);
    const int boot = endRow(probe, 1, 5, 60);
    out.bootRows[side] = boot;
    S.toe = 1.3f;
    if (boot) {
      const float yb = (float)boot;
      S.endRows = boot; S.ledge = true; S.toeTop = std::min(yb, 3.f);
      S.prof[0] = {{yb, 0.8f, 0.82f, 0.45f}, {6, 0.86f, 0.9f, 0.3f}, {9.5f, 1.0f, 1.03f, 0.1f}, {12, 1, 1, 0}};
      if (boot >= 5) S.prof[0][0] = {yb, 0.84f, 0.88f, 0.4f};
      S.prof[1] = {{0, 0.98f, 1.0f, 0.45f}, {std::max(1.f, yb - 1), 0.92f, 0.94f, 0.45f}, {yb, 1.0f, 1.02f, 0.45f}};
      if (S.toeTop < 1.5f) S.toeTop = 1.5f;
    } else {
      S.toeTop = 2.f;
      S.prof[0] = {{0, 0.86f, 0.92f, 0.45f}, {1, 0.8f, 0.86f, 0.45f}, {2, 0.72f, 0.76f, 0.45f}, {4.5f, 0.9f, 0.94f, 0.36f}, {6, 0.86f, 0.9f, 0.3f}, {9.5f, 1.0f, 1.03f, 0.1f}, {12, 1, 1, 0}};
    }
    PartBuild B(s, d, S, 0.5f);
    Out ou{&out.base[up], P[up]}, od{&out.base[dn], P[dn]}, su{&out.ovl[up], P[up]}, sd{&out.ovl[dn], P[dn]};
    for (Out* o : {&ou, &od, &su, &sd}) startMesh(*o->m, S, o->pivot);
    B.emitBase(ou, 4, 12, 0); B.emitBase(od, 0, 8, 0);
    B.emitShell(su, 6, 12, true, false, -1); B.emitShell(sd, 0, 6, false, true, -1);
  }
}

} // namespace dq
