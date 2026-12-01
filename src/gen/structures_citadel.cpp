// gen/structures_citadel.cpp — the Nether fortress of terrain version 28: a keep with wings, towers and bridges.
//
// The plan is a web on a grid (a node every 28 blocks, up to three out from the middle each way):
//   the Keep     21 blocks square in the middle: a great hall with two rows of columns, lava glowing behind bars along
//                its walls and a throne dais with the hoard; a stair up a corner to the upper floor (armoury, archive,
//                barracks, treasury round a railed well over the hall) and on to the roof walk with its corner turrets
//   wings        on the castle side, roofed galleries with fence windows lead to halls of two floors (barracks, forge,
//                kitchen, cells below; archive, treasury, dormitory above) and the walled wart garden
//   bridges      on the other side, open spans on arched piers that go down through the lava to the rock, lamp posts
//                on their parapets, to crossings, towers, the wisps' cage platform and lookouts
//   towers       eleven square and three floors high over the deck, a stair winding up a corner, a cage or a beacon
//                fire on the top walk
// Loot is the fortress's own table; chests higher up the towers and in the throne room hold more of it.
// The deck sits a little over the land round the middle (over the lava sea where there is one): bridges span the dips,
// and where the rock rises the way is cut through it. Everything is written from the plan alone, so it is whole across
// chunk borders. Worlds older than terrain 28 keep the old fortress (gen/structures_fortress.cpp).
#include "gen/structures_common.h"
#include "gen/proc_rooms.h"
#include "gen/build_kit.h"
#include "gen/citadel.h"
#include <bit>

