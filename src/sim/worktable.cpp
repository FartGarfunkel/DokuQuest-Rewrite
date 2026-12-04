// sim/worktable.cpp — see worktable.h
#include "sim/worktable.h"
#include "sim/crafting.h"
#include "sim/gameplay.h"
#include "sim/player.h"
#include "sim/events.h"
#include "core/registry.h"
#include "world/placement.h"
#include "world/shapes.h"
#include <cmath>
#include <algorithm>
#include <array>
#include <climits>

namespace dq {

std::vector<ItemStack> worktableGrid(const json& be) {
  std::vector<ItemStack> g(9);
  if (be.is_object() && be.contains("items") && be["items"].is_array())
    for (int i = 0; i < 9 && i < (int)be["items"].size(); i++) if (!be["items"][i].is_null()) g[i] = ItemStack::fromJson(be["items"][i]);
  return g;
}

namespace { vec4 g_grid(0, 0, 1, 1); }   // the grid drawn on the table's top (x0, z0, x1, z1 of the block): thirds by default
void setWorktableGrid(vec4 rect) { if (rect.z - rect.x > 0.2f && rect.w - rect.y > 0.2f) g_grid = rect; }
vec4 worktableGridRect() { return g_grid; }
vec3 worktableCellSpot(int cell) {
  const float w = (g_grid.z - g_grid.x) / 3, d = (g_grid.w - g_grid.y) / 3;
  return vec3(g_grid.x + (cell % 3 + 0.5f) * w, 1.f, g_grid.y + (cell / 3 + 0.5f) * d);
}
// ---- a bench's own top (sim/worktable.h WorkTop)
const WorkTop* worktopOfProp(const std::string& prop) {
  // the maintenance bench: its 3 x 3 inlaid in its steel top, left of the vice (assets/prop_ship_fittings.cpp draws it here)
  static const WorkTop BENCH{0.676f, -0.29f, -0.22f, 0.25f, 0.32f};
  return prop == "maint_bench" ? &BENCH : nullptr;
}
const WorkTop* worktopAt(const World& w, ivec3 at) {
  const BlockId id = w.getBlock(at.x, at.y, at.z);
  if (!id) return nullptr;
  thread_local std::vector<const WorkTop*> byId; thread_local size_t made = 0;   // (asked of every cell along a look each frame)
  const Registry& R = reg();
  if (made != R.blocks.size()) { byId.assign(R.blocks.size(), nullptr); for (size_t i = 1; i < R.blocks.size(); i++) byId[i] = worktopOfProp(R.blocks[i].str("lowpoly")); made = R.blocks.size(); }
  return id < byId.size() ? byId[id] : nullptr;
}
namespace {
// a bench's model point in its cell's own frame (0..1), and back: turned as its block is (its back toward -z at meta 0, +x at
// 1, +z at 2, -x at 3: assets/prop_lowpoly.h propCellMatrix)
vec3 benchToCell(const World& w, ivec3 at, vec3 m) {
  static const float TURN[4] = {0.f, -PI / 2, PI, PI / 2};
  const float a = TURN[w.getMeta(at.x, at.y, at.z) & 3], c = std::cos(a), s = std::sin(a);
  return vec3(0.5f + m.x * c + m.z * s, 0.5f + m.y, 0.5f - m.x * s + m.z * c);
}
vec3 cellToBench(const World& w, ivec3 at, vec3 l) {
  static const float TURN[4] = {0.f, -PI / 2, PI, PI / 2};
  const float a = TURN[w.getMeta(at.x, at.y, at.z) & 3], c = std::cos(a), s = std::sin(a);
  const float x = l.x - 0.5f, z = l.z - 0.5f;
  return vec3(x * c - z * s, l.y - 0.5f, x * s + z * c);
}
}  // namespace
namespace {
// a plain table's top (its cell's own frame): its boxes' top, as it's picked and drawn — a crafting table's is its cell's, a
// low table's (a station's, a village's: "table" too) lower; its pieces lay a block up, floating over it
float plainTopY(const World& w, ivec3 at) {
  thread_local std::vector<PixBox> bx;
  const BlockId id = w.getBlock(at.x, at.y, at.z);
  if (!id || !worldBoxes(w, at.x, at.y, at.z, id, SHAPE_SELECT | SHAPE_UNPLACED, bx) || bx.empty()) return 1.f;
  float top = 0; for (const PixBox& b : bx) top = std::max(top, b.y1 / 16.f);
  return top > 0.2f ? std::min(top, 1.5f) : 1.f;
}
}  // namespace
vec3 worktableCellSpot(const World& w, ivec3 at, int cell) {
  const WorkTop* t = worktopAt(w, at);
  if (!t) { vec3 c = worktableCellSpot(cell); c.y = plainTopY(w, at); return c; }
  const float cw = (t->x1 - t->x0) / 3, cd = (t->z1 - t->z0) / 3;
  return benchToCell(w, at, vec3(t->x0 + (cell % 3 + 0.5f) * cw, t->y, t->z0 + (cell / 3 + 0.5f) * cd));
}
int worktableCellAt(const World& w, ivec3 at, vec3 l) {
  const WorkTop* t = worktopAt(w, at);
  if (!t) return worktableCellAt(l);
  const vec3 m = cellToBench(w, at, l);
  const float e = 0.015f;
  if (m.x < t->x0 - e || m.x > t->x1 + e || m.z < t->z0 - e || m.z > t->z1 + e) return -1;
  const int cx = std::clamp((int)std::floor((m.x - t->x0) / (t->x1 - t->x0) * 3), 0, 2), cz = std::clamp((int)std::floor((m.z - t->z0) / (t->z1 - t->z0) * 3), 0, 2);
  return cz * 3 + cx;
}
float worktableTopY(const World& w, ivec3 at) { const WorkTop* t = worktopAt(w, at); return t ? t->y + 0.5f : plainTopY(w, at); }
bool worktopAim(const World& w, glm::dvec3 eye, vec3 dir, float reach, RayHit& hit) {
  float lim = hit.hit ? hit.dist : reach;
  // (a cell drawn by nothing met first hides nothing: the ship's hull cells, their room's wall drawn further back by the
  //  hull's own mesh. The bench stands flush against that wall, partly in such a cell, its far squares inside its box)
  if (hit.hit && hit.id && (Render)reg().tRender[hit.id] == Render::None) lim = std::min(reach, hit.dist + 1.5f);
  float bestT = 1e9f; ivec3 best(0); bool found = false;
  auto tryAt = [&](ivec3 q) {
    const WorkTop* T = worktopAt(w, q);
    if (!T) return;
    // the look in the bench's cell's own frame (before it was set down: world/placement.h), down onto its top's plane
    const vec3 l0 = placeLocal(w, q, vec3(eye)), l1 = placeLocal(w, q, vec3(eye) + dir), dl = l1 - l0;
    const float topY = T->y + 0.5f;
    if (dl.y > -1e-4f) return;   // (from under it or along it: not its top)
    const float t = (topY - l0.y) / dl.y;   // (the record turns and moves, never scales: t is the look's own distance)
    if (t < 0 || t > lim + 1e-3f || t >= bestT) return;
    const vec3 m = cellToBench(w, q, l0 + dl * t);
    if (std::fabs(m.x) > T->hx || std::fabs(m.z) > T->hz) return;   // (past its top's edges)
    bestT = t; best = q; found = true;
  };
  // the cells the look goes through to what it hit, and each one's under it (the top stands up into the cell over its own)
  ivec3 last(INT_MIN);
  for (float s = 0; s <= lim + 0.05f; s += 0.05f) {
    const glm::dvec3 pnt = eye + glm::dvec3(dir) * (double)std::min(s, lim);
    const ivec3 c((int)std::floor(pnt.x), (int)std::floor(pnt.y), (int)std::floor(pnt.z));
    if (c == last) continue;
    last = c;
    tryAt(c); tryAt(c - ivec3(0, 1, 0));
  }
  if (hit.hit) tryAt(hit.block);
  if (!found) return false;
  hit.hit = true; hit.block = best; hit.id = w.getBlock(best.x, best.y, best.z); hit.normal = ivec3(0, 1, 0);
  hit.dist = bestT; hit.point = vec3(eye + glm::dvec3(dir) * (double)bestT); hit.part = -1; hit.surfNormal = vec3(0);
  return true;
}
void worktableCellCorners(const World& w, ivec3 at, int cell, vec3 out[4]) {
  const WorkTop* t = worktopAt(w, at);
  if (!t) {
    const vec4 gr = g_grid; const float cw = (gr.z - gr.x) / 3, cd = (gr.w - gr.y) / 3, y = plainTopY(w, at);
    const float x0 = gr.x + (cell % 3) * cw, z0 = gr.y + (cell / 3) * cd;
    out[0] = vec3(x0, y, z0); out[1] = vec3(x0 + cw, y, z0); out[2] = vec3(x0 + cw, y, z0 + cd); out[3] = vec3(x0, y, z0 + cd);
    return;
  }
  const float cw = (t->x1 - t->x0) / 3, cd = (t->z1 - t->z0) / 3, x0 = t->x0 + (cell % 3) * cw, z0 = t->z0 + (cell / 3) * cd;
  out[0] = benchToCell(w, at, vec3(x0, t->y, z0)); out[1] = benchToCell(w, at, vec3(x0 + cw, t->y, z0));
  out[2] = benchToCell(w, at, vec3(x0 + cw, t->y, z0 + cd)); out[3] = benchToCell(w, at, vec3(x0, t->y, z0 + cd));
}
float worktableCellSize(const World& w, ivec3 at) {
  const WorkTop* t = worktopAt(w, at);
  return t ? (t->x1 - t->x0) / 3 : (g_grid.z - g_grid.x) / 3;
}
vec3 worktableCellCenter(const World& w, ivec3 at, int cell) { return placeWorld(w, at, worktableCellSpot(w, at, cell)); }
vec3 worktableResultSpot(const World& w, ivec3 at) {   // 0.38 over the middle of its squares
  const vec3 m = (worktableCellSpot(w, at, 4));
  return placeWorld(w, at, vec3(m.x, m.y + 0.38f, m.z));
}
float worktableYawOff(const World& w, ivec3 at) {   // (a bench's squares turn with its facing too)
  static const float TURN[4] = {0.f, -PI / 2, PI, PI / 2};
  return placeYaw(w, at) + (worktopAt(w, at) ? TURN[w.getMeta(at.x, at.y, at.z) & 3] : 0.f);
}
static bool offGridAt(vec3 l) {
  const float e = 0.015f;
  return l.x < g_grid.x - e || l.x > g_grid.z + e || l.z < g_grid.y - e || l.z > g_grid.w + e;
}
int worktableCellAt(vec3 l) {
  // the table's rim round the drawn squares is not a square: it takes what the grid makes (a full grid left nowhere to
  // take it from: every spot was a square, and an empty hand on a filled square gives that piece back)
  if (offGridAt(l)) return -1;
  // the drawn squares (a click just on a line between two takes the nearer)
  const int cx = std::clamp((int)std::floor((l.x - g_grid.x) / (g_grid.z - g_grid.x) * 3), 0, 2), cz = std::clamp((int)std::floor((l.z - g_grid.y) / (g_grid.w - g_grid.y) * 3), 0, 2);
  return cz * 3 + cx;
}
bool worktableOffGrid(const World& w, const RayHit& hit) {
  if (!hit.hit || hit.normal.y != 1) return false;
  if (worktopAt(w, hit.block)) return worktableCellAt(w, hit.block, placeLocal(w, hit.block, hit.point)) < 0;   // (a bench: its inlaid squares)
  return offGridAt(placeLocal(w, hit.block, hit.point));   // (in the table's own frame: it may have been set down turned)
}
int worktableCell(const World& w, const RayHit& hit) {
  if (!hit.hit || hit.normal.y != 1) return -1;
  return worktableCellAt(w, hit.block, placeLocal(w, hit.block, hit.point));
}

std::array<int, 9> worktableOrder(float yaw) {
  // the recipe's row 0 is the side away from you, its column 0 your left (looking down the table from where you stand)
  vec3 d = lookVector(yaw, 0);
  ivec2 f = std::fabs(d.x) > std::fabs(d.z) ? ivec2(d.x > 0 ? 1 : -1, 0) : ivec2(0, d.z > 0 ? 1 : -1);
  const ivec2 left(f.y, -f.x);
  std::array<int, 9> o{};
  for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) {
    const int cx = f.x * (1 - r) + left.x * (1 - c), cz = f.y * (1 - r) + left.y * (1 - c);
    o[r * 3 + c] = (cz + 1) * 3 + (cx + 1);
  }
  return o;
}

