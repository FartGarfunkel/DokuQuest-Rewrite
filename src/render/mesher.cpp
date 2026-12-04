#include <algorithm>
#include "sim/chest_work.h"
#include <unordered_map>
// render/mesher.cpp — the section mesher: gathering, climate tints, cubes (with greedy merging of
// flat, evenly lit faces), liquids, torches and the per-section loop. Port of world/mesher.js.
#include "render/mesh_ctx.h"
#include "render/tree_mesh.h"
#include "render/mesh_home_flora.h"
#include "render/mesh_organic.h"
#include "render/ore_overlay.h"
#include "world/rug.h"
#include "world/land.h"
#include "world/shapes.h"
#include "sim/blockinfo.h"
#include "world/light_color.h"
#include "render/chest_layer.h"
#include "assets/tileset.h"
#include "assets/pack_models.h"
#include "assets/local_models.h"
#include "common/noise.h"
#include <cstring>
#include <mutex>

namespace dq {
static std::mutex g_tallyMx; static std::unordered_map<BlockId, u64> g_tally; static double g_tallyT = 0;
void meshTally(BlockId id, size_t verts) {
  if (!verts) return;
  std::lock_guard<std::mutex> lk(g_tallyMx); g_tally[id] += verts;
  const double now = nowSeconds(); if (now - g_tallyT < 5) return; g_tallyT = now;
  std::vector<std::pair<u64, BlockId>> v; for (auto& [k, n] : g_tally) v.push_back({n, k}); std::sort(v.rbegin(), v.rend());
  std::string s; for (size_t i = 0; i < v.size() && i < 12; i++) s += " " + reg().block(v[i].second).key + "=" + std::to_string(v[i].first / 4);
  DQ_LOG("mesh tally (quads, all passes):%s", s.c_str());
}
bool fallenDrawnAt(BlockId id);   // render/fallen_layer.cpp

// ---------------------------------------------------------------- tables (original FACES)
// Shade matches distant_build.cpp (x 170, z 205, down 145, up 255) so a cliff meets the far mesh.
// Multiplied by AO_CURVE at each corner. common.glsl axisShade uses the same three ratios.
const FaceDef FACES[6] = {
  {{1, 0, 0}, {{1, 0, 1}, {1, 0, 0}, {1, 1, 0}, {1, 1, 1}}, 170.f / 255.f},
  {{-1, 0, 0}, {{0, 0, 0}, {0, 0, 1}, {0, 1, 1}, {0, 1, 0}}, 170.f / 255.f},
  {{0, 1, 0}, {{0, 1, 1}, {1, 1, 1}, {1, 1, 0}, {0, 1, 0}}, 1.f},
  {{0, -1, 0}, {{1, 0, 1}, {0, 0, 1}, {0, 0, 0}, {1, 0, 0}}, 145.f / 255.f},
  {{0, 0, 1}, {{0, 0, 1}, {1, 0, 1}, {1, 1, 1}, {0, 1, 1}}, 205.f / 255.f},
  {{0, 0, -1}, {{1, 0, 0}, {0, 0, 0}, {0, 1, 0}, {1, 1, 0}}, 205.f / 255.f},
};
const int FACE_UV[4][2] = {{0, 1}, {1, 1}, {1, 0}, {0, 0}};
const float AO_CURVE[4] = {0.5f, 0.68f, 0.84f, 1.0f};
static const int FACING_FACE[4] = {4, 0, 5, 1};

// six-way blocks: turn each side's picture so its top edge points the way the block faces
static int F6_ROT[6][6];
static void initF6Rot() {
  static std::once_flag once;
  std::call_once(once, [] {
    for (int dir = 0; dir < 6; dir++) for (int f = 0; f < 6; f++) {
      int best = 0; float bv = -9;
      for (int r = 0; r < 4; r++) {
        float mx = 0, my = 0, mz = 0; int n = 0;
        for (int k = 0; k < 4; k++) if (FACE_UV[(k + r) & 3][1] == 0) { mx += FACES[f].c[k][0] - 0.5f; my += FACES[f].c[k][1] - 0.5f; mz += FACES[f].c[k][2] - 0.5f; n++; }
        float v = (mx * D6X[dir] + my * D6Y[dir] + mz * D6Z[dir]) / n;
        if (v > bv + 1e-6f) { bv = v; best = r; }
      }
      F6_ROT[dir][f] = best;
    }
  });
}

// ---------------------------------------------------------------- tile snapshot for the plant builder
static std::mutex g_tilesMx;
static std::shared_ptr<const MeshTiles> g_tiles;
static u64 g_tilesGen = 0;
void setMeshTiles(const TileSet& ts) {
  auto t = std::make_shared<MeshTiles>();
  t->size = ts.size; t->count = ts.count; t->rgba = ts.rgba;
  t->anim.assign((size_t)std::max(0, ts.count), 0);
  for (auto& a : ts.anims) if (a.layer >= 0 && a.layer < ts.count && a.frames.size() > 1) t->anim[a.layer] = 1;
  std::lock_guard<std::mutex> lk(g_tilesMx);
  t->gen = ++g_tilesGen;
  g_tiles = t;
}
u64 meshTilesGeneration() { std::lock_guard<std::mutex> lk(g_tilesMx); return g_tilesGen; }
std::shared_ptr<const MeshTiles> meshTilesSnapshot() { std::lock_guard<std::mutex> lk(g_tilesMx); return g_tiles; }

// ---------------------------------------------------------------- climate colours
static const float COL_COLD[3] = {128, 168, 140}, COL_TEMP[3] = {124, 191, 74}, COL_LUSH[3] = {80, 160, 56}, COL_DRY[3] = {190, 178, 92};
static const float WCOL_COLD[3] = {70, 104, 176}, WCOL_TEMP[3] = {52, 104, 214}, WCOL_WARM[3] = {44, 150, 180};
static void grassF(u8 tb, u8 hb, float o[3]) {
  float t = (tb - 128) / 127.f, h = (hb - 128) / 127.f;
  float wt = smoothstepf(-0.55f, 0.25f, t), wh = smoothstepf(-0.3f, 0.45f, h), hot = smoothstepf(0.2f, 0.6f, t);
  for (int i = 0; i < 3; i++) {
    float c = lerpf(COL_COLD[i], COL_TEMP[i], wt);
    c = lerpf(c, COL_LUSH[i], wh * wt * 0.85f);
    c = lerpf(c, COL_DRY[i], hot * (1 - wh));
    o[i] = c;
  }
}
static void waterF(u8 tb, u8 hb, float o[3]) {
  float t = (tb - 128) / 127.f;
  for (int i = 0; i < 3; i++) o[i] = t < 0 ? lerpf(WCOL_TEMP[i], WCOL_COLD[i], smoothstepf(0, -0.6f, t)) : lerpf(WCOL_TEMP[i], WCOL_WARM[i], smoothstepf(0.1f, 0.6f, t));
}
static u32 pack3(const float c[3]) { return (u32)clampv((int)std::lround(c[0]), 0, 255) | (u32)clampv((int)std::lround(c[1]), 0, 255) << 8 | (u32)clampv((int)std::lround(c[2]), 0, 255) << 16; }
// a resource pack's colormap (grass.png / foliage.png) wins over the original's climate colours
static bool packTintF(int kind, u8 t, u8 h, float o[3]) {
  if (kind == 2) return false;
  bool ok = false; u32 c = packTint(kind == 1 ? "foliage" : "grass", t, h, ok);
  if (!ok) return false;
  o[0] = (float)(c & 255); o[1] = (float)((c >> 8) & 255); o[2] = (float)((c >> 16) & 255);
  return true;
}
u32 climateGrass(u8 t, u8 h) { float c[3]; if (!packTintF(0, t, h, c)) grassF(t, h, c); return pack3(c); }
u32 climateWater(u8 t, u8 h) { float c[3]; waterF(t, h, c); return pack3(c); }
u32 climateTint(const char* kind, u8 t, u8 h) {
  float c[3];
  bool fol = kind && kind[0] == 'f';
  if (kind && kind[0] == 'w') { waterF(t, h, c); return pack3(c); }
  if (packTintF(fol ? 1 : 0, t, h, c)) return pack3(c);
  grassF(t, h, c);
  if (fol) { c[0] *= 0.82f; c[1] *= 0.86f; c[2] *= 0.8f; }
  return pack3(c);
}

// ---------------------------------------------------------------- context
MeshCtx::MeshCtx(const MeshInput& in, MeshOutput& out, const MesherOptions& opt, const Registry& R, const MeshTiles* t)
  : in(in), out(out), opt(opt), R(R), tiles(t) {
  wx0 = in.cx * 16; wy0 = dimBase(in.dim) + in.sy * 16; wz0 = in.cz * 16;
  std::memset(tintSeen, 0, sizeof tintSeen);
}
u32 MeshCtx::cornerTint(float x, float z, int kind) {
  int key = kind * 361 + (clampv(ifloor(z), -1, 17) + 1) * 19 + clampv(ifloor(x), -1, 17) + 1;
  if (tintSeen[key]) return tintCache[key];
  float acc[3] = {0, 0, 0}, c1[3]; bool packed = false;
  for (int dz = -1; dz <= 0; dz++) for (int dx = -1; dx <= 0; dx++) {
    int cx = clampv(ifloor(x + dx), -1, 16), cz = clampv(ifloor(z + dz), -1, 16);
    const u8* cl = &in.climate[((cz + 1) * MeshInput::N + cx + 1) * 2];
    if (kind == 2) waterF(cl[0], cl[1], c1); else if (packTintF(kind, cl[0], cl[1], c1)) packed = true; else grassF(cl[0], cl[1], c1);
    acc[0] += c1[0]; acc[1] += c1[1]; acc[2] += c1[2];
  }
  bool fol = kind == 1 && !packed; float k = fol ? 0.2f : 0.25f;
  float o[3] = {acc[0] * k * (fol ? 0.82f : 1), acc[1] * k * (fol ? 0.86f : 1), acc[2] * k * (fol ? 0.8f : 1)};
  tintSeen[key] = 1;
  return tintCache[key] = pack3(o);
}
void MeshCtx::put(std::vector<ChunkVertex>& d, const MV& v, int tile, int normal, u8 mat) const {
  // packed as mesher.h says: 14-bit fixed point (1/256, +16) for the position and the uv
  auto fx14 = [](float f) { return (u32)clampv((int)std::lround((f + 16) * 256), 0, 16383); };
  const u32 m = (u32)(mat | extraMat);
  const u32 sw = opt.wavingPlants ? v.sway : ((v.sway >= 32 && v.sway < 48) || v.sway >= 80 ? v.sway : 0);   // water and the grass tufts' fade mark stay
  const u32 shade = (u32)clampv((int)std::lround(v.shade * 255), 0, 255);
  u32 sky, blk, lit;
  if (v.lit & 0x80000000u) {
    // 5-bit channels. 31 upscales to 255 so a full sun stays full on the pack lightmap (31 << 3 would be 248).
    lit = v.lit & 0x3fffffffu;
    auto up = [](u32 q) -> u32 { return q >= 31 ? 255u : q << 3; };
    auto mx = [](u32 a, u32 b, u32 c) { return a > b ? (a > c ? a : c) : (b > c ? b : c); };
    sky = up(mx((lit >> 25) & 31u, (lit >> 20) & 31u, (lit >> 15) & 31u));
    blk = up(mx((lit >> 10) & 31u, (lit >> 5) & 31u, lit & 31u));
  } else {
    sky = (u32)clampv((int)std::lround(v.sky * 17), 0, 255);
    blk = (u32)clampv((int)std::lround(v.blk * 17), 0, 255);
    u32 qs = sky >> 3, qb = blk >> 3;
    lit = (qs << 25) | (qs << 20) | (qs << 15) | (qb << 10) | (qb << 5) | qb;
  }
  if (tiles && (size_t)tile < tiles->anim.size() && tiles->anim[tile]) lit |= 1u << 30;   // an animated tile (chunk.glsl)
  if (wet) lit |= 1u << 31;   // (water in front of the face: the caustics, chunk.glsl)
  ChunkVertex cv;
  cv.a = fx14(v.p.x) | fx14(v.p.y) << 14 | (u32)(normal & 7) << 28 | ((m >> 4) & 1u) << 31;
  cv.b = fx14(v.p.z) | (u32)(tile & 0xFFF) << 14 | (u32)(tintKind & 31) << 26 | ((m >> 5) & 1u) << 31;
  cv.c = fx14(v.uv.x) | fx14(v.uv.y) << 14 | (m & 15u) << 28;
  // (the tile layer's 13th bit rides in the shade's lowest: 4096+ tiles — the packs' blocks — would wrap to others)
  cv.d = sky | blk << 8 | (((shade >> 1) << 1) | ((u32)(tile >> 12) & 1u)) << 16 | (sw & 127u) << 24 | ((m >> 6) & 1u) << 31;
  cv.e = lit;
  d.push_back(cv);
}
void MeshCtx::quad(std::vector<ChunkVertex>& d, const MV v[4], int tile, int normal, u8 mat, bool flip) const {
  if (flip) { put(d, v[1], tile, normal, mat); put(d, v[2], tile, normal, mat); put(d, v[3], tile, normal, mat); put(d, v[0], tile, normal, mat); }
  else for (int k = 0; k < 4; k++) put(d, v[k], tile, normal, mat);
}
void MeshCtx::quad2(std::vector<ChunkVertex>& d, const MV v[4], int tile, int normal, u8 mat) const {
  quad(d, v, tile, normal, mat);
  MV r[4] = {v[1], v[0], v[3], v[2]};
  quad(d, r, tile, normal, mat);
}

void faceCorners(const MeshCtx& c, int x, int y, int z, int f, FaceCorners& fc) {
  const FaceDef& F = FACES[f];
  int fx = x + F.n[0], fy = y + F.n[1], fz = z + F.n[2];
  for (int k = 0; k < 4; k++) {
    int e1[3] = {0, 0, 0}, e2[3] = {0, 0, 0}, ax[2], n = 0;
    for (int a = 0; a < 3; a++) if (!F.n[a]) ax[n++] = a;
    e1[ax[0]] = F.c[k][ax[0]] ? 1 : -1; e2[ax[1]] = F.c[k][ax[1]] ? 1 : -1;
    bool s1 = c.opaqueSolid(fx + e1[0], fy + e1[1], fz + e1[2]), s2 = c.opaqueSolid(fx + e2[0], fy + e2[1], fz + e2[2]);
    bool cc = c.opaqueSolid(fx + e1[0] + e2[0], fy + e1[1] + e2[1], fz + e1[2] + e2[2]);
    int a = (s1 && s2) ? 0 : 3 - (s1 + s2 + cc);
    int ss[3] = {}, sb[3] = {}, cnt = 0;
    auto take = [&](int x, int y, int z) {
      LightRgb L = biasedRgb(c, x, y, z, F.n[0], F.n[1], F.n[2]);
      for (int i = 0; i < 3; i++) { ss[i] += L.s[i]; sb[i] += L.b[i]; }
      cnt++;
    };
    take(fx, fy, fz);
    if (!s1) take(fx + e1[0], fy + e1[1], fz + e1[2]);
    if (!s2) take(fx + e2[0], fy + e2[1], fz + e2[2]);
    if (!cc && !(s1 && s2)) take(fx + e1[0] + e2[0], fy + e1[1] + e2[1], fz + e1[2] + e2[2]);
    LightRgb avg;
    if (cnt) for (int i = 0; i < 3; i++) { avg.s[i] = (u8)(ss[i] / cnt); avg.b[i] = (u8)(sb[i] / cnt); }
    fc.rgb[k] = avg;
    fc.lit[k] = markRgbLit(packRgbLight(avg));
    fc.sky[k] = (float)(max3u(avg.s[0], avg.s[1], avg.s[2]) >> 4);
    fc.bl[k] = (float)(max3u(avg.b[0], avg.b[1], avg.b[2]) >> 4);
    fc.ao[k] = AO_CURVE[a]; fc.aoi[k] = a;
  }
}

// ---------------------------------------------------------------- gathering (main thread)
std::vector<ivec3>& meshHiddenBlocks() { static std::vector<ivec3> v; return v; }

namespace { static int surfaceGrower(BlockId id); }
// A Smooth world: liquid running over the land (flowing, not a source nor a fall, nothing of it over it, land under it) is
// drawn as a layer over the land, its surface a little over the ground (emitLiquid), the land under it left as it lies.
// Drawn as boxes to their cells' floors on the land banked up under them, a stream down a slope stood out over the land
// step after step, sheets hung in the air (the owner's caves of lava)
static bool liquidLayer(const MeshInput& in, int x, int y, int z) {
  if (!in.smooth || x < -1 || x > 16 || z < -1 || z > 16 || y - 1 < MeshInput::Y0 || y + 1 > 16) return false;
  const Registry& R = reg();
  const int i = MeshInput::idx(x, y, z);
  const BlockId id = in.ids[i];
  if (!R.tLiquid[id] || R.tPortal[id]) return false;
  const u8 m = in.meta[i];
  if ((m & 15) == 0) return false;
  // (a fall: only under its own water. One with nothing of it over it has run down a step of the land and lies on it like
  // the rest of the stream; drawn as a fall's box it stood off a cave's slope, a lattice of panes hung in the air)
  if (R.tLiquid[in.ids[MeshInput::idx(x, y + 1, z)]] == R.tLiquid[id]) return false;
  return landInside(in.dens[MeshInput::idx(x, y - 1, z)]);
}   // (below: what grows out of whatever surface it is on)
bool gatherMeshInput(const World& w, const SectionKey& k, MeshInput& in) {
  constexpr int N = MeshInput::N;
  Chunk* center = w.chunk(k.dim, k.cx, k.cz);
  if (!center) return false;
  in.dim = k.dim; in.cx = k.cx; in.sy = k.sy; in.cz = k.cz;
  in.potPlants.clear();
  in.parts.clear();
  in.caps.clear();
  in.recs.clear();
  in.smooth = w.smooth;
  for (auto& [ci, r] : center->placeRecs) {   // (where things sit in this section's cells)
    const int ly = ci >> 8;
    if ((ly >> 4) == k.sy) in.recs.push_back({MeshInput::idx(ci & 15, ly & 15, (ci >> 4) & 15), r});
  }
  const Section* cs = center->section(k.sy);
  in.empty = !cs || cs->solidCount == 0;
  if (in.empty && in.smooth) {
    // an empty section still owns the land's faces between its cells and the land just over or beside it (the underside
    // of an overhang whose rock starts in the section above): look at the sections it shares those with
    auto has = [&](const Chunk* c, int sy) { if (!c) return false; if (sy >= SECS) return false; const Section* s = c->section(sy); return s && s->solidCount > 0; };
    const Chunk* up = k.sy + 1 < SECS ? center : (dimAbove(k.dim) >= 0 ? w.chunk(dimAbove(k.dim), k.cx, k.cz) : nullptr);
    in.empty = !has(up, (k.sy + 1) % SECS) && !has(w.chunk(k.dim, k.cx + 1, k.cz), k.sy) && !has(w.chunk(k.dim, k.cx, k.cz + 1), k.sy);
  }
  if (in.empty) return true;
  if (!center->attach.empty()) for (auto& [ci, parts] : center->attach) {
    const int ly = ci >> 8;
    if ((ly >> 4) != k.sy) continue;
    for (const Attachment& a : parts) in.parts.push_back({(i8)(ci & 15), (i8)(ly & 15), (i8)((ci >> 4) & 15), a.id, a.meta});
  }
  std::memset(in.climate, 128, sizeof in.climate);
  const Registry& R = reg();
  int baseY = dimBase(k.dim) + k.sy * 16;
  for (int dz = -1; dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++) {
    // a round planet (world/cube_sphere.h): the neighbour past a face's edge is the next face's, cell by cell
    const bool across = w.sphere.chunks > 0 && !w.sphere.inFace((k.cx + dx) * 16 + 8, (k.cz + dz) * 16 + 8);
    Chunk* c0 = across ? nullptr : w.chunk(k.dim, k.cx + dx, k.cz + dz);
    // a Smooth world: a neighbour not here yet stands in as the centre's edge (the land runs on to it, not down into a
    // wall; meshed again when it arrives)
    const bool standIn0 = !c0 && !across && in.smooth;
    if (standIn0) c0 = center;
    int x0 = dx < 0 ? 15 : 0, x1 = dx > 0 ? 0 : 15, z0 = dz < 0 ? 15 : 0, z1 = dz > 0 ? 0 : 15;
    for (int zz = z0; zz <= z1; zz++) for (int xx = x0; xx <= x1; xx++) {
      int ox = xx + dx * 16, oz = zz + dz * 16;   // -1..16
      Chunk* c = c0; bool standIn = standIn0; int ax = xx, az = zz, acx = k.cx + dx, acz = k.cz + dz;
      Chunk* other[DIM_COUNT] = {};
      bool otherDone[DIM_COUNT] = {};
      if (across) {
        int gx = (k.cx + dx) * 16 + xx, gz = (k.cz + dz) * 16 + zz; w.sphereFix(gx, gz);
        acx = gx >> 4; acz = gz >> 4; ax = gx & 15; az = gz & 15;
        c = w.chunk(k.dim, acx, acz);
        if (!c && in.smooth) { c = center; standIn = true; }
      }
      const int x = standIn ? std::clamp(ox, 0, 15) : ax, z = standIn ? std::clamp(oz, 0, 15) : az;   // (the cell read)
      if (c) { in.climate[((oz + 1) * N + (ox + 1)) * 2] = c->climate[(z * 16 + x) * 2]; in.climate[((oz + 1) * N + (ox + 1)) * 2 + 1] = c->climate[(z * 16 + x) * 2 + 1]; }
      for (int y = MeshInput::Y0; y <= 16; y++) {
        int gy = baseY + y, i = MeshInput::idx(ox, y, oz);
        in.meta[i] = 0;
        in.carve[i] = 0;
        in.coat[i] = 0;
        in.dens[i] = LAND_OPEN;
        if (!inWorldY(gy)) { in.ids[i] = AIR; in.light[i] = gy < 0 ? 0 : 0xF0; in.rgb[i] = gy < 0 ? LightRgb{} : fullSunRgb(); continue; }
        int d = dimOfY(gy);
        const Chunk* vc = c;
        if (d != k.dim) { if (!otherDone[d]) { other[d] = w.chunk(d, acx, acz); otherDone[d] = true; } vc = other[d]; }
        int ly = gy & 255;
        // (a Smooth world: the band over or under not here yet stands in as this band's edge row, so its rock runs on into
        // it; read as air, the rock at the band's edge was given a lid of land across it, a crease along every cave there.
        // Meshed again when it arrives: World marks the sections over and under a band's edge when a chunk comes)
        if (!vc && in.smooth && c) { vc = c; ly = gy < dimBase(k.dim) ? 0 : DIM_H - 1; }
        if (!vc) { in.ids[i] = AIR; in.light[i] = 0; in.rgb[i] = LightRgb{}; continue; }
        if (in.smooth) in.dens[i] = vc->dens(x, ly, z);
        const Section* s = vc->section(ly >> 4);
        if (!s) { in.ids[i] = AIR; in.light[i] = vc->airLight[ly >> 4]; in.rgb[i] = vc->airRgb[ly >> 4]; continue; }
        int si = secIdx(x, ly & 15, z);
        in.ids[i] = s->blocks[si]; in.meta[i] = s->meta[si]; in.carve[i] = s->carve[si]; in.coat[i] = s->coat[si]; in.light[i] = s->light[si]; in.rgb[i] = s->rgb[si];
        if (dx == 0 && dz == 0 && y >= 0 && y < 16 && s->blocks[si] && traits(s->blocks[si]).pot) {
          auto it = vc->blockEntities.find(colIdx(x, ly, z));
          if (it != vc->blockEntities.end() && it->second.is_object() && it->second.contains("plant") && it->second["plant"].is_string()) {
            BlockId p = R.blockId(it->second["plant"].get<std::string>());
            if (p) in.potPlants.push_back({i, p});
          }
        }
      }
    }
  }
  auto hideAt = [&](const ivec3& h) {
    const int ox = h.x - k.cx * 16, oz = h.z - k.cz * 16, oy = h.y - baseY;
    if (ox < -1 || ox > 16 || oz < -1 || oz > 16 || oy < MeshInput::Y0 || oy > 16) return;
    const int i = MeshInput::idx(ox, oy, oz); in.ids[i] = AIR; in.meta[i] = 0; in.carve[i] = 0; in.coat[i] = 0; in.dens[i] = LAND_OPEN;
  };
  for (const ivec3& h : meshHiddenBlocks()) hideAt(h);   // drawn elsewhere for now
  // a huge mushroom's or fungus's stem top within a cap's reach of the section (its cap reaches in from beside it): its
  // whole cap is drawn from its stem (render/tree_mesh.h emitHugePlant), the cap's blocks under it drawing nothing
  {
    bool any = false;
    for (int i = 0; i < N * N * MeshInput::NY && !any; i++) { const u8 k = hugePlantBlock(R, in.ids[i]) ? 1 : 0; any = k && R.block(in.ids[i]).key != "crimson_stem" && R.block(in.ids[i]).key != "warped_stem"; }
    if (any) {
      const BlockId red = R.blockId("red_mushroom_block"), brown = R.blockId("brown_mushroom_block"), wartC = R.blockId("nether_wart_block"), wartW = R.blockId("warped_wart_block");
      const BlockId st0 = R.blockId("mushroom_stem"), st1 = R.blockId("crimson_stem"), st2 = R.blockId("warped_stem");
      for (int y = -6; y <= 20; y++) for (int z = -5; z <= 20; z++) for (int x = -5; x <= 20; x++) {
        const int gx = k.cx * 16 + x, gy = baseY + y, gz = k.cz * 16 + z;
        if (!inWorldY(gy) || !inWorldY(gy + 1)) continue;
        const BlockId b = w.getBlock(gx, gy, gz);
        if (!b || (b != st0 && b != st1 && b != st2)) continue;
        const BlockId a = w.getBlock(gx, gy + 1, gz);
        const u8 kind = a == red ? 1 : a == brown ? 2 : a == wartC ? 3 : a == wartW ? 4 : 0;
        if (kind) in.caps.push_back({ivec3(x, y, z), kind});
      }
    }
  }
  // A Smooth world's land under or beside water or lava fills its cell: the liquid fills whole cells, and the land rounded
  // off under a cell's edge left it standing in the air over a dip, with gaps under it (the cave pools hanging in the air).
  // Banked like this it holds the liquid as the blocks did. (Here as the land is drawn, so saved worlds have it too)
  if (in.smooth) {
    static const int NB[5][3] = {{0, 1, 0}, {1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}};
    const i8 full = landEncode(-0.5f);
    for (int y = MeshInput::Y0; y <= 16; y++) for (int z = -1; z <= 16; z++) for (int x = -1; x <= 16; x++) {
      const int i = MeshInput::idx(x, y, z);
      if (!landInside(in.dens[i]) || in.dens[i] <= full) continue;
      for (auto& n : NB) {
        const int nx = x + n[0], ny = y + n[1], nz = z + n[2];
        if (nx < -1 || nx > 16 || nz < -1 || nz > 16 || ny < MeshInput::Y0 || ny > 16) continue;
        if (R.tLiquid[in.ids[MeshInput::idx(nx, ny, nz)]] && !liquidLayer(in, nx, ny, nz)) { in.dens[i] = full; break; }   // (a layer lies on the land as it is)
      }
    }
    // A block standing on the land (a sculk sensor, a chest, a slab or a stair; not a cube, which the land meets as it is,
    // nor what is set down onto the land's top already: plants, covers, small loose things, whatever was placed by hand):
    // the land under it fills its cell, so the land's top meets the block's foot. Rounded off under it on a slope or a
    // hump, the land had left it standing in the air with its underside showing.
    for (int y = MeshInput::Y0 + 1; y <= 16; y++) for (int z = -1; z <= 16; z++) for (int x = -1; x <= 16; x++) {
      const int i = MeshInput::idx(x, y, z), j = MeshInput::idx(x, y - 1, z);
      const BlockId id = in.ids[i];
      if (!id || R.tLiquid[id] || R.tRender[id] == (u8)Render::None || in.dens[i] == LAND_CUBE || landInside(in.dens[i])) continue;
      if (!landInside(in.dens[j]) || in.dens[j] <= full) continue;
      if (R.tRender[id] == (u8)Render::Cross || R.tRender[id] == (u8)Render::Torch || R.tShape[id] == ShapeKind::Ladder || bhas(id, BF::Hangs) || bhas(id, BF::Attached)) continue;
      if (landSeated(id) || landPaintCover(id, in.meta[i]) || surfaceGrower(id)) continue;
      bool rec = false; for (auto& [k, r] : in.recs) if (k == i) { rec = true; break; }
      if (!rec) in.dens[j] = full;
    }
  }
  // a part sharing a cell with a solid main block (a trapdoor behind a chest): that cell holds no light of its own, so
  // the parts are lit by the brightest open cell beside it (this copy only)
  for (const MeshInput::Part& pt : in.parts) {
    const int i = MeshInput::idx(pt.x, pt.y, pt.z);
    if (!R.tOpaque[in.ids[i]]) continue;
    static const int N[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
    LightRgb L = in.rgb[i];
    for (auto& n : N) {
      const int ny = pt.y + n[1];
      if (ny < MeshInput::Y0 || ny > 16) continue;
      const int j = MeshInput::idx(pt.x + n[0], ny, pt.z + n[2]);
      if (R.tOpaque[in.ids[j]]) continue;
      for (int c = 0; c < 3; c++) { L.s[c] = std::max(L.s[c], in.rgb[j].s[c]); L.b[c] = std::max(L.b[c], in.rgb[j].b[c]); }
    }
    in.rgb[i] = L; in.light[i] = lightNibble(L);
  }
  // the open chest too (render/chest_layer.cpp draws it): as air here, the blocks beside it draw the faces it covered
  // (they were left out against a solid chest, a hole into the world beside an open one)
  for (int i = 0, n = std::min(CHEST_HIDE_MAX, g_chestHiddenN.load(std::memory_order_relaxed)); i < n; i++)
    hideAt(ivec3(g_chestHidden[i][0].load(std::memory_order_relaxed), g_chestHidden[i][1].load(std::memory_order_relaxed), g_chestHidden[i][2].load(std::memory_order_relaxed)));
  return true;
}

// ---------------------------------------------------------------- cubes
namespace {
struct FaceKey { u64 a = 0; u32 b = 0; u32 lit = 0; bool operator==(const FaceKey& o) const { return a == o.a && b == o.b && lit == o.lit; } };
struct GreedyMasks {
  // [face][slice][b][a]: a/b are the face plane's axes
  FaceKey m[6][16][16][16];
  u8 pass[6][16][16][16];
  bool any[6] = {};
};
// plane axes per face direction: axis along the normal, then (a, b)
const int FAXIS[6] = {0, 0, 1, 1, 2, 2}, FA[6] = {2, 2, 0, 0, 0, 0}, FB[6] = {1, 1, 2, 2, 1, 1};

vec2 faceUV(int f, vec3 p) {
  switch (f) {
    case 0: return {16 - p.z, 16 - p.y};
    case 1: return {p.z, 16 - p.y};
    case 2: return {p.x, p.z};
    case 3: return {16 - p.x, p.z};
    case 4: return {p.x, 16 - p.y};
    default: return {16 - p.x, 16 - p.y};
  }
}

// A fully surrounded plain block can skip its mesh only when each opaque neighbour is itself
// carved (or waterlogged): a PLAIN neighbour draws nothing, so the shared plane would be missing on
// both sides (the hole seen next to chiselled blocks). Carved neighbours draw their shared face,
// and this block's own face toward a carved neighbour is drawn by emitCube's culling gate.
bool surroundedCovered(const MeshCtx& c, int x, int y, int z) {
  const Registry& R = c.R;
  for (int f = 0; f < 6; f++) {
    const FaceDef& F = FACES[f];
    int nx = x + F.n[0], ny = y + F.n[1], nz = z + F.n[2];
    if (!c.opaqueSolid(nx, ny, nz)) return false;   // an open side: the block must be drawn
    BlockId nbid = c.at(nx, ny, nz);
    u8 cm = c.carveAt(nx, ny, nz);
    if (!cm) return false;   // plain opaque neighbour: not covered
    // carved neighbour: only covered where IT has material touching our shared plane.
    // If all four of its touching octants are carved away, the notch exposes our face -> must draw.
    int h[3] = {F.n[0] > 0 ? 1 : 0, F.n[1] > 0 ? 1 : 0, F.n[2] > 0 ? 1 : 0};
    bool anyTouch = false;
    for (int k = 0; k < 4 && !anyTouch; k++) {
      const int* cc = F.c[k];
      int hx = h[0] ? cc[0] : 1 - cc[0], hy = h[1] ? cc[1] : 1 - cc[1], hz = h[2] ? cc[2] : 1 - cc[2];
      anyTouch = !((cm >> ((hx << 2) | (hy << 1) | hz)) & 1);
    }
    if (!anyTouch) return false;   // neighbour's side toward us is carved out: our face needs drawing
  }
  return true;
}

// does the (solid, opaque-looking) shaped block at x, y, z stand on the whole of its floor: one of its boxes from the
// floor across all of it (a stair, a bottom slab, a path, a snow layer)? Then the face under it can't be seen.
static bool shapeStandsOnAll(const MeshCtx& c, BlockId id, int x, int y, int z) {
  const Registry& R = c.R;
  // see-through ones; and a shut trapdoor, whose picture has a window in it (the floor under it went, and through the
  // window you saw out of the world)
  if (R.tTrans[id] || R.tShape[id] == ShapeKind::Scaffold || R.tShape[id] == ShapeKind::Rail || R.tShape[id] == ShapeKind::Trapdoor) return false;
  thread_local std::vector<ShapeBox> boxes;
  MeshShapeNb nb(c, x, y, z);
  if (!shapeBoxes(id, c.metaAt(x, y, z), nb, ShapePurpose::Draw, boxes)) return false;
  // (only a solid box covers it: a lone cap drawn the block's full width over a thinner body — the cactus's ends — leaves
  // a ring of the floor open round the body, and with the floor's top gone you saw out of the world through it)
  for (const ShapeBox& b : boxes) if ((b.only & 0x33) == 0x33 && b.b[1] <= 0 && b.b[0] <= 0 && b.b[2] <= 0 && b.b[3] >= 16 && b.b[5] >= 16) return true;
  return false;
}

// Fancy leaves: a face between two leaf blocks shows only through the holes of the leaves in front of it. Two more
// layers of leaves (or rock) behind the neighbour and it is as good as never seen, so it isn't drawn: a canopy keeps
// its look but loses most of its inner faces (they were most of the leaves pass, the GPU's biggest).
static bool leafHidden(const MeshCtx& c, int x, int y, int z, const int* n) {
  for (int k = 2; k <= 3; k++) {
    const int ax = x + n[0] * k, ay = y + n[1] * k, az = z + n[2] * k;
    if (ax < -1 || ax > 16 || az < -1 || az > 16 || !c.inside(ay)) return false;   // past what the mesher sees: draw it
    const BlockId b = c.at(ax, ay, az);
    if (!(traits(b).leaves || (c.R.tOpaque[b] && !c.carveAt(ax, ay, az)))) return false;
  }
  return true;
}

static void emitPackModel(MeshCtx& c, std::vector<ChunkVertex>& dst, const PackModel& M, vec3 at, int quarters, float sk, float bl, u32 lit, u8 mat);
// a block drawn from its hands-on model (cube or model-shaped: emitCube, emitModel), turned to the hands-on facing for it; lit by
// the brightest air round it and in it (a cube's own cell counts as solid)
bool emitStationModelIn(MeshCtx& c, std::vector<ChunkVertex>& dst, BlockId id, int x, int y, int z, u8 meta) {
  const StationModel* SM = stationModel(id);
  if (!SM) return false;
  LightRgb L = aroundAirRgb(c, x, y, z);
  { u8 em[3]; blockLightRgb(id, c.R.metaLight(id, meta), em); for (int i = 0; i < 3; i++) if (em[i] > L.b[i]) L.b[i] = em[i]; }
  const float sk = (float)(max3u(L.s[0], L.s[1], L.s[2]) >> 4), bl = (float)(max3u(L.b[0], L.b[1], L.b[2]) >> 4);
  const int fd = SM->idx(meta);
  const bool shut = SM->closed && SM->closed->boxes.size() && !(meta & 0x20);   // (sim/chest_work.h LID_OPEN)
  MeshShapeNb nb(c, x, y, z);
  int ox = 0, oy = 0, oz = 0;
  restShift(id, nb, ox, oy, oz);
  emitPackModel(c, dst, shut ? *SM->closed : SM->of(fd), vec3((float)x + ox / 16.f, (float)y + oy / 16.f, (float)z + oz / 16.f), SM->turn[fd], sk, bl, markRgbLit(packRgbLight(L)), Mat::Cutout | Mat::NoRelief);
  return true;
}
void emitCube(MeshCtx& c, GreedyMasks* gm, int pass, std::vector<ChunkVertex>& dst, BlockId id, int x, int y, int z, u8 meta) {
  const Registry& R = c.R;
  const BlockDef& self = R.block(id);
  const BlockTraits& T = traits(id);
  const auto& faces = self.faces;
  int frontFace = T.hasFront ? FACING_FACE[meta & 3] : -1;
  int axis = T.axis ? std::min(2, meta & 3) : 0;
  int dir6 = T.f6 ? std::min(5, meta & 7) : 0;
  u8 sway = T.leaves ? Sway::Leaves : 0;
  int tintKind = T.tint == 2 ? 1 : 0;
  u8 mat = 0;
  if (self.render == Render::Cutout) mat |= Mat::Cutout | Mat::NoRelief;
  if (R.tTrans[id]) mat |= Mat::Translucent | Mat::NoRelief;
  static const int AXIS_END[3][2] = {{2, 3}, {0, 1}, {4, 5}};
  // a station drawn from its hands-on model (assets/local_models.h), turned with the way it faces
  if (emitStationModelIn(c, dst, id, x, y, z, meta)) return;
  // a furnace, smoker or blast furnace: its opening hollowed (assets/pack_models.h buildFurnaceModels), the fire behind it
  // bright while it burns; lit by the air in front of it
  if (T.hasFront) if (const FurnaceModel* FM = furnaceModelFor(faces[4])) {
    static const int Q[4] = {2, 1, 0, 3}, DX[4] = {0, 1, 0, -1}, DZ[4] = {1, 0, -1, 0};   // meta & 3: facing south, east, north, west
    const int fd = meta & 3;
    LightRgb L = rgbAt(c, x + DX[fd], y, z + DZ[fd]);
    { const LightRgb Lu = rgbAt(c, x, y + 1, z); for (int i = 0; i < 3; i++) { L.s[i] = std::max(L.s[i], Lu.s[i]); L.b[i] = std::max(L.b[i], Lu.b[i]); } }
    { u8 em[3]; blockLightRgb(id, R.metaLight(id, meta), em); for (int i = 0; i < 3; i++) if (em[i] > L.b[i]) L.b[i] = em[i]; }
    const vec3 at((float)x, (float)y, (float)z);
    const float sk = (float)(max3u(L.s[0], L.s[1], L.s[2]) >> 4), bl = (float)(max3u(L.b[0], L.b[1], L.b[2]) >> 4);
    emitPackModel(c, dst, FM->body, at, Q[fd], sk, bl, markRgbLit(packRgbLight(L)), Mat::NoRelief);
    const bool burning = R.tLight[id] > 0;
    LightRgb G = L; if (burning) for (int i = 0; i < 3; i++) G.b[i] = 255;
    emitPackModel(c, dst, FM->back, at, Q[fd], sk, burning ? 15.f : bl, markRgbLit(packRgbLight(G)), Mat::NoRelief);
    return;
  }
  // a large chest: two of the same, side by side, facing the same way — each drawn as its half of one (assets/pack_models.h)
  const DoubleChestTiles* DC = DOUBLE_CHESTS && T.hasFront ? doubleChestFor(faces[4]) : nullptr;
  int dcHalf = -1;
  if (DC) {
    const int fd = meta & 3;
    dcHalf = doubleChestHalf(fd, x + c.wx0, z + c.wz0, [&](int dx, int dz) { return c.at(x + dx, y, z + dz) == id && (c.metaAt(x + dx, y, z + dz) & 3) == fd; });
  }
  for (int f = 0; f < 6; f++) {
    const FaceDef& F = FACES[f];
    BlockId nb = c.at(x + F.n[0], y + F.n[1], z + F.n[2]);
    u8 nmeta = c.metaAt(x + F.n[0], y + F.n[1], z + F.n[2]);
    if (c.fillsCell(x + F.n[0], y + F.n[1], z + F.n[2]) && !c.carveAt(x + F.n[0], y + F.n[1], z + F.n[2])) continue;   // carved neighbour (or a station drawn from a model, an open chest): face exposed, draw it
    // a top under a shaped block standing on all of it (a stair, a bottom slab, a path, a carpet): out of sight, and its
    // relief poked out round the shape's foot (teal grass bumps along the bottom of every path stair)
    // (not under a shape that's never meshed: piles and pit kilns draw their own contents, so the ground must show)
    if (f == 2 && R.tShape[nb] && R.tSolid[nb] && !R.tLiquid[nb] && R.tRender[nb] != (u8)Render::None && shapeStandsOnAll(c, nb, x, y + 1, z)) continue;
    if (nb == id && (T.selfCull || (!c.opt.fancyLeaves && T.leaves))) continue;
    if (T.cullGroup && T.selfCull && traits(nb).cullGroup == T.cullGroup) continue;   // one body of glass (the rubyglass)
    if (T.leaves && traits(nb).leaves && leafHidden(c, x, y, z, F.n)) continue;
    int tile = faces[f], rot = 0;
    if (T.hasFront && f != 2 && f != 3) tile = f == frontFace ? faces[4] : faces[0];
    if (dcHalf >= 0) {
      static const int OPP[6] = {1, 0, 3, 2, 5, 4};
      if (f == frontFace) tile = DC->front[dcHalf];
      else if (f == OPP[frontFace]) tile = DC->back[dcHalf];
      else if (f == 2) tile = DC->top[dcHalf][meta & 3];
    }
    if (axis) {
      tile = (f == AXIS_END[axis][0] || f == AXIS_END[axis][1]) ? faces[2] : faces[0];
      rot = (axis == 1 && f >= 2) || (axis == 2 && f <= 1) ? 1 : 0;
    }
    if (T.f6) {
      if (f == D6_FACE[dir6]) tile = dir6 < 2 ? T.f6t[0] : T.f6t[1];
      else if (f == D6_FACE[OPP6[dir6]]) tile = (meta & 8) ? T.f6t[3] : T.f6t[2];
      else { tile = !T.sideAll && dir6 >= 2 && (f == 2 || f == 3) ? T.f6t[4] : T.f6t[5]; rot = F6_ROT[dir6][f]; }
    }
    // (a grassy block's side against a path shows its grass side, the green edge over the path, as asked: it used to be
    // turned to dirt there)
    if (const TileVariants* TV = tileVariants(tile)) {   // the pack's random looks of this picture: one per block, by where it is
      u32 h = (u32)(x + c.wx0) * 73856093u ^ (u32)(y + c.wy0) * 19349663u ^ (u32)(z + c.wz0) * 83492791u;
      h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
      const u32 r = h % TV->total;
      for (size_t k = 0; k < TV->tiles.size(); k++) if (r < TV->cum[k]) { tile = TV->tiles[k]; break; }
    }
    FaceCorners fc; faceCorners(c, x, y, z, f, fc);
    const bool wet = R.tLiquid[nb] == 1 && !(mat & Mat::Liquid);   // under water (or a wall of the pool): the light through it plays on it
    u32 tints[4];
    for (int k = 0; k < 4; k++) tints[k] = T.tint ? c.cornerTint((float)(x + F.c[k][0]), (float)(z + F.c[k][2]), tintKind) : 0xFFFFFF;
    bool uniform = rot == 0 && sway == 0;
    for (int k = 1; k < 4 && uniform; k++) uniform = fc.aoi[k] == fc.aoi[0] && fc.sky[k] == fc.sky[0] && fc.bl[k] == fc.bl[0] && fc.lit[k] == fc.lit[0] && tints[k] == tints[0];
    if (gm && uniform) {
      FaceKey key;
      // Same AO on every corner (the uniform test above). Face shade times that AO, so a wall is not as bright as a top.
      // The RGB word is what stops two colours merging.
      u8 sk = (u8)std::lround(fc.sky[0] * 17), bl = (u8)std::lround(fc.bl[0] * 17);
      u8 sh = (u8)std::lround(FACES[f].shade * AO_CURVE[fc.aoi[0]] * 255.f);
      key.a = (u64)(tile & 0xFFFF) | (u64)sk << 16 | (u64)bl << 24 | (u64)sh << 32 | (u64)mat << 40 | (u64)(wet ? 1 : 0) << 48 | (u64)1 << 63;
      key.b = tints[0] | (T.tint ? (u32)(tintKind + 1) << 24 : 0u);   // the colour (one climate merges) and which tint
      key.lit = fc.lit[0];
      int pos[3] = {x, y, z};
      int s = pos[FAXIS[f]], a = pos[FA[f]], b = pos[FB[f]];
      gm->m[f][s][b][a] = key; gm->pass[f][s][b][a] = (u8)pass; gm->any[f] = true;
      continue;
    }
    MV v[4];
    for (int k = 0; k < 4; k++) {
      vec3 p(x + F.c[k][0], y + F.c[k][1], z + F.c[k][2]);
      vec2 uv = rot == 0 ? faceUV(f, p) : vec2(FACE_UV[(k + rot) & 3][0], FACE_UV[(k + rot) & 3][1]);
      v[k] = {p, uv, fc.sky[k], fc.bl[k], FACES[f].shade * fc.ao[k], sway, fc.lit[k]};
    }
    // faceUV is in block units (a top at x=5 is 5..6). The game repeats that with fract()
    // in the fragment shader. A pack samples the coordinate directly, and clamping it to
    // 0..1 pinned every other face to one texel. This quad is one block, so shift it down
    // into 0..1. The high corner stays at 1; fract() on the vertex would have turned it into 0.
    {
      vec2 lo = v[0].uv, hi = v[0].uv;
      for (int k = 1; k < 4; k++) { lo = glm::min(lo, v[k].uv); hi = glm::max(hi, v[k].uv); }
      if (lo.x < -0.001f || lo.y < -0.001f || hi.x > 1.001f || hi.y > 1.001f) {
        vec2 base(std::floor(lo.x + 1e-4f), std::floor(lo.y + 1e-4f));
        for (int k = 0; k < 4; k++) v[k].uv -= base;
      }
    }
    c.tint = tints[0]; c.tintKind = T.tint ? (u8)(tintKind + 1) : 0; c.wet = wet;
    // per-corner tints: emit with each vertex's own colour
    if (T.tint) {
      bool flip = fc.aoi[0] + fc.aoi[2] < fc.aoi[1] + fc.aoi[3];
      int order[4] = {0, 1, 2, 3}; if (flip) { order[0] = 1; order[1] = 2; order[2] = 3; order[3] = 0; }
      for (int k = 0; k < 4; k++) { c.tint = tints[order[k]]; c.put(dst, v[order[k]], tile, f, mat); }
    } else c.quad(dst, v, tile, f, mat, fc.aoi[0] + fc.aoi[2] < fc.aoi[1] + fc.aoi[3]);
    c.tint = 0xFFFFFF; c.tintKind = 0; c.wet = false;
  }
}

void flushGreedy(MeshCtx& c, GreedyMasks& gm) {
  std::vector<ChunkVertex>* passes[3] = {&c.out.opaque, &c.out.cutout, &c.out.trans};
  for (int f = 0; f < 6; f++) {
    if (!gm.any[f]) continue;
    const FaceDef& F = FACES[f];
    for (int s = 0; s < 16; s++) {
      auto& M = gm.m[f][s];
      for (int b = 0; b < 16; b++) for (int a = 0; a < 16;) {
        FaceKey k = M[b][a];
        if (!(k.a >> 63)) { a++; continue; }
        int w = 1; while (a + w < 16 && M[b][a + w] == k) w++;
        int h = 1;
        for (; b + h < 16; h++) { bool ok = true; for (int i = 0; i < w && ok; i++) ok = M[b + h][a + i] == k; if (!ok) break; }
        for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) M[b + j][a + i] = FaceKey();
        int tile = (int)(k.a & 0xFFFF);
        float sk = ((k.a >> 16) & 255) / 17.f, bl = ((k.a >> 24) & 255) / 17.f, sh = ((k.a >> 32) & 255) / 255.f;
        u8 mat = (u8)((k.a >> 40) & 255);
        vec3 lo, hi;
        lo[FAXIS[f]] = (float)s; hi[FAXIS[f]] = (float)s + 1;
        lo[FA[f]] = (float)a; hi[FA[f]] = (float)(a + w);
        lo[FB[f]] = (float)b; hi[FB[f]] = (float)(b + h);
        MV v[4];
        for (int q = 0; q < 4; q++) {
          vec3 p(F.c[q][0] ? hi.x : lo.x, F.c[q][1] ? hi.y : lo.y, F.c[q][2] ? hi.z : lo.z);
          v[q] = {p, faceUV(f, p), sk, bl, sh, 0, k.lit};
        }
        c.tint = k.b & 0xFFFFFF; c.tintKind = (u8)((k.b >> 24) & 31); c.wet = (k.a >> 48) & 1;
        c.quad(*passes[gm.pass[f][s][b][a]], v, tile, f, mat);
        c.tint = 0xFFFFFF; c.tintKind = 0; c.wet = false;
        a += w;
      }
    }
  }
}

// ---------------------------------------------------------------- liquids
float liquidHeight(const Registry& R, BlockId id, u8 meta) {
  if (R.tPortal[id]) return 1;
  int lvl = meta & 7;
  if (meta & 8) return 0.9f;
  return std::max(0.12f, 0.875f - lvl * 0.105f);
}
float liqH(const MeshCtx& c, int x, int y, int z, BlockId id, bool water) {
  BlockId b = c.at(x, y, z);
  if (water ? !c.water(x, y, z) : b != id) return -1;
  if (!c.R.tLiquid[b]) {
    u8 cv = c.carveAt(x, y, z);
    if (c.R.tOpaque[b] && cv) {
      int best = -1;
      for (int m = 0; m < 8; m++) if ((cv >> m) & 1) best = std::max(best, (m >> 1) & 1);   // highest empty octant
      if (best < 0) return 0.875f;
      float h = (best + 1) * 0.5f;
      if (h >= 1.f) {
        BlockId up = c.at(x, y + 1, z);
        bool upW = c.R.tLiquid[up] == 1 || ((c.metaAt(x, y + 1, z) & WLOG) && (c.R.tWlog[up] || (c.R.tOpaque[up] && c.carveAt(x, y + 1, z))));
        if (!upW) h = 0.875f;   // the surface stops just under the next cell, same as a source
      }
      return h;
    }
    return 0.875f;   // a waterlogged block holds a full source
  }
  return liquidHeight(c.R, b, c.metaAt(x, y, z));
}
float cornerH(const MeshCtx& c, int x, int y, int z, BlockId id, bool water, int dx, int dz) {
  float tot = 0, wsum = 0;
  for (int k = 0; k < 4; k++) {
    int cx = x + dx - 1 + (k & 1), cz = z + dz - 1 + (k >> 1);
    float h = liqH(c, cx, y, cz, id, water);
    if (h >= 0) {
      if (liqH(c, cx, y + 1, cz, id, water) >= 0) return 1;
      if (h >= 0.8f) { tot += h * 10; wsum += 10; } else { tot += h; wsum += 1; }
    } else if (!c.R.tSolid[c.at(cx, y, cz)]) wsum += 1;
  }
  return wsum ? tot / wsum : 0.875f;
}
bool flatPool(const MeshCtx& c, int x, int y, int z, BlockId id, bool water) {
  static const int NB8[8][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}, {-1, -1}, {1, -1}, {-1, 1}, {1, 1}};
  for (auto& o : NB8) {
    int nx = x + o[0], nz = z + o[1]; BlockId b = c.at(nx, y, nz);
    if (water ? !c.water(nx, y, nz) : b != id) return false;
    if (c.R.tLiquid[b] && (c.metaAt(nx, y, nz) & 15) != 0) return false;
    if (water ? c.water(nx, y + 1, nz) : c.at(nx, y + 1, nz) == id) return false;
  }
  return true;
}
int waterOpen(const MeshCtx& c, int x, int y, int z, int cx, int cz) {
  int tot = 0;
  for (int dz = cz - 1; dz <= cz; dz++) for (int dx = cx - 1; dx <= cx; dx++) {
    int px = x + dx, pz = z + dz, py = y;
    if (!c.water(px, py, pz)) continue;
    int d = 1;
    while (d < 12 && py - 1 >= MeshInput::Y0 && c.water(px, py - 1, pz)) { d++; py--; }
    tot += d;
  }
  return std::min(15, (int)std::lround(tot / 4.0 * 1.25));
}
// how much shore there is at a corner of the water's surface (foam)
float shoreAt(const MeshCtx& c, int x, int y, int z, int cx, int cz) {
  int n = 0;
  for (int dz = cz - 1; dz <= cz; dz++) for (int dx = cx - 1; dx <= cx; dx++) {
    int px = x + dx, pz = z + dz; BlockId b = c.at(px, y, pz);
    if (!c.water(px, y, pz) && (c.R.tSolid[b] || c.R.tOpaque[b])) n++;
  }
  return std::min(1.f, n * 0.5f);
}
// A Smooth world: the land's top in the column (x, z), over the floor of row y (-0.5 .. 1.5: from the middle of the row
// under to the middle of the row over; a lake's bed under a cell of water, a bank's top beside it)
// what grows out of whatever surface it's on, a wall or a slope as much as a floor (placeAfter): 2 a flat vine panel on its
// wall (vines, glow lichen), 1 a plant (crystals, vines that stand, coral fans, lichen), 0 anything else
static int surfaceGrower(BlockId id) {
  static const std::vector<u8> kind = [] {
    const Registry& R = reg(); std::vector<u8> v(R.blocks.size(), 0);
    for (size_t i = 0; i < v.size(); i++) {
      const BlockId b = (BlockId)i; const std::string& k = R.block(b).key;
      if (R.tShape[b] == ShapeKind::Ladder && (k == "vine" || k == "glow_lichen")) { v[i] = 2; continue; }
      if (R.tRender[b] != (u8)Render::Cross || bhas(b, BF::Hangs)) continue;
      for (const char* s : {"crystal_cluster", "crystal_shard", "_growth", "_bud", "amethyst_cluster", "coral_fan", "lichen", "blue_vine", "twisting_vines"})
        if (k.find(s) != std::string::npos) { v[i] = 1; break; }
    }
    return v;
  }();
  return id < kind.size() ? kind[id] : 0;
}
static float landColTop(const MeshCtx& c, int x, int y, int z) {
  auto D = [&](int ay) { return c.inside(ay) ? c.in.dens[MeshInput::idx(x, ay, z)] : LAND_OPEN; };
  auto cross = [](i8 in, i8 out) { const float fa = std::clamp(landDecode(in), -1.f, 1.f), fb = std::clamp(landDecode(out), -1.f, 1.f); return fa / (fa - fb); };
  const i8 a = D(y), up = D(y + 1);
  if (a == LAND_CUBE) return up == LAND_CUBE || landInside(up) ? 1.5f : 1.f;
  if (landInside(a)) return up == LAND_CUBE || landInside(up) ? 1.5f : 0.5f + cross(a, up);
  const i8 dn = D(y - 1);
  return dn == LAND_CUBE ? 0.f : landInside(dn) ? -0.5f + cross(dn, a) : -0.5f;
}
// the land's top at a corner of the cells (section coordinates) in row y: between the four columns round it
static float landCornerTop(const MeshCtx& c, int y, int cx, int cz) {
  float t = 0;
  for (int dz = -1; dz <= 0; dz++) for (int dx = -1; dx <= 0; dx++) t += landColTop(c, cx + dx, y, cz + dz) * 0.25f;
  return t;
}
// A Smooth world's foam at a corner of the water's surface (the corner in section coordinates; level: the water's height
// in row y): along the waterline, where the land at the corner comes up to the surface — full there, none where it lies
// 0.2 of a block deep. (Counting the solid cells beside it, as the cube world does, whitened all the water laid over a
// gentle shore, and drew a line of foam out at the cells' edges; so did going by the highest land round the corner: a
// pond brim-full between level banks was white from edge to edge.)
static float smoothShoreFoam(const MeshCtx& c, int y, float level, int cx, int cz) {
  return std::clamp(1.f - (level - landCornerTop(c, y, cx, cz)) / 0.2f, 0.f, 1.f);
}

// A Smooth world: how far under the floor of row y the land's top is in column (x, z), down to two rows; 0 when it is at or
// over the floor, or there's nothing that near under it (a real drop: the liquid falls into it, its own cells draw that)
static float landDropBeyond(const MeshCtx& c, int x, int y, int z) {
  if (x < -1 || x > 16 || z < -1 || z > 16) return 0;
  for (int k = 1; k <= 2; k++) {
    if (!c.inside(y - k)) return 0;
    const i8 a = c.in.dens[MeshInput::idx(x, y - k, z)], up = c.inside(y - k + 1) ? c.in.dens[MeshInput::idx(x, y - k + 1, z)] : LAND_OPEN;
    const BlockId b = c.at(x, y - k, z);
    if (a == LAND_CUBE || (c.R.tOpaque[b] && !landInside(a))) return (float)(k - 1);   // (a cube's or a block's top)
    if (landInside(a)) {
      const float fa = std::clamp(landDecode(a), -1.f, 1.f), fb = up == LAND_CUBE || landInside(up) ? -fa : std::clamp(landDecode(up), -1.f, 1.f);
      return std::max(0.f, (float)k - 0.5f - fa / (fa - fb));   // (its top: the middle of the cell, and on to where it crosses)
    }
    if (c.R.tLiquid[b]) return std::max(0.f, (float)k - 1);   // (it has run on down there: onto that)
  }
  return 0;
}

void emitLiquid(MeshCtx& c, std::vector<ChunkVertex>& dst, BlockId id, int x, int y, int z, u8 meta) {
  const Registry& R = c.R;
  bool water = R.tLiquid[id] == 1;
  bool isPortal = R.tPortal[id];
  int stillT = R.block(id).faces[0], flowT = stillT;
  if (water) { int t = R.tile("water_flow"); if (t >= 0) flowT = t; }
  else if (R.tLiquid[id] == 2) { int t = R.tile("lava_flow"); if (t >= 0) flowT = t; }
  BlockId above = c.at(x, y + 1, z);
  bool full = isPortal || (water ? c.water(x, y + 1, z) : above == id);
  float ch[4];
  if (full) ch[0] = ch[1] = ch[2] = ch[3] = 1;
  else if ((meta & 15) == 0 && flatPool(c, x, y, z, id, water)) ch[0] = ch[1] = ch[2] = ch[3] = 0.875f;
  else for (int k = 0; k < 4; k++) ch[k] = cornerH(c, x, y, z, id, water, k & 1, k >> 1);
  // a layer on the land (liquidLayer): its surface over the land at each corner, thicker the nearer its source; its sides
  // from the land up. A corner it shares with a pool or a fall keeps their surface's height (no crack between them)
  const bool layer = !full && liquidLayer(c.in, x, y, z);
  float floorH[4] = {0, 0, 0, 0};
  if (layer) for (int k = 0; k < 4; k++) {
    const int dx = k & 1, dz = k >> 1;
    const float land = landCornerTop(c, y, x + dx, z + dz);
    bool shared = false;
    for (int j = 0; j < 4 && !shared; j++) {
      const int ax = x + dx - 1 + (j & 1), az = z + dz - 1 + (j >> 1);
      if (ax < -1 || ax > 16 || az < -1 || az > 16) continue;
      const BlockId b = c.at(ax, y, az);
      shared = (water ? R.tLiquid[b] == 1 : b == id) && !liquidLayer(c.in, ax, y, az);
    }
    floorH[k] = std::min(land, ch[k] - 0.02f);
    if (!shared) { ch[k] = land + 0.06f + ch[k] * 0.22f; floorH[k] = std::min(land, ch[k] - 0.02f); }
  }
  // which way it runs: from the high corners to the low ones
  float fx = (ch[0] + ch[2]) - (ch[1] + ch[3]), fz = (ch[0] + ch[1]) - (ch[2] + ch[3]);
  bool runs = !full && !isPortal && (std::fabs(fx) + std::fabs(fz) > 0.03f);
  float cosA = 1, sinA = 0, scl = 1;
  if (runs) {
    float a = std::round(std::atan2(fx, fz) / (PI / 4)) * (PI / 4);
    cosA = std::round(std::cos(a) * 1e6f) / 1e6f; sinA = std::round(std::sin(a) * 1e6f) / 1e6f;
    scl = std::fabs(cosA) > 0.01f && std::fabs(sinA) > 0.01f ? 0.7071f : 1;
  }
  bool falling = water && (meta & 8);
  u8 base = Mat::NoRelief | (isPortal ? Mat::Translucent : R.tLiquid[id] == 2 ? (Mat::Liquid | Mat::Lava) : (Mat::Liquid | Mat::Translucent));
  if (water) { c.tint = c.cornerTint((float)x + 1, (float)z + 1, 2); c.tintKind = Tint::Water; c.extraMat = Mat::TintAll; }
  for (int f = 0; f < 6; f++) {
    const FaceDef& F = FACES[f];
    int ox = x + F.n[0], oy = y + F.n[1], oz = z + F.n[2];
    BlockId nb = c.at(ox, oy, oz);
    bool carvedNb = R.tOpaque[nb] && c.carveAt(ox, oy, oz);   // a notch is not a full water neighbour: still draw this side
    if (nb == id && !water) continue;
    if (water && c.water(ox, oy, oz) && !carvedNb) continue;
    if (R.tOpaque[nb] && !carvedNb && !(f == 2 && !full)) continue;
    if (!isPortal && R.tLiquid[nb] && f != 2) continue;
    int sx = R.tOpaque[nb] ? x : ox, sy = R.tOpaque[nb] ? y : oy, sz = R.tOpaque[nb] ? z : oz;
    LightRgb L = biasedRgb(c, sx, sy, sz, F.n[0], F.n[1], F.n[2]);
    u8 em[3]; blockLightRgb(id, R.tLight[id], em);
    for (int i = 0; i < 3; i++) if (em[i] > L.b[i]) L.b[i] = em[i];
    const u32 lit = markRgbLit(packRgbLight(L));
    float sk = (float)(max3u(L.s[0], L.s[1], L.s[2]) >> 4), bl = (float)(max3u(L.b[0], L.b[1], L.b[2]) >> 4);
    bool top = f == 2, side = f != 2 && f != 3;
    // A Smooth world: a still pool's or a fall's side over land lower than its floor (a spring on a slope, a pool's
    // downhill edge) goes on down to that land, so it pours over its edge onto the ground below; it had stood out over
    // the slope like a sheet hung in the air. (A layer on the land has its sides from the land up already)
    const float drop = c.in.smooth && side && !layer && !R.tLiquid[nb] && !R.tOpaque[nb] ? landDropBeyond(c, ox, y, oz) : 0.f;
    // A still source beside ice (the ice is clear) must not wear the downward-flow picture.
    bool calm = (meta & 15) == 0;
    int tile = isPortal ? stillT : top ? (runs ? flowT : stillT) : side ? (calm ? stillT : flowT) : stillT;
    u8 mat = base | (((top && runs) || (side && falling)) ? Mat::Flowing : 0);
    MV v[4];
    for (int k = 0; k < 4; k++) {
      const int* cc = F.c[k]; const int* t = FACE_UV[k];
      float hc = cc[1] ? ch[cc[0] + cc[2] * 2] : layer ? floorH[cc[0] + cc[2] * 2] : -drop;
      u8 sway = water && cc[1] && hc < 1 ? (u8)(32 + waterOpen(c, x, y, z, cc[0], cc[2])) : 0;
      float u, vv;
      if (top) {
        // turn the picture so its ripples run downstream
        float ox2 = cc[0] - 0.5f, oz2 = cc[2] - 0.5f;
        u = (cosA * ox2 - sinA * oz2) * scl + 0.5f; vv = (sinA * ox2 + cosA * oz2) * scl + 0.5f;
      } else if (side) { u = (float)t[0]; vv = cc[1] ? std::clamp(1 - hc, 0.f, 1.f) : 1.f; }   // (a layer's corners can lie under its floor)
      else { u = (float)t[0]; vv = (float)t[1]; }
      float shade = top && water && !isPortal ? (c.in.smooth ? smoothShoreFoam(c, y, hc, x + cc[0], z + cc[2]) : shoreAt(c, x, y, z, cc[0], cc[2])) : 1.f;
      v[k] = {vec3(x + cc[0], y + hc, z + cc[2]), vec2(u, vv), sk, bl, shade, sway, lit};
    }
    c.quad(dst, v, tile, f, mat);
    // visible from below / inside. A Smooth world's water where it stops in the air (a pool's edge over a drop, a stream's
    // end): its sides and underside too, or the water's edge vanished for someone who went under
    if (top || isPortal || (c.in.smooth && water && !R.tOpaque[nb])) { MV r[4] = {v[1], v[0], v[3], v[2]}; c.quad(dst, r, tile, f, mat); }
  }
  c.tint = 0xFFFFFF; c.tintKind = 0; c.extraMat = 0;
}

// A Smooth world's shore: land beside the water can lie under its surface inside its own cell, so the water's surface is laid
// over the land cell too; the land rising out of it, under the depth test, is the shoreline. The land cell's own section lays
// it (once, however many sections' water touch it): over land touching surface water at a side or a corner. Its corners at
// the water are the water's; a corner with no water at it stays level where the land there is up out of the water (the land
// hides it: the waterline is where they cross), and goes down into the land where the land there is still under the water's
// level, so the water ends in the ground at a waterline. (Left level it ended in the air at the cell's edge: over flat
// ground just under the water's level, a straight edge of water and foam hanging over the grass.)
void emitShoreSheet(MeshCtx& c, std::vector<ChunkVertex>& dst, int x, int y, int z) {
  const Registry& R = c.R;
  if (c.water(x, y + 1, z)) return;   // (under the water: its own cells draw it)
  auto surfaceWater = [&](int ax, int az) {
    if (ax < -1 || ax > 16 || az < -1 || az > 16) return false;
    return R.tLiquid[c.at(ax, y, az)] == 1 && !c.water(ax, y + 1, az);
  };
  auto levelOf = [&](int ax, int az) {   // the water's surface in its cell (still: a pool's)
    const BlockId id = c.at(ax, y, az); const u8 m = c.metaAt(ax, y, az);
    if ((m & 15) == 0 && flatPool(c, ax, y, az, id, true)) return 0.875f;
    float s = 0; for (int k = 0; k < 4; k++) s += cornerH(c, ax, y, az, id, true, k & 1, k >> 1);
    return s / 4;
  };
  // the water's surface carries on, flat, over the land cell beside it (banked: the land beside water fills its cell,
  // gatherMeshInput); the land, drawn before it, hides it where it rises out: the shore is where the land meets a flat
  // surface, as real water's is. Only its far corners, away from the water, go down into the land, so it ends inside the
  // land. (Further cells in can't be seen the same from both sides of a section's edge: one cell of the next is all the
  // mesher has)
  BlockId wid = 0; float level = -1;
  for (int dz = -1; dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++) {
    if ((!dx && !dz) || !surfaceWater(x + dx, z + dz)) continue;
    const float l = levelOf(x + dx, z + dz);
    if (l > level) { level = l; wid = c.at(x + dx, y, z + dz); }
  }
  if (!wid) return;
  const int tile = R.block(wid).faces[0];
  const u8 mat = Mat::NoRelief | Mat::Liquid | Mat::Translucent;
  c.tint = c.cornerTint((float)x + 1, (float)z + 1, 2); c.tintKind = Tint::Water; c.extraMat = Mat::TintAll;
  const LightRgb L = biasedRgb(c, x, y + 1, z, 0, 1, 0);
  const u32 lit = markRgbLit(packRgbLight(L));
  const float sk = (float)(max3u(L.s[0], L.s[1], L.s[2]) >> 4), bl = (float)(max3u(L.b[0], L.b[1], L.b[2]) >> 4);
  const FaceDef& F = FACES[2];
  MV v[4];
  for (int k = 0; k < 4; k++) {
    const int* cc = F.c[k]; const int cx = x + cc[0], cz = z + cc[2];
    bool atWater = false;
    for (int dz = -1; dz <= 0; dz++) for (int dx = -1; dx <= 0; dx++) atWater = atWater || surfaceWater(cx + dx, cz + dz);
    const float h = atWater ? level : std::min(level, landCornerTop(c, y, cx, cz) - 0.08f);
    const float foam = smoothShoreFoam(c, y, level, cx, cz);   // (foam along the waterline only)
    v[k] = {vec3(cx, y + h, cz), vec2((float)cc[0], (float)cc[2]), sk, bl, foam, (u8)(atWater ? 32 : 0), lit};
  }
  c.quad(dst, v, tile, 2, mat);
  MV r[4] = {v[1], v[0], v[3], v[2]}; c.quad(dst, r, tile, 2, mat);
  c.tint = 0xFFFFFF; c.tintKind = 0; c.extraMat = 0;
}

// ---------------------------------------------------------------- torches
// a pack's block model (assets/pack_models.h) at a block: its boxes, each turned by its own rotation, the whole turned a
// quarter `quarters` times about the block's middle (a wall torch to its wall), placed at `at` (the block's corner, plus
// any shift), with the light given
static void emitPackModel(MeshCtx& c, std::vector<ChunkVertex>& dst, const PackModel& M, vec3 at, int quarters, float sk, float bl, u32 lit, u8 mat) {
  const float P = 1 / 16.f;
  auto turn = [&](vec3 p) {   // (the model's y rotation: clockwise seen from above, about 8,8)
    for (int q = 0; q < (quarters & 3); q++) { const float dx = p.x - 8, dz = p.z - 8; p.x = 8 - dz; p.z = 8 + dx; }
    return p;
  };
  for (const PackModelBox& b : M.boxes) {
    const vec3 a = b.from, z = b.to;
    auto rot = [&](vec3 p) { return packBoxTurned(b) ? packBoxTurn(b, p) : p; };
    auto W = [&](float px, float py, float pz) { return at + turn(rot(vec3(px, py, pz))) * P; };
    // corners seen from outside: bottom-left, bottom-right, top-right, top-left
    const vec3 F[6][4] = {
      {W(z.x, a.y, a.z), W(a.x, a.y, a.z), W(a.x, z.y, a.z), W(z.x, z.y, a.z)},   // north
      {W(a.x, a.y, z.z), W(z.x, a.y, z.z), W(z.x, z.y, z.z), W(a.x, z.y, z.z)},   // south
      {W(a.x, a.y, a.z), W(a.x, a.y, z.z), W(a.x, z.y, z.z), W(a.x, z.y, a.z)},   // west
      {W(z.x, a.y, z.z), W(z.x, a.y, a.z), W(z.x, z.y, a.z), W(z.x, z.y, z.z)},   // east
      {W(a.x, z.y, z.z), W(z.x, z.y, z.z), W(z.x, z.y, a.z), W(a.x, z.y, a.z)},   // up
      {W(a.x, a.y, a.z), W(z.x, a.y, a.z), W(z.x, a.y, z.z), W(a.x, a.y, z.z)}};  // down
    static const float SHADE[6] = {0.8f, 0.8f, 0.6f, 0.6f, 1.f, 0.5f};
    for (int f = 0; f < 6; f++) {
      const PackModelFace& fc = b.face[f];
      if (fc.tile < 0) continue;
      const float u0 = fc.uv.x / 16, v0 = fc.uv.y / 16, u1 = fc.uv.z / 16, v1 = fc.uv.w / 16;
      const float sh = b.shade ? SHADE[f] : 1.f;
      const vec2 uv[4] = {{u0, v1}, {u1, v1}, {u1, v0}, {u0, v0}};
      const int r = ((fc.rot / 90) % 4 + 4) % 4;   // (the picture turned on the face: each corner takes the next one's)
      MV v[4] = {{F[f][0], uv[(0 + r) & 3], sk, bl, sh, 0, lit}, {F[f][1], uv[(1 + r) & 3], sk, bl, sh, 0, lit}, {F[f][2], uv[(2 + r) & 3], sk, bl, sh, 0, lit}, {F[f][3], uv[(3 + r) & 3], sk, bl, sh, 0, lit}};
      c.quad(dst, v, fc.tile, NORMAL_NONE, mat);
    }
  }
}

void emitTorch(MeshCtx& c, std::vector<ChunkVertex>& dst, BlockId id, int x, int y, int z, u8 meta) {
  {   // the pack's own torch model (a stick with its iron grip, tray and cage, the flame crossed in it): placed, or on its wall
    const std::string& key = c.R.block(id).key;
    const int m = meta & 7;
    std::string name = key == "old_torch" ? "torch" : key;
    if (key == "redstone_torch_off") name = m ? "redstone_wall_torch_off" : "redstone_torch_off";
    else if (m) { const size_t t = name.rfind("torch"); if (t != std::string::npos) name = name.substr(0, t) + "wall_torch"; }
    if (const PackModel* PM = packModel(name)) {
      MeshShapeNb nb(c, x, y, z);
      SeatShift sh = seatShiftOf(id, (u8)meta, c.carveAt(x, y, z), nb);
      vec3 at((float)x, (float)y, (float)z);
      if (sh.micro) at += vec3(sh.x, sh.y, sh.z) / 16.f;
      else if (!m) at.y += sinkOffset(id, nb) / 16.f;
      if (m) {   // onto a face that stands back: a vertical slab, a carved column, a fence post
        const float back = torchSetBack((u8)m, nb);
        const float wx = m == 1 ? 1.f : m == 2 ? -1.f : 0.f, wz = m == 3 ? 1.f : m == 4 ? -1.f : 0.f;
        at -= vec3(wx, 0, wz) * back;
      }
      // the wall model leans out from a wall on its west (facing east): meta 1 east, 2 west, 3 south, 4 north
      static const int Q[5] = {0, 0, 2, 1, 3};
      LightRgb L = rgbAt(c, x, y, z);
      { u8 em[3]; blockLightRgb(id, c.R.metaLight(id, meta), em); for (int i = 0; i < 3; i++) if (em[i] > L.b[i]) L.b[i] = em[i]; }
      const u32 lit = markRgbLit(packRgbLight(L));
      emitPackModel(c, dst, *PM, at, Q[m <= 4 ? m : 0], (float)(max3u(L.s[0], L.s[1], L.s[2]) >> 4), (float)(max3u(L.b[0], L.b[1], L.b[2]) >> 4), lit, Mat::Cutout | Mat::NoRelief);
      return;
    }
  }
  int tile = c.R.block(id).faces[0];
  const float P = 1 / 16.f, hgt = 10 * P, w = P, LEAN = 0.4f;
  int m = meta & 7;
  float wx = 0, wz = 0;
  if (m == 1) wx = 1; else if (m == 2) wx = -1; else if (m == 3) wz = 1; else if (m == 4) wz = -1;
  MeshShapeNb nb(c, x, y, z);
  SeatShift sh = seatShiftOf(id, (u8)meta, c.carveAt(x, y, z), nb);
  float bx = x + 0.5f, by = (float)y, bz = z + 0.5f;
  if (m) {
    float back = torchSetBack((u8)m, nb);   // a clean slab, an inset corner, or a post
    bx = x + 0.5f - wx * (0.5f + back - 1.6f * P); bz = z + 0.5f - wz * (0.5f + back - 1.6f * P); by = y + 3.5f * P;
  } else if (!sh.micro) by += sinkOffset(id, nb) / 16.f;
  if (sh.micro) { bx += sh.x * P; by += sh.y * P; bz += sh.z * P; }
  float ca = std::cos(m ? LEAN : 0.f), sa = std::sin(m ? LEAN : 0.f);
  auto V = [&](float lx, float ly, float lz) { return vec3(bx + lx + wx * ly * sa, by + ly * ca, bz + lz + wz * ly * sa); };
  LightRgb L = rgbAt(c, x, y, z);
  { u8 em[3]; blockLightRgb(id, c.R.metaLight(id, meta), em); for (int i = 0; i < 3; i++) if (em[i] > L.b[i]) L.b[i] = em[i]; }
  const u32 lit = markRgbLit(packRgbLight(L));
  float sk = (float)(max3u(L.s[0], L.s[1], L.s[2]) >> 4), bl = (float)(max3u(L.b[0], L.b[1], L.b[2]) >> 4);
  float u0 = 7 / 16.f, u1 = 9 / 16.f, v0 = 6 / 16.f, v1 = 1;
  vec3 C[8] = {V(-w, 0, -w), V(w, 0, -w), V(w, 0, w), V(-w, 0, w), V(-w, hgt, -w), V(w, hgt, -w), V(w, hgt, w), V(-w, hgt, w)};
  u8 mat = Mat::Cutout | Mat::NoRelief;
  auto q = [&](int a, int b, int cc, int d, float ua, float ub, float va, float vb, float sh) {
    MV v[4] = {{C[a], {ua, vb}, sk, bl, sh, 0, lit}, {C[b], {ub, vb}, sk, bl, sh, 0, lit}, {C[cc], {ub, va}, sk, bl, sh, 0, lit}, {C[d], {ua, va}, sk, bl, sh, 0, lit}};
    c.quad(dst, v, tile, NORMAL_NONE, mat);
  };
  q(2, 1, 5, 6, u0, u1, v0, v1, 220 / 255.f);
  q(0, 3, 7, 4, u0, u1, v0, v1, 220 / 255.f);
  q(3, 2, 6, 7, u0, u1, v0, v1, 200 / 255.f);
  q(1, 0, 4, 5, u0, u1, v0, v1, 200 / 255.f);
  q(7, 6, 5, 4, u0, u1, 6 / 16.f, 8 / 16.f, 1.f);
  q(0, 1, 2, 3, u0, u1, 14 / 16.f, 1.f, 160 / 255.f);
}

// Water standing in the empty octants of a chiseled block. A lower notch is the bottom half;
// an upper notch stops at 0.875 unless water continues in the cell above.
void emitNotchWater(MeshCtx& c, std::vector<ChunkVertex>& dst, int x, int y, int z) {
  u8 cv = c.carveAt(x, y, z);
  BlockId wid = c.R.blockId("water");
  if (!wid || !cv) return;
  int tile = c.R.block(wid).faces[0];
  BlockId up = c.at(x, y + 1, z);
  bool above = c.R.tLiquid[up] == 1 || ((c.metaAt(x, y + 1, z) & WLOG) && (c.R.tWlog[up] || (c.R.tOpaque[up] && c.carveAt(x, y + 1, z))));
  auto empty = [&](int hx, int hy, int hz) { return ((cv >> ((hx << 2) | (hy << 1) | hz)) & 1) != 0; };
  c.tint = c.cornerTint((float)x + 1, (float)z + 1, 2);
  c.tintKind = Tint::Water;
  c.extraMat = Mat::TintAll;
  u8 mat = (u8)(Mat::NoRelief | Mat::Liquid | Mat::Translucent);
  LightRgb L = rgbAt(c, x, y, z);
  const u32 lit = markRgbLit(packRgbLight(L));
  float sk = (float)(max3u(L.s[0], L.s[1], L.s[2]) >> 4), bl = (float)(max3u(L.b[0], L.b[1], L.b[2]) >> 4);
  auto quad = [&](int f, vec3 a, vec3 b, vec3 cc, vec3 d, bool top) {
    MV v[4] = {{a, {0, 1}, sk, bl, 1, 0, lit}, {b, {1, 1}, sk, bl, 1, 0, lit}, {cc, {1, 0}, sk, bl, 1, 0, lit}, {d, {0, 0}, sk, bl, 1, 0, lit}};
    c.quad(dst, v, tile, f, mat);
    if (top) { MV r[4] = {v[1], v[0], v[3], v[2]}; c.quad(dst, r, tile, f, mat); }
  };
  for (int m = 0; m < 8; m++) {
    int hx = (m >> 2) & 1, hy = (m >> 1) & 1, hz = m & 1;
    if (!empty(hx, hy, hz)) continue;
    float x0 = x + hx * 0.5f, x1 = x0 + 0.5f, z0 = z + hz * 0.5f, z1 = z0 + 0.5f;
    float y0 = y + hy * 0.5f, y1 = y + (hy ? (above ? 1.f : 0.875f) : 0.5f);
    if (!(hx < 1 && empty(hx + 1, hy, hz))) quad(0, {x1, y0, z1}, {x1, y0, z0}, {x1, y1, z0}, {x1, y1, z1}, false);
    if (!(hx > 0 && empty(hx - 1, hy, hz))) quad(1, {x0, y0, z0}, {x0, y0, z1}, {x0, y1, z1}, {x0, y1, z0}, false);
    if (!(hy < 1 && empty(hx, hy + 1, hz))) quad(2, {x0, y1, z1}, {x1, y1, z1}, {x1, y1, z0}, {x0, y1, z0}, true);
    if (!(hy > 0 && empty(hx, hy - 1, hz))) quad(3, {x0, y0, z0}, {x1, y0, z0}, {x1, y0, z1}, {x0, y0, z1}, false);
    if (!(hz < 1 && empty(hx, hy, hz + 1))) quad(4, {x0, y0, z1}, {x1, y0, z1}, {x1, y1, z1}, {x0, y1, z1}, false);
    if (!(hz > 0 && empty(hx, hy, hz - 1))) quad(5, {x1, y0, z0}, {x0, y0, z0}, {x0, y1, z0}, {x1, y1, z0}, false);
  }
  c.tint = 0xFFFFFF; c.tintKind = 0; c.extraMat = 0;
}
} // namespace
bool emitStationModel(MeshCtx& c, std::vector<ChunkVertex>& dst, BlockId id, int x, int y, int z, u8 meta) { return emitStationModelIn(c, dst, id, x, y, z, meta); }

