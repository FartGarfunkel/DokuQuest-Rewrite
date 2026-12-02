// assets/icons.cpp — the icon atlas: every item's voxel model rendered from a 3/4 view (blocks as the
// original's renderBlockIcons view: rotateX 30°, rotateY 45°), supersampled 2x. Flat sprites first as a
// fallback, so the atlas is valid even without FBOs.
#include "render/content_draw.h"
#include "assets/icons.h"
#include "assets/prop_lowpoly.h"
#include "assets/tileset.h"
#include "assets/item_models.h"
#include "assets/local_models.h"
#include "assets/item_lowpoly_armour.h"
#include "assets/item_lowpoly.h"
#include "assets/char_lowpoly.h"
#include "core/registry.h"
#include "render/gl.h"
#include "client/app.h"
#include <atomic>
#include <thread>
#include <cstring>
#include <cstdlib>

namespace dq {

ItemIcons& itemIcons() { static ItemIcons i; return i; }

// Isometric block icon like the original drawIsoBlock (render/textures.js): top, left and right faces.
static void drawIsoBlock(u8* dst, int stride, const TileSet& ts, const std::array<u16, 6>& faces) {
  const int S = ts.size;
  auto px = [&](int tile, int u, int v) -> const u8* { tile = clampv(tile, 0, ts.count - 1); return ts.tile(tile) + ((size_t)clampv(v, 0, S - 1) * S + clampv(u, 0, S - 1)) * 4; };
  auto put = [&](int x, int y, const u8* c, float shade) {
    if (x < 0 || y < 0 || x >= S || y >= S || c[3] < 128) return;
    u8* d = dst + (size_t)y * stride + x * 4;
    d[0] = (u8)(c[0] * shade); d[1] = (u8)(c[1] * shade); d[2] = (u8)(c[2] * shade); d[3] = 255;
  };
  float h = S / 4.f;
  for (int y = 0; y < S; y++) for (int x = 0; x < S; x++) {
    float fx = x + 0.5f, fy = y + 0.5f, cx = S / 2.f;
    float a = (fx - cx) / (S / 2.f), b = (fy - h) / h;
    float u = (a + b) * 0.5f + 0.5f, v = (b - a) * 0.5f + 0.5f;
    if (u >= 0 && u < 1 && v >= 0 && v < 1) { put(x, y, px(faces[2], (int)(u * S), (int)(v * S)), 1.0f); continue; }
    if (fx < cx) {
      float t = fx / cx; float top = h + t * h; float bot = top + S / 2.f;
      if (fy >= top && fy < bot) put(x, y, px(faces[4], (int)(t * S), (int)((fy - top) / (S / 2.f) * S)), 0.78f);
    } else {
      float t = (fx - cx) / cx; float top = 2 * h - t * h; float bot = top + S / 2.f;
      if (fy >= top && fy < bot) put(x, y, px(faces[0], (int)(t * S), (int)((fy - top) / (S / 2.f) * S)), 0.6f);
    }
  }
}

void ItemIcons::build(const TileSet& ts) {
  stopRedraw();
  release();
  itemModelsReset(ts, app().pool.get());
  look = charLook();   // (the low-poly look draws tools and weapons its own way: assets/item_lowpoly.h)
  dynSlot.clear(); for (auto& k : dynKeys) k.clear();   // (made again when next asked for, in these tiles and this look)
  const Registry& R = reg();
  // ---- raw tiles (32px cells)
  tileSize = ts.size; tileCount = ts.count;
  int trows = (ts.count + tileCols - 1) / tileCols;
  tileW = tileCols * tileSize; tileH = std::max(1, trows) * tileSize;
  {
    std::vector<u8> img((size_t)tileW * tileH * 4, 0);
    for (int t = 0; t < ts.count; t++) {
      u8* d = img.data() + ((size_t)(t / tileCols) * tileSize * tileW + (t % tileCols) * tileSize) * 4;
      for (int y = 0; y < tileSize; y++) std::memcpy(d + (size_t)y * tileW * 4, ts.tile(t) + (size_t)y * tileSize * 4, (size_t)tileSize * 4);
    }
    tileTex = makeTexture2D(tileW, tileH, img.data(), true, false, false);
  }
  // ---- item icons: the flat fallback first (sprites and iso blocks, doubled up to the icon size)
  int n = (int)R.items.size();
  int rows = (n + cols - 1) / cols;
  atlasW = cols * size; atlasH = std::max(1, rows) * size;
  std::vector<u8> img((size_t)atlasW * atlasH * 4, 0), cell32((size_t)ts.size * ts.size * 4);
  int i = 0;
  for (auto& it : R.items) {
    std::fill(cell32.begin(), cell32.end(), 0);
    bool isBlockIcon = startsWith(it.icon, "block:") && !it.block.empty();
    if (isBlockIcon) {
      const BlockDef& b = R.block(R.blockId(it.block));
      if (b.render == Render::Cross || b.render == Render::Torch) isBlockIcon = false;
    }
    if (isBlockIcon) drawIsoBlock(cell32.data(), ts.size * 4, ts, R.block(R.blockId(it.block)).faces);
    else {
      int t = R.tile(startsWith(it.icon, "block:") ? R.block(R.blockId(it.block)).tex : it.icon);
      if (t < 0 && !it.block.empty()) t = R.block(R.blockId(it.block)).faces[0];
      if (t < 0 && it.has("spawnEgg")) t = R.tile("egg");
      if (t >= 0 && t < ts.count) std::memcpy(cell32.data(), ts.tile(t), cell32.size());
      // a creature with no picture of its own: the plain egg, spotted in a colour of its name
      if (it.has("spawnEgg") && (it.icon == "egg" || R.tile(it.icon) < 0)) {
        u32 hsh = 2166136261u;
        for (unsigned char c : it.str("spawnEgg")) { hsh ^= c; hsh *= 16777619u; }
        const float hue = (hsh % 360) / 360.f * 6.f;
        const int hi = (int)hue;
        const float f = hue - hi, q = 1.f - f;
        float r = 1, g = 1, b = 1;
        if (hi == 0) { g = f; b = 0; } else if (hi == 1) { r = q; b = 0; } else if (hi == 2) { r = 0; b = f; }
        else if (hi == 3) { r = 0; g = q; } else if (hi == 4) { r = f; g = 0; } else { g = 0; b = q; }
        r = (r * 0.55f + 0.45f) * 0.95f; g = (g * 0.55f + 0.45f) * 0.95f; b = (b * 0.55f + 0.45f) * 0.95f;
        for (size_t p = 0; p + 3 < cell32.size(); p += 4) {
          if (!cell32[p + 3]) continue;
          cell32[p] = (u8)(cell32[p] * r);
          cell32[p + 1] = (u8)(cell32[p + 1] * g);
          cell32[p + 2] = (u8)(cell32[p + 2] * b);
        }
      }
    }
    u8* d = img.data() + ((size_t)(i / cols) * size * atlasW + (i % cols) * size) * 4;
    for (int y = 0; y < size; y++) for (int x = 0; x < size; x++)
      std::memcpy(d + ((size_t)y * atlasW + x) * 4, &cell32[((size_t)(y * ts.size / size) * ts.size + x * ts.size / size) * 4], 4);
    slot[it.key] = i++;
  }
  tex = makeTexture2D(atlasW, atlasH, img.data(), false, false, false);
  // ---- then every item's voxel model, rendered over its fallback — or the same, cached from last time
  const u64 h = cacheHash(ts);
  double t0 = nowSeconds();
  if (loadCache(h)) { DQ_LOG("icons: %d voxel-model icons from the cache (%.0f ms)", n, (nowSeconds() - t0) * 1000); return; }
  std::vector<u8> out;
  render3D(ts, out);
  DQ_LOG("icons: %d items rendered as voxel models in %.0f ms", n, (nowSeconds() - t0) * 1000);
  saveCache(h, std::move(out));
}

static mat4 iconMatrices(const VoxelModel& m, mat4& M);
// a look's icons drawn again a few at a time: their models made on the workers, drawn as they come (render: update)
struct IconRedraw {
  std::vector<std::string> keys;
  std::vector<std::unique_ptr<VoxelModel>> models;
  std::unique_ptr<std::atomic<u8>[]> ready;
  std::atomic<size_t> next{0};
  std::atomic<int> running{0};
  std::atomic<bool> cancel{false};
  size_t drawnUpTo = 0;
  u64 hash = 0;
  double t0 = 0;
};

void ItemIcons::stopRedraw() {
  if (!redraw) return;
  redraw->cancel = true;
  while (redraw->running > 0) std::this_thread::yield();   // (every worker out before its models go)
  redraw.reset();
}

void ItemIcons::switchLook(const TileSet& ts) {
  stopRedraw();
  if (!tex || look < 0) { build(ts); return; }
  itemModelsReset(ts, app().pool.get());
  look = charLook();
  dynSlot.clear(); for (auto& k : dynKeys) k.clear();
  const u64 h = cacheHash(ts);
  const double t0 = nowSeconds();
  if (loadCache(h)) { DQ_LOG("icons: the look's icons from the cache (%.0f ms)", (nowSeconds() - t0) * 1000); return; }
  // (the looks differ only in tools and weapons, armour, shields and mount armour: assets/item_lowpoly.h,
  //  item_lowpoly_armour.h). Drawn over the others' cells as they're made, so the switch never stalls the game
  auto R = std::make_shared<IconRedraw>();
  for (auto& it : reg().items) if (lowPolyItemKey(it.key) || lowPolyArmourItem(it.key)) R->keys.push_back(it.key);
  R->models.resize(R->keys.size());
  for (auto& m : R->models) m = std::make_unique<VoxelModel>();
  R->ready.reset(new std::atomic<u8>[R->keys.size()]);
  for (size_t i = 0; i < R->keys.size(); i++) R->ready[i] = 0;
  R->hash = h; R->t0 = t0;
  ThreadPool* pool = app().pool.get();
  const int helpers = pool ? std::max(1, std::min(pool->threads() - 1, 4)) : 0;
  auto work = [R] {
    for (size_t i; !R->cancel && (i = R->next++) < R->keys.size();) { buildItemModel(lowPolyArmourItemKey(R->keys[i]), *R->models[i]); R->ready[i] = 1; }
    R->running--;
  };
  if (!helpers) { R->running = 1; work(); }
  else for (int k = 0; k < helpers; k++) { R->running++; pool->submit(work, -100.f); }
  redraw = R;
}

void ItemIcons::update() {
  if (!redraw || !tex) return;
  IconRedraw& R = *redraw;
  const bool ready = R.drawnUpTo < R.keys.size() && R.ready[R.drawnUpTo];
  const bool finished = R.drawnUpTo >= R.keys.size() && R.running == 0;
  if (!ready && !finished) return;
  if (!voxelRenderer().init()) return;
  const double t0 = nowSeconds();
  const int SS = size * 2;
  GLint prevFbo = 0, prevVp[4]; glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &prevFbo); glGetIntegerv(GL_VIEWPORT, prevVp);
  GLboolean sc = glIsEnabled(GL_SCISSOR_TEST), bl = glIsEnabled(GL_BLEND), dt = glIsEnabled(GL_DEPTH_TEST), cf = glIsEnabled(GL_CULL_FACE);
  GLuint srcTex, depth, src, dst;
  glGenTextures(1, &srcTex); glBindTexture(GL_TEXTURE_2D, srcTex);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, SS, SS, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glGenRenderbuffers(1, &depth); glBindRenderbuffer(GL_RENDERBUFFER, depth); glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, SS, SS);
  glGenFramebuffers(1, &src); glBindFramebuffer(GL_FRAMEBUFFER, src);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, srcTex, 0);
  glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depth);
  bool ok = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
  glGenFramebuffers(1, &dst); glBindFramebuffer(GL_FRAMEBUFFER, dst);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
  ok = ok && glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
  bool any = false;
  if (ok) {
    glDisable(GL_SCISSOR_TEST); glDisable(GL_BLEND); glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glDepthMask(GL_TRUE);
    glEnable(GL_CULL_FACE); glCullFace(GL_BACK); glFrontFace(GL_CCW);
    VoxelMeshGL gm;
    std::vector<u8> cell((size_t)size * size * 4);
    glPixelStorei(GL_PACK_ALIGNMENT, 1); glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    // (a few milliseconds' worth a frame, in order as their models are ready)
    while (R.drawnUpTo < R.keys.size() && R.ready[R.drawnUpTo] && nowSeconds() - t0 < 0.004) {
      std::unique_ptr<VoxelModel>& mp = R.models[R.drawnUpTo];
      const auto sit = slot.find(R.keys[R.drawnUpTo]);
      R.drawnUpTo++;
      if (!mp || mp->data.verts.empty() || sit == slot.end()) { mp.reset(); continue; }
      VoxelModel& m = *mp;
      gm.upload(m.data);
      mat4 M; const mat4 PV = iconMatrices(m, M);
      glBindFramebuffer(GL_FRAMEBUFFER, src); glViewport(0, 0, SS, SS);
      glClearColor(0, 0, 0, 0); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
      voxelRenderer().beginNeutral(PV); voxelRenderer().draw(gm, M); voxelRenderer().end();
      const int x = (sit->second % cols) * size, y = (sit->second / cols) * size;
      glBindFramebuffer(GL_READ_FRAMEBUFFER, src); glBindFramebuffer(GL_DRAW_FRAMEBUFFER, dst);
      glBlitFramebuffer(0, 0, SS, SS, x, y + size, x + size, y, GL_COLOR_BUFFER_BIT, GL_LINEAR);
      // its edges un-darkened at once (render3D's un-premultiply, for this cell alone)
      glBindFramebuffer(GL_READ_FRAMEBUFFER, dst);
      glReadPixels(x, y, size, size, GL_RGBA, GL_UNSIGNED_BYTE, cell.data());
      for (size_t k = 0; k < cell.size(); k += 4) { const u8 a = cell[k + 3]; if (a > 0 && a < 255) for (int c = 0; c < 3; c++) cell[k + c] = (u8)std::min(255, cell[k + c] * 255 / a); }
      glBindTexture(GL_TEXTURE_2D, tex);
      glTexSubImage2D(GL_TEXTURE_2D, 0, x, y, size, size, GL_RGBA, GL_UNSIGNED_BYTE, cell.data());
      mp.reset();
      any = true;
    }
    gm.release();
    if (any) { glBindTexture(GL_TEXTURE_2D, tex); glGenerateMipmap(GL_TEXTURE_2D); }
    if (R.drawnUpTo >= R.keys.size() && R.running == 0) {   // all drawn: the atlas cached for this look
      const double r0 = nowSeconds();
      std::vector<u8> px((size_t)atlasW * atlasH * 4);
      glBindFramebuffer(GL_READ_FRAMEBUFFER, dst);
      glReadPixels(0, 0, atlasW, atlasH, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
      if (const char* dump = std::getenv("DQ_ICON_DUMP")) savePng(dump, atlasW, atlasH, px.data());
      DQ_LOG("icons: %zu icons drawn again for the look over %.0f ms (read back in %.0f ms)", R.keys.size(), (nowSeconds() - R.t0) * 1000, (r0 - nowSeconds()) * -1000);
      saveCache(R.hash, std::move(px));
      ok = false;   // (done)
    }
  }
  glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)prevFbo); glViewport(prevVp[0], prevVp[1], prevVp[2], prevVp[3]);
  glDeleteFramebuffers(1, &src); glDeleteFramebuffers(1, &dst); glDeleteRenderbuffers(1, &depth); glDeleteTextures(1, &srcTex);
  if (sc) glEnable(GL_SCISSOR_TEST); else glDisable(GL_SCISSOR_TEST);
  if (bl) glEnable(GL_BLEND); else glDisable(GL_BLEND);
  if (dt) glEnable(GL_DEPTH_TEST); else glDisable(GL_DEPTH_TEST);
  if (cf) glEnable(GL_CULL_FACE); else glDisable(GL_CULL_FACE);
  if (!ok) redraw.reset();   // (finished, or no framebuffer: what's drawn stays)
}

