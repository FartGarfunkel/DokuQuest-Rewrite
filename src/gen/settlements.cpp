// gen/settlements.cpp — see settlements.h.
#include "gen/settlements.h"
#include "gen/planet_record.h"
#include "common/seeds.h"
#include "common/fs.h"
#include "world/dirs.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <mutex>
#include <set>

namespace dq {

namespace {
float unitOf(u64 h) { return (float)seeds::unit(h); }
u64 cellSeed(u64 seed, int i, int j, u32 salt) { return seeds::at(seed, i, 0, j, salt); }
std::string pickW(const json& weights, u64 seed) {
  std::vector<std::string> names; std::vector<double> w;
  for (auto& [k, v] : weights.items()) { if (!v.is_number()) continue; names.push_back(k); w.push_back(v.get<double>()); }
  SeedStream r(seed);
  const int i = r.weighted(w);
  return i < 0 ? std::string() : names[(size_t)i];
}
const json& J(const json& j, const char* k) { static const json none = json::object(); auto it = j.find(k); return it != j.end() ? *it : none; }
int jint(const json& j, const char* k, int d) { auto it = j.find(k); return it != j.end() && it->is_number() ? it->get<int>() : d; }
ivec2 D2(int d) { return ivec2(DIRX[d & 3], DIRZ[d & 3]); }
int dirOf2(ivec2 v) { return std::abs(v.x) >= std::abs(v.y) ? (v.x > 0 ? 1 : 3) : (v.y > 0 ? 2 : 0); }
}  // namespace

const json& interiorTable() {
  static const json T = readJson(dataDir() / "space" / "interiors.json").value_or(json::object());
  return T;
}

const json& settleTable() {
  static const json T = readJson(dataDir() / "space" / "settlements.json").value_or(json::object());
  return T;
}

std::string settleId(const SettleSite& s) { return std::to_string(s.x) + "," + std::to_string(s.z); }
int settleRadius(const std::string& size) { return jint(J(J(J(settleTable(), "numbers"), "sizes"), size.c_str()), "r", 30); }

int SettlePlan::spotOf(const std::string& kind, int bld) const {
  for (size_t i = 0; i < spots.size(); i++) if (spots[i].kind == kind && (bld == -2 || spots[i].bld == bld)) return (int)i;
  return -1;
}
const SettleBld* SettlePlan::bldOf(const std::string& kind) const {
  for (const SettleBld& b : blds) if (b.kind == kind || b.kind == kind + "_small") return &b;
  return nullptr;
}

// ---------------------------------------------------------------------------------------------------------------- record
void settlementsApply(PlanetRecord& R, const PlanetAddress&) {
  const json& T = settleTable();
  if (T.empty() || R.source != "rolled" || !R.land.contains("sites")) return;   // (far life off, or an old save's far land: none)
  const json& N = J(T, "numbers");
  const int L = std::clamp(R.lifeLevel, 0, 3);
  const json peoples = J(J(T, "biomePeoples"), R.biome.c_str());
  const u64 s = seeds::child(R.seed, 0, Purpose::Settlement);
  json spec = {{"inhabited", false}};
  const json& inh = J(N, "inhabited");
  const double chanceLived = inh.is_array() && (int)inh.size() > L ? inh[(size_t)L].get<double>() : 0;
  if (L > 0 && !peoples.empty() && seeds::unit(seeds::child(s, 1, Purpose::Settlement)) < chanceLived) {
    const json& ch = J(N, "chance");
    json sizes = json::object();
    for (auto& [k, v] : J(N, "sizes").items()) sizes[k] = jint(v, "w", 1);
    spec = {{"inhabited", true}, {"seed", (u32)seeds::child(s, 2, Purpose::Settlement)}, {"cell", jint(N, "cell", 900)}, {"margin", jint(N, "margin", 150)},
            {"chance", ch.is_array() && (int)ch.size() > L ? ch[(size_t)L].get<double>() : 0.3}, {"first", J(N, "first")}, {"padClear", jint(N, "padClear", 150)},
            {"main", pickW(peoples, seeds::child(s, 3, Purpose::Settlement))}, {"peoples", peoples}, {"sizes", sizes}};
  }
  R.land["settlements"] = spec;
}

// ---------------------------------------------------------------------------------------------------------------- where
void settleSitesIn(const json& spec, int padX, int padZ, int x0, int z0, int x1, int z1, const SettleLandOk& ok, std::vector<SettleSite>& out) {
  if (!spec.is_object() || !spec.value("inhabited", false)) return;
  const int cell = std::max(256, spec.value("cell", 900)), margin = std::clamp(spec.value("margin", 150), 0, cell / 3);
  const double chance = spec.value("chance", 0.3);
  const u64 seed = spec.value("seed", 0u);
  const json first = spec.value("first", json::object()), sizes = spec.value("sizes", json::object()), peoples = spec.value("peoples", json::object());
  const std::string main = spec.value("main", std::string("human"));
  const int padClear = spec.value("padClear", 150);
  const int reach = SETTLE_REACH;
  const int i0 = (int)std::floor((double)(x0 - reach - padX) / cell + 0.5) - 1, i1 = (int)std::floor((double)(x1 + reach - padX) / cell + 0.5) + 1;
  const int j0 = (int)std::floor((double)(z0 - reach - padZ) / cell + 0.5) - 1, j1 = (int)std::floor((double)(z1 + reach - padZ) / cell + 0.5) + 1;
  for (int j = j0; j <= j1; j++) for (int i = i0; i <= i1; i++) {
    const bool firstCell = i == 0 && j == 0;
    // (where this cell's settlement can lie at all: nothing asked of the land for one that can't be in the box)
    const int cx0 = padX + (int)std::lround((i - 0.5) * cell) + margin, cx1 = padX + (int)std::lround((i + 0.5) * cell) - margin;
    const int cz0 = padZ + (int)std::lround((j - 0.5) * cell) + margin, cz1 = padZ + (int)std::lround((j + 0.5) * cell) - margin;
    const int far = firstCell ? 440 : 0;
    const int lx0 = firstCell ? padX - far : cx0, lx1 = firstCell ? padX + far : cx1, lz0 = firstCell ? padZ - far : cz0, lz1 = firstCell ? padZ + far : cz1;
    if (lx1 < x0 || lx0 > x1 || lz1 < z0 || lz0 > z1) continue;
    if (!firstCell && unitOf(cellSeed(seed, i, j, 0x5E77)) >= chance) continue;
    SettleSite s;
    s.h = (u32)cellSeed(seed, i, j, 0xFACE);
    s.order = firstCell ? 0 : 2;
    s.size = pickW(sizes, cellSeed(seed, i, j, 0x512E));
    if (s.size.empty()) s.size = "village";
    s.people = unitOf(cellSeed(seed, i, j, 0x9E0)) < 0.7 ? main : pickW(peoples, cellSeed(seed, i, j, 0x9E1));
    if (s.people.empty()) s.people = main;
    const int r = settleRadius(s.size);
    bool have = false;
    int bestRough = INT32_MAX; SettleSite best = s;
    for (int t = 0; t < (firstCell ? 40 : 20); t++) {
      if (firstCell) {
        const float a = unitOf(cellSeed(seed, t, 1, 0xF125)) * 6.2831853f;
        const float lo = first.contains("dist") ? first["dist"][0].get<float>() : 230.f, hi = first.contains("dist") ? first["dist"][1].get<float>() : 420.f;
        const float d = lo + (hi - lo) * unitOf(cellSeed(seed, t, 2, 0xF125));
        s.x = padX + (int)std::lround(std::cos(a) * d); s.z = padZ + (int)std::lround(std::sin(a) * d);
      } else {
        s.x = cx0 + (int)(unitOf(cellSeed(seed, i * 32 + t, j, 0xC311)) * std::max(1, cx1 - cx0));
        s.z = cz0 + (int)(unitOf(cellSeed(seed, i, j * 32 + t, 0xC312)) * std::max(1, cz1 - cz0));
      }
      if (std::hypot((double)(s.x - padX), (double)(s.z - padZ)) < padClear + r) continue;
      int rough = 0;
      if (ok(s.x, s.z, r, s.F, rough) && rough < bestRough) { bestRough = rough; best = s; have = true; if (rough <= 2) break; }
    }
    s = best;
    if (have && s.x >= x0 && s.x <= x1 && s.z >= z0 && s.z <= z1) out.push_back(s);
  }
}

// ---------------------------------------------------------------------------------------------------------------- the plan
namespace {

struct Rect { int x0, z0, x1, z1; bool hits(const Rect& o, int pad) const { return !(x1 + pad < o.x0 || o.x1 + pad < x0 || z1 + pad < o.z0 || o.z1 + pad < z0); } };

struct Maker {
  SettlePlan P;
  const json& T;
  const json& C;   // the culture
  SeedStream rng;
  const Registry& R = reg();
  std::map<std::pair<int, int>, int> used;   // (x, z) cells taken outside (lamps, barrels, stalls): the y it's taken to
  explicit Maker(const SettleSite& s)
      : T(settleTable()), C(J(J(settleTable(), "cultures"), s.people.c_str())), rng(seeds::mix64(((u64)s.h << 32) ^ 0x5E771Eull)) {}