static void giveOrDropHere(Level& lv, Player& p, ItemStack s) {   // in the bag, or at your feet if it's full
  if (int left = giveItem(lv, p, s); left > 0) { s.n = left; dropItem(lv, p.realm, s, p.pos + vec3(0, 1, 0), true); }
}

namespace {
std::vector<ItemStack> gridAt(World& w, ivec3 at) {
  json* ep = w.blockEntity(at.x, at.y, at.z);
  const bool any = ep && ep->is_object() && ep->value("type", "") == "worktable";
  return any ? worktableGrid(*ep) : std::vector<ItemStack>(9);
}
void saveGrid(World& w, ivec3 at, const std::vector<ItemStack>& g) {
  json items = json::array(); bool none = true;
  for (auto& s : g) { items.push_back(s.empty() ? json() : s.toJson()); if (!s.empty()) none = false; }
  if (none) w.setBlockEntity(at.x, at.y, at.z, nullptr);
  else w.setBlockEntity(at.x, at.y, at.z, {{"type", "worktable"}, {"items", items}});
}
}  // namespace

bool worktablePut(Level& lv, Player& p, World& w, ivec3 at, int cell, ItemStack& held) {
  if (cell < 0 || cell > 8 || held.empty()) return false;
  std::vector<ItemStack> g = gridAt(w, at);
  if (!g[cell].empty()) { toast(lv, p, "Something's on that square already"); return false; }
  g[cell] = held; g[cell].n = 1;
  if (--held.n <= 0) held = ItemStack();
  saveGrid(w, at, g); sfxMaterial(lv, "wood", "place", vec3(at) + vec3(0.5f, 1.f, 0.5f));
  return true;
}