u64 ItemIcons::cacheHash(const TileSet& ts) {
  // (keyed by the tiles' pixels, the items, the shapes and models they're built from and the builders' version)
  u64 h = 1469598103934665603ull;
  auto mix = [&](const void* p, size_t k) { const u8* b = (const u8*)p; for (size_t q = 0; q < k; q++) { h ^= b[q]; h *= 1099511628211ull; } };
  const Registry& R = reg();
  const char* VERSION = "dq-item-icons-39";   // 39: the low-poly props in the key (their builders' output hashed below), a bunk bed's item the whole bunk   // 38: worn armour's arm and leg pieces overlap past the elbow and knee   // 37: stations drawn from their own models (the furnaces, chests, barrels...) are those models; the shapes' and models' files are in the key   // 36: mount gear (barding, wolf armour, whistle, saddle, saddle bags) and the carriage are modelled, a sleeping bag keeps its height   // 35: a chisel is short, like a throwing knife   // 34: a shovel's haft is a handle, not the head's metal   // 33: Vulkan drew none of the models at start-up (only the flat ones), and that was cached   // 32: a blank read-back (an ES 3.0 phone) was cached as the icons   // 8: rods drawn from their sheets; 11: the modelled pottery, molds and hammers (assets/pottery3d)
  mix(VERSION, std::strlen(VERSION)); mix(&size, sizeof size); mix(ts.rgba.data(), ts.rgba.size()); mix(ts.res.data(), ts.res.size());
  if (look == 1) { const char* LP = "lowpoly-items-4"; mix(LP, std::strlen(LP)); }   // (the low-poly look draws tools, weapons, armour, shields and mount armour its own way, and the foods, potions, eggs and the goods (4); the voxel look's cache stays as it was)
  // (the shapes blocks are built from, and the stations' own models: a change to either is a new set of icons)
  for (const char* f : {"itemshapes.json", "shapes.json"}) if (auto b = readBinary(dataDir() / f)) mix(b->data(), b->size());
  { const u64 st = stationModelsStamp(); mix(&st, sizeof st); }
  { const u64 pr = propModelsStamp(ts); mix(&pr, sizeof pr); }   // (the low-poly props: a builder changed is a new set of icons)
  for (auto& it : R.items) { mix(it.key.data(), it.key.size()); mix(it.icon.data(), it.icon.size()); mix(it.block.data(), it.block.size()); h ^= 0xFF; }
  return h;
}

