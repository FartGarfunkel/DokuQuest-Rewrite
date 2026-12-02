// sim/chest_work.cpp — see chest_work.h
#include "sim/chest_work.h"
#include "sim/controller.h"
#include "sim/gameplay.h"
#include "sim/player.h"
#include "sim/prop_store.h"
#include "sim/ship_hold.h"
#include "world/dims.h"
#include "core/registry.h"
#include "sim/balance.h"
#include "gen/structures_common.h"
#include "world/dirs.h"
#include <vector>

namespace dq {
namespace {
const vec3 FRONT[4] = {{0, 0, 1}, {1, 0, 0}, {0, 0, -1}, {-1, 0, 0}};   // meta & 3 -> its front (render/chest_layer.cpp)
// a cabinet's front: it's a model turned by its meta (world/shapes.cpp rotBox: meta is the way its placer looked, so its
// door faces back at them), which runs the other way round from a chest's for east and west; using the chest's table,
// an east- or west-facing cabinet opened (and took its shelves' clicks) on its back
const vec3 CABINET_FRONT[4] = {{0, 0, 1}, {-1, 0, 0}, {0, 0, -1}, {1, 0, 0}};
vec3 storeFront(World& w, ivec3 at) { const u8 m = w.getMeta(at.x, at.y, at.z) & 3; return isCabinet(w, at) || propStoreAt(w, at) ? CABINET_FRONT[m] : FRONT[m]; }   // (a low-poly prop turns as a model does)
enum Kind { K_NONE, K_BLOCK, K_ENDER, K_PARTY, K_HOLD };

bool endsWith(const std::string& k, const char* e) { const size_t n = std::strlen(e); return k.size() >= n && k.compare(k.size() - n, n, e) == 0; }
bool isBarrel(const BlockDef& b) { return endsWith(b.key, "barrel"); }
Kind kindAt(World& w, ivec3 at) {
  const BlockDef& b = reg().block(w.getBlock(at.x, at.y, at.z));
  if (b.key == "oak_coffin") return K_BLOCK;   // a coffin is a chest: its lid lifts and what's in it lies inside (a model, not a cube)
  if (b.str("furniture") == "cabinet" && b.has("container")) return K_BLOCK;   // (its doors open on shelves: cabinetShelf)
  if (propStoreAt(w, at) && b.has("shipHold") && w.realm == REALM_SHIP) return K_HOLD;   // a kit locker aboard: its shelves hold a page of the ship's hold (sim/ship_hold.h)
  if (propStoreAt(w, at)) return K_BLOCK;   // a crate, a cargo container, a kit locker (sim/prop_store.h): its lid or its doors open where it stands
  if (b.render != Render::Cube) return K_NONE;
  if (b.has("enderChest")) return K_ENDER;
  if (b.has("partyChest")) return K_PARTY;
  if (b.has("container") && (endsWith(b.key, "chest") || isBarrel(b))) return K_BLOCK;
  return K_NONE;
}
float margin(World& w, ivec3 at) { return isBarrel(reg().block(w.getBlock(at.x, at.y, at.z))) ? 0.12f : 0.07f; }   // (a barrel is round: its slots kept off the staves)

json& partyStore(Level& lv) {
  json& d = lv.info.data["partyChest"];
  if (!d.is_array() || d.size() != 27) { json n = json::array(); for (int i = 0; i < 27; i++) n.push_back(i < (int)(d.is_array() ? d.size() : 0) ? d[i] : json()); d = n; }
  return d;
}
json* entityOf(World& w, ivec3 at, bool make) {
  if (make) return containerEntity(w, at.x, at.y, at.z);
  json* e = w.blockEntity(at.x, at.y, at.z);
  return e && e->is_object() && e->contains("items") && (*e)["items"].is_array() ? e : nullptr;
}
// slot -> (half, its index there)
bool locate(World& w, ivec3 at, int slot, ivec3& half, int& i) {
  ivec3 hs[2]; const int n = chestHalves(w, at, hs), per = chestSlotsPerHalf(w, at);
  if (!n || slot < 0 || slot >= n * per) return false;
  half = hs[slot / per]; i = slot % per;
  if (kindAt(w, half) == K_HOLD && shipHoldPageOf(w, half) * 27 + i >= w.holdSlots) return false;   // (past the hold's slots: the broken scout's 6, a short last page)
  return true;
}
ItemStack slotGet(Level& lv, const Player* p, World& w, ivec3 half, int i) {
  switch (kindAt(w, half)) {
    case K_ENDER: return p && i < (int)p->ender.size() ? p->ender[i] : ItemStack();
    case K_PARTY: { const json& d = partyStore(lv); return i < (int)d.size() ? ItemStack::fromJson(d[i]) : ItemStack(); }
    case K_HOLD: return shipHoldItem(lv, shipHoldPageOf(w, half) * 27 + i);
    case K_BLOCK: { const json* e = entityOf(w, half, false); return e && i < (int)(*e)["items"].size() ? ItemStack::fromJson((*e)["items"][i]) : ItemStack(); }
    default: return ItemStack();
  }
}
void slotSet(Level& lv, Player& p, World& w, ivec3 half, int i, const ItemStack& s) {
  switch (kindAt(w, half)) {
    case K_ENDER: if (p.ender.size() < 27) p.ender.resize(27); if (i < (int)p.ender.size()) p.ender[i] = s; break;
    case K_PARTY: { json& d = partyStore(lv); if (i < (int)d.size()) d[i] = s.empty() ? json() : s.toJson(); break; }
    case K_HOLD: shipHoldSetSlot(lv, p, shipHoldPageOf(w, half) * 27 + i, s); break;   // (a guest's goes to the host slot by slot)
    case K_BLOCK: {
      json* e = entityOf(w, half, true);
      if (!e) return;
      json& it = (*e)["items"];
      if (!it.is_array()) it = json::array();
      while ((int)it.size() <= i) it.push_back(nullptr);
      it[i] = s.empty() ? json() : s.toJson();
      w.blockEntityChanged(half.x, half.y, half.z);
      break;
    }
    default: break;
  }
}
void sound(Level& lv, ivec3 half) { sfxMaterial(lv, "wood", "place", vec3(half) + vec3(0.5f, 0.7f, 0.5f)); }
}  // namespace

ivec3 coffinFoot(World& w, ivec3 at) {
  const BlockId id = w.getBlock(at.x, at.y, at.z);
  if (reg().block(id).key != "oak_coffin") return at;
  const u8 m = w.getMeta(at.x, at.y, at.z);
  if (!(m & 4)) return at;   // the foot already
  const ivec3 foot(at.x - DIRX[m & 3], at.y, at.z - DIRZ[m & 3]);
  return w.getBlock(foot.x, foot.y, foot.z) == id ? foot : at;
}
int chestHalves(World& w, ivec3 at, ivec3 out[2]) {
  const Kind k = kindAt(w, at);
  if (!k) return 0;
  ivec3 q;
  const BlockDef& b = reg().block(w.getBlock(at.x, at.y, at.z));
  if (k == K_BLOCK && (b.key == "chest" || b.str("paintOf") == "chest") && chestPartner(w, at.x, at.y, at.z, q) && kindAt(w, q) == K_BLOCK) {
    const bool lo = (q.x + q.z) < (at.x + at.z);   // (the container screen's order: ui/inventory.cpp, sim/inv_ops.cpp)
    out[0] = lo ? q : at; out[1] = lo ? at : q;
    return 2;
  }
  out[0] = at;
  return 1;
}
int chestSlotsPerHalf(World& w, ivec3 at) { const Kind k = kindAt(w, at); return k == K_BLOCK ? (int)reg().block(w.getBlock(at.x, at.y, at.z)).num("container", 27) : 27; }
int chestLidRow(World& w, ivec3 at) { return isBarrel(reg().block(w.getBlock(at.x, at.y, at.z))) ? 27 : 20; }   // (a barrel's top board; a chest's lid at the tiles' seam)
// chests and barrels are hollow inside (render/chest_layer.cpp CHEST_FLOOR_ROW): their things lie on the floor of the well
float chestFloorY(World&, ivec3) { return 8 / 32.f; }
float chestSlotSize(World& w, ivec3 at) {
  if (const PropStore* ps = propStoreAt(w, at)) return (ps->x1 - ps->x0) / ps->cols;
  return isCabinet(w, at) ? CABINET_COL_W : (1 - 2 * margin(w, at)) / 9;
}

std::vector<ItemStack> chestItems(Level& lv, Player& p, World& w, ivec3 at) {
  ivec3 hs[2]; const int n = chestHalves(w, at, hs), per = chestSlotsPerHalf(w, at);
  std::vector<ItemStack> v;
  for (int h = 0; h < n; h++) for (int i = 0; i < per; i++) v.push_back(slotGet(lv, &p, w, hs[h], i));
  return v;
}
std::vector<ItemStack> chestHalfItems(Level& lv, const Player* viewer, World& w, ivec3 half) {
  std::vector<ItemStack> v;
  const int per = chestSlotsPerHalf(w, half);
  for (int i = 0; i < per; i++) v.push_back(slotGet(lv, viewer, w, half, i));
  return v;
}

vec3 chestSlotCenter(World& w, ivec3 at, int slot) {
  if (reg().block(w.getBlock(at.x, at.y, at.z)).key == "oak_coffin") {
    const ivec3 foot = coffinFoot(w, at);
    const int f = w.getMeta(foot.x, foot.y, foot.z) & 3;
    const vec3 fwd((float)DIRX[f], 0, (float)DIRZ[f]), right(fwd.z, 0, -fwd.x);
    const int col = slot % 3, row = slot / 3;   // three across, nine along the two blocks
    return vec3(foot) + vec3(0.5f, 0.32f, 0.5f) + right * ((col - 1) * 0.22f) + fwd * ((row - 4) * 0.18f);
  }
  ivec3 half; int i;
  if (!locate(w, at, slot, half, i)) return vec3(at) + vec3(0.5f);
  if (const PropStore* ps = propStoreAt(w, half)) return vec3(half) + vec3(propStoreMatrix(w, half) * vec4(propStoreSlot(*ps, i), 1));   // (its tray or its shelves, as the prop stands)
  const vec3 d = storeFront(w, half), right(d.z, 0, -d.x);   // (the right of someone facing its front)
  if (isCabinet(w, half)) {   // three shelves of three, top shelf first, left to right as you face it
    const int r = i / CABINET_COLS, c = i % CABINET_COLS;
    return vec3(half) + vec3(0.5f, CABINET_SHELF[std::min(r, 2)] / 16.f, 0.5f) + right * ((c - 1) * CABINET_COL_W) + d * 0.02f;
  }
  const int cols = 9, rows = std::max(1, (chestSlotsPerHalf(w, at) + 8) / 9);
  const int c = i % cols, r = i / cols;
  const float span = 1 - 2 * margin(w, half);
  return vec3(half) + vec3(0.5f, chestFloorY(w, half), 0.5f) + right * (((c + 0.5f) / cols - 0.5f) * span) + d * (((r + 0.5f) / rows - 0.5f) * span);
}

bool isCabinet(World& w, ivec3 at) { return reg().block(w.getBlock(at.x, at.y, at.z)).str("furniture") == "cabinet"; }
bool chestShelved(World& w, ivec3 at) { if (isCabinet(w, at)) return true; const PropStore* ps = propStoreAt(w, at); return ps && ps->shelves; }
vec3 chestFront(World& w, ivec3 at) { return storeFront(w, at); }
int chestLidSideFrom(World& w, ivec3 at, vec3 from) {
  const PropStore* ps = propStoreAt(w, at);
  if (!ps || ps->shelves) return 0;
  const vec3 q = vec3(glm::inverse(propStoreMatrix(w, at)) * vec4(from - vec3(at), 1));   // (the opener in the crate's own frame)
  int best = 0; float bd = -1e9f;
  for (int k = 0; k < 4; k++) {   // its hinge (the back edge, -z) turned k quarters about y: the one farthest from the opener
    const float a = k * PI / 2;
    const float d = -glm::dot(vec3(-std::sin(a), 0, -std::cos(a)), vec3(q.x, 0, q.z));
    if (d > bd + 1e-4f) { bd = d; best = k; }
  }
  return best;
}
void chestLidFaceAway(World& w, ivec3 at, vec3 from) {
  const PropStore* ps = propStoreAt(w, at);
  if (!ps || ps->shelves) return;
  const int side = chestLidSideFrom(w, at, from);
  json* e = containerEntity(w, at.x, at.y, at.z);
  if (e && e->is_object() && e->value("lidSide", 0) != side) { (*e)["lidSide"] = side; w.blockEntityChanged(at.x, at.y, at.z); }
}
int chestLidSide(World& w, ivec3 at) {
  const json* e = w.blockEntity(at.x, at.y, at.z);
  return e && e->is_object() && (*e)["lidSide"].is_number_integer() ? (*e)["lidSide"].get<int>() & 3 : 0;
}
vec3 chestSlotAim(World& w, ivec3 at, int slot) {
  ivec3 half; int i;
  if (locate(w, at, slot, half, i)) if (const PropStore* ps = propStoreAt(w, half)) return vec3(half) + vec3(propStoreMatrix(w, half) * vec4(propStoreSlotAim(*ps, i), 1));
  return chestSlotCenter(w, at, slot);
}

int chestSlotAtRay(World& w, ivec3 at, vec3 o, vec3 dir) {
  if (reg().block(w.getBlock(at.x, at.y, at.z)).key == "oak_coffin") {
    const ivec3 foot = coffinFoot(w, at);
    const float y = foot.y + 0.32f;
    if (std::fabs(dir.y) < 1e-5f) return -1;
    const float t = (y - o.y) / dir.y;
    if (t <= 0) return -1;
    const vec3 p = o + dir * t;
    int best = -1; float bd = 0.16f;
    for (int i = 0; i < chestSlotsPerHalf(w, foot); i++) {
      const vec3 c = chestSlotCenter(w, foot, i);
      const float d = glm::distance(vec2(p.x, p.z), vec2(c.x, c.z));
      if (d < bd) { bd = d; best = i; }
    }
    return best;
  }
  if (const PropStore* ps = propStoreAt(w, at)) {   // a crate's tray, a locker's shelves: in the prop's own frame, as it stands
    const mat4 inv = glm::inverse(propStoreMatrix(w, at));
    return propStoreSlotAtRay(*ps, vec3(inv * vec4(o - vec3(at), 1)), vec3(inv * vec4(dir, 0)));
  }
  if (isCabinet(w, at)) {   // onto its open front: which shelf (by height) and which third across
    const vec3 d = storeFront(w, at), right(d.z, 0, -d.x);
    const vec3 c = vec3(at) + vec3(0.5f, 0, 0.5f) + d * 0.4f;
    if (glm::dot(o - c, d) <= 0) return -1;   // (reached into from its doors' side only, not through its back)
    const float den = glm::dot(dir, d);
    if (std::fabs(den) < 1e-5f) return -1;
    const float t = glm::dot(c - o, d) / den;
    if (t <= 0) return -1;
    const vec3 p = o + dir * t;
    const float u = glm::dot(p - c, right), h = (p.y - at.y) * 16;
    if (std::fabs(u) > 1.5f * CABINET_COL_W || h < CABINET_SHELF[2] || h > CABINET_TOP) return -1;
    const int col = std::clamp((int)std::floor(u / CABINET_COL_W + 1.5f), 0, CABINET_COLS - 1);
    const int row = h >= CABINET_SHELF[0] ? 0 : h >= CABINET_SHELF[1] ? 1 : 2;
    const int i = row * CABINET_COLS + col;
    return i < chestSlotsPerHalf(w, at) ? i : -1;
  }
  if (std::fabs(dir.y) < 1e-5f) return -1;
  const float t = (at.y + chestFloorY(w, at) - o.y) / dir.y;
  if (t > 0) if (const int s = chestSlotAt(w, at, o + dir * t); s >= 0) return s;
  // (looked into from the side at a low angle the floor is out of reach: the spot under where the look comes in at the top)
  const float t2 = (at.y + 1.f - o.y) / dir.y;
  return t2 > 0 ? chestSlotAt(w, at, o + dir * t2) : -1;
}

int chestSlotAt(World& w, ivec3 at, vec3 p) {
  if (const PropStore* ps = propStoreAt(w, at)) {   // (a crate's tray: the spot under the point)
    const vec3 q = vec3(glm::inverse(propStoreMatrix(w, at)) * vec4(p - vec3(at), 1));
    return propStoreSlotAtRay(*ps, q + vec3(0, 2, 0), vec3(0, -1, 0));
  }
  ivec3 hs[2]; const int n = chestHalves(w, at, hs), per = chestSlotsPerHalf(w, at);
  for (int h = 0; h < n; h++) {
    const ivec3 half = hs[h];
    const float mg = margin(w, half);
    if (p.x < half.x + mg || p.x > half.x + 1 - mg || p.z < half.z + mg || p.z > half.z + 1 - mg) continue;
    const vec3 d = storeFront(w, half), right(d.z, 0, -d.x);
    const vec3 rel = p - (vec3(half) + vec3(0.5f, 0, 0.5f));
    const float span = 1 - 2 * mg, u = glm::dot(rel, right) / span + 0.5f, v = glm::dot(rel, d) / span + 0.5f;
    const int rows = std::max(1, (per + 8) / 9);
    const int c = std::clamp((int)(u * 9), 0, 8), r = std::clamp((int)(v * rows), 0, rows - 1);
    const int i = r * 9 + c;
    if (i < per) return h * per + i;
  }
  return -1;
}

bool chestPut(Level& lv, Player& p, World& w, ivec3 at, int slot, bool one) {
  ItemStack& held = p.held();
  ivec3 half; int i;
  if (held.empty() || !locate(w, at, slot, half, i)) return false;
  ItemStack in = slotGet(lv, &p, w, half, i);
  const int want = one ? 1 : held.n;
  if (in.empty()) {
    ItemStack put = held; put.n = want;
    slotSet(lv, p, w, half, i, put);
    if ((held.n -= want) <= 0) held = ItemStack();
  } else if (in.canMerge(held)) {
    const int moved = std::min(want, in.maxStack() - in.n);
    if (moved <= 0) { toast(lv, p, "That stack is full"); return false; }
    in.n += moved; slotSet(lv, p, w, half, i, in);
    if ((held.n -= moved) <= 0) held = ItemStack();
  } else if (!one) {   // something else there: swap it into your hand (as the container screen's click does)
    const ItemStack h = held;
    held = in;
    slotSet(lv, p, w, half, i, h);
  } else return false;
  sound(lv, half);
  return true;
}

bool chestTake(Level& lv, Player& p, World& w, ivec3 at, int slot, bool one, bool toBag) {
  ivec3 half; int i;
  if (!locate(w, at, slot, half, i)) return false;
  ItemStack in = slotGet(lv, &p, w, half, i);
  if (in.empty()) return false;
  ItemStack take = in; take.n = one ? 1 : in.n;
  ItemStack& held = p.held();
  if (!toBag && held.empty()) held = take;
  else if (!toBag && held.canMerge(take) && held.n + take.n <= held.maxStack()) held.n += take.n;
  else if (const int left = giveItem(lv, p, take); left > 0) {
    if (left == take.n) { toast(lv, p, "Your bag is full"); return false; }
    take.n -= left;
  }
  in.n -= take.n;
  slotSet(lv, p, w, half, i, in.n > 0 ? in : ItemStack());
  sound(lv, half);
  return true;
}

int chestTakeAll(Level& lv, Player& p, World& w, ivec3 at) {
  ivec3 hs[2]; const int n = chestHalves(w, at, hs), per = chestSlotsPerHalf(w, at);
  int moved = 0;
  for (int s = 0; s < n * per; s++) if (chestTake(lv, p, w, at, s, false, true)) moved++;
  return moved;
}

int chestStoreAll(Level& lv, Player& p, World& w, ivec3 at) {
  ivec3 hs[2]; const int n = chestHalves(w, at, hs), per = chestSlotsPerHalf(w, at);
  if (!n) return 0;
  int moved = 0;
  for (int k = 9; k < 36 && k < (int)p.inv.size(); k++) {   // the bag's rows (the hotbar stays to hand)
    ItemStack& s = p.inv[k];
    if (s.empty()) continue;
    for (int pass = 0; pass < 2 && !s.empty(); pass++)   // onto stacks of it first, then empty slots
      for (int slot = 0; slot < n * per && !s.empty(); slot++) {
        ivec3 half; int i; locate(w, at, slot, half, i);
        ItemStack in = slotGet(lv, &p, w, half, i);
        if (pass == 0 && in.canMerge(s)) { const int m = std::min(s.n, in.maxStack() - in.n); if (m > 0) { in.n += m; s.n -= m; slotSet(lv, p, w, half, i, in); } }
        else if (pass == 1 && in.empty()) { const ItemStack put = s; s.n = 0; slotSet(lv, p, w, half, i, put); }
      }
    if (s.n <= 0) { s = ItemStack(); moved++; }
  }
  if (moved) sound(lv, hs[0]);
  return moved;
}

// ---- lids left open ------------------------------------------------------------------------------------------------------
bool chestHasLid(World& w, ivec3 at) { return kindAt(w, at) != K_NONE; }   // (the ender and party chests too)
void chestSetItems(Level& lv, Player& p, World& w, ivec3 at, const std::vector<ItemStack>& v) {
  for (int s = 0; s < (int)v.size(); s++) {
    ivec3 half; int i;
    if (!locate(w, at, s, half, i)) continue;
    const ItemStack was = slotGet(lv, &p, w, half, i);
    if (was.empty() && v[s].empty()) continue;
    if (!was.empty() && !v[s].empty() && was.toJson() == v[s].toJson()) continue;   // (only what changed: each a sync)
    slotSet(lv, p, w, half, i, v[s]);
  }
}   // (a cabinet's doors count: left open the same way)
bool chestLidOpen(World& w, ivec3 at) { return chestHasLid(w, at) && (w.getMeta(at.x, at.y, at.z) & LID_OPEN); }
void setChestLidOpen(World& w, ivec3 at, bool open) {
  ivec3 hs[2]; const int n = chestHalves(w, at, hs);
  std::vector<ivec3> cells(hs, hs + n);
  if (reg().block(w.getBlock(at.x, at.y, at.z)).key == "oak_coffin") {   // both halves lift together
    const u8 m = w.getMeta(at.x, at.y, at.z);
    const int f = m & 3, s = (m & 4) ? -1 : 1;
    const ivec3 o(at.x + DIRX[f] * s, at.y, at.z + DIRZ[f] * s);
    if (w.getBlock(o.x, o.y, o.z) == w.getBlock(at.x, at.y, at.z)) cells.push_back(o);
  }
  for (const ivec3& c : cells) {
    const u8 m = w.getMeta(c.x, c.y, c.z), want = open ? (u8)(m | LID_OPEN) : (u8)(m & ~LID_OPEN);
    if (want != m) w.setBlock(c.x, c.y, c.z, w.getBlock(c.x, c.y, c.z), want);
  }
}
bool chestLidClicked(World& w, ivec3 at, ivec3 normal, vec3 point) {
  const vec3 d = storeFront(w, at);
  if (vec3(normal) == -d) return true;   // its back, where the lid stands
  if (normal.y != 1) return false;
  return glm::dot(point - (vec3(at) + vec3(0.5f)), d) < -0.22f;   // the back of its top, under the raised lid
}


void chestProgressLoot(World& w, const Player& p, ivec3 at) {
  json* e = w.blockEntity(at.x, at.y, at.z);
  if (!e || !e->is_object() || !e->contains("lk")) return;
  const std::string lk = (*e)["lk"].is_string() ? (*e)["lk"].get<std::string>() : "";
  e->erase("lk");   // (once: the first to open it sets what it holds, a later, stronger player finds no more)
  if (lk.empty() || !e->contains("items")) return;
  Mulberry32 r(hash32(at.x, at.y, at.z, 0x7e11));
  lootTopUp((*e)["items"], lk, progressTier(p), r);
}
} // namespace dq
