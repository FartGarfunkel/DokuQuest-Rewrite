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

std::string farSiteShell(const std::string& kind) {
  return kind == "outpost" ? "dome" : kind == "crash" ? "hull" : kind == "monolith" ? "monolith" : kind == "beacon" ? "mast" : kind == "pod" ? "pod" : std::string();
}
namespace {
float rowR(const float* ys, const float* rs, float R, float y) {   // (a skin's radius at a height, between its rows)
  if (y < 0 || y > ys[4]) return 0;
  for (int k = 0; k < 4; k++) if (y <= ys[k + 1]) { const float f = (y - ys[k]) / std::max(1e-4f, ys[k + 1] - ys[k]); return R * (rs[k] + (rs[k + 1] - rs[k]) * f); }
  return 0;
}
float segDist(float px, float py, float pz, float ax, float ay, float az, float bx, float by, float bz) {
  const float vx = bx - ax, vy = by - ay, vz = bz - az, wx = px - ax, wy = py - ay, wz = pz - az;
  const float t = std::clamp((vx * wx + vy * wy + vz * wz) / std::max(1e-6f, vx * vx + vy * vy + vz * vz), 0.f, 1.f);
  const float dx = wx - vx * t, dy = wy - vy * t, dz = wz - vz * t;
  return std::sqrt(dx * dx + dy * dy + dz * dz);
}
}  // namespace
bool farShellSolid(const std::string& shell, int facing, float x, float y, float z) {
  const float a = (facing & 15) * (TAU_S / 16.f), dx = std::cos(a), dz = std::sin(a);
  const float t = x * dx + z * dz, l = -x * dz + z * dx;   // (along its facing, and across to its left)
  if (shell == "dome") {
    if (y < 0) return false;
    const float r = std::hypot(x, z);
    if (r >= rowR(FAR_DOME_OY, FAR_DOME_OR, FAR_DOME_R, y) || r <= rowR(FAR_DOME_IY, FAR_DOME_IR, FAR_DOME_RI, y)) return false;
    return !(t > 0 && std::fabs(l) < FAR_DOOR_HALF && y < FAR_DOOR_H);   // (its door)
  }
  if (shell == "hull") {
    if (t < -5.4f || t > 5.9f) return false;
    const float w = farHullHalfWidth(std::min(t, 5.6f)) * (t > 5.6f ? (5.95f - t) / 0.35f : 1.f), u = y - farHullMidY(t);
    if (w <= 0.02f) return false;
    const float cr = std::cos(FAR_HULL_ROLL), sr = std::sin(FAR_HULL_ROLL);
    const float cs = (l * cr + u * sr) / w, sn = (-l * sr + u * cr) / (w * FAR_HULL_SQUASH);
    return cs * cs + sn * sn < 1;
  }
  if (shell == "monolith") {
    if (y < FAR_MONO_FOOT) return false;
    if (y < 0.12f && std::fabs(t) < 1.05f && std::fabs(l) < 1.6f) return true;    // (its lower step)
    if (y < 0.44f && std::fabs(t) < 0.75f && std::fabs(l) < 1.15f) return true;   // (its upper step)
    if (y <= FAR_MONO_SHAFT) return std::fabs(t) < farMonoHalfThick(y) && std::fabs(l) < farMonoHalfWide(y);
    const float k = 1 - (y - FAR_MONO_SHAFT) / FAR_MONO_CAP;
    return k > 0 && std::fabs(t) < farMonoHalfThick(FAR_MONO_SHAFT) * k && std::fabs(l) < farMonoHalfWide(FAR_MONO_SHAFT) * k;
  }
  if (shell == "mast") {   // its three legs, closing to its top
    for (int k = 0; k < 3; k++) {
      const float b = a + TAU_S * k / 3 + 0.5f;
      if (segDist(x, y, z, std::cos(b) * 1.0f, -0.1f, std::sin(b) * 1.0f, std::cos(b) * 0.22f, 7.2f, std::sin(b) * 0.22f) < 0.3f) return true;
    }
    return std::hypot(x, z) < 0.3f && y < 7.7f && y > 0;
  }
  if (shell == "pod") {   // a capsule come down at a slant away from its hatch
    const float ax = -dx * std::sin(0.3f), ay = std::cos(0.3f), az = -dz * std::sin(0.3f);
    const float px = x, py = y + 0.35f, pz = z;
    const float sAx = px * ax + py * ay + pz * az;
    static const float YS[5] = {-0.5f, 0.0f, 1.55f, 2.3f, 2.55f}, RS[5] = {0.35f, 1.0f, 1.0f, 0.45f, 0.0f};
    if (sAx < YS[0] || sAx > YS[4]) return false;
    float R = 0;
    for (int k = 0; k < 4; k++) if (sAx <= YS[k + 1]) { R = RS[k] + (RS[k + 1] - RS[k]) * (sAx - YS[k]) / (YS[k + 1] - YS[k]); break; }
    const float rx = px - ax * sAx, ry = py - ay * sAx, rz = pz - az * sAx;
    return rx * rx + ry * ry + rz * rz < R * R;
  }
  return false;
}
u8 farShellOctants(const std::string& shell, int facing, float x0, float y0, float z0) {
  u8 m = 0;
  for (int i = 0; i < 8; i++) {
    const int ix = i & 1, iy = (i >> 1) & 1, iz = (i >> 2) & 1;
    // (an eighth is solid when most of it is: its middle and a little round it)
    int n = 0;
    for (int s = 0; s < 4; s++) {
      const float ox = 0.25f + (s & 1 ? 0.12f : -0.12f), oz = 0.25f + (s & 2 ? 0.12f : -0.12f);
      n += farShellSolid(shell, facing, x0 + ix * 0.5f + ox, y0 + iy * 0.5f + 0.25f, z0 + iz * 0.5f + oz);
    }
    if (n >= 2) m |= (u8)(1 << i);
  }
  return m;
}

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
  // the land round a floor eased to it over a ring (filled with its own top where it falls away, cut back where it rises):
  // a slope to walk, never a trench's wall
  auto grade = [&](float rPad, int ring, int floorY) {
    const int r1 = (int)std::ceil(rPad) + ring;
    for (int z = -r1; z <= r1; z++) for (int x = -r1; x <= r1; x++) {
      const float d = std::hypot((float)x, (float)z);
      if (d <= rPad || d > rPad + ring) continue;
      const int g = W.ground(s.x + x, s.z + z);
      float f = (d - rPad) / ring; f = f * f * (3 - 2 * f);
      const int top = (int)std::lround(floorY + (g - floorY) * f);
      if (g > top) for (int y = top + 1; y <= g + 3; y++) W.put(s.x + x, y, s.z + z, AIRB, 0);
      else if (g < top) {
        const BlockId fill = W.get(s.x + x, g, s.z + z);
        if (fill && R.tSolid[fill] && !R.tOrganic[fill]) {
          for (int y = g + 1; y <= top; y++) W.put(s.x + x, y, s.z + z, fill, 0);
          for (int y = top + 1; y <= top + 2; y++) W.put(s.x + x, y, s.z + z, AIRB, 0);   // (what stood on the old ground)
        }
      }
    }
  };
  // the shell made solid where its mesh is (gen/far_sites.h farShellSolid): each cell's solid eighths in an invisible shell
  // cell's meta (sim/far_sites.cpp gives them their boxes), over the air only
  auto shellCells = [&](const std::string& shell, int r, int y0, int y1) {
    for (int z = -r; z <= r; z++) for (int x = -r; x <= r; x++) for (int y = y0; y <= y1; y++) {
      if (x == 0 && z == 0 && y == h + 1) continue;   // (the shell's own block)
      const u8 m = farShellOctants(shell, m16, x - 0.5f, (float)(y - (h + 1)), z - 0.5f);
      if (!m) continue;
      const BlockId was = W.get(s.x + x, y, s.z + z);
      if (!was || !R.tSolid[was] || R.tOrganic[was]) W.put(s.x + x, y, s.z + z, SHELL, m);
    }
  };
  auto at = [&](float t, float l) { return ivec3(s.x + (int)std::lround(dx * t - dz * l), 0, s.z + (int)std::lround(dz * t + dx * l)); };   // (along its facing, to its left)

  if (s.kind == "outpost") {   // an abandoned shelter: a dome over a deck floor, its door to its facing, furnished as it was left
    clear(5, 7, h);
    pad(5, true, h);
    grade(5.5f, 6, h);
    shellCells("dome", 5, h + 1, h + 5);
    W.put(s.x, h + 1, s.z, B("far_site_dome"), (u8)m16);
    // its furniture (the outpost theme): the log console at the back, the locker and the shelves either side of it, a cot
    // and a table along the walls, a work lamp by the door; each where it fits, never in the doorway
    std::vector<ivec3> used = {ivec3(s.x, 0, s.z)};
    auto free = [&](ivec3 c) {
      const float ox = c.x - s.x, oz = c.z - s.z, d = std::hypot(ox, oz), t = ox * dx + oz * dz, l = -ox * dz + oz * dx;
      if (d > 2.6f || (t > 0.2f && std::fabs(l) < 1.6f)) return false;
      for (const ivec3& u : used) if (u.x == c.x && u.z == c.z) return false;
      return true;
    };
    auto putIn = [&](float t, float l, const char* key, u8 meta, bool loot) {
      ivec3 c = at(t, l);
      if (!free(c)) { c = at(t * 0.8f, l * 0.8f); if (!free(c)) return; }
      used.push_back(c);
      if (loot) crate(c.x, h + 1, c.z, key, meta); else W.put(c.x, h + 1, c.z, B(key, "sk_cargo_crate"), meta);
    };
    const u8 inward = (u8)facing4(dx, dz);
    putIn(-2.2f, 0.f, "op_console", inward, false);
    putIn(-1.7f, -1.6f, "op_locker", inward, true);
    putIn(-1.7f, 1.6f, "op_shelves", inward, false);
    {   // the cot: two cells along x (its head to the east), on whichever side has room
      bool done = false;
      for (float side : {2.1f, -2.1f}) {
        if (done) break;
        ivec3 foot = at(-0.3f, side), head = foot + ivec3(1, 0, 0);
        if (!free(foot) || !free(head)) { foot = foot - ivec3(1, 0, 0); head = head - ivec3(1, 0, 0); }
        if (!free(foot) || !free(head)) continue;
        W.put(foot.x, h + 1, foot.z, B("op_bed", "sk_bunk"), 1); W.put(head.x, h + 1, head.z, B("op_bed", "sk_bunk"), 1 | 4);
        used.push_back(foot); used.push_back(head); done = true;
        const float other = -side;
        putIn(-0.4f, other, "op_table", 0, false);
        putIn(0.6f, other * 0.85f, "op_stool", (u8)facing4(-dz * other, dx * other), false);
      }
    }
    putIn(1.2f, 2.0f, "op_floor_lamp", inward, false);
    putIn(1.2f, -2.0f, "op_planter", 0, false);
    return;
  }
  if (s.kind == "beacon") {   // a relay mast and its console
    clear(3, 9, h);
    pad(1, false, h);
    grade(1.8f, 3, h);
    W.put(s.x, h + 1, s.z, B("far_site_mast"), (u8)m16);
    shellCells("mast", 2, h + 1, h + 8);
    const int cx = s.x + (int)std::lround(dx * 2.6f), cz = s.z + (int)std::lround(dz * 2.6f);
    onGround(cx, cz, B("far_signal_booster"), (u8)facing4(dx, dz));
    return;
  }
  if (s.kind == "depot") {   // sealed crates on a pad, a sensor mast and its lights
    clear(3, 6, h);
    pad(3, false, h);
    grade(4.2f, 5, h);
    crate(s.x - 2, h + 1, s.z - 2, "sk_bulk_crate", 0); crate(s.x - 2, h + 2, s.z - 2, "sk_cargo_crate", 1);
    crate(s.x + 2, h + 1, s.z - 2, "sk_cargo_crate", 2);
    crate(s.x - 2, h + 1, s.z + 2, "sk_cargo_crate", 3);
    if (rnd(5) < 0.5f) crate(s.x + 1, h + 1, s.z + 2, "sk_bulk_crate", 1);
    W.put(s.x + 3, h + 1, s.z + 3, B("sk_sensor_mast", "iron_bars"), 0);
    W.put(s.x - 3, h + 1, s.z + 3, B("sk_nav_light_green", "torch"), 0);
    W.put(s.x + 3, h + 1, s.z - 3, B("sk_nav_light_red", "torch"), 0);
    return;
  }
  if (s.kind == "monolith") {   // a carved obelisk on its steps in a ring of broken pillars
    clear(2, 9, h);
    grade(2.2f, 4, h);
    W.put(s.x, h + 1, s.z, B("far_site_monolith"), (u8)m16);
    shellCells("monolith", 2, h + 1, h + 9);
    const int n = 5 + (int)(rnd(1) * 3);
    for (int k = 0; k < n; k++) {
      const float b = a + TAU_S * k / n + (rnd(10 + k) - 0.5f) * 0.4f, r = 5.f + rnd(20 + k) * 1.5f;
      const int px = s.x + (int)std::lround(std::cos(b) * r), pz = s.z + (int)std::lround(std::sin(b) * r);
      const std::string& kk = (!boulder.empty() && rnd(30 + k) < 0.35f) ? boulder : rock;
      onGround(px, pz, B(kk, "cobblestone"), 0);
    }
    return;   // (its gift is in its marks: touched, they wake, sim/far_sites.cpp)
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
    shellCells("pod", 2, h, h + 4);
    const int lx = s.x + (int)std::lround(dx * 2.2f), lz = s.z + (int)std::lround(dz * 2.2f);
    crate(lx, W.ground(lx, lz) + 1, lz, "sk_kit_locker", (u8)facing4(dx, dz));
    return;
  }
  if (s.kind == "crash") {   // a broken hull, nose in the ground, a furrow of its plates behind it, its cargo pods
    clear(7, 6, h);
    const float sx = -dz, sz = dx;
    shellCells("hull", 7, h - 1, h + 4);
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