bool ItemIcons::loadCache(u64 h) {
  const fs::path cacheFile = userSub("cache") / strFormat("icons-%016llx.png", (unsigned long long)h);
  int cw = 0, ch = 0; std::vector<u8> cached;
  if (!loadPng(cacheFile, cw, ch, cached) || cw != atlasW || ch != atlasH) return false;
  glBindTexture(GL_TEXTURE_2D, tex);
  glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, atlasW, atlasH, GL_RGBA, GL_UNSIGNED_BYTE, cached.data());
  glGenerateMipmap(GL_TEXTURE_2D);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 3);
  return true;
}

void ItemIcons::saveCache(u64 h, std::vector<u8>&& out) {
  if (out.empty()) return;
  const fs::path cacheDir = userSub("cache"), cacheFile = cacheDir / strFormat("icons-%016llx.png", (unsigned long long)h);
  std::error_code ec;
  // keep the newest few (switching packs or looks back and forth stays quick)
  std::vector<std::pair<fs::file_time_type, fs::path>> old;
  for (auto& e : fs::directory_iterator(cacheDir, ec)) { std::string f = e.path().filename().string(); if (startsWith(f, "icons-") && endsWith(f, ".png")) old.push_back({fs::last_write_time(e.path(), ec), e.path()}); }
  std::sort(old.begin(), old.end(), [](auto& a, auto& b) { return a.first > b.first; });
  for (size_t k = 3; k < old.size(); k++) fs::remove(old[k].second, ec);
  // written on a thread of its own (a big atlas takes longer to compress than to draw), to a side file first
  std::thread([cacheFile, w = atlasW, hgt = atlasH, px = std::move(out)] {
    fs::path tmp = cacheFile; tmp += ".part";
    std::error_code e2;
    if (savePng(tmp, w, hgt, px.data())) fs::rename(tmp, cacheFile, e2); else fs::remove(tmp, e2);
  }).detach();
}