std::string worktableLayout(Level& lv, Player& p, World& w, ivec3 at, int recipe) {
  if (recipe < 0 || recipe >= (int)reg().recipes.size()) return "No such recipe";
  const Recipe& r = reg().recipes[recipe];
  const std::vector<std::string> lay = recipeLayout(r, 3);
  auto matches = [](const std::string& want, const ItemStack& s) {
    if (s.empty() || want.empty()) return false;
    if (want == s.id) return true;
    if (want[0] == '#') { auto it = reg().tags.find(want); return it != reg().tags.end() && std::find(it->second.begin(), it->second.end(), s.id) != it->second.end(); }
    return false;
  };
  // enough of everything in the bag? (counted with what's on the table now, which comes back first)
  std::vector<ItemStack> bag = p.inv;
  for (auto& s : gridAt(w, at)) if (!s.empty()) { bool put = false; for (auto& b : bag) if (b.empty() || (b.canMerge(s) && b.n < b.maxStack())) { if (b.empty()) b = s; else b.n += s.n; put = true; break; } (void)put; }
  for (const std::string& want : lay) {
    if (want.empty()) continue;
    bool got = false;
    for (auto& b : bag) if (matches(want, b)) { if (--b.n <= 0) b = ItemStack(); got = true; break; }
    if (!got) { const std::string why = "You haven't got all it takes: " + ingredientLabel(want); toast(lv, p, why); return why; }
  }
  for (int c = 0; c < 9; c++) worktableTake(lv, p, w, at, c);
  const std::array<int, 9> order = worktableOrder(p.yaw - worktableYawOff(w, at));
  for (int k = 0; k < 9; k++) {
    if (lay[k].empty()) continue;
    for (auto& b : p.inv) if (matches(lay[k], b)) { worktablePut(lv, p, w, at, order[k], b); break; }
  }
  return "";
}

