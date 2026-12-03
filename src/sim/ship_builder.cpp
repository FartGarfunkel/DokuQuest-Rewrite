// sim/ship_builder.cpp — see ship_builder.h.
#include "sim/ship_builder.h"
#include "world/placement.h"
#include "sim/starships.h"
#include "sim/ship_paint.h"
#include "sim/ship_workshop.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/crafting.h"
#include "sim/content.h"
#include "sim/beds.h"
#include "sim/way_net.h"

#include "common/seeds.h"
#include "gen/ship_shell.h"
#include "gen/ship_realm.h"
#include "world/dims.h"
#include <algorithm>
#include <map>
#include <tuple>

namespace dq {
void openScreen(Level& lv, const Player& p, const std::string& kind, const json& opts);   // (sim/gameplay.h: its header clashes with sim/content.h's)
namespace {

std::string nameOf(const ShipModuleDef* d) { return d ? (d->name.empty() ? d->key : d->name) : std::string("?"); }
bool takes(const ShipModuleDef& d, const std::string& face, const std::string& kind) {
  auto it = d.snaps.find(face);
  return it != d.snaps.end() && std::find(it->second.begin(), it->second.end(), kind) != it->second.end();
}
const char* faceWord(const std::string& f) {
  return f == "port" ? "port side" : f == "starboard" ? "starboard side" : f == "top" ? "roof" : f == "belly" ? "belly" : f == "aft" ? "stern" : f == "fore" ? "bow" : f.c_str();
}
json ownParams(const PlacedModule& m) { return m.own.is_object() ? m.own : json::object(); }
// the kinds that take a face's whole side (a wing, a booster) and so can't share it with a room branching there
bool sideKind(const std::string& k) { return k == "wing" || k == "booster" || k == "thrusters" || k == "fin_thruster" || k == "airlock"; }
// a face of spine module `on` taken by a branch room (or, room: by a room or a side part)
bool faceTaken(const ShipAssembly& a, int on, const std::string& face, bool room) {
  for (const PlacedModule& m : a.mounts) if (m.on == on && m.face == face && (m.def->spine || (room && sideKind(m.def->kind)))) return true;
  return false;
}

} // namespace

// ---------------------------------------------------------------- the ship's assembly, kept
json shipAssemblyToJson(const ShipAssembly& a) {
  json j = {{"design", a.design}, {"spine", json::array()}, {"mounts", json::array()}};
  for (const PlacedModule& m : a.spine) { json e = {{"module", m.def->key}, {"z", m.z}, {"cut", m.cut}}; if (!ownParams(m).empty()) e["params"] = m.own; j["spine"].push_back(e); }
  for (const PlacedModule& m : a.mounts) { json e = {{"module", m.def->key}, {"on", m.on}, {"face", m.face}, {"cut", m.cut}}; if (!ownParams(m).empty()) e["params"] = m.own; j["mounts"].push_back(e); }
  if (!a.paint.empty()) j["paint"] = a.paint;
  return j;
}

bool shipAssemblyFromJson(const json& j, ShipAssembly& out) {
  if (!j.is_object()) return false;
  out = ShipAssembly{}; out.design = j.value("design", std::string()); out.paint = j.value("paint", std::string());
  auto place = [](const json& e, PlacedModule& p) {
    const ShipModuleDef* d = shipModule(e.value("module", std::string()));
    if (!d) return false;
    const int ci = std::max(0, shipCutIndex(*d, e.value("cut", std::string())));
    if (!shipPlace(d->key, ci, p, e.value("z", 0), e.value("on", -1), e.value("face", std::string()))) return false;
    if (e.contains("params") && e["params"].is_object()) { p.own = e["params"]; for (auto& [k, v] : e["params"].items()) p.params[k] = v; }
    return true;
  };
  for (const json& e : j.value("spine", json::array())) { PlacedModule p; if (!place(e, p)) return false; out.spine.push_back(p); }
  for (const json& e : j.value("mounts", json::array())) { PlacedModule p; if (!place(e, p)) return false; out.mounts.push_back(p); }
  return !out.spine.empty();
}

bool shipAssemblyOf(Level& lv, ShipAssembly& out) { return shipAssemblyOfInfo(lv.info, lv.folder, out); }
bool shipAssemblyOfInfo(LevelInfo& info, const fs::path& folder, ShipAssembly& out) {
  const std::string design = shipDesignOfInfo(info, folder);
  const json& rec = info.data["ship"];
  if (rec.is_object() && rec.contains("assembly") && shipAssemblyFromJson(rec["assembly"], out)) return true;
  const json& rules = info.rules;
  if (rules.is_object() && rules.contains("shipAssembly") && rules["shipAssembly"].is_string() && shipAssembly(rules["shipAssembly"].get<std::string>(), info.seed, out)) return true;
  // (the rule shipStarship, "family" or "family:seed": a starship family's ship on the test pad, sim/starships.h)
  if (rules.is_object() && rules.contains("shipStarship") && rules["shipStarship"].is_string()) {
    const std::string v = rules["shipStarship"].get<std::string>(); const size_t c = v.find(':');
    if (starshipAssembly(v.substr(0, c), c == std::string::npos ? 1ull : std::strtoull(v.c_str() + c + 1, nullptr, 10), out)) return true;
  }
  if (design == "corvette") return corvetteAssembly(info.seed, out, shipCutsOfInfo(info, folder));   // (its parts rolled by the seed)
  return shipAssembly(design, info.seed, out, shipCutsOfInfo(info, folder));
}

// ---------------------------------------------------------------- where a part can go, and the ship with it
std::vector<ShipSnap> shipSnaps(const ShipAssembly& a, const std::string& module) {
  std::vector<ShipSnap> out;
  const ShipModuleDef* d = shipModule(module);
  if (!d || a.spine.empty()) return out;
  if (d->spine) {   // a seam: what's fore of it takes this aft, this takes it fore; and aft of it the same
    for (size_t i = 0; i <= a.spine.size(); i++) {
      const ShipModuleDef* fore = i > 0 ? a.spine[i - 1].def : nullptr;
      const ShipModuleDef* aft = i < a.spine.size() ? a.spine[i].def : nullptr;
      if (!fore || !aft) continue;   // (the ends: the cockpit's bow and the engine's stern take nothing)
      if (!takes(*fore, "aft", d->kind) || !takes(*d, "fore", fore->kind) || !takes(*d, "aft", aft->kind) || !takes(*aft, "fore", d->kind)) continue;
      ShipSnap s; s.module = module; s.spineAt = (int)i; s.label = "between the " + nameOf(fore) + " and the " + nameOf(aft);
      out.push_back(s);
    }
    // a room that may branch: beside a room or on its roof (the builder's grid), where nothing else is on that face
    const ShipModuleKind* bk = shipModuleKind(d->kind);
    if (d->branch && bk) for (size_t i = 0; i < a.spine.size(); i++) for (const std::string& f : bk->branch) {
      if (!takes(*a.spine[i].def, f, d->kind) || faceTaken(a, (int)i, f, true)) continue;
      ShipSnap s; s.module = module; s.on = (int)i; s.face = f;
      s.label = (f == "top" ? std::string("a deck over the ") : std::string("beside the ")) + nameOf(a.spine[i].def) + (f == "top" ? "" : std::string(" to ") + faceWord(f));
      out.push_back(s);
    }
    return out;
  }
  const ShipModuleKind* k = shipModuleKind(d->kind);
  if (!k) return out;
  for (size_t i = 0; i < a.spine.size(); i++) for (const std::string& f : k->mount) {
    if (!takes(*a.spine[i].def, f, d->kind)) continue;
    bool taken = false;
    for (const PlacedModule& m : a.mounts) taken |= m.on == (int)i && m.face == f && m.def->kind == d->kind;
    if (taken || (sideKind(d->kind) && faceTaken(a, (int)i, f, false))) continue;
    // (a side part never over a room's doorway: the way in stays clear)
    if (sideKind(d->kind) || d->kind == "structure") {
      const json& door = a.spine[i].params.value("door", json());
      if (door.is_array() && !door.empty() && door[0].is_number() && ((door[0].get<int>() < 0 && f == "port") || (door[0].get<int>() > 0 && f == "starboard"))) continue;
    }
    ShipSnap s; s.module = module; s.on = (int)i; s.face = f; s.label = std::string("the ") + nameOf(a.spine[i].def) + "'s " + faceWord(f);
    out.push_back(s);
  }
  return out;
}

std::string shipLimitsProblem(const ShipAssembly& a, const ShipLimits& L) {
  if ((int)(a.spine.size() + a.mounts.size()) > L.parts) return "too many parts: " + std::to_string(L.parts) + " at most";
  if (a.spine.empty()) return "no spine";
  const int len = a.spine.back().z + a.spine.back().def->length - a.spine.front().z;
  if (len > L.length) return "too long for the build pad: " + std::to_string(L.length) + " blocks at most";
  int hw = 0; for (const PlacedModule& m : a.spine) hw = std::max(hw, m.def->halfWidth);
  for (const PlacedModule& m : a.mounts) { ShipBranch br; if (shipBranchOf(a, m, br)) hw = std::max(hw, std::abs(br.dx) + m.def->halfWidth); }
  if (hw > L.halfWidth) return "too wide for the build pad";
  int cockpits = 0, engines = 0;
  for (const PlacedModule& m : a.spine) { cockpits += m.def->kind == "cockpit"; engines += m.def->kind == "engine"; }
  if (cockpits < 1) return "a ship needs its cockpit";
  if (engines < 1) return "a ship needs an engine section";
  // the reference builder's limits by kind: landing gear 4, guns 10, ways in (lifts, airlocks) 4, wings 4 (pairs: one a
  // side), engines 10 (rear engines, thruster stacks, boosters)
  int gear = 0, guns = 0, access = 0, wings = 0, drives = 0;
  for (const PlacedModule& m : a.mounts) {
    const std::string& k = m.def->kind;
    gear += k == "legs"; guns += k == "turret"; access += k == "lift" || k == "airlock"; wings += k == "wing";
    drives += k == "drive" || k == "thrusters" || k == "booster" || k == "fin_thruster";
  }
  if (gear > L.gear) return "too many landing gear: " + std::to_string(L.gear) + " at most";
  if (guns > L.guns) return "too many turrets: " + std::to_string(L.guns) + " at most";
  if (access > L.access) return "too many ways in: " + std::to_string(L.access) + " at most";
  if ((wings + 1) / 2 > L.wingPairs) return "too many wings: " + std::to_string(L.wingPairs) + " pairs at most";
  if (drives > L.engines) return "too many engines: " + std::to_string(L.engines) + " at most";
  return "";
}

bool shipFitted(const ShipAssembly& a, const ShipSnap& s, const std::string& cut, ShipAssembly& out, std::string* why) {
  auto no = [&](const std::string& w) { if (why) *why = w; return false; };
  const ShipModuleDef* d = shipModule(s.module);
  if (!d) return no("no such part");
  out = a;
  PlacedModule p;
  const int ci = std::max(0, shipCutIndex(*d, cut));
  if (d->spine && s.spineAt < 0 && s.on >= 0) {   // (a room branching off: in the mounts, on its face)
    if (s.on >= (int)a.spine.size()) return no("not on the ship");
    if (!shipPlace(d->key, ci, p, 0, s.on, s.face)) return no("no such part");
    out.mounts.push_back(p);
  } else if (d->spine) {
    if (s.spineAt <= 0 || s.spineAt >= (int)a.spine.size()) return no("not a seam in the ship");
    if (!shipPlace(d->key, ci, p, a.spine[(size_t)s.spineAt].z)) return no("no such part");
    for (size_t i = (size_t)s.spineAt; i < out.spine.size(); i++) out.spine[i].z += d->length;
    out.spine.insert(out.spine.begin() + s.spineAt, p);
    for (PlacedModule& m : out.mounts) if (m.on >= s.spineAt) m.on++;
  } else {
    if (s.on < 0 || s.on >= (int)a.spine.size()) return no("not on the ship");
    if (!shipPlace(d->key, ci, p, 0, s.on, s.face)) return no("no such part");
    out.mounts.push_back(p);
  }
  std::string w = shipAssemblyProblem(out);
  if (w.empty()) w = shipLimitsProblem(out);
  if (!w.empty()) return no(w);
  return true;
}

bool shipRemoved(const ShipAssembly& a, bool spine, int index, ShipAssembly& out, std::string* why) {
  auto no = [&](const std::string& w) { if (why) *why = w; return false; };
  out = a;
  if (spine) {
    if (index <= 0 || index >= (int)a.spine.size() - 1) return no("the cockpit and the engine section stay: a ship needs both");
    const int len = a.spine[(size_t)index].def->length;
    out.spine.erase(out.spine.begin() + index);
    for (size_t i = (size_t)index; i < out.spine.size(); i++) out.spine[i].z -= len;
    std::vector<PlacedModule> keep;
    for (PlacedModule m : out.mounts) { if (m.on == index) continue; if (m.on > index) m.on--; keep.push_back(m); }
    out.mounts = keep;
  } else {
    if (index < 0 || index >= (int)a.mounts.size()) return no("no such part on the ship");
    out.mounts.erase(out.mounts.begin() + index);
  }
  std::string w = shipAssemblyProblem(out);
  if (w.empty()) w = shipLimitsProblem(out);
  if (!w.empty()) return no(w);
  return true;
}

// ---------------------------------------------------------------- parts as items
ItemStack shipPartItem(const std::string& module, const std::string& cut) {
  ItemStack s("ship_part", 1);
  const ShipModuleDef* d = shipModule(module);
  s.tag = {{"module", module}, {"cut", cut}, {"name", nameOf(d) + (d && d->cutIds.size() > 1 && !cut.empty() ? " (" + cut + ")" : std::string())}};
  return s;
}
bool shipPartOf(const ItemStack& s, std::string& module, std::string& cut) {
  if (s.empty() || s.id != "ship_part" || !s.tag.is_object()) return false;
  module = s.tag.value("module", std::string()); cut = s.tag.value("cut", std::string());
  return shipModule(module) != nullptr;
}

std::vector<std::pair<std::string, int>> shipPartMaterials(const std::string& module) {
  std::vector<std::pair<std::string, int>> out;
  const ShipModuleDef* d = shipModule(module);
  if (!d) return out;
  if (d->params.is_object() && d->params.contains("materials") && d->params["materials"].is_array()) {   // (a module's own list)
    for (const json& m : d->params["materials"]) if (m.is_array() && m.size() >= 2) out.push_back({m[0].get<std::string>(), m[1].get<int>()});
    return out;
  }
  const std::string& k = d->kind;   // (by its kind: plates for the shell, metal for the frame, copper and boards for what it runs)
  if (k == "cockpit") out = {{"hull_plate", 16}, {"hull_glass", 12}, {"circuit_board", 4}};
  else if (k == "hab" || k == "corridor" || k == "cargo") out = {{"hull_plate", 24}, {"iron_ingot", 8}};
  else if (k == "engine") out = {{"hull_plate", 16}, {"iron_ingot", 12}, {"copper_ingot", 8}};
  else if (k == "thrusters") out = {{"iron_ingot", 10}, {"copper_ingot", 6}};
  else if (k == "wing") out = {{"hull_plate", 10}, {"iron_ingot", 4}};
  else if (k == "legs") out = {{"iron_ingot", 6}};
  else if (k == "lift") out = {{"iron_ingot", 8}, {"copper_ingot", 2}};
  else out = {{"iron_ingot", 6}, {"circuit_board", 2}};
  return out;
}

bool shipPartMake(Level& lv, Player& p, const std::string& module, std::string* why) {
  auto no = [&](const std::string& w) { if (why) *why = w; return false; };
  const ShipModuleDef* d = shipModule(module);
  if (!d) return no("no such part");
  if (!blueprintKnown(p, module)) return no("you need its blueprint: the vendor sells it, or a wreck may hold one");
  Bags b{&p.inv, nullptr};
  if (!p.creative()) {
    for (auto& [item, n] : shipPartMaterials(module)) if (b.count(item) < n) return no("not enough " + item + ": " + std::to_string(n) + " needed, " + std::to_string(b.count(item)) + " in your bags");
    for (auto& [item, n] : shipPartMaterials(module)) b.remove(item, n);
  }
  giveOrDrop(lv, p, shipPartItem(module, d->cutIds.empty() ? std::string() : d->cutIds[0]));   // (a blueprint's part: exactly its cut)
  return true;
}

ItemStack shipPartSalvaged(const std::string& module, u64 wreckSeed) {
  const ShipModuleDef* d = shipModule(module);
  if (!d) return ItemStack();
  std::string cut = d->cutIds.empty() ? std::string() : d->cutIds[0];
  if (d->variants.size() > 1) {
    const PartPick pk = pickParts(d->cuts, seeds::child(wreckSeed, d->key, Purpose::ShipParts));
    if (const PartChoice* c = pk.find("cut")) cut = c->id;
  }
  return shipPartItem(module, cut);
}

// ---------------------------------------------------------------- laying the change in the ship
void shipApplyAssembly(Level& lv, const ShipAssembly& from, const ShipAssembly& to) {
  World& w = lv.world(REALM_SHIP);
  const std::vector<WayStone> ways = wayShipStones(lv);   // (the waystones aboard: kept through the refit, sim/way_net.h)
  const int base = dimBase(DIM_OVERWORLD), D = SHIP_DECK_Y;
  // a spine module in or out: the rows aft of it move aft (or fore) first, fittings and all
  int z0 = 0, dz = 0;
  if (to.spine.size() == from.spine.size() + 1) {
    size_t k = 0; while (k < from.spine.size() && from.spine[k].def == to.spine[k].def) k++;
    if (k < from.spine.size()) { z0 = from.spine[k].z; dz = to.spine[k].def->length; }
  } else if (to.spine.size() + 1 == from.spine.size()) {
    size_t k = 0; while (k < to.spine.size() && from.spine[k].def == to.spine[k].def) k++;
    if (k < from.spine.size()) { z0 = from.spine[k].z + from.spine[k].def->length; dz = -from.spine[k].def->length; }
  }
  int zLo = 1 << 20, zHi = -(1 << 20);
  for (const auto* A : {&from, &to}) for (const PlacedModule& m : A->spine) { zLo = std::min(zLo, m.z - 2); zHi = std::max(zHi, m.z + m.def->length + 2); }
  const int x0 = -16, x1 = 16, y0 = base + D - 6, y1 = base + D + 9;
  if (dz != 0) {
    auto move = [&](int z, int toZ) {
      for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
        const BlockId b = w.getBlock(x, y, z); const u8 m = w.getMeta(x, y, z);
        const PlaceRec* pr = w.placeRec(x, y, z); const PlaceRec keep = pr ? *pr : PlaceRec{};   // (a fitting set flush on its wall: its place goes with it)
        w.setBlock(x, y, toZ, b, m, SetFlags::Urgent);
        if (!keep.empty()) w.setPlaceRec(x, y, toZ, keep, SetFlags::Urgent);
        const json* e = w.blockEntity(x, y, z);
        w.setBlockEntity(x, y, toZ, e ? *e : json());
      }
    };
    if (dz > 0) { for (int z = zHi; z >= z0; z--) move(z, z + dz); for (int z = z0; z < z0 + dz; z++) for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) { w.setBlock(x, y, z, AIR, 0, SetFlags::Urgent); w.setBlockEntity(x, y, z, json()); } }
    else { for (int z = z0; z <= zHi; z++) move(z, z + dz); for (int z = zHi + dz + 1; z <= zHi; z++) for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) { w.setBlock(x, y, z, AIR, 0, SetFlags::Urgent); w.setBlockEntity(x, y, z, json()); } }
    for (auto& e : lv.entities()) if (e && !e->removed && e->realm == REALM_SHIP && e->pos.z >= (float)z0) { e->pos.z += (float)dz; e->prevPos.z += (float)dz; }
    json& rec = lv.info.data["ship"];
    if (!rec["rowShifts"].is_array()) rec["rowShifts"] = json::array();
    rec["rowShifts"].push_back(json::array({z0, dz}));   // (the design's fittings and places follow: shipLayoutOf)
    for (auto& e : lv.entities()) if (e && !e->removed && e->isPlayer()) bedSpawnNow(lv, *static_cast<Player*>(e.get()));   // (a bed aboard moves with its row: sim/beds.h)
  }
  // then the cells the shells differ in (fittings in cells both leave alone are kept)
  using Key = std::tuple<int, int, int>;
  std::map<Key, ShellCell> A, B;
  for (ShellCell c : shipShell(from)) {
    if (dz > 0 && c.p.z >= z0) c.p.z += dz;
    if (dz < 0) { if (c.p.z >= z0 + dz && c.p.z < z0) continue; if (c.p.z >= z0) c.p.z += dz; }
    A[{c.p.x, c.p.y, c.p.z}] = c;
  }
  for (const ShellCell& c : shipShell(to)) B[{c.p.x, c.p.y, c.p.z}] = c;
  const Registry& R = reg();
  auto lay = [&](const Key& k, const ShellCell* c) {
    auto [x, y, z] = k;
    if (!c || c->air) { w.setBlock(x, base + y, z, AIR, 0, SetFlags::Urgent); return; }
    const BlockId id = R.blockId(c->key);
    if (id) w.setBlock(x, base + y, z, id, c->meta, SetFlags::Urgent);
  };
  for (auto& [k, c] : B) { auto it = A.find(k); if (it == A.end() || it->second.air != c.air || it->second.key != c.key || it->second.meta != c.meta) lay(k, &c); }
  for (auto& [k, c] : A) if (!B.count(k)) lay(k, nullptr);
  // a room branching off (the builder's grid): its doorway and holo-tube cleared of whatever fitting stood there (dropped
  // where it stood, to be picked up again), so the way between the rooms is open
  for (const PlacedModule& m : to.mounts) {
    ShipBranch br;
    if (!shipBranchOf(to, m, br)) continue;
    const PlacedModule& h = to.spine[(size_t)m.on];
    std::vector<ivec3> way;
    if (br.side == 2) for (int y = D; y <= D + br.dy; y++) way.push_back(ivec3(0, y, br.pz0));
    else {
      const int xh = br.side * (h.def->halfWidth - 1), xb = br.dx - br.side * (m.def->halfWidth - 1);
      for (int x = std::min(xh, xb); x <= std::max(xh, xb); x++) for (int z = br.pz0; z < br.pz1; z++) for (int y : {D, D + 1}) way.push_back(ivec3(x, y, z));
    }
    for (const ivec3& c : way) {
      const BlockId b = w.getBlock(c.x, base + c.y, c.z);
      if (!b || !R.block(b).has("hull") || R.block(b).key == "sk_holo_tube" || R.block(b).key == "sk_hull_cell" || R.block(b).key.rfind("sk_lamp_cell", 0) == 0) continue;
      const std::string drop = R.block(b).str("drop").empty() ? R.block(b).key : R.block(b).str("drop");
      if (reg().item(drop)) dropItem(lv, REALM_SHIP, ItemStack(drop, 1), vec3((float)c.x + 0.5f, (float)(base + c.y) + 0.5f, (float)c.z + 0.5f));
      auto it = B.find({c.x, c.y, c.z});
      lay({c.x, c.y, c.z}, it == B.end() ? nullptr : &it->second);
    }
  }
  wayAfterShipRefit(lv, ways, z0, dz);   // (each waystone aboard followed to its row's new place, or set down again: sim/way_net.h)
}