// ---------------------------------------------------------------- the section (worker threads)
u16 sectionVisibility(const MeshInput& in) {
  // cave culling (the idea of Tommaso Checchi's "advanced cave culling"): flood the section's open cells; each pocket
  // that touches two faces lets one be seen from the other
  const Registry& R = reg();
  static thread_local std::vector<u8> seen; seen.assign(4096, 0);
  static thread_local std::vector<u16> q; q.resize(4096);
  auto open = [&](int x, int y, int z) { const int i = MeshInput::idx(x, y, z); return !R.tOpaque[in.ids[i]] || in.carve[i]; };
  u16 vis = 0;
  for (int c = 0; c < 4096; c++) {
    const int x0 = c & 15, z0 = (c >> 4) & 15, y0 = c >> 8;
    if (seen[c]) continue;
    seen[c] = 1;
    if (!open(x0, y0, z0)) continue;
    int head = 0, tail = 0; u8 faces = 0;
    q[tail++] = (u16)c;
    while (head < tail) {
      const int cc = q[head++], x = cc & 15, z = (cc >> 4) & 15, y = cc >> 8;
      if (x == 15) faces |= 1; if (x == 0) faces |= 2; if (y == 15) faces |= 4; if (y == 0) faces |= 8; if (z == 15) faces |= 16; if (z == 0) faces |= 32;
      const int nx[6] = {x + 1, x - 1, x, x, x, x}, ny[6] = {y, y, y + 1, y - 1, y, y}, nz[6] = {z, z, z, z, z + 1, z - 1};
      for (int d = 0; d < 6; d++) {
        if (nx[d] < 0 || nx[d] > 15 || ny[d] < 0 || ny[d] > 15 || nz[d] < 0 || nz[d] > 15) continue;
        const int n = nx[d] | (nz[d] << 4) | (ny[d] << 8);
        if (seen[n]) continue;
        seen[n] = 1;
        if (open(nx[d], ny[d], nz[d])) q[tail++] = (u16)n;
      }
    }
    for (int a = 0; a < 6; a++) if (faces & (1 << a)) for (int b = a + 1; b < 6; b++) if (faces & (1 << b)) vis |= (u16)(1u << sectionVisPair(a, b));
    if (vis == 0x7FFF) break;
  }
  return vis;
}

