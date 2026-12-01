// world/shapes.cpp — port of world/shapes.js (+ the chorus override of game/theend.js, the SHAPES
// model table, and clothBoxes of game/townlife.js).
//
// Meta bits (the per-block byte), as in the original:
//   bit 7 (0x80)  waterlogged (any block marked wlog)
//   slab          0 bottom, 1 top, 2..5 vertical against N/E/S/W, 6 double
//   stairs        0-1 facing (N,E,S,W: the high side), 2 upside-down
//   door          0-1 facing, 2 open, 3 hinge on the right, 4 upper half
//   trapdoor      0-1 facing (hinge side), 2 open, 3 top half
//   gate          0-1 facing, 2 open
//   ladder        0-1 side of the wall it hangs on
//   bed           0-1 facing (toward the head), 2 head half
//   log / axle    0-1 axis (0 y, 1 x, 2 z)
//   candle        0-1 how many (1-4), 2 lit       sea pickle: 0-1 how many
//   cake          0-2 slices eaten (0-6)          composter: 0-3 fill level (0-8)
//   end/lightning rod 0-1 axis                    item frame: 0-1 wall side
//   cocoa         0-1 growth, 4-5 side of the log it hangs on
//   redstone dust 0-3 power                       pressure plate: 0-3 power
//   lever, button 0-2 where it's fixed (0 floor, 1 ceiling, 2-5 wall N/E/S/W), 3 on, 4 turned
//   repeater      0-1 facing (output), 2-3 delay, 4 powered, 5 locked
//   comparator    0-1 facing, 2 subtract, 3 lit, 4-7 output strength
//   piston, observer, dispenser, dropper: 0-2 facing in 3D (0 down 1 up 2 N 3 S 4 W 5 E), 3 powered
//   piston head   0-2 facing, 3 sticky            hopper: 0-2 spout (0 down, 2-5 sideways), 3 locked
//   rail          0-3 shape (0-9)                 powered/detector/activator rail: 0-2 shape (0-5), 3 powered
//   daylight      0-3 power, 4 inverted           tripwire hook: 0-1 wall side, 2 strung, 3 powered
//   tripwire      0 powered, 1 strung
#include "world/shapes.h"
#include "world/carve_faces.h"
#include "sim/blockinfo.h"
#include <mutex>
#include <atomic>
#include <array>
#include <unordered_set>

