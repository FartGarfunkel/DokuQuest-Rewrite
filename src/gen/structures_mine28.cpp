// gen/structures_mine28.cpp — what terrain version 28 adds to a mineshaft (gen/structures_places.cpp builds each
// level's corridors, supports, rails, halls and rooms):
//   the lower workings   a second level ten to twelve blocks under the first, older and darker (dark oak on stone-brick
//                        posts), reached by a winze: a stair winding down a shaft beside the first corridor
//   cave-ins             stretches where the roof came down: heaps of rubble across the corridor with one low lane left
//                        to scramble over, the beam gone, a fallen timber on the heap, no rails
//   working faces        a dead end where they were still digging: ore in the rock beyond it (coal, copper and tin near
//                        the top; iron and a little gold lower; gold, redstone and a rare diamond in the deep), scaffolding,
//                        a barrel of what was won, a lamp left hanging
//   timber by the land   acacia under the dry lands
// Chests of the lower workings hold more of the mine's own loot. Worlds older than terrain 28 have none of this.
#include "gen/mineshaft.h"
#include "gen/build_kit.h"

namespace dq {
using kit::TORCH_ON;

namespace {
bool inCorridor(const std::vector<MineSeg>& segs, int x, int z, int pad = 1) {
  for (const auto& s : segs) {
    const bool alongX = s.dir == 1 || s.dir == 3;
    if (alongX ? (x >= s.x0 - pad && x <= s.x1 + pad && z >= s.z0 - pad && z <= s.z1 + pad && std::abs(z - s.z) <= pad)
               : (z >= s.z0 - pad && z <= s.z1 + pad && x >= s.x0 - pad && x <= s.x1 + pad && std::abs(x - s.x) <= pad)) return true;
  }
  return false;
}
int segLen(const MineSeg& s) { return std::abs((s.dir == 1 || s.dir == 3) ? s.ex - s.x : s.ez - s.z); }

void addCaveIns(MineExt& top, const MineExt& L, int y, Mulberry32& rnd) {
  for (const MineSeg& g : L.segs) {
    const int n = segLen(g);
    if (g.spider || n < 14 || rnd() >= 0.3) continue;
    const int k = 5 + jsFloor(rnd() * (n - 9));
    const int cx = g.x + DIRX[g.dir] * k, cz = g.z + DIRZ[g.dir] * k;
    const int len = 3 + jsFloor(rnd() * 2), lane = jsFloor(rnd() * 3) - 1;
    if (L.atrium && std::abs(cx - L.atriumX) <= 9 && std::abs(cz - L.atriumZ) <= 9) continue;
    if (std::abs(cx - top.x) <= 6 && std::abs(cz - top.z) <= 6) continue;
    if (top.winze && std::abs(cx - top.wzX) <= 6 && std::abs(cz - top.wzZ) <= 6) continue;
    if (std::abs(cx - L.sp[0]) <= 6 && std::abs(cz - L.sp[2]) <= 6) continue;
    bool nearEnd = false;                       // (clear of crossings, side rooms and other corridors' ends)
    for (const MineSeg& o : L.segs) {
      if (&o == &g) continue;
      for (auto [ex, ez] : {std::pair{o.x, o.z}, std::pair{o.ex, o.ez}}) if (std::abs(ex - cx) <= 5 && std::abs(ez - cz) <= 5) nearEnd = true;
      if (inCorridor({o}, cx, cz, 4)) nearEnd = true;
    }
    if (nearEnd) continue;
    top.caveIns.push_back({cx, y, cz, g.dir == 1 || g.dir == 3, len, lane});
  }
}
void addFaces(MineExt& top, const MineExt& L, int y, int level) {
  for (const MineSeg& g : L.segs) for (int end = 0; end < 2; end++) {
    if (top.faces.size() >= 10) return;
    const int cx = end ? g.ex : g.x, cz = end ? g.ez : g.z, out = end ? g.dir : (g.dir + 2) & 3;
    if (cx == L.x && cz == L.z) continue;
    // a true dead end: nothing but rock for five blocks beyond it, no other corridor through it
    bool rock = true;
    for (const MineSeg& o : L.segs) {
      if (&o == &g) continue;
      if (inCorridor({o}, cx, cz, 2)) rock = false;
      for (int k = 1; k <= 5 && rock; k++) if (inCorridor({o}, cx + DIRX[out] * k, cz + DIRZ[out] * k, 2)) rock = false;
    }
    if (!rock) continue;
    if (L.atrium && std::abs(cx - L.atriumX) <= 9 && std::abs(cz - L.atriumZ) <= 9) continue;
    if (top.winze && std::abs(cx - top.wzX) <= 6 && std::abs(cz - top.wzZ) <= 6) continue;
    top.faces.push_back({cx, y, cz, out, level});
  }
}
} // namespace

void minePlan28(const TerrainQuery& t, Mulberry32& rnd, StructurePlan& S, MineExt& M, const TerrainColumn& c) {
  const int y = S.y;
  const OverworldGen* ow = owOf(t);
  const bool deep = ow && ow->deepStructs();
  if (c.biome == BIOME_DESERT || (c.temp > 0.45 && c.humid < -0.1)) M.wood = 1;
  M.ore = deep && y < 0;
  // the lower workings, and the winze down to them from beside the first corridor
  const MineSeg first = M.segs[0];
  const int y2 = y - (10 + jsFloor(rnd() * 3));
  const int side = rnd() < 0.5 ? (first.dir + 1) & 3 : (first.dir + 3) & 3;
  const int LIM = 36 + jsFloor(rnd() * 20), want = 10 + jsFloor(rnd() * 12);
  if ((deep || y2 >= 9) && segLen(first) >= 8) {
    // the first clear spot along the first corridor, either side of it
    int wx = 0, wz = 0, wside = -1;
    for (int k = 4; k <= segLen(first) - 3 && wside < 0; k += 2) for (int sd : {side, (side + 2) & 3}) {
      const int cx = first.x + DIRX[first.dir] * k + DIRX[sd] * 3, cz = first.z + DIRZ[first.dir] * k + DIRZ[sd] * 3;
      bool clear = !(M.atrium && std::abs(cx - M.atriumX) <= 9 && std::abs(cz - M.atriumZ) <= 9) && !(std::abs(cx - M.sp[0]) <= 5 && std::abs(cz - M.sp[2]) <= 5);
      for (size_t i = 1; i < M.segs.size() && clear; i++) if (inCorridor({M.segs[i]}, cx, cz, 3)) clear = false;
      if (clear) { wx = cx; wz = cz; wside = sd; break; }
    }
    if (wside >= 0) {
      const int toCorridor = (wside + 2) & 3, rise = y - y2;
      const int startDir = ((toCorridor - rise + 1) % 4 + 4) % 4;
      auto L = std::make_shared<MineExt>();
      L->x = wx + DIRX[startDir] * 2; L->z = wz + DIRZ[startDir] * 2;
      L->sp[0] = 1 << 28; L->sp[1] = 0; L->sp[2] = 1 << 28;
      L->pal = 2; L->wood = 2; L->corridorH = M.corridorH;
      mineGrow(L->segs, rnd, M.x, M.z, L->x, L->z, startDir, want, LIM);
      if (L->segs.size() >= 3) {
        M.lower = L; M.lowerY = y2; M.winze = true; M.wzX = wx; M.wzZ = wz; M.wzDir = startDir;
        for (const auto& s : L->segs) { S.x0 = std::min(S.x0, s.x0 - 10); S.x1 = std::max(S.x1, s.x1 + 10); S.z0 = std::min(S.z0, s.z0 - 10); S.z1 = std::max(S.z1, s.z1 + 10); }
      }
    }
  }
  addCaveIns(M, M, y, rnd);
  addFaces(M, M, y, 0);
  if (M.lower) { addCaveIns(M, *M.lower, M.lowerY, rnd); addFaces(M, *M.lower, M.lowerY, 1); }
  S.data["gen"] = 28; S.data["levels"] = M.lower ? 2 : 1;
  if (M.lower) S.data["lowerY"] = M.lowerY;
}

void mineBuild28(SP& P, const StructurePlan& S, const MineExt& M) {
  const int y = S.y;
  const i32 seed = (i32)S.seed;
  auto hf = [&](int a, int b, int c, int s) { return posHashF(a * 31 + s, b, c, seed ^ (s * 7919)); };
  if (M.lower) {
    mineBuildLevel(P, S, *M.lower, M.lowerY, false);
    // what the lower workings keep is richer
    const int ys = P.w.yShift;
    for (auto& [i, e] : P.w.ch.blockEntities) {
      const int ly = (i >> 8) - ys;
      if (ly < M.lowerY - 1 || ly > M.lowerY + 3 || !e.is_object() || e.value("lk", "") != "s:mineshaft") continue;
      const int wx = P.bx + (i & 15), wz = P.bz + ((i >> 4) & 15);
      if (!inCorridor(M.lower->segs, wx, wz, 9)) continue;
      kit::richer(P, i, "mineshaft", 1, hash32(wx, ly, wz, seed));
    }
  }
  // the winze: a stair winding up a shaft from the lower workings to the side of the first corridor
  if (M.winze) {
    const bool brick = hasBlock("stone_brick_stairs");
    kit::newelStair(P, M.wzX, M.wzZ, M.lowerY, y - M.lowerY, M.wzDir, brick ? "stone_brick_stairs" : "cobblestone_stairs", brick ? "stone_bricks" : "cobblestone");
    const int top = (M.wzDir + (y - M.lowerY) - 1) & 3;      // the side the last step is on: the corridor is beyond it
    P.put(M.wzX + DIRX[top], y + 2, M.wzZ + DIRZ[top], "torch", TORCH_ON[(top + 2) & 3]);
    P.put(M.wzX + DIRX[M.wzDir], M.lowerY + 3, M.wzZ + DIRZ[M.wzDir], "torch", TORCH_ON[(M.wzDir + 2) & 3]);
  }
  // cave-ins
  for (const MineCaveIn& c : M.caveIns) {
    if (!kit::touches(P, c.x - 5, c.z - 5, c.x + 5, c.z + 5)) continue;
    for (int a = 0; a < c.len; a++) for (int wv = -1; wv <= 1; wv++) {
      const int along = a - c.len / 2;
      const int x = c.alongX ? c.x + along : c.x + wv, z = c.alongX ? c.z + wv : c.z + along;
      if (!P.in(x, z)) continue;
      const int hgt = wv == c.lane ? (along == 0 ? 1 : 0) : 2 + (hf(x, c.y, z, 1) < 0.5);
      for (int k = 0; k < 4; k++) {
        if (k < hgt) { const double q = hf(x, c.y + k, z, 2); P.put(x, c.y + k, z, q < 0.5 ? "cobblestone" : q < 0.8 ? "gravel" : "andesite"); }
        else P.put(x, c.y + k, z, "air");                       // (the rail, the posts and the beam went with the roof)
      }
    }
    // a timber lying on the heap
    const int side = c.lane <= 0 ? 1 : -1;
    const int lx = c.alongX ? c.x : c.x + side, lz = c.alongX ? c.z + side : c.z;
    P.put(lx, c.y + 2 + (hf(lx, c.y, lz, 1) < 0.5), lz, M.wood == 1 ? "acacia_log" : "log", c.alongX ? 1 : 2);
  }
  // working faces
  for (const MineFace& f : M.faces) {
    if (!kit::touches(P, f.x - 4, f.z - 4, f.x + 4, f.z + 4)) continue;
    const int dx = DIRX[f.dir], dz = DIRZ[f.dir], px = -dz, pz = dx;
    static const std::vector<std::pair<const char*, double>> TOP = {{"coal_ore", 0.45}, {"copper_ore", 0.3}, {"tin_ore", 0.15}, {"iron_ore", 0.1}};
    static const std::vector<std::pair<const char*, double>> LOW = {{"iron_ore", 0.4}, {"coal_ore", 0.25}, {"copper_ore", 0.2}, {"tin_ore", 0.1}, {"gold_ore", 0.05}};
    static const std::vector<std::pair<const char*, double>> DEEP = {{"iron_ore", 0.3}, {"redstone_ore", 0.25}, {"gold_ore", 0.2}, {"coal_ore", 0.18}, {"diamond_ore", 0.07}};
    const auto& ores = M.ore ? DEEP : f.level ? LOW : TOP;
    // one vein to a face: mostly its ore, a little of the next
    const double pickAt = hf(f.x, f.y, f.z, 3);
    auto oreOf = [&](double r) { double acc = 0; for (auto& o : ores) { acc += o.second; if (r < acc) return o.first; } return ores.back().first; };
    const char* main = oreOf(pickAt);
    // the last bite out of the rock, three wide; the vein in what is left beyond it
    for (int wv = -1; wv <= 1; wv++) for (int hh = 0; hh <= 2; hh++) P.put(f.x + dx + px * wv, f.y + hh, f.z + dz + pz * wv, "air");
    for (int wv = -1; wv <= 1; wv++) P.put(f.x + dx + px * wv, f.y - 1, f.z + dz + pz * wv, "cobblestone");
    for (int o = 2; o <= 3; o++) for (int wv = -1; wv <= 1; wv++) for (int hh = 0; hh <= 2; hh++) {
      const int x = f.x + dx * o + px * wv, z = f.z + dz * o + pz * wv;
      const double q = hf(x, f.y + hh, z, 4);
      if (q < (o == 2 ? 0.6 : 0.35)) { const char* k = q < 0.08 ? oreOf(hf(x, f.y + hh, z, 5)) : main; if (hasBlock(k)) P.put(x, f.y + hh, z, k); }
      else if (o == 2) P.put(x, f.y + hh, z, "cobblestone");     // (never a hole into a cave behind the face)
    }
    if (hasBlock("scaffolding")) { P.put(f.x + dx + px, f.y, f.z + dz + pz, "scaffolding"); P.put(f.x + dx + px, f.y + 1, f.z + dz + pz, "scaffolding"); }
    kit::richer(P, P.barrel(f.x + dx - px, f.y, f.z + dz - pz, (f.dir + 2) & 3, "mineshaft"), "mineshaft", f.level, hash32(f.x, f.y, f.z, seed));
    P.put(f.x, f.y + 3, f.z, "lantern", 1);
  }
}

MineshaftView mineshaftView(const StructurePlan& S) {
  MineshaftView v;
  if (!S.ext) return v;
  const MineExt& M = extOf<MineExt>(S);
  v.y = S.y; v.x = M.x; v.z = M.z; v.segs = (int)M.segs.size(); v.caveIns = (int)M.caveIns.size(); v.faces = (int)M.faces.size(); v.wood = M.wood;
  for (const auto& s : M.segs) { v.cells.push_back({s.x, S.y, s.z}); v.cells.push_back({s.ex, S.y, s.ez}); }
  if (M.lower) {
    v.levels = 2; v.lowerY = M.lowerY; v.lowerSegs = (int)M.lower->segs.size(); v.winze = M.winze; v.wzX = M.wzX; v.wzZ = M.wzZ;
    for (const auto& s : M.lower->segs) { v.cells.push_back({s.x, M.lowerY, s.z}); v.cells.push_back({s.ex, M.lowerY, s.ez}); }
  }
  for (const auto& f : M.faces) v.faceAt.push_back({f.x, f.y, f.z, f.dir});
  return v;
}

} // namespace dq