// the view an icon is drawn in: M turns the model (out), the result is the projection and view. Blocks like the original's
// block icons, everything else turned a little to show it's solid
static mat4 iconMatrices(const VoxelModel& m, mat4& M) {
  // the view: blocks like the original's block icons, everything else turned a little to show it's solid
  bool block = m.kind == VoxelModel::Block;
  mat4 rot(1);
  if (block) { rot = glm::rotate(rot, PI / 6, vec3(1, 0, 0)); rot = glm::rotate(rot, PI / 4, vec3(0, 1, 0)); }
  else { rot = glm::rotate(rot, 0.32f, vec3(1, 0, 0)); rot = glm::rotate(rot, -0.55f, vec3(0, 1, 0)); }
  M = rot * m.matrix();
  // fit: blocks keep the original's size (E = 0.84); items fill the icon
  vec3 lo(1e9f), hi(-1e9f);
  for (int c = 0; c < 8; c++) {
    vec3 p = vec3(M * vec4(c & 1 ? m.size.x : 0, c & 2 ? m.size.y : 0, c & 4 ? m.size.z : 0, 1));
    lo = glm::min(lo, p); hi = glm::max(hi, p);
  }
  mat4 view(1);
  if (block) {
    // a unit cube projects 1.41 wide and 1.57 tall; shaped blocks taller or wider than a cube (doors) shrink to fit
    float k = std::max(1.f, std::max((hi.x - lo.x) / 1.45f, (hi.y - lo.y) / 1.62f));
    if (k > 1.001f) { vec3 c = (lo + hi) * 0.5f; view = glm::scale(mat4(1), vec3(1 / (0.84f * k))) * glm::translate(mat4(1), vec3(-c.x, -c.y, 0)); }
    else view = glm::translate(mat4(1), vec3(0, -0.02f, 0)) * glm::scale(mat4(1), vec3(1 / 0.84f));
  } else {
    float ext = std::max(hi.x - lo.x, hi.y - lo.y) * 0.5f / 0.9f;
    vec3 c = (lo + hi) * 0.5f;
    view = glm::scale(mat4(1), vec3(1 / std::max(ext, 1e-3f))) * glm::translate(mat4(1), vec3(-c.x, -c.y, 0));
  }
  float zr = std::max(std::abs(lo.z), std::abs(hi.z)) + 1;
  mat4 proj = glm::ortho(-1.f, 1.f, -1.f, 1.f, -zr * 4, zr * 4);
  return proj * view;
}