namespace dq {
using kit::Mix; using kit::TORCH_ON; using kit::touches;

namespace {
constexpr int G = CITADEL_GRID;
enum NKind : u8 { N_KEEP, N_CROSS, N_TOWER, N_HALL, N_WART, N_BLAZE, N_END };
struct CNode { int gx, gz; u8 kind, links; bool castle; };
struct CEdge { int a, b, dir; bool gallery; };
struct Citadel { std::vector<CNode> nodes; std::vector<CEdge> edges; };
int halfOf(u8 k) { return k == N_KEEP ? 10 : k == N_TOWER ? 5 : k == N_HALL ? 6 : k == N_WART ? 7 : k == N_BLAZE ? 4 : k == N_END ? 2 : 3; }

bool citadelPlan(const TerrainQuery& t, int x, int z, Mulberry32& rnd, StructurePlan& S) {
  // the deck: a little over the land round the middle, clear of the lava sea
  int y = DepthsGen::LAVA_Y + 46 + jsFloor(rnd() * 30);
  if (t.openNether()) {
    std::vector<int> g; int sea = -1;
    for (int dz = -48; dz <= 48; dz += 24) for (int dx = -48; dx <= 48; dx += 24) {
      const TerrainColumn c = t.terrainColumn(x + dx, z + dz);
      if (c.water > c.y) sea = std::max(sea, c.water);
      g.push_back(std::max(c.y, c.water));
    }
    std::sort(g.begin(), g.end());
    y = std::clamp(g[g.size() * 2 / 3] + 7, DepthsGen::LAVA_Y + 20, 168);
    if (sea >= 0) y = std::max(y, sea + 9);
  }
  auto E = std::make_shared<Citadel>();
  auto& N = E->nodes; auto& Ed = E->edges;
  const int castleDir = jsFloor(rnd() * 4);
  auto castleAt = [&](int gx, int gz) { return gx * DIRX[castleDir] + gz * DIRZ[castleDir] > 0; };
  auto find = [&](int gx, int gz) { for (size_t i = 0; i < N.size(); i++) if (N[i].gx == gx && N[i].gz == gz) return (int)i; return -1; };
  auto link = [&](int a, int b, int d) {
    N[a].links |= 1 << d; N[b].links |= 1 << ((d + 2) & 3);
    Ed.push_back({a, b, d, false});
  };
  N.push_back({0, 0, N_KEEP, 0, false});
  std::vector<std::pair<int, int>> queue{{0, 0}};
  const int skip = rnd() < 0.35 ? jsFloor(rnd() * 4) : -1;        // the keep: three gates, or all four
  for (size_t q = 0; q < queue.size(); q++) {
    const auto [ni, depth] = queue[q];
    const double p = depth == 0 ? 1.0 : depth == 1 ? 0.78 : depth == 2 ? 0.52 : depth == 3 ? 0.3 : 0.0;
    const int d0 = jsFloor(rnd() * 4);
    for (int k = 0; k < 4; k++) {
      const int d = (d0 + k) & 3;
      const double r = rnd();
      if (r >= p || (depth == 0 && d == skip && d != castleDir)) continue;
      const int gx = N[ni].gx + DIRX[d], gz = N[ni].gz + DIRZ[d];
      if (std::abs(gx) > 3 || std::abs(gz) > 3 || find(gx, gz) >= 0) continue;
      N.push_back({gx, gz, N_CROSS, 0, castleAt(gx, gz)});
      link(ni, (int)N.size() - 1, d);
      queue.push_back({(int)N.size() - 1, depth + 1});
    }
  }
  if (N.size() < 8) return false;   // not grand enough: try the next region
  // a few more ways between neighbours, so it is a web and not a tree
  for (size_t i = 1; i < N.size(); i++) for (int d = 1; d <= 2; d++) {
    const int j = find(N[i].gx + DIRX[d], N[i].gz + DIRZ[d]);
    if (j <= 0 || (N[i].links & (1 << d))) continue;
    if (rnd() < 0.3) link((int)i, j, d);
  }
  // what stands at each node
  bool blaze = false, wart = false; int towers = 0, halls = 0;
  for (size_t i = 1; i < N.size(); i++) {
    CNode& n = N[i];
    const bool leaf = std::popcount((unsigned)n.links) == 1;
    const double r = rnd();
    if (leaf) {
      if (n.castle && !wart) { n.kind = N_WART; wart = true; }
      else if (!n.castle && !blaze) { n.kind = N_BLAZE; blaze = true; }
      else if (n.castle) { n.kind = r < 0.6 ? N_HALL : N_TOWER; }
      else n.kind = r < 0.45 ? N_TOWER : r < 0.7 ? N_BLAZE : N_END;
    } else if (n.castle) n.kind = r < 0.5 ? N_HALL : r < 0.65 ? N_TOWER : N_CROSS;
    else n.kind = r < 0.3 ? N_TOWER : N_CROSS;
    towers += n.kind == N_TOWER; halls += n.kind == N_HALL;
  }
  for (size_t i = N.size() - 1; i > 0 && !wart; i--) if (N[i].kind == N_CROSS || N[i].kind == N_HALL) { halls -= N[i].kind == N_HALL; N[i].kind = N_WART; wart = true; }
  for (size_t i = N.size() - 1; i > 0 && !blaze; i--) if (N[i].kind == N_CROSS || N[i].kind == N_END) { N[i].kind = N_BLAZE; blaze = true; }
  for (size_t i = 1; i < N.size() && towers < 2; i++) if (N[i].kind == N_CROSS || N[i].kind == N_END) { N[i].kind = N_TOWER; towers++; }
  for (size_t i = 1; i < N.size() && halls < 2; i++) if (N[i].kind == N_CROSS) { N[i].kind = N_HALL; halls++; }
  if (towers < 2 || halls < 2 || !wart || !blaze) return false;   // (not a whole fortress: none here)
  // a gallery runs where both its ends are roofed places of the castle side (or the keep and one of them)
  for (CEdge& e : Ed) {
    const CNode &a = N[e.a], &b = N[e.b];
    auto roofed = [](const CNode& n) { return n.kind == N_KEEP || ((n.kind == N_HALL || n.kind == N_WART || n.kind == N_TOWER || n.kind == N_CROSS) && n.castle); };
    e.gallery = roofed(a) && roofed(b) && (a.castle || b.castle);
  }
  int x0 = x, x1 = x, z0 = z, z1 = z;
  json spawners = json::array();
  for (const CNode& n : N) {
    const int cx = x + n.gx * G, cz = z + n.gz * G, h = halfOf(n.kind) + 2;
    x0 = std::min(x0, cx - h); x1 = std::max(x1, cx + h); z0 = std::min(z0, cz - h); z1 = std::max(z1, cz + h);
    if (n.kind == N_BLAZE) spawners.push_back(mobAt(cx, y + 2, cz, "cinder_wisp"));
    if (n.kind == N_TOWER && ((n.gx + n.gz) & 1)) spawners.push_back(mobAt(cx + 1, y + 20, cz + 1, "cinder_wisp"));
    if (n.kind == N_HALL) spawners.push_back(mobAt(cx, y + 1, cz, "wither_skeleton"));
    if (n.kind == N_KEEP) { spawners.push_back(mobAt(cx - 6, y + 9, cz + 6, "wither_skeleton")); spawners.push_back(mobAt(cx + 6, y + 9, cz - 6, "wither_skeleton")); }
  }
  S.x0 = x0; S.x1 = x1; S.z0 = z0; S.z1 = z1; S.y = y; S.hashDy = 0; S.cx = x; S.cz = z; S.name = "a Nether Fortress";
  S.data = {{"gen", 28}, {"spawners", spawners}, {"nodes", (int)N.size()}, {"towers", towers}, {"halls", halls}};
  S.ext = E;
  return true;
}

struct Draw {
  SP& P; const Citadel& C; const StructurePlan& S;
  const int y;
  const BlockId NB = bid(PLK("nether_bricks", "blackstone")), FENCE = bid(PLK("nether_brick_fence", "nether_bricks")),
                STAIR = bid(PLK("nether_brick_stairs", "nether_bricks")), SLAB = bid(PLK("nether_brick_slab", "nether_bricks")),
                RED = bid(PLK("red_nether_bricks", "nether_bricks")), CHIS = bid(PLK("chiseled_nether_bricks", "nether_bricks")),
                CRACK = bid(PLK("cracked_nether_bricks", "nether_bricks")), FLOOR = bid(PLK("polished_blackstone", "nether_bricks")),
                BARS = bid(PLK("iron_bars", "nether_brick_fence"));
  const char* lamp = hasBlock("soul_lantern") ? "soul_lantern" : "lantern";
  const char* fire = hasBlock("brazier") ? "brazier" : "magma_block";
  i32 seed() const { return (i32)S.seed; }
  double h(int a, int b, int c, int s) const { return posHashF(a * 31 + s, b, c, seed() ^ (s * 7919)); }
  void center(const CNode& n, int& cx, int& cz) const { cx = S.cx + n.gx * G; cz = S.cz + n.gz * G; }
  // a wall block: brick, a cracked one now and then, a red course at `band`
  void wall(int x, int yy, int z, int band = -999) { P.putId(x, yy, z, yy == band ? RED : h(x, yy, z, 1) < 0.1 ? CRACK : NB); }
  void air(int x, int y0, int y1, int z) { for (int yy = y0; yy <= y1; yy++) P.put(x, yy, z, "air"); }
  // a leg from `top` down through air and lava to the rock (a read of this one column of the chunk being made)
  void pier(int x, int z, int top) {
    if (!P.in(x, z)) return;
    for (int yy = top; yy > 5; yy--) {
      const BlockId cur = P.get(x, yy, z);
      if (yy < top && cur != NOBLOCK && tSolid(cur) && !tLiquid(cur)) break;
      P.putId(x, yy, z, NB);
    }
  }
  int chest(int x, int yy, int z, int f, int extra) {
    const int i = P.chest(x, yy, z, f, "nether_fortress");
    kit::richer(P, i, "nether_fortress", extra, hash32(x, yy, z, seed()));
    return i;
  }
  void banner(int x, int yy, int z, int toward) {
    const u8 f = (u8)(((toward + 2) & 3) | 8);
    const double c = h(x, yy, z, 19);
    const char* ban = c < 0.5 ? "black_banner" : c < 0.82 ? "red_banner" : "gray_banner";
    if (!hasBlock(ban)) return;
    P.put(x, yy, z, ban, f); P.put(x, yy - 1, z, ban, (u8)(f | 4));
  }
  // a square shell: walls from y0 to y1 round (cx, cz) at `H`, fence slits in the rows `win`..win+1
  void shell(int cx, int cz, int H, int y0, int y1, int win = -999, int band = -999) {
    for (int a = -H; a <= H; a++) for (int s = 0; s < 4; s++) {
      const int x = s == 0 ? cx + a : s == 1 ? cx + H : s == 2 ? cx + a : cx - H, z = s == 0 ? cz - H : s == 1 ? cz + a : s == 2 ? cz + H : cz + a;
      if (!P.in(x, z)) continue;
      const bool slit = std::abs(a) < H - 1 && ((a + 300) % 3 == 0) && std::abs(a) > 2;
      for (int yy = y0; yy <= y1; yy++) { if (slit && (yy == win || yy == win + 1)) P.putId(x, yy, z, FENCE); else wall(x, yy, z, band); }
    }
  }
  void slabFloor(int cx, int cz, int H, int yy, bool fancy) {
    for (int z = cz - H; z <= cz + H; z++) for (int x = cx - H; x <= cx + H; x++) {
      if (!P.in(x, z)) continue;
      const int m = std::max(std::abs(x - cx), std::abs(z - cz));
      P.putId(x, yy, z, fancy && m < H ? (((x + z) & 1) ? FLOOR : NB) : NB);
    }
  }
  // battlements round the top of a shell: a course, then every other block a merlon; the corners taller
  void battlement(int cx, int cz, int H, int yy) {
    for (int a = -H; a <= H; a++) for (int s = 0; s < 4; s++) {
      const int x = s == 0 ? cx + a : s == 1 ? cx + H : s == 2 ? cx + a : cx - H, z = s == 0 ? cz - H : s == 1 ? cz + a : s == 2 ? cz + H : cz + a;
      P.putId(x, yy, z, NB);
      if (std::abs(a) == H) { P.putId(x, yy + 1, z, NB); P.putId(x, yy + 2, z, SLAB); }
      else if ((a + H) & 1) P.putId(x, yy + 1, z, NB);
    }
  }
  // a doorway through side d of a square place: three wide, four high, shouldered
  void doorway(int cx, int cz, int H, int d, int yy) {
    for (int a = -1; a <= 1; a++) {
      const int x = cx + DIRX[d] * H - DIRZ[d] * a, z = cz + DIRZ[d] * H + DIRX[d] * a;
      if (!P.in(x, z)) continue;
      P.putId(x, yy, z, FLOOR);
      air(x, yy + 1, yy + 4, z);
      if (a) P.putId(x, yy + 4, z, STAIR, (u8)(4 | (a < 0 ? (d + 3) & 3 : (d + 1) & 3)));
    }
  }
  void furnish(int cx, int yy, int cz, int r, int H, const char* kind, int extra) {
    const u32 s = hash32(cx, yy, cz, seed());
    furnishPlaced(P, cx, yy, cz, r, r, H, kind, s, (s >> 8) & 1 ? PAL_BLACK : PAL_NETHER, 1 + (s >> 5) % 2,
                  [&](int x, int y2, int z, const char*, bool) {
                    const int dx = cx - x, dz = cz - z;
                    chest(x, y2, z, std::abs(dx) >= std::abs(dz) ? (dx >= 0 ? 1 : 3) : (dz >= 0 ? 2 : 0), extra);
                  });
  }

