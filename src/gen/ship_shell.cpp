// gen/ship_shell.cpp — see ship_shell.h.
#include "gen/ship_shell.h"
#include "gen/canopy_bay.h"
#include "gen/module_shape.h"
#include "gen/ship_realm.h"
#include <cmath>

namespace dq {
namespace {

int geti(const json& j, const char* k, int d) { return j.contains(k) && j[k].is_number() ? j[k].get<int>() : d; }
std::string gets(const json& j, const char* k, const std::string& d) { return j.contains(k) && j[k].is_string() ? j[k].get<std::string>() : d; }

struct Out {
  std::vector<ShellCell>& v;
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
    } else if (k == "shape") {   // a module drawn as a mesh inside and out (gen/module_shape.h): under it the deck, the room's
      // air, the invisible light-tight cells round it and the cells under its glass, laid from its measured shape
      mshape::Shape S;
      if (params.contains("shape") && mshape::shapeFrom(params["shape"], (float)z0, S)) {
        const mshape::Cells C = mshape::cellsOf(S);
        for (const ivec3& c : C.air) o.air(c.x, D + c.y, c.z);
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

std::vector<ShellCell> shipShell(const ShipAssembly& a) {
  std::vector<ShellCell> v;
  Out o{v};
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
    std::vector<ShellCell> mine; Out mo{mine};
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

} // namespace dq
