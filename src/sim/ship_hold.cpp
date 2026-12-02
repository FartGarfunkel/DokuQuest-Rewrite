// sim/ship_hold.cpp — see ship_hold.h.
#include "sim/ship_hold.h"
#include "sim/ship.h"
#include "sim/ship_builder.h"
#include "sim/ship_modules.h"
#include "sim/content.h"
#include "sim/level.h"
#include "sim/player.h"
#include "core/registry.h"
#include "common/fs.h"
#include "world/dims.h"
#include "world/world.h"
#include <algorithm>

namespace dq {

namespace {
json& rec(Level& lv) { json& d = lv.info.data["ship"]; if (!d.is_object()) d = json::object(); return d; }
int scoutCargo() {
  static const int c = [] { ShipAssembly A; if (!shipAssembly("scout", 0, A)) return 0; auto s = shipAssemblyStats(A); auto it = s.find("cargo"); return it == s.end() ? 0 : (int)std::lround(it->second); }();
  return c;
}
}

const ShipHoldSizes& shipHoldSizes() {
  static const ShipHoldSizes S = [] {
    ShipHoldSizes s;
    if (auto j = readJson(dataDir() / "space" / "salvage.json"); j && j->contains("hold") && (*j)["hold"].is_object()) {
      const json& h = (*j)["hold"];
      s.base = h.value("base", s.base); s.least = h.value("least", s.least); s.perRack = h.value("perRack", s.perRack);
      s.racksMost = h.value("racksMost", s.racksMost); s.broken = h.value("broken", s.broken); s.rackModule = h.value("rackModule", s.rackModule);
      const std::string cls = h.value("shipClass", std::string("C"));
      if (h.contains("classCap") && h["classCap"].is_object()) s.cap = h["classCap"].value(cls, s.cap);
    }
    return s;
  }();
  return S;
}

int shipHoldSlotsOf(const ShipAssembly& a, int tokens) {
  const ShipHoldSizes& S = shipHoldSizes();
  const auto st = shipAssemblyStats(a);
  const auto it = st.find("cargo");
  const int cargo = it == st.end() ? 0 : (int)std::lround(it->second);
  const int own = std::clamp(S.base + (cargo - scoutCargo()) + std::max(0, tokens), S.least, S.cap);
  int racks = 0;
  for (auto* L : {&a.spine, &a.mounts}) for (const PlacedModule& m : *L) if (m.def && m.def->key == S.rackModule) racks++;
  return own + std::min(racks, S.racksMost) * S.perRack;
}

int shipHoldSlots(Level& lv) {
  if (shipRepairsDone(lv) < shipRepairNo("cargo")) return shipHoldSizes().broken;   // (the broken scout's locker)
  ShipAssembly A;
  const int tokens = rec(lv).value("holdSlots", 0);
  return shipAssemblyOf(lv, A) ? shipHoldSlotsOf(A, tokens) : std::min(shipHoldSizes().cap, shipHoldSizes().base + tokens);
}

json& shipHoldItems(Level& lv) {
  json& h = rec(lv)["hold"];
  if (!h.is_array()) h = json::array();
  const size_t want = (size_t)std::max(0, shipHoldSlots(lv));
  while (h.size() < want) h.push_back(nullptr);
  while (h.size() > want && h.back().is_null()) h.erase(h.end() - 1);   // (smaller now: only empty slots go)
  return h;
}

int shipHoldAddSlots(Level& lv, int n) {
  if (n <= 0) return 0;
  json& r = rec(lv);
  const ShipHoldSizes& S = shipHoldSizes();
  ShipAssembly A;
  const int have = r.value("holdSlots", 0);
  int room = n;
  if (shipAssemblyOf(lv, A)) {   // (up to the class's cap of the ship's own slots)
    const int now = shipHoldSlotsOf(A, have), next = shipHoldSlotsOf(A, have + n);
    room = std::max(0, next - now);
  } else room = std::max(0, std::min(n, S.cap - (S.base + have)));
  if (room > 0) r["holdSlots"] = have + room;
  return room;
}

bool shipHoldAt(Level& lv, const BlockDef& b, int realm) {
  return b.has("shipHold") && realm == REALM_SHIP && lv.info.rules.is_object() && lv.info.rules.value("shipStart", false);
}

int shipHoldPageOf(World& w, ivec3 at) {
  const json* e = w.blockEntity(at.x, at.y, at.z);
  return e && e->is_object() && (*e)["holdPage"].is_number_integer() ? std::max(0, (*e)["holdPage"].get<int>()) : 0;
}

ItemStack shipHoldItem(Level& lv, int idx) {
  const json& d = lv.info.data;
  if (idx < 0 || !d.is_object() || !d.contains("ship") || !d["ship"].is_object() || !d["ship"].contains("hold") || !d["ship"]["hold"].is_array()) return ItemStack();
  const json& h = d["ship"]["hold"];
  return idx < (int)h.size() ? ItemStack::fromJson(h[(size_t)idx]) : ItemStack();
}

void shipHoldSetSlot(Level& lv, Player& p, int idx, const ItemStack& s) {
  if (idx < 0) return;
  json& h = shipHoldItems(lv);
  while ((int)h.size() <= idx) h.push_back(nullptr);
  const json before = h[(size_t)idx], after = s.empty() ? json() : s.toJson();
  h[(size_t)idx] = after;
  if (lv.isRemote() && before != after) contentAction(lv, p, "shipHold", json{{"changes", json::array({json::array({idx, before, after})})}});
}

namespace {
ItemStack putInto(json& h, ItemStack s, size_t from, size_t to) {
  to = std::min(to, h.size());
  for (size_t i = from; i < to && !s.empty(); i++) {   // onto what's there, then into empty slots
    ItemStack t = ItemStack::fromJson(h[i]);
    if (!t.canMerge(s)) continue;
    const int k = std::min(s.n, t.maxStack() - t.n);
    if (k <= 0) continue;
    t.n += k; s.n -= k; h[i] = t.toJson();
  }
  for (size_t i = from; i < to && !s.empty(); i++) {
    if (!h[i].is_null()) continue;
    ItemStack t = s; t.n = std::min(s.n, std::max(1, s.maxStack()));
    s.n -= t.n; h[i] = t.toJson();
  }
  if (s.n <= 0) s.clear();
  return s;
}
}

void shipHoldOpened(Level& lv, Player&, ivec3 at) {
  if (lv.isRemote()) return;   // (the host's: the page and the hold come back with the world)
  World& w = lv.world(REALM_SHIP);
  json* e = w.blockEntity(at.x, at.y, at.z, true);
  if (!e) return;
  if (!e->is_object()) *e = json::object();
  json& L = rec(lv)["holdLockers"];   // page -> its locker [x, y, z]
  if (!L.is_object()) L = json::object();
  const json here = json::array({at.x, at.y, at.z});
  if (!(*e)["holdPage"].is_number_integer()) {
    for (auto it = L.begin(); it != L.end();) {   // (a locker gone: its page free again; one in land not loaded stays)
      const json& q = it.value();
      const bool gone = q.is_array() && q.size() == 3 && w.isLoaded(q[0].get<int>(), q[1].get<int>(), q[2].get<int>()) &&
                        !reg().block(w.getBlock(q[0].get<int>(), q[1].get<int>(), q[2].get<int>())).has("shipHold");
      it = gone ? L.erase(it) : std::next(it);
    }
    int page = 0; while (L.contains(std::to_string(page))) page++;
    (*e)["holdPage"] = page;
  }
  L[std::to_string((*e)["holdPage"].get<int>())] = here;
  if (e->contains("items") && (*e)["items"].is_array()) {   // an old save's locker: what it held of its own, into its page first
    json& h = shipHoldItems(lv);
    const size_t from = (size_t)(*e)["holdPage"].get<int>() * 27;
    for (json& j : (*e)["items"]) {
      if (j.is_null()) continue;
      ItemStack left = putInto(h, ItemStack::fromJson(j), from, from + 27);
      if (!left.empty()) left = putInto(h, left, 0, h.size());
      j = left.empty() ? json() : left.toJson();
    }
  }
  w.blockEntityChanged(at.x, at.y, at.z);
}

ItemStack shipHoldPut(Level& lv, ItemStack s) {
  json& h = shipHoldItems(lv);
  return putInto(h, s, 0, h.size());
}

int shipHoldCount(Level& lv, const std::string& item) {
  int n = 0;
  for (const json& j : shipHoldItems(lv)) { const ItemStack t = ItemStack::fromJson(j); if (t.id == item) n += t.n; }
  return n;
}

void shipHoldChanged(Level& lv, Player& p, const json& before, const json& after) {
  if (!lv.isRemote() || !after.is_array()) return;   // (the host's own: its record is the hold)
  json changes = json::array();
  const size_t n = std::max(before.is_array() ? before.size() : 0, after.size());
  for (size_t i = 0; i < n; i++) {
    const json b = before.is_array() && i < before.size() ? before[i] : json(), a = i < after.size() ? after[i] : json();
    if (b != a) changes.push_back(json::array({(int)i, b, a}));
  }
  if (!changes.empty()) contentAction(lv, p, "shipHold", json{{"changes", changes}});
}

int shipHoldApply(Level& lv, Player& p, const json& changes) {
  if (p.realm != REALM_SHIP || !changes.is_array()) return 0;   // (aboard: where its lockers are)
  json& h = shipHoldItems(lv);
  int taken = 0;
  for (const json& c : changes) {
    if (!c.is_array() || c.size() < 3 || !c[0].is_number_integer()) continue;
    const int i = c[0].get<int>();
    if (i < 0 || i >= (int)h.size()) continue;
    if (h[(size_t)i] != c[1]) continue;   // (someone else changed it first: theirs stands)
    const ItemStack s = ItemStack::fromJson(c[2]);
    h[(size_t)i] = s.empty() ? json() : s.toJson();
    taken++;
  }
  return taken;
}

} // namespace dq