  // ---- the ways between: an open bridge on arched piers, or a roofed gallery ----
  void edge(const CEdge& e) {
    const CNode &A = C.nodes[e.a], &B = C.nodes[e.b];
    int ax, az, bx2, bz2; center(A, ax, az); center(B, bx2, bz2);
    if (!touches(P, std::min(ax, bx2) - 3, std::min(az, bz2) - 3, std::max(ax, bx2) + 3, std::max(az, bz2) + 3)) return;
    const int dx = DIRX[e.dir], dz = DIRZ[e.dir], px = -dz, pz = dx;
    const int s0 = halfOf(A.kind) + 1, s1 = G - halfOf(B.kind) - 1, mid = (s0 + s1) / 2;
    for (int d = s0; d <= s1; d++) {
      const int ph = ((d - mid) % 8 + 8) % 8;        // a pier under the middle and every eight from it
      const bool atPier = ph == 0 && d > s0 + 1 && d < s1 - 1;
      for (int k = -2; k <= 2; k++) {
        const int x = ax + dx * d + px * k, z = az + dz * d + pz * k;
        if (!P.in(x, z)) continue;
        P.putId(x, y, z, std::abs(k) == 2 || e.gallery ? NB : (((d + k) & 1) ? NB : FLOOR));
        P.putId(x, y - 1, z, NB);
        // the arch under it: deeper by the pier, and the pier itself down to the rock
        if (ph == 1 || ph == 7) { P.putId(x, y - 2, z, NB); P.putId(x, y - 3, z, STAIR, (u8)(4 | (ph == 1 ? (e.dir + 2) & 3 : e.dir))); }
        else if (ph == 2 || ph == 6) P.putId(x, y - 2, z, STAIR, (u8)(4 | (ph == 2 ? (e.dir + 2) & 3 : e.dir)));
        if (atPier) pier(x, z, y - 2);
        if (!e.gallery) {
          if (std::abs(k) == 2) {
            // the parapet: a course of brick, fence over it, a post and a lamp every eight
            P.putId(x, y + 1, z, NB);
            if (ph == 4) { P.putId(x, y + 2, z, NB); P.putId(x, y + 3, z, FENCE); P.put(x, y + 4, z, lamp, 0); air(x, y + 5, y + 5, z); }
            else { P.putId(x, y + 2, z, FENCE); air(x, y + 3, y + 5, z); }
          } else air(x, y + 1, y + 5, z);
        } else {
          if (std::abs(k) == 2) for (int hh = 1; hh <= 4; hh++) { if ((hh == 2 || hh == 3) && d % 3 == 1) P.putId(x, y + hh, z, FENCE); else wall(x, y + hh, z); }
          else air(x, y + 1, y + 4, z);
          P.putId(x, y + 5, z, NB);
          if (std::abs(k) <= 1) P.putId(x, y + 6, z, k ? SLAB : NB);
        }
      }
      if (atPier) for (int o : {-1, 1}) for (int k = -1; k <= 1; k++) pier(ax + dx * (d + o) + px * k, az + dz * (d + o) + pz * k, y - 2);
      if (!e.gallery) continue;
      // the gallery's dressing, against its walls (the middle stays clear)
      const int along = d - s0;
      const bool window = d % 3 == 1, inner = d > s0 + 1 && d < s1 - 1;
      const int side = h(ax + dx * d, y, az + dz * d, 7) < 0.5 ? 1 : -1;
      for (int k : {-1, 1}) {
        const int x = ax + dx * d + px * k, z = az + dz * d + pz * k;
        if (!P.in(x, z)) continue;
        const int toward = k > 0 ? (e.dir + 1) & 3 : (e.dir + 3) & 3;
        const double roll = h(x, y, z, 11);
        if (along % 6 == 3) { P.put(x, y + 4, z, lamp, 1); continue; }
        if (!inner) continue;
        if (!window && roll < 0.10) banner(x, y + 3, z, toward);
        else if (!window && k == side && roll < 0.15) chest(x, y + 1, z, (toward + 2) & 3, 0);
        else if (k == side && roll < 0.22) P.put(x, y + 1, z, h(x, y, z, 43) < 0.3 ? "magma_block" : fire);
      }
    }
  }