  BlockId B(const std::string& k, const char* or_ = "stone") const { const BlockId b = R.blockId(k); return b ? b : R.blockId(or_); }
  std::string cs(const char* k, const char* d = "") const { return C.value(k, std::string(d)); }
  void put(int x, int y, int z, BlockId id, u8 m = 0) { P.cells.push_back({x, y, z, id, m}); }
  u8 axisMeta(BlockId id, int along) const { return R.block(id).has("axisBlock") ? (u8)(along == 1 || along == 3 ? 1 : 2) : (u8)0; }   // (a log laid along x: 1, along z: 2)

  // ---- one building, its room from a plan ----
  struct Room { const json* plan = nullptr; int w = 0, d = 0, h = 4; };
  Room roomOf(const std::string& kind, int pick) const {
    Room r;
    const json& L = J(J(T, "rooms"), kind.c_str());
    if (!L.is_array() || L.empty()) return r;
    r.plan = &L[(size_t)pick % L.size()];
    const json& fl = (*r.plan)["floor"];
    r.d = (int)fl.size(); r.w = (int)fl[0].get<std::string>().size(); r.h = jint(*r.plan, "h", 4);
    return r;
  }

  // a building's frame: its inner front cell (the doorway's inside), which way is in, which way is its left
  struct Frame { ivec2 front{0}; int fin = 0, left = 0, w = 0, d = 0; bool mirror = false; int ix0, iz0, ix1, iz1; };
  ivec2 cellXZ(const Frame& f, int c, int r) const {
    const int cc = f.mirror ? f.w - 1 - c : c, mid = (f.w - 1) / 2;
    return f.front + D2(f.left) * (mid - cc) + D2(f.fin) * (f.d - 1 - r);
  }
  bool inner(const Frame& f, ivec2 p) const { return p.x >= f.ix0 && p.x <= f.ix1 && p.y >= f.iz0 && p.y <= f.iz1; }
  // the wall next to a cell, if any: the back first, then the sides, then the front
  int wallBeside(const Frame& f, ivec2 p) const {
    const int order[4] = {f.fin, f.left, (f.left + 2) & 3, (f.fin + 2) & 3};
    for (int d : order) if (!inner(f, p + D2(d))) return d;
    return -1;
  }