bool worktableTake(Level& lv, Player& p, World& w, ivec3 at, int cell) {
  if (cell < 0 || cell > 8) return false;
  std::vector<ItemStack> g = gridAt(w, at);
  if (g[cell].empty()) return false;
  ItemStack s = g[cell]; g[cell] = ItemStack();
  saveGrid(w, at, g); giveOrDropHere(lv, p, s); sfxMaterial(lv, "wood", "hit", vec3(at) + vec3(0.5f, 1.f, 0.5f));
  return true;
}

// the grid read from the side you stand at first, then from the others round the table: what you set out makes the
// same thing from wherever you look at it (it showed only from the one side)
static CraftMatch matchAround(const std::vector<ItemStack>& g, float yaw, std::array<int, 9>& ordOut) {
  for (int k = 0; k < 4; k++) {
    const std::array<int, 9> ord = worktableOrder(yaw + k * PI / 2);
    std::vector<ItemStack> rg(9); for (int i = 0; i < 9; i++) rg[i] = g[ord[i]];
    if (CraftMatch r = matchGrid(rg, 3)) { ordOut = ord; return r; }
  }
  ordOut = worktableOrder(yaw);
  return CraftMatch{};
}
CraftMatch worktableMatch(World& w, ivec3 at, float yaw, bool immersiveWorld) {
  std::vector<ItemStack> g = gridAt(w, at);
  recipeGate().immersive = immersiveWorld; recipeGate().shipLevel = w.shipLevel; recipeGate().fabricator = reg().block(w.getBlock(at.x, at.y, at.z)).has("fabricator");
  std::array<int, 9> ord;
  return matchAround(g, yaw - worktableYawOff(w, at), ord);
}