// ---------------------------------------------------------------- the change, made
bool shipBuilderFit(Level& lv, Player& p, const ShipSnap& s, int invSlot, std::string* why) {
  auto no = [&](const std::string& w) { if (why) *why = w; return false; };
  if (invSlot < 0 || invSlot >= (int)p.inv.size()) return no("no part there");
  std::string module, cut;
  if (!shipPartOf(p.inv[(size_t)invSlot], module, cut) || module != s.module) return no("that isn't the part");
  ShipAssembly from, to;
  if (!shipAssemblyOf(lv, from)) return no("no ship");
  if (!shipFitted(from, s, cut, to, why)) return false;
  shipApplyAssembly(lv, from, to);
  lv.info.data["ship"]["assembly"] = shipAssemblyToJson(to);
  if (--p.inv[(size_t)invSlot].n <= 0) p.inv[(size_t)invSlot] = ItemStack();
  return true;
}

bool shipBuilderRemove(Level& lv, Player& p, bool spine, int index, std::string* why) {
  ShipAssembly from, to;
  if (!shipAssemblyOf(lv, from)) { if (why) *why = "no ship"; return false; }
  if (!shipRemoved(from, spine, index, to, why)) return false;
  std::vector<const PlacedModule*> back;   // (what comes off: the module, and a spine module's mounts with it)
  if (spine) { back.push_back(&from.spine[(size_t)index]); for (const PlacedModule& m : from.mounts) if (m.on == index) back.push_back(&m); }
  else back.push_back(&from.mounts[(size_t)index]);
  shipApplyAssembly(lv, from, to);
  lv.info.data["ship"]["assembly"] = shipAssemblyToJson(to);
  for (const PlacedModule* m : back) giveOrDrop(lv, p, shipPartItem(m->def->key, m->cut));
  return true;
}