  // ---- a room's small things (tools/port/interiors.py, data/space/interiors.json): on its tables and barrels, shelves on its
  // walls, things along its walls and in its corners (never in the way: from the door every seat, bed and work place is still
  // reached and no floor cell is cut off), what hangs from its beams, sconces, its webs, and how far moss, vines and glowing
  // fungus have taken its walls by its kind and its people. Its own numbers (the settlement's layout keeps its own).
  std::set<std::pair<int, int>> wins;       // (the building's windows: no shelf in front of one)
  std::set<std::pair<int, int>> reserved;   // (a gallery's stair and the cell at its foot: nothing put there)
  // ---- a gallery: its deck (the people's floor), the stair up to it along a side wall (three steps over a
  // filled-in base), the rail along its edge (the people's banner hung over the hall from it every few cells), on the deck
  // against the back wall the pieces of its row (tables laid, barrels, kegs, crates, bookcases), lamps and banners on its walls
  void gallery(const SettleBld& b, const Room& rm, const Frame& f, int rows, int stairC, int H, const json& GJ) {
    const int F = P.F;
    const BlockId floorB = B(cs("floor")), upperB = B(cs("upper"));
    std::string fk = cs("floor");
    std::string sk = fk.size() > 7 && fk.compare(fk.size() - 7, 7, "_planks") == 0 ? fk.substr(0, fk.size() - 7) + "_stairs" : fk == "planks" ? "oak_stairs" : fk + "_stairs";
    if (!R.blockId(sk)) sk = "spruce_stairs";
    const BlockId stairB = B(sk, "spruce_stairs");
    // the deck
    for (int r = 0; r < rows; r++) for (int c = 0; c < rm.w; c++) {
      const ivec2 at = cellXZ(f, c, r);
      put(at.x, F + 3, at.y, floorB, 0);   // (planks throughout: a stripped log's side, laid, read as straw)
    }
    // the stair: up toward the back, its top step level with the deck; under its upper steps filled
    for (int k = 0; k < 3; k++) {
      const ivec2 at = cellXZ(f, stairC, rows + 2 - k);
      for (int y = F + 1; y < F + 1 + k; y++) put(at.x, y, at.y, upperB, 0);
      put(at.x, F + 1 + k, at.y, stairB, (u8)f.fin);
      for (int y = F + 2 + k; y <= F + 4 + k && y < F + H; y++) put(at.x, y, at.y, AIR);   // (headroom)
    }
    const ivec2 foot = cellXZ(f, stairC, rows + 3);
    put(foot.x, F + 1, foot.y, AIR); put(foot.x, F + 2, foot.y, AIR);
    for (int r = rows; r <= rows + 3; r++) { const ivec2 at = cellXZ(f, stairC, r); reserved.insert({at.x, at.y}); }
    // the rail along its edge, open where the stair comes up
    const std::string rail = "iv_rail", rb = "iv_rail_banner_" + cs("banner", "red");
    const int every = std::max(2, jint(GJ, "banner", 3));
    for (int c = 0; c < rm.w; c++) {
      if (c == stairC) continue;
      const ivec2 at = cellXZ(f, c, rows - 1);
      put(at.x, F + 4, at.y, B(c % every == 1 ? rb : rail, "iv_rail"), (u8)f.fin);
    }
    // on the deck against the back wall: its row's pieces (a letter a cell, as the floor's)
    const std::string up = GJ.value("upper", std::string());
    const json& legend = J(T, "floor");
    for (int c = 0; c < rm.w; c++) {
      if (c == stairC || std::abs(c - stairC) == 1) continue;   // (the stair's top and the way along from it kept open)
      const char k = up.empty() ? '.' : up[(size_t)c % up.size()];
      if (k == '.') continue;
      const std::string pk = legend.value(std::string(1, k), std::string());
      if (pk.empty()) continue;
      const ivec2 at = cellXZ(f, c, 0);
      put(at.x, F + 4, at.y, B(pk, "sv_crate"), (u8)f.fin);
    }
    // its lamps and banners a floor up: on the back wall and the side walls over the deck
    const std::string lamp = cs("lamp", "sv_wall_lantern"), banner = "sv_banner_" + cs("banner", "red");
    for (int c = 0; c < rm.w; c++) {
      const ivec2 at = cellXZ(f, c, 0);
      if (c % 3 == 2) put(at.x, F + 5, at.y, B(lamp, "sv_wall_lantern"), (u8)f.fin);   // (the windows a floor up are at c % 3 == 1)
      else if (c % 3 == 0 && c > 0 && c < rm.w - 1) put(at.x, F + 5, at.y, B(banner, "sv_banner_red"), (u8)f.fin);
    }
    for (int c : {0, rm.w - 1}) if (c != stairC) { const ivec2 at = cellXZ(f, c, rows - 1); put(at.x, F + 5, at.y, B(lamp, "sv_wall_lantern"), (u8)wallBeside(f, at)); }
  }
  void dress(const SettleBld& b, const Room& rm, const Frame& f, int bi, size_t start, std::set<int>& beamAt, bool ridgeX) {
    const json& DT = interiorTable();
    const json& K = J(J(DT, "kinds"), b.kind.c_str());
    if (K.empty()) return;
    const json& PE = J(J(DT, "peoples"), P.people.c_str());
    const std::string glow = PE.value("glow", std::string("green"));
    const double green = J(PE, "green").is_number() ? PE["green"].get<double>() : 1.0;
    SeedStream dr(seeds::mix64(((u64)P.seed << 21) ^ (u64)(bi + 1) * 0x9E3779B97F4A7C15ull ^ 0xD2E55ull));
    const int F = P.F, H = rm.h;
    std::map<std::tuple<int, int, int>, BlockId> at;   // (this building's cells as they stand now)
    for (size_t i = start; i < P.cells.size(); i++) at[{P.cells[i].x, P.cells[i].y, P.cells[i].z}] = P.cells[i].id;
    auto idAt = [&](int x, int y, int z) -> BlockId { auto it = at.find({x, y, z}); return it == at.end() ? AIR : it->second; };
    auto putD = [&](int x, int y, int z, BlockId id, u8 m) { if (!id) return; put(x, y, z, id, m); at[{x, y, z}] = id; };
    auto keyOf = [&](BlockId id) -> const std::string& { return R.block(id).key; };
    auto listOf = [&](const char* role) {
      std::vector<std::string> L;
      for (const json* src : {&J(K, role), &J(J(PE, "more"), role)}) if (src->is_array()) for (const json& k : *src) {
        std::string q = k.get<std::string>();
        if (q == "glow_mush") q = "iv_fl_mush_" + glow; else if (q == "glow_crystals") q = "iv_fl_crystals_" + glow;
        if (R.blockId(q)) L.push_back(q);
      }
      return L;
    };
    auto pickOf = [&](const std::vector<std::string>& L) -> BlockId { return L.empty() ? (BlockId)AIR : R.blockId(L[(size_t)(dr.next() % L.size())]); };
    auto P_ = [&](const char* k) { return J(K, k).is_number() ? K[k].get<double>() : 0.0; };
    const std::vector<std::string> tables = listOf("table"), tops = listOf("top"), shelves = listOf("shelf"), floors = listOf("floor"), hangs = listOf("hang");
    std::vector<ivec2> cells;   // (its floor's cells)
    for (int x = f.ix0; x <= f.ix1; x++) for (int z = f.iz0; z <= f.iz1; z++) cells.push_back(ivec2(x, z));
    // 1. on the tables, the barrels, the crates and the trunks: things laid on them (drawn down onto their tops)
    static const std::set<std::string> PLAIN = {"sv_table"}, TOPS = {"sv_barrel", "sv_crate", "sv_trunk"};
    for (int fy : {F + 1, F + 4}) for (const ivec2& c : cells) {   // (the hall's floor, and a gallery's deck)
      const BlockId q = idAt(c.x, fy, c.y);
      if (!q || idAt(c.x, fy + 1, c.y)) continue;
      const std::string& k = keyOf(q);
      if (PLAIN.count(k) && dr.chance(P_("tableP"))) putD(c.x, fy + 1, c.y, pickOf(tables), (u8)dr.rangeInt(0, 3));
      else if (TOPS.count(k) && dr.chance(P_("topP"))) putD(c.x, fy + 1, c.y, pickOf(tops), (u8)dr.rangeInt(0, 3));
    }
    std::vector<ivec2> walls;   // (the cells along its walls, but a gallery's stair)
    for (const ivec2& c : cells) if (!reserved.count({c.x, c.y})) walls.push_back(c);
    // 2. shelves on the walls a block up (not before a window, nor over anything tall), sconces two up
    static const std::set<std::string> TALL = {"sv_bookcase", "sv_hearth", "sv_crates", "sv_forge", "sv_keg", "sv_bed", "sv_statue", "sv_weapon_rack", "sv_altar", "sv_lamp_post", "sv_well"};
    const int doorDir = (f.fin + 2) & 3;
    for (const ivec2& c : walls) {
      const int w = wallBeside(f, c);
      if (w < 0 || w == doorDir) continue;
      const ivec2 wc = c + D2(w);
      if (wins.count({wc.x, wc.y})) continue;
      const BlockId fl = idAt(c.x, F + 1, c.y);
      if (fl && TALL.count(keyOf(fl))) continue;
      if (!idAt(c.x, F + 2, c.y) && dr.chance(P_("shelfP"))) putD(c.x, F + 2, c.y, pickOf(shelves), (u8)w);
      else if (H >= 4 && !idAt(c.x, F + 3, c.y) && dr.chance(P_("sconce") * 0.5)) putD(c.x, F + 3, c.y, B("iv_wg_sconce"), (u8)w);
    }
    // 3. along the walls and in the corners: never in the way
    const ivec2 door = f.front;
    std::vector<ivec2> needs;   // (every seat, bed, inn bed and work place of this building: it, or a cell beside it, reached)
    for (const SettleSpot& sp : P.spots) if (sp.bld == bi) needs.push_back(ivec2(sp.at.x, sp.at.z));
    auto walkable = [&](int x, int z) {
      for (int y : {F + 1, F + 2}) { const BlockId q = idAt(x, y, z); if (q && R.tSolid[q] && !R.block(q).has("hungPiece")) return false; }   // (a shelf on the wall: the way under it open)
      return true;
    };
    auto reached = [&](std::set<std::pair<int, int>>& seen) {
      seen.clear();
      if (!walkable(door.x, door.y)) return;
      std::vector<ivec2> q = {door}; seen.insert({door.x, door.y});
      while (!q.empty()) {
        const ivec2 p = q.back(); q.pop_back();
        for (int d = 0; d < 4; d++) {
          const ivec2 n = p + D2(d);
          if (!inner(f, n) || seen.count({n.x, n.y}) || !walkable(n.x, n.y)) continue;
          seen.insert({n.x, n.y}); q.push_back(n);
        }
      }
    };
    auto allReached = [&](const std::set<std::pair<int, int>>& seen) {
      for (const ivec2& n : needs) {
        bool ok = seen.count({n.x, n.y}) > 0;
        for (int d = 0; d < 4 && !ok; d++) ok = seen.count({n.x + DIRX[d], n.y + DIRZ[d]}) > 0;
        if (!ok) return false;
      }
      return true;
    };
    std::set<std::pair<int, int>> seen;
    reached(seen);
    size_t open = seen.size();
    const bool needsOk = allReached(seen);
    std::vector<ivec2> cand;
    for (const ivec2& c : walls) if (wallBeside(f, c) >= 0 && glm::length(vec2(c - door)) > 1.5f && !idAt(c.x, F + 1, c.y)) cand.push_back(c);
    for (size_t i = cand.size(); i > 1; i--) std::swap(cand[i - 1], cand[(size_t)(dr.next() % i)]);
    for (const ivec2& c : cand) {
      if (!dr.chance(P_("floorP"))) continue;
      bool spot = false;
      for (const ivec2& n : needs) spot |= n == c;
      if (spot) continue;
      const BlockId q = pickOf(floors);
      if (!q) continue;
      const int w = wallBeside(f, c);
      if (R.tSolid[q]) {   // (a solid thing: only where the way stays open)
        if (!seen.count({c.x, c.y})) continue;
        at[{c.x, F + 1, c.y}] = q;
        std::set<std::pair<int, int>> s2; reached(s2);
        if (s2.size() + 1 != open || (needsOk && !allReached(s2))) { at.erase({c.x, F + 1, c.y}); continue; }
        at.erase({c.x, F + 1, c.y});
        seen.swap(s2); open = seen.size();
      }
      putD(c.x, F + 1, c.y, q, (u8)w);   // (its back to the wall)
    }
    // 4. from the beams: along the tie beams the chandeliers hang from (and one more beam if it has none)
    std::vector<ivec2> beamCells;
    auto onBeams = [&]() {
      beamCells.clear();
      for (int key2 : beamAt) {
        const ivec2 ch = cellXZ(f, key2 % 1000, key2 / 1000);
        for (const ivec2& c : cells) if ((ridgeX ? c.x == ch.x : c.y == ch.y) && c != ch) beamCells.push_back(c);
      }
    };
    onBeams();
    if (beamCells.empty() && !hangs.empty() && dr.chance(0.6)) {   // (a beam of its own across the room's middle)
      const int c0 = rm.w / 2, r0 = rm.d / 2;
      beamAt.insert(r0 * 1000 + c0);
      const ivec2 m = cellXZ(f, c0, r0);
      if (!idAt(m.x, F + H, m.y)) putD(m.x, F + H, m.y, pickOf(hangs), 0);
      onBeams();
    }
    for (const ivec2& c : beamCells) if (!idAt(c.x, F + H, c.y) && wallBeside(f, c) < 0 && dr.chance(P_("hangP") * 3.0)) putD(c.x, F + H, c.y, pickOf(hangs), (u8)(ridgeX ? 1 : 0));
    // 5. its walls' age: webs in the top corners, vines hung down the walls, moss at their feet, glowing fungus, worn stone
    const double grow = std::min(1.0, P_("growth") * green);
    for (const ivec2& c : walls) {
      int nWalls = 0, w = -1;
      for (int d = 0; d < 4; d++) if (!inner(f, c + D2(d))) { nWalls++; if (w < 0 || d == f.fin) w = d; }
      if (!nWalls || w == doorDir) continue;
      if (!idAt(c.x, F + H, c.y)) {
        if (nWalls >= 2 && dr.chance(P_("webs"))) putD(c.x, F + H, c.y, B(dr.chance(0.5) ? "iv_wg_web_hang" : "sv_cobweb"), (u8)w);
        else if (dr.chance(grow * 0.45)) putD(c.x, F + H, c.y, B("iv_wg_vines"), (u8)w);
        else if (nWalls == 1 && dr.chance(P_("webs") * 0.12)) putD(c.x, F + H, c.y, B("iv_wg_web_hang"), (u8)w);
      }
      if (!idAt(c.x, F + 1, c.y) && dr.chance(grow * 0.35)) putD(c.x, F + 1, c.y, B("iv_wg_moss"), (u8)w);
      else if (!idAt(c.x, F + 2, c.y) && !wins.count({c.x + DIRX[w], c.y + DIRZ[w]}) && dr.chance(P_("fungus") * (0.5 + 0.5 * std::min(1.0, green)))) putD(c.x, F + 2, c.y, B("iv_wg_fungus_" + glow), (u8)w);
    }
    for (const ivec2& c : walls) if (!idAt(c.x, F + 1, c.y) && dr.chance(grow * std::max(0.12, P_("floorMoss")))) putD(c.x, F + 1, c.y, B("iv_fl_moss"), (u8)dr.rangeInt(0, 3));
    // 6. a dim room (a crypt, a store) goes without some of its wall lamps and its chandelier: a few lamps' pools in the dark
    if (P_("dark") > 0) {
      const BlockId lampB = B(cs("lamp", "sv_wall_lantern"), "sv_wall_lantern"), chand = B("sv_chandelier");
      std::vector<std::tuple<int, int, int>> lamps; int lit = 0;
      for (const auto& [k, id] : at) {
        if (!id || !R.tLight[id]) continue;
        const int x = std::get<0>(k), y = std::get<1>(k), z = std::get<2>(k);
        if (x < f.ix0 || x > f.ix1 || z < f.iz0 || z > f.iz1 || y <= F || y > F + H) continue;
        lit++;
        if (id == lampB || id == chand) lamps.push_back(k);
      }
      for (size_t i = lamps.size(); i > 1; i--) std::swap(lamps[i - 1], lamps[(size_t)(dr.next() % i)]);
      int drop = (int)std::lround(P_("dark") * (double)lamps.size());
      for (const auto& k : lamps) {
        if (drop <= 0 || lit <= 3) break;
        put(std::get<0>(k), std::get<1>(k), std::get<2>(k), AIR); at[k] = AIR; drop--; lit--;
      }
    }
    const json& age = J(DT, "age");
    if (grow > 0.05) for (int x = b.x0; x <= b.x1; x++) for (int z = b.z0; z <= b.z1; z++) {
      if (!(x == b.x0 || x == b.x1 || z == b.z0 || z == b.z1)) continue;
      for (int y = F + 1; y <= F + 2; y++) {
        const BlockId q = idAt(x, y, z);
        if (!q) continue;
        const json& to = J(age, keyOf(q).c_str());
        if (to.is_array() && !to.empty() && dr.chance(grow * 0.5)) putD(x, y, z, B(to[(size_t)(dr.next() % to.size())].get<std::string>(), keyOf(q).c_str()), 0);
      }
    }
  }

