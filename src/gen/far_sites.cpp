// gen/far_sites.cpp — see far_sites.h.
#include "gen/far_sites.h"
#include "gen/far_life.h"
#include "common/noise.h"
#include <algorithm>
#include <cmath>

namespace dq {

namespace {
constexpr float TAU_S = 6.28318531f;
float unitOf(u32 h) { return (float)(h & 0xFFFFFF) / 16777216.f; }
// (a cell's own numbers: every sign of its place its own, so no two cells mirror each other)
u64 smix(u64 z) { z += 0x9E3779B97F4A7C15ull; z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull; z = (z ^ (z >> 27)) * 0x94D049BB133111EBull; return z ^ (z >> 31); }
u32 cellHash(i32 seed, int i, int j, u32 salt) { return (u32)(smix(smix(smix((u64)(u32)seed ^ ((u64)salt << 32)) ^ (u64)(u32)i) ^ ((u64)(u32)j << 17)) >> 32); }
std::string pickKind(const json& kinds, u32 h) {
  double sum = 0;
  for (auto& [k, w] : kinds.items()) if (w.is_number()) sum += w.get<double>();
  double r = unitOf(h) * sum;
  std::string last;
  for (auto& [k, w] : kinds.items()) { if (!w.is_number()) continue; last = k; if (r < w.get<double>()) return k; r -= w.get<double>(); }
  return last.empty() ? std::string("outpost") : last;
}
float lerpR(const json& a, float f, float lo, float hi) {
  if (a.is_array() && a.size() >= 2) { lo = a[0].get<float>(); hi = a[1].get<float>(); }
  return lo + (hi - lo) * f;
}
}  // namespace

std::string farSiteId(const FarSite& s) { return std::to_string(s.x) + "," + std::to_string(s.z); }

const json& farSiteInfo(const std::string& kind) {
  static const json none = json::object();
  const json& T = farLifeTable();
  if (!T.contains("sites") || !T["sites"].contains("kindsInfo") || !T["sites"]["kindsInfo"].contains(kind)) return none;
  return T["sites"]["kindsInfo"][kind];
}

void farSitesIn(const json& spec, int padX, int padZ, int x0, int z0, int x1, int z1, const std::function<bool(int, int)>& onLand,
                std::vector<FarSite>& out, const std::function<bool(int, int)>* inSight) {
  if (!spec.is_object() || !spec.contains("kinds")) return;
  const int cell = std::max(64, spec.value("cell", 168)), margin = std::clamp(spec.value("margin", 30), 0, cell / 3);
  const double chance = spec.value("chance", 0.6);
  const i32 seed = (i32)spec.value("seed", 0u);
  const json kinds = spec["kinds"], first = spec.value("first", json::object()), second = spec.value("second", json::object());
  // the second site's cell: one of the eight round the landing ground's
  static const int NB[8][2] = {{1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}, {0, -1}, {1, -1}};
  const u32 hs = cellHash(seed, 0, 0, 0x5EC0);
  const int si = NB[hs % 8][0], sj = NB[hs % 8][1];
  // (a site lies within a cell of its own: the cells one further out are asked too)
  const int i0 = (int)std::floor((double)(x0 - padX) / cell + 0.5) - 1, i1 = (int)std::floor((double)(x1 - padX) / cell + 0.5) + 1;
  const int j0 = (int)std::floor((double)(z0 - padZ) / cell + 0.5) - 1, j1 = (int)std::floor((double)(z1 - padZ) / cell + 0.5) + 1;
  for (int j = j0; j <= j1; j++) for (int i = i0; i <= i1; i++) {
    const u32 h = cellHash(seed, i, j, 0x517E5);
    FarSite s; s.h = cellHash(seed, i, j, 0xFACE); bool have = false;
    {   // (where this cell's site can lie at all: nothing asked of the land for a cell whose site can't be in the box)
      const bool f0 = i == 0 && j == 0, f1 = i == si && j == sj;
      const int reach = f0 ? (int)lerpR(first.value("dist", json()), 1.f, 46, 76) + 1 : f1 ? (int)lerpR(second.value("dist", json()), 1.f, 120, 230) + 1 : 0;
      const int lx0 = f0 || f1 ? padX - reach : padX + (int)std::lround((i - 0.5) * cell) + margin, lx1 = f0 || f1 ? padX + reach : lx0 + cell - 2 * margin;
      const int lz0 = f0 || f1 ? padZ - reach : padZ + (int)std::lround((j - 0.5) * cell) + margin, lz1 = f0 || f1 ? padZ + reach : lz0 + cell - 2 * margin;
      if (lx1 < x0 || lx0 > x1 || lz1 < z0 || lz0 > z1) continue;
      if (!f0 && !f1 && unitOf(h) >= chance) continue;
    }
    if (i == 0 && j == 0) {   // the first: a beacon in sight of where you come down
      s.order = 0; s.kind = first.value("kind", std::string("beacon"));
      for (int pass = inSight ? 0 : 1; pass < 2 && !have; pass++)   // (in sight of the landing ground if it can be; else anywhere near)
        for (int t = 0; t < 32 && !have; t++) {
          const float a = unitOf(cellHash(seed, t, 1, 0xF125)) * TAU_S, d = lerpR(first.value("dist", json()), unitOf(cellHash(seed, t, 2, 0xF125)), 46, 76);
          s.x = padX + (int)std::lround(std::cos(a) * d); s.z = padZ + (int)std::lround(std::sin(a) * d);
          have = onLand(s.x, s.z) && (pass == 1 || (*inSight)(s.x, s.z));
        }
    } else if (i == si && j == sj) {   // the second: a few minutes' walk out, toward its cell
      s.order = 1; s.kind = pickKind(kinds, cellHash(seed, i, j, 0x4B1D));
      const float base = std::atan2((float)j, (float)i);
      for (int t = 0; t < 32 && !have; t++) {
        const float a = base + (unitOf(cellHash(seed, t, 3, 0xF125)) - 0.5f) * (t < 16 ? 0.6f : 2.4f), d = lerpR(second.value("dist", json()), unitOf(cellHash(seed, t, 4, 0xF125)), 120, 230);
        s.x = padX + (int)std::lround(std::cos(a) * d); s.z = padZ + (int)std::lround(std::sin(a) * d);
        have = onLand(s.x, s.z);
      }
    } else {
      if (unitOf(h) >= chance) continue;
      s.kind = pickKind(kinds, cellHash(seed, i, j, 0x4B1D));
      const int cx = padX + (int)std::lround((i - 0.5) * cell), cz = padZ + (int)std::lround((j - 0.5) * cell);
      for (int t = 0; t < 6 && !have; t++) {
        s.x = cx + margin + (int)(unitOf(cellHash(seed, i * 8 + t, j, 0xC311)) * (cell - 2 * margin));
        s.z = cz + margin + (int)(unitOf(cellHash(seed, i, j * 8 + t, 0xC312)) * (cell - 2 * margin));
        have = onLand(s.x, s.z);
      }
    }
    if (have && s.x >= x0 && s.x <= x1 && s.z >= z0 && s.z <= z1) out.push_back(s);
  }
}

// ---- the crashed hull's shape ----
float farHullHalfWidth(float t) {
  static const float T[7] = {5.6f, 4.6f, 3.2f, 1.0f, -1.5f, -3.6f, -5.4f}, W[7] = {0.15f, 0.9f, 1.45f, 1.7f, 1.75f, 1.6f, 1.5f};
  if (t >= T[0]) return W[0];
  for (int k = 0; k < 6; k++) if (t >= T[k + 1]) return W[k] + (W[k + 1] - W[k]) * (T[k] - t) / (T[k] - T[k + 1]);
  return W[6];
}
float farHullMidY(float t) { return 0.95f - 0.1f * t; }

// ---- building one ----
void buildFarSite(const FarSite& s, const json& spec, SiteWriter& W) {
  const Registry& R = reg();
  auto B = [&](const std::string& k, const char* or_ = "stone") { const BlockId b = R.blockId(k); return b ? b : R.blockId(or_); };
  const BlockId AIRB = 0, SHELL = B("far_shell"), DECK = B("sk_carbon_deck"), EDGE = B("sk_hazard_deck", "sk_carbon_deck");
  const json& info = farSiteInfo(s.kind);
  const json loot = info.value("loot", json::array());
  auto rnd = [&](int k) { return unitOf(hash32((i32)s.h, k, s.x, s.z)); };
  const int m16 = (int)(s.h % 16);
  const float a = m16 * (TAU_S / 16.f);
  const float dx = std::cos(a), dz = std::sin(a);   // its facing (the shell's own: render/mesh_sites.cpp turns it the same)
  auto facing4 = [](float ax, float az) { return std::fabs(ax) > std::fabs(az) ? (ax > 0 ? 1 : 3) : (az > 0 ? 0 : 2); };
  const int h = W.ground(s.x, s.z);
  if (h < 2 || h > 240) return;
  int nCrate = 0;
  auto crate = [&](int x, int y, int z, const char* block, u8 meta) {
    W.put(x, y, z, B(block, "sk_cargo_crate"), meta);
    json items = json::array(); for (int i = 0; i < 27; i++) items.push_back(nullptr);
    json e = {{"type", "chest"}, {"items", items}};
    if (!loot.empty()) e["farLoot"] = loot[(size_t)nCrate % loot.size()];
    nCrate++;
    W.be(x, y, z, std::move(e));
  };
  auto clear = [&](int r, int up, int floorY) {
    for (int z = -r; z <= r; z++) for (int x = -r; x <= r; x++) if (x * x + z * z <= r * r + r) for (int y = floorY + 1; y <= floorY + up; y++) W.put(s.x + x, y, s.z + z, AIRB, 0);
  };
  auto onGround = [&](int x, int z, BlockId b, u8 meta) { const int g = W.ground(x, z); W.put(x, g + 1, z, b, meta); return g + 1; };
  auto pad = [&](int r, bool round, int floorY) {   // a deck floor, its foundation down to the land
    for (int z = -r; z <= r; z++) for (int x = -r; x <= r; x++) {
      if (round && x * x + z * z > (r + 0.5f) * (r + 0.5f)) continue;
      const bool edge = round ? x * x + z * z > (r - 0.6f) * (r - 0.6f) : (std::abs(x) == r || std::abs(z) == r);
      const int g = W.ground(s.x + x, s.z + z);
      for (int y = std::max(1, std::min(g, floorY) - 1); y < floorY; y++) W.put(s.x + x, y, s.z + z, DECK, 0);
      W.put(s.x + x, floorY, s.z + z, edge ? EDGE : DECK, 0);
    }
  };
  const std::string rock = spec.value("rock", std::string("far_rock_basalt")), boulder = spec.value("boulder", std::string());

  if (s.kind == "outpost") {   // an abandoned shelter: a dome over a deck floor, its door to its facing, its locker at the back
    const float R0 = FAR_DOME_R;
    clear(5, 7, h);
    pad(5, true, h);
    for (int z = -5; z <= 5; z++) for (int x = -5; x <= 5; x++) {
      const float d = std::hypot((float)x, (float)z), along = x * dx + z * dz, lat = -x * dz + z * dx;
      const bool door = along > 0 && std::fabs(lat) < 1.1f;
      if (d >= R0 - 1.f && d < R0 + 0.3f) for (int y = h + 1; y <= h + 2; y++) if (!door) W.put(s.x + x, y, s.z + z, SHELL, 0);
      if (d >= R0 - 2.2f && d < R0 + 0.3f) W.put(s.x + x, h + 3, s.z + z, SHELL, 0);
      if (d < R0 - 2.2f) W.put(s.x + x, h + 4, s.z + z, SHELL, 0);
    }
    W.put(s.x, h + 1, s.z, B("far_site_dome"), (u8)m16);
    const int lx = s.x - (int)std::lround(dx * 2), lz = s.z - (int)std::lround(dz * 2);
    crate(lx, h + 1, lz, "sk_kit_locker", (u8)facing4(dx, dz));
    const int cx = s.x + (int)std::lround(-dz * 2), cz = s.z + (int)std::lround(dx * 2);
    W.put(cx, h + 1, cz, B("sk_galley_counter", "sk_cargo_crate"), (u8)facing4(dz, -dx));
    return;
  }
  if (s.kind == "beacon") {   // a relay mast and its console
    clear(3, 9, h);
    pad(1, false, h);
    W.put(s.x, h + 1, s.z, B("far_site_mast"), (u8)m16);
    for (int y = h + 2; y <= h + 7; y++) W.put(s.x, y, s.z, SHELL, 0);
    const int cx = s.x + (int)std::lround(dx * 2.6f), cz = s.z + (int)std::lround(dz * 2.6f);
    onGround(cx, cz, B("far_signal_booster"), (u8)facing4(dx, dz));
    return;
  }
  if (s.kind == "depot") {   // sealed crates on a pad, a sensor mast and its lights
    clear(4, 6, h);
    pad(3, false, h);
    crate(s.x - 2, h + 1, s.z - 2, "sk_bulk_crate", 0); crate(s.x - 2, h + 2, s.z - 2, "sk_cargo_crate", 1);
    crate(s.x + 2, h + 1, s.z - 2, "sk_cargo_crate", 2);
    crate(s.x - 2, h + 1, s.z + 2, "sk_cargo_crate", 3);
    if (rnd(5) < 0.5f) crate(s.x + 1, h + 1, s.z + 2, "sk_bulk_crate", 1);
    W.put(s.x + 3, h + 1, s.z + 3, B("sk_sensor_mast", "iron_bars"), 0);
    W.put(s.x - 3, h + 1, s.z + 3, B("sk_nav_light_green", "torch"), 0);
    W.put(s.x + 3, h + 1, s.z - 3, B("sk_nav_light_red", "torch"), 0);
    return;
  }
  if (s.kind == "monolith") {   // a lit slab in a ring of broken pillars, an offering at its foot
    clear(4, 8, h);
    W.put(s.x, h + 1, s.z, B("far_site_monolith"), (u8)m16);
    for (int y = h + 2; y <= h + 8; y++) W.put(s.x, y, s.z, SHELL, 0);
    for (int l : {-1, 1}) for (int y = h + 1; y <= h + 5; y++) W.put(s.x + (int)std::lround(-dz * l), y, s.z + (int)std::lround(dx * l), SHELL, 0);   // (its breadth)
    const int n = 5 + (int)(rnd(1) * 3);
    for (int k = 0; k < n; k++) {
      const float b = a + TAU_S * k / n + (rnd(10 + k) - 0.5f) * 0.4f, r = 5.f + rnd(20 + k) * 1.5f;
      const int px = s.x + (int)std::lround(std::cos(b) * r), pz = s.z + (int)std::lround(std::sin(b) * r);
      const std::string& kk = (!boulder.empty() && rnd(30 + k) < 0.35f) ? boulder : rock;
      onGround(px, pz, B(kk, "cobblestone"), 0);
    }
    crate(s.x + (int)std::lround(dx * 2), W.ground(s.x + (int)std::lround(dx * 2), s.z + (int)std::lround(dz * 2)) + 1, s.z + (int)std::lround(dz * 2), "sk_cargo_crate", (u8)facing4(-dx, -dz));
    return;
  }
  if (s.kind == "cave") {   // dug into the ground: a sloping way down to a room, lamps at its mouth and in it
    const float sx = -dz, sz = dx;
    for (int k = 0; k <= 9; k++) {   // the way down, three wide
      const int fy = h - (int)std::lround(k * 0.7f);
      for (int l = -1; l <= 1; l++) {
        const int x = s.x + (int)std::lround(dx * k + sx * l), z = s.z + (int)std::lround(dz * k + sz * l);
        for (int y = fy + 1; y <= fy + 3; y++) W.put(x, y, z, AIRB, 0);
      }
    }
    const int fy = h - 7, rx = s.x + (int)std::lround(dx * 12), rz = s.z + (int)std::lround(dz * 12);
    for (int z = -3; z <= 3; z++) for (int x = -3; x <= 3; x++) for (int y = fy + 1; y <= fy + 3; y++) W.put(rx + x, y, rz + z, AIRB, 0);
    for (int k = 10; k <= 12; k++) for (int l = -1; l <= 1; l++)   // (the way meeting the room)
      for (int y = fy + 1; y <= fy + 3; y++) W.put(s.x + (int)std::lround(dx * k + sx * l), y, s.z + (int)std::lround(dz * k + sz * l), AIRB, 0);
    W.put(rx, fy + 4, rz, B("sk_ceiling_light", "glowstone"), 0);
    crate(rx + (int)std::lround(dx * 2 + sx * 2), fy + 1, rz + (int)std::lround(dz * 2 + sz * 2), "sk_cargo_crate", (u8)facing4(-dx, -dz));
    crate(rx + (int)std::lround(dx * 2 - sx * 2), fy + 1, rz + (int)std::lround(dz * 2 - sz * 2), "sk_bulk_crate", (u8)facing4(-dx, -dz));
    for (int l : {-2, 2}) onGround(s.x + (int)std::lround(sx * l - dx), s.z + (int)std::lround(sz * l - dz), B("sk_nav_light_green", "torch"), 0);
    return;
  }
  if (s.kind == "wreck") {   // a little probe broken on landing, its plates about, its locker
    clear(2, 4, h);
    crate(s.x, h + 1, s.z, "sk_cargo_crate", (u8)facing4(dx, dz));
    const int n = 3 + (int)(rnd(2) * 2);
    for (int k = 0; k < n; k++) {
      const float b = a + 1.f + TAU_S * k / n, r = 2.5f + rnd(40 + k) * 2.5f;
      onGround(s.x + (int)std::lround(std::cos(b) * r), s.z + (int)std::lround(std::sin(b) * r), B(k % 2 ? "lander_wreck" : "crashed_probe", "iron_bars"), 0);
    }
    return;
  }
  if (s.kind == "pod") {   // a supply pod come down at a slant, its hatch open, its locker before it
    clear(3, 5, h);
    W.put(s.x, h + 1, s.z, B("far_site_pod"), (u8)m16);
    W.put(s.x, h + 2, s.z, SHELL, 0);
    const int lx = s.x + (int)std::lround(dx * 2.2f), lz = s.z + (int)std::lround(dz * 2.2f);
    crate(lx, W.ground(lx, lz) + 1, lz, "sk_kit_locker", (u8)facing4(dx, dz));
    return;
  }
  if (s.kind == "crash") {   // a broken hull, nose in the ground, a furrow of its plates behind it, its cargo pods
    clear(7, 6, h);
    const float sx = -dz, sz = dx;
    for (int z = -7; z <= 7; z++) for (int x = -7; x <= 7; x++) {
      const float t = x * dx + z * dz, l = x * sx + z * sz;
      if (t < -5.4f || t > 5.6f) continue;
      const float w = farHullHalfWidth(t), mid = farHullMidY(t);
      for (int y = h - 1; y <= h + 4; y++) {
        if (x == 0 && z == 0 && y == h + 1) continue;
        const float u = (y + 0.5f) - (h + 1);
        const float e = (l / w) * (l / w) + ((u - mid) / (w * FAR_HULL_SQUASH)) * ((u - mid) / (w * FAR_HULL_SQUASH));
        if (e < 0.72f) { const BlockId was = W.get(s.x + x, y, s.z + z); if (!was || !R.tSolid[was] || R.tOrganic[was]) W.put(s.x + x, y, s.z + z, SHELL, 0); }
      }
    }
    W.put(s.x, h + 1, s.z, B("far_site_hull"), (u8)m16);
    for (int k = 0; k < 5; k++) {   // its plates strewn back along the way it came down
      const float t = -7.f - k * 2.2f - rnd(50 + k) * 1.5f, l = (rnd(60 + k) - 0.5f) * 5.f;
      onGround(s.x + (int)std::lround(dx * t + sx * l), s.z + (int)std::lround(dz * t + sz * l), B("crashed_hull", "iron_bars"), 0);
    }
    for (int k = 0; k < 3; k++) {
      const float t = -6.5f - k * 1.2f, l = (k % 2 ? 1.f : -1.f) * (2.5f + k * 0.5f);
      const int x = s.x + (int)std::lround(dx * t + sx * l), z = s.z + (int)std::lround(dz * t + sz * l);
      crate(x, W.ground(x, z) + 1, z, k == 2 ? "sk_bulk_crate" : "sk_cargo_crate", (u8)(k & 3));
    }
    return;
  }
}

}  // namespace dq