namespace dq {

const int D6X[6] = {0, 0, 0, 0, -1, 1}, D6Y[6] = {-1, 1, 0, 0, 0, 0}, D6Z[6] = {0, 0, -1, 1, 0, 0};
const int OPP6[6] = {1, 0, 3, 2, 5, 4};
const int H2D6[4] = {2, 5, 3, 4};
const int D62H[6] = {-1, -1, 0, 2, 3, 1};
const int D6_FACE[6] = {3, 2, 5, 4, 1, 0};
const int FACE_D6[6] = {5, 4, 1, 0, 3, 2};
const int RAIL_EXITS[10][2][3] = {
  {{0, 0, -1}, {0, 0, 1}}, {{-1, 0, 0}, {1, 0, 0}},
  {{-1, 0, 0}, {1, 1, 0}}, {{-1, 1, 0}, {1, 0, 0}}, {{0, 1, -1}, {0, 0, 1}}, {{0, 0, -1}, {0, 1, 1}},
  {{0, 0, 1}, {1, 0, 0}}, {{0, 0, 1}, {-1, 0, 0}}, {{0, 0, -1}, {-1, 0, 0}}, {{0, 0, -1}, {1, 0, 0}},
};

// ---------------------------------------------------------------- traits + model table
namespace {
std::vector<BlockTraits> g_traits;
std::vector<std::vector<ShapeBox>> g_models;
std::unordered_map<std::string, int> g_modelIdx;
std::mutex g_initMx;
size_t g_tracedBlocks = 0;
BlockTraits g_none;

int tileOf(const std::string& name) { return name.empty() ? -1 : reg().tile(name); }

void loadModels() {
  if (!g_models.empty()) return;
  auto j = readJson(dataDir() / "shapes.json");
  if (!j || !j->contains("shapes")) { DQ_WARN("data/shapes.json missing: block models draw as cubes"); return; }
  for (auto& [name, arr] : (*j)["shapes"].items()) {
    std::vector<ShapeBox> boxes;
    for (auto& x : arr) {
      ShapeBox b;
      for (int i = 0; i < 6; i++) b.b[i] = x["b"][i].get<float>();
      b.side = tileOf(x.value("side", std::string()));
      b.end = x.contains("end") ? tileOf(x["end"].get<std::string>()) : -1;
      if (b.end < 0) b.end = b.side;
      b.xt = x.contains("x") ? tileOf(x["x"].get<std::string>()) : -1;
      b.zt = x.contains("z") ? tileOf(x["z"].get<std::string>()) : -1;
      b.fit = x.value("fit", false);
      { std::string g = x.value("grain", std::string()); b.grain = g == "x" ? 1 : g == "z" ? 2 : 0; }
      if (b.side < 0) b.side = 0;
      b.tv = x.value("tv", 0.f);
      b.nocol = x.value("nocol", false);
      b.spin = x.value("spin", false);
      b.only = (u8)x.value("only", 63);   // faces drawn (0: collides and picks, drawn by a render layer)
      b.lift = x.value("lift", 0.f);
      b.link = x.value("link", false);
      if (x.contains("rot") && x["rot"].is_object()) {
        auto axis = [](const json& r) { const std::string a = r.value("axis", std::string("y")); return (u8)(a == "x" ? 1 : a == "y" ? 2 : 3); };
        const json& r = x["rot"];
        b.turnAx[0] = axis(r); b.turnDeg[0] = r.value("angle", 0.f);
        if (r.contains("origin")) for (int i = 0; i < 3; i++) b.pivot[i] = r["origin"][i].get<float>();
        if (r.contains("then") && r["then"].is_object()) { b.turnAx[1] = axis(r["then"]); b.turnDeg[1] = r["then"].value("angle", 0.f); }
      }
      boxes.push_back(b);
    }
    g_modelIdx[name] = (int)g_models.size();
    g_models.push_back(std::move(boxes));
  }
}

RsRole rsRole(const std::string& s) {
  static const std::unordered_map<std::string, RsRole> m = {
    {"wire", RsRole::Wire}, {"torch", RsRole::Torch}, {"torch_off", RsRole::TorchOff}, {"block", RsRole::Block}, {"lever", RsRole::Lever},
    {"button", RsRole::Button}, {"plate", RsRole::Plate}, {"repeater", RsRole::Repeater}, {"comparator", RsRole::Comparator},
    {"observer", RsRole::Observer}, {"lamp", RsRole::Lamp}, {"piston", RsRole::Piston}, {"dispenser", RsRole::Dispenser},
    {"dropper", RsRole::Dropper}, {"hopper", RsRole::Hopper}, {"daylight", RsRole::Daylight}, {"target", RsRole::Target},
    {"prail", RsRole::PRail}, {"drail", RsRole::DRail}, {"bulb", RsRole::Bulb}, {"hook", RsRole::Hook}};
  auto it = m.find(s); return it == m.end() ? RsRole::None : it->second;
}
} // namespace

void initBlockTraits() {
  std::lock_guard<std::mutex> lk(g_initMx);
  const Registry& R = reg();
  if (g_tracedBlocks == R.blocks.size() && !g_traits.empty()) return;
  loadModels();
  std::vector<BlockTraits> T(R.blocks.size());
  for (auto& b : R.blocks) {
    BlockTraits& t = T[b.id];
    RsRole r = rsRole(b.str("rs"));
    if (b.key == "redstone_block") r = RsRole::Block;
    else if (b.has("noteBlock")) r = RsRole::Note;
    else if (b.has("tnt")) r = RsRole::Tnt;
    else if (b.has("door")) r = RsRole::Door;
    else if (b.has("trapdoor")) r = RsRole::Trapdoor;
    else if (b.shapeKind == ShapeKind::Gate) r = RsRole::Gate;
    else if (b.has("bellBlock") || b.has("cmdBlock")) r = RsRole::Bell;
    t.rs = r;
    t.cond = b.solid && b.opaque && !b.shapeKind && b.render == Render::Cube && r != RsRole::Block && r != RsRole::Observer && r != RsRole::Piston;
    std::string rail = b.str("rail");
    t.rail = rail.empty() ? 0 : rail == "normal" ? 1 : 2;
    std::string tint = b.str("tint");
    t.tint = tint == "grass" ? 1 : tint == "foliage" ? 2 : 0;
    std::string cloth = b.str("cloth");
    t.cloth = cloth == "flag" ? 1 : cloth == "banner" ? 2 : cloth == "bunting" ? 3 : cloth == "line" ? 4 : cloth == "shopsign" ? 5 : 0;
    t.clothTex = tileOf(b.str("clothTex"));
    std::string shape = b.str("shape");
    t.campfire = shape == "campfire" || shape == "cooking_grill" ? 1 : shape == "soul_campfire" ? 2 : 0;   // (its flames drawn)
    t.brazier = b.key == "brazier";
    t.lantern = shape == "lantern" || shape == "soul_lantern" || shape == "firefly_lantern";
    t.bamboo = b.key == "bamboo";
    if (!shape.empty()) {
      auto it = g_modelIdx.find(shape); if (it != g_modelIdx.end()) t.model = it->second;
      it = g_modelIdx.find(shape + "_hang"); if (it != g_modelIdx.end()) t.modelHang = it->second;
    }
    if (t.campfire) { auto it = g_modelIdx.find(shape + "_out"); if (it == g_modelIdx.end()) it = g_modelIdx.find("campfire_out"); if (it != g_modelIdx.end()) t.modelOut = it->second; }   // (its own unlit look: data/shapes.json "<shape>_out")
    t.branch = b.has("branch"); t.logLike = b.has("isLog");
    t.pickle = b.has("pickle"); t.chorus = b.has("chorus"); t.chorusFlower = b.key == "chorus_flower"; t.tripwire = b.has("tripwire");
    t.door = b.has("door"); t.candle = b.has("candle"); t.cauldron = b.has("cauldron"); t.pot = b.has("pot");
    t.lowpolyProp = b.has("lowpoly"); t.endRod = b.key == "end_rod"; t.facingModel = b.has("facingModel"); t.pile = b.has("pile"); t.backpack = b.has("placedBackpack");
    t.hive = b.has("hive");
    t.axis = b.has("axisBlock");
    t.hasFront = b.props.contains("tex") && b.props["tex"].is_object() && b.props["tex"].contains("front");
    t.f6 = b.props.contains("f6") && b.props["f6"].is_object();
    if (t.f6) {
      const json& f = b.props["f6"]; const char* k[6] = {"frontV", "front", "back", "backOn", "top", "side"};
      for (int i = 0; i < 6; i++) t.f6t[i] = f.contains(k[i]) && f[k[i]].is_number() ? f[k[i]].get<int>() : b.faces[0];
    }
    t.sideAll = b.has("sideAll"); t.selfCull = b.has("selfCull"); t.leaves = b.has("isLeaves");
    if (b.has("cullWith")) { static std::vector<std::string> groups; const std::string g = b.str("cullWith"); auto it = std::find(groups.begin(), groups.end(), g); if (it == groups.end()) { groups.push_back(g); it = groups.end() - 1; } t.cullGroup = (u8)(it - groups.begin() + 1); }
    t.crop = b.has("crop"); t.dbl = b.has("double"); t.altTile = b.has("altTile"); t.hash = b.has("hash"); t.fire = b.has("fire");
    t.flower = b.has("flower"); t.hangs = b.has("hangs"); t.stackPlant = b.has("stackPlant");
    t.upperTile = b.props.contains("upperTile") && b.props["upperTile"].is_number() ? b.props["upperTile"].get<int>() : -1;
    if (t.stackPlant) {   // weeping/twisting/cave vines: body tiles from tools/port/data_patches.py (or the pack's *_plant)
      const size_t lit = b.key.find("_lit");
      t.bodyTile = tileOf(lit != std::string::npos ? b.key.substr(0, lit) + "_plant_lit" : b.key + "_plant");
    }
    if (b.props.contains("stageTiles")) for (auto& s : b.props["stageTiles"]) if (s.is_number()) t.stageTiles.push_back(s.get<u16>());
    if (b.props.contains("tex") && b.props["tex"].is_object() && b.props["tex"].contains("top")) t.bedTop = tileOf(b.props["tex"]["top"].get<std::string>());
    if (t.bedTop < 0) t.bedTop = tileOf("red_bed_top");
    t.emitsParticles = t.fire || t.campfire || t.brazier || b.render == Render::Torch || R.tPortal[b.id] || t.candle || b.key.find("portal") != std::string::npos;
  }
  g_traits = std::move(T);
  g_tracedBlocks = R.blocks.size();
}
const BlockTraits& traits(BlockId id) { return id < g_traits.size() ? g_traits[id] : g_none; }

void chainLinks(float y0, int n, bool zyFirst, std::vector<ShapeBox>& out) {
  static const int iron = reg().tile("iron_block");
  for (int i = 0; i < n; i++) {
    const float a = y0 - 1 + 8.f * i, b = a + 9;   // (tools/port/moving_parts.py ringXY / ringZY: 4 wide, bars 1 thick)
    const float bars[4][4] = {{6, a + 1, 7, b - 1}, {9, a + 1, 10, b - 1}, {6.5f, a, 9.5f, a + 1}, {6.5f, b - 1, 9.5f, b}};
    const bool zy = ((i & 1) == 0) == zyFirst;
    for (auto& q : bars) {
      ShapeBox s = zy ? ShapeBox(7.5f, q[1], q[0], 8.5f, q[3], q[2]) : ShapeBox(q[0], q[1], 7.5f, q[2], q[3], 8.5f);
      s.side = s.end = iron < 0 ? 0 : iron; s.link = true;
      out.push_back(s);
    }
  }
}

// ---------------------------------------------------------------- the hands-on stations' hitboxes
bool handsPorted(const std::string& key) {
  if (key.size() > 13 && key.compare(key.size() - 13, 13, "painted_chest") == 0) return true;
  if (key == "ender_chest" || key == "party_chest" || key == "jukebox" || key == "enchanting_table") return true;   // (every painted chest: the hands-on in its paint)
  if (key.size() >= 6 && key.compare(key.size() - 6, 6, "barrel") == 0) return true;   // (our own barrel, tools/models/barrel.py; the manifest names which)
  static const std::unordered_set<std::string> DONE = {"smithing_table", "cartography_table", "furnace", "lit_furnace", "smoker", "lit_smoker", "blast_furnace", "lit_blast_furnace", "anvil", "chipped_anvil", "damaged_anvil", "grindstone", "chest", "brewing_stand"};
  return DONE.count(key) > 0;
}
std::array<float, 6> modelElementBox(const json& e, bool* turnedOut) {
  std::array<float, 6> eb;
  for (int i = 0; i < 3; i++) { const float a = e["from"][i].get<float>(), c = e["to"][i].get<float>(); eb[i] = std::min(a, c); eb[i + 3] = std::max(a, c); }
  const json* r = e.contains("rotation") && e["rotation"].is_object() ? &e["rotation"] : nullptr;
  const bool turned = r && (r->value("angle", 0.f) != 0 || r->contains("then"));
  if (turnedOut) *turnedOut = turned;
  if (!turned) return eb;
  // the box round its turned corners (its "rotation", and its "then": assets/pack_models.h)
  ShapeBox t(eb[0], eb[1], eb[2], eb[3], eb[4], eb[5]);
  auto axis = [](const json& q) { const std::string a = q.value("axis", std::string("y")); return (u8)(a == "x" ? 1 : a == "y" ? 2 : 3); };
  t.turnAx[0] = axis(*r); t.turnDeg[0] = r->value("angle", 0.f);
  if (r->contains("origin")) for (int i = 0; i < 3; i++) t.pivot[i] = (*r)["origin"][i].get<float>();
  if (r->contains("then")) { t.turnAx[1] = axis((*r)["then"]); t.turnDeg[1] = (*r)["then"].value("angle", 0.f); }
  eb = {1e9f, 1e9f, 1e9f, -1e9f, -1e9f, -1e9f};
  for (int c = 0; c < 8; c++) {
    const vec3 q = shapeBoxTurn(t, vec3(t.b[c & 1 ? 3 : 0], t.b[c & 2 ? 4 : 1], t.b[c & 4 ? 5 : 2]));
    for (int i = 0; i < 3; i++) { eb[i] = std::min(eb[i], q[i]); eb[i + 3] = std::max(eb[i + 3], q[i]); }
  }
  return eb;
}
namespace {
// per block: the model's bounds for each facing (meta & 3), turned as the mesher turns it (assets/local_models.cpp: the
// same manifest, models and facing rules), clamped to the cell; empty = not drawn from a hands-on model
std::vector<std::array<std::array<float, 6>, 4>> g_station;
std::vector<std::array<std::vector<std::array<float, 6>>, 4>> g_stationParts;   // its pieces, for picking (the small trims dropped)
std::vector<u8> g_hasStation;
std::once_flag g_stationOnce;
void loadStationBounds() {
  const Registry& R = reg();
  g_station.assign(R.blocks.size(), {});
  g_hasStation.assign(R.blocks.size(), 0);
  g_stationParts.assign(R.blocks.size(), {});
  const fs::path dir = dataDir() / "local_models" / "hands";
  const auto man = readJson(dir / "stations.json");
  if (!man || !man->is_object()) return;
  for (auto& [key, v] : man->items()) {
    const BlockId id = R.blockId(key);
    if (!id || !v.is_object() || !handsPorted(key) || !v.contains("model")) continue;
    const bool chest = v.value("state", std::string()) == "chest";
    std::array<std::string, 4> names;
    for (int k = 0; k < 4; k++) names[k] = chest ? "chest_full" : v["model"].is_array() ? (k < (int)v["model"].size() ? v["model"][k].get<std::string>() : std::string()) : v["model"].get<std::string>();
    std::array<std::array<float, 6>, 4> per{};
    std::array<std::vector<std::array<float, 6>>, 4> parts;
    bool ok = true;
    int turn[4] = {0, 0, 0, 0};
    if (v.contains("y") && v["y"].is_array()) for (int k = 0; k < 4 && k < (int)v["y"].size(); k++) turn[k] = ((v["y"][k].get<int>() / 90) % 4 + 4) % 4;
    const BlockDef& bd = R.block(id);
    const int facingKind = bd.props.contains("tex") && bd.props["tex"].is_object() && bd.props["tex"].contains("front") ? 1 : bd.has("facingModel") ? 2 : 0;
    const bool faceBack = key == "brewing_stand" || key == "enchanting_table";
    for (int m = 0; m < 4 && ok; m++) {
      static const int FM[4] = {2, 1, 0, 3};
      int k = facingKind == 1 ? m : facingKind == 2 ? FM[m] : 2;
      if (faceBack) k = (k + 2) & 3;
      const auto mj = readJson(dir / "models" / (names[k] + ".json"));
      if (!mj || !mj->contains("elements") || (*mj)["elements"].empty()) { ok = false; break; }
      auto turned = [&](std::array<float, 6> b) {   // a quarter turn clockwise seen from above, about the middle: (x, z) -> (16 - z, x)
        for (int q = 0; q < turn[k]; q++) { const float x0 = 16 - b[5], x1 = 16 - b[2], z0 = b[0], z1 = b[3]; b[0] = x0; b[3] = x1; b[2] = z0; b[5] = z1; }
        for (int i = 0; i < 6; i++) b[i] = std::clamp(b[i], 0.f, 16.f);
        return b;
      };
      std::array<float, 6> b = {1e9f, 1e9f, 1e9f, -1e9f, -1e9f, -1e9f};
      std::vector<std::array<float, 6>> es;
      bool anyTurned = false;
      for (auto& e : (*mj)["elements"]) {
        bool turnedEl = false;
        const std::array<float, 6> eb = modelElementBox(e, &turnedEl);
        anyTurned = anyTurned || turnedEl;
        for (int i = 0; i < 3; i++) { b[i] = std::min(b[i], eb[i]); b[i + 3] = std::max(b[i + 3], eb[i + 3]); }
        es.push_back(eb);
      }
      per[m] = turned(b);
      if (anyTurned) { parts[m].push_back(per[m]); continue; }   // (a model of turned pieces, a barrel: aimed at as one box round it all)
      // the pieces you'd aim at: each element, less the ones inside another and the little trims (under 4 px across all
      // told: a lock, a button, a rivet), which an outline of every one would only clutter
      for (size_t i = 0; i < es.size(); i++) {
        const auto& e = es[i];
        if ((e[3] - e[0]) + (e[4] - e[1]) + (e[5] - e[2]) < 4.f) continue;
        bool inside = false;
        for (size_t j = 0; j < es.size() && !inside; j++) {
          if (j == i) continue;
          const auto& o = es[j];
          inside = o[0] <= e[0] && o[1] <= e[1] && o[2] <= e[2] && o[3] >= e[3] && o[4] >= e[4] && o[5] >= e[5] && (j < i || o != e);
        }
        if (!inside) { auto t = turned(e); if (t[3] > t[0] && t[4] > t[1] && t[5] > t[2]) parts[m].push_back(t); }
      }
    }
    if (!ok) continue;
    g_station[id] = per;
    g_stationParts[id] = parts;
    g_hasStation[id] = 1;
  }
}
std::vector<PlacedShapeFn> g_placed;
}  // namespace
bool stationBounds(BlockId id, u8 meta, float out[6]) {
  std::call_once(g_stationOnce, loadStationBounds);
  if (id >= g_hasStation.size() || !g_hasStation[id]) return false;
  for (int i = 0; i < 6; i++) out[i] = g_station[id][meta & 3][i];
  return true;
}
namespace {
std::atomic<const std::vector<std::array<float, 4>>*> g_tileOpaque{nullptr};
std::vector<std::unique_ptr<std::vector<std::array<float, 4>>>> g_tileOpaqueKeep;   // (old tables stay: a reader may hold one)
}
void setTileOpaqueBounds(std::vector<std::array<float, 4>> bounds) {
  static std::mutex mx; std::lock_guard<std::mutex> lk(mx);
  g_tileOpaqueKeep.push_back(std::make_unique<std::vector<std::array<float, 4>>>(std::move(bounds)));
  g_tileOpaque.store(g_tileOpaqueKeep.back().get(), std::memory_order_release);
}
bool tileOpaqueBounds(int tile, float out[4]) {
  const auto* t = g_tileOpaque.load(std::memory_order_acquire);
  if (!t || tile < 0 || tile >= (int)t->size()) return false;
  const auto& b = (*t)[tile];
  if (b[2] <= b[0] || b[3] <= b[1]) return false;
  for (int i = 0; i < 4; i++) out[i] = b[i];
  return true;
}
void setPlacedShapes(BlockId id, PlacedShapeFn fn) { if (g_placed.size() <= id) g_placed.resize((size_t)id + 1, nullptr); g_placed[id] = fn; }

const std::vector<ShapeBox>* modelShape(int i) { return i >= 0 && i < (int)g_models.size() ? &g_models[i] : nullptr; }
int modelShapeIndex(const std::string& name) { auto it = g_modelIdx.find(name); return it == g_modelIdx.end() ? -1 : it->second; }

// ---------------------------------------------------------------- box helpers
void rotBox(ShapeBox& b, int f) {
  if (!f) return;
  b.fq = (u8)((b.fq + f) & 3);
  float x0 = b.b[0], z0 = b.b[2], x1 = b.b[3], z1 = b.b[5], ax, az, bx, bz;
  if (f == 1) { ax = 16 - z0; az = x0; bx = 16 - z1; bz = x1; }
  else if (f == 2) { ax = 16 - x0; az = 16 - z0; bx = 16 - x1; bz = 16 - z1; }
  else { ax = z0; az = 16 - x0; bx = z1; bz = 16 - x1; }
  b.b[0] = std::min(ax, bx); b.b[2] = std::min(az, bz); b.b[3] = std::max(ax, bx); b.b[5] = std::max(az, bz);
}
vec3 shapeBoxTurn(const ShapeBox& b, vec3 p) {
  auto quarter = [](vec3 q, int n) { for (int i = 0; i < (n & 3); i++) q = vec3(16 - q.z, q.y, q.x); return q; };   // (rotBox's f 1, n times)
  vec3 d = quarter(p, 4 - b.fq) - vec3(b.pivot[0], b.pivot[1], b.pivot[2]);
  for (int k = 0; k < 2; k++) {
    if (!b.turnAx[k] || b.turnDeg[k] == 0) continue;
    const float r = b.turnDeg[k] * 0.0174532925f, cs = std::cos(r), sn = std::sin(r);
    if (b.turnAx[k] == 1) d = vec3(d.x, d.y * cs - d.z * sn, d.y * sn + d.z * cs);
    else if (b.turnAx[k] == 2) d = vec3(d.x * cs + d.z * sn, d.y, -d.x * sn + d.z * cs);
    else d = vec3(d.x * cs - d.y * sn, d.x * sn + d.y * cs, d.z);
  }
  return quarter(d + vec3(b.pivot[0], b.pivot[1], b.pivot[2]), b.fq);
}
u8 rotOnly(u8 only, int f) {
  if (!f || only == 63) return only;
  const int px = (only >> 0) & 1, nx = (only >> 1) & 1, pz = (only >> 4) & 1, nz = (only >> 5) & 1;
  int npx, nnx, npz, nnz;
  if (f == 1) { npx = nz; nnx = pz; npz = px; nnz = nx; }          // +X comes from -Z
  else if (f == 2) { npx = nx; nnx = px; npz = nz; nnz = pz; }
  else { npx = pz; nnx = nz; npz = nx; nnz = px; }
  u8 o = (u8)(only & ((1 << 2) | (1 << 3)));
  if (npx) o |= 1 << 0; if (nnx) o |= 1 << 1; if (npz) o |= 1 << 4; if (nnz) o |= 1 << 5;
  return o;
}
void bedHalfBoxes(const std::vector<ShapeBox>& model, bool head, bool flipZ, std::vector<ShapeBox>& out) {
  out.clear();
  for (ShapeBox b : model) {
    float z0 = b.b[2], z1 = b.b[5];
    if (flipZ) { z0 = 16.f - b.b[5]; z1 = 16.f - b.b[2]; }
    const float a0 = head ? z0 * 2.f : z0 * 2.f - 16.f;
    const float a1 = head ? z1 * 2.f : z1 * 2.f - 16.f;
    float lo = std::min(a0, a1), hi = std::max(a0, a1);
    const bool cutLo = lo < -0.01f, cutHi = hi > 16.01f;
    lo = std::max(0.f, lo); hi = std::min(16.f, hi);
    if (hi - lo < 0.05f) continue;
    b.b[2] = lo; b.b[5] = hi;
    u8 hide = 0;
    if (cutHi) hide |= 1 << 4;
    if (cutLo) hide |= 1 << 5;
    b.only = (u8)(b.only & ~hide);
    out.push_back(b);
  }
}
void hingeCoffinLid(std::vector<ShapeBox>& boxes) {
  const float hx = 1.5f, hy = 7.5f;   // the left rim, where the lid meets the box
  for (ShapeBox& b : boxes) {
    if (b.b[1] < 7.f) continue;   // the coffin itself stays; the lid and its trim swing up
    float nx0 = 1e9f, ny0 = 1e9f, nx1 = -1e9f, ny1 = -1e9f;
    for (float x : {b.b[0], b.b[3]}) for (float y : {b.b[1], b.b[4]}) {
      const float rx = x - hx, ry = y - hy;
      const float ox = hx - ry, oy = hy + rx;   // a quarter turn up, off the left side
      nx0 = std::min(nx0, ox); nx1 = std::max(nx1, ox); ny0 = std::min(ny0, oy); ny1 = std::max(ny1, oy);
    }
    b.b[0] = nx0; b.b[3] = nx1; b.b[1] = ny0; b.b[4] = ny1;
  }
}
void flipBox(ShapeBox& b) { float y0 = b.b[1], y1 = b.b[4]; b.b[1] = 16 - y1; b.b[4] = 16 - y0; }

ShapeBox attachBox(const ShapeBox& b, u8 m) {
  int k = m & 7;
  ShapeBox o = b;
  if (k >= 2) { o.b[1] = b.b[2]; o.b[2] = b.b[1]; o.b[4] = b.b[5]; o.b[5] = b.b[4]; rotBox(o, k - 2); return o; }
  if (m & 16) rotBox(o, 1);
  if (k == 1) flipBox(o);
  return o;
}
vec3 attachPoint(vec3 p, u8 m, bool vec) {
  int k = m & 7;
  float x = p.x, y = p.y, z = p.z, c = vec ? 0.f : 16.f;
  if (k >= 2) {
    std::swap(y, z);
    int f = k - 2;
    if (f == 1) { float nx = c - z, nz = x; x = nx; z = nz; }
    else if (f == 2) { x = c - x; z = c - z; }
    else if (f == 3) { float nx = z, nz = c - x; x = nx; z = nz; }
    return vec3(x, y, z);
  }
  if (m & 16) { float nx = c - z, nz = x; x = nx; z = nz; }
  if (k == 1) y = c - y;
  return vec3(x, y, z);
}
ShapeBox box6(const ShapeBox& in, int dir) {
  float x0 = in.b[0], y0 = in.b[1], z0 = in.b[2], x1 = in.b[3], y1 = in.b[4], z1 = in.b[5];
  ShapeBox o = in; float* b = o.b;
  switch (dir) {
    case 1: break;
    case 0: b[1] = 16 - y1; b[4] = 16 - y0; break;
    case 2: b[0] = x0; b[1] = z0; b[2] = 16 - y1; b[3] = x1; b[4] = z1; b[5] = 16 - y0; break;
    case 3: b[0] = x0; b[1] = z0; b[2] = y0; b[3] = x1; b[4] = z1; b[5] = y1; break;
    case 4: b[0] = 16 - y1; b[1] = x0; b[2] = z0; b[3] = 16 - y0; b[4] = x1; b[5] = z1; break;
    default: b[0] = y0; b[1] = x0; b[2] = z0; b[3] = y1; b[4] = x1; b[5] = z1;
  }
  return o;
}
static void faces6(ShapeBox& b, int dir, int front, int back, int side) {
  for (int i = 0; i < 6; i++) b.faces[i] = side;
  b.faces[D6_FACE[dir]] = front; b.faces[D6_FACE[OPP6[dir]]] = back;
  b.hasFaces = true;
}

bool fullSolid(BlockId id) { const Registry& R = reg(); return R.tSolid[id] && R.tOpaque[id] && !R.tShape[id]; }
bool ShapeNb::fills(int dx, int dy, int dz) const { return fullSolid(id(dx, dy, dz)); }
bool joinsFence(BlockId id) { int s = reg().tShape[id]; return s == ShapeKind::Fence || s == ShapeKind::Gate || fullSolid(id); }
bool joinsWall(BlockId id) { int s = reg().tShape[id]; return s == ShapeKind::Wall || s == ShapeKind::Pane || s == ShapeKind::Gate || fullSolid(id); }
bool joinsPane(BlockId id) { int s = reg().tShape[id]; return s == ShapeKind::Pane || s == ShapeKind::Wall || fullSolid(id); }
bool hangingLantern(BlockId id, u8 meta) { return traits(id).lantern && (meta & 3) == 1; }   // (bits 2..6: the chain's extra length, half blocks)

bool seatsOnOctant(BlockId id) {
  const Registry& R = reg();
  if (!id) return false;
  if (R.tRender[id] == (u8)Render::Torch) return true;
  if (R.tSink[id]) return true;
  const std::string sh = R.block(id).str("shape");
  if (sh == "chain" || sh == "lantern" || sh == "soul_lantern" || sh == "firefly_lantern") return true;
  int k = R.tShape[id];
  if (k == ShapeKind::Candle || k == ShapeKind::Lever || k == ShapeKind::Button || k == ShapeKind::Plate
      || k == ShapeKind::Frame || k == ShapeKind::Ladder || k == ShapeKind::Hook) return true;
  if (bhas(id, BF::Sign)) return true;
  if (R.tRender[id] == (u8)Render::Cross && bhas(id, BF::NeedsSupport) && !bhas(id, BF::Crop) && !bhas(id, BF::Tree)) return true;
  return false;
}

static bool chainOrLantern(BlockId id) {
  if (!id) return false;
  if (traits(id).lantern) return true;
  return reg().block(id).str("shape") == "chain";
}

SeatShift seatShiftOf(BlockId id, u8 meta, u8 carve, const ShapeNb& nb) {
  SeatShift s;
  if (!id || fullSolid(id) || !seatMark(carve)) return s;
  s.micro = true;
  int o = carve & 7;
  s.hy = (o >> 1) & 1;
  const Registry& R = reg();
  int kind = R.tShape[id];
  bool wall = false, hang = false;
  int facing = meta & 7;
  if (R.tRender[id] == (u8)Render::Torch && (meta & 7) != 0) wall = true;
  else if (kind == ShapeKind::Ladder || kind == ShapeKind::Frame || kind == ShapeKind::Hook || (bhas(id, BF::Sign) && (meta & 16))) {
    wall = true;
    int f = meta & 3;
    facing = (f == 1 || f == 3) ? 1 : 3;   // ±X wall vs ±Z wall (torch facing codes)
  } else if (kind == ShapeKind::Lever || kind == ShapeKind::Button) {
    int k = meta & 7;
    if (k == 1) hang = true;
    else if (k >= 2) {
      wall = true;
      int f = k - 2;
      facing = (f == 1 || f == 3) ? 1 : 3;
    }
  } else if (traits(id).lantern && hangingLantern(id, meta)) hang = true;
  else if (R.block(id).str("shape") == "chain") {
    BlockId above = nb.id(0, 1, 0);
    if (fullSolid(above) || chainOrLantern(above)) hang = true;
    else if (fullSolid(nb.id(0, -1, 0))) hang = false;
    else hang = true;
  }
  s.hang = hang;
  seatPixels(carve, facing, hang, wall, s.x, s.y, s.z);
  // A lever or button on an upper underside sits 8px above the cell. Chains reach that with a longer link.
  if (hang && s.hy == 1 && !traits(id).lantern && R.block(id).str("shape") != "chain") s.y += 8.f;
  return s;
}

u8 faceSeat(const World& w, vec3 point, bool aimed, int sx, int sy, int sz, int nx, int ny, int nz) {
  BlockId sid = w.getBlock(sx, sy, sz);
  if (!fullSolid(sid)) return 0;
  u8 cv = w.getCarve(sx, sy, sz);
  if (carveFaceDepth(cv, nx, ny, nz) >= 0) return 0;   // whole face, or a clean slab: stay in the middle
  if (!aimed) return 0xFF;                              // a broken face we did not aim at would float in the middle
  int oct = aimedOctant(point, sx, sy, sz, nx, ny, nz);
  int hx = (oct >> 2) & 1, hy = (oct >> 1) & 1, hz = oct & 1;
  if (octPresent(cv, hx, hy, hz)) return packSeat(oct);
  // the crosshair landed just off the stone (a face split on an octant boundary). Take the corner
  // that is still there when it is the one under the click, and refuse a click in the open part.
  const float fx = clampv(point.x - (float)sx - (float)nx * 0.001f, 0.f, 0.999f);
  const float fy = clampv(point.y - (float)sy - (float)ny * 0.001f, 0.f, 0.999f);
  const float fz = clampv(point.z - (float)sz - (float)nz * 0.001f, 0.f, 0.999f);
  int best = -1; float bestD = 0.36f;
  for (int o = 0; o < 8; o++) {
    int x = (o >> 2) & 1, y = (o >> 1) & 1, z = o & 1;
    if (!octPresent(cv, x, y, z)) continue;
    float d = std::fabs(fx - (x ? 0.75f : 0.25f));
    d = std::max(d, std::fabs(fy - (y ? 0.75f : 0.25f)));
    d = std::max(d, std::fabs(fz - (z ? 0.75f : 0.25f)));
    if (d < bestD) { bestD = d; best = o; }
  }
  if (best < 0) return 0xFF;
  return packSeat(best);
}

u8 inheritColumn(const World& w, int x, int y, int z, u8 seat) {
  if (!inWorldY(y + 1)) return seat;
  BlockId up = w.getBlock(x, y + 1, z);
  if (fullSolid(up) || !chainOrLantern(up)) return seat;
  u8 uc = w.getCarve(x, y + 1, z);
  if (!seatMark(uc)) return seat;
  int o = uc & 7;
  return packSeat(((o >> 2) & 1) << 2 | (o & 1));   // same column, hy 0 so only the top link stretches
}
bool slabGap(BlockId id, u8 meta, int side, u8 carve) {
  if (carve) return reg().tOpaque[id] && carveFaceDepth(carve, -DIRX[side], 0, -DIRZ[side]) == 8;
  return reg().tShape[id] == ShapeKind::Slab && (meta & 7) - 2 == side;
}

int stairShape(u8 meta, const ShapeNb& nb) {
  int f = meta & 3, top = meta & 4;
  auto isStair = [](BlockId id) { return reg().tShape[id] == ShapeKind::Stairs; };
  int ccw = (f + 3) & 3;
  auto canTake = [&](int dir) { BlockId id = nb.id(DIRX[dir], 0, DIRZ[dir]); if (!isStair(id)) return true; u8 m = nb.meta(DIRX[dir], 0, DIRZ[dir]); return (m & 3) != f || (m & 4) != top; };
  BlockId bid = nb.id(DIRX[f], 0, DIRZ[f]);
  if (isStair(bid)) {
    u8 bm = nb.meta(DIRX[f], 0, DIRZ[f]);
    if ((bm & 4) == top) { int d1 = bm & 3; if ((d1 & 1) != (f & 1) && canTake((d1 + 2) & 3)) return d1 == ccw ? STAIR_OUTER_L : STAIR_OUTER_R; }
  }
  int o = (f + 2) & 3; BlockId fid = nb.id(DIRX[o], 0, DIRZ[o]);
  if (isStair(fid)) {
    u8 fm = nb.meta(DIRX[o], 0, DIRZ[o]);
    if ((fm & 4) == top) { int d2 = fm & 3; if ((d2 & 1) != (f & 1) && canTake(d2)) return d2 == ccw ? STAIR_INNER_L : STAIR_INNER_R; }
  }
  return STAIR_STRAIGHT;
}

static bool rsAttracts(BlockId id, u8 m, int h) {
  switch (traits(id).rs) {
    case RsRole::Wire: case RsRole::Torch: case RsRole::TorchOff: case RsRole::Block: case RsRole::Lever: case RsRole::Button: case RsRole::Plate:
    case RsRole::Comparator: case RsRole::Daylight: case RsRole::Target: case RsRole::DRail: case RsRole::Hook: return true;
    case RsRole::Repeater: return ((m & 3) & 1) == (h & 1);
    case RsRole::Observer: return (m & 7) == H2D6[h];
    default: return false;
  }
}
void wireConnects(const ShapeNb& nb, int out[4]) {
  const Registry& R = reg();
  bool upCond = traits(nb.id(0, 1, 0)).cond;
  for (int h = 0; h < 4; h++) {
    int dx = DIRX[h], dz = DIRZ[h]; BlockId n = nb.id(dx, 0, dz);
    int c = 0;
    if (rsAttracts(n, nb.meta(dx, 0, dz), h)) c = 1;
    else if (!upCond && R.tSolid[n] && traits(nb.id(dx, 1, dz)).rs == RsRole::Wire) c = 2;
    else if (!traits(n).cond && traits(nb.id(dx, -1, dz)).rs == RsRole::Wire) c = 1;
    out[h] = c;
  }
}
int railShape(BlockId id, u8 m) { return traits(id).rail == 1 ? (m & 15) % 10 : (m & 7) % 6; }

// ---------------------------------------------------------------- the box list
namespace {
const float CANDLE_BOXES[4][4][6] = {
  {{7, 0, 7, 9, 6, 9}},
  {{5, 0, 7, 7, 6, 9}, {9, 0, 6, 11, 5, 8}},
  {{7, 0, 9, 9, 6, 11}, {5, 0, 6, 7, 5, 8}, {9, 0, 7, 11, 3, 9}},
  {{5, 0, 5, 7, 6, 7}, {9, 0, 5, 11, 5, 7}, {5, 0, 9, 7, 3, 11}, {9, 0, 8, 11, 4, 10}},
};
const float PICKLE_BOXES[4][4][6] = {
  {{6, 0, 6, 10, 6, 10}},
  {{3, 0, 3, 7, 6, 7}, {9, 0, 9, 13, 4, 13}},
  {{2, 0, 2, 6, 6, 6}, {10, 0, 3, 14, 4, 7}, {6, 0, 9, 10, 6, 13}},
  {{2, 0, 2, 6, 7, 6}, {10, 0, 2, 14, 5, 6}, {2, 0, 10, 6, 5, 14}, {10, 0, 10, 14, 7, 14}},
};
const float STAIR_BOXES[5][2][6] = {
  {{0, 8, 0, 16, 16, 8}}, {{0, 8, 0, 8, 16, 8}}, {{8, 8, 0, 16, 16, 8}},
  {{0, 8, 0, 16, 16, 8}, {0, 8, 8, 8, 16, 16}}, {{0, 8, 0, 16, 16, 8}, {8, 8, 8, 16, 16, 16}},
};
ShapeBox B6(const float* b) { return ShapeBox(b[0], b[1], b[2], b[3], b[4], b[5]); }
ShapeBox BT(float x0, float y0, float z0, float x1, float y1, float z1, int side, int end) { ShapeBox b(x0, y0, z0, x1, y1, z1); b.side = side; b.end = end; return b; }
struct TileNames {   // tile ids the shapes name, looked up once per registry
  int composter_side, composter_bottom, compost, compost_ready, daylight_side, daylight_top, daylight_inv, smooth_stone, rs_post_on, rs_post_off,
      rs_head_on, rs_head_off, bedrock, piston_inner, piston_bottom, piston_side_base, piston_top, piston_top_sticky, piston_head_side, piston_rod, rpiston_side_base, rpiston_bottom,
      hopper_outside, hopper_top, hopper_inside, planks, iron_block, tripwire, bed_pillow, cobblestone, rep[2][2][4], cmp[2][4];
};
const TileNames& tn() {
  static TileNames t; static size_t built = 0;
  if (built != reg().tileIndex.size()) {
    auto T = [](const char* n) { return reg().tile(n); };
    t.composter_side = T("composter_side"); t.composter_bottom = T("composter_bottom"); t.compost = T("compost"); t.compost_ready = T("compost_ready");
    t.daylight_side = T("daylight_detector_side"); t.daylight_top = T("daylight_detector_top"); t.daylight_inv = T("daylight_detector_inverted_top");
    t.smooth_stone = T("smooth_stone"); t.rs_post_on = T("rs_post_on"); t.rs_post_off = T("rs_post_off"); t.rs_head_on = T("rs_head_on"); t.rs_head_off = T("rs_head_off");
    t.bedrock = T("bedrock"); t.piston_inner = T("piston_inner"); t.piston_bottom = T("piston_bottom"); t.piston_side_base = T("piston_side_base");
    t.piston_top = T("piston_top"); t.piston_top_sticky = T("piston_top_sticky"); t.piston_head_side = T("piston_head_side"); t.piston_rod = T("piston_rod");
    t.rpiston_side_base = T("reinforced_piston_side_base"); t.rpiston_bottom = T("reinforced_piston_bottom");
    t.hopper_outside = T("hopper_outside"); t.hopper_top = T("hopper_top"); t.hopper_inside = T("hopper_inside"); t.planks = T("planks");
    t.iron_block = T("iron_block"); t.tripwire = T("tripwire"); t.bed_pillow = T("bed_pillow"); t.cobblestone = T("cobblestone");
    for (int on = 0; on < 2; on++) for (int f = 0; f < 4; f++) {
      t.rep[0][on][f] = T(strFormat("repeater_top_%s_%d", on ? "on" : "off", f).c_str());
      t.cmp[on][f] = T(strFormat("comparator_top_%s_%d", on ? "on" : "off", f).c_str());
    }
    built = reg().tileIndex.size();
  }
  return t;
}
} // namespace

// path stairs and slabs top out a sixteenth low, as the path does: level with the path beside them, and their sides
// never reach the clear top rows of the path's side picture (a lip and a see-through slot at the top of every path stair)
bool isPathTopped(BlockId id) {
  static const std::vector<u8> LOW = [] {
    const Registry& R = reg();
    std::vector<u8> v(R.blocks.size(), 0);
    for (size_t i = 0; i < R.blocks.size(); i++) v[i] = R.blocks[i].key.rfind("dirt_path", 0) == 0 && R.tShape[i] != ShapeKind::Path;
    return v;
  }();
  return id < LOW.size() && LOW[id];
}
static void pathTopped(BlockId id, std::vector<ShapeBox>& out) {
  if (!isPathTopped(id)) return;
  for (auto& b : out) if (b.b[4] > 15) b.b[4] = 15;
}

bool shapeBoxes(BlockId id, u8 meta, const ShapeNb& nb, int purpose, std::vector<ShapeBox>& out) {
  out.clear();
  const Registry& R = reg();
  int s = R.tShape[id];
  int m = meta & 0x7f;
  const BlockDef& def = R.block(id);
  const BlockTraits& T = traits(id);
  if (purpose == ShapePurpose::Draw && T.lowpolyProp) return true;   // (a low-poly prop, a bed's half too: render/prop_layer.cpp draws it)
  auto push = [&](ShapeBox b) { out.push_back(b); };
  auto pushRot = [&](ShapeBox b, int f) { rotBox(b, f); out.push_back(b); };
  // a block whose boxes depend on where it stands (the remains' posed bones: sim/fallen.cpp)
  if (id < g_placed.size() && g_placed[id]) { ivec3 at; if (nb.at(at) && g_placed[id](id, meta, at, purpose, out)) return true; }
  // a station drawn from its hands-on model: bumped and picked by that model's bounds (the mesher draws the model itself)
  if (purpose != ShapePurpose::Draw) {
    float sb[6];
    if (stationBounds(id, (u8)m, sb)) {
      if (purpose == ShapePurpose::Select && !g_stationParts[id][m & 3].empty()) for (auto& q : g_stationParts[id][m & 3]) push(ShapeBox(q[0], q[1], q[2], q[3], q[4], q[5]));
      else if (purpose == ShapePurpose::Select || def.solid) push(ShapeBox(sb[0], sb[1], sb[2], sb[3], sb[4], sb[5]));
      return true;
    }
  }
  switch (s) {
    case ShapeKind::Slab: {
      int k = m & 7;
      if (k == 6) push(ShapeBox(0, 0, 0, 16, 16, 16));
      else if (k == 0) push(ShapeBox(0, 0, 0, 16, 8, 16));
      else if (k == 1) push(ShapeBox(0, 8, 0, 16, 16, 16));
      else pushRot(ShapeBox(0, 0, 0, 16, 16, 8), k - 2);
      pathTopped(id, out);
      return true;
    }
    case ShapeKind::Stairs: {
      int f = m & 3, top = m & 4, sh = stairShape((u8)m, nb);
      push(ShapeBox(0, 0, 0, 16, 8, 16));
      for (int i = 0; i < (sh >= 3 ? 2 : 1); i++) pushRot(B6(STAIR_BOXES[sh][i]), f);
      if (top) for (auto& b : out) flipBox(b);
      pathTopped(id, out);
      return true;
    }
    case ShapeKind::Fence: {
      // the post you see is the post you stand on (a creature meets it taller: sim/physics.cpp penBlock);
      // between posts the rails' plane, down to the ground so nothing slips under them
      push(ShapeBox(6, 0, 6, 10, 16, 10));
      for (int d = 0; d < 4; d++) {
        if (!joinsFence(nb.id(DIRX[d], 0, DIRZ[d]))) continue;
        if (purpose == ShapePurpose::Draw) { pushRot(ShapeBox(7, 12, 0, 9, 15, 6), d); pushRot(ShapeBox(7, 6, 0, 9, 9, 6), d); }
        else pushRot(ShapeBox(7, 0, 0, 9, 15, 6), d);
      }
      return true;
    }
    case ShapeKind::Gate: {
      int f = m & 3, open = m & 4;
      if (purpose == ShapePurpose::Collide && open) return true;
      // shut: as tall as its posts, and down to the ground so nothing crawls under the bottom bar
      if (purpose == ShapePurpose::Collide) { pushRot(ShapeBox(0, 0, 7, 16, 16, 9), f); return true; }
      std::vector<ShapeBox> l = {ShapeBox(0, 5, 7, 2, 16, 9), ShapeBox(14, 5, 7, 16, 16, 9)};
      if (!open) { l.push_back(ShapeBox(2, 6, 7, 14, 9, 9)); l.push_back(ShapeBox(2, 12, 7, 14, 15, 9)); l.push_back(ShapeBox(6, 9, 7, 10, 12, 9)); }
      else { for (auto& b : {ShapeBox(0, 6, 9, 2, 9, 15), ShapeBox(0, 12, 9, 2, 15, 15), ShapeBox(14, 6, 9, 16, 9, 15), ShapeBox(14, 12, 9, 16, 15, 15), ShapeBox(0, 9, 13, 2, 12, 15), ShapeBox(14, 9, 13, 16, 12, 15)}) l.push_back(b); }
      for (auto& b : l) pushRot(b, f);
      return true;
    }
    case ShapeKind::Wall: {
      bool c[4]; for (int d = 0; d < 4; d++) c[d] = joinsWall(nb.id(DIRX[d], 0, DIRZ[d]));
      bool straight = (c[0] && c[2] && !c[1] && !c[3]) || (c[1] && c[3] && !c[0] && !c[2]);
      // (and its post up under anything that stands on it, a lantern, a torch, a sign, as the block-state "up": on a straight
      //  run's low arms a lantern had floated 2 px over the wall)
      const BlockId above = nb.id(0, 1, 0);
      bool post = !straight || R.tShape[above] == ShapeKind::Wall || (above && !R.tLiquid[above] && !fullSolid(above) && !R.tLeaves[above] && !R.block(above).replaceable);
      // as drawn for every purpose: you stand on the post's top or the arms' (a creature: sim/physics.cpp penBlock)
      if (post) push(ShapeBox(4, 0, 4, 12, 16, 12));
      for (int d = 0; d < 4; d++) if (c[d]) pushRot(ShapeBox(5, 0, 0, 11, 14, 8), d);
      return true;
    }
    case ShapeKind::Pane: {
      push(ShapeBox(7, 0, 7, 9, 16, 9));
      for (int d = 0; d < 4; d++) if (joinsPane(nb.id(DIRX[d], 0, DIRZ[d]))) pushRot(ShapeBox(7, 0, 0, 9, 16, 7), d);
      return true;
    }
    case ShapeKind::Door: {
      int f = m & 3, open = m & 4, right = m & 8;
      if (open) pushRot(right ? ShapeBox(13, 0, 0, 16, 16, 16) : ShapeBox(0, 0, 0, 3, 16, 16), f);
      else pushRot(ShapeBox(0, 0, 13, 16, 16, 16), f);
      return true;
    }
    case ShapeKind::Trapdoor: {
      int f = m & 3, open = m & 4, top = m & 8;
      if (open) pushRot(ShapeBox(0, 0, 0, 16, 16, 3), f);
      else push(top ? ShapeBox(0, 13, 0, 16, 16, 16) : ShapeBox(0, 0, 0, 16, 3, 16));
      return true;
    }
    case ShapeKind::Ladder: pushRot(purpose == ShapePurpose::Collide ? ShapeBox(0, 0, 0, 16, 16, 3) : ShapeBox(0, 0, 0, 16, 16, 1), m & 3); return true;   // (bumped 3 deep, to cling to)
    case ShapeKind::Carpet: push(ShapeBox(0, 0, 0, 16, 1, 16)); return true;
    case ShapeKind::Layer: push(ShapeBox(0, 0, 0, 16, 2.f * ((m & 7) + 1), 16)); return true;
    case ShapeKind::Cactus: {
      if (purpose != ShapePurpose::Draw) { push(ShapeBox(1, 0, 1, 15, 16, 15)); return true; }
      ShapeBox ends(0, 0, 0, 16, 16, 16), ns(0, 0, 1, 16, 16, 15), ew(1, 0, 0, 15, 16, 16);
      ends.only = (1 << 2) | (1 << 3); ns.only = (1 << 4) | (1 << 5); ew.only = (1 << 0) | (1 << 1);
      push(ends); push(ns); push(ew);
      return true;
    }
    case ShapeKind::StoneLantern: {   // the End's stone lanterns: a base, the lantern, its cap; hung from a chain or a roof (nothing under it)
      const BlockId below = nb.id(0, -1, 0), above = nb.id(0, 1, 0);
      const bool hang = !R.tSolid[below] && (R.tSolid[above] || R.block(above).str("shape") == "chain");
      if (hang) { push(ShapeBox(5, 1, 5, 11, 3, 11)); push(ShapeBox(4, 3, 4, 12, 11, 12)); push(ShapeBox(3, 11, 3, 13, 13, 13)); push(ShapeBox(6, 13, 6, 10, 16, 10)); }
      else { push(ShapeBox(3, 0, 3, 13, 2, 13)); push(ShapeBox(4, 2, 4, 12, 10, 12)); push(ShapeBox(3, 10, 3, 13, 12, 13)); push(ShapeBox(6, 12, 6, 10, 14, 10)); }
      return true;
    }
    case ShapeKind::Pile: {   // ingot / log piles (sim/piles.h): as high as they're stacked (meta: layers of 2 px, courses of 4)
      const int k = std::max(1, (int)m);
      push(ShapeBox(0, 0, 0, 16, std::min(16.f, def.has("logPile") ? 4.f * k : 2.f * k), 16));
      return true;
    }
    case ShapeKind::Candle: {
      int n = m & 3;
      if (purpose == ShapePurpose::Collide) { push(T.pickle ? ShapeBox(2, 0, 2, 14, 6, 14) : ShapeBox(5, 0, 5, 11, 6, 11)); return true; }
      if (purpose != ShapePurpose::Draw) { for (int i = 0; i <= n; i++) push(B6(T.pickle ? PICKLE_BOXES[n][i] : CANDLE_BOXES[n][i])); return true; }
      // drawn from the picture as the pack format lays it out (the pack's candles and pickles are cut that way): each face its own
      // patch of the picture, not the box's place in the block (a candle's strip is at the picture's left edge: read where
      // the candle stands, the picture is empty there and the candle was invisible)
      // faces: 0 +x (u 16-Z), 1 -x (u Z), 2 +y (X, Z), 3 -y (16-X, Z), 4 +z (u X), 5 -z (u 16-X); sides v 16-Y
      auto face = [&](ShapeBox b, int f, float tu, float tv) { b.only = (u8)(1 << f); b.tu = tu; b.tv = tv; push(b); };
      for (int i = 0; i <= n; i++) {
        const float* q = T.pickle ? PICKLE_BOXES[n][i] : CANDLE_BOXES[n][i];
        const ShapeBox b = B6(q);
        const float x0 = q[0], z0 = q[2], w = q[3] - q[0], h = q[4] - q[1];
        if (T.pickle) {   // (sea_pickle.json: up 4,1-8,5  down 8,1-12,5  north 4,5  south 0,5  west 8,5  east 12,5, sides 6 tall)
          face(b, 0, z0, h - 11); face(b, 1, 8 - z0, h - 11); face(b, 4, -x0, h - 11); face(b, 5, x0 - 8, h - 11);
          face(b, 2, 4 - x0, 1 - z0); face(b, 3, x0 - 4, 1 - z0);
        } else {   // (template_candle.json: sides 0,8-2,14 the top at 8; up 0,6-2,8; down 0,14-2,16; the wick 0,5-1,6)
          face(b, 0, z0 + w - 16, h - 8); face(b, 1, -z0, h - 8); face(b, 4, -x0, h - 8); face(b, 5, x0 + w - 16, h - 8);
          face(b, 2, -x0, 6 - z0); face(b, 3, x0 + w - 16, 14 - z0);
          ShapeBox wick(x0 + w / 2 - 0.5f, q[4], z0 + w / 2 - 0.5f, x0 + w / 2 + 0.5f, q[4] + 1, z0 + w / 2 + 0.5f);
          wick.nocol = true;
          const float wx = wick.b[0], wz = wick.b[2];
          face(wick, 0, wz + 1 - 16, q[4] + 1 - 11); face(wick, 1, -wz, q[4] + 1 - 11); face(wick, 4, -wx, q[4] + 1 - 11); face(wick, 5, wx + 1 - 16, q[4] + 1 - 11);
          face(wick, 2, -wx, 5 - wz);
        }
      }
      return true;
    }
    case ShapeKind::Cake: push(ShapeBox(1.f + 2 * std::min(6, m & 7), 0, 1, 15, 8, 15)); return true;
    case ShapeKind::Rod: {
      int ax = m & 3;
      if (purpose == ShapePurpose::Draw && T.endRod) {   // the picture is laid out the pack format's way: a 2 px rod strip at the left, its tip and the base beside it
        auto part = [&](ShapeBox b, u8 only, float tu, float tv, bool t) { b.only = only; b.tu = tu; b.tv = tv; b.uvT = t; push(b); };
        const u8 FX = 1 | 2, FY = 4 | 8, FZ = 16 | 32;
        if (ax == 1) { ShapeBox r(0, 7, 7, 16, 9, 9); part(r, FY | FZ, -7, 0, true); part(r, FX, -5, -7, false); }
        else if (ax == 2) { ShapeBox r(7, 7, 0, 9, 9, 16); part(r, FX, -7, 0, true); part(r, FY, -7, 0, false); part(r, FZ, -5, -7, false); }
        else {
          ShapeBox r(7, 1, 7, 9, 16, 9), base(6, 0, 6, 10, 1, 10);
          part(r, FX | FZ, -7, 0, false); part(r, FY, -5, -7, false); part(base, FX | FZ, -4, -9, false); part(base, FY, -4, -4, false);
        }
        return true;
      }
      static const BlockId LROD = reg().blockId("lightning_rod");
      if (purpose == ShapePurpose::Draw && id == LROD && LROD) {   // the pack format's picture too: a 4 x 4 tip at the top left, the 2 px rod under it
        auto part = [&](ShapeBox b, u8 only, float tu, float tv, bool t) { b.only = only; b.tu = tu; b.tv = tv; b.uvT = t; push(b); };
        const u8 FX = 1 | 2, FY = 4 | 8, FZ = 16 | 32;
        if (ax == 1) { ShapeBox r(0, 7, 7, 16, 9, 9); part(r, FY | FZ, -7, 0, true); part(r, FX, -7, -7, false); }
        else if (ax == 2) { ShapeBox r(7, 7, 0, 9, 9, 16); part(r, FX, -7, 0, true); part(r, FY, -7, 0, false); part(r, FZ, -7, -7, false); }
        else {
          ShapeBox r(7, 0, 7, 9, 12, 9), tip(6, 12, 6, 10, 16, 10);
          part(r, FX | FZ, -7, 0, false); part(r, FY, -7, -7, false); part(tip, FX | FZ, -6, 0, false); part(tip, FY, -6, -6, false);
        }
        return true;
      }
      if (ax == 1) push(ShapeBox(0, 7, 7, 16, 9, 9));
      else if (ax == 2) push(ShapeBox(7, 7, 0, 9, 9, 16));
      else if (purpose == ShapePurpose::Draw && T.endRod) { push(ShapeBox(7, 1, 7, 9, 16, 9)); push(ShapeBox(6, 0, 6, 10, 1, 10)); }
      else push(ShapeBox(7, 0, 7, 9, 16, 9));
      return true;
    }
    case ShapeKind::Scaffold: {
      if (purpose == ShapePurpose::Collide) { push(ShapeBox(0, 14, 0, 16, 16, 16)); return true; }
      for (auto& b : {ShapeBox(0, 14, 0, 16, 16, 16), ShapeBox(0, 0, 0, 2, 14, 2), ShapeBox(14, 0, 0, 16, 14, 2), ShapeBox(0, 0, 14, 2, 14, 16),
                      ShapeBox(14, 0, 14, 16, 14, 16), ShapeBox(0, 1, 0, 16, 2, 2), ShapeBox(0, 1, 14, 16, 2, 16)}) push(b);
      return true;
    }
    case ShapeKind::Path: push(ShapeBox(0, 0, 0, 16, 15, 16)); return true;
    case ShapeKind::Frame: {
      if (purpose == ShapePurpose::Collide) return false;
      int f = m & 3; ShapeBox bx(2, 2, 0, 14, 14, 1); rotBox(bx, f);
      if (slabGap(nb.id(DIRX[f], 0, DIRZ[f]), nb.meta(DIRX[f], 0, DIRZ[f]), f, nb.carve(DIRX[f], 0, DIRZ[f]))) { float ox = DIRX[f] * 8.f, oz = DIRZ[f] * 8.f; bx.b[0] += ox; bx.b[3] += ox; bx.b[2] += oz; bx.b[5] += oz; }
      push(bx);
      return true;
    }
    case ShapeKind::Composter: {
      int lvl = std::min(8, m & 15);
      if (purpose == ShapePurpose::Collide) { push(ShapeBox(0, 0, 0, 16, 16, 16)); return true; }
      const TileNames& t = tn();
      push(BT(0, 0, 0, 16, 2, 16, t.composter_side, t.composter_bottom));
      // the corner posts full height; between them boards with slits where the picture's dark lines are (the pack's
      // composter shows through them), a pixel each at 4, 8 and 12
      for (float cx : {0.f, 14.f}) for (float cz : {0.f, 14.f}) push(ShapeBox(cx, 2, cz, cx + 2, 16, cz + 2));
      static const float BOARD[4][2] = {{2, 3.5f}, {4.5f, 7.5f}, {8.5f, 11.5f}, {12.5f, 16}};
      for (auto& bd : BOARD) {
        push(ShapeBox(0, bd[0], 2, 2, bd[1], 14)); push(ShapeBox(14, bd[0], 2, 16, bd[1], 14));
        push(ShapeBox(2, bd[0], 0, 14, bd[1], 2)); push(ShapeBox(2, bd[0], 14, 14, bd[1], 16));
      }
      if (lvl) push(BT(2, 2, 2, 14, 2 + std::min(13.f, lvl * 1.75f), 14, t.composter_side, lvl >= 8 ? t.compost_ready : t.compost));
      return true;
    }
    case ShapeKind::Cocoa: {
      int st = m & 3, f = (m >> 4) & 3;
      float w = 4.f + st * 2, h = 5.f + st * 2, d = w;
      pushRot(ShapeBox(8 - w / 2, 12 - h, 1, 8 + w / 2, 12, 1 + d), f);
      return true;
    }
    case ShapeKind::Petals: push(ShapeBox(0, 0, 0, 16, 0.6f, 16)); return true;
    case ShapeKind::Wire: {
      if (purpose == ShapePurpose::Collide) return false;
      if (purpose != ShapePurpose::Select) return true;   // (drawn by the mesher from its connections)
      // picked where the dust lies: its dot and a strip out to each side it runs (and up the next block's side)
      int con[4]; wireConnects(nb, con);
      push(ShapeBox(5, 0, 5, 11, 1, 11));
      for (int d = 0; d < 4; d++) if (con[d]) {
        pushRot(ShapeBox(5, 0, 0, 11, 1, 5), d);
        if (con[d] == 2) pushRot(ShapeBox(5, 0, 0, 11, 16, 1), d);
      }
      return true;
    }
    case ShapeKind::Rail: {
      if (purpose == ShapePurpose::Collide) return false;
      int sh = railShape(id, (u8)m);
      if (purpose == ShapePurpose::Select) push(ShapeBox(0, 0, 0, 16, sh >= 2 && sh <= 5 ? 8.f : 2.f, 16));
      return true;
    }
    case ShapeKind::Lever:
      if (purpose == ShapePurpose::Collide) return false;
      if (purpose == ShapePurpose::Select) {   // its base, and the handle where it leans (render/mesh_shapes.cpp emitLeverHandle)
        const float a = 0.7f * ((m & 8) ? 1 : -1), hy = 1.5f + 10 * std::cos(a), hz = 8 + 10 * std::sin(a);
        push(attachBox(ShapeBox(5, 0, 4, 11, 3, 12), (u8)m));
        push(attachBox(ShapeBox(7, 1, std::min(8.f, hz) - 1, 9, hy + 1, std::max(8.f, hz) + 1), (u8)m));
      } else push(attachBox(BT(5, 0, 4, 11, 3, 12, tn().cobblestone, tn().cobblestone), (u8)m));
      return true;
    case ShapeKind::Button: if (purpose == ShapePurpose::Collide) return false; push(attachBox(ShapeBox(5, 0, 6, 11, (m & 8) ? 1.f : 2.f, 10), (u8)m)); return true;
    case ShapeKind::Plate: if (purpose == ShapePurpose::Collide) return false; push(ShapeBox(1, 0, 1, 15, (m & 15) ? 0.5f : 1.f, 15)); return true;
    case ShapeKind::Daylight: {
      const TileNames& t = tn(); ShapeBox b(0, 0, 0, 16, 6, 16);
      for (int i = 0; i < 6; i++) b.faces[i] = t.daylight_side;
      b.faces[2] = (m & 16) ? t.daylight_inv : t.daylight_top; b.hasFaces = true;
      push(b); return true;
    }
    case ShapeKind::Repeater: case ShapeKind::Comparator: {
      if (purpose == ShapePurpose::Collide) { push(ShapeBox(0, 0, 0, 16, 2, 16)); return true; }   // (stood on at the slab; picked by all of it)
      const TileNames& t = tn();
      int f = m & 3; bool rep = s == ShapeKind::Repeater;
      bool lit = rep ? (m & 16) : (m & 8);
      push(BT(0, 0, 0, 16, 2, 16, t.smooth_stone, rep ? t.rep[0][lit][f] : t.cmp[lit][f]));
      auto torch = [&](float x0, float z0, float h, bool on) { ShapeBox b = BT(x0, 2, z0, x0 + 2, 2 + h, z0 + 2, on ? t.rs_post_on : t.rs_post_off, on ? t.rs_head_on : t.rs_head_off); if (on) b.glow = 9; return b; };
      if (rep) {
        push(torch(7, 2, 5, lit));
        float zz = 6.f + ((m >> 2) & 3) * 2;
        push((m & 32) ? BT(2, 2, zz, 14, 4, zz + 2, t.bedrock, t.bedrock) : torch(7, zz, 5, lit));
      } else {
        push(torch(7, 2, (m & 4) ? 4.f : 3.f, m & 4));
        push(torch(4, 11, 5, lit)); push(torch(10, 11, 5, lit));
      }
      for (auto& b : out) rotBox(b, f);
      return true;
    }
    case ShapeKind::PistonBase: {
      const TileNames& t = tn(); int dir = std::min(5, m & 7);
      bool rf = reg().block(id).has("launcher") && t.rpiston_side_base >= 0;   // the reinforced piston's steel base
      ShapeBox b = box6(ShapeBox(0, 0, 0, 16, 12, 16), dir); faces6(b, dir, t.piston_inner, rf ? t.rpiston_bottom : t.piston_bottom, rf ? t.rpiston_side_base : t.piston_side_base);
      push(b); return true;
    }
    case ShapeKind::PistonHead: {
      const TileNames& t = tn(); int dir = std::min(5, m & 7);
      ShapeBox plate = box6(ShapeBox(0, 12, 0, 16, 16, 16), dir); faces6(plate, dir, (m & 8) ? t.piston_top_sticky : t.piston_top, t.piston_top, t.piston_head_side);
      ShapeBox rod = box6(purpose == ShapePurpose::Draw ? ShapeBox(6, -4, 6, 10, 12, 10) : ShapeBox(6, 0, 6, 10, 12, 10), dir); faces6(rod, dir, t.piston_rod, t.piston_rod, t.piston_rod);
      push(plate); push(rod); return true;
    }
    case ShapeKind::Hopper: {
      const TileNames& t = tn(); int dir = m & 7, o = t.hopper_outside;
      push(BT(0, 10, 0, 16, 16, 2, o, t.hopper_top)); push(BT(0, 10, 14, 16, 16, 16, o, t.hopper_top));
      push(BT(0, 10, 2, 2, 16, 14, o, t.hopper_top)); push(BT(14, 10, 2, 16, 16, 14, o, t.hopper_top));
      push(BT(2, 10, 2, 14, 11, 14, o, t.hopper_inside)); push(BT(4, 4, 4, 12, 10, 12, o, o));
      if (dir >= 2 && dir <= 5) pushRot(BT(6, 4, 0, 10, 8, 4, o, o), D62H[dir]); else push(BT(6, 0, 6, 10, 4, 10, o, o));
      return true;
    }
    case ShapeKind::Hook: {
      int f = m & 3; bool strung = m & 4;
      if (purpose != ShapePurpose::Draw) { pushRot(ShapeBox(5, 0, 0, 11, 10, 8), f); return true; }
      const TileNames& t = tn(); float arm = strung ? 1.5f : 0.f;
      pushRot(BT(6, 0, 0, 10, 10, 2, t.planks, t.planks), f);
      pushRot(BT(7.5f, 5 - arm, 2, 8.5f, 6 - arm, 7, t.iron_block, t.iron_block), f);
      pushRot(BT(6.5f, 4 - arm, 6, 9.5f, 7 - arm, 9, t.iron_block, t.iron_block), f);
      return true;
    }
    case ShapeKind::Tripwire: {
      if (purpose == ShapePurpose::Collide) return false;
      auto along = [&](int d) { BlockId n = nb.id(DIRX[d], 0, DIRZ[d]); return traits(n).tripwire || R.tShape[n] == ShapeKind::Hook; };
      float y = (m & 2) ? 1.f : 2.5f;
      bool xs = along(1) || along(3), zs = along(0) || along(2) || !xs;
      if (purpose == ShapePurpose::Select) {   // the strings where they're drawn, a little fatter to aim at
        if (xs) push(ShapeBox(0, y - 0.5f, 7, 16, y + 1, 9));
        if (zs) push(ShapeBox(7, y - 0.5f, 0, 9, y + 1, 16));
        return true;
      }
      int tw = tn().tripwire;
      if (xs) push(BT(0, y, 7.75f, 16, y + 0.5f, 8.25f, tw, tw));
      if (zs) push(BT(7.75f, y, 0, 8.25f, y + 0.5f, 16, tw, tw));
      return true;
    }
    case ShapeKind::Bed: {
      if (T.model >= 0) {   // sleeping bag, oak coffin: one model stretched over the two cells, head at low Z
        const std::vector<ShapeBox>* boxes = modelShape(T.model);
        if (!boxes) return false;
        const int f = m & 3;
        thread_local std::vector<ShapeBox> half;
        bedHalfBoxes(*boxes, m & 4, def.key == "sleeping_bag", half);
        if (def.key == "oak_coffin" && (m & 0x20)) hingeCoffinLid(half);   // the lid is up (sim/chest_work.h LID_OPEN)
        for (ShapeBox b : half) { b.only = rotOnly(b.only, f); pushRot(b, f); }
        return true;
      }
      int f = m & 3, head = m & 4;
      if (purpose != ShapePurpose::Draw) {   // the mattress on its feet, down to the floor (nothing rolls under it); the pillow picked too
        push(ShapeBox(0, 0, 0, 16, 9, 16));
        if (head && purpose == ShapePurpose::Select) pushRot(ShapeBox(1.5f, 9, 1.2f, 14.5f, 11, 6), f);
        return true;
      }
      push(ShapeBox(0, 3, 0, 16, 9, 16));
      if (purpose == ShapePurpose::Draw) {
        if (head) { pushRot(ShapeBox(0, 0, 0, 3, 3, 3), f); pushRot(ShapeBox(13, 0, 0, 16, 3, 3), f); }
        else { pushRot(ShapeBox(0, 0, 13, 3, 3, 16), f); pushRot(ShapeBox(13, 0, 13, 16, 3, 16), f); }
        if (head) {
          int pil = tn().bed_pillow, top = T.bedTop;
          pushRot(BT(0.5f, 9, 0.5f, 15.5f, 9.05f, 8.5f, pil, pil), f);
          pushRot(BT(0, 9, 8.5f, 16, 9.6f, 10.5f, top, top), f);
          pushRot(BT(1.5f, 9.05f, 1.2f, 14.5f, 11, 6, pil, pil), f);
        }
      }
      return true;
    }
    case ShapeKind::Chorus: {
      // game/theend.js: a stem reaching out to its neighbours
      auto isC = [](BlockId k) { return traits(k).chorus; };
      bool flower = T.chorusFlower;
      float a = flower ? 2.f : 3.f, b = 16 - a;
      push(ShapeBox(a, a, a, b, b, b));
      BlockId below = nb.id(0, -1, 0);
      if (isC(below) || R.block(below).key == "end_stone") push(ShapeBox(a, 0, a, b, a, b));
      if (!flower && isC(nb.id(0, 1, 0))) push(ShapeBox(a, b, a, b, 16, b));
      if (!flower) {
        if (isC(nb.id(1, 0, 0))) push(ShapeBox(b, a, a, 16, b, b));
        if (isC(nb.id(-1, 0, 0))) push(ShapeBox(0, a, a, a, b, b));
        if (isC(nb.id(0, 0, 1))) push(ShapeBox(a, a, b, b, b, 16));
        if (isC(nb.id(0, 0, -1))) push(ShapeBox(a, a, 0, b, b, a));
      }
      return true;
    }
    case ShapeKind::Branch: {
      // a tree branch (our own idea): a slim stem reaching into the branches, logs and leaves beside it, so a
      // branch winds out of the trunk and vanishes into its leaves; thinner out toward the tips (meta bit 0)
      auto joins = [](BlockId k) { const BlockTraits& t = traits(k); return t.branch || t.logLike || t.leaves; };
      // a growing tree's branch (sim/dyntree.h, meta bit 4): its own radius, 1..8 of the half-block (the growing trees)
      const float a = (m & 0x10) ? 8.f - (((m >> 1) & 7) + 1) : (m & 1) ? 5.5f : 4.5f, b = 16 - a;
      push(ShapeBox(a, a, a, b, b, b));
      // (and down into the ground it grows from: a sapling's twig on its rooty soil had stood 7 px over it)
      if (const BlockId dn = nb.id(0, -1, 0); joins(dn) || fullSolid(dn)) push(ShapeBox(a, 0, a, b, a, b));
      if (joins(nb.id(0, 1, 0))) push(ShapeBox(a, b, a, b, 16, b));
      if (joins(nb.id(1, 0, 0))) push(ShapeBox(b, a, a, 16, b, b));
      if (joins(nb.id(-1, 0, 0))) push(ShapeBox(0, a, a, a, b, b));
      if (joins(nb.id(0, 0, 1))) push(ShapeBox(a, a, b, b, b, 16));
      if (joins(nb.id(0, 0, -1))) push(ShapeBox(a, a, 0, b, b, a));
      return true;
    }
    default: break;
  }
  // flags, banners, bunting, shop signs: picked by the cloth as the mesher draws it (render/mesh_shapes.cpp emitModel: hung
  // on a wall, low under another, reaching back to a fence or wall post), not by the standing model's table
  if (T.cloth && purpose == ShapePurpose::Select) {
    static thread_local std::vector<ShapeBox> cb;
    clothBoxes(id, meta, cb);
    const int rf = T.facingModel ? m & 3 : 0;
    if (T.cloth == 2 && traits(nb.id(0, 1, 0)).cloth == 2)   // (under another banner: no crossbar of its own)
      cb.erase(std::remove_if(cb.begin(), cb.end(), [](const ShapeBox& b) { return b.kind == 0 && b.b[0] == 0 && b.b[3] == 16; }), cb.end());
    float reach = 0;
    if (T.cloth == 1 || (T.cloth == 2 && (m & 8))) {
      static const int PX[4] = {0, -1, 0, 1}, PZ[4] = {1, 0, -1, 0};
      const int ps = R.tShape[nb.id(PX[rf], 0, PZ[rf])];
      reach = ps == ShapeKind::Fence ? (T.cloth == 1 ? 6.f : 7.f) : ps == ShapeKind::Wall ? (T.cloth == 1 ? 4.f : 5.f) : 0.f;
    }
    for (ShapeBox b : cb) {
      if (reach > 0 && (b.kind == 1 || T.cloth == 2)) { b.b[2] += reach; b.b[5] += reach; }
      b.b[4] += b.lift; b.b[1] += b.lift;
      pushRot(b, rf);
    }
    return true;
  }
  // static models and small things
  if (T.model >= 0) {
    int f = T.facingModel ? m & 3 : 0;
    const std::vector<ShapeBox>* boxes = modelShape(hangingLantern(id, meta) && T.modelHang >= 0 ? T.modelHang : T.model);
    if (purpose == ShapePurpose::Collide) {
      if (!def.solid) return false;
      for (auto& x : *boxes) if (!x.nocol && !shapeBoxTurned(x)) pushRot(x, f);
      return true;
    }
    if (purpose == ShapePurpose::Draw && T.lowpolyProp) return true;   // (render/prop_layer.cpp draws it)
    for (auto& x : *boxes) if (purpose == ShapePurpose::Draw || !shapeBoxTurned(x)) pushRot(x, f);   // (turned ones are drawn only)
    return true;
  }
  if (purpose == ShapePurpose::Select) {
    if (bhas(id, BF::Sign) && def.render == Render::None) {
      // a sign (render/sign_layer.cpp draws it): its board, turned the way it stands, and the post under a standing one
      const bool wall = m & 16;
      const float ang = wall ? -(float)(m & 3) * PI * 0.5f : (float)(m & 15) / 16.f * TAU, cs = std::cos(ang), sn = std::sin(ang);
      const float by0 = wall ? 4.5f : 7.f, bz0 = wall ? 0.f : 7.f;
      auto turned = [&](ShapeBox b) {   // about the middle, as glm::rotate about +y turns the layer's frame
        float lo[2] = {1e9f, 1e9f}, hi[2] = {-1e9f, -1e9f};
        for (int c = 0; c < 4; c++) {
          const float x = ((c & 1) ? b.b[3] : b.b[0]) - 8, z = ((c & 2) ? b.b[5] : b.b[2]) - 8;
          const float X = x * cs + z * sn + 8, Z = -x * sn + z * cs + 8;
          lo[0] = std::min(lo[0], X); hi[0] = std::max(hi[0], X); lo[1] = std::min(lo[1], Z); hi[1] = std::max(hi[1], Z);
        }
        b.b[0] = lo[0]; b.b[3] = hi[0]; b.b[2] = lo[1]; b.b[5] = hi[1];
        push(b);
      };
      turned(ShapeBox(0, by0, bz0, 16, by0 + 8, bz0 + 1.6f));
      if (!wall) turned(ShapeBox(7.2f, 0, 7.2f, 8.8f, by0, 8.8f));
      return true;
    }
    if (def.render == Render::Cross) {
      // a plant is two crossed pictures (turned and a little off centre each): picked as wide and as tall as its picture shows
      int tile = def.faces[0];
      if (T.crop && !T.stageTiles.empty()) tile = T.stageTiles[std::min<int>(m & 15, (int)T.stageTiles.size() - 1)];
      else if ((T.dbl || T.altTile) && (m & 1) && T.upperTile >= 0) tile = T.upperTile;
      float tb[4];
      if (tileOpaqueBounds(tile, tb)) {
        const float hw = std::min(8.f, std::max(8 - tb[0], tb[2] - 8) * 0.92f + 1.f);
        push(ShapeBox(8 - hw, 16 - tb[3], 8 - hw, 8 + hw, 16 - tb[1], 8 + hw));
      } else push(ShapeBox(2, 0, 2, 14, 13, 14));
      return true;
    }
    if (def.render == Render::Torch) {
      if (m == 0) push(ShapeBox(6, 0, 6, 10, 10, 10));
      else { static const int rf[4] = {3, 1, 0, 2}; pushRot(ShapeBox(5, 3, 0, 11, 13, 6), m >= 1 && m <= 4 ? rf[m - 1] : 0); }
      return true;
    }
    if (T.pile) { push(ShapeBox(1, 0, 1, 15, 7, 15)); return true; }
    if (T.backpack) { push(ShapeBox(3, 0, 3, 13, 12, 13)); return true; }
  }
  return false;
}

// ---- chisel carving: a full block minus any of its 8 corners ----
// The high nibble of meta carries which of the 8 corner octants are carved away.
// Bit b = (hx<<2)|(hy<<1)|hz with hx/hz picking the +half along x/z, hy the upper half.
// Carve octant mask lives in meta bits 0..6 (a byte: bit (hx<<2)|(hy<<1)|hz per corner).
// Only full-solid NON-shape blocks ever carry it, and they never read those low bits as facing/shape
// states (all such readers are trait-gated), so the whole low 7 bits are free. WLOG stays bit 7.
static inline u8 carveNib(const ShapeNb& nb, int dx, int dy, int dz) {
  BlockId n = nb.id(dx, dy, dz);
  return fullSolid(n) ? nb.carve(dx, dy, dz) : 0;   // carve nibble comes from the dedicated carve channel now
}
// Face bits in ShapeBox.only follow FACES order: +x -x +y -y +z -z.
bool carveBoxes(std::vector<ShapeBox>& out, u8 carve, const ShapeNb& nb) {   // carve = octant mask from the dedicated carve byte
  out.clear();
  // own octant present unless its bit is carved
  auto own = [&](int x, int y, int z) { return !((carve >> ((x << 2) | (y << 1) | z)) & 1); };
  for (int m = 0; m < 8; m++) {
    // encode: bit = (hx<<2)|(hy<<1)|hz (the sub-block mask). Decode MUST match:
    int x = (m >> 2) & 1, y = (m >> 1) & 1, z = m & 1;
    if (!own(x, y, z)) continue;
    // every PRESENT octant always stands (its collision box and geometry exist);
    // only its faces get culled when the sub-block across each face plane is present.
    u8 only = 0;
    // A half-face is covered ONLY by a fullSolid neighbor whose touching corner is present:
    // any other neighbor (open space, carved-away touching corner, or a non-full-solid
    // shape) leaves our notch exposed. emitBox must not cull those faces against opaque
    // neighbors, so carveBoxes marks them and the carve path passes their mask to emitBox.
    // half-face toward a PRESENT sibling octant is interior (same block): don't draw it
    auto sib = [&](int sx, int sy, int sz) {
      int ox = x + sx, oy = y + sy, oz = z + sz;
      if (ox < 0 || ox > 1 || oy < 0 || oy > 1 || oz < 0 || oz > 1) return false;
      return !((carve >> ((ox << 2) | (oy << 1) | oz)) & 1);
    };
    auto covered = [&](int dx, int dy, int dz) -> bool {
      int ox = x + dx, oy = y + dy, oz = z + dz;
      // inside this block the next octant decides alone: present = an interior face, carved = the notch shows this face.
      // (Checking the neighbouring BLOCK here hid the notch's inner faces whenever a full block stood beside it.)
      if (ox >= 0 && ox <= 1 && oy >= 0 && oy <= 1 && oz >= 0 && oz <= 1) return sib(dx, dy, dz);
      if (!nb.fills(dx, dy, dz)) return false;   // (a chest on it is solid, but its model leaves this face in view)
      int hx = dx ? (dx > 0 ? 0 : 1) : x, hy = dy ? (dy > 0 ? 0 : 1) : y, hz = dz ? (dz > 0 ? 0 : 1) : z;
      return !((carveNib(nb, dx, dy, dz) >> ((hx << 2) | (hy << 1) | hz)) & 1);
    };
    if (!covered(1, 0, 0)) only |= 1;
    if (!covered(-1, 0, 0)) only |= 2;
    if (!covered(0, 1, 0)) only |= 4;
    if (!covered(0, -1, 0)) only |= 8;
    if (!covered(0, 0, 1)) only |= 16;
    if (!covered(0, 0, -1)) only |= 32;
    ShapeBox b(x * 8.f, y * 8.f, z * 8.f, x * 8 + 8.f, y * 8 + 8.f, z * 8 + 8.f);
    b.only = only;   // interior faces sit against our own present octants and are culled by emitBox
    out.push_back(b);
  }
  return true;
}

int sinkOffset(BlockId id, const ShapeNb& nb) {
  const Registry& R = reg();
  const int k = R.tShape[id];
  // a slab or stair on another slab stays in its own cell (two bottom slabs combine by meta, not by sinking)
  if (k == ShapeKind::Slab || k == ShapeKind::Stairs || k == ShapeKind::Carpet || k == ShapeKind::Layer || k == ShapeKind::Path)
    return 0;
  BlockId b = nb.id(0, -1, 0);
  if (u8 cv = nb.carve(0, -1, 0)) return R.tOpaque[b] && carveFaceDepth(cv, 0, 1, 0) == 8 ? -8 : 0;   // a chiseled bottom half
  return R.tShape[b] == ShapeKind::Slab && (nb.meta(0, -1, 0) & 7) == 0 ? -8 : 0;
}
void restShift(BlockId id, const ShapeNb& nb, int& ox, int& oy, int& oz) {
  ox = oz = 0;
  oy = sinkOffset(id, nb);
  const int k = reg().tShape[id];
  if (k == ShapeKind::Slab || k == ShapeKind::Stairs || k == ShapeKind::Carpet || k == ShapeKind::Layer || k == ShapeKind::Path)
    return;
  for (int f = 0; f < 4; f++) {
    if (!slabGap(nb.id(DIRX[f], 0, DIRZ[f]), nb.meta(DIRX[f], 0, DIRZ[f]), f, nb.carve(DIRX[f], 0, DIRZ[f]))) continue;
    ox += DIRX[f] * 8;
    oz += DIRZ[f] * 8;
  }
}
float torchSetBack(u8 m, const ShapeNb& nb) {
  if (m < 1 || m > 4) return 0;
  int wx = m == 1 ? 1 : m == 2 ? -1 : 0, wz = m == 3 ? 1 : m == 4 ? -1 : 0;
  static const int side[4] = {3, 1, 0, 2};
  const BlockId id = nb.id(-wx, 0, -wz);
  const u8 meta = nb.meta(-wx, 0, -wz);
  const u8 carve = nb.carve(-wx, 0, -wz);
  if (slabGap(id, meta, side[m - 1], carve)) return 0.5f;
  // a post stands in from the cell face. A rail only runs toward a neighbour, so the side you can
  // put a torch on is the post itself.
  const int sk = reg().tShape[id];
  if (sk == ShapeKind::Fence) return 6.f / 16.f;
  if (sk == ShapeKind::Wall) return 4.f / 16.f;
  if (sk == ShapeKind::Pane) return 7.f / 16.f;
  // a corner seat on a column whose near half is carved: the stone is half a block in
  if (u8 seat = nb.carve(0, 0, 0); seatMark(seat)) {
    const int o = seat & 7;
    const int hx = (o >> 2) & 1, hy = (o >> 1) & 1, hz = o & 1;
    auto bit = [](int x, int y, int z) { return 1 << ((x << 2) | (y << 1) | z); };
    int near = -1, far = -1;
    if (m == 1 && hx == 0) { near = bit(1, hy, hz); far = bit(0, hy, hz); }
    else if (m == 2 && hx == 1) { near = bit(0, hy, hz); far = bit(1, hy, hz); }
    else if (m == 3 && hz == 0) { near = bit(hx, hy, 1); far = bit(hx, hy, 0); }
    else if (m == 4 && hz == 1) { near = bit(hx, hy, 0); far = bit(hx, hy, 1); }
    if (near >= 0 && (carve & near) && !(carve & far)) return 0.5f;
  }
  return 0;
}

bool blockShapeBoxes(const World& w, int x, int y, int z, int purpose, std::vector<BoxF>& out) {
  out.clear();
  BlockId id = w.getBlock(x, y, z);
  u8 meta = w.getMeta(x, y, z);
  u8 carve = w.getCarve(x, y, z);
  WorldShapeNb nb(w, x, y, z);
  static thread_local std::vector<ShapeBox> boxes;
  if (!shapeBoxes(id, meta, nb, purpose, boxes)) return false;
  SeatShift sh = seatShiftOf(id, meta, carve, nb);
  int rx = 0, ry = 0, rz = 0;
  if (!sh.micro) restShift(id, nb, rx, ry, rz);
  float sink = sh.micro ? sh.y : (float)ry;
  vec3 off(sh.micro ? sh.x : (float)rx, 0, sh.micro ? sh.z : (float)rz);
  if (reg().tRender[id] == (u8)Render::Torch) {
    int m = meta & 7; float back = torchSetBack((u8)m, nb);
    if (m && back > 0) {
      const float px = back * 16.f;
      const vec3 step(m == 1 ? -px : m == 2 ? px : 0, 0, m == 3 ? -px : m == 4 ? px : 0);
      if (sh.micro) off += step; else off = step;
    }
  }
  bool stretch = sh.micro && sh.hang && sh.hy == 1;
  vec3 base(x, y, z);
  for (auto& b : boxes) {
    float y1 = b.b[4] + (stretch && b.b[4] >= 15.5f ? 8.f : 0.f);
    out.push_back({base + (vec3(b.b[0], b.b[1] + sink, b.b[2]) + off) / 16.f, base + (vec3(b.b[3], y1 + sink, b.b[5]) + off) / 16.f});
  }
  return true;
}

// ---------------------------------------------------------------- cloth (game/townlife.js clothBoxes)
void clothBoxes(BlockId id, u8 meta, std::vector<ShapeBox>& out) {
  out.clear();
  const BlockTraits& T = traits(id);
  auto tile = [](const char* n) { int t = reg().tile(n); return t < 0 ? 0 : t; };
  auto woolTex = [&](const std::string& key) {
    BlockId b = reg().blockId(key);
    if (!b) return tile("wool");
    const BlockDef& d = reg().block(b);
    return (int)d.faces[0];
  };
  int t = T.clothTex >= 0 ? T.clothTex : tile("wool");
  auto K = [](ShapeBox b, int side, int end, u8 kind, float lift = 0) { b.side = side; b.end = end; b.kind = kind; b.lift = lift; return b; };
  if (T.cloth == 1) {
    for (int i = 0; i < 8; i++) out.push_back(K(ShapeBox(7.6f, 5, 14.f - i * 2, 8.4f, 15, 16.f - i * 2), t, t, 1));
    out.push_back(K(ShapeBox(7.5f, 14.5f, 12, 8.5f, 15.2f, 16), t, t, 1));
  } else if (T.cloth == 2) {
    bool low = meta & 4;
    if (!low) out.push_back(K(ShapeBox(0, 14.5f, 7, 16, 16, 9), tile("spruce_log_side"), tile("spruce_log_top"), 0));
    float top = low ? 16.f : 14.5f, bot = low ? 3.f : 0.f; int n = 6; float h = (top - bot) / n;
    for (int i = 0; i < n; i++) out.push_back(K(ShapeBox(2, top - (i + 1) * h, 7.6f, 14, top - i * h, 8.4f), t, t, 2));
    if (low) { out.push_back(K(ShapeBox(3, 1.5f, 7.6f, 13, 3, 8.4f), t, t, 2)); out.push_back(K(ShapeBox(5, 0, 7.6f, 11, 1.5f, 8.4f), t, t, 2)); }
    if (meta & 8) for (size_t i = out.size() - (size_t)(n + (low ? 2 : 1)); i < out.size(); i++) { out[i].b[2] += 6.5f; out[i].b[5] += 6.5f; }   // on a wall: flat against it (behind = +z before the turn)
    else out.push_back(K(ShapeBox(7.5f, 0, 8.4f, 8.5f, 16, 9.4f), tile("spruce_log_side"), tile("spruce_log_top"), 0));   // standing: its pole, both halves (it had hung from a bar in the air)
  } else if (T.cloth == 3 || T.cloth == 4) {
    float sag = -((meta >> 2) & 15) * 0.5f;
    int rope = tile("rope");
    out.push_back(K(ShapeBox(0, 14, 7.8f, 16, 14.5f, 8.2f), rope, rope, 4, sag));
    if (T.cloth == 3) {
      static const char* PAL[8] = {"red_wool", "yellow_wool", "blue_wool", "wool", "green_wool", "orange_wool", "light_blue_wool", "magenta_wool"};
      for (int j = 0; j < 2; j++) {
        float x0 = 1.f + j * 8; int tex = woolTex(PAL[(j + ((meta >> 6) & 3) * 2) % 8]);
        out.push_back(K(ShapeBox(x0, 11.5f, 7.85f, x0 + 6, 14, 8.15f), tex, tex, 3, sag));
        out.push_back(K(ShapeBox(x0 + 1, 9.5f, 7.85f, x0 + 5, 11.5f, 8.15f), tex, tex, 3, sag));
        out.push_back(K(ShapeBox(x0 + 2, 7.5f, 7.85f, x0 + 4, 9.5f, 8.15f), tex, tex, 3, sag));
      }
    } else {
      static const char* A[4] = {"wool", "light_blue_wool", "yellow_wool", "pink_wool"};
      static const char* Bc[4] = {"light_blue_wool", "wool", "brown_wool", "wool"};
      int v = (meta >> 6) & 3, ta = woolTex(A[v]), tb = woolTex(Bc[v]);
      out.push_back(K(ShapeBox(2, 7, 7.85f, 8, 14, 8.15f), ta, ta, 3, sag));
      out.push_back(K(ShapeBox(1, 11.5f, 7.85f, 2, 14, 8.15f), ta, ta, 3, sag));
      out.push_back(K(ShapeBox(8, 11.5f, 7.85f, 9, 14, 8.15f), ta, ta, 3, sag));
      out.push_back(K(ShapeBox(10, 4, 7.85f, 15, 14, 8.15f), tb, tb, 3, sag));
    }
  } else if (T.cloth == 5) {
    int log = tile("spruce_log_side"), chain = tile("chain");
    out.push_back(K(ShapeBox(7.5f, 14.5f, 0, 8.5f, 16, 14), log, log, 0));
    out.push_back(K(ShapeBox(7.6f, 15.5f, 0, 8.4f, 16.5f, 2), log, log, 0));
    out.push_back(K(ShapeBox(7.75f, 11.5f, 3, 8.25f, 14.5f, 3.5f), chain, chain, 5));
    out.push_back(K(ShapeBox(7.75f, 11.5f, 12, 8.25f, 14.5f, 12.5f), chain, chain, 5));
    out.push_back(K(ShapeBox(7.4f, 3, 2, 8.6f, 11.5f, 14), tile("spruce_planks"), tile("spruce_planks"), 5));
    out.push_back(K(ShapeBox(7.2f, 4, 3.5f, 8.8f, 10.5f, 12.5f), tile("dark_oak_planks"), tile("dark_oak_planks"), 5));
  }
}

} // namespace dq
