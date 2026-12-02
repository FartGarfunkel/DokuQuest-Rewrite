// sim/prop_store.cpp — see prop_store.h
#include "sim/prop_store.h"
#include "core/registry.h"
#include "common/fs.h"
#include "world/world.h"
#include "world/shapes.h"
#include "world/placement.h"
#include <algorithm>
#include <cmath>
#include <map>

namespace dq {
namespace {
// a crate: its tray a hand's depth under the lid's seam (assets/prop_lowpoly.cpp openings(): the seams), not down at the
// bottom of the box where the near wall would hide half of it
PropStore crate(float half, float rimY) { PropStore s; s.x0 = s.z0 = -half; s.x1 = s.z1 = half; s.rimY = rimY; s.floorY = rimY - 0.15f; return s; }
const std::map<std::string, PropStore>& stores() {
  static const std::map<std::string, PropStore> M = [] {
    std::map<std::string, PropStore> m;
    m["cargo_crate"] = crate(0.37f, 0.22f);
    m["wood_crate"] = crate(0.37f, 0.25f);
    for (const char* c : {"container_teal", "container_red", "container_ochre"}) m[c] = crate(0.39f, 0.32f);
    m["bulk_crate"] = crate(0.4f, 0.28f);
    PropStore lk; lk.shelves = true;   // the kit locker: its body x +-0.46, its back at z -0.46, its doors at z 0.34, its top at 0.44
    lk.x0 = -0.4f; lk.x1 = 0.4f; lk.z0 = -0.4f; lk.z1 = 0.33f;
    lk.shelfY[0] = 0.13f; lk.shelfY[1] = -0.17f; lk.shelfY[2] = -0.47f; lk.topY = 0.44f;
    m["kit_locker"] = lk;
    m["cargo_rack"] = lk;   // the cargo rack's cabinet under its frame (assets/prop_ship_fittings.cpp): a kit locker's shelves
    // the data props' stores (data/space/props_space.json "store", tools/port/items_space.py: the furniture themes'
    // crates, lockers and cabinets): a crate [its tray's half width, its lid's seam], a locker [x0, x1, z0, z1 (its open
    // front), its three shelves' tops, the top one first, the underside of its top]
    if (auto j = readJson(dataDir() / "space" / "props_space.json"); j && j->contains("props") && (*j)["props"].is_object())
      for (auto& [name, d] : (*j)["props"].items()) {
        if (!d.contains("store") || !d["store"].is_object()) continue;
        const json& st = d["store"];
        if (st.contains("crate") && st["crate"].is_array() && st["crate"].size() >= 2) m[name] = crate(st["crate"][0].get<float>(), st["crate"][1].get<float>());
        else if (st.contains("locker") && st["locker"].is_array() && st["locker"].size() >= 8) {
          const json& a = st["locker"];
          PropStore L; L.shelves = true; L.x0 = a[0].get<float>(); L.x1 = a[1].get<float>(); L.z0 = a[2].get<float>(); L.z1 = a[3].get<float>();
          for (int k = 0; k < 3; k++) L.shelfY[k] = a[4 + k].get<float>();
          L.topY = a[7].get<float>();
          m[name] = L;
        }
      }
    return m;
  }();
  return M;
}
}  // namespace

const PropStore* propStore(const std::string& lowpoly) { auto it = stores().find(lowpoly); return it == stores().end() ? nullptr : &it->second; }

const PropStore* propStoreAt(World& w, ivec3 at) {
  static std::vector<const PropStore*> byId;   // (per block: the registry is made once)
  static size_t made = 0;
  const Registry& R = reg();
  if (made != R.blocks.size()) {
    byId.assign(R.blocks.size(), nullptr);
    for (size_t i = 1; i < R.blocks.size(); i++) if (R.blocks[i].has("container")) byId[i] = propStore(R.blocks[i].str("lowpoly"));
    made = R.blocks.size();
  }
  const BlockId b = w.getBlock(at.x, at.y, at.z);
  return b < byId.size() ? byId[b] : nullptr;
}

mat4 propStoreMatrix(World& w, ivec3 at) {
  const BlockId b = w.getBlock(at.x, at.y, at.z);
  const WorldShapeNb nb(w, at.x, at.y, at.z);
  const int sink = sinkOffset(b, nb);
  static const float TURN[4] = {0.f, -PI / 2, PI, PI / 2};   // (its back toward -z, +x, +z, -x: render/prop_layer.cpp)
  const mat4 square = glm::rotate(glm::translate(mat4(1), vec3(0.5f, 0.5f + sink / 16.f, 0.5f)), TURN[w.getMeta(at.x, at.y, at.z) & 3], vec3(0, 1, 0));
  const PlaceRec* placed = w.placeRec(at.x, at.y, at.z);
  return placed ? placeRecMatrix(*placed) * square : square;
}

vec3 propStoreSlot(const PropStore& s, int i) {
  const int c = i % s.cols, r = std::min(i / s.cols, s.rows - 1);
  const float x = s.x0 + (c + 0.5f) * (s.x1 - s.x0) / s.cols;
  if (s.shelves) return vec3(x, s.shelfY[std::min(r, 2)], (s.z0 + s.z1) * 0.5f);
  return vec3(x, s.floorY, s.z0 + (r + 0.5f) * (s.z1 - s.z0) / s.rows);
}
vec3 propStoreSlotAim(const PropStore& s, int i) {
  if (!s.shelves) return propStoreSlot(s, i);
  const vec3 c = propStoreSlot(s, i);
  return vec3(c.x, c.y + 0.07f, s.z1 - 0.06f);
}

int propStoreSlotAtRay(const PropStore& s, vec3 o, vec3 d) {
  auto col = [&](float x) { return std::clamp((int)std::floor((x - s.x0) / (s.x1 - s.x0) * s.cols), 0, s.cols - 1); };
  if (!s.shelves) {
    if (std::fabs(d.y) < 1e-6f) return -1;
    auto onTray = [&](float y) -> int {
      const float t = (y - o.y) / d.y;
      if (t <= 0) return -1;
      const vec3 p = o + d * t;
      if (p.x < s.x0 || p.x > s.x1 || p.z < s.z0 || p.z > s.z1) return -1;
      const int r = std::clamp((int)std::floor((p.z - s.z0) / (s.z1 - s.z0) * s.rows), 0, s.rows - 1);
      return r * s.cols + col(p.x);
    };
    if (const int i = onTray(s.floorY); i >= 0) return i;
    return onTray(s.rimY);   // (looked in low over the rim: the spot under where the look comes in)
  }
  // a locker: in by its open front
  if (o.z <= s.z1 || d.z >= -1e-6f) return -1;
  const float t = (s.z1 - o.z) / d.z;
  const vec3 p = o + d * t;
  if (p.x < s.x0 - 0.03f || p.x > s.x1 + 0.03f || p.y < s.shelfY[2] || p.y > s.topY) return -1;
  int r = 2;
  for (int k = 0; k < 3; k++) if (p.y >= s.shelfY[k]) { r = k; break; }
  // where it meets that shelf (or the back, looked into level)
  vec3 q = vec3(s.x0 - 1, 0, 0);
  if (d.y < -1e-6f) { const float t2 = (s.shelfY[r] - o.y) / d.y; q = o + d * t2; }
  if (q.x < s.x0 - 0.5f || q.z < s.z0) { const float t3 = (s.z0 - o.z) / d.z; q = o + d * t3; }
  const int i = r * s.cols + col(q.x);
  return i < s.rows * s.cols ? i : -1;
}

} // namespace dq