void buildSectionMesh(const MeshInput& in, MeshOutput& out, const MesherOptions& opt) {
  out.opaque.clear(); out.cutout.clear(); out.trans.clear(); out.land.clear(); out.fx = MeshFx(); out.detail = opt.detail;
  out.vis = 0x7FFF;
  if (in.empty) return;
  out.vis = sectionVisibility(in);
  double t0 = nowSeconds();
  initF6Rot();
  const Registry& R = reg();
  auto tiles = meshTilesSnapshot();
  const auto ores = oreTables();   // (ores in their rock's colour: render/ore_overlay.h)
  MeshCtx c(in, out, opt, R, tiles.get());
  // the masks are left clean by flushGreedy (every entry it reads it clears), so one per worker will do
  thread_local std::unique_ptr<GreedyMasks> tlMasks;
  GreedyMasks* gm = nullptr;
  if (opt.greedy) { if (!tlMasks) tlMasks = std::make_unique<GreedyMasks>(); gm = tlMasks.get(); for (bool& a : gm->any) a = false; }
  BlockId waterId = R.blockId("water"), endPool = R.blockId("end_portal"), grassBlock = R.blockId("grass_block");
  bool tufts = opt.detail && meshGrassTufts() > 0 && grassBlock;
  // a thing set down off its cell's middle (world/placement.h): what its cell drew is moved, turned and tilted after
  // a Smooth world: how far over (or under) its cell's floor the land's top is in the column (x, z) at row y; NaN if no land
  // runs under that cell
  auto landTop = [&](int x, int y, int z) -> float {
    if (y - 1 < MeshInput::Y0 || x < -1 || x > 16 || z < -1 || z > 16) return NAN;
    const i8 a = in.dens[MeshInput::idx(x, y - 1, z)], b = in.dens[MeshInput::idx(x, y, z)];
    if (!landInside(a) || b <= 0) return NAN;
    const float fa = std::clamp(landDecode(a), -1.f, 1.f), fb = std::clamp(landDecode(b), -1.f, 1.f);
    return -0.5f + fa / (fa - fb);
  };
  // the land's top AS DRAWN under (px, pz) (section blocks) at or below yTop, `depth` down; -INFINITY if none: the surface
  // net's own faces (render/land_mesh.cpp; as sim/land_physics.cpp landDrawnTopBelow finds it). Where the stored distances
  // are rough the drawn top lies a good way off the blend between the columns' middles (landTop)
  auto drawnTop = [&](float px, float pz, float yTop, float depth) -> float {
    auto D = [&](int ax, int ay, int az) -> i8 {
      if (ay < MeshInput::Y0 || ay > 16) return LAND_OPEN;
      return in.dens[MeshInput::idx(std::clamp(ax, -1, 16), ay, std::clamp(az, -1, 16))];
    };
    const int cx = (int)std::floor(px), cz = (int)std::floor(pz);
    float best = -INFINITY;
    auto tri = [&](const float* a, const float* b, const float* cc, int ax, bool landLower) {
      const float d = (b[2] - cc[2]) * (a[0] - cc[0]) + (cc[0] - b[0]) * (a[2] - cc[2]);
      if (std::fabs(d) < 1e-9f) return;
      const float u = ((b[2] - cc[2]) * (px - cc[0]) + (cc[0] - b[0]) * (pz - cc[2])) / d, v = ((cc[2] - a[2]) * (px - cc[0]) + (a[0] - cc[0]) * (pz - cc[2])) / d;
      if (u < -1e-4f || v < -1e-4f || u + v > 1 + 1e-4f) return;
      const float e1[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}, e2[3] = {cc[0] - a[0], cc[1] - a[1], cc[2] - a[2]};
      float n[3] = {e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]};
      if ((n[ax] > 0) != landLower) { n[0] = -n[0]; n[1] = -n[1]; n[2] = -n[2]; }
      if (!(n[1] > 1e-6f)) return;
      const float yy = u * a[1] + v * b[1] + (1 - u - v) * cc[1];
      if (yy <= yTop && yy >= yTop - depth && yy > best) best = yy;
    };
    for (int yy = (int)std::floor(yTop) + 1; yy >= (int)std::floor(yTop - depth) - 1; yy--) for (int z = cz - 1; z <= cz + 1; z++) for (int x = cx - 1; x <= cx + 1; x++) {
      const i8 a = D(x, yy, z);
      for (int ax = 0; ax < 3; ax++) {
        const i8 b = D(x + (ax == 0), yy + (ax == 1), z + (ax == 2));
        if (a == LAND_CUBE || b == LAND_CUBE || landInside(a) == landInside(b)) continue;
        float q[4][3]; bool ok = true;
        for (int k = 0; k < 4 && ok; k++) {
          const int i = k & 1, j = (k >> 1) & 1;
          ok = landDualVertex(D, ax == 0 ? x : x - 1 + i, ax == 1 ? yy : (ax == 0 ? yy - 1 + i : yy - 1 + j), ax == 2 ? z : z - 1 + j, q[k]);
        }
        if (!ok) continue;
        tri(q[0], q[1], q[3], ax, landInside(a)); tri(q[0], q[3], q[2], ax, landInside(a));
      }
    }
    return best;
  };
  auto placeAfter = [&](int x, int y, int z, size_t n0, size_t n1, size_t n2) {
    std::vector<ChunkVertex>* lists[3] = {&out.opaque, &out.cutout, &out.trans};
    const size_t from[3] = {n0, n1, n2};
    const int ii = MeshInput::idx(x, y, z);
    const PlaceRec* pr = nullptr;
    for (auto& [k, r] : in.recs) if (k == ii) { pr = &r; break; }
    // turn what was drawn so the way it grows (a) points along n, its pivot at P (a surface point)
    // (flat < 1: what was drawn is pressed thinner along n about P, a panel laid flat on its surface)
    auto growOut = [&](vec3 a, vec3 n, vec3 P, vec3 pivot, float flat = 1.f) {
      const vec3 ax = glm::cross(a, n); const float s = glm::length(ax), cth = glm::dot(a, n);
      mat3 Rm(1.f);
      if (s > 1e-4f) { const vec3 k = ax / s; const mat3 K(0, k.z, -k.y, -k.z, 0, k.x, k.y, -k.x, 0); Rm = mat3(1.f) + s * K + (1 - cth) * (K * K); }
      else if (cth < 0) Rm = mat3(1, 0, 0, 0, -1, 0, 0, 0, -1);
      auto enc = [](float p) { return (u32)std::clamp((int)std::lround((p + 16.f) * 256.f), 0, 16383); };
      for (int l = 0; l < 3; l++) for (size_t i = from[l]; i < lists[l]->size(); i++) {
        ChunkVertex& v = (*lists[l])[i];
        const vec3 p((float)(v.a & 16383u) / 256.f - 16.f, (float)((v.a >> 14) & 16383u) / 256.f - 16.f, (float)(v.b & 16383u) / 256.f - 16.f);
        vec3 q = P + Rm * (p - pivot);
        if (flat < 1.f) q -= n * (glm::dot(q - P, n) * (1.f - flat));
        v.a = (v.a & ~(16383u | (16383u << 14) | (7u << 28))) | enc(q.x) | (enc(q.y) << 14) | ((u32)NORMAL_NONE << 28) | (1u << 31);
        v.b = (v.b & ~16383u) | enc(q.z);
      }
    };
    // a crystal or a growth with nothing under it, beside or under a solid block (a crystal wall's face, a cave's roof):
    // out of that face, its foot on it (it stood upright in the air beside the block)
    if (!pr && surfaceGrower(in.ids[ii]) == 1) {
      auto solidAt = [&](int ax, int ay, int az) {
        if (ax < -1 || ax > 16 || az < -1 || az > 16 || ay < MeshInput::Y0 || ay > 16) return false;
        const int j = MeshInput::idx(ax, ay, az); const BlockId b = in.ids[j];
        return (b && c.R.tSolid[b] && c.R.tOpaque[b]) || (in.smooth && landInside(in.dens[j]));
      };
      if (!solidAt(x, y - 1, z)) {
        static const int D[5][3] = {{0, 1, 0}, {1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}};
        for (auto& d : D) if (solidAt(x + d[0], y + d[1], z + d[2]) && !(in.smooth && landInside(in.dens[MeshInput::idx(x + d[0], y + d[1], z + d[2])]))) {
          const vec3 n(-(float)d[0], -(float)d[1], -(float)d[2]);
          growOut(vec3(0, 1, 0), n, vec3(x + 0.5f, y + 0.5f, z + 0.5f) - n * 0.5f, vec3(x + 0.5f, y, z + 0.5f));
          return;
        }
      }
    }
    if (!pr && in.smooth) {   // a plant or a cover the land runs under (not set down by hand: that's its record's): onto its top
      const BlockId id = in.ids[ii];
      const u8 rt = c.R.tRender[id], sk = c.R.tShape[id];
      // (not what hangs from a ceiling: a vine, a lantern on its chain. They'd slide down onto the land under them)
      if (bhas(id, BF::Hangs) || hangingLantern(id, c.metaAt(x, y, z))) return;
      // what grows on whatever surface it's on (vines, lichen, crystals, coral fans): out of the land's surface where it is,
      // a cave wall or a slope as much as a floor: turned to stand along the surface's normal (a vine's panel laid flat
      // on it), its foot on it. (Seated only on land under them, on a wall they stood out from it, a vine a cell off)
      if (const int hug = surfaceGrower(id)) {
        auto F = [&](int ax, int ay, int az) {
          if (ax < -1 || ax > 16 || az < -1 || az > 16 || ay < MeshInput::Y0 || ay > 16) return 1.f;
          const i8 v = in.dens[MeshInput::idx(ax, ay, az)];
          return v == LAND_CUBE ? -0.5f : std::clamp(landDecode(v), -1.f, 1.f);
        };
        vec3 g(F(x + 1, y, z) - F(x - 1, y, z), F(x, y + 1, z) - F(x, y - 1, z), F(x, y, z + 1) - F(x, y, z - 1));
        // A vine with nothing behind it (the wall it grew on rounded away by the land, a column of it hanging down a cave
        // from its roof), or one that would be laid flat on a floor: a strand hanging free, two crossed panels in the middle
        // of its cell. (It had stood as a lone flat panel in the air, floor to roof, or lay on the floor like a mat.) Glow
        // lichen lies on any surface, floors too.
        if (hug == 2 && c.R.block(id).key == "vine") {
          const int f = c.metaAt(x, y, z) & 3;
          const int bx = x + DIRX[f], bz = z + DIRZ[f];
          bool held = false;   // (land, a cube, or a solid block behind it: on its wall)
          if (bx >= -1 && bx <= 16 && bz >= -1 && bz <= 16) {
            const int j = MeshInput::idx(bx, y, bz); const BlockId b = in.ids[j];
            held = landInside(in.dens[j]) || in.dens[j] == LAND_CUBE || (b && c.R.tSolid[b] && c.R.tOpaque[b]);
          }
          const bool floorMat = glm::dot(g, g) >= 0.04f && glm::normalize(g).y > 0.7f;
          if ((glm::dot(g, g) < 0.04f || floorMat) && !held) {
            vec3 lo(1e9f), hi(-1e9f);
            for (int l = 0; l < 3; l++) for (size_t i = from[l]; i < lists[l]->size(); i++) {
              const ChunkVertex& v = (*lists[l])[i];
              const vec3 p((float)(v.a & 16383u) / 256.f - 16.f, (float)((v.a >> 14) & 16383u) / 256.f - 16.f, (float)(v.b & 16383u) / 256.f - 16.f);
              lo = glm::min(lo, p); hi = glm::max(hi, p);
            }
            if (lo.x > hi.x) return;
            const vec3 mid = (lo + hi) * 0.5f, C(x + 0.5f, mid.y, z + 0.5f);
            auto enc = [](float q) { return (u32)std::clamp((int)std::lround((q + 16.f) * 256.f), 0, 16383); };
            for (int l = 0; l < 3; l++) {
              const size_t n0 = lists[l]->size();
              for (size_t i = from[l]; i < n0; i++) {
                ChunkVertex& v = (*lists[l])[i];
                vec3 q((float)(v.a & 16383u) / 256.f - 16.f, (float)((v.a >> 14) & 16383u) / 256.f - 16.f, (float)(v.b & 16383u) / 256.f - 16.f);
                q += C - vec3(mid.x, mid.y, mid.z);   // (to the middle of its cell)
                v.a = (v.a & ~(16383u | (16383u << 14) | (7u << 28))) | enc(q.x) | (enc(q.y) << 14) | ((u32)NORMAL_NONE << 28) | (1u << 31);
                v.b = (v.b & ~16383u) | enc(q.z);
                ChunkVertex u = v;   // (and a quarter turned: the second panel of the cross)
                const float rx = -(q.z - C.z), rz = q.x - C.x;
                u.a = (u.a & ~16383u) | enc(C.x + rx);
                u.b = (u.b & ~16383u) | enc(C.z + rz);
                lists[l]->push_back(u);
              }
            }
            return;
          }
        }
        if (glm::dot(g, g) < 0.04f) return;   // (no land round it: as it is)
        const vec3 n = glm::normalize(g);    // (out of the land)
        // the surface as drawn there: the surface net's own points round the cell (render/land_mesh.cpp), averaged; set by
        // the stored distance at its middle instead, a lichen on a cave wall stood out from it in the air, a crystal off
        // a ledge (the stored distances are rough: the drawn surface lies a good way off them)
        vec3 P(0); int pn = 0;
        {
          auto D = [&](int ax, int ay, int az) -> i8 {
            if (ay < MeshInput::Y0 || ay > 16) return LAND_OPEN;
            return in.dens[MeshInput::idx(std::clamp(ax, -1, 16), ay, std::clamp(az, -1, 16))];
          };
          for (int k = 0; k < 8; k++) {
            float q[3];
            if (landDualVertex(D, x - 1 + (k & 1), y - 1 + ((k >> 1) & 1), z - 1 + (k >> 2), q)) { P += vec3(q[0], q[1], q[2]); pn++; }
          }
        }
        if (pn) {
          P /= (float)pn;
          P += n * 0.03f;   // (a hair out)
        } else {
          const float d = std::clamp(F(x, y, z), 0.f, 1.f);
          P = vec3(x + 0.5f, y + 0.5f, z + 0.5f) - n * d + n * 0.03f;
        }
        // the axis it grows along as drawn: up for a plant; out of its wall for a vine's panel
        vec3 a(0, 1, 0), pivot(x + 0.5f, y, z + 0.5f);
        float flat = 1.f;
        if (hug == 2) {
          const int f = c.metaAt(x, y, z) & 3;
          a = -vec3((float)DIRX[f], 0.f, (float)DIRZ[f]);
          vec3 lo(1e9f), hi(-1e9f);
          for (int l = 0; l < 3; l++) for (size_t i = from[l]; i < lists[l]->size(); i++) {
            const ChunkVertex& v = (*lists[l])[i];
            const vec3 p((float)(v.a & 16383u) / 256.f - 16.f, (float)((v.a >> 14) & 16383u) / 256.f - 16.f, (float)(v.b & 16383u) / 256.f - 16.f);
            lo = glm::min(lo, p); hi = glm::max(hi, p);
          }
          if (lo.x > hi.x) return;
          pivot = (lo + hi) * 0.5f;
          // a vine's or lichen's panel lies on the land as a thin layer, its back on the surface: drawn as thick as its
          // picture's relief, it stood out from a cave wall like a raised strip
          flat = 0.3f;
          P += n * (std::fabs(glm::dot(hi - lo, a)) * flat * 0.5f);
        }
        growOut(a, n, P, pivot, flat);   // (the turn taking a to n)
        return;
      }
      // (a button on the floor: a small rock set on the ground. Others held by a wall or a ceiling stay where they are)
      const bool floorButton = sk == ShapeKind::Button && (c.metaAt(x, y, z) & 7) == 0;
      const bool plant = rt == (u8)Render::Cross, sheet = sk == ShapeKind::Layer || sk == ShapeKind::Carpet || sk == ShapeKind::Petals;
      const bool cover = sheet || landSeated(id) || floorButton;   // (and small things on the ground)
      // a cover lies along the land, corner by corner; a solid thing (a model, a candle, a rock) is set down whole, by the
      // land under its middle: moved corner by corner it was torn apart on a slope (a shrine's cap and feet askew)
      const bool rigid = !plant && !sheet;
      if (!plant && !cover) return;
      // a stack (sugar cane, a tall plant's upper half) moves as one, by its foot: every piece by where the land is under the
      // lowest (an upper piece found the land in the cell under it and sank onto the lower)
      // (and a thing set on another set on the land: a waystone's upper half on its lower, a lantern on a table: moved by the
      //  land under the one at the foot. Each seated on the land by itself, a waystone's upper half had come down into its
      //  lower, and a lantern on a table into the table)
      int yb = y;
      while (yb - 1 > MeshInput::Y0) {
        const int j = MeshInput::idx(x, yb - 1, z);
        const BlockId bb = in.ids[j];
        if (bb != id && !(bb && !landInside(in.dens[j]) && in.dens[j] != LAND_CUBE && landSeated(bb) && !bhas(bb, BF::Hangs) && !(c.R.tRender[bb] == (u8)Render::Cross))) break;   // (the same plant: not a vine over a flower)
        yb--;
      }
      // the land's top in column (ax, az) over the foot's floor: in its row, or where the land rises past the cell's middle
      // (found in the row over) or falls under its floor (the row under); NaN if no land runs there
      // (and two rows under: the column beside it on a steep slope, where a solid thing's downhill corner stands)
      auto colTop = [&](int ax, int az) { for (int dy : {0, 1, -1, -2}) { const float t = landTop(ax, yb + dy, az); if (!std::isnan(t)) return t + dy; } return (float)NAN; };
      const float own = colTop(x, z);
      if (std::isnan(own)) return;
      auto topAt = [&](int ax, int az) { const float t = colTop(ax, az); return std::isnan(t) ? own : t; };
      // a plant leans a little with the land (a quarter of the way its surface faces, at most 15 degrees): it grows up
      float lx = 0, lz = 0;
      if (plant) {
        lx = std::clamp(-(topAt(x + 1, z) - topAt(x - 1, z)) * 0.25f, -0.27f, 0.27f);
        lz = std::clamp(-(topAt(x, z + 1) - topAt(x, z - 1)) * 0.25f, -0.27f, 0.27f);
      }
      // the land's top under a point, between the middles of the columns round it: a cover lies along it, a plant's foot
      // follows it
      auto landUnder = [&](float px, float pz) {
        const float gx = px - 0.5f, gz = pz - 0.5f; const int ix = (int)std::floor(gx), iz = (int)std::floor(gz);
        const float tx = gx - ix, tz = gz - iz; float s = 0, ws = 0;
        for (int k = 0; k < 4; k++) {
          const float wt = ((k & 1) ? tx : 1 - tx) * ((k >> 1) ? tz : 1 - tz);
          s += topAt(ix + (k & 1), iz + (k >> 1)) * wt; ws += wt;
        }
        return ws > 0 ? s / ws : own;
      };
      // where a solid thing stands: on the lowest of the land under it (its corners and middle), so on a slope its downhill
      // side is on the ground; its uphill side goes into the land, half a block under the middle at most. (Set by the
      // land under its middle only, a sculk sensor on a slope stood out over the land falling away, its underside showing)
      float offMid = landUnder(x + 0.5f, z + 0.5f);
      if (rigid) {
        vec2 lo(1e9f), hi(-1e9f);
        for (int l = 0; l < 3; l++) for (size_t i = from[l]; i < lists[l]->size(); i++) {
          const ChunkVertex& v = (*lists[l])[i];
          const vec2 p((float)(v.a & 16383u) / 256.f - 16.f, (float)(v.b & 16383u) / 256.f - 16.f);
          lo = glm::min(lo, p); hi = glm::max(hi, p);
        }
        if (lo.x <= hi.x) {
          lo = glm::max(lo + 0.04f, vec2(x, z)); hi = glm::min(hi - 0.04f, vec2(x + 1, z + 1));
          // (the land as drawn there: under a corner it can lie a third of a block under the blend between the columns)
          auto under = [&](float qx, float qz) { const float t = drawnTop(qx, qz, yb + offMid + 0.7f, 1.4f); return t > -INFINITY ? t - yb : landUnder(qx, qz); };
          const float mid = under((lo.x + hi.x) * 0.5f, (lo.y + hi.y) * 0.5f);
          float low = mid;
          for (int q = 0; q < 4; q++) low = std::min(low, under(q & 1 ? hi.x : lo.x, q & 2 ? hi.y : lo.y));
          offMid = std::max(low, mid - 0.5f);
        }
      }
      auto enc = [](float p) { return (u32)std::clamp((int)std::lround((p + 16.f) * 256.f), 0, 16383); };
      for (int l = 0; l < 3; l++) for (size_t i = from[l]; i < lists[l]->size(); i++) {
        ChunkVertex& v = (*lists[l])[i];
        const float px = (float)(v.a & 16383u) / 256.f - 16.f, py = (float)((v.a >> 14) & 16383u) / 256.f - 16.f, pz = (float)(v.b & 16383u) / 256.f - 16.f;
        // (off: from the foot's floor, the same for every piece. The lean: the foot piece's, the rest of the stack stood on it)
        const float up = std::min(py - (float)yb, 1.f), off = rigid ? offMid : landUnder(px, pz);
        v.a = (v.a & ~(16383u | (16383u << 14))) | enc(px + up * lx) | (enc(py + off) << 14);
        v.b = (v.b & ~16383u) | enc(pz + up * lz);
      }
      return;
    }
    if (!pr) return;
    for (int l = 0; l < 3; l++) for (size_t i = from[l]; i < lists[l]->size(); i++) {
      ChunkVertex& v = (*lists[l])[i];
      float px = (float)(v.a & 16383u) / 256.f - 16.f - x, py = (float)((v.a >> 14) & 16383u) / 256.f - 16.f - y, pz = (float)(v.b & 16383u) / 256.f - 16.f - z;
      placeRecPoint(*pr, px, py, pz);
      auto enc = [](float p) { return (u32)std::clamp((int)std::lround((p + 16.f) * 256.f), 0, 16383); };
      v.a = (v.a & ~((16383u) | (16383u << 14))) | enc(px + x) | (enc(py + y) << 14) | (1u << 31);   // (no relief: its faces aren't on the grid now)
      v.b = (v.b & ~16383u) | enc(pz + z);
    }
  };
  std::vector<u16> wetLater;   // a Smooth world's cells of water with something standing in them: drawn after the cells
  for (int y = 0; y < 16; y++) for (int z = 0; z < 16; z++) for (int x = 0; x < 16; x++) {
    BlockId id = c.at(x, y, z);
    struct PlaceAfter { decltype(placeAfter)& f; int x, y, z; size_t n0, n1, n2; ~PlaceAfter() { f(x, y, z, n0, n1, n2); } }
      placeAt{placeAfter, x, y, z, out.opaque.size(), out.cutout.size(), out.trans.size()};
    if (const u8 under = c.coatAt(x, y - 1, z); isRugCoat(under) && !c.carveAt(x, y - 1, z) && !R.tOpaque[id])   // a rug on the floor under this cell
      if (const BlockId rug = rugBlockOf(under)) emitShapeBlock(c, out.cutout, rug, x, y, z, 0);
    if (!id) continue;
    // portal blocks (Ember, Skylands, the End's pool) are drawn by the portal layer (render/portal_view.cpp):
    // a live window to the far side, or the portal's own picture while it isn't one. Meshing their tile
    // here would lay the pack's swirl over the window (game/portalview.js draws the window instead of it).
    if (R.tPortal[id] || (id == endPool && endPool)) { if (traits(id).emitsParticles) out.fx.emitters.push_back({ivec3(c.wx0 + x, c.wy0 + y, c.wz0 + z), id}); continue; }
    u8 meta = c.metaAt(x, y, z);
    ivec3 wp(c.wx0 + x, c.wy0 + y, c.wz0 + z);
    Render rt = (Render)R.tRender[id];
    const BlockTraits& T = traits(id);
    static const bool tally = std::getenv("DQ_MESH_TALLY") != nullptr;   // (dev: which blocks make the cutout quads)
    const size_t cut0 = out.cutout.size();
    struct TallyAt { const MeshOutput& o; size_t n0; BlockId id; bool on; ~TallyAt() { if (on) meshTally(id, o.opaque.size() + o.cutout.size() + o.trans.size() - n0); } } tallyAt{out, out.opaque.size() + out.cutout.size() + out.trans.size(), id, tally};
    switch (rt) {
      case Render::Cube: case Render::Cutout: {
        if (R.tOrganic[id] && emitOrganic(c, out.opaque, id, x, y, z)) break;   // a pumpkin, a melon: round (render/mesh_organic.h)
        if (in.smooth && landInside(in.dens[MeshInput::idx(x, y, z)])) { emitShoreSheet(c, out.trans, x, y, z); break; }   // a Smooth world's land: the land's surface (below), water laid over its shore
        if (chestHiddenAt(wp.x, wp.y, wp.z)) break;   // the open chest is drawn by render/chest_layer.cpp
        if (u8 cm = c.carveAt(x, y, z)) {
          emitCarvedBlock(c, out.opaque, id, x, y, z, cm);
          if (c.coatAt(x, y, z) & 0x0F) emitSnowCaps(c, out.cutout, id, x, y, z, cm);
          break;
        }
        if (T.leaves && emitLeafCluster(c, out.cutout, id, x, y, z, meta)) break;   // leaf clumps on twigs (render/tree_mesh.h); Low: a cube
        if (emitHugePlant(c, out.opaque, id, x, y, z, meta)) break;   // a huge mushroom's or fungus's cap or stem, low-poly (render/tree_mesh.h)
        if (T.logLike && !T.branch && emitTrunkLog(c, out.opaque, id, x, y, z, meta)) break;   // a tree's log, round (render/tree_mesh.h)
        if (surroundedCovered(c, x, y, z)) break;   // every opaque neighbour must itself be carved: a plain neighbour would leave the shared plane undrawn on both sides
        if (const int sp = ores->specks(id); sp >= 0) {   // an ore: drawn as the rock round it, its specks over that
          BlockId cand[6]; int cn[6] = {}, k = 0;
          static const int NX[6] = {1, -1, 0, 0, 0, 0}, NY[6] = {0, 0, 1, -1, 0, 0}, NZ[6] = {0, 0, 0, 0, 1, -1};
          for (int f = 0; f < 6; f++) {
            const BlockId nb = c.at(x + NX[f], y + NY[f], z + NZ[f]); if (!ores->isHost(nb)) continue;
            int j = 0; while (j < k && cand[j] != nb) j++; if (j == k) { cand[k] = nb; cn[k++] = 0; } cn[j]++;
          }
          BlockId host = 0; int best = 0; for (int j = 0; j < k; j++) if (cn[j] > best) { best = cn[j]; host = cand[j]; }
          if (host) {
            emitCube(c, gm, 0, out.opaque, host, x, y, z, 0);
            emitOreSpecks(c, out.cutout, id, x, y, z, sp);
            break;
          }
        }
        int pass = R.tTrans[id] ? 2 : rt == Render::Cutout ? 1 : 0;
        emitCube(c, gm, pass, pass == 2 ? out.trans : pass == 1 ? out.cutout : out.opaque, id, x, y, z, meta);
        if (tufts && id == grassBlock && c.at(x, y + 1, z) == AIR) emitGrassTufts(c, out.cutout, id, x, y, z);
        break;
      }
      case Render::Cross: {
        if (R.tOrganic[id] && emitOrganic(c, out.opaque, id, x, y, z)) break;   // another world's plant: a low-poly shape of its own (render/mesh_organic.h)
        static const bool stats = std::getenv("DQ_PLANT_STATS") != nullptr;
        const size_t before = out.cutout.size();
        emitCross(c, out.cutout, id, x, y, z, meta);
        if (stats && opt.detail) {   // (debug) which plants fill the meshes
          static std::mutex mx; static std::unordered_map<std::string, std::pair<u64, u64>> tally; static u64 n = 0;
          std::lock_guard<std::mutex> lk(mx);
          auto& t = tally[R.block(id).key]; t.first++; t.second += (out.cutout.size() - before) / 4;
          if (++n % 5000 == 0) { std::vector<std::pair<u64, std::string>> v; for (auto& [k, p] : tally) v.push_back({p.second, k + " x" + std::to_string(p.first)}); std::sort(v.rbegin(), v.rend()); for (size_t i = 0; i < v.size() && i < 6; i++) DQ_LOG("plant stats: %s: %llu quads", v[i].second.c_str(), (unsigned long long)v[i].first); }
        }
        break;
      }
      case Render::Liquid: {
        auto fullWater = [&](int ax, int ay, int az) {
          BlockId b = c.at(ax, ay, az);
          if (R.tLiquid[b] == 1) return true;
          return (c.metaAt(ax, ay, az) & WLOG) && R.tWlog[b] && !c.carveAt(ax, ay, az);   // a carved notch is not a full cell of water
        };
        bool deep = R.tLiquid[id] == 1 && fullWater(x, y + 1, z) && fullWater(x + 1, y, z) && fullWater(x - 1, y, z) && fullWater(x, y, z + 1) && fullWater(x, y, z - 1) && (fullWater(x, y - 1, z) || c.opaque(x, y - 1, z));
        if (!deep) emitLiquid(c, R.tLiquid[id] == 2 ? out.opaque : out.trans, id, x, y, z, meta);
        if (R.tLiquid[id] == 1 && (meta & 8)) {
          bool belowFalls = c.water(x, y - 1, z) && (c.metaAt(x, y - 1, z) & 8) && R.tLiquid[c.at(x, y - 1, z)] == 1;
          // where the falls land, and where they end at a land's floor (the Skylands' falls at the cloud layer): spray
          if (!belowFalls && (c.at(x, y - 1, z) != AIR || (wp.y & 255) == 0)) out.fx.waterfalls.push_back(wp);
        }
        break;
      }
      case Render::Torch: emitTorch(c, out.cutout, id, x, y, z, meta); break;
      case Render::Model: if (fallenDrawnAt(id)) break;   // (a fallen adventurer: render/fallen_layer.cpp draws the skeleton)
        if (emitHomeFlora(c, out.cutout, id, x, y, z, meta)) break;   // a plant drawn by a model (bamboo): low-poly (render/mesh_home_flora.h)
        if (!chestHiddenAt(wp.x, wp.y, wp.z)) emitModel(c, out.cutout, id, x, y, z, meta);   // (an open cabinet: render/chest_layer.cpp)
        break;
      case Render::Shape:
        if (R.tOrganic[id] && emitOrganic(c, out.opaque, id, x, y, z)) break;   // a cactus: a ribbed column (render/mesh_organic.h)
        // ground drawn as a shape in a cube world (farmland, a path): on a Smooth world's land, the land is it
        if (in.smooth && landBlock(id) && landInside(in.dens[MeshInput::idx(x, y, z)])) { emitShoreSheet(c, out.trans, x, y, z); break; }
        // a thin cover lying on the land (snow, ash, moss): the land is drawn as it (land_mesh.cpp), no plate of its own
        if (in.smooth && landPaintCover(id, meta) && (landInside(in.dens[MeshInput::idx(x, y, z)]) || (y - 1 >= MeshInput::Y0 && landInside(in.dens[MeshInput::idx(x, y - 1, z)])))) break;
        if (T.branch && emitTreeWood(c, out.opaque, id, x, y, z, meta)) break;   // a growing tree's wood: round, tapered (render/tree_mesh.h)
        emitShapeBlock(c, R.tTrans[id] || isPuddle(R, id) ? out.trans : out.cutout, id, x, y, z, meta); break;
      default: break;
    }
    if ((meta & WLOG) && waterId) {
      if (R.tOpaque[id] && c.carveAt(x, y, z)) emitNotchWater(c, out.trans, x, y, z);
      // (a Smooth world: after the cells, below. What a cell draws is moved onto the land's top with its plant; the water it
      // stands in is the lake's, and stays where the lake is)
      else if (R.tWlog[id]) { if (in.smooth) wetLater.push_back((u16)((y << 8) | (z << 4) | x)); else emitLiquid(c, out.trans, waterId, x, y, z, 0); }
    }
    if (T.emitsParticles) out.fx.emitters.push_back({wp, id});
    // where drips form: under a block with water or lava on it, and under leaves (rain comes through)
    if (c.at(x, y - 1, z) == AIR) {
      if (T.hive) { if ((meta & 0x0c) == 0x0c) out.fx.drips.push_back(ivec4(wp, 4)); }
      else if (R.tSolid[id] && R.tOpaque[id]) { int a = R.tLiquid[c.at(x, y + 1, z)]; if (a) out.fx.drips.push_back(ivec4(wp, a)); }
      else if (T.leaves) out.fx.drips.push_back(ivec4(wp, 3));
    }
  }
  for (const u16 k : wetLater) emitLiquid(c, out.trans, waterId, k & 15, k >> 8, (k >> 4) & 15, 0);   // the water plants stand in (a Smooth world)
  // attachments (world/attach.h): each part drawn in its cell as the block would be alone; they never hide a neighbour's faces
  for (const MeshInput::Part& pt : in.parts) {
    const int x = pt.x, y = pt.y, z = pt.z;
    const BlockId id = pt.id;
    const u8 meta = pt.meta;
    switch ((Render)R.tRender[id]) {
      case Render::Torch: emitTorch(c, out.cutout, id, x, y, z, meta); break;
      case Render::Model: emitModel(c, out.cutout, id, x, y, z, meta); break;
      case Render::Shape: emitShapeBlock(c, R.tTrans[id] ? out.trans : out.cutout, id, x, y, z, meta); break;
      case Render::Cross: emitCross(c, out.cutout, id, x, y, z, meta); break;
      default: break;   // (signs: render/sign_layer.cpp)
    }
    if (traits(id).emitsParticles) out.fx.emitters.push_back({ivec3(c.wx0 + x, c.wy0 + y, c.wz0 + z), id});
  }
  if (gm) flushGreedy(c, *gm);
  if (in.smooth) {   // the land's surface (render/land_mesh.h): its cells and one more each side, out of the copy
    thread_local std::unique_ptr<LandInput> li; if (!li) li = std::make_unique<LandInput>();
    for (int y = -1; y <= 16; y++) for (int z = -1; z <= 16; z++) for (int x = -1; x <= 16; x++) {
      const int s = MeshInput::idx(x, y, z), d = LandInput::idx(x, y, z);
      li->dens[d] = in.dens[s]; li->ids[d] = in.ids[s]; li->carve[d] = in.carve[s]; li->meta[d] = in.meta[s]; li->rgb[d] = in.rgb[s];
    }
    std::memcpy(li->climate, in.climate, sizeof li->climate);
    LandMesh lm; buildLandMesh(*li, lm);
    out.land = std::move(lm.tris);
  }
  out.ms = (nowSeconds() - t0) * 1000;
}

} // namespace dq