  // ---- the places ----
  template <class F> void links(const CNode& n, F f) { for (int d = 0; d < 4; d++) if (n.links & (1 << d)) f(d); }
  void footing(int cx, int cz, int H, bool whole) {
    // legs under the walls, close together; `whole`: every wall column (a keep, a tower)
    for (int a = -H; a <= H; a++) {
      if (!whole && std::abs(a) != H && (a + H) % 3) continue;
      pier(cx + a, cz - H, y - 1); pier(cx + a, cz + H, y - 1); pier(cx - H, cz + a, y - 1); pier(cx + H, cz + a, y - 1);
    }
  }

  void keep(const CNode& n) {
    int cx, cz; center(n, cx, cz);
    const int H = 10, hallTop = y + 7, up = y + 8, upTop = y + 13, roof = y + 14;
    slabFloor(cx, cz, H, y, true); slabFloor(cx, cz, H, y - 1, false);
    for (int z = cz - H + 1; z <= cz + H - 1; z++) for (int x = cx - H + 1; x <= cx + H - 1; x++) if (P.in(x, z)) { air(x, y + 1, hallTop, z); air(x, up + 1, upTop, z); }
    shell(cx, cz, H, y + 1, upTop, up + 2, y + 4);
    slabFloor(cx, cz, H - 1, up, true);
    slabFloor(cx, cz, H, roof, false);
    battlement(cx, cz, H, roof + 1);
    footing(cx, cz, H, true);
    // the back of the hall: the side with no gate (or the one across from the first gate)
    int back = -1; for (int d = 0; d < 4; d++) if (!(n.links & (1 << d))) { back = d; break; }
    if (back < 0) back = 0;
    kit::Frame F{cx + DIRX[back] * (H - 1), cz + DIRZ[back] * (H - 1), (back + 2) & 3};   // u out from the back wall, v along it
    // two rows of columns down the hall, carved heads and feet, lamps on chains between
    for (int u : {6, 12, 17}) for (int v : {-4, 4}) {
      const int x = F.x(u, v), z = F.z(u, v);
      for (int yy = y + 1; yy <= hallTop; yy++) P.putId(x, yy, z, yy == y + 1 || yy == hallTop ? CHIS : NB);
      for (int d = 0; d < 4; d++) P.putId(x + DIRX[d], hallTop, z + DIRZ[d], STAIR, (u8)(4 | ((d + 2) & 3)));
    }
    for (int u : {4, 9, 14}) {
      const int x = F.x(u, 0), z = F.z(u, 0);
      if (hasBlock("chain")) { P.put(x, hallTop, z, "chain"); P.put(x, hallTop - 1, z, "chain"); }
      P.put(x, hallTop - 2, z, lamp, 1);
    }
    // lava behind bars along the two long walls
    for (int v : {-8, 8}) for (int u = 2; u <= 16; u++) {
      const int x = F.x(u, v), z = F.z(u, v);
      if (std::abs(u - 9) <= 2 || (x <= cx - 5 && z <= cz - 5)) continue;          // (clear of the side gates and the stair)
      if (u % 4 == 1) { for (int yy = y + 1; yy <= y + 2; yy++) wall(x, yy, z); continue; }
      P.put(x, y, z, "lava"); P.putId(x, y - 1, z, NB);
      const int ix = F.x(u, v > 0 ? 7 : -7), iz = F.z(u, v > 0 ? 7 : -7);
      P.putId(ix, y + 1, iz, BARS);
    }
    // the throne dais: three steps wide of the back wall, the high seat, the hoard, fires and banners
    for (int v = -5; v <= 5; v++) {
      for (int u = 0; u <= 2; u++) P.putId(F.x(u, v), y + 1, F.z(u, v), u == 2 ? RED : NB);
      P.putId(F.x(3, v), y + 1, F.z(3, v), STAIR, (u8)back);
    }
    P.putId(F.x(0, 0), y + 2, F.z(0, 0), CHIS); P.putId(F.x(0, 0), y + 3, F.z(0, 0), CHIS);
    P.putId(F.x(1, 0), y + 2, F.z(1, 0), STAIR, (u8)back);                         // the seat
    for (int v : {-1, 1}) P.putId(F.x(0, v), y + 2, F.z(0, v), NB);                 // its arms
    for (int v : {-3, 3}) chest(F.x(0, v), y + 2, F.z(0, v), F.fwd(), 2);
    for (int v : {-5, 5}) P.put(F.x(1, v), y + 2, F.z(1, v), fire);
    for (int v : {-4, -2, 2, 4}) banner(F.x(0, v), y + 6, F.z(0, v), back);
    for (int v : {-6, 6}) for (int u = 6; u <= 14; u += 4) P.put(F.x(u, v), y + 1, F.z(u, v), u == 10 ? fire : (hasBlock("decorated_pot") ? "decorated_pot" : "barrel"));
    // the upper floor: a railed well over the hall, four furnished quarters round it
    for (int dz = -3; dz <= 3; dz++) for (int dx = -3; dx <= 3; dx++) {
      const int m = std::max(std::abs(dx), std::abs(dz));
      if (m <= 2) P.put(cx + dx, up, cz + dz, "air");
      else P.putId(cx + dx, up + 1, cz + dz, FENCE);
    }
    static const char* Q[4] = {"armoury", "archive", "barracks", "treasury"};
    int qi = (int)(h(cx, y, cz, 5) * 4);
    for (int sx : {-1, 1}) for (int sz : {-1, 1}) {
      if (sx < 0 && sz < 0) continue;                                              // (the stair's corner)
      furnish(cx + sx * 6, up + 1, cz + sz * 6, 2, 5, Q[qi++ & 3], 1);
    }
    if (hasBlock("monster_spawner")) { P.spawner(cx - 6, up + 1, cz + 6, "wither_skeleton"); P.spawner(cx + 6, up + 1, cz - 6, "wither_skeleton"); }
    for (int d = 0; d < 4; d++) P.put(cx + DIRX[d] * 5, upTop, cz + DIRZ[d] * 5, lamp, 1);
    // the stair up the north-west corner: hall to upper floor to roof
    kit::newelStair(P, cx - 7, cz - 7, y + 1, roof - y, 1, "nether_brick_stairs", "nether_bricks");
    // the roof walk: a beacon fire in the middle, turrets on the corners
    P.putId(cx, roof + 1, cz, CHIS); P.put(cx, roof + 2, cz, fire);
    for (int sx : {-1, 1}) for (int sz : {-1, 1}) {
      const int tx = cx + sx * H, tz = cz + sz * H;
      for (int dz = -1; dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++) {
        for (int yy = roof + 1; yy <= roof + 5; yy++) P.putId(tx + dx, yy, tz + dz, (dx || dz) ? (yy == roof + 3 && (dx == 0 || dz == 0) ? FENCE : NB) : NB);
        P.putId(tx + dx, roof + 6, tz + dz, (dx && dz) ? SLAB : NB);
      }
      P.putId(tx, roof + 7, tz, NB); P.putId(tx, roof + 8, tz, FENCE); P.put(tx, roof + 9, tz, lamp, 0);
      for (int dz = -1; dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++) pier(tx + dx, tz + dz, y - 1);
    }
    links(n, [&](int d) { doorway(cx, cz, H, d, y); });
  }

