// render/skin_layer.cpp — the rooms' low-poly skin drawn (render/skin_mesh.h). What it costs, and when:
//   - Each chunk round the camera is looked through once for skin blocks (frame walls, floors, windows) and again only when
//     its blocks change (Chunk::edits) or it is loaded anew; a world with none near costs a few lookups, and only on a
//     frame when the world changed or the camera crossed into another chunk.
//   - The skin is built for the chunks that have skin blocks, plus a ring of one chunk round them (the rooms' fill reads
//     past their walls; beyond the ring is the unknown: a fill meeting it is no room). It is rebuilt only when one of those
//     chunks changes or the set of them does, on a worker from a copy of the cells (what each is to the skin, and its
//     light); the main thread copies and uploads. Walking about a ship rebuilds nothing.
//   - Light settles a little after a block changes, so a rebuild for a change is followed by one more half a second on.
//   - The main thread copies only the sections' raw blocks and light (a few memcpys); the worker sorts them into what each
//     cell is to the skin, builds the quads and hashes each part.
// Each face carries the light of the cell it looks into (in its vertices: a lamp's corner bright and a dark one dark),
// glowing parts unlit. Quads are kept in parts, one per 16-block section and picture page, each placed from its own
// section's corner; after a rebuild only the parts whose quads changed go up again (a lamp switched re-uploads the
// sections round it, not the ship). What counts as open air to the skin: air, and anything that doesn't fill its cell (a
// fitting, a lamp, a low-poly prop); doors close a room.
#include "render/item_layers.h"
#include "render/skin_mesh.h"
#include "assets/char_lowpoly.h"
#include "client/app.h"
#include "assets/tileset.h"
#include "assets/voxel_paint.h"
#include "world/shapes.h"
#include "sim/blockinfo.h"
#include <atomic>
#include <cstring>
#include <map>
#include <tuple>
#include <unordered_map>