void ItemIcons::render3D(const TileSet& ts, std::vector<u8>& px, const std::vector<std::string>* only) {
  if (!voxelRenderer().init()) return;
  const Registry& R = reg();
  const int SS = size * 2;                      // supersampled render size
  GLint prevFbo = 0, prevVp[4]; glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &prevFbo); glGetIntegerv(GL_VIEWPORT, prevVp);
  GLuint srcTex, depth, src, dst;
  glGenTextures(1, &srcTex); glBindTexture(GL_TEXTURE_2D, srcTex);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, SS, SS, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glGenRenderbuffers(1, &depth); glBindRenderbuffer(GL_RENDERBUFFER, depth); glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, SS, SS);
  glGenFramebuffers(1, &src); glBindFramebuffer(GL_FRAMEBUFFER, src);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, srcTex, 0);
  glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depth);
  bool ok = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
  glGenFramebuffers(1, &dst); glBindFramebuffer(GL_FRAMEBUFFER, dst);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
  ok = ok && glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
  if (ok) {
    glDisable(GL_SCISSOR_TEST); glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glDepthMask(GL_TRUE);
    glEnable(GL_CULL_FACE); glCullFace(GL_BACK); glFrontFace(GL_CCW);
    std::vector<std::string> keys; keys.reserve(R.items.size());
    if (only) keys = *only; else for (auto& it : R.items) keys.push_back(it.key);
    std::vector<int> drawn;   // (the cells drawn now: only they are un-premultiplied below, the others were before)
    ThreadPool* pool = app().pool.get();
    const size_t BATCH = 48;
    std::vector<std::unique_ptr<VoxelModel>> models(BATCH);
    VoxelMeshGL gm;
    for (size_t b0 = 0; b0 < keys.size(); b0 += BATCH) {
      size_t nb = std::min(BATCH, keys.size() - b0);
      for (auto& m : models) m = std::make_unique<VoxelModel>();
      // build the batch on the workers, the main thread helping
      std::atomic<size_t> next{0};
      auto work = [&]() { for (size_t i; (i = next++) < nb;) buildItemModel(lowPolyArmourItemKey(keys[b0 + i]), *models[i]); };   // (in the look's own models)
      int helpers = pool ? std::min(pool->threads(), 3) : 0;
      std::atomic<int> running{helpers};
      for (int h = 0; h < helpers; h++) pool->submit([&]() { work(); running--; }, -100.f);
      work();
      while (running > 0) std::this_thread::yield();   // every helper is out before the batch's state goes
      for (size_t i = 0; i < nb; i++) {
        VoxelModel& m = *models[i];
        if (m.data.verts.empty()) continue;
        gm.upload(m.data);
        mat4 M; const mat4 PV = iconMatrices(m, M);
        glBindFramebuffer(GL_FRAMEBUFFER, src);
        glViewport(0, 0, SS, SS);
        glClearColor(0, 0, 0, 0); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        voxelRenderer().beginNeutral(PV);
        voxelRenderer().draw(gm, M);
        // into the atlas (rows there run top-down like the image; GL's run bottom-up, so flip)
        auto sit = slot.find(keys[b0 + i]);
        if (sit == slot.end()) continue;
        int s = sit->second;
        drawn.push_back(s);
        int x = (s % cols) * size, y = (s / cols) * size;
        glBindFramebuffer(GL_READ_FRAMEBUFFER, src); glBindFramebuffer(GL_DRAW_FRAMEBUFFER, dst);
        glBlitFramebuffer(0, 0, SS, SS, x, y + size, x + size, y, GL_COLOR_BUFFER_BIT, GL_LINEAR);
      }
    }
    gm.release();
    voxelRenderer().end();
    // undo the dark fringe left by blending the edges with the clear colour (un-premultiply)
    // (read back through the atlas's own framebuffer: that works on every GL and GL ES; glGetTexImage doesn't exist on
    // ES, and the stand-in for it there needs ES 3.1, so on an ES 3.0 phone it read nothing and the atlas, and its cache,
    // came out blank: counts and tooltips but no pictures)
    px.assign((size_t)atlasW * atlasH * 4, 0);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, dst);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, atlasW, atlasH, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
    bool any = false;
    for (size_t k = 3; k < px.size() && !any; k += 4) any = px[k] != 0;
    if (!any) {   // nothing came back: keep what was drawn on the GPU as it is, and cache nothing
      DQ_WARN("icons: the drawn icons couldn't be read back; they're kept as drawn (not cached)");
      px.clear();
      glBindTexture(GL_TEXTURE_2D, tex);
      glGenerateMipmap(GL_TEXTURE_2D);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 3);
    } else {
    glBindTexture(GL_TEXTURE_2D, tex);
    // (read back row for row as the atlas's texture holds them: a cell's rows from its slot's top)
    for (int sl : drawn) {
      const int x0 = (sl % cols) * size, y0 = (sl / cols) * size;
      for (int y = y0; y < y0 + size; y++) for (int x = x0; x < x0 + size; x++) {
        const size_t k = ((size_t)y * atlasW + x) * 4;
        u8 a = px[k + 3];
        if (a > 0 && a < 255) for (int c = 0; c < 3; c++) px[k + c] = (u8)std::min(255, px[k + c] * 255 / a);
      }
    }
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, atlasW, atlasH, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
    if (const char* dump = std::getenv("DQ_ICON_DUMP")) {   // a look at the atlas (development)
      savePng(dump, atlasW, atlasH, px.data());
      json sl = json::object(); for (auto& [k, v] : slot) sl[k] = v;
      writeJson(std::string(dump) + ".json", sl, false);
    }
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 3);
    }
  } else DQ_WARN("icons: no framebuffer, keeping flat icons");
  glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)prevFbo);
  glViewport(prevVp[0], prevVp[1], prevVp[2], prevVp[3]);
  glDeleteFramebuffers(1, &src); glDeleteFramebuffers(1, &dst); glDeleteRenderbuffers(1, &depth); glDeleteTextures(1, &srcTex);
  glDisable(GL_DEPTH_TEST); glDisable(GL_CULL_FACE);
  (void)ts;
}

