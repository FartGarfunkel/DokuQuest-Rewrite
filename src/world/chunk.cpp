#include "world/chunk.h"
#include <algorithm>
#include <cstring>
#include "sim/blockinfo.h"
#include "world/land.h"

namespace dq {

Section* Chunk::ensure(int sy) {
  if (!secs[sy]) {
    secs[sy] = std::make_unique<Section>();
    std::memset(secs[sy]->light, airLight[sy], sizeof(secs[sy]->light));
    const LightRgb fill = airRgb[sy];
    for (LightRgb& r : secs[sy]->rgb) r = fill;
  }
  return secs[sy].get();
}

void Chunk::set(int x, int y, int z, BlockId id, u8 meta) {
  if ((unsigned)y >= DIM_H) return;
  Section* s = secs[y >> 4].get();
  if (!s) { if (id == AIR && meta == 0) return; s = ensure(y >> 4); }
  int i = secIdx(x, y & 15, z);
  BlockId old = s->blocks[i];
  if (old == AIR && id != AIR) s->solidCount++;
  else if (old != AIR && id == AIR) s->solidCount--;
  s->blocks[i] = id; s->meta[i] = meta; s->carve[i] = 0; s->coat[i] = 0;   // carve and snow coat belong to this block, never the next one
  int hi = z * 16 + x;
  if (id != AIR) { if (y + 1 > maxY) maxY = y + 1; if (y > heightMap[hi]) heightMap[hi] = (u8)y; }
  else if (y == heightMap[hi]) { int yy = y; while (yy > 0 && get(x, yy, z) == AIR) yy--; heightMap[hi] = (u8)yy; }
}

i8* Chunk::ensureDens(int sy) {
  if (!densS[sy]) { densS[sy] = std::make_unique<i8[]>(4096); std::memset(densS[sy].get(), 0, 4096); }   // (0: nothing stored)
  return densS[sy].get();
}
i8 Chunk::dens(int x, int y, int z) const {
  if ((unsigned)y >= DIM_H) return LAND_OPEN;
  const Section* s = secs[y >> 4].get();
  const int i = secIdx(x, y & 15, z);
  const BlockId id = s ? s->blocks[i] : AIR; const u8 cv = s ? s->carve[i] : 0;
  const i8* d = densS[y >> 4].get();
  return landReconcile(d ? d[i] : 0, d != nullptr, id, cv);
}
void Chunk::setDens(int x, int y, int z, i8 v) {
  if ((unsigned)y >= DIM_H) return;
  if (!densS[y >> 4] && v == dens(x, y, z)) return;   // (what it reads already: no land data needed)
  ensureDens(y >> 4)[secIdx(x, y & 15, z)] = v;
}

void Chunk::recomputeMaxY() {
  maxY = 0;
  for (int z = 0; z < 16; z++) for (int x = 0; x < 16; x++) {
    int y = DIM_H - 1;
    while (y > 0 && get(x, y, z) == AIR) y--;
    heightMap[z * 16 + x] = (u8)y;
    if (get(x, y, z) != AIR && y + 1 > maxY) maxY = y + 1;
  }
}
void Chunk::compact() {
  for (int sy = 0; sy < SECS; sy++) if (secs[sy]) {
    u16 n = 0; for (int i = 0; i < 4096; i++) if (secs[sy]->blocks[i]) n++;
    secs[sy]->solidCount = n;
    if (!n) {
      // an all-air section may only go if its light is uniform too (shade under an overhang, a lit cave)
      const LightRgb* Rgb = secs[sy]->rgb; bool uniform = true;
      for (int i = 1; i < 4096 && uniform; i++) uniform = Rgb[i] == Rgb[0];
      if (uniform) { airRgb[sy] = Rgb[0]; airLight[sy] = lightNibble(Rgb[0]); secs[sy].reset(); }
    }
  }
}

// ---- codec ----
static void putVar(std::vector<u8>& o, u32 n) { while (n >= 128) { o.push_back((u8)((n & 127) | 128)); n >>= 7; } o.push_back((u8)n); }
static bool getVar(const u8*& p, const u8* e, u32& n) { n = 0; int sh = 0; while (p < e) { u8 b = *p++; n |= (u32)(b & 127) << sh; sh += 7; if (!(b & 128)) return true; } return false; }

std::vector<u8> encodeChunk(const Chunk& c) {
  // header: "DQC1" | palette (json) | rle(blocks) | rle(meta) | block entities json | extra json
  std::vector<std::string> palette; std::unordered_map<BlockId, u16> map;
  std::vector<u16> pal(DIM_H * 256);
  int k = 0;
  for (int z = 0; z < 16; z++) for (int x = 0; x < 16; x++) for (int y = 0; y < DIM_H; y++) {
    BlockId id = c.get(x, y, z);
    auto it = map.find(id);
    u16 p;
    if (it == map.end()) { p = (u16)palette.size(); map[id] = p; palette.push_back(reg().block(id).key); } else p = it->second;
    pal[k++] = p;
  }
  std::vector<u8> raw;
  json head; head["palette"] = palette; head["dim"] = c.dim; head["cx"] = c.cx; head["cz"] = c.cz; head["t"] = c.savedAt;

  json be = json::object();
  for (auto& [i, e] : c.blockEntities) { int x = i & 15, z = (i >> 4) & 15, y = i >> 8; be[std::to_string(x) + "," + std::to_string(y) + "," + std::to_string(z)] = e; }
  head["be"] = be;
  if (!c.attach.empty()) {   // attachments (world/attach.h): only when there are some, so a chunk without any saves as before
    json at = json::object();
    for (auto& [i, parts] : c.attach) {
      if (parts.empty()) continue;
      json l = json::array();
      for (const Attachment& a : parts) { json e = json::array({reg().block(a.id).key, a.meta}); if (!a.be.is_null()) e.push_back(a.be); l.push_back(e); }
      at[std::to_string(i & 15) + "," + std::to_string(i >> 8) + "," + std::to_string((i >> 4) & 15)] = l;
    }
    if (!at.empty()) { head["at"] = at; head["atv"] = 1; }
  }
  if (!c.extra.is_null()) head["x"] = c.extra;
  if (!c.placed.empty()) {   // the player-placed cells: sorted, as [start, length] runs (v1)
    std::vector<u16> v(c.placed.begin(), c.placed.end()); std::sort(v.begin(), v.end());
    json r = json::array();
    for (size_t i = 0; i < v.size();) { size_t j = i + 1; while (j < v.size() && v[j] == v[j - 1] + 1) j++; r.push_back(v[i]); r.push_back(j - i); i = j; }
    head["pl"] = {{"v", 1}, {"r", r}};
  }
  if (!c.placeRecs.empty()) {   // where things sit in their cells (world/placement.h): [index, dx, dy, dz, yaw, tiltX, tiltZ] (v1)
    json pr = json::array();
    for (auto& [i, r] : c.placeRecs) pr.push_back(json::array({i, r.dx, r.dy, r.dz, r.yaw, r.tiltX, r.tiltZ}));
    head["pr"] = pr; head["prv"] = 1;
  }
  std::string hs = head.dump();
  putVar(raw, (u32)hs.size()); raw.insert(raw.end(), hs.begin(), hs.end());
  bool wide = palette.size() > 255;
  auto rle = [&](auto getv, bool w) {
    int prev = -1; u32 run = 0;
    auto flush = [&] { if (run) { putVar(raw, run); raw.push_back((u8)(prev & 255)); if (w) raw.push_back((u8)(prev >> 8)); } };
    for (int i = 0; i < DIM_H * 256; i++) { int v = getv(i); if (v == prev) run++; else { flush(); prev = v; run = 1; } }
    flush();
  };
  raw.push_back(wide ? 1 : 0);
  rle([&](int i) { return (int)pal[i]; }, wide);
  rle([&](int i) { int z = i / (16 * DIM_H), x = (i / DIM_H) & 15, y = i % DIM_H; return (int)c.getMeta(x, y, z); }, false);
  rle([&](int i) { int z = i / (16 * DIM_H), x = (i / DIM_H) & 15, y = i % DIM_H; return (int)c.getCarve(x, y, z); }, false);
  rle([&](int i) { int z = i / (16 * DIM_H), x = (i / DIM_H) & 15, y = i % DIM_H; return (int)c.getCoat(x, y, z); }, false);   // trailing: old readers stop after carve
  // the columns' climate (the grass, leaves and water colours): 'C' and 512 bytes, after the coat (old readers stop
  // before it; saves from before it had none, and a loaded chunk came back with every column at its coldest)
  raw.push_back('C'); raw.insert(raw.end(), c.climate.begin(), c.climate.end());
  // a Smooth world's land (world/land.h): 'D', then for each section that has it its index and its 4096 distances as runs
  // (count, value), ended by 0xFF. Classic chunks have none and write nothing (old readers stop before it).
  bool anyDens = false; for (int sy = 0; sy < SECS; sy++) anyDens = anyDens || c.hasDens(sy);
  if (anyDens) {
    raw.push_back('D');
    for (int sy = 0; sy < SECS; sy++) if (const i8* d = c.densSection(sy)) {
      raw.push_back((u8)sy);
      for (int i = 0; i < 4096;) { int j = i + 1; while (j < 4096 && d[j] == d[i]) j++; putVar(raw, (u32)(j - i)); raw.push_back((u8)d[i]); i = j; }
    }
    raw.push_back(0xFF);
  }
  auto z = zCompress(raw.data(), raw.size(), 6);
  std::vector<u8> out = {'D', 'Q', 'C', '1'};
  u32 rs = (u32)raw.size();
  for (int b = 0; b < 4; b++) out.push_back((u8)(rs >> (b * 8)));
  out.insert(out.end(), z.begin(), z.end());
  return out;
}

bool decodeChunk(Chunk& c, const u8* data, size_t n) {
  if (n < 8 || std::memcmp(data, "DQC1", 4) != 0) return false;
  u32 rs = data[4] | data[5] << 8 | data[6] << 16 | (u32)data[7] << 24;
  std::vector<u8> raw;
  if (!zDecompress(data + 8, n - 8, raw, rs)) return false;
  const u8* p = raw.data(); const u8* e = p + raw.size();
  u32 hl; if (!getVar(p, e, hl) || p + hl > e) return false;
  json head;
  try { head = json::parse(std::string((const char*)p, hl)); } catch (...) { return false; }
  p += hl;
  std::vector<BlockId> ids;
  for (auto& k : head["palette"]) ids.push_back(reg().blockId(k.get<std::string>()));
  if (p >= e) return false;
  bool wide = *p++ != 0;
  std::vector<u16> pal(DIM_H * 256);
  std::vector<u8> meta(DIM_H * 256);
  std::vector<u8> carve(DIM_H * 256, 0);
  std::vector<u8> coat(DIM_H * 256, 0);
  auto unrle = [&](auto setv, bool w) {
    int k = 0;
    while (p < e && k < DIM_H * 256) {
      u32 run; if (!getVar(p, e, run)) return false;
      if (p + (w ? 2 : 1) > e) return false;
      int v = *p++; if (w) v |= *p++ << 8;
      for (u32 i = 0; i < run && k < DIM_H * 256; i++) setv(k++, v);
    }
    return k == DIM_H * 256;
  };
  if (!unrle([&](int k, int v) { pal[k] = (u16)v; }, wide)) return false;
  if (!unrle([&](int k, int v) { meta[k] = (u8)v; }, false)) return false;
  if (!unrle([&](int k, int v) { carve[k] = (u8)v; }, false)) return false;
  if (p < e && !unrle([&](int k, int v) { coat[k] = (u8)v; }, false)) std::fill(coat.begin(), coat.end(), 0);   // a short old save has no coat
  if (p < e && *p == 'C' && (size_t)(e - p) >= 1 + c.climate.size()) { std::memcpy(c.climate.data(), p + 1, c.climate.size()); p += 1 + c.climate.size(); }
  if (p < e && *p == 'D') {   // a Smooth world's land (see encodeChunk); a damaged run leaves the rest open
    p++;
    while (p < e && *p != 0xFF) {
      const int sy = *p++;
      if (sy >= SECS) return false;
      i8* d = c.ensureDens(sy);
      int i = 0;
      while (i < 4096 && p < e) { u32 run; if (!getVar(p, e, run) || p >= e) return false; const i8 v = (i8)*p++; for (u32 r = 0; r < run && i < 4096; r++) d[i++] = v; }
      if (i < 4096) return false;
    }
    if (p < e) p++;   // (the 0xFF)
  }
  int k = 0;
  for (int z = 0; z < 16; z++) for (int x = 0; x < 16; x++) for (int y = 0; y < DIM_H; y++, k++) {
    BlockId id = pal[k] < ids.size() ? ids[pal[k]] : AIR;
    if (id || meta[k] || carve[k] || coat[k]) {
      c.set(x, y, z, id, meta[k]);
      if (carve[k]) c.setCarve(x, y, z, carve[k]);
      if (coat[k]) c.setCoat(x, y, z, coat[k]);
    }
  }
  c.blockEntities.clear();
  if (head.contains("be")) for (auto& [pos, ent] : head["be"].items()) {
    auto parts = splitStr(pos, ',');
    if (parts.size() == 3) c.blockEntities[colIdx(std::stoi(parts[0]), std::stoi(parts[1]), std::stoi(parts[2]))] = ent;
  }
  c.attach.clear();
  if (head.contains("at") && head["at"].is_object() && head.value("atv", 0) >= 1) for (auto& [pos, l] : head["at"].items()) {
    auto parts = splitStr(pos, ',');
    if (parts.size() != 3 || !l.is_array()) continue;
    std::vector<Attachment> v;
    for (auto& e : l) {
      if (!e.is_array() || e.size() < 2 || !e[0].is_string()) continue;
      Attachment a; a.id = reg().blockId(e[0].get<std::string>()); a.meta = (u8)e[1].get<int>();
      if (e.size() > 2) a.be = e[2];
      if (a.id && v.size() < (size_t)MAX_ATTACH) v.push_back(std::move(a));   // (a block a mod took away is gone)
    }
    if (!v.empty()) c.attach[colIdx(std::stoi(parts[0]), std::stoi(parts[1]), std::stoi(parts[2]))] = std::move(v);
  }
  if (head.contains("x")) c.extra = head["x"];
  if (auto pl = head.find("pl"); pl != head.end() && pl->is_object() && pl->value("v", 0) == 1 && (*pl)["r"].is_array()) {   // (older saves have none)
    const json& r = (*pl)["r"];
    for (size_t i = 0; i + 1 < r.size(); i += 2) if (r[i].is_number_integer() && r[i + 1].is_number_integer())
      for (int k = r[i].get<int>(), n = r[i + 1].get<int>(), e = std::min(65536, k + n); k < e && k >= 0; k++) c.placed.insert((u16)k);
  }
  if (auto pr = head.find("pr"); pr != head.end() && pr->is_array() && head.value("prv", 0) == 1) {   // where things sit (world/placement.h)
    for (auto& e : *pr) {
      if (!e.is_array() || e.size() < 7) continue;
      const int i = e[0].get<int>(); if (i < 0 || i > 65535) continue;
      PlaceRec r; r.dx = (i8)e[1].get<int>(); r.dy = (i8)e[2].get<int>(); r.dz = (i8)e[3].get<int>(); r.yaw = (u8)e[4].get<int>();
      r.tiltX = (i8)e[5].get<int>(); r.tiltZ = (i8)e[6].get<int>();
      if (!r.empty()) c.placeRecs[(u16)i] = r;
    }
  }
  c.savedAt = head.value("t", (i64)0);
  c.modified = true;
  c.recomputeMaxY();
  return true;
}

} // namespace dq