bool shipBuilderAct(Level& lv, Player& p, const json& a, std::string* why) {
  auto no = [&](const std::string& w) { if (why) *why = w; return false; };
  if (!a.is_object()) return no("nothing to do");
  const std::string dock = shipDockedStation(lv);
  ShipBuildSite site;
  if (dock.empty() || !stationBuildSite(dock, site)) return no("The ship isn't docked at a station's workshop");
  if (p.realm != site.realm) return no("You're not at the station your ship is docked at");
  const std::string op = a.value("op", std::string());
  ShipAssembly A;
  if (!shipAssemblyOf(lv, A)) return no("no ship");
  if (op == "fit") {
    const std::string module = a.contains("module") && a["module"].is_string() ? a["module"].get<std::string>() : std::string();
    const int snap = a.contains("snap") && a["snap"].is_number_integer() ? a["snap"].get<int>() : -1;
    const int slot = a.contains("slot") && a["slot"].is_number_integer() ? a["slot"].get<int>() : -1;
    const std::vector<ShipSnap> S = shipSnaps(A, module);
    if (snap < 0 || snap >= (int)S.size()) return no("That place on the ship has changed: choose it again");
    return shipBuilderFit(lv, p, S[(size_t)snap], slot, why);
  }
  if (op == "remove") {
    const bool spine = a.value("spine", false);
    const int index = a.contains("index") && a["index"].is_number_integer() ? a["index"].get<int>() : -1;
    if (index < 0 || index >= (int)(spine ? A.spine.size() : A.mounts.size())) return no("That part of the ship has changed: choose it again");
    return shipBuilderRemove(lv, p, spine, index, why);
  }
  if (op == "make" && a.contains("module") && a["module"].is_string()) return shipPartMake(lv, p, a["module"].get<std::string>(), why);
  if (op == "paint") return shipPaintAct(lv, p, a, why);   // (the paint rack, a dye on a part: sim/ship_paint.h)
  return no("nothing to do");
}
static bool sendBuild(Level& lv, Player& p, json a) { contentAction(lv, p, "shipBuild", a); return true; }
bool shipBuilderFitOrSend(Level& lv, Player& p, const std::string& module, int snap, int invSlot, std::string* why) {
  if (lv.isRemote()) return sendBuild(lv, p, {{"op", "fit"}, {"module", module}, {"snap", snap}, {"slot", invSlot}});
  ShipAssembly A;
  if (!shipAssemblyOf(lv, A)) { if (why) *why = "no ship"; return false; }
  const std::vector<ShipSnap> S = shipSnaps(A, module);
  if (snap < 0 || snap >= (int)S.size()) { if (why) *why = "no such place"; return false; }
  return shipBuilderFit(lv, p, S[(size_t)snap], invSlot, why);
}
bool shipBuilderRemoveOrSend(Level& lv, Player& p, bool spine, int index, std::string* why) {
  if (lv.isRemote()) return sendBuild(lv, p, {{"op", "remove"}, {"spine", spine}, {"index", index}});
  return shipBuilderRemove(lv, p, spine, index, why);
}
bool shipPartMakeOrSend(Level& lv, Player& p, const std::string& module, std::string* why) {
  if (lv.isRemote()) return sendBuild(lv, p, {{"op", "make"}, {"module", module}});
  return shipPartMake(lv, p, module, why);
}

