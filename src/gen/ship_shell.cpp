// gen/ship_shell.cpp — see ship_shell.h.
#include "gen/ship_shell.h"
#include "gen/canopy_bay.h"
#include "gen/module_shape.h"
#include "gen/ship_realm.h"
#include "gen/ship_volume.h"
#include <cmath>

namespace dq {
namespace {

int geti(const json& j, const char* k, int d) { return j.contains(k) && j[k].is_number() ? j[k].get<int>() : d; }
std::string gets(const json& j, const char* k, const std::string& d) { return j.contains(k) && j[k].is_string() ? j[k].get<std::string>() : d; }

struct Out {
  std::vector<ShellCell>& v;
  ShipVolume* vol = nullptr; ivec3 off{0};   // (the rooms gathered, and where this module's frame stands: a side room's offset)
  void set(int x, int y, int z, const std::string& key, u8 meta = 0, bool doorway = false) { ShellCell c; c.p = ivec3(x, y, z); c.key = key; c.meta = meta; c.doorway = doorway; v.push_back(c); }
  void air(int x, int y, int z) { ShellCell c; c.p = ivec3(x, y, z); c.air = true; v.push_back(c); }
};

// a module's ops (its z0: where its z counts from; hw, roof: its host's frame; params: the module's own, its variant's in)
void ops(Out& o, const json& T, int z0, int hw, int roof, const json& params) {
  const int D = SHIP_DECK_Y;
  if (!T.contains("ops") || !T["ops"].is_array()) return;
  for (const json& op : T["ops"]) {
    const std::string k = gets(op, "op", "");
    if (k == "bay") {   // the canopy bay: its glass cells in front of the glass, under the ledge and over it; air behind
      const int bz = z0 + geti(op, "z", 0);
      for (int z = bz; z <= bz + bay::CELLS_Z; z++) for (int x = -bay::CELLS_X; x <= bay::CELLS_X; x++) {
        o.set(x, D - 1, z, gets(T, "deck", "sk_frame"));
        for (int y = D; y <= D + bay::CELLS_Y; y++) {
          if (bay::solidCell(vec3((float)x, y - D + 0.5f, (float)(z - bz)))) o.set(x, y, z, "sk_canopy"); else o.air(x, y, z);
        }
      }
      o.set(0, D, bz, "sk_canopy_bay", 0);
      if (o.vol) o.vol->addBay(bz);
    } else if (k == "shape") {   // a module drawn as a mesh inside and out (gen/module_shape.h): under it the deck, the room's
      // air, the invisible light-tight cells round it and the cells under its glass, laid from its measured shape
      mshape::Shape S;
      if (params.contains("shape") && mshape::shapeFrom(params["shape"], (float)z0, S)) {
        if (o.vol) o.vol->addRoom(S, o.off);
        const mshape::Cells C = mshape::cellsOf(S);
        const bool curtain = op.value("curtainDoor", false);   // (the stern airlock's: its doorway the way aboard, its air kept in)
        for (const ivec3& c : C.air) {
          const vec3 m((float)c.x, (float)c.y + 0.5f, (float)c.z + 0.5f);
          if (curtain && S.door && mshape::insideDoor(S, m) && std::fabs(m.z - S.zFlange) < 0.75f) { o.set(c.x, D + c.y, c.z, gets(op, "curtain", "sk_air_curtain"), 0, true); continue; }
          o.air(c.x, D + c.y, c.z);
        }
        for (const ivec3& c : C.hull) o.set(c.x, D + c.y, c.z, gets(op, "hull", "sk_hull_cell"));
        for (const ivec3& c : C.glass) o.set(c.x, D + c.y, c.z, gets(op, "glass", "sk_glass_cell"));
      }
    } else if (k == "wall") {   // a bulkhead across, its opening
      const int z = z0 + geti(op, "z", 0);
      const std::string b = gets(op, "block", gets(T, "wall", "sk_frame"));
      int ow = -1, oh = 0;
      if (op.contains("open") && op["open"].is_array() && op["open"].size() >= 2) { ow = op["open"][0].get<int>(); oh = op["open"][1].get<int>(); }
      for (int x = -(hw - 1); x <= hw - 1; x++) for (int y = D; y < D + roof; y++)
        if (std::abs(x) > ow || y >= D + oh) o.set(x, y, z, b);
    } else if (k == "hatch") {   // a hatch in the deck (the airlock's floor, the way aboard from below): its deck cells an air
      // curtain (the reference's force field over the opening: walked through, the air kept in), the ramp down through it
      for (int z = z0 + geti(op, "z0", 0); z <= z0 + geti(op, "z1", 0); z++) for (int x = geti(op, "x0", -1); x <= geti(op, "x1", 1); x++)
        o.set(x, D - 1, z, gets(op, "block", "sk_air_curtain"), 0, true);
    } else if (k == "door") {   // a doorway in a side wall: air curtains, the top corners cut
      const int x = geti(op, "side", -1) * hw, za = z0 + geti(op, "z0", 0), zb = z0 + geti(op, "z1", 0), h = geti(op, "h", 3), cut = geti(op, "cut", 1);
      for (int z = za; z <= zb; z++) for (int y = D; y < D + h; y++) {
        if (y >= D + h - cut && (z < za + cut || z > zb - cut)) continue;
        o.set(x, y, z, gets(op, "block", "sk_air_curtain"), 0, true);
      }
    } else if (k == "cells") {
      const std::string kind = gets(op, "kind", "block");
      const std::string b = kind == "deck" ? gets(T, "deck", "sk_frame") : kind == "solid" || kind == "seal" ? std::string("sk_canopy")
                          : kind == "doorway" ? gets(op, "block", "sk_air_curtain") : gets(op, "block", "sk_frame");
      const u8 meta = (u8)geti(op, "meta", 0);
      if (op.value("fromAt", false) && params.contains("at") && params["at"].is_array() && params["at"].size() >= 2) {   // (one cell under the mount's own place)
        const int x = (int)std::lround(params["at"][0].get<float>()), y = D + geti(op, "y", -1), z = z0 + (int)std::floor(params["at"][1].get<float>());
        if (kind == "air") o.air(x, y, z); else o.set(x, y, z, b, meta, kind == "doorway");
      } else if (op.contains("at")) for (const json& a : op["at"]) if (a.is_array() && a.size() >= 3) {
        const int x = a[0].get<int>(), y = D + a[1].get<int>(), z = z0 + a[2].get<int>();
        if (kind == "air") o.air(x, y, z); else o.set(x, y, z, b, meta, kind == "doorway");
      }
    }
  }
}

} // namespace

std::vector<ShellCell> shipShell(const ShipAssembly& a, ShipVolume* vol) {
  std::vector<ShellCell> v;
  Out o{v, vol};
  const int D = SHIP_DECK_Y;
  // the shells first, nose to tail
  for (size_t i = 0; i < a.spine.size(); i++) {
    const PlacedModule& m = a.spine[i];
    const json& T = m.def->interior;
    if (!T.is_object() || !T.contains("shell") || !T["shell"].is_array() || T["shell"].size() < 2) continue;
    const int hw = m.def->halfWidth, roof = m.def->roof, top = D + roof;
    const int s0 = m.z + T["shell"][0].get<int>(), s1 = m.z + T["shell"][1].get<int>();
    const std::string wall = gets(T, "wall", "sk_frame"), roofB = gets(T, "roofBlock", wall), deck = gets(T, "deck", "sk_frame"), end = gets(T, "end", "sk_frame");
    const bool closeFore = T.contains("closeFore") ? T["closeFore"].get<bool>() : i == 0;
    const bool closeAft = T.contains("closeAft") ? T["closeAft"].get<bool>() : i + 1 == a.spine.size();
    for (int z = s0; z <= s1; z++) for (int x = -hw; x <= hw; x++) {
      o.set(x, D - 1, z, deck);
      o.set(x, top, z, roofB);
      const bool across = (z == s0 && closeFore) || (z == s1 && closeAft);
      if (std::abs(x) == hw || across) for (int y = D; y < top; y++) o.set(x, y, z, std::abs(x) == hw ? wall : end);
    }
  }
  // then each module's ops (a spine module's from its own fore cell; a mount's from its host's, in its host's frame)
  for (const PlacedModule& m : a.spine) if (m.def->interior.is_object()) ops(o, m.def->interior, m.z, m.def->halfWidth, m.def->roof, m.params);
  for (const PlacedModule& m : a.mounts) {
    if (!m.def->interior.is_object() || m.on < 0 || m.on >= (int)a.spine.size() || m.def->spine) continue;
    const PlacedModule& h = a.spine[(size_t)m.on];
    ops(o, m.def->interior, h.z, h.def->halfWidth, h.def->roof, m.params);
  }
  // the branch rooms (the builder's grid): each room's own cells where it stands, beside its host or on its roof, then the
  // way between them: beside, a doorway two wide and two high through both walls, the deck under it; on top, the holo-tube's
  // column up from the host's deck through its ceiling (the room's deck) into the room
  for (const PlacedModule& m : a.mounts) {
    ShipBranch br;
    if (!shipBranchOf(a, m, br) || !m.def->interior.is_object()) continue;
    std::vector<ShellCell> mine; Out mo{mine, vol, ivec3(br.dx, br.dy, 0)};
    json bp = m.params;   // (standing alone off its host, its ends closed: no neighbour's bulkhead meets them)
    if (bp.contains("shape") && bp["shape"].is_object()) { bp["shape"]["open"] = json::array({false, false}); bp["shape"]["sealBack"] = true; }
    ops(mo, m.def->interior, br.z, m.def->halfWidth, m.def->roof, bp);
    for (ShellCell c : mine) { c.p += ivec3(br.dx, br.dy, 0); v.push_back(c); }
    const PlacedModule& h = a.spine[(size_t)m.on];
    if (br.side == 2) {
      for (int y = D; y <= D + br.dy; y++) o.set(0, y, br.pz0, "sk_holo_tube");
    } else {
      // (from the host's wall at its floor, two in from its edge, to the room's: the rooms' floors narrower than their
      // walls' middles; the walls' gap between the two rooms closed round the doorway, its deck, lintel and sides)
      const int xh = br.side * (h.def->halfWidth - 1), xb = br.dx - br.side * (m.def->halfWidth - 1);
      const int xl = std::min(xh, xb), xr = std::max(xh, xb);
      for (int x = xl; x <= xr; x++) {
        for (int z = br.pz0; z < br.pz1; z++) {
          o.set(x, D - 1, z, "sk_hull_cell");
          o.air(x, D, z); o.air(x, D + 1, z);
          o.set(x, D + 2, z, "sk_hull_cell");
        }
        if (x != xl && x != xr) for (int y = D - 1; y <= D + 2; y++) { o.set(x, y, br.pz0 - 1, "sk_hull_cell"); o.set(x, y, br.pz1, "sk_hull_cell"); }
      }
    }
  }
  return v;
}

struct RoomShape { mshape::Shape s; };

ShipRooms shipRooms(const ShipAssembly& a) {
  ShipRooms r;
  for (const PlacedModule& m : a.spine) {
    if (!m.params.contains("shape")) continue;
    auto rs = std::make_shared<RoomShape>();
    if (mshape::shapeFrom(m.params["shape"], (float)m.z, rs->s)) r.rooms.push_back(rs);
  }
  return r;
}

const ShipMount* shipMountOf(const std::string& key) {
  using M = ShipMount;
  static const M T[] = {   // (from the props' models: assets/prop_ship.cpp, prop_computers.cpp, prop_ship_fittings.cpp)
    {"sk_wall_lamp", M::WALL, -0.5f, -0.09f, 0.09f, 0.06f, 0.34f, false, 12},           // (its back plate)
    {"sk_emergency_beacon", M::WALL, -0.5f, -0.13f, 0.13f, -0.08f, 0.28f, false, 12},
    {"sk_emergency_beacon_off", M::WALL, -0.5f, -0.13f, 0.13f, -0.08f, 0.28f, false, 12},
    {"sk_ramp_button", M::WALL, -0.5f, -0.17f, 0.17f, -0.18f, 0.28f, false, 12},
    {"sk_tool_rack", M::WALL, -0.495f, -0.45f, 0.45f, -0.25f, 0.35f, false, 8},
    {"sk_mission_radar", M::WALL, -0.5f, -0.38f, 0.38f, -0.26f, 0.46f, false, 8},
    {"breaker_panel", M::WALL, -0.495f, -0.495f, 0.495f, -0.495f, 0.495f, false, 8},   // (its box on the wall)
    {"sk_wall_terminal", M::WALL, -0.47f, -0.34f, 0.34f, 0.89f, 1.45f, false, 0},      // (the screen's housing over its counter)
    {"sk_maint_bench", M::WALL, -0.48f, -0.46f, 0.46f, 0.68f, 1.28f, false, 0},        // (its pegboard over the bench)
    {"ship_fault", M::SET, 0.455f, -0.45f, 0.45f, -0.45f, 0.45f, true, 12},
    // the engine room's machines: set most of the way into the wall, their faces a third of a block out of it like a wall
    // panel's (the way past them clear: the owner, 2026-12-03)
    {"sk_drive_base", M::WALL, 0.2f, -0.45f, 0.45f, -0.45f, 0.45f, false, 0},
    {"sk_drive_coil", M::WALL, 0.2f, -0.45f, 0.45f, -0.45f, 0.45f, false, 0},
    {"sk_drive_cap", M::WALL, 0.2f, -0.45f, 0.45f, -0.45f, 0.45f, false, 0},
    {"fuel_tank", M::WALL, 0.2f, -0.45f, 0.45f, -0.45f, 0.45f, false, 0},
    {"life_support", M::WALL, 0.2f, -0.45f, 0.45f, -0.45f, 0.45f, false, 0},             // (in a wall's cell: a burnt panel's face)
    {"sk_mended_panel", M::SET, 0.435f, -0.45f, 0.45f, -0.45f, 0.45f, true, 12},
    {"sk_hanging_lamp", M::CEIL, 0.5f, -0.08f, 0.08f, -0.08f, 0.08f, false, 0},        // (its ceiling plate)
  };
  for (const M& m : T) if (key == m.key) return &m;
  return nullptr;
}

bool shipInRoom(const ShipRooms& r, vec3 p) {
  for (const auto& m : r.rooms) if (mshape::insideRoom(m->s, p) || mshape::insideDoor(m->s, p)) return true;
  return false;
}

bool shipSurfaceAlong(const ShipRooms& r, vec3 p, vec3 dir, float reach, float& t) {
  const bool in = shipInRoom(r, p);
  const vec3 d = in ? dir : -dir;   // (in a room: on to its wall; in the wall: back out to its face)
  const float step = 0.02f;
  float a = 0.f;
  for (float s = step; s <= reach + 1e-4f; s += step) {
    if (shipInRoom(r, p + d * s) != in) {   // (crossed it between a and s: halve down to it)
      float lo = a, hi = s;
      for (int k = 0; k < 12; k++) { const float m = (lo + hi) * 0.5f; (shipInRoom(r, p + d * m) == in ? lo : hi) = m; }
      t = in ? (lo + hi) * 0.5f : -(lo + hi) * 0.5f;
      return true;
    }
    a = s;
  }
  return false;
}

} // namespace dq
