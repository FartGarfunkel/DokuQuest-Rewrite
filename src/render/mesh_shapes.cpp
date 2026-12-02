// render/mesh_shapes.cpp — slabs, stairs, fences... (emitShapeBlock/emitBox), static models
// (emitShape + the cloth of game/townlife.js), redstone dust, rails, lever handles, candle flames.
#include <algorithm>
#include "render/mesh_ctx.h"
#include "render/mesh_home_flora.h"
#include "world/light_color.h"
#include "world/carve_faces.h"

namespace dq {

namespace {
// where pixel (X,Y,Z) of a box lands in its face's picture (original SHAPE_ST), in pixels
vec2 shapeST(int f, float X, float Y, float Z) {
  switch (f) {
    case 0: return {16 - Z, 16 - Y};
    case 1: return {Z, 16 - Y};
    case 2: return {X, Z};
    case 3: return {16 - X, Z};
    case 4: return {X, 16 - Y};
    default: return {16 - X, 16 - Y};
  }
}

// Doors and trapdoors: both big faces carry one print, so the handle is on the same edge from either side.
// The swing draws that print on the shut panel and turns it; this undoes facing and the hinge so the resting
// mesh shows the same texels on the same wood (no snap when the swing ends, open or shut).
void unrotDoor(float& x, float& z, int facing) {
  if (facing == 1) { float nx = z, nz = 16 - x; x = nx; z = nz; }
  else if (facing == 2) { x = 16 - x; z = 16 - z; }
  else if (facing == 3) { float nx = 16 - z, nz = x; x = nx; z = nz; }
}
int unfaceDoor(int face, int facing) {
  // inverse of one rotBox step: +X→+Z, -X→-Z, +Z→-X, -Z→+X
  static const int inv[6] = {5, 4, 2, 3, 0, 1};
  for (int i = 0; i < (facing & 3); i++) face = inv[face];
  return face;
}
vec2 panelST(int shape, u8 meta, int face, float X, float Y, float Z) {
  float x = X, y = Y, z = Z;
  const int facing = meta & 3;
  unrotDoor(x, z, facing);
  face = unfaceDoor(face, facing);
  const bool open = meta & 4;
  if (shape == ShapeKind::Door) {
    if (open) {
      const bool right = meta & 8;
      // open-frame face back to the shut panel (left hinge is +90° about Y, right is -90°)
      static const int fromLeft[6] = {4, 5, 2, 3, 1, 0};    // +X→+Z, -X→-Z, +Z→-X, -Z→+X
      static const int fromRight[6] = {5, 4, 2, 3, 0, 1};   // +X→-Z, -X→+Z, +Z→+X, -Z→-X
      const float ox = x, oz = z;
      if (right) { x = oz; z = 29 - ox; }
      else { x = 16 - oz; z = ox + 13; }
      face = (right ? fromRight : fromLeft)[face];
    }
    if (face == 4 || face == 5) return {x, 16 - y};   // both sides of the door
    return shapeST(face, x, y, z);
  }
  if (open) {
    const bool high = meta & 8;
    // open-frame face → shut-panel face. Low hinge (-90° X): -Z came from +Y, +Z from -Y.
    static const int fromLow[6] = {0, 1, 4, 5, 3, 2};
    static const int fromHigh[6] = {0, 1, 5, 4, 2, 3};
    const float oy = y, oz = z;
    if (high) { y = oz + 13; z = 16 - oy; }
    else { y = 3 - oz; z = oy; }
    face = (high ? fromHigh : fromLow)[face];
  }
  if (face == 2 || face == 3) return {x, z};   // both sides of the trapdoor
  return shapeST(face, x, y, z);
}
const int FACE_AXIS[6] = {0, 0, 1, 1, 2, 2};

struct Own { float sky, bl, l0; };

void emitBox(MeshCtx& c, std::vector<ChunkVertex>& d, BlockId id, u8 meta, int x, int y, int z, const ShapeBox& b,
             int sideT, int topT, int botT, float sink, int shape, Own own, u8 mat, u8 forceOnly = 0) {
  const Registry& R = c.R;
  MeshShapeNb nb(c, x, y, z);   // neighbour ids/meta for all 6 directions (carve-aware cull below)
  const float P = 1 / 16.f;
  for (int f = 0; f < 6; f++) {
    bool forced = (forceOnly >> f) & 1;
    if (!(b.only & (1 << f)) && !forced) continue;
    const FaceDef& F = FACES[f];
    bool onB = f == 0 ? b.b[3] >= 16 : f == 1 ? b.b[0] <= 0 : f == 2 ? b.b[4] + sink >= 16 : f == 3 ? b.b[1] + sink <= 0 : f == 4 ? b.b[5] >= 16 : b.b[2] <= 0;
    bool smooth = false;
    FaceCorners fc;
    if (onB) {
      int nx = x + F.n[0], ny = y + F.n[1], nz = z + F.n[2];
      BlockId nbid = c.at(nx, ny, nz);
      u8 nm = c.metaAt(nx, ny, nz);
      bool ncarved = nbid && c.carveAt(nx, ny, nz);   // neighbour carved (dedicated carve byte)
      if (!forced && c.fillsCell(nx, ny, nz)) {   // (a station drawn from its model, or an open chest, doesn't fill its cell)
        if (ncarved) {
          // a chiseled neighbour covers this face only if every one of its octants touching the face is still there: its
          // near half across the face's axis, and the halves of the other two axes the face reaches into. (This tested
          // one octant on the far side, and culled when it was carved AWAY: faces beside notches went missing.)
          const u8 cm = c.carveAt(nx, ny, nz);
          const int ax = FACE_AXIS[f], t0 = ax == 0 ? 1 : 0, t1 = ax == 2 ? 1 : 2;
          const float lo[3] = {b.b[0], b.b[1] + sink, b.b[2]}, hi[3] = {b.b[3], b.b[4] + sink, b.b[5]};
          bool covered = true;
          for (int h0 = 0; h0 < 2 && covered; h0++) for (int h1 = 0; h1 < 2 && covered; h1++) {
            if ((h0 == 0 && lo[t0] >= 8) || (h0 == 1 && hi[t0] <= 8) || (h1 == 0 && lo[t1] >= 8) || (h1 == 1 && hi[t1] <= 8)) continue;   // not under this face
            int h[3]; h[ax] = F.n[ax] > 0 ? 0 : 1; h[t0] = h0; h[t1] = h1;
            if ((cm >> ((h[0] << 2) | (h[1] << 1) | h[2])) & 1) covered = false;   // carved away there: the face shows
          }
          if (covered) continue;
        } else continue;   // plain opaque neighbour: cull
      }
      // joined panes, walls and fences, and matching slabs, hide the faces they share
      if (nbid == id && f != 2 && f != 3 && (shape == ShapeKind::Pane || shape == ShapeKind::Wall || shape == ShapeKind::Fence ||
          (shape == ShapeKind::Slab && (c.metaAt(nx, ny, nz) & 0x7f) == (meta & 0x7f)))) continue;
      faceCorners(c, x, y, z, f, fc); smooth = true;
    }
    int tile = b.hasFaces && b.faces[f] >= 0 ? b.faces[f] : f == 2 ? topT : f == 3 ? botT : sideT;
    int ax = FACE_AXIS[f], A = ax == 0 ? 1 : 0, Bx = ax == 2 ? 1 : 2;
    MV v[4];
    for (int k = 0; k < 4; k++) {
      const int* cc = F.c[k];
      float X = cc[0] ? b.b[3] : b.b[0], Y = cc[1] ? b.b[4] : b.b[1], Z = cc[2] ? b.b[5] : b.b[2];
      vec2 st = (shape == ShapeKind::Door || shape == ShapeKind::Trapdoor) ? panelST(shape, meta, f, X, Y, Z) : shapeST(f, X, Y, Z);
      if (b.tu || b.uvT) { if (b.uvT) std::swap(st.x, st.y); st += vec2(b.tu, b.tv); }   // (model boxes' tv is addShapeBox's)
      float sk, bl, ao = 1.f;
      LightRgb sample;
      if (smooth) {
        float pv[3] = {X / 16, (Y + sink) / 16, Z / 16};
        float pa = clampv(pv[A], 0.f, 1.f), pb = clampv(pv[Bx], 0.f, 1.f);
        sk = bl = ao = 0;
        float ss[3] = {}, sb[3] = {};
        for (int q = 0; q < 4; q++) {
          const int* cq = F.c[q];
          float wgt = (cq[A] ? pa : 1 - pa) * (cq[Bx] ? pb : 1 - pb);
          sk += fc.sky[q] * wgt; bl += fc.bl[q] * wgt; ao += fc.ao[q] * wgt;
          for (int i = 0; i < 3; i++) { ss[i] += fc.rgb[q].s[i] * wgt; sb[i] += fc.rgb[q].b[i] * wgt; }
        }
        bl = std::max(bl, own.l0);
        for (int i = 0; i < 3; i++) {
          sample.s[i] = (u8)clampv((int)std::lround(ss[i]), 0, 255);
          sample.b[i] = (u8)clampv((int)std::lround(sb[i]), 0, 255);
        }
      } else {
        // internal faces of a carved octant (and any box not on the cell boundary): adjacent air,
        // never the opaque cell's leftover noon
        const LightRgb air = aroundAirRgb(c, x, y, z);
        sk = (float)(max3u(air.s[0], air.s[1], air.s[2]) >> 4);
        bl = (float)(max3u(air.b[0], air.b[1], air.b[2]) >> 4);
        sample = air;
      }
      { u8 em[3]; blockLightRgb(id, (u8)clampv((int)std::lround(own.l0), 0, 15), em); for (int i = 0; i < 3; i++) if (em[i] > sample.b[i]) sample.b[i] = em[i]; }
      float shade = FACES[f].shade * ao;
      v[k] = {vec3(x + X * P, y + (Y + sink) * P, z + Z * P), vec2(clampv(st.x, 0.f, 16.f) / 16, clampv(st.y, 0.f, 16.f) / 16), sk, bl, shade, 0, markRgbLit(packRgbLight(sample))};
    }
    c.quad(d, v, tile, f, mat);
  }
}

// one quad; pts: 4 corners; st: picture fractions
void quadST(MeshCtx& c, std::vector<ChunkVertex>& d, const vec3 p[4], const vec2 st[4], int tile, float sk, float bl, float sh, bool twoSided, u8 mat) {
  MV v[4];
  for (int k = 0; k < 4; k++) v[k] = {p[k], st[k], sk, bl, sh, 0};
  if (twoSided) c.quad2(d, v, tile, NORMAL_NONE, mat); else c.quad(d, v, tile, NORMAL_NONE, mat);
}
// a flat piece over part of the cell; map(a, b) -> picture fraction; hgt(a, b) -> height (or y)
template <class Map, class Hgt>
void flatPiece(MeshCtx& c, std::vector<ChunkVertex>& d, float x, float y, float z, float x0, float z0, float x1, float z1, Map map, int tile, float sk, float bl, Hgt hgt, u8 mat) {
  float C[4][2] = {{x0, z1}, {x1, z1}, {x1, z0}, {x0, z0}};
  vec3 p[4]; vec2 st[4];
  for (int k = 0; k < 4; k++) { p[k] = vec3(x + C[k][0], hgt(C[k][0], C[k][1], y), z + C[k][1]); st[k] = map(C[k][0], C[k][1]); }
  quadST(c, d, p, st, tile, sk, bl, 1.f, false, mat);
}

vec3 dustColor(int power) {
  float f = power / 15.f;
  float r = f * 0.6f + (f > 0 ? 0.4f : 0.3f), g = clampv(f * f * 0.7f - 0.5f, 0.f, 1.f), b = clampv(f * f * 0.6f - 0.7f, 0.f, 1.f);
  return vec3(std::round(r * 204), std::round(g * 204), std::round(b * 204));
}

void emitWire(MeshCtx& c, std::vector<ChunkVertex>& d, BlockId id, int x, int y, int z, u8 meta) {
  MeshShapeNb nb(c, x, y, z);
  int cn[4]; wireConnects(nb, cn);
  bool arms[4] = {cn[0] > 0, cn[1] > 0, cn[2] > 0, cn[3] > 0};
  int n = arms[0] + arms[1] + arms[2] + arms[3];
  if (n == 0) arms[0] = arms[1] = arms[2] = arms[3] = true;
  else if (n == 1) for (int h = 0; h < 4; h++) if (cn[h]) arms[(h + 2) & 3] = true;
  int power = meta & 15;
  vec3 col = dustColor(power);
  c.tint = (u32)col.r | (u32)col.g << 8 | (u32)col.b << 16; c.tintKind = (u8)(Tint::Dust + power); c.extraMat = Mat::TintAll;
  float sk = c.skyAt(x, y, z), bl = std::max<float>(c.blAt(x, y, z), power ? (power >> 1) + 1 : 0);
  float Y = y + 0.016f + sinkOffset(id, nb) / 16.f;
  int line = c.R.tile("redstone_dust_line"), dot = c.R.tile("redstone_dust_dot");
  if (line < 0) line = c.R.block(id).faces[0]; if (dot < 0) dot = line;
  auto ns = [](float a, float b) { return vec2(a, b); };
  auto ew = [](float a, float b) { return vec2(b, a); };
  auto flat = [&](float, float, float yy) { return yy; };
  u8 mat = Mat::Cutout | Mat::NoRelief;
  bool straight = (arms[0] && arms[2] && !arms[1] && !arms[3]) || (arms[1] && arms[3] && !arms[0] && !arms[2]);
  if (!straight) flatPiece(c, d, x, Y, z, 0, 0, 1, 1, ns, dot, sk, bl, flat, mat);
  if (arms[0]) flatPiece(c, d, x, Y, z, 0, 0, 1, 0.5f, ns, line, sk, bl, flat, mat);
  if (arms[2]) flatPiece(c, d, x, Y, z, 0, 0.5f, 1, 1, ns, line, sk, bl, flat, mat);
  if (arms[1]) flatPiece(c, d, x, Y, z, 0.5f, 0, 1, 1, ew, line, sk, bl, flat, mat);
  if (arms[3]) flatPiece(c, d, x, Y, z, 0, 0, 0.5f, 1, ew, line, sk, bl, flat, mat);
  // up the side of the next block
  for (int h = 0; h < 4; h++) {
    if (cn[h] != 2) continue;
    const float e = 0.016f;
    vec3 p[4];
    if (h == 0) { p[0] = {x, y, z + e}; p[1] = {x + 1, y, z + e}; p[2] = {x + 1, y + 1, z + e}; p[3] = {x, y + 1, z + e}; }
    else if (h == 2) { p[0] = {x + 1, y, z + 1 - e}; p[1] = {x, y, z + 1 - e}; p[2] = {x, y + 1, z + 1 - e}; p[3] = {x + 1, y + 1, z + 1 - e}; }
    else if (h == 1) { p[0] = {x + 1 - e, y, z}; p[1] = {x + 1 - e, y, z + 1}; p[2] = {x + 1 - e, y + 1, z + 1}; p[3] = {x + 1 - e, y + 1, z}; }
    else { p[0] = {x + e, y, z + 1}; p[1] = {x + e, y, z}; p[2] = {x + e, y + 1, z}; p[3] = {x + e, y + 1, z + 1}; }
    vec2 st[4] = {{1, 0}, {1, 1}, {0, 1}, {0, 0}};
    quadST(c, d, p, st, line, sk, bl, 220 / 255.f, true, mat);
  }
  c.tint = 0xFFFFFF; c.tintKind = 0; c.extraMat = 0;
}

void emitRail(MeshCtx& c, std::vector<ChunkVertex>& d, BlockId id, int x, int y, int z, u8 meta) {
  const BlockDef& def = c.R.block(id);
  const BlockTraits& T = traits(id);
  int sh = railShape(id, meta); bool on = T.rail != 1 && (meta & 8);
  // join whatever rails actually sit beside this one, so a mineshaft crossing is one track, not two straights that miss
  auto railNear = [&](int dx, int dz) {
    for (int dy : {0, 1, -1}) {
      const BlockId n = c.at(x + dx, y + dy, z + dz);
      if (n && traits(n).rail) return true;
    }
    return false;
  };
  const bool rn = railNear(0, -1), rs = railNear(0, 1), re = railNear(1, 0), rw = railNear(-1, 0);
  const bool ns = rn || rs, ew = re || rw;
  int drawN = 1, drawSh[2] = {sh, 1};
  if (ns && ew) { drawN = 2; drawSh[0] = 0; drawSh[1] = 1; }
  else if (ns) { drawSh[0] = 0; }
  else if (ew) { drawSh[0] = 1; }
  for (int di = 0; di < drawN; di++) {
  sh = drawSh[di];
  bool curve = sh >= 6;
  int tile = c.R.tile(curve ? "rail_corner" : (def.key + (on ? "_on" : "")));
  if (tile < 0) tile = def.faces[0];
  MeshShapeNb nb(c, x, y, z);
  float lift = 1 / 16.f + sinkOffset(id, nb) / 16.f;
  auto map = [&](float a, float b) {
    if (curve) { switch (sh - 6) { case 0: return vec2(a, b); case 1: return vec2(1 - a, b); case 2: return vec2(1 - a, 1 - b); default: return vec2(a, 1 - b); } }
    return (sh == 1 || sh == 2 || sh == 3) ? vec2(b, 1 - a) : vec2(a, b);
  };
  auto hgt = [&](float a, float b, float) { return y + lift + (sh == 2 ? a : sh == 3 ? 1 - a : sh == 4 ? 1 - b : sh == 5 ? b : 0); };
  float sk = c.skyAt(x, y, z), bl = std::max<float>(c.blAt(x, y, z), on && def.str("rail") == "powered" ? 4 : 0);
  u8 mat = Mat::Cutout | Mat::NoRelief;
  // in 3D, as ladders are: the ties, and the rails standing on them (render/mesh_plants.cpp railPlate), turned and
  // tilted the way the flat picture is; the flat picture only without the tiles
  const int plainRail = c.R.tile("rail");
  if (auto P = railPlate(c.tiles, tile, curve ? plainRail : tile)) {
    const bool mirror = curve && ((sh - 6) & 1);   // (curves 1 and 3 are mirror images: their quads turn over)
    const float base = y + 0.002f + sinkOffset(id, nb) / 16.f;
    auto cell = [&](float u, float v) -> vec2 {   // the picture's point -> the cell's (map's inverse)
      if (curve) { switch (sh - 6) { case 0: return vec2(u, v); case 1: return vec2(1 - u, v); case 2: return vec2(1 - u, 1 - v); default: return vec2(u, 1 - v); } }
      return (sh == 1 || sh == 2 || sh == 3) ? vec2(1 - v, u) : vec2(u, v);
    };
    auto rise = [&](float a, float b) { return sh == 2 ? a : sh == 3 ? 1 - a : sh == 4 ? 1 - b : sh == 5 ? b : 0.f; };
    auto emit = [&](const std::vector<PanelVert>& L) {
      for (size_t i = 0; i + 3 < L.size(); i += 4) {
        MV v[4];
        for (int k = 0; k < 4; k++) {
          const PanelVert& q = L[i + (mirror ? 3 - k : k)];
          vec2 ab = cell(q.p.x, q.p.z);
          v[k] = {vec3(x + ab.x, base + rise(ab.x, ab.y) + q.p.y, z + ab.y), q.uv, sk, bl, q.sh / 255.f, 0};
        }
        c.quad(d, v, tile, NORMAL_NONE, mat);
      }
    };
    if (!P->top.empty()) {
      emit(P->top);
      if (sh >= 2 && sh <= 5) emit(P->under);
      continue;
    }
  }
  flatPiece(c, d, x, y, z, 0, 0, 1, 1, map, tile, sk, bl, hgt, mat);
  if (sh >= 2 && sh <= 5) flatPiece(c, d, x, y, z, 0, 0, 1, 1, map, tile, sk, bl, [&](float a, float b, float yy) { return hgt(a, b, yy) - 0.02f; }, mat);
  }
}

// lever handles: a stick tilted one way when off, the other way when on
void emitOBB(MeshCtx& c, std::vector<ChunkVertex>& d, vec3 ctr, vec3 ax, vec3 ay, vec3 az, float hx, float hy, float hz, int tile, float sk, float bl) {
  auto P = [&](float sx, float sy, float sz) { return ctr + ax * hx * sx + ay * hy * sy + az * hz * sz; };
  vec2 st[4] = {{0.4f, 1}, {0.6f, 1}, {0.6f, 0}, {0.4f, 0}};
  vec2 cap[4] = {{0.4f, 0}, {0.6f, 0}, {0.6f, 0.12f}, {0.4f, 0.12f}};
  u8 mat = Mat::Cutout | Mat::NoRelief;
  { vec3 p[4] = {P(1, -1, 1), P(1, -1, -1), P(1, 1, -1), P(1, 1, 1)}; quadST(c, d, p, st, tile, sk, bl, 210 / 255.f, true, mat); }
  { vec3 p[4] = {P(-1, -1, -1), P(-1, -1, 1), P(-1, 1, 1), P(-1, 1, -1)}; quadST(c, d, p, st, tile, sk, bl, 210 / 255.f, true, mat); }
  { vec3 p[4] = {P(-1, -1, 1), P(1, -1, 1), P(1, 1, 1), P(-1, 1, 1)}; quadST(c, d, p, st, tile, sk, bl, 180 / 255.f, true, mat); }
  { vec3 p[4] = {P(1, -1, -1), P(-1, -1, -1), P(-1, 1, -1), P(1, 1, -1)}; quadST(c, d, p, st, tile, sk, bl, 180 / 255.f, true, mat); }
  { vec3 p[4] = {P(-1, 1, 1), P(1, 1, 1), P(1, 1, -1), P(-1, 1, -1)}; quadST(c, d, p, cap, tile, sk, bl, 1.f, true, mat); }
}
void emitLeverHandle(MeshCtx& c, std::vector<ChunkVertex>& d, int x, int y, int z, u8 meta, Own own) {
  float a = 0.7f * ((meta & 8) ? 1 : -1);
  vec3 dir(0, std::cos(a), std::sin(a));
  vec3 base(8, 1.5f, 8); float len = 10;
  vec3 ctr = attachPoint(base + dir * len / 2.f, meta, false);
  vec3 ay = attachPoint(dir, meta, true), ax = attachPoint(vec3(1, 0, 0), meta, true);
  vec3 az = glm::cross(ax, ay);
  int t = c.R.tile("lever_handle");
  SeatShift sh = seatShiftOf(c.at(x, y, z), meta, c.carveAt(x, y, z), MeshShapeNb(c, x, y, z));
  vec3 seat = sh.micro ? vec3(sh.x, sh.y, sh.z) / 16.f : vec3(0);
  emitOBB(c, d, vec3(x, y, z) + ctr / 16.f + seat, ax, ay, az, 1 / 16.f, len / 32, 1 / 16.f, t < 0 ? 0 : t, own.sky, own.bl);
}
// a small two-plane flame (candles), centred on (cx, cz) and standing on cy
void emitFlame(MeshCtx& c, std::vector<ChunkVertex>& d, int tile, float cx, float cy, float cz, float w, float h, float sk, float bl) {
  u8 mat = Mat::Cutout | Mat::NoRelief | Mat::Emissive;
  auto pl = [&](float ax, float az, float bx, float bz) {
    MV v[4] = {{vec3(cx + ax, cy, cz + az), {0, 1}, sk, bl, 1, 0}, {vec3(cx + bx, cy, cz + bz), {1, 1}, sk, bl, 1, 0},
               {vec3(cx + bx, cy + h, cz + bz), {1, 0}, sk, bl, 1, 0}, {vec3(cx + ax, cy + h, cz + az), {0, 0}, sk, bl, 1, 0}};
    c.quad2(d, v, tile, NORMAL_NONE, mat);
  };
  pl(-w / 2, 0, w / 2, 0); pl(0, -w / 2, 0, w / 2);
}

// a model box (block models: lanterns, anvils, furniture...): every face drawn, flat light
void addShapeBox(MeshCtx& c, std::vector<ChunkVertex>& d, const ShapeBox& box, vec3 o, float unit, float sk, float bl, float lift, int rot, u8 mat,
                 const std::function<u8(vec3)>* swayFn = nullptr) {
  int side = box.side >= 0 ? box.side : 0, end = box.end >= 0 ? box.end : side;
  static int chainTile = -2;
  if (chainTile == -2) chainTile = c.R.tile("chain");
  if (chainTile >= 0 && box.side == chainTile) {
    // a chain is drawn as two crossed planes along the box's long axis, showing the picture's two link
    // strips (columns 0-3 and 3-6). As a thin box it only showed the picture's empty middle and looked invisible.
    float ext[3] = {box.b[3] - box.b[0], box.b[4] - box.b[1], box.b[5] - box.b[2]};
    int ax = ext[1] >= ext[0] && ext[1] >= ext[2] ? 1 : ext[0] >= ext[2] ? 0 : 2, p = (ax + 1) % 3, q = (ax + 2) % 3;
    float cp = (box.b[p] + box.b[p + 3]) / 2, cq = (box.b[q] + box.b[q + 3]) / 2, a0 = box.b[ax], a1 = box.b[ax + 3], hw = 1.5f;
    const float vbase = std::floor(a0 / 16.f) * 16.f;   // a long chain comes in block-long pieces: each takes the picture from its own block's start
    for (int k = 0; k < 2; k++) {
      float sq = k ? -1.f : 1.f, u0 = k ? 3.f : 0.f, u1 = u0 + 3;
      MV v[4];
      for (int i = 0; i < 4; i++) {
        float s = (i == 0 || i == 3) ? -1.f : 1.f, along = (i < 2) ? a0 : a1;
        float P[3]; P[ax] = along; P[p] = cp + s * hw; P[q] = cq + s * hw * sq;
        vec3 pos = o + vec3(P[0], P[1] + lift, P[2]) * unit;
        v[i] = {pos, vec2(s < 0 ? u0 : u1, 16 - (along - vbase)) / 16.f, sk, bl, 1.f, swayFn ? (*swayFn)(pos) : (u8)0};
      }
      c.quad2(d, v, chainTile, NORMAL_NONE, (u8)(mat | Mat::Cutout | Mat::NoRelief));
    }
    return;
  }
  int xt = box.xt >= 0 ? box.xt : side, xf = (rot & 1) ? 4 : 0, zf = (rot & 1) ? 0 : 4;
  for (int f = 0; f < 6; f++) {
    if (!(box.only & (1u << f))) continue;   // a bed half hides the face the cut made between the two cells
    const FaceDef& F = FACES[f];
    const bool onX = f == xf || f == xf + 1, onZ = box.zt >= 0 && (f == zf || f == zf + 1);
    int tile = f == 2 || f == 3 ? end : onX ? xt : onZ ? box.zt : side;
    // a log's end shows its whole ring however small the face; a log's top runs its grain along the log
    const bool fitF = box.fit && f != 2 && f != 3 && ((onX && box.xt >= 0) || onZ);
    const bool turn = box.grain && (f == 2 || f == 3) && ((box.grain == 2) != !!(rot & 1));
    MV v[4];
    for (int k = 0; k < 4; k++) {
      const int* cc = F.c[k];
      float X = cc[0] ? box.b[3] : box.b[0], Y = cc[1] ? box.b[4] : box.b[1], Z = cc[2] ? box.b[5] : box.b[2];
      // a turned model's top and bottom turn their picture with it (the model's y-rotation): an anvil's top is painted down
      // its middle only, and turned east or west it showed the clear margins, holes in the top
      float sX = X, sZ = Z;
      if ((f == 2 || f == 3) && (rot & 3) && !box.grain) unrotDoor(sX, sZ, rot & 3);
      vec2 st = shapeST(f, sX, Y, sZ);
      if (box.tv && f != 2 && f != 3) st.y += box.tv;
      if (turn) std::swap(st.x, st.y);
      vec3 P(X, Y, Z);
      if (shapeBoxTurned(box)) P = shapeBoxTurn(box, P);   // (a turned box: a campfire's leaning logs)
      vec3 p = o + vec3(P.x, P.y + lift, P.z) * unit;
      v[k] = {p, st / 16.f, sk, bl, FACES[f].shade, swayFn ? (*swayFn)(p) : (u8)0};
    }
    if (fitF) {   // stretch the picture over the face
      vec2 mn(1e9f), mx(-1e9f);
      for (auto& q : v) { mn = glm::min(mn, q.uv); mx = glm::max(mx, q.uv); }
      for (auto& q : v) q.uv = (q.uv - mn) / glm::max(mx - mn, vec2(1e-4f));
    }
    c.quad(d, v, tile, f, fitF ? (u8)(mat | Mat::NoRelief) : mat);
  }
}
} // namespace

void emitPlanes(MeshCtx& c, std::vector<ChunkVertex>& d, int tile, float x, float y, float z, float inset, float scale, float sk, float bl, bool cross, float span) {
  float h = scale;
  float lo = 0.5f - span * 0.5f, hi = 0.5f + span * 0.5f;
  float a0 = lo + inset, a1 = hi - inset;
  u8 mat = Mat::Cutout | Mat::NoRelief;
  auto pl = [&](float ax, float az, float bx, float bz) {
    MV v[4] = {{vec3(x + ax, y, z + az), {0, 1}, sk, bl, 1, 0}, {vec3(x + bx, y, z + bz), {1, 1}, sk, bl, 1, 0},
               {vec3(x + bx, y + h, z + bz), {1, 0}, sk, bl, 1, 0}, {vec3(x + ax, y + h, z + az), {0, 0}, sk, bl, 1, 0}};
    c.quad2(d, v, tile, NORMAL_NONE, mat);
  };
  if (cross) { pl(a0, a0, a1, a1); pl(a0, a1, a1, a0); }
  else { pl(lo, a0, hi, a0); pl(lo, a1, hi, a1); pl(a0, lo, a0, hi); pl(a1, lo, a1, hi); }
}

// an ore's specks over the rock it is drawn as (render/ore_overlay.h): the block's faces a hair out, culled as a cube's
void emitOreSpecks(MeshCtx& c, std::vector<ChunkVertex>& d, BlockId id, int x, int y, int z, int tile) {
  ShapeBox b; const float e = 2 / 16.f;   // (two steps of the vertex grid, 1/128 block, out: any less rounds back onto the rock's face and the two fight)
  b.b[0] = -e; b.b[1] = -e; b.b[2] = -e; b.b[3] = 16 + e; b.b[4] = 16 + e; b.b[5] = 16 + e;
  const float L0 = c.R.tLight[id];
  Own own{(float)c.skyAt(x, y, z), std::max<float>(c.blAt(x, y, z), L0), L0};
  emitBox(c, d, id, 0, x, y, z, b, tile, tile, tile, 0, 0, own, Mat::Cutout | Mat::NoRelief);
}

void emitShapeBlock(MeshCtx& c, std::vector<ChunkVertex>& d, BlockId id, int x, int y, int z, u8 meta) {
  const Registry& R = c.R;
  const BlockDef& self = R.block(id);
  const BlockTraits& T = traits(id);
  int kind = R.tShape[id];
  if (kind == ShapeKind::Wire) { emitWire(c, d, id, x, y, z, meta); return; }
  if (kind == ShapeKind::Rail) { emitRail(c, d, id, x, y, z, meta); return; }
  // vines and lily pads, and every ladder. The ladder's rungs are real geometry, so looking up or down
  // the wall still shows the whole mesh. Plant detail only decides the vines, wall plants (glow lichen) and pads:
  // past the detail ring they are flat pictures (as voxel plates, a jungle's vines were most of the terrain's quads).
  const bool rungs = kind == ShapeKind::Ladder && self.key.find("ladder") != std::string::npos;
  if (((kind == ShapeKind::Ladder && (rungs || c.opt.detail)) || (c.opt.detail && T.tint && kind == ShapeKind::Carpet)) && emitVoxelLeafPlate(c, d, id, x, y, z, meta)) return;
  // a chorus plant, a cocoa pod, fallen petals and leaves low-poly (render/mesh_home_flora.h; a carpet with no plant tree of
  // its own, a player's wool or moss, stays the flat block it is)
  if ((kind == ShapeKind::Chorus || kind == ShapeKind::Cocoa || kind == ShapeKind::Petals || kind == ShapeKind::Carpet) && emitHomeFlora(c, d, id, x, y, z, meta)) return;
  // A door is the same kind of cutout as a ladder: the relief march walks into the window and the
  // wood drops out when you look along it. The plate is real wood, and the swing turns this same plate.
  if ((kind == ShapeKind::Door || kind == ShapeKind::Trapdoor) && emitVoxelDoor(c, d, id, x, y, z, meta)) return;
  MeshShapeNb nb(c, x, y, z);
  thread_local std::vector<ShapeBox> boxes;
  if (!shapeBoxes(id, meta, nb, ShapePurpose::Draw, boxes)) return;
  int side = self.faces[0], top = self.faces[2], bot = self.faces[3];
  if (T.door && (meta & 16) && T.upperTile >= 0) side = top = bot = T.upperTile;
  if (T.door) top = bot = side;
  if (kind == ShapeKind::Cocoa) {   // the pod's own picture for its age (0 small, 2 ripe)
    static const char* ST[] = {"cocoa_stage0", "cocoa_stage1", "cocoa_stage2"};
    const int st = std::min(2, meta & 3);
    if (const int t = c.R.tile(ST[st]); t >= 0) side = top = bot = t;
  }
  SeatShift sh = seatShiftOf(id, meta, c.carveAt(x, y, z), nb);
  float sink = sh.micro ? sh.y : (float)sinkOffset(id, nb);
  float sox = sh.micro ? sh.x : 0, soz = sh.micro ? sh.z : 0;
  float L0 = R.metaLight(id, meta);
  Own own{(float)c.skyAt(x, y, z), std::max<float>(c.blAt(x, y, z), L0), L0};
  if (T.tint) { c.tint = c.cornerTint((float)x + 1, (float)z + 1, T.tint == 2 ? 1 : 0); c.tintKind = (u8)(1 + (T.tint == 2 ? 1 : 0)); }
  u8 mat = Mat::Cutout | (R.tTrans[id] ? Mat::Translucent : 0);
  if (isPuddle(R, id)) mat = Mat::Liquid | Mat::Translucent | Mat::NoRelief;   // water: flat, glossy, sky-tinted highlight
  for (auto& b0 : boxes) {
    ShapeBox b = b0;
    b.b[0] += sox; b.b[3] += sox; b.b[2] += soz; b.b[5] += soz;
    int st = b.side >= 0 ? b.side : side;
    int tt = b.end >= 0 ? b.end : top, bt = b.end >= 0 ? b.end : bot;
    Own o = b.glow ? Own{own.sky, std::max<float>(own.bl, b.glow), (float)b.glow} : own;
    emitBox(c, d, id, meta, x, y, z, b, st, tt, bt, sink, kind, o, mat);
    if (T.candle && (meta & 4)) {
      int ft = R.tile("candle_flame");
      if (ft >= 0) emitFlame(c, d, ft, x + (b.b[0] + b.b[3]) / 32, y + (b.b[4] + sink) / 16, z + (b.b[2] + b.b[5]) / 32, 0.11f, 0.2f, own.sky, 15);
    }
  }
  c.tint = 0xFFFFFF; c.tintKind = 0;
  if (kind == ShapeKind::Lever) emitLeverHandle(c, d, x, y, z, meta, own);
}

// A full block whose high meta nibble carved some of its 8 corners (chisel): the eight octant
// boxes that remain, with the same face tiles as the plain cube path (emitCube).
void emitCarvedBlock(MeshCtx& c, std::vector<ChunkVertex>& d, BlockId id, int x, int y, int z, u8 carveMask) {
  const Registry& R = c.R;
  const BlockDef& self = R.block(id);
  MeshShapeNb nb(c, x, y, z);
  thread_local std::vector<ShapeBox> boxes;
  if (!carveBoxes(boxes, carveMask, nb)) return;   // caller gate already checked the carve flag
  int side = self.faces[0], top = self.faces[2], bot = self.faces[3];
  const LightRgb air = aroundAirRgb(c, x, y, z);
  const float sk = (float)(max3u(air.s[0], air.s[1], air.s[2]) >> 4);
  const float bl = (float)std::max((int)(max3u(air.b[0], air.b[1], air.b[2]) >> 4), (int)R.tLight[id]);
  Own own{sk, bl, (float)R.metaLight(id, c.metaAt(x, y, z))};
  u8 mat = Mat::Cutout | (R.tTrans[id] ? Mat::Translucent : 0);
  // grass and leaves keep their climate colour when carved (the grey picture is tinted, as the plain cube's)
  const BlockTraits& T = traits(id);
  if (T.tint) { c.tint = c.cornerTint((float)x + 1, (float)z + 1, T.tint == 2 ? 1 : 0); c.tintKind = (u8)(1 + (T.tint == 2 ? 1 : 0)); }
  for (auto& b : boxes)
    emitBox(c, d, id, c.metaAt(x, y, z), x, y, z, b, side, top, bot, 0, /*shape=*/0, own, mat, b.only);
  c.tint = 0xFFFFFF; c.tintKind = 0;
}

// Thin snow on each column that still has a micro-block. It sits on that column's top and grows upward.
void emitSnowCaps(MeshCtx& c, std::vector<ChunkVertex>& d, BlockId id, int x, int y, int z, u8 carve) {
  u8 coat = c.coatAt(x, y, z);
  if (!(coat & 0x0F) || !carve) return;
  int tile = c.R.tile("snow");
  if (tile < 0) tile = 0;
  float h = (coat & 0x10) ? 4.f : 2.f;
  Own own{(float)c.skyAt(x, y, z), (float)c.blAt(x, y, z), 0};
  u8 mat = Mat::Cutout;
  u8 faces = (u8)(1 | 2 | 4 | 16 | 32);   // every side but the bottom, which would sit inside the stone
  for (int hx = 0; hx < 2; hx++) for (int hz = 0; hz < 2; hz++) {
    if (!(coat & colBit(hx, hz))) continue;
    int top = columnTopY(carve, hx, hz);
    if (top < 0) continue;
    if (top == 1 && c.opaqueSolid(x, y + 1, z)) continue;
    float x0 = hx ? 8.f : 0.f, z0 = hz ? 8.f : 0.f, y0 = top ? 16.f : 8.f;
    ShapeBox b(x0, y0, z0, x0 + 8.f, y0 + h, z0 + 8.f);
    b.only = faces;
    emitBox(c, d, id, 0, x, y, z, b, tile, tile, tile, 0, 0, own, mat, faces);
  }
}

bool emitStationModel(MeshCtx& c, std::vector<ChunkVertex>& dst, BlockId id, int x, int y, int z, u8 meta);   // (mesher.cpp)
void emitModel(MeshCtx& c, std::vector<ChunkVertex>& d, BlockId id, int x, int y, int z, u8 meta) {
  const BlockTraits& T = traits(id);
  if (T.lowpolyProp) return;   // (a low-poly prop: render/prop_layer.cpp draws it, before any model of its own)
  if (emitStationModel(c, d, id, x, y, z, meta)) return;   // (its hands-on model: assets/local_models.h)
  const Registry& R = c.R;
  u8 mat = Mat::Cutout;
  float sk = c.skyAt(x, y, z), bl = std::max<float>(c.blAt(x, y, z), R.tLight[id]);
  MeshShapeNb nb(c, x, y, z);
  SeatShift sh = seatShiftOf(id, meta, c.carveAt(x, y, z), nb);
  float lift = sh.micro ? sh.y : (float)sinkOffset(id, nb);
  int rf = T.facingModel ? meta & 3 : 0;
  vec3 o(x + (sh.micro ? sh.x / 16.f : 0.f), y, z + (sh.micro ? sh.z / 16.f : 0.f));
  bool stretchTop = sh.micro && sh.hang && sh.hy == 1;
  if (!stretchTop && R.block(id).str("shape") == "chain" && fullSolid(c.at(x, y + 1, z)) && carveFaceDepth(c.carveAt(x, y + 1, z), 0, -1, 0) == 8) stretchTop = true;
  if (T.cloth) {
    // flags, banners, bunting: each vertex learns how far it is from what holds it, and the shader flaps it
    thread_local std::vector<ShapeBox> cb; clothBoxes(id, meta, cb);
    // (a banner hung under another: no crossbar of its own, the cloth runs on from the one above; stacked, each had its bar)
    if (T.cloth == 2 && traits(c.at(x, y + 1, z)).cloth == 2)
      cb.erase(std::remove_if(cb.begin(), cb.end(), [](const ShapeBox& b) { return b.kind == 0 && b.b[0] == 0 && b.b[3] == 16; }), cb.end());
    // a flag reaches over to its pole: a fence post or wall post stands back from the cell's edge
    float reach = 0;
    if (T.cloth == 1) {
      static const int PX[4] = {0, -1, 0, 1}, PZ[4] = {1, 0, -1, 0};
      int ps = R.tShape[c.at(x + PX[rf], y, z + PZ[rf])];
      reach = ps == ShapeKind::Fence ? 6.f : ps == ShapeKind::Wall ? 4.f : 0.f;
    } else if (T.cloth == 2 && (meta & 8)) {   // a banner hung on a fence or wall post: back against the post, not floating off it
      static const int PX[4] = {0, -1, 0, 1}, PZ[4] = {1, 0, -1, 0};
      int ps = R.tShape[c.at(x + PX[rf], y, z + PZ[rf])];
      reach = ps == ShapeKind::Fence ? 7.f : ps == ShapeKind::Wall ? 5.f : 0.f;
    }
    for (auto& box0 : cb) {
      if (box0.spin) continue;   // (turned by a render layer: the stonecutter's blade, render/station_work_layer.cpp)
      ShapeBox box = box0;
      if (reach > 0 && (box.kind == 1 || T.cloth == 2)) { box.b[2] += reach; box.b[5] += reach; }
      rotBox(box, rf);
      u8 k = box.kind;
      std::function<u8(vec3)> fn = [&](vec3 p) -> u8 {
        float vx = p.x - x, vy = p.y - y, vz = p.z - z;
        if (k == 0) return 0;
        if (k == 1) { float dd = (rf == 0 ? 1 - vz : rf == 1 ? vx : rf == 2 ? vz : 1 - vx) + reach / 16; return (u8)(((rf & 1) ? 48 : 64) + std::lround(clampv(dd, 0.f, 1.f) * 15)); }
        if (k == 2) { float dd = (meta & 4) ? 0.5f + (1 - vy) * 0.5f : (1 - vy) * 0.5f; return (u8)(((rf & 1) ? 64 : 48) + std::lround(clampv(dd, 0.f, 1.f) * 15)); }   // (one curve down both halves: the seam moves as one, not two banners)
        if (k == 3) { float dd = clampv((14 / 16.f - vy) / 0.55f, 0.f, 1.f) * 0.85f + 0.1f; return (u8)(((rf & 1) ? 64 : 48) + std::lround(dd * 15)); }
        if (k == 4) return Sway::Hang + 1;
        return (u8)(Sway::Hang + std::lround(clampv((1 - vy) * 1.1f, 0.f, 1.f) * 11));
      };
      addShapeBox(c, d, box, o, 1 / 16.f, sk, bl, box.lift, rf, mat | Mat::NoRelief, &fn);
    }
    return;
  }
  bool hang = hangingLantern(id, meta);
  bool out = T.campfire && (meta & 8);
  int mi = hang && T.modelHang >= 0 ? T.modelHang : out && T.modelOut >= 0 ? T.modelOut : T.model;
  const std::vector<ShapeBox>* boxes = modelShape(mi);
  if (!boxes) return;
  // a hanging lantern swings gently: the further below the hook, the more it moves
  std::function<u8(vec3)> hangFn = [&](vec3 p) -> u8 { return (u8)(Sway::Hang + std::lround(clampv(y + 1 - p.y, 0.f, 1.f) * 11)); };
  int extra = hang ? (meta >> 2) & 31 : 0;   // a chain up to a ceiling further up (half blocks beyond its own block)
  if (hang && !extra && !stretchTop) {   // hung under a half slab (its underside half a block up): the chain reaches it
    const BlockId up = c.at(x, y + 1, z);
    if ((R.tShape[up] == ShapeKind::Slab && (c.metaAt(x, y + 1, z) & 7) == 1) || (fullSolid(up) && carveFaceDepth(c.carveAt(x, y + 1, z), 0, -1, 0) == 8)) extra = 1;
  }
  static int chainTile = -2; if (chainTile == -2) chainTile = R.tile("chain");
  // a chain of 3D links (the chain block, a hanging light's chain: data/shapes.json "link"): the rest of it up to a ceiling
  // further up, or an upper underside, in more links, each turned from the one under it (no stretched bars)
  {
    const ShapeBox* topL = nullptr;
    for (auto& b0 : *boxes) if (b0.link && (!topL || b0.b[4] > topL->b[4])) topL = &b0;
    const int n = topL ? extra + (stretchTop ? 1 : 0) : 0;
    if (n > 0) {
      ShapeBox t = *topL; if (rf) rotBox(t, rf);
      const bool topZY = t.b[3] - t.b[0] < t.b[5] - t.b[2];   // (thin across x: it faces sideways)
      thread_local std::vector<ShapeBox> more; more.clear();
      chainLinks(16, n, !topZY, more);
      for (auto& s : more) addShapeBox(c, d, s, o, 1 / 16.f, sk, bl, lift, rf, mat, nullptr);
    }
  }
  // a sculk sensor's tendrils (what rises over its half-block base) sway of their own, listening: the shader's Tendril
  static const BlockId sensorId = reg().blockId("sculk_sensor");
  // (while it hears something, its signal up: they flick, and glow: sim/redstone.cpp vibration)
  const bool heard = id == sensorId && (meta & 15);
  std::function<u8(vec3)> tendrilFn = [&](vec3 p) -> u8 { const float up = p.y - y - lift / 16.f; return up > 0.52f ? (u8)(Sway::Tendril + (heard ? 16 : 0) + std::lround(clampv((up - 0.5f) / 0.5f, 0.f, 1.f) * 15)) : (u8)0; };
  thread_local std::vector<ShapeBox> bedHalf;
  const std::vector<ShapeBox>* drawn = boxes;
  if (R.tShape[id] == ShapeKind::Bed) {   // one model, two cells: the same halves collision uses
    bedHalfBoxes(*boxes, meta & 4, R.block(id).key == "sleeping_bag", bedHalf);
    if (R.block(id).key == "oak_coffin" && (meta & 0x20)) hingeCoffinLid(bedHalf);
    drawn = &bedHalf;
  }
  for (auto& b0 : *drawn) {
    if (!b0.only || b0.spin) continue;   // a box that collides and picks but a render layer draws (or turns: the stonecutter's blade) (a placed mob head: its stone box
                              // fought the head's own faces, the flicker round placed skulls)
    ShapeBox b = b0; if (rf) { rotBox(b, rf); b.only = rotOnly(b0.only, rf); }
    bool topLink = chainTile >= 0 && b.side == chainTile && b.b[4] >= 15.5f;
    if (stretchTop && topLink && !extra) b.b[4] += 8.f;   // the top link reaches an upper underside
    const bool tendril = id == sensorId && b.b[4] > 8.5f;
    addShapeBox(c, d, b, o, 1 / 16.f, sk, tendril && heard ? 15.f : bl, lift, rf, tendril && heard ? (u8)(mat | Mat::Emissive) : mat, hang ? &hangFn : tendril ? &tendrilFn : nullptr);
    if (extra && chainTile >= 0 && b.side == chainTile)
      for (float a = 16; a < 16 + extra * 8; a += 16) {   // the rest of it, a block at a time
        ShapeBox s = b; s.b[1] = a; s.b[4] = std::min(16.f + extra * 8, a + 16);
        if (stretchTop && s.b[4] >= 16.f + extra * 8 - 0.01f) s.b[4] += 8.f;
        addShapeBox(c, d, s, o, 1 / 16.f, sk, bl, lift, rf, mat, nullptr);
      }
  }
  // (a campfire's and a brazier's flames are particles now: render/fire_fx.h, from render/env_layers.cpp)
  if (T.cauldron && (meta & 3) && (meta & 4)) {   // lava in a cauldron (sim/cave_drips.h): glowing, opaque, the lava's own picture
    ShapeBox lb(2, 4, 2, 14, 4 + (meta & 3) * 3.6f, 14); lb.side = lb.end = R.tile("lava");
    addShapeBox(c, c.out.cutout, lb, o, 1 / 16.f, sk, 15, 0, 0, (u8)(Mat::NoRelief));
  } else if (T.cauldron && (meta & 3)) {
    // water in a cauldron: the ponds' own (clear, tinted, its surface lit and rippled as theirs: the translucent pass)
    c.tint = c.cornerTint((float)x + 1, (float)z + 1, 2); c.tintKind = Tint::Water; c.extraMat = Mat::TintAll;
    ShapeBox wb(2, 4, 2, 14, 4 + (meta & 3) * 3.6f, 14); wb.side = wb.end = R.tile("water");
    addShapeBox(c, c.out.trans, wb, o, 1 / 16.f, sk, bl, 0, 0, (u8)(Mat::NoRelief | Mat::Liquid | Mat::Translucent));
    c.tint = 0xFFFFFF; c.tintKind = 0; c.extraMat = 0;
  }
  if (T.pot) {
    int idx = MeshInput::idx(x, y, z);
    for (auto& [i, plant] : c.in.potPlants) if (i == idx) {
      const BlockTraits& PT = traits(plant);   // (a fern, a grass: the climate's green, as it has growing)
      if (PT.tint) { c.tint = c.cornerTint((float)x + 1, (float)z + 1, PT.tint == 2 ? 1 : 0); c.tintKind = (u8)(1 + (PT.tint == 2 ? 1 : 0)); }
      emitPlanes(c, d, R.block(plant).faces[0], o.x, y + (lift + 4) / 16, o.z, 0.25f, 0.75f, sk, bl, true);
      c.tint = 0xFFFFFF; c.tintKind = 0;
    }
  }
}

} // namespace dq