namespace dq {
namespace {

constexpr int R_CH = 2;               // chunks round the camera's whose skin is drawn (5 x 5)
constexpr int R_CH_HALL = 7;          // in a station (its halls are long): 15 x 15
constexpr float GRID = 1.f / 256.f;   // the meshes' grid (a vertex's place, in blocks)
constexpr int SETTLE_FRAMES = 30;     // the rebuild after a change, once its light has settled

// what the worker builds from: the sections round the skin, copied raw (blocks and light; an empty one its air's light),
// and the tables that say what each block is to the skin; past them, the unknown
struct SecCopy { int cx = 0, cz = 0, sy = 0; bool empty = true; u8 air = 0xF0; BlockId blocks[4096]; u8 light[4096]; };
struct Snap {
  ivec3 lo{0}, size{0};
  int base = 0;                                  // the band's base (global y of band-local 0)
  std::vector<std::unique_ptr<SecCopy>> secs;
  std::shared_ptr<const std::vector<i8>> kinds, tags;
  std::shared_ptr<VoxelTexture> pages[2];        // the skin's pictures, 16 to a page (render/skin_mesh.h SkinPic)
  ivec3 buildLo{0}, buildHi{-1};                 // the skin cells skinned (the chunks with skin blocks)
  int maxSpan = SKIN_ROOM_SPAN, maxCells = SKIN_ROOM_CELLS;   // the biggest room (a station's: its halls)
  // the cells, sorted on the worker
  std::vector<i8> kind, tag;
  std::vector<u8> light;
  bool in(ivec3 c) const { const ivec3 r = c - lo; return r.x >= 0 && r.y >= 0 && r.z >= 0 && r.x < size.x && r.y < size.y && r.z < size.z; }
  size_t idx(ivec3 c) const { const ivec3 r = c - lo; return ((size_t)r.y * size.z + r.z) * size.x + r.x; }
};
// a part of the skin: one section's quads on one page of pictures (page 255: the flat colours and lights)
struct PartKey {
  int sx, sy, sz, page;
  bool operator<(const PartKey& o) const { return std::tie(sx, sy, sz, page) < std::tie(o.sx, o.sy, o.sz, o.page); }
};
struct BuiltPart { VoxelMeshData md; ivec3 origin{0}; u64 hash = 0; };
struct Built {
  std::atomic<bool> done{false};
  std::map<PartKey, BuiltPart> parts;
};
constexpr int PAGE_TILES = 16, SLOT = 32;   // 4 x 4 pictures of 32 to a 128-texel page (the most a voxel vertex can reach)
constexpr int PART_MARGIN = 8;              // a part's corner this far below and before its section's (quads reach past a cell)

void sortCells(Snap& S) {   // what each copied cell is to the skin, what it says of its room, its light
  const size_t n = (size_t)S.size.x * S.size.y * S.size.z;
  S.kind.assign(n, (i8)SKIN_VOID); S.tag.assign(n, 0); S.light.assign(n, 0xF0);
  const std::vector<i8>& K = *S.kinds; const std::vector<i8>& T = *S.tags;
  for (const auto& sp : S.secs) {
    const SecCopy& c = *sp;
    for (int y = 0; y < 16; y++) for (int lz = 0; lz < 16; lz++) {
      const ivec3 at(c.cx * 16, S.base + c.sy * 16 + y, c.cz * 16 + lz);
      if (!S.in(at)) continue;
      size_t i = S.idx(at);
      if (c.empty) { for (int lx = 0; lx < 16; lx++, i++) { S.kind[i] = SKIN_AIR; S.light[i] = c.air; } continue; }
      const int si = secIdx(0, y, lz);
      for (int lx = 0; lx < 16; lx++, i++) {
        const BlockId b = c.blocks[si + lx];
        S.kind[i] = b < K.size() ? K[b] : (i8)SKIN_OTHER;
        S.tag[i] = b < T.size() ? T[b] : 0;
        S.light[i] = c.light[si + lx];
      }
    }
  }
}

void buildFrom(Snap& S, Built& B) {
  sortCells(S);
  auto skinAt = [&](ivec3 c) -> int { return S.in(c) ? S.kind[S.idx(c)] : (int)SKIN_VOID; };
  const std::function<int(ivec3)> tagAt = [&](ivec3 c) -> int { return S.in(c) ? S.tag[S.idx(c)] : 0; };
  std::vector<SkinQuad> Q;
  buildSkin(skinAt, S.buildLo, S.buildHi, Q, &tagAt, S.maxSpan, S.maxCells);
  for (const SkinQuad& q : Q) {
    const u8 l = S.in(q.cell) ? S.light[S.idx(q.cell)] : (u8)0xF0;   // (the light of the air the face looks into)
    // each corner's light smooth across the face (a lamp's pool fades over the wall, not in steps a block wide): the mean
    // of the air cells round the corner in the layer the face looks into
    const vec3 qn = glm::cross(q.p[1] - q.p[0], q.p[2] - q.p[0]);
    const int ax = std::fabs(qn.x) >= std::fabs(qn.y) && std::fabs(qn.x) >= std::fabs(qn.z) ? 0 : std::fabs(qn.y) >= std::fabs(qn.z) ? 1 : 2;
    const int ua = ax == 0 ? 1 : 0, va = ax == 2 ? 1 : 2;
    auto cornerLight = [&](vec3 pt) -> u8 {
      const vec3 c = vec3(q.cell) + vec3(0.5f);
      ivec3 step(0); step[ua] = pt[ua] >= c[ua] ? 1 : -1; step[va] = pt[va] >= c[va] ? 1 : -1;
      int sky = 0, blk = 0, n = 0;
      for (int a = 0; a < 2; a++) for (int b = 0; b < 2; b++) {
        ivec3 cc = q.cell; if (a) cc[ua] += step[ua]; if (b) cc[va] += step[va];
        if (!S.in(cc) || S.kind[S.idx(cc)] != SKIN_AIR) continue;
        const u8 x = S.light[S.idx(cc)]; sky += x >> 4; blk += x & 15; n++;
      }
      if (!n) return l;
      return (u8)(std::min(15, (sky * 2 + n) / (2 * n)) << 4 | std::min(15, (blk * 2 + n) / (2 * n)));
    };
    const bool painted = q.pic >= 0 && q.pic < SP_COUNT && !q.glow && S.pages[q.pic / PAGE_TILES];
    const int page = painted ? q.pic / PAGE_TILES : 255;
    const ivec3 sec(q.cell.x >> 4, q.cell.y >> 4, q.cell.z >> 4);
    BuiltPart& P = B.parts[PartKey{sec.x, sec.y, sec.z, page}];
    P.origin = sec * 16 - ivec3(PART_MARGIN);
    VoxelMeshData& md = P.md;
    if (painted) md.tex = S.pages[page];
    const vec2 slot((float)(q.pic % PAGE_TILES % 4 * SLOT), (float)(q.pic % PAGE_TILES / 4 * SLOT));
    for (int k = 0; k < 4; k++) {
      const vec3 g = (q.p[k] - vec3(P.origin)) / GRID;
      VoxelVertex v;
      v.x = (u16)std::clamp((int)std::lround(g.x), 0, 65535); v.y = (u16)std::clamp((int)std::lround(g.y), 0, 65535); v.z = (u16)std::clamp((int)std::lround(g.z), 0, 65535);
      v.pad = cornerLight(q.p[k]);   // (its light: assets/shaders/voxel.glsl uVertLight)
      if (painted) {   // its picture's texels, a hair inside its slot (an edge never takes the next picture's)
        v.nao = (u8)(VOXEL_FACE_TEX | q.ao[k] << 3);   // (the creases' shade in the corner's ao)
        v.rgba = voxelPackUV(slot + glm::clamp(q.uv[k], vec2(0.04f), vec2(SLOT - 0.04f)));
      } else {
        v.nao = (u8)(VOXEL_FACE_FLAT | (q.glow ? 3 : q.ao[k]) << 3);
        v.rgba = (q.rgba & 0xFFFFFFu) | (q.glow ? (u32)VOXEL_GLOW << 24 : 0xFF000000u);
      }
      md.verts.push_back(v);
    }
  }
  for (auto& [k, P] : B.parts) {   // (what each part is, so the main thread sends up only the ones that changed)
    u64 h = 1469598103934665603ull ^ (u64)(uintptr_t)P.md.tex.get();
    const u8* b = (const u8*)P.md.verts.data();
    for (size_t i = 0, n = P.md.verts.size() * sizeof(VoxelVertex); i < n; i++) { h ^= b[i]; h *= 1099511628211ull; }
    P.hash = h ^ ((u64)(u32)P.origin.x << 1) ^ ((u64)(u32)P.origin.y << 22) ^ ((u64)(u32)P.origin.z << 43);
  }
  B.done = true;
}

class SkinLayer : public RenderLayer {
public:
  const char* name() const override { return "room skin"; }
  int order() const override { return 111; }
  void drawOpaque(GameSession& s, const FrameCtx& f) override {
    if (!s.player) return;
    World& w = s.world();
    const Registry& R = reg();
    if (kinds.empty()) { classify(R); packPages(s.app.tiles); }
    if (!anySkin) return;
    if (&w != world) { world = &w; seen.clear(); wantSig = builtSig = 0; meshes.clear(); pending.reset(); serial = ~0ull; }
    if (isStationRealm(s.player->realm) != hall) { hall = !hall; serial = ~0ull; }   // (a station's halls: the wider reach)
    if (seen.size() > 4096) seen.clear();   // (the chunks walked past: looked through again when met again)
    const ivec3 cam = ivec3(glm::floor(vec3(s.player->pos)));
    const ChunkKey camCh{dimOfY(std::clamp(cam.y, 0, WORLD_H - 1)), cam.x >> 4, cam.z >> 4};
    // (nothing changed in the world, the camera in the same chunk: what was decided stands)
    if (w.editSerial != serial || !(camCh == lastCam)) { serial = w.editSerial; lastCam = camCh; look(w, camCh); }
    if (pending && pending->done) {   // only the parts that changed go up again
      std::map<PartKey, Part> next;
      for (auto& [k, P] : pending->parts) {
        auto it = meshes.find(k);
        if (it != meshes.end() && it->second.hash == P.hash) { next.emplace(k, std::move(it->second)); continue; }
        Part m; m.hash = P.hash; m.origin = P.origin; m.gl = std::make_unique<VoxelMeshGL>(); m.gl->upload(P.md);
        next.emplace(k, std::move(m));
      }
      meshes.swap(next);   // (the parts no longer built go with the old map)
      pending.reset();
    }
    if (!pending && wantSig != builtSig) start(s, w);   // (one build at a time; a change meanwhile waits for it)
    else if (!pending && settleAt && frameNo >= settleAt) { settleAt = 0; start(s, w); }
    frameNo++;
    if (meshes.empty()) return;
    VoxelRenderer& VR = voxelRenderer();
    const u8 l = w.getLight(cam.x, cam.y + 1, cam.z);   // (for a shader pack's voxel.glsl that doesn't read each vertex's light)
    const VoxelLight here{(l >> 4) / 15.f, (l & 15) / 15.f};
    bool begun = false;
    for (auto& [k, P] : meshes) {
      if (!P.gl->ready()) continue;
      const vec3 rel = f.cam.rel(glm::dvec3(P.origin));
      if (!f.cam.frustum.sphere(rel + vec3(PART_MARGIN + 8.f), 24.f)) continue;   // (its section and the margin round it)
      if (!begun) { VR.begin(f, f.cam.viewProj); VR.vertexLight = 1; begun = true; }
      VR.draw(*P.gl, glm::scale(glm::translate(mat4(1), rel), vec3(GRID)), here);
    }
    if (begun) { VR.vertexLight = 0; VR.end(); }
  }
private:
  std::vector<i8> kinds;
  bool anySkin = false;
  const World* world = nullptr;
  u64 serial = ~0ull, frameNo = 0, settleAt = 0;
  ChunkKey lastCam{-1, 1 << 30, 1 << 30};
  bool hall = false;                     // in a station's realm (its halls: the wider reach and the bigger rooms)
  struct Seen { const Chunk* c = nullptr; u32 load = 0, edits = 0; u16 skinSecs = 0; };   // (skinSecs: a bit per section with skin blocks)
  std::unordered_map<ChunkKey, Seen, ChunkKeyHash> seen;
  // what to build: the chunks with skin round the camera, and the signature of every chunk the build reads
  std::vector<ChunkKey> skinChunks;
  int secLo = 0, secHi = -1;
  u64 wantSig = 0, builtSig = 0;
  std::shared_ptr<Built> pending;
  struct Part { u64 hash = 0; ivec3 origin{0}; std::unique_ptr<VoxelMeshGL> gl; };
  std::map<PartKey, Part> meshes;
  std::shared_ptr<std::vector<i8>> kindsP, tagsP;   // (the tables below, shared with the worker)
  std::vector<i8> tags;                        // what each block says of a room it stands in (SkinTag)
  std::shared_ptr<VoxelTexture> pages[2];      // the skin's pictures, packed once from the tiles

