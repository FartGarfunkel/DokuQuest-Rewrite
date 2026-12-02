// gen/derelict_realm.cpp — see derelict_realm.h
#include "gen/derelict_realm.h"
#include "gen/asteroids.h"
#include "gen/dimgens.h"
#include "gen/galaxy.h"
#include "gen/space_bodies.h"
#include "core/registry.h"
#include "common/seeds.h"
#include <algorithm>
#include <map>
#include <mutex>
#include <tuple>

namespace dq {

// ---------------------------------------------------------------- realms
int derelictRealmOf(const std::string& sys) {
  if (sys.empty() || sys == "home") return REALM_DERELICT_HOME;
  const StarSystem* st = starSystem(sys);
  if (!st) return -1;
  if (!st->open) return REALM_FAR0 + st->index * FAR_PLANETS + FAR_PLANETS - 1;
  if ((int)st->worlds.size() > GALAXY_REALMS - 2) return -1;   // (its worlds and moons fill the star's realms)
  const int b = galaxyRealmBase(sys);
  return b < 0 ? -1 : b + GALAXY_REALMS - 2;
}
std::string derelictSystemOfRealm(int realm) {
  if (realm == REALM_DERELICT_HOME) return "home";
  if (realm >= REALM_FAR0 && realm < REALM_FAR0 + FAR_SYSTEMS * FAR_PLANETS && (realm - REALM_FAR0) % FAR_PLANETS == FAR_PLANETS - 1)
    return "s" + std::to_string((realm - REALM_FAR0) / FAR_PLANETS);
  if (realm >= REALM_GALAXY0 && (realm - REALM_GALAXY0) % GALAXY_REALMS == GALAXY_REALMS - 2) {
    const std::string s = galaxyStarOfRealm(realm);
    const StarSystem* st = s.empty() ? nullptr : starSystem(s);
    return st && (int)st->worlds.size() <= GALAXY_REALMS - 2 ? s : std::string();
  }
  return "";
}

namespace {
const json& sub(const json& j, const char* k) { static const json none; return j.is_object() && j.contains(k) ? j[k] : none; }
const json& DR() { return sub(spacePlacesData(), "derelict"); }

constexpr int D = DERELICT_DECK_Y;
constexpr int GX0 = DERELICT_X0 - 2, GX1 = DERELICT_X0 + DERELICT_GRID * DERELICT_CELL + 1;
constexpr int GZ0 = DERELICT_Z0 - 2, GZ1 = DERELICT_Z0 + DERELICT_GRID * DERELICT_CELL + 1;
constexpr int GY0 = D - 3, GY1 = D + 15;
constexpr int NX = GX1 - GX0 + 1, NY = GY1 - GY0 + 1, NZ = GZ1 - GZ0 + 1;

struct Cell { BlockId id = 0; u8 meta = 0; };
struct Built {
  DerelictPlan plan;
  std::vector<Cell> grid;
  std::map<std::tuple<int, int, int>, json> entities;
  bool in(int x, int y, int z) const { return x >= GX0 && x <= GX1 && y >= GY0 && y <= GY1 && z >= GZ0 && z <= GZ1; }
  size_t idx(int x, int y, int z) const { return ((size_t)(y - GY0) * NZ + (z - GZ0)) * NX + (x - GX0); }
  Cell at(int x, int y, int z) const { return in(x, y, z) ? grid[idx(x, y, z)] : Cell{}; }
};

ivec2 cellsOf(const std::string& kind) {
  const json& c = sub(sub(sub(DR(), "rooms"), kind.c_str()), "cells");
  return c.is_array() && c.size() >= 2 ? ivec2(c[0].get<int>(), c[1].get<int>()) : ivec2(1, 1);
}
int tallOf(const std::string& kind) { const json& r = sub(sub(DR(), "rooms"), kind.c_str()); return r.is_object() ? r.value("tall", 1) : 1; }
int airHeight(const std::string& kind) { const int t = tallOf(kind); return kind == "corridor" ? 4 : t >= 3 ? 12 : t == 2 ? 8 : 6; }

// ---- the layout: rooms and corridors on the grid, the main way then the branches
struct GridRoom { std::string kind; ivec2 c0, n; int index; bool branch; int parent; };
struct Layout { std::vector<GridRoom> rooms; std::vector<ivec2> corridors; std::vector<std::pair<ivec2, ivec2>> links; bool ok = false; };

Layout makeLayout(u64 seed, const std::string& layoutKey) {
  const json& L = sub(sub(DR(), "layouts"), layoutKey.c_str());
  const int mainN = L.is_object() ? L.value("rooms", 7) : 7;
  const double straight = DR().value("straight", 1.25);
  for (int attempt = 0; attempt < 40; attempt++) {
    SeedStream r(seeds::child(seed, (u64)attempt, Purpose::Structure));
    Layout out;
    std::vector<std::vector<int>> occ(DERELICT_GRID, std::vector<int>(DERELICT_GRID, -1));   // -1 free, -2 corridor, else a room
    auto free = [&](ivec2 c) { return c.x >= 0 && c.y >= 0 && c.x < DERELICT_GRID && c.y < DERELICT_GRID && occ[c.x][c.y] == -1; };
    auto boxFree = [&](ivec2 c0, ivec2 n) { for (int z = 0; z < n.y; z++) for (int x = 0; x < n.x; x++) if (!free(c0 + ivec2(x, z))) return false; return true; };
    auto take = [&](ivec2 c0, ivec2 n, int id) { for (int z = 0; z < n.y; z++) for (int x = 0; x < n.x; x++) occ[c0.x + x][c0.y + z] = id; };
    // the kinds along the main way: what the layout needs, the rest by its odds, the captain's room last
    std::vector<std::string> kinds;
    for (auto& [k, n] : sub(L, "need").items()) for (int i = 0; i < n.get<int>(); i++) kinds.push_back(k);
    std::vector<std::string> pool; std::vector<double> w;
    for (auto& [k, p] : sub(L, "main").items()) { pool.push_back(k); w.push_back(p.get<double>()); }
    while ((int)kinds.size() < mainN - 2 && !pool.empty()) kinds.push_back(pool[(size_t)std::max(0, r.weighted(w))]);
    if ((int)kinds.size() > mainN - 2) kinds.resize((size_t)mainN - 2);
    for (size_t i = kinds.size(); i > 1; i--) std::swap(kinds[i - 1], kinds[(size_t)r.rangeInt(0, (int)i - 1)]);
    kinds.push_back("end");
    // the hangar at the way in
    const json& ent = sub(DR(), "entrance");
    const int ex = ent.is_array() ? ent[0].get<int>() : 6;
    const ivec2 hn = cellsOf("hangar");
    out.rooms.push_back({"hangar", ivec2(ex - hn.x / 2, 0), hn, 0, false, -1});
    take(out.rooms[0].c0, hn, 0);
    // on along the main way: a corridor then a room, each turn a little less likely than straight on
    ivec2 door(ex, hn.y - 1), head(0, 1);
    bool failed = false;
    for (size_t k = 0; k < kinds.size() && !failed; k++) {
      bool placed = false;
      for (int tries = 0; tries < 24 && !placed; tries++) {
        // the way on: straight, left or right
        const ivec2 left(-head.y, head.x), right(head.y, -head.x);
        const ivec2 ways[3] = {head, left, right};
        const double ww[3] = {straight, 1, 1};
        const ivec2 dir = ways[std::max(0, r.weighted(ww))];
        const int len = r.chance(0.6) ? 1 : 2;
        std::vector<ivec2> corr;
        ivec2 c = door;
        bool ok = true;
        for (int i = 0; i < len && ok; i++) { c += dir; ok = free(c); corr.push_back(c); }
        if (!ok) continue;
        // the room on its end: its depth along the way, its width across, set so the corridor meets its near edge
        ivec2 n = cellsOf(kinds[k]);
        if (dir.x != 0) std::swap(n.x, n.y);   // (its long side across the way it's entered)
        const ivec2 entry = c + dir;
        ivec2 c0;
        const int side = dir.x != 0 ? n.y : n.x, off = r.rangeInt(0, side - 1);
        if (dir.y > 0) c0 = ivec2(entry.x - off, entry.y);
        else if (dir.y < 0) c0 = ivec2(entry.x - off, entry.y - n.y + 1);
        else if (dir.x > 0) c0 = ivec2(entry.x, entry.y - off);
        else c0 = ivec2(entry.x - n.x + 1, entry.y - off);
        if (!boxFree(c0, n)) continue;
        // (it must leave a way on: a free cell beside its far side, unless it's the last)
        const int id = (int)out.rooms.size();
        for (const ivec2& q : corr) occ[q.x][q.y] = -2;
        take(c0, n, id);
        ivec2 prev = door;
        for (const ivec2& q : corr) { out.links.push_back({prev, q}); out.corridors.push_back(q); prev = q; }
        out.links.push_back({prev, entry});
        out.rooms.push_back({kinds[k], c0, n, id, false, -1});
        // the next door: the room's cell farthest along the way, the middle of its far side
        if (dir.y > 0) door = ivec2(c0.x + n.x / 2, c0.y + n.y - 1);
        else if (dir.y < 0) door = ivec2(c0.x + n.x / 2, c0.y);
        else if (dir.x > 0) door = ivec2(c0.x + n.x - 1, c0.y + n.y / 2);
        else door = ivec2(c0.x, c0.y + n.y / 2);
        head = dir;
        placed = true;
      }
      if (!placed) failed = true;
    }
    if (failed || (int)out.rooms.size() < mainN) continue;
    // the branches: off a main room (not the hangar, not the captain's), by its kind's odds, a corridor cell and a small room
    const int most = 10;
    for (size_t i = 1; i + 1 < out.rooms.size() && (int)out.rooms.size() < most; i++) {
      const GridRoom base = out.rooms[i];
      const double p = sub(L, "main").value(base.kind, 0.0);
      if (!r.chance(p)) continue;
      const std::string bk = r.chance(0.5) ? std::string("supply") : base.kind.size() > 2 && base.kind.substr(base.kind.size() - 2) == "_s" ? base.kind : base.kind + "_s";
      bool done = false;
      for (int tries = 0; tries < 12 && !done; tries++) {
        const ivec2 dirs[4] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
        const ivec2 dir = dirs[r.rangeInt(0, 3)];
        // a cell on that side of the room
        ivec2 from;
        if (dir.x > 0) from = ivec2(base.c0.x + base.n.x - 1, base.c0.y + r.rangeInt(0, base.n.y - 1));
        else if (dir.x < 0) from = ivec2(base.c0.x, base.c0.y + r.rangeInt(0, base.n.y - 1));
        else if (dir.y > 0) from = ivec2(base.c0.x + r.rangeInt(0, base.n.x - 1), base.c0.y + base.n.y - 1);
        else from = ivec2(base.c0.x + r.rangeInt(0, base.n.x - 1), base.c0.y);
        const ivec2 corr = from + dir;
        if (!free(corr)) continue;
        ivec2 n = cellsOf(bk);
        if (dir.x != 0) std::swap(n.x, n.y);
        const ivec2 entry = corr + dir;
        ivec2 c0 = dir.y > 0 ? ivec2(entry.x, entry.y) : dir.y < 0 ? ivec2(entry.x, entry.y - n.y + 1) : dir.x > 0 ? ivec2(entry.x, entry.y) : ivec2(entry.x - n.x + 1, entry.y);
        if (!boxFree(c0, n)) continue;
        const int id = (int)out.rooms.size();
        occ[corr.x][corr.y] = -2; take(c0, n, id);
        out.corridors.push_back(corr);
        out.links.push_back({from, corr}); out.links.push_back({corr, entry});
        out.rooms.push_back({bk, c0, n, (int)i, true, (int)i});
        done = true;
      }
    }
    out.ok = true;
    return out;
  }
  return Layout();
}

ivec3 cellLo(ivec2 c) { return ivec3(DERELICT_X0 + c.x * DERELICT_CELL, D, DERELICT_Z0 + c.y * DERELICT_CELL); }

Built build(u64 seed, const std::string& layoutKey) {
  Built b;
  b.grid.assign((size_t)NX * NY * NZ, Cell{});
  const Registry& R = reg();
  auto B = [&](const char* k) { const BlockId id = R.blockId(k); return id ? id : R.blockId("stone"); };
  auto set = [&](int x, int y, int z, BlockId id, u8 m = 0) { if (b.in(x, y, z)) b.grid[b.idx(x, y, z)] = Cell{id, m}; };
  std::vector<u8> air((size_t)NX * NY * NZ, 0);
  auto airBox = [&](ivec3 lo, ivec3 hi) { for (int y = lo.y; y <= hi.y; y++) for (int z = lo.z; z <= hi.z; z++) for (int x = lo.x; x <= hi.x; x++) if (b.in(x, y, z)) air[b.idx(x, y, z)] = 1; };
  const Layout L = makeLayout(seed, layoutKey);
  DerelictPlan& P = b.plan;
  P.layout = layoutKey;
  P.hazard = sub(sub(sub(DR(), "layouts"), layoutKey.c_str()), "hazard").is_string() ? DR()["layouts"][layoutKey]["hazard"].get<std::string>() : std::string("bugs");
  // ---- the air: each room inside its cells (a block's margin at their edges), each corridor cell's run, each link's doorway
  for (const GridRoom& g : L.rooms) {
    DerelictRoom rm; rm.kind = g.kind; rm.index = g.index; rm.branch = g.branch; rm.cell = g.c0; rm.cells = g.n;
    const ivec3 lo = cellLo(g.c0), hi = cellLo(g.c0 + g.n) - ivec3(1, 0, 1);
    rm.lo = ivec3(lo.x + 1, D, lo.z + (g.kind == "hangar" ? 0 : 1));
    rm.hi = ivec3(hi.x - 1, D + airHeight(g.kind) - 1, hi.z - 1);
    airBox(rm.lo, rm.hi);
    P.rooms.push_back(rm);
  }
  for (const ivec2& c : L.corridors) { const ivec3 lo = cellLo(c); airBox(lo + ivec3(2, 0, 2), lo + ivec3(5, 3, 5)); }
  for (auto& [a, bb] : L.links) {
    P.links.push_back({a, bb});
    const ivec3 ca = cellLo(a) + ivec3(4, 0, 4), cb = cellLo(bb) + ivec3(4, 0, 4);
    const ivec3 lo = glm::min(ca, cb), hi = glm::max(ca, cb);
    if (ca.x != cb.x) airBox(ivec3(lo.x, D, lo.z - 2), ivec3(hi.x - 1, D + 3, lo.z + 1));
    else airBox(ivec3(lo.x - 2, D, lo.z), ivec3(lo.x + 1, D + 3, hi.z - 1));
  }
  // the hangar's mouth: open to space at the way in (-z)
  const DerelictRoom& H = P.rooms[0];
  const int mx0 = (H.lo.x + H.hi.x) / 2 - 7, mx1 = mx0 + 14;
  airBox(ivec3(mx0, D, GZ0), ivec3(mx1, D + 9, H.lo.z));
  // ---- the frame grown one block round the air (its low-poly skin is painted on it, as a station's: render/skin_mesh.h)
  const BlockId FRAME = B("sk_frame");
  for (int y = GY0; y <= GY1; y++) for (int z = GZ0; z <= GZ1; z++) for (int x = GX0; x <= GX1; x++) {
    if (air[b.idx(x, y, z)]) continue;
    bool near = false;
    for (int dy = -1; dy <= 1 && !near; dy++) for (int dz = -1; dz <= 1 && !near; dz++) for (int dx = -1; dx <= 1 && !near; dx++)
      if (b.in(x + dx, y + dy, z + dz) && air[b.idx(x + dx, y + dy, z + dz)]) near = true;
    if (near) set(x, y, z, FRAME);
  }
  // (the mouth's own cells: open, its sides framed)
  for (int y = D; y <= D + 9; y++) for (int x = mx0; x <= mx1; x++) for (int z = GZ0; z < H.lo.z; z++) set(x, y, z, 0);
  auto isAir = [&](int x, int y, int z) { return b.in(x, y, z) && air[b.idx(x, y, z)] && b.at(x, y, z).id == 0; };
  // ---- decks: grating in the rooms and corridors, the hangar's carbon deck with hazard stripes round its pad and its mouth
  const BlockId GRATE = B("sk_grating"), CARBON = B("sk_carbon_deck"), HAZ = B("sk_hazard_deck");
  for (int z = GZ0; z <= GZ1; z++) for (int x = GX0; x <= GX1; x++) if (isAir(x, D, z) && b.at(x, D - 1, z).id == FRAME) set(x, D - 1, z, GRATE);
  for (int z = H.lo.z; z <= H.hi.z; z++) for (int x = H.lo.x; x <= H.hi.x; x++) {
    const bool edge = z <= H.lo.z + 1 || x == H.lo.x || x == H.hi.x;
    set(x, D - 1, z, edge ? HAZ : CARBON);
  }
  SeedStream r(seeds::child(seed, 77, Purpose::Structure));
  // ---- light: dead ceiling lamps over every room, red emergency beacons burning here and there, two floodlights in the hangar
  const BlockId DEAD = B("sk_ceiling_light_off"), BEACON = B("sk_emergency_beacon"), FLOOD = B("sk_floodlight");
  for (const DerelictRoom& rm : P.rooms) {
    for (int z = rm.lo.z + 2; z <= rm.hi.z - 2; z += 4) for (int x = rm.lo.x + 2; x <= rm.hi.x - 2; x += 4) if (b.at(x, rm.hi.y + 1, z).id == FRAME) set(x, rm.hi.y + 1, z, DEAD);
    // a lamp still burning on its far wall, and red beacons on the others, low
    if (rm.kind != "hangar") {
      const int x = (rm.lo.x + rm.hi.x) / 2, z = rm.hi.z;
      if (isAir(x, D + 3, z)) set(x, D + 3, z, B("sk_wall_lamp"), 2);
    }
    for (int k = 0; k < (rm.kind == "hangar" || rm.kind == "end" ? 4 : 2 + (int)r.chance(0.5)); k++) {
      const int side = r.rangeInt(0, 3);
      const int x = side == 0 ? rm.lo.x : side == 1 ? rm.hi.x : r.rangeInt(rm.lo.x + 1, rm.hi.x - 1);
      const int z = side == 2 ? rm.lo.z + (rm.kind == "hangar" ? 4 : 0) : side == 3 ? rm.hi.z : r.rangeInt(rm.lo.z + 1, rm.hi.z - 1);
      if (isAir(x, D + 3, z)) set(x, D + 3, z, BEACON, (u8)(side == 0 ? 3 : side == 1 ? 1 : side == 2 ? 0 : 2));
    }
  }
  for (const ivec2& c : L.corridors) {   // (a beacon in every corridor cell, on whichever side is wall)
    const ivec3 lo = cellLo(c);
    for (const ivec3& sp : {ivec3(lo.x + 2, D + 3, lo.z + 4), ivec3(lo.x + 5, D + 3, lo.z + 4), ivec3(lo.x + 4, D + 3, lo.z + 2), ivec3(lo.x + 4, D + 3, lo.z + 5)}) {
      const bool wallX = !isAir(sp.x - 1, sp.y, sp.z) || !isAir(sp.x + 1, sp.y, sp.z), wallZ = !isAir(sp.x, sp.y, sp.z - 1) || !isAir(sp.x, sp.y, sp.z + 1);
      if (isAir(sp.x, sp.y, sp.z) && (wallX || wallZ)) { set(sp.x, sp.y, sp.z, BEACON, (u8)(!isAir(sp.x - 1, sp.y, sp.z) ? 3 : !isAir(sp.x + 1, sp.y, sp.z) ? 1 : !isAir(sp.x, sp.y, sp.z - 1) ? 0 : 2)); break; }
    }
  }
  set(H.lo.x + 2, D, H.hi.z - 2, FLOOD, 0); set(H.hi.x - 2, D, H.hi.z - 2, FLOOD, 0);
  // ---- the way in: the beam pad at the hangar's back, where you arrive beside it
  const ivec3 pad((H.lo.x + H.hi.x) / 2, D - 1, H.hi.z - 4);
  set(pad.x, pad.y, pad.z, B("teleporter_pad"));
  P.pad = pad;
  P.arrival = vec3(pad.x + 0.5f, (float)D, pad.z - 1.5f);
  // ---- each room dressed for what it was, its stores along its walls
  auto store = [&](int room, ivec3 at, const std::string& kind, const std::string& table, u8 meta) {
    const char* blk = kind == "locker" ? "sk_kit_locker" : kind == "case" ? "sk_bulk_crate" : kind == "caps" ? "sk_container_teal" : "sk_cargo_crate";
    if (!isAir(at.x, at.y, at.z)) return;
    set(at.x, at.y, at.z, B(blk), meta);
    DerelictStore s; s.at = at; s.block = blk; s.table = table; s.seed = seeds::child(seed, (u64)hash32(at.x, at.y, at.z, 0xD3E1), Purpose::Loot); s.room = room;
    P.stores.push_back(s);
    json items = json::array(); for (int i = 0; i < 27; i++) items.push_back(nullptr);
    b.entities[{at.x, at.y, at.z}] = json{{"type", "chest"}, {"items", items}, {"loot", table}, {"lootSeed", std::to_string(s.seed)}};
  };
  auto prop = [&](ivec3 at, const char* k, u8 meta = 0) { if (isAir(at.x, at.y, at.z)) set(at.x, at.y, at.z, B(k), meta); };
  for (size_t ri = 0; ri < P.rooms.size(); ri++) {
    const DerelictRoom& rm = P.rooms[ri];
    const json& stores = sub(sub(sub(DR(), "rooms"), rm.kind.c_str()), "stores");
    // the wall spots round it, a block in from its corners, kept off its doorways (two blocks clear of any opening)
    std::vector<std::pair<ivec3, u8>> spots;   // (a spot on the floor against a wall, the prop's turn: its front into the room)
    auto open = [&](int x, int z) { for (int dz = -2; dz <= 2; dz++) for (int dx = -2; dx <= 2; dx++) { const int ax = x + dx, az = z + dz; if ((ax < rm.lo.x || ax > rm.hi.x || az < rm.lo.z || az > rm.hi.z) && isAir(ax, D, az)) return true; } return false; };
    for (int x = rm.lo.x + 1; x <= rm.hi.x - 1; x++) { if (!open(x, rm.hi.z)) spots.push_back({ivec3(x, D, rm.hi.z), 2}); if (rm.kind != "hangar" && !open(x, rm.lo.z)) spots.push_back({ivec3(x, D, rm.lo.z), 0}); }
    for (int z = rm.lo.z + 1; z <= rm.hi.z - 1; z++) { if (!open(rm.lo.x, z)) spots.push_back({ivec3(rm.lo.x, D, z), 1}); if (!open(rm.hi.x, z)) spots.push_back({ivec3(rm.hi.x, D, z), 3}); }
    for (size_t i = spots.size(); i > 1; i--) std::swap(spots[i - 1], spots[(size_t)r.rangeInt(0, (int)i - 1)]);
    size_t sp = 0;
    auto next = [&]() -> std::pair<ivec3, u8> { while (sp < spots.size()) { auto s = spots[sp++]; if (isAir(s.first.x, s.first.y, s.first.z)) return s; } return {ivec3(0, -999, 0), 0}; };
    if (stores.is_array()) for (const json& s : stores) {
      const auto [at, m] = next();
      if (at.y > 0) store((int)ri, at, s[0].get<std::string>(), s[1].get<std::string>(), m);
    }
    const char* dress[8] = {};
    int nd = 0;
    if (rm.kind.rfind("barracks", 0) == 0) { dress[nd++] = "sk_stool"; dress[nd++] = "sk_galley_counter"; dress[nd++] = "sk_clutter_mugs"; dress[nd++] = "sk_wall_terminal"; }
    else if (rm.kind.rfind("medical", 0) == 0) { dress[nd++] = "sk_cryo_pod"; dress[nd++] = "sk_cryo_pod"; dress[nd++] = "sk_desk_monitor"; dress[nd++] = "sk_status_screen"; }
    else if (rm.kind.rfind("cargo", 0) == 0) { dress[nd++] = "sk_pallet_rack"; dress[nd++] = "sk_container_red"; dress[nd++] = "sk_container_ochre"; dress[nd++] = "sk_pallet_rack"; }
    else if (rm.kind == "supply") { dress[nd++] = "sk_tool_rack"; dress[nd++] = "sk_clutter_tools"; }
    else if (rm.kind == "end") { dress[nd++] = "sk_desk_monitor"; dress[nd++] = "sk_holo_panel"; dress[nd++] = "sk_status_screen"; dress[nd++] = "sk_wall_terminal"; }
    else if (rm.kind == "hangar") { dress[nd++] = "sk_container_red"; dress[nd++] = "sk_container_ochre"; dress[nd++] = "sk_clutter_cables"; dress[nd++] = "sk_pallet_rack"; }
    for (int i = 0; i < nd; i++) {
      const auto [at, m] = next();
      if (at.y < 0) break;
      // (the red and ochre containers stand shut: the crew's own, rusted fast; the cargo crates are the ones that open)
      prop(at, dress[i], m);
    }
    // bunks in the barracks: two-high, along a wall, their heads toward -z
    if (rm.kind.rfind("barracks", 0) == 0)
      for (int x = rm.lo.x + 2; x <= rm.hi.x - 2 && x <= rm.lo.x + 2 + 4 * (rm.kind == "barracks" ? 2 : 1); x += 4) {
        const int z = (rm.lo.z + rm.hi.z) / 2;
        if (!isAir(x, D, z) || !isAir(x, D, z - 1) || !isAir(x, D + 1, z) || !isAir(x, D + 1, z - 1)) continue;
        set(x, D, z, B("sk_bunk"), 0); set(x, D, z - 1, B("sk_bunk"), 4);
        set(x, D + 1, z, B("sk_bunk_top"), 0); set(x, D + 1, z - 1, B("sk_bunk_top"), 4);
      }
    // the captain's seat at the end room's far side, facing in
    if (rm.kind == "end") prop(ivec3((rm.lo.x + rm.hi.x) / 2, D, rm.hi.z - 2), "sk_captain_seat", 2);
    // debris: cable coils and scrap left lying
    for (int k = 0; k < 2; k++) { const ivec3 at(r.rangeInt(rm.lo.x + 1, rm.hi.x - 1), D, r.rangeInt(rm.lo.z + 1, rm.hi.z - 1)); prop(at, r.chance(0.5) ? "sk_clutter_cables" : "sk_clutter_datapad", (u8)r.rangeInt(0, 3)); }
  }
  // ---- what went wrong aboard: its hazards, by the layout (sim/derelict.h runs them)
  const json& HZ = sub(sub(DR(), "hazards"), P.hazard.c_str());
  const json& per = sub(HZ, "perRoom");
  u32 hid = 1;
  for (size_t ri = 1; ri < P.rooms.size(); ri++) {   // (none in the hangar: you arrive in peace)
    const DerelictRoom& rm = P.rooms[ri];
    const int n = per.is_array() ? r.rangeInt(per[0].get<int>(), per[1].get<int>()) : 1;
    for (int k = 0; k < n; k++) {
      DerelictHazard h; h.kind = P.hazard; h.room = (int)ri; h.id = hid++;
      const float x = (float)r.range(rm.lo.x + 1.5, rm.hi.x - 0.5), z = (float)r.range(rm.lo.z + 1.5, rm.hi.z - 0.5);
      const float y = P.hazard == "turrets" ? (float)rm.hi.y + 0.2f : P.hazard == "floaters" ? (float)D + 1.8f + (float)r.f() : (float)D;
      h.at = vec3(x, y, z);
      P.hazards.push_back(h);
    }
  }
  // ---- its box
  P.lo = ivec3(1 << 20); P.hi = ivec3(-(1 << 20));
  for (int y = GY0; y <= GY1; y++) for (int z = GZ0; z <= GZ1; z++) for (int x = GX0; x <= GX1; x++)
    if (b.grid[b.idx(x, y, z)].id) { P.lo = glm::min(P.lo, ivec3(x, y, z)); P.hi = glm::max(P.hi, ivec3(x, y, z)); }
  return b;
}

std::mutex g_mu;
std::map<std::pair<u64, std::string>, std::unique_ptr<Built>> g_built;
const Built& builtFor(u64 seed, const std::string& layout) {
  std::lock_guard<std::mutex> lk(g_mu);
  auto& p = g_built[{seed, layout}];
  if (!p) p = std::make_unique<Built>(build(seed, layout));
  return *p;
}

class DerelictGen : public DimGenerator {
public:
  DerelictGen(u64 seed, std::string layout) : seed_(seed), layout_(std::move(layout)) {}
  void generate(Chunk& c) override {
    const Built& S = builtFor(seed_, layout_);
    const DerelictPlan& P = S.plan;
    const int bx = c.cx * 16, bz = c.cz * 16;
    if (bx > P.hi.x || bx + 15 < P.lo.x || bz > P.hi.z || bz + 15 < P.lo.z) return;
    for (int z = std::max(bz, P.lo.z); z <= std::min(bz + 15, P.hi.z); z++)
      for (int x = std::max(bx, P.lo.x); x <= std::min(bx + 15, P.hi.x); x++)
        for (int y = P.lo.y; y <= P.hi.y; y++) {
          const Cell cl = S.at(x, y, z);
          if (cl.id) c.set(x - bx, y, z - bz, cl.id, cl.meta);
        }
    for (auto& [k, e] : S.entities) { auto [x, y, z] = k; if (x >= bx && x <= bx + 15 && z >= bz && z <= bz + 15) c.blockEntities[colIdx(x - bx, y, z - bz)] = e; }
  }
  void sample(int wx, int wz, ColumnSample& s) const override {
    const DerelictPlan& P = builtFor(seed_, layout_).plan; s = ColumnSample();
    s.height = (wx >= P.lo.x && wx <= P.hi.x && wz >= P.lo.z && wz <= P.hi.z) ? (i16)P.hi.y : (i16)-1;
  }
  int spawnHeight(int, int) const override { return DERELICT_DECK_Y; }
private:
  u64 seed_; std::string layout_;
};
}  // namespace

const DerelictPlan& derelictPlan(u64 seed, const std::string& layout) { return builtFor(seed, layout).plan; }
u16 derelictPlanBlock(u64 seed, const std::string& layout, int x, int y, int z, u8* meta) {
  const Cell c = builtFor(seed, layout).at(x, y, z);
  if (meta) *meta = c.meta;
  return c.id;
}

void registerDerelictWorldGen() {
  WorldGen::registerType("derelict", [](int d, const WorldGenOptions& o) -> std::unique_ptr<DimGenerator> {
    if (d != DIM_OVERWORLD) return std::make_unique<VoidGen>();
    u64 seed = 1; std::string layout = "medi_bugs";
    if (o.extra.is_object()) {
      if (o.extra.contains("seed") && o.extra["seed"].is_string()) seed = std::stoull(o.extra["seed"].get<std::string>());
      layout = o.extra.value("layout", layout);
    }
    return std::make_unique<DerelictGen>(seed, layout);
  });
}

} // namespace dq