  void building(SettleBld& b, const Room& rm, const Frame& f, int bi) {
    const size_t start = P.cells.size();   // (this building's cells from here: what the dressing reads)
    const json& plan = *rm.plan;
    // a gallery (data/space/interiors.json "galleries"): a deck a floor up along the back wall, where the room is wide and
    // deep enough and a stair can climb along a side wall through cells that hold nothing (or only small things, moved)
    const json& GJ = J(J(interiorTable(), "galleries"), b.kind.c_str());
    int galRows = 0, stairC = -1;
    std::string galClear;
    if (GJ.is_object() && rm.w >= jint(GJ, "minW", 9) && rm.d >= jint(GJ, "minD", 7)) {
      const int rows = jint(GJ, "rows", 2);
      galClear = GJ.value("clear", std::string());
      const json& fl0 = plan["floor"]; const json& wl0 = plan["wall"];
      auto chr = [&](const json& rws, int c, int r) -> char { if (r < 0 || r >= (int)rws.size()) return '#'; const std::string& q = rws[(size_t)r].get_ref<const std::string&>(); return c >= 0 && c < (int)q.size() ? q[(size_t)c] : '#'; };
      auto movable = [&](char k) { return k == '.' || galClear.find(k) != std::string::npos; };
      for (int c : {rm.w - 1, 0}) {   // (the stair's three cells and the cell at its foot: nothing that stays)
        bool ok = rows + 3 < rm.d;
        for (int r = rows; r <= rows + 3 && ok; r++) ok = movable(chr(fl0, c, r)) && (r == rows + 3 || chr(wl0, c, r) != 'P');
        if (ok) { stairC = c; galRows = rows; break; }
      }
    }
    const bool gal = galRows > 0;
    auto stairCell = [&](int c, int r) { return gal && c == stairC && r >= galRows && r <= galRows + 3; };
    const int F = P.F, H = gal ? std::max(rm.h, jint(GJ, "h", 6)) : rm.h;
    b.h = H;
    const BlockId wall = B(cs("wall")), upper = B(cs("upper")), post = B(cs("post"), "log"), beam = B(cs("beam"), "log"), floor = B(cs("floor")), found = B(cs("found"));
    const BlockId window = B(cs("window", "glass_pane"), "glass_pane");
    const int doorDir = (f.fin + 2) & 3;
    // the floor and its footing; the walls, their posts (the corners and every fourth cell: the frame showing through
    // the walls, inside and out), their top course, the door's frame
    auto isPost = [&](int x, int z) {
      const bool corner = (x == b.x0 || x == b.x1) && (z == b.z0 || z == b.z1);
      if (corner) return true;
      if (z == b.z0 || z == b.z1) return (x - b.x0) % 4 == 0 && b.x1 - x >= 2;
      if (x == b.x0 || x == b.x1) return (z - b.z0) % 4 == 0 && b.z1 - z >= 2;
      return false;
    };
    for (int x = b.x0; x <= b.x1; x++) for (int z = b.z0; z <= b.z1; z++) {
      const bool edge = x == b.x0 || x == b.x1 || z == b.z0 || z == b.z1;
      for (int y = F - 3; y < F; y++) put(x, y, z, found);
      put(x, F, z, edge ? found : floor);
      if (!edge) continue;
      const bool corner = isPost(x, z);
      const int along = (z == b.z0 || z == b.z1) ? 1 : 2;   // (a wall running along x: its logs along x)
      for (int y = F + 1; y <= F + H; y++) {
        BlockId id = y <= F + 2 ? wall : upper; u8 m = 0;
        if (corner) { id = post; m = 0; }
        else if (y == F + H) { id = beam; m = axisMeta(beam, along == 1 ? 1 : 0); }
        put(x, y, z, id, m);
      }
    }
    // the doorway: two high, a post either side, a lintel over it
    const ivec2 dw = f.front + D2(doorDir);
    b.doorAt = ivec3(dw.x, F + 1, dw.y); b.door = doorDir;
    const int lat = f.left;
    for (int y = F + 1; y <= F + 3 && y < F + H; y++) for (int s : {-1, 1}) put(dw.x + DIRX[lat] * s, y, dw.y + DIRZ[lat] * s, post, 0);
    put(dw.x, F + 1, dw.y, AIR); put(dw.x, F + 2, dw.y, AIR);
    put(dw.x, F + 3, dw.y, beam, axisMeta(beam, lat));
    // the rooms' pieces
    const json& fl = plan["floor"], &wl = plan["wall"], &cl = plan["ceil"];
    auto ch = [&](const json& rows, int c, int r) -> char {
      if (c < 0 || r < 0 || r >= (int)rows.size()) return '#';
      const std::string& s = rows[(size_t)r].get_ref<const std::string&>();
      return c < (int)s.size() ? s[(size_t)c] : '#';
    };
    const std::string rug = "sv_rug_" + cs("rug", "red"), banner = "sv_banner_" + cs("banner", "red"), lamp = cs("lamp", "sv_wall_lantern");
    const json fo = plan.value("focus", json());
    const ivec2 focus = fo.is_array() && fo.size() == 2 ? cellXZ(f, fo[0].get<int>(), fo[1].get<int>()) : ivec2(INT32_MIN);
    auto isTable = [](char c) { return c == 'T' || c == 'F' || c == 'W' || c == 'A' || c == 'J' || c == 'C' || c == 'r'; };
    const std::string key = plan.value("key", std::string());
    int keyC = -1, keyR = -1;
    for (int r = 0; r < rm.d; r++) for (int c = 0; c < rm.w; c++) {
      const char k = ch(fl, c, r);
      if (k == '.' || k == 'z') continue;
      if (stairCell(c, r)) continue;   // (the gallery's stair: its small things moved off)
      const ivec2 at = cellXZ(f, c, r);
      if (!key.empty() && k == key[0] && keyC < 0) { keyC = c; keyR = r; }
      if (k == 'u') { put(at.x, F + 1, at.y, B(rug, "sv_rug_red"), 0); continue; }
      if (k == 'Z') {   // a bed: its foot here, its head in the 'z' beside it
        for (int d = 0; d < 4; d++) {
          static const int DC[4] = {0, 1, 0, -1}, DR[4] = {-1, 0, 1, 0};
          if (ch(fl, c + DC[d], r + DR[d]) != 'z') continue;
          const ivec2 hd = cellXZ(f, c + DC[d], r + DR[d]);
          const int fdir = dirOf2(hd - at);
          put(at.x, F + 1, at.y, B("sv_bed"), (u8)fdir); put(hd.x, F + 1, hd.y, B("sv_bed"), (u8)(fdir | 4));
          SettleSpot sp; sp.at = ivec3(at.x, F + 1, at.y); sp.face = fdir; sp.kind = J(plan, "inn").is_boolean() && plan["inn"].get<bool>() ? "inn" : "bed"; sp.bld = bi;
          P.spots.push_back(sp);
          break;
        }
        continue;
      }
      const std::string pk = J(T, "floor").value(std::string(1, k), std::string());
      if (pk.empty()) continue;
      int front = doorDir;   // (a piece faces the door's way unless something says otherwise)
      if (k == 'c' || k == 's' || k == 'b') {   // a seat: toward its table, else the room's focus
        int to = -1;
        for (int d = 0; d < 4 && to < 0; d++) { const ivec2 n = at + D2(d); for (int rr = 0; rr < rm.d && to < 0; rr++) for (int cc = 0; cc < rm.w; cc++) if (cellXZ(f, cc, rr) == n && isTable(ch(fl, cc, rr))) { to = d; break; } }
        if (to < 0 && focus.x != INT32_MIN && focus != at) to = dirOf2(focus - at);
        if (to >= 0) front = to;
        SettleSpot sp; sp.at = ivec3(at.x, F + 1, at.y); sp.face = front; sp.kind = "seat"; sp.bld = bi;
        P.spots.push_back(sp);
      } else if (k != 'C') {
        const int w = wallBeside(f, at);
        if (w >= 0) front = (w + 2) & 3;
      }
      put(at.x, F + 1, at.y, B(pk, "sv_crate"), (u8)((front + 2) & 3));
    }
    // its worker's spot: beside its key piece (behind a counter; else in front of it)
    if (keyC >= 0) {
      const ivec2 kat = cellXZ(f, keyC, keyR);
      const int pref[4] = {key == "C" ? f.fin : doorDir, f.left, (f.left + 2) & 3, key == "C" ? doorDir : f.fin};
      for (int d : pref) {
        const ivec2 n = kat + D2(d);
        if (!inner(f, n)) continue;
        bool free = false;
        for (int rr = 0; rr < rm.d; rr++) for (int cc = 0; cc < rm.w; cc++) if (cellXZ(f, cc, rr) == n) { const char q = ch(fl, cc, rr); free = q == '.' || q == 'u'; }
        if (!free) continue;
        SettleSpot sp; sp.at = ivec3(n.x, F + 1, n.y); sp.face = (d + 2) & 3; sp.kind = "work"; sp.bld = bi;
        b.work = (int)P.spots.size(); P.spots.push_back(sp);
        break;
      }
    }
    // the wall layer (shelves and racks a block up, lamps and banners two) and the ceiling's (chandeliers under a tie beam)
    std::set<int> beamAt;
    for (int r = 0; r < rm.d; r++) for (int c = 0; c < rm.w; c++) {
      const ivec2 at = cellXZ(f, c, r);
      const char k = ch(wl, c, r);
      if (k != '.' && k != '#') {
        std::string pk = J(T, "wall").value(std::string(1, k), std::string());
        if (pk == "lamp") pk = lamp; else if (pk == "banner") pk = banner;
        const int w = wallBeside(f, at);
        int y = (k == 'm' || k == 'B' || k == 'i') ? F + 3 : F + 2;
        if (gal && r < galRows && y == F + 3) { if (k == 'm') y = F + 2; else pk.clear(); }   // (under the deck: a lamp lower, no banner)
        if (stairCell(c, r)) pk.clear();
        if (!pk.empty() && w >= 0) put(at.x, y, at.y, B(pk, "sv_wall_lantern"), (u8)w);
      }
      const char q = ch(cl, c, r);
      if (q == '*') {
        put(at.x, F + H, at.y, B("sv_chandelier"), 0);
        beamAt.insert(r * 1000 + c);
      } else if (q == 'x') {
        const int w = wallBeside(f, at);
        if (w >= 0) put(at.x, F + H, at.y, B("sv_cobweb"), (u8)w);
      }
    }
    // windows: on the side and back walls, one cell in three, where nothing hangs on the wall inside and nothing tall
    // stands (the rooms lit mostly by their own lamps, as the owner's reference rooms are)
    for (int r = 0; r < rm.d; r++) for (int c = 0; c < rm.w; c++) {
      const ivec2 at = cellXZ(f, c, r);
      const int w = wallBeside(f, at);
      if (w < 0 || w == doorDir || (c + r) % 3 != 1) continue;
      if (r == 0 && (c == 0 || c == rm.w - 1)) continue;   // (beside a corner post)
      if ((c == 0 || c == rm.w - 1) && (r == 0 || r == rm.d - 1)) continue;
      const char fk = ch(fl, c, r), wk = ch(wl, c, r);
      if (wk != '.' || fk == 'D' || fk == 'H' || fk == 'Y' || fk == 'G' || fk == 'K' || fk == 'z' || fk == 'P') continue;
      const ivec2 wc = at + D2(w);
      if (isPost(wc.x, wc.y)) continue;   // (not through a post)
      if (stairCell(c, r)) continue;
      put(wc.x, F + 2, wc.y, window, 0);
      if (H >= 5 && !(gal && r < galRows)) put(wc.x, F + 3, wc.y, window, 0);
      if (gal) put(wc.x, F + 5, wc.y, window, 0);   // (the gallery's, a floor up)
      wins.insert({wc.x, wc.y});
    }
    if (gal) gallery(b, rm, f, galRows, stairC, H, GJ);
    // the roof's way: its ridge along its longer way (or the way that leaves an odd span to slope)
    const int W = b.x1 - b.x0 + 1, Dd = b.z1 - b.z0 + 1;
    bool ridgeX = W >= Dd;              // the ridge runs along x: the slopes fall to -z and +z
    if (ridgeX && Dd % 2 == 0) ridgeX = false;
    if (!ridgeX && W % 2 == 0) ridgeX = true;
    // the small things (data/space/interiors.json): its tables' things, its shelves, its corners, its beams', its walls'
    dress(b, rm, f, bi, start, beamAt, ridgeX);
    wins.clear(); reserved.clear();
    // the roof: low-poly roof cells over it
    const BlockId roof = B(J(J(J(T, "roofs"), cs("roof", "red").c_str()), "block").get<std::string>(), "settle_roof_red");
    const int pitch = std::clamp(C.value("pitch", 1), 1, 2);
    const int span = ridgeX ? Dd : W, n = span + 2, mid = n / 2;
    // (column k's outer edge stands base2 half blocks over the walls' top: a steep roof a block a column from the eave's
    // foot at the top course, a low one half a block, starting half a block up so it clears the top course)
    auto base2 = [&](int k) { const int kk = std::min(k, n - 1 - k); return pitch == 1 ? 2 * kk : 1 + kk; };
    auto roofY = [&](int k) { return F + H + base2(k) / 2; };
    // its tie beams first (the roof overwrites any where a low roof comes down to them)
    for (int key2 : beamAt) {
      const int r = key2 / 1000, c = key2 % 1000;
      const ivec2 at = cellXZ(f, c, r);
      if (ridgeX) for (int z = b.z0 + 1; z <= b.z1 - 1; z++) put(at.x, F + H + 1, z, beam, axisMeta(beam, 2));
      else for (int x = b.x0 + 1; x <= b.x1 - 1; x++) put(x, F + H + 1, at.y, beam, axisMeta(beam, 1));
    }
    const int L0 = ridgeX ? b.x0 : b.z0, L1 = ridgeX ? b.x1 : b.z1;   // (along the ridge)
    for (int k = 0; k < n; k++) {
      const int across = (ridgeX ? b.z0 : b.x0) - 1 + k;
      const int y = roofY(k);
      const bool ridge = k == mid;
      const int fall = ridge ? (ridgeX ? 0 : 3) : (k < mid ? (ridgeX ? 0 : 3) : (ridgeX ? 2 : 1));
      const bool frac = base2(k) % 2 == 1;
      const int piece = ridge ? ROOF_RIDGE : pitch == 1 ? ROOF_FULL : (frac ? ROOF_HIGH : ROOF_LOW);
      const bool half = ridge && frac;
      for (int a = L0; a <= L1; a++) {
        const int x = ridgeX ? a : across, z = ridgeX ? across : a;
        // its gable ends: to the left and the right of the way it falls
        const int lft = (fall + 3) & 3;
        const bool endL = (a == L0 && (ridgeX ? DIRX[lft] < 0 : DIRZ[lft] < 0)) || (a == L1 && (ridgeX ? DIRX[lft] > 0 : DIRZ[lft] > 0));
        const bool endR = (a == L0 && (ridgeX ? DIRX[lft] > 0 : DIRZ[lft] > 0)) || (a == L1 && (ridgeX ? DIRX[lft] < 0 : DIRZ[lft] < 0));
        put(x, y, z, roof, roofMeta(fall, piece, k == 0 || k == n - 1 || (ridge && pitch == 2), endL, endR, half));   // (on a ridge the eave's bit: a low roof's low cap)
      }
      // the gable walls under it: filled up to the roof's cell
      if (k >= 1 && k <= n - 2) for (int a : {L0, L1}) {
        const int x = ridgeX ? a : across, z = ridgeX ? across : a;
        for (int yy = F + H + 1; yy < y; yy++) put(x, yy, z, upper, 0);
      }
    }
    // outside: a lamp by the door, the trade's sign over the other side, a barrel or plant against the front wall
    const ivec2 out = dw + D2(doorDir);
    (void)out;
    const ivec2 lampAt = dw + D2(lat) * 1 + D2(doorDir), signAt = dw - D2(lat) * 1 + D2(doorDir);
    put(lampAt.x, F + 3, lampAt.y, B(lamp, "sv_wall_lantern"), (u8)f.fin);
    const std::string sign = J(J(J(T, "buildings"), b.kind.c_str()), "sign").is_string() ? T["buildings"][b.kind]["sign"].get<std::string>() : std::string();
    if (!sign.empty()) put(signAt.x, F + 3, signAt.y, B(sign, "sv_sign_hall"), (u8)f.fin);
    if (rng.chance(0.7)) {
      const ivec2 bAt = dw + D2(lat) * (2 + (int)rng.rangeInt(0, 1)) + D2(doorDir);
      static const char* OUT[] = {"sv_barrel", "sv_plant", "sv_crates", "sv_sacks", "sv_firewood", "sv_bench"};
      const char* pk = OUT[rng.rangeInt(0, 5)];
      put(bAt.x, F + 1, bAt.y, B(pk, "sv_barrel"), (u8)((doorDir + 2) & 3));
      used[{bAt.x, bAt.y}] = F + 1;
    }
    used[{lampAt.x, lampAt.y}] = F + 3; used[{signAt.x, signAt.y}] = F + 3;
  }