  void tower(const CNode& n) {
    int cx, cz; center(n, cx, cz);
    const int H = 5, top = y + 18;
    slabFloor(cx, cz, H, y, true); slabFloor(cx, cz, H, y - 1, false);
    for (int z = cz - H + 1; z <= cz + H - 1; z++) for (int x = cx - H + 1; x <= cx + H - 1; x++) if (P.in(x, z)) air(x, y + 1, top - 1, z);
    for (int f = 0; f < 3; f++) shell(cx, cz, H, y + 1 + f * 6, y + 6 + f * 6, y + 3 + f * 6, y + 6 + f * 6);
    for (int f = 1; f <= 2; f++) slabFloor(cx, cz, H - 1, y + f * 6, false);
    slabFloor(cx, cz, H, top, false);
    battlement(cx, cz, H, top + 1);
    footing(cx, cz, H, true);
    // each floor: something stored, a chest that is richer the higher it stands, a lamp
    static const char* K[3] = {"store", "armoury", "office"};
    for (int f = 1; f <= 2; f++) {
      const int fy = y + f * 6 + 1;
      furnish(cx + 1, fy, cz + 1, 2, 4, K[(f + n.gx + n.gz + 30) % 3], f);
      chest(cx + 4, fy, cz - 1, 3, f);
      P.put(cx + 1, fy + 4, cz + 1, lamp, 1);
    }
    P.put(cx, y + 5, cz, lamp, 1);
    kit::newelStair(P, cx - 3, cz - 3, y + 1, top - y, 1, "nether_brick_stairs", "nether_bricks");
    // the top walk: a cage of wisps, or a beacon fire
    if ((n.gx + n.gz) & 1) {
      for (int d = 0; d < 4; d++) P.putId(cx + 1 + DIRX[d], top + 1, cz + 1 + DIRZ[d], STAIR, (u8)((d + 2) & 3));
      P.putId(cx + 1, top + 1, cz + 1, NB);
      P.spawner(cx + 1, top + 2, cz + 1, "cinder_wisp");
    } else { P.putId(cx + 1, top + 1, cz + 1, CHIS); P.put(cx + 1, top + 2, cz + 1, fire); }
    links(n, [&](int d) { doorway(cx, cz, H, d, y); });
  }