  // the skin's pictures (render/skin_mesh.h skinPicTile) packed into pages of 4 x 4, from the game's tiles
  void packPages(const TileSet& ts) {
    for (int p = 0; p < 2; p++) {
      auto t = std::make_shared<VoxelTexture>();
      t->w = t->h = 4 * SLOT; t->px.assign((size_t)t->w * t->h * 4, 255);
      bool any = false;
      for (int i = 0; i < PAGE_TILES; i++) {
        const int pic = p * PAGE_TILES + i;
        if (pic >= SP_COUNT) break;
        auto it = ts.index.find(skinPicTile(pic));
        const int tile = it == ts.index.end() ? -1 : it->second;
        any |= tile >= 0;
        for (int y = 0; y < SLOT; y++) for (int x = 0; x < SLOT; x++) {
          u32 c = tile >= 0 ? tileVoxel(ts, tile, x * ts.size / SLOT, y * ts.size / SLOT) : 0;
          if (!c) c = 0xFF363B42u;   // (no picture there: the kit's dark metal)
          u8* d = t->px.data() + ((size_t)(i / 4 * SLOT + y) * t->w + i % 4 * SLOT + x) * 4;
          d[0] = (u8)(c & 255); d[1] = (u8)((c >> 8) & 255); d[2] = (u8)((c >> 16) & 255); d[3] = 255;
        }
      }
      if (any) pages[p] = t;
    }
  }
  void classify(const Registry& R) {
    // what each block says of the room it stands in (its strips' colours: render/skin_mesh.h SkinTag)
    tags.assign(R.blocks.size(), 0);
    for (size_t i = 1; i < R.blocks.size(); i++) {
      const BlockDef& b = R.blocks[i]; const std::string& k = b.key; const BlockId id = (BlockId)i;
      auto has = [&](const char* t) { return k.find(t) != std::string::npos; };
      if (b.has("helm") || b.has("navTable") || has("helm_console") || has("ship_computer") || has("star_table")) tags[i] = TAG_BRIDGE;
      else if (has("med_bay") || has("cryo")) tags[i] = TAG_MED;
      else if (has("fuel_tank") || has("breaker") || has("refinery") || has("drive") || has("life_support")) tags[i] = TAG_ENGINE;
      else if (has("galley")) tags[i] = TAG_GALLEY;
      else if (bhas(id, BF::Bed)) tags[i] = TAG_CABIN;
      else if (bhas(id, BF::Container)) tags[i] = TAG_CARGO;
    }
    kinds.assign(R.blocks.size(), (i8)SKIN_OTHER);
    for (size_t i = 0; i < R.blocks.size(); i++) {
      const BlockDef& b = R.blocks[i];
      const std::string k = b.str("skin");
      const BlockId id = (BlockId)i;
      if (k == "wall") kinds[i] = b.str("skinFamily") == "wood" ? SKIN_WALL_WOOD : SKIN_WALL; else if (k == "floor") kinds[i] = SKIN_FLOOR; else if (k == "window") kinds[i] = SKIN_WINDOW;
      else if (k == "canopy" || b.has("skinSolid")) kinds[i] = SKIN_OTHER;   // (a canopy bay's glass cell, a burnt panel: solid, closes its room, dressed by its model)
      else if (k == "lamp" || b.has("skinLamp")) kinds[i] = R.tLight[id] > 0 ? SKIN_LAMP_ON : SKIN_LAMP_OFF;   // (set into a frame: a trough segment)
      else if (i != AIR && (bhas(id, BF::Door) || R.tShape[id] == ShapeKind::Door || R.tShape[id] == ShapeKind::Trapdoor)) kinds[i] = SKIN_DOOR;
      else if (i == AIR || !b.solid || b.has("lowpoly") || (b.render != Render::Cube && b.render != Render::Cutout) || R.tShape[id]) kinds[i] = SKIN_AIR;
      if (!k.empty()) anySkin = true;
    }
    kindsP = std::make_shared<std::vector<i8>>(kinds); tagsP = std::make_shared<std::vector<i8>>(tags);
  }
  bool skinKind(BlockId b) const { return b < kinds.size() && ((kinds[b] >= SKIN_WALL && kinds[b] <= SKIN_WINDOW) || kinds[b] == SKIN_WALL_WOOD); }
  // a chunk's sections with skin blocks (looked through again only when it changed)
  const Seen& seenOf(World& w, const ChunkKey& k) {
    const Chunk* c = w.chunk(k.dim, k.cx, k.cz);
    Seen& S = seen[k];
    if (S.c == c && (!c || (S.load == c->loadId && S.edits == c->edits))) return S;
    S.c = c; S.load = c ? c->loadId : 0; S.edits = c ? c->edits : 0; S.skinSecs = 0;
    if (c) for (int sy = 0; sy < SECS; sy++) if (const Section* sec = c->section(sy)) {
      for (int i = 0; i < 4096; i++) if (skinKind(sec->blocks[i])) { S.skinSecs |= (u16)(1u << sy); break; }
    }
    return S;
  }
  static u64 mix(u64 h, u64 v) { h ^= v + 0x9E3779B97F4A7C15ull + (h << 6) + (h >> 2); return h; }
  void look(World& w, const ChunkKey& cc) {
    skinChunks.clear(); secLo = SECS; secHi = -1;
    const int rch = hall ? R_CH_HALL : R_CH;
    for (int dz = -rch; dz <= rch; dz++) for (int dx = -rch; dx <= rch; dx++) {
      const ChunkKey k{cc.dim, cc.cx + dx, cc.cz + dz};
      const Seen& S = seenOf(w, k);
      if (!S.skinSecs) continue;
      skinChunks.push_back(k);
      for (int sy = 0; sy < SECS; sy++) if (S.skinSecs & (1u << sy)) { secLo = std::min(secLo, sy); secHi = std::max(secHi, sy); }
    }
    if (skinChunks.empty()) { wantSig = builtSig = 0; meshes.clear(); pending.reset(); return; }
    // the signature: every chunk the build reads (the skin chunks and the ring round them), as loaded and as edited
    u64 h = 1469598103934665603ull;
    int x0 = 1 << 30, x1 = -(1 << 30), z0 = 1 << 30, z1 = -(1 << 30);
    for (auto& k : skinChunks) { x0 = std::min(x0, k.cx); x1 = std::max(x1, k.cx); z0 = std::min(z0, k.cz); z1 = std::max(z1, k.cz); }
    for (int cz = z0 - 1; cz <= z1 + 1; cz++) for (int cx = x0 - 1; cx <= x1 + 1; cx++) {
      const Chunk* c = w.chunk(cc.dim, cx, cz);
      h = mix(h, c ? c->loadId : 0u); h = mix(h, c ? c->edits : 0u);
    }
    h = mix(h, (u64)(u32)cc.dim); h = mix(h, (u64)(u32)x0); h = mix(h, (u64)(u32)z0); h = mix(h, (u64)(u32)x1); h = mix(h, (u64)(u32)z1);
    h = mix(h, (u64)secLo); h = mix(h, (u64)secHi);
    if (h != wantSig) { wantSig = h; if (builtSig) settleAt = frameNo + SETTLE_FRAMES; }
  }
  // copy the cells the build reads and set it going on a worker
  void start(GameSession& s, World& w) {
    builtSig = wantSig;
    if (skinChunks.empty()) return;
    const int dim = skinChunks[0].dim;
    int x0 = 1 << 30, x1 = -(1 << 30), z0 = 1 << 30, z1 = -(1 << 30);
    for (auto& k : skinChunks) { x0 = std::min(x0, k.cx); x1 = std::max(x1, k.cx); z0 = std::min(z0, k.cz); z1 = std::max(z1, k.cz); }
    auto S = std::make_shared<Snap>();
    if (hall) { S->maxSpan = SKIN_HALL_SPAN; S->maxCells = SKIN_HALL_CELLS; }
    const int base = dimBase(dim);
    const int s0 = std::max(0, secLo - 1), s1 = std::min(SECS - 1, secHi + 1);   // (a section's margin over and under)
    S->base = base;
    S->lo = ivec3((x0 - 1) * 16, base + s0 * 16, (z0 - 1) * 16);
    S->size = ivec3((x1 - x0 + 3) * 16, (s1 - s0 + 1) * 16, (z1 - z0 + 3) * 16);
    S->buildLo = ivec3(x0 * 16, base + secLo * 16, z0 * 16);
    S->buildHi = ivec3(x1 * 16 + 15, base + secHi * 16 + 15, z1 * 16 + 15);
    S->kinds = kindsP; S->tags = tagsP;
    S->pages[0] = pages[0]; S->pages[1] = pages[1];
    for (int cz = z0 - 1; cz <= z1 + 1; cz++) for (int cx = x0 - 1; cx <= x1 + 1; cx++) {
      const Chunk* c = w.chunk(dim, cx, cz);
      if (!c) continue;   // (not loaded: the unknown)
      for (int sy = s0; sy <= s1; sy++) {
        auto cp = std::make_unique<SecCopy>();
        cp->cx = cx; cp->cz = cz; cp->sy = sy;
        if (const Section* sec = c->section(sy)) {
          cp->empty = false;
          std::memcpy(cp->blocks, sec->blocks, sizeof(cp->blocks)); std::memcpy(cp->light, sec->light, sizeof(cp->light));
        } else cp->air = c->airLight[sy];   // (all air: its light the chunk's for an empty section)
        S->secs.push_back(std::move(cp));
      }
    }
    auto B = std::make_shared<Built>();
    pending = B;
    s.app.pool->submit([S, B]() { buildFrom(*S, *B); }, -1);
  }
};

}  // namespace

void registerSkinLayer() { registerRenderLayer([](GameSession&) { return std::make_shared<SkinLayer>(); }); }

} // namespace dq