const ShipLayout& shipLayoutOf(Level& lv) {
  static std::map<std::string, ShipLayout> cache;
  const std::string design = shipDesignOf(lv);
  const json& rec = lv.info.data["ship"];
  const json shifts = rec.is_object() && rec.contains("rowShifts") && rec["rowShifts"].is_array() ? rec["rowShifts"] : json::array();
  const ShipLayout& L0 = shipLayout(design);
  if (shifts.empty()) return L0;
  const std::string key = design + shifts.dump();
  auto it = cache.find(key);
  if (it != cache.end()) return it->second;
  ShipLayout L = L0;
  for (const json& s : shifts) {
    if (!s.is_array() || s.size() < 2) continue;
    const int z0 = s[0].get<int>(), dz = s[1].get<int>();
    auto mv = [&](ivec3& p) { if (p.z >= z0) p.z += dz; };
    mv(L.pad); mv(L.breaker); mv(L.status); mv(L.fabricator); mv(L.computer);
    for (auto& p : L.lamps) mv(p);
    for (auto& p : L.emergency) mv(p);
    for (auto& [k, p] : L.faults) mv(p);
    for (auto& p : L.airlocks) mv(p);
    for (auto& p : L.doorways) mv(p);
    if (dz > 0) L.hi.z += dz; else if (L.hi.z >= z0) L.hi.z += dz;
  }
  return cache.emplace(key, L).first->second;
}

void registerShipBuilder() {
  setShipBuilderOpen([](Level& lv, Player& p, const ShipBuildSite& site) {
    openScreen(lv, p, "ship_builder", json{{"station", site.station}});
    return true;
  });
}

} // namespace dq