  void hall(const CNode& n) {
    int cx, cz; center(n, cx, cz);
    const int H = 6, up = y + 6, roof = y + 12;
    slabFloor(cx, cz, H, y, true); slabFloor(cx, cz, H, y - 1, false);
    for (int z = cz - H + 1; z <= cz + H - 1; z++) for (int x = cx - H + 1; x <= cx + H - 1; x++) if (P.in(x, z)) { air(x, y + 1, up - 1, z); air(x, up + 1, roof - 1, z); }
    shell(cx, cz, H, y + 1, roof - 1, y + 2, up);
    shell(cx, cz, H, up + 1, roof - 1, up + 2, -999);
    slabFloor(cx, cz, H - 1, up, false);
    // the roof: a low pyramid of three courses
    for (int r = 0; r <= 2; r++) for (int z = cz - H + r; z <= cz + H - r; z++) for (int x = cx - H + r; x <= cx + H - r; x++) {
      const int m = std::max(std::abs(x - cx), std::abs(z - cz));
      if (m == H - r || r == 2) P.putId(x, roof + r, z, NB); else P.put(x, roof + r, z, "air");
    }
    footing(cx, cz, H, false);
    static const char* LOW[6] = {"barracks", "forge", "kitchen", "cells", "refectory", "prison"};
    static const char* UPK[5] = {"archive", "treasury", "sleeping", "library", "shrine"};
    const u32 s = hash32(cx, y, cz, seed());
    furnish(cx, y + 1, cz, 4, 5, LOW[s % 6], 0);
    furnish(cx + 1, up + 1, cz + 1, 3, 5, UPK[(s >> 4) % 5], 1);
    chest(cx + 4, up + 1, cz + 4, 3, 1);
    P.spawner(cx, y + 1, cz, "wither_skeleton");
    for (int d = 0; d < 4; d++) { P.put(cx + DIRX[d] * 3, up - 1, cz + DIRZ[d] * 3, lamp, 1); P.put(cx + DIRX[d] * 3, roof + 1, cz + DIRZ[d] * 3, lamp, 1); }
    kit::newelStair(P, cx - 4, cz - 4, y + 1, 6, 1, "nether_brick_stairs", "nether_bricks");
    links(n, [&](int d) {
      doorway(cx, cz, H, d, y);
      for (int a = -1; a <= 1; a++) for (int o = 1; o <= 2; o++) {     // the way in kept clear of the furniture
        const int x = cx + DIRX[d] * (H - o) - DIRZ[d] * a, z = cz + DIRZ[d] * (H - o) + DIRX[d] * a;
        if (P.in(x, z)) air(x, y + 1, y + 4, z);
      }
    });
  }