bool worktableCraft(Level& lv, Player& p, World& w, ivec3 at) {
  std::vector<ItemStack> g = gridAt(w, at);
  bool empty = true; for (auto& s : g) if (!s.empty()) empty = false;
  if (empty) return false;
  recipeGate().immersive = w.immersive; recipeGate().shipLevel = w.shipLevel; recipeGate().fabricator = reg().block(w.getBlock(at.x, at.y, at.z)).has("fabricator");
  std::array<int, 9> ord;
  CraftMatch r = matchAround(g, p.yaw - worktableYawOff(w, at), ord);
  if (!r) { toast(lv, p, "Those make nothing yet"); return false; }
  std::vector<ItemStack> rg(9); for (int i = 0; i < 9; i++) rg[i] = g[ord[i]];
  ItemStack out = r.result();
  // as the crafting screen (sim/inv_ops.cpp takeOutput): an upgraded backpack keeps what was in it; a mod may cancel it
  const ItemDef* od = out.def();
  for (auto& s : rg) if (!s.empty() && s.tag.is_object() && s.tag.contains("c") && s.def() && s.def()->has("backpack") && od && od->has("backpack")) { if (!out.tag.is_object()) out.tag = json::object(); out.tag["c"] = s.tag["c"]; break; }
  if (lv.events && !lv.events->emit("craft", json::array({p.name, out.id, out.n}))) return false;
  consumeCraft(rg, r, [&](const ItemStack& b) { giveOrDropHere(lv, p, b); });
  for (int i = 0; i < 9; i++) g[ord[i]] = rg[i];
  saveGrid(w, at, g);
  giveOrDropHere(lv, p, out);
  sfxUi(lv, p, "craft");
  return true;
}

bool worktableUse(Level& lv, Player& p, World& w, const RayHit& hit, ItemStack& held) {
  const ivec3 at = hit.block;
  if (worktableOffGrid(w, hit)) {   // the rim: an empty hand takes what's made; anything else, the crafting screen as ever
    if (!held.empty() || !worktableMatch(w, at, p.yaw, w.immersive)) return false;
    return worktableCraft(lv, p, w, at);
  }
  const int cell = worktableCell(w, hit);
  if (cell < 0) return false;
  std::vector<ItemStack> g = gridAt(w, at);
  bool empty = true; for (auto& s : g) if (!s.empty()) empty = false;
  if (!held.empty()) { if (!g[cell].empty()) toast(lv, p, "Something's on that square already"); else worktablePut(lv, p, w, at, cell, held); return true; }   // one piece onto the square
  if (!g[cell].empty()) { worktableTake(lv, p, w, at, cell); return true; }   // an empty hand takes the piece back
  if (empty) return false;   // nothing on it: the crafting screen
  worktableCraft(lv, p, w, at);
  return true;
}

bool worktableResultAlong(World& w, vec3 eye, vec3 dir, float maxT, float yaw, ivec3& at) {
  // the made thing hovers 0.38 over the middle of the table's top (render/pile_layer.cpp): a ball of 0.3 round it
  for (float t = 0.2f; t <= maxT; t += 0.05f) {
    const vec3 q = eye + dir * t;
    for (int dy = 1; dy >= 0; dy--) {   // (over a table a block up; over a low one, in its own cell)
      const ivec3 b((int)std::floor(q.x), (int)std::floor(q.y) - dy, (int)std::floor(q.z));
      if (!reg().block(w.getBlock(b.x, b.y, b.z)).has("table")) continue;
      if (glm::distance(q, worktableResultSpot(w, b)) > 0.3f) continue;
      if (!worktableMatch(w, b, yaw, w.immersive)) continue;
      at = b; return true;
    }
  }
  return false;
}

}  // namespace dq