  // ---- the whole settlement ----
  bool make(const SettleSite& s) {
    if (C.empty()) return false;
    const json& N = J(T, "numbers");
    const json& S = J(J(N, "sizes"), s.size.c_str());
    const json& ST = J(N, "street");
    P.id = settleId(s); P.size = s.size; P.people = s.people; P.cx = s.x; P.cz = s.z; P.F = s.F; P.seed = s.h;
    P.plaza = jint(S, "plaza", 6);
    const int r = jint(S, "r", 40), half = jint(ST, "half", 1), setback = jint(ST, "setback", 1), gap = jint(ST, "gap", 2);
    const int p = P.plaza;
    {   // its name, in its people's own sounds
      const json& syl = J(C, "syl");
      if (syl.is_array() && syl.size() == 2) P.name = syl[0][(size_t)(rng.next() % syl[0].size())].get<std::string>() + syl[1][(size_t)(rng.next() % syl[1].size())].get<std::string>();
      else P.name = "the settlement";
    }
    P.mixed = rng.chance(J(N, "mixChance").is_number() ? N["mixChance"].get<double>() : 0.25);
    // the buildings it wants, in the order they take plots (the ones that matter nearest the plaza)
    std::vector<std::string> kinds;
    for (const json& k : J(S, "kinds")) {
      std::string q = k.get<std::string>();
      if (q == "holy") q = cs("holy", "shrine"); else if (q == "lore") q = cs("lore", "alchemy");
      kinds.push_back(q);
    }
    const json& jobs = J(T, "jobs");
    // the folk: the workers of its buildings, its traders, its guards, the rest
    std::vector<std::string> roles;
    for (const std::string& k : kinds) if (jobs.contains(k)) roles.push_back(jobs[k].get<std::string>());
    const int stalls = jint(S, "stalls", 1);
    for (int i = 0; i < stalls; i++) roles.push_back("trader");
    const json& fr = J(S, "folk");
    const int nFolk = fr.is_array() ? (int)rng.rangeInt(fr[0].get<int>(), fr[1].get<int>()) : 3;
    for (int i = 0; i < nFolk; i++) roles.push_back("folk");
    int bedsWanted = 0;
    for (const std::string& ro : roles) if (ro != "leader") bedsWanted++;
    const json& hr = J(S, "houses");
    int houses = hr.is_array() ? (int)rng.rangeInt(hr[0].get<int>(), hr[1].get<int>()) : 4, beds = 0;
    std::vector<std::string> homeKinds;
    while ((int)homeKinds.size() < houses || (beds < bedsWanted && (int)homeKinds.size() < houses + 6)) {
      const bool big = rng.chance(0.45);
      homeKinds.push_back(big ? "house_l" : "house"); beds += big ? 2 : 1;
    }
    for (const std::string& h : homeKinds) kinds.push_back(h);
    // plots along the four streets, each building on the first that fits, nearest the plaza
    std::vector<Rect> taken = {{s.x - p - 1, s.z - p - 1, s.x + p + 1, s.z + p + 1}};
    std::vector<Rect> streets;
    for (int a = 0; a < 4; a++) {
      const ivec2 A = D2(a), Pp = D2((a + 1) & 3);
      const ivec2 e0 = ivec2(s.x, s.z) + A * (p + 1) - Pp * half, e1 = ivec2(s.x, s.z) + A * r + Pp * half;
      streets.push_back({std::min(e0.x, e1.x), std::min(e0.y, e1.y), std::max(e0.x, e1.x), std::max(e0.y, e1.y)});
    }
    std::vector<std::pair<int, int>> combos;
    for (int a = 0; a < 4; a++) for (int sd : {1, -1}) combos.push_back({a, sd});
    for (size_t i = combos.size(); i > 1; i--) std::swap(combos[i - 1], combos[(size_t)(rng.next() % i)]);
    int armEnd[4] = {p + 3, p + 3, p + 3, p + 3};
    int reach = p + 2;
    for (size_t bi = 0; bi < kinds.size(); bi++) {
      const std::string& kind = kinds[bi];
      const int pick = (int)(rng.next() % 997);
      const Room rm = roomOf(kind, pick);
      if (!rm.plan) continue;
      const int Wb = rm.w + 2, Db = rm.d + 2;
      bool placed = false;
      for (int sAlong = 0; sAlong < r && !placed; sAlong++) for (size_t ci = 0; ci < combos.size() && !placed; ci++) {
        const auto [a, sd] = combos[(ci + bi) % combos.size()];
        const ivec2 A = D2(a), Pp = D2((a + 1) & 3) * sd;
        const int u0 = p + 1 + sAlong, u1 = u0 + Wb - 1, v0 = half + 1 + setback, v1 = v0 + Db - 1;
        ivec2 cn[4] = {A * u0 + Pp * v0, A * u1 + Pp * v0, A * u0 + Pp * v1, A * u1 + Pp * v1};
        bool inside = true;
        Rect rc{INT32_MAX, INT32_MAX, INT32_MIN, INT32_MIN};
        for (ivec2& c : cn) {
          if (std::hypot((double)c.x, (double)c.y) > r - 0.5) inside = false;
          c += ivec2(s.x, s.z);
          rc.x0 = std::min(rc.x0, c.x); rc.z0 = std::min(rc.z0, c.y); rc.x1 = std::max(rc.x1, c.x); rc.z1 = std::max(rc.z1, c.y);
        }
        if (!inside) continue;
        bool clash = false;
        for (const Rect& t : taken) if (rc.hits(t, gap)) { clash = true; break; }
        for (int o = 0; o < 4 && !clash; o++) if (rc.hits(streets[o], setback)) clash = true;
        if (clash) continue;
        // its frame: its door to the street at the middle of its front
        Frame f; f.w = rm.w; f.d = rm.d; f.mirror = (pick >> 3) & 1;
        f.fin = dirOf2(Pp);
        f.left = (f.fin + 3) & 3;
        const int um = (u0 + u1) / 2;
        f.front = ivec2(s.x, s.z) + A * um + Pp * (v0 + 1);
        f.ix0 = rc.x0 + 1; f.iz0 = rc.z0 + 1; f.ix1 = rc.x1 - 1; f.iz1 = rc.z1 - 1;
        SettleBld b; b.kind = kind; b.x0 = rc.x0; b.z0 = rc.z0; b.x1 = rc.x1; b.z1 = rc.z1; b.h = rm.h; b.plan = pick; b.mirror = f.mirror;
        b.worker = jobs.contains(kind) ? jobs[kind].get<std::string>() : std::string();
        const int idx = (int)P.blds.size();
        P.blds.push_back(b);
        building(P.blds.back(), rm, f, idx);
        // the way from its door to the street
        for (int v = half + 1; v <= v0 - 1; v++) { const ivec2 c = ivec2(s.x, s.z) + A * um + Pp * v; P.paved.push_back(c); }
        taken.push_back(rc);
        armEnd[a] = std::max(armEnd[a], u1 + 2);
        for (const ivec2& c : cn) reach = std::max(reach, (int)std::ceil(std::hypot((double)(c.x - s.x), (double)(c.y - s.z))));
        placed = true;
      }
    }
    if (P.blds.empty()) return false;
    // the plaza, paved; the streets out to the last building on each, paved
    for (int dz = -p; dz <= p; dz++) for (int dx = -p; dx <= p; dx++) P.paved.push_back(ivec2(s.x + dx, s.z + dz));
    for (int a = 0; a < 4; a++) for (int u = p + 1; u <= armEnd[a]; u++) for (int v = -half; v <= half; v++) P.paved.push_back(ivec2(s.x, s.z) + D2(a) * u + D2((a + 1) & 3) * v);
    for (int a = 0; a < 4; a++) reach = std::max(reach, armEnd[a] + 1);
    P.reach = reach + 2;
    // the plaza's things: the well, benches by it, the notice board, the stalls in its corners, lamps
    const int F = P.F;
    auto take = [&](int x, int z) { if (used.count({x, z})) return false; used[{x, z}] = F + 1; return true; };
    take(s.x, s.z); put(s.x, F + 1, s.z, B("sv_well"), 0);
    for (int sx : {-1, 1}) if (take(s.x + 2 * sx, s.z)) {
      put(s.x + 2 * sx, F + 1, s.z, B("sv_bench"), (u8)(((sx > 0 ? 3 : 1) + 2) & 3));
      SettleSpot sp; sp.at = ivec3(s.x + 2 * sx, F + 1, s.z); sp.face = sx > 0 ? 3 : 1; sp.kind = "seat"; P.spots.push_back(sp);
    }
    if (take(s.x + 3, s.z - 3)) put(s.x + 3, F + 1, s.z - 3, B("sv_notice_board"), (u8)((2 + 2) & 3));
    const auto& cols = J(T, "colours");
    const int traders = (int)std::count(roles.begin(), roles.end(), std::string("trader"));
    static const int CORNER[4][2] = {{-1, -1}, {1, 1}, {1, -1}, {-1, 1}};
    for (int i = 0; i < std::min(4, traders); i++) {
      const int sx = CORNER[i][0], sz = CORNER[i][1];
      const int x = s.x + sx * (p - 2), z = s.z + sz * (p - 2);
      if (!take(x, z)) continue;
      const int front = sz > 0 ? 0 : 2;   // (toward the plaza's middle)
      const std::string col = cols.is_array() && !cols.empty() ? cols[(size_t)(rng.next() % cols.size())].get<std::string>() : "red";
      put(x, F + 1, z, B("sv_stall_" + col, "sv_stall_red"), (u8)((front + 2) & 3));
      SettleSpot sp; sp.at = ivec3(x, F + 1, z + sz); sp.face = front; sp.kind = "stall"; P.spots.push_back(sp);
      take(x, z + sz);
    }
    for (int sx : {-1, 1}) for (int sz : {-1, 1}) if (take(s.x + sx * p, s.z + sz * p)) put(s.x + sx * p, F + 1, s.z + sz * p, B("sv_lamp_post"), 0);
    // lamp posts along the streets, at their edges, clear of the doors; a guard's post at each street's end
    const int every = std::max(4, jint(ST, "lampEvery", 9));
    for (int a = 0; a < 4; a++) {
      for (int u = p + 1 + every / 2, k = 0; u < armEnd[a]; u += every, k++) {
        const ivec2 c = ivec2(s.x, s.z) + D2(a) * u + D2((a + 1) & 3) * ((k % 2 ? 1 : -1) * (half + 1));
        bool nearDoor = false;
        for (const SettleBld& b : P.blds) if (std::abs(b.doorAt.x - c.x) + std::abs(b.doorAt.z - c.y) <= 2) nearDoor = true;
        bool inBld = false;
        for (const SettleBld& b : P.blds) if (c.x >= b.x0 - 1 && c.x <= b.x1 + 1 && c.y >= b.z0 - 1 && c.y <= b.z1 + 1) inBld = true;
        if (nearDoor || inBld || !take(c.x, c.y)) continue;
        put(c.x, F + 1, c.y, B("sv_lamp_post"), 0);
      }
      const ivec2 g = ivec2(s.x, s.z) + D2(a) * armEnd[a];
      SettleSpot sp; sp.at = ivec3(g.x, F + 1, g.y); sp.face = a; sp.kind = "guard"; P.spots.push_back(sp);
    }
    for (int k = 0; k < 10; k++) {   // places to stand about on the plaza
      const int x = s.x + (int)rng.rangeInt(-p + 1, p - 1), z = s.z + (int)rng.rangeInt(-p + 1, p - 1);
      if (used.count({x, z}) || (std::abs(x - s.x) <= 1 && std::abs(z - s.z) <= 1)) continue;
      SettleSpot sp; sp.at = ivec3(x, F + 1, z); sp.face = (int)(rng.next() % 4); sp.kind = "plaza"; P.spots.push_back(sp);
    }
    // the folk: each a role, a people, a bed and a place of work
    const json peoplesW = [&] { json w = json::object(); for (auto& [k, v] : J(T, "cultures").items()) w[k] = 1; return w; }();
    const double mixShare = J(N, "mixShare").is_number() ? N["mixShare"].get<double>() : 0.3;
    std::vector<int> freeBeds;
    for (size_t i = 0; i < P.spots.size(); i++) if (P.spots[i].kind == "bed") freeBeds.push_back((int)i);
    int traderN = 0, guardN = 0;
    const int guards = jint(S, "guards", 1);
    for (int g = 0; g < guards; g++) roles.push_back("guard");
    for (size_t i = 0; i < roles.size(); i++) {
      SettleFolk fk; fk.role = roles[i]; fk.seed = (u32)seeds::mix64(((u64)P.seed << 20) ^ (i * 0x9E37ull));
      fk.people = P.mixed && unitOf(seeds::mix64(fk.seed ^ 0x77)) < mixShare ? pickW(peoplesW, fk.seed ^ 0x78ull) : s.people;
      if (fk.role == "leader") {
        for (size_t bi = 0; bi < P.blds.size(); bi++) if (P.blds[bi].worker == "leader") { fk.bed = P.spotOf("bed", (int)bi); fk.work = P.blds[bi].work; fk.home = (int)bi; }
        if (fk.bed >= 0) freeBeds.erase(std::remove(freeBeds.begin(), freeBeds.end(), fk.bed), freeBeds.end());
      } else if (fk.role != "guard") {
        for (size_t k = 0; k < freeBeds.size(); k++) {
          const SettleSpot& b = P.spots[(size_t)freeBeds[k]];
          if (b.bld >= 0 && P.blds[(size_t)b.bld].worker == "leader") continue;   // (the leader's own)
          fk.bed = freeBeds[k]; fk.home = b.bld; freeBeds.erase(freeBeds.begin() + (long)k); break;
        }
        if (fk.role == "trader") {
          int n = 0;
          for (size_t k = 0; k < P.spots.size(); k++) if (P.spots[k].kind == "stall") { if (n == traderN) { fk.work = (int)k; break; } n++; }
          traderN++;
        } else if (fk.role != "folk") {
          for (const SettleBld& b : P.blds) if (b.worker == fk.role && b.work >= 0) { fk.work = b.work; break; }
        }
      } else {
        int n = 0;
        for (size_t k = 0; k < P.spots.size(); k++) if (P.spots[k].kind == "guard") { if (n == guardN) { fk.work = (int)k; break; } n++; }
        guardN++;
      }
      P.folk.push_back(fk);
    }
    return true;
  }
};

std::mutex g_planMx;
std::map<std::string, std::shared_ptr<const SettlePlan>> g_plans;
}  // namespace

std::shared_ptr<const SettlePlan> settlePlanFresh(const SettleSite& s) {
  auto M = std::make_unique<Maker>(s);
  if (!M->make(s)) return nullptr;
  return std::make_shared<SettlePlan>(std::move(M->P));
}

std::shared_ptr<const SettlePlan> settlePlan(const SettleSite& s) {
  const std::string key = settleId(s) + "|" + s.size + "|" + s.people + "|" + std::to_string(s.F) + "|" + std::to_string(s.h);
  {
    std::lock_guard<std::mutex> lk(g_planMx);
    auto it = g_plans.find(key);
    if (it != g_plans.end()) return it->second;
  }
  auto M = std::make_unique<Maker>(s);
  std::shared_ptr<SettlePlan> p;
  if (M->make(s)) p = std::make_shared<SettlePlan>(std::move(M->P));
  std::lock_guard<std::mutex> lk(g_planMx);
  if (g_plans.size() > 64) g_plans.clear();   // (a few at a time are ever about)
  g_plans[key] = p;
  return p;
}

// ---------------------------------------------------------------------------------------------------------------- building it
void buildSettlement(const SettlePlan& p, SettleWriter& W, double (*top)[16]) {
  const Registry& R = reg();
  const json& T = settleTable();
  const json& C = J(J(T, "cultures"), p.people.c_str());
  const int skirt = jint(J(T, "numbers"), "skirt", 12), F = p.F, rf = p.reach;
  if (p.cx + rf + skirt < W.bx || p.cx - rf - skirt > W.bx + 15 || p.cz + rf + skirt < W.bz || p.cz - rf - skirt > W.bz + 15) return;
  auto B = [&](const std::string& k, const char* or_) { const BlockId b = R.blockId(k); return b ? b : R.blockId(or_); };
  // the land: level under it, eased to it round its edge; whatever grew or stood there cleared
  for (int lz = 0; lz < 16; lz++) for (int lx = 0; lx < 16; lx++) {
    const int x = W.bx + lx, z = W.bz + lz;
    const float d = std::hypot((float)(x - p.cx), (float)(z - p.cz));
    if (d > rf + skirt + 0.5f) continue;
    const int hc = W.ground(x, z);
    int fy = F;
    if (d > rf + 0.5f) {
      const float t = std::clamp((d - rf) / (float)skirt, 0.f, 1.f), e = t * t * (3 - 2 * t);
      fy = (int)std::lround(F + (std::max(hc, W.fluid ? W.fluidLevel : 0) - F) * e);
    }
    int depth = 0;
    for (int y = fy; y >= std::min(hc, fy) - 2 && y > 2; y--, depth++) W.put(x, y, z, W.groundBlock(x, z, depth), 0);
    for (int y = fy + 1; y <= std::max(hc, fy) + 24 && y < 250; y++) W.put(x, y, z, W.fluid && y <= W.fluidLevel ? W.fluid : AIR, 0);
    if (top) top[lz][lx] = fy + 0.5;
  }
  // its paving, then everything it sets
  const BlockId plaza = B(C.value("plaza", std::string("cobblestone")), "cobblestone"), street = B(C.value("street", std::string("gravel")), "gravel");
  for (const ivec2& c : p.paved) {
    if (c.x < W.bx || c.x > W.bx + 15 || c.y < W.bz || c.y > W.bz + 15) continue;
    const bool inPlaza = std::abs(c.x - p.cx) <= p.plaza && std::abs(c.y - p.cz) <= p.plaza;
    W.put(c.x, F, c.y, inPlaza ? plaza : street, 0);
  }
  for (const SettleCell& c : p.cells) {
    if (c.x < W.bx || c.x > W.bx + 15 || c.z < W.bz || c.z > W.bz + 15) continue;
    W.put(c.x, c.y, c.z, c.id, c.meta);
  }
  for (const auto& [at, e] : p.bes) if (at.x >= W.bx && at.x <= W.bx + 15 && at.z >= W.bz && at.z <= W.bz + 15) W.be(at.x, at.y, at.z, e);
}

}  // namespace dq