  void wart(const CNode& n) {
    int cx, cz; center(n, cx, cz);
    const int H = 7;
    const BlockId SOUL = bid(PLK("soul_sand", "soul_soil")), WART = bid("nether_wart");
    slabFloor(cx, cz, H, y, false); slabFloor(cx, cz, H, y - 1, false);
    for (int z = cz - H + 1; z <= cz + H - 1; z++) for (int x = cx - H + 1; x <= cx + H - 1; x++) if (P.in(x, z)) air(x, y + 1, y + 7, z);
    shell(cx, cz, H, y + 1, y + 4, y + 2, y + 4);
    battlement(cx, cz, H, y + 5);
    footing(cx, cz, H, false);
    // a covered walk inside the walls on posts; the beds in the open middle, a path across them
    for (int z = cz - H + 1; z <= cz + H - 1; z++) for (int x = cx - H + 1; x <= cx + H - 1; x++) {
      if (!P.in(x, z)) continue;
      const int dx = std::abs(x - cx), dz = std::abs(z - cz), m = std::max(dx, dz);
      if (m >= 5) { P.putId(x, y + 4, z, SLAB, 1); continue; }
      if (m == 4) { if ((dx == 4 && dz == 4) || ((dx == 4 ? dz : dx) % 2 == 0 && (dx == 4 ? dz : dx) != 0)) for (int yy = y + 1; yy <= y + 3; yy++) P.putId(x, yy, z, yy == y + 3 ? NB : FENCE); continue; }
      if (dx == 0 || dz == 0) { P.putId(x, y, z, FLOOR); continue; }
      P.putId(x, y, z, SOUL);
      if (WART != NOBLOCK) P.putId(x, y + 1, z, WART, (u8)std::min(3, (int)(h(x, 0, z, 9) * 5)));
    }
    P.putId(cx, y, cz, CHIS); P.put(cx, y + 1, cz, fire);
    int back = 0; links(n, [&](int d) { back = (d + 2) & 3; });
    chest(cx + DIRX[back] * 6, y + 1, cz + DIRZ[back] * 6, (back + 2) & 3, 1);
    P.barrel(cx + DIRX[back] * 6 - DIRZ[back] * 2, y + 1, cz + DIRZ[back] * 6 + DIRX[back] * 2, (back + 2) & 3, "nether_fortress");
    for (int d = 0; d < 4; d++) P.put(cx + DIRX[d] * 6 - DIRZ[d] * 4, y + 3, cz + DIRZ[d] * 6 + DIRX[d] * 4, lamp, 1);
    links(n, [&](int d) { doorway(cx, cz, H, d, y); });
  }