static IconRef refFor(unsigned tex, int i, int cols, int size, int w, int h) {
  IconRef r; r.tex = (void*)(uintptr_t)tex;
  float x = (float)(i % cols) * size, y = (float)(i / cols) * size;
  r.uv0 = vec2(x / w, y / h); r.uv1 = vec2((x + size) / w, (y + size) / h);
  return r;
}
IconRef ItemIcons::get(const std::string& key) const {
  auto it = slot.find(key);
  if (it == slot.end() || !tex) return {};
  return refFor(tex, it->second, cols, size, atlasW, atlasH);
}
IconRef ItemIcons::dynamic(const std::string& key) {
  auto it = dynSlot.find(key);
  const int N = dynCols * dynCols, S = size, W = dynCols * S;
  if (it != dynSlot.end()) return it->second < 0 ? IconRef{} : refFor(dynTex, it->second, dynCols, S, W, W);
  // a couple of new ones a frame
  const double now = app().time;
  if (now != dynFrame) { dynFrame = now; dynMade = 0; }
  if (dynMade >= 2 || !voxelRenderer().init()) return {};
  dynMade++;
  VoxelModel m;
  if (!buildItemModel(lowPolyArmourItemKey(key), m) || m.data.verts.empty()) { dynSlot[key] = -1; return {}; }
  if (!dynTex) {
    std::vector<u8> zero((size_t)W * W * 4, 0);
    dynTex = makeTexRGBA(W, W, zero.data(), false, false);
    dynKeys.assign(N, "");
  }
  const int slotI = dynNext; dynNext = (dynNext + 1) % N;   // round and round: the oldest goes
  if (!dynKeys[slotI].empty()) dynSlot.erase(dynKeys[slotI]);
  dynKeys[slotI] = key;
  const int SS = S * 2;
  GLint prevFbo = 0, prevVp[4]; glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &prevFbo); glGetIntegerv(GL_VIEWPORT, prevVp);
  GLboolean sc = glIsEnabled(GL_SCISSOR_TEST), bl = glIsEnabled(GL_BLEND), dt = glIsEnabled(GL_DEPTH_TEST), cf = glIsEnabled(GL_CULL_FACE);
  GLuint srcTex, depth, src, dst;
  glGenTextures(1, &srcTex); glBindTexture(GL_TEXTURE_2D, srcTex);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, SS, SS, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glGenRenderbuffers(1, &depth); glBindRenderbuffer(GL_RENDERBUFFER, depth); glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, SS, SS);
  glGenFramebuffers(1, &src); glBindFramebuffer(GL_FRAMEBUFFER, src);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, srcTex, 0);
  glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depth);
  glGenFramebuffers(1, &dst); glBindFramebuffer(GL_FRAMEBUFFER, dst);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, dynTex, 0);
  bool ok = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
  if (ok) {
    VoxelMeshGL gm; gm.upload(m.data);
    mat4 rot(1); rot = glm::rotate(rot, 0.32f, vec3(1, 0, 0)); rot = glm::rotate(rot, -0.55f, vec3(0, 1, 0));   // as render3D turns items
    const mat4 M = rot * m.matrix();
    vec3 lo(1e9f), hi(-1e9f);
    for (int c = 0; c < 8; c++) { vec3 p = vec3(M * vec4(c & 1 ? m.size.x : 0, c & 2 ? m.size.y : 0, c & 4 ? m.size.z : 0, 1)); lo = glm::min(lo, p); hi = glm::max(hi, p); }
    const float ext = std::max(hi.x - lo.x, hi.y - lo.y) * 0.5f / 0.9f; const vec3 c = (lo + hi) * 0.5f;
    const mat4 view = glm::scale(mat4(1), vec3(1 / std::max(ext, 1e-3f))) * glm::translate(mat4(1), vec3(-c.x, -c.y, 0));
    const float zr = std::max(std::abs(lo.z), std::abs(hi.z)) + 1;
    const mat4 proj = glm::ortho(-1.f, 1.f, -1.f, 1.f, -zr * 4, zr * 4);
    glDisable(GL_SCISSOR_TEST); glDisable(GL_BLEND); glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glDepthMask(GL_TRUE);
    glEnable(GL_CULL_FACE); glCullFace(GL_BACK); glFrontFace(GL_CCW);
    glBindFramebuffer(GL_FRAMEBUFFER, src); glViewport(0, 0, SS, SS);
    glClearColor(0, 0, 0, 0); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    voxelRenderer().beginNeutral(proj * view); voxelRenderer().draw(gm, M); voxelRenderer().end();
    const int x = (slotI % dynCols) * S, y = (slotI / dynCols) * S;
    glBindFramebuffer(GL_READ_FRAMEBUFFER, src); glBindFramebuffer(GL_DRAW_FRAMEBUFFER, dst);
    glBlitFramebuffer(0, 0, SS, SS, x, y + S, x + S, y, GL_COLOR_BUFFER_BIT, GL_LINEAR);
    gm.release();
  }
  glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)prevFbo); glViewport(prevVp[0], prevVp[1], prevVp[2], prevVp[3]);
  glDeleteFramebuffers(1, &src); glDeleteFramebuffers(1, &dst); glDeleteRenderbuffers(1, &depth); glDeleteTextures(1, &srcTex);
  if (sc) glEnable(GL_SCISSOR_TEST); else glDisable(GL_SCISSOR_TEST);
  if (bl) glEnable(GL_BLEND); else glDisable(GL_BLEND);
  if (dt) glEnable(GL_DEPTH_TEST); else glDisable(GL_DEPTH_TEST);
  if (cf) glEnable(GL_CULL_FACE); else glDisable(GL_CULL_FACE);
  if (!ok) { dynSlot[key] = -1; return {}; }
  dynSlot[key] = slotI;
  return refFor(dynTex, slotI, dynCols, S, W, W);
}

IconRef ItemIcons::tile(int t) const {
  if (!tileTex || t < 0 || t >= tileCount) return {};
  return refFor(tileTex, t, tileCols, tileSize, tileW, tileH);
}
void ItemIcons::release() {
  if (tex) { glDeleteTextures(1, (GLuint*)&tex); tex = 0; }
  if (tileTex) { glDeleteTextures(1, (GLuint*)&tileTex); tileTex = 0; }
  slot.clear();
  dynSlot.clear(); std::fill(dynKeys.begin(), dynKeys.end(), std::string());   // (made again when next asked: the look may have changed)
}

} // namespace dq