  // an open platform: a crossing, the wisps' cage, a lookout
  void platform(const CNode& n) {
    int cx, cz; center(n, cx, cz);
    const int H = halfOf(n.kind);
    const bool roofed = n.castle && n.kind == N_CROSS;
    for (int z = cz - H; z <= cz + H; z++) for (int x = cx - H; x <= cx + H; x++) {
      if (!P.in(x, z)) continue;
      const int m = std::max(std::abs(x - cx), std::abs(z - cz));
      P.putId(x, y, z, m < H && ((x + z) & 1) ? FLOOR : NB); P.putId(x, y - 1, z, NB);
      if (m < H) { air(x, y + 1, y + 5, z); if (roofed) P.putId(x, y + 5, z, NB); continue; }
      if (roofed) { for (int hh = 1; hh <= 5; hh++) wall(x, y + hh, z, y + 3); continue; }
      const bool corner = std::abs(x - cx) == H && std::abs(z - cz) == H;
      P.putId(x, y + 1, z, NB);
      if (corner) { P.putId(x, y + 2, z, NB); P.putId(x, y + 3, z, FENCE); P.put(x, y + 4, z, lamp, 0); air(x, y + 5, y + 5, z); }
      else { P.putId(x, y + 2, z, n.kind == N_END && h(x, y, z, 51) < 0.3 ? AIR : FENCE); air(x, y + 3, y + 5, z); }
    }
    for (int sx : {-1, 1}) for (int sz : {-1, 1}) for (int a = 0; a <= 1; a++) for (int c = 0; c <= 1; c++) pier(cx + sx * (H - a), cz + sz * (H - c), y - 2);
    if (n.kind == N_CROSS && !roofed) for (int dz = -1; dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++) pier(cx + dx, cz + dz, y - 2);
    switch (n.kind) {
      case N_BLAZE:
        for (int dz = -2; dz <= 2; dz++) for (int dx = -2; dx <= 2; dx++) {
          if (std::abs(dx) <= 1 && std::abs(dz) <= 1) { P.putId(cx + dx, y + 1, cz + dz, NB); continue; }
          P.putId(cx + dx, y + 1, cz + dz, STAIR, (u8)(std::abs(dx) > std::abs(dz) ? (dx > 0 ? 3 : 1) : (dz > 0 ? 0 : 2)));
        }
        P.spawner(cx, y + 2, cz, "cinder_wisp");
        break;
      case N_END:
        if (h(cx, 1, cz, 4) < 0.6) chest(cx, y + 1, cz, 0, 1);
        P.barrel(cx + 1, y + 1, cz, 3, "nether_fortress");
        break;
      default:
        P.putId(cx, y, cz, CHIS);
        if (roofed) { P.put(cx, y + 4, cz, lamp, 1); for (int d = 0; d < 4; d++) if (!(n.links & (1 << d))) banner(cx + DIRX[d] * (H - 1), y + 3, cz + DIRZ[d] * (H - 1), d); }
        else P.put(cx, y + 1, cz, fire);
        break;
    }
    links(n, [&](int d) { doorway(cx, cz, H, d, y); if (!roofed) for (int a = -1; a <= 1; a++) air(cx + DIRX[d] * H - DIRZ[d] * a, y + 4, y + 5, cz + DIRZ[d] * H + DIRX[d] * a); });
  }
};

void citadelBuild(ChunkWriter& w, const StructurePlan& S) {
  SP P(w); const Citadel& C = extOf<Citadel>(S);
  Draw D{P, C, S, S.y};
  for (const CEdge& e : C.edges) D.edge(e);
  for (const CNode& n : C.nodes) {
    int cx, cz; D.center(n, cx, cz);
    const int H = halfOf(n.kind) + 2;
    if (!touches(P, cx - H, cz - H, cx + H, cz + H)) continue;
    switch (n.kind) {
      case N_KEEP: D.keep(n); break;
      case N_TOWER: D.tower(n); break;
      case N_HALL: D.hall(n); break;
      case N_WART: D.wart(n); break;
      default: D.platform(n); break;
    }
  }
}
} // namespace

bool fortressPlan28(const TerrainQuery& t, int x, int z, Mulberry32& rnd, StructurePlan& S) { return citadelPlan(t, x, z, rnd, S); }
void fortressBuild28(ChunkWriter& w, const StructurePlan& S) { citadelBuild(w, S); }
bool fortressIs28(const StructurePlan& S) { return S.data.is_object() && S.data.value("gen", 0) == 28 && S.data.contains("nodes"); }

CitadelView citadelView(const StructurePlan& S) {
  CitadelView v;
  if (!fortressIs28(S)) return v;
  const Citadel& C = extOf<Citadel>(S);
  v.deckY = S.y;
  for (const CNode& n : C.nodes) v.nodes.push_back({S.cx + n.gx * G, S.cz + n.gz * G, halfOf(n.kind), n.kind == N_KEEP ? "keep" : n.kind == N_TOWER ? "tower" : n.kind == N_HALL ? "hall" : n.kind == N_WART ? "wart" : n.kind == N_BLAZE ? "cage" : n.kind == N_END ? "lookout" : "crossing", n.links});
  for (const CEdge& e : C.edges) v.edges.push_back({e.a, e.b, e.gallery});
  return v;
}

} // namespace dq
