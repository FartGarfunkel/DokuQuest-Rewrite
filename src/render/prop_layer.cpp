// render/prop_layer.cpp — the low-poly props drawn where their blocks stand (assets/prop_lowpoly.h): every block that names
// a prop ("lowpoly") near the camera is drawn as that prop's model, placed as the mesher places a model block
// (assets/prop_lowpoly.h propCellMatrix): turned as the block is (its back toward -z at meta 0, +x at 1, +z at 2, -x at 3),
// sunk onto a bottom slab under it, and set down where it was aimed with its own turn (and on a Smooth world its height and
// lean: world/placement.h), lit by the light in its cell. The blocks themselves draw nothing (world/shapes.cpp); their
// boxes stay for standing on and picking (placed the same way). Found by a light scan round the camera a few times a
// second; a block broken since is skipped at once. Clutter ("restsOn": a mug, a datapad, a toolbox) is drawn down onto
// the top of the prop under it (a crate's lid is lower than its cell's top), as it would lie there.
#include "render/item_layers.h"
#include "assets/item_models.h"
#include "assets/prop_lowpoly.h"
#include "client/app.h"
#include "world/placement.h"
#include "world/shapes.h"
#include "render/chest_layer.h"
#include "sim/chest_work.h"
#include "sim/fabricator.h"
#include "sim/refiner.h"
#include "assets/prop_data.h"
#include "sim/tool_bench.h"
#include "core/tool_parts.h"
#include "sim/player.h"
#include "sim/level.h"
#include "audio/audio.h"
#include <map>
#include <set>
#include <tuple>

namespace dq {
namespace {

constexpr int SCAN_R = 24, SCAN_EVERY = 20;

class PropLayer : public RenderLayer {
public:
  const char* name() const override { return "props"; }
  int order() const override { return 112; }
  bool anyRealm() const override { return true; }
  void drawOpaque(GameSession& s, const FrameCtx& f) override {
    if (!s.player) return;
    // the player's own view, or a portal's window (into this realm or another: its props round its camera, scanned apart)
    const bool own = f.portalDepth == 0 && f.cam.realm == s.player->realm;
    World& w = own ? s.world() : s.level->world(f.cam.realm);
    const Registry& R = reg();
    if (keys.empty()) {   // (a bed's head half, meta bit 4, may be its own prop: "lowpolyHead")
      keys.assign(R.blocks.size(), std::string()); headKeys.assign(R.blocks.size(), std::string()); radius.assign(R.blocks.size(), 0.9f);
      rests.assign(R.blocks.size(), 0); six.assign(R.blocks.size(), 0); benches.assign(R.blocks.size(), 0); solidProp.assign(R.blocks.size(), 0); tops.assign(R.blocks.size(), -1.f); openings.assign(R.blocks.size(), nullptr); refiners.assign(R.blocks.size(), nullptr);
      for (size_t i = 1; i < R.blocks.size(); i++) {
        const std::string p = R.blocks[i].str("lowpoly"), h = R.blocks[i].str("lowpolyHead");
        if (!p.empty()) {
          keys[i] = "prop:" + p; headKeys[i] = h.empty() ? keys[i] : "prop:" + h;
          vec3 lo, hi; propBounds(p, lo, hi); radius[i] = std::max(glm::length(lo), glm::length(hi)) + 0.2f;   // (a hull piece reaches past its cell)
          rests[i] = R.blocks[i].has("restsOn"); six[i] = R.blocks[i].has("facing6"); solidProp[i] = R.blocks[i].has("skinSolid");
          if (R.blocks[i].has("container") || p == "fabricator") openings[i] = propOpening(p);   // (a crate or a locker opens in the world; the fabricator prints)
          benches[i] = R.blocks[i].has("toolBench");
          if (R.blocks[i].has("refiner")) if (const DataProp* d = dataProp(p); d && d->spots) refiners[i] = d;   // (a refiner: its hoppers and tray drawn full: sim/refiner.h)
        }
      }
    }
    const ivec3 c = ivec3(glm::floor(own ? vec3(s.player->pos) : vec3(f.cam.pos)));
    auto scan = [&](std::vector<ivec3>& into) {
      into.clear();
      for (int x = c.x - SCAN_R; x <= c.x + SCAN_R; x++) for (int z = c.z - SCAN_R; z <= c.z + SCAN_R; z++) for (int y = c.y - SCAN_R; y <= c.y + SCAN_R; y++) {
        const BlockId b = w.getBlock(x, y, z);
        if (b < keys.size() && !keys[b].empty()) into.push_back(ivec3(x, y, z));
      }
    };
    if (own && frameNo++ % SCAN_EVERY == 0) scan(found);
    FarScan* far = nullptr;
    if (!own) {
      far = &farScans[f.cam.realm];
      if (far->n++ % SCAN_EVERY == 0 || far->at.x == INT32_MIN || glm::length(vec3(c) - vec3(far->at)) > 6) { far->at = c; scan(far->found); }
      far->used = f.time;
      for (auto it = farScans.begin(); it != farScans.end();) it = f.time - it->second.used > 5 ? farScans.erase(it) : std::next(it);
      far = &farScans[f.cam.realm];
    }
    const std::vector<ivec3>& list = own ? found : far->found;
    if (list.empty()) return;
    VoxelRenderer& VR = voxelRenderer();
    bool begun = false;
    for (const ivec3& p : list) {
      const BlockId b = w.getBlock(p.x, p.y, p.z);
      if (b >= keys.size() || keys[b].empty()) continue;
      const vec3 rel = f.cam.rel(glm::dvec3(p.x, p.y, p.z));
      if (!f.cam.frustum.sphere(rel + vec3(0.5f), radius[b])) continue;
      const u8 meta = propMeta(six[b], w.getMeta(p.x, p.y, p.z));   // (a six-way machine's front turned to its prop's)
      const VoxelModel& im = itemModel(R.tShape[b] == ShapeKind::Bed && (meta & 4) ? headKeys[b] : keys[b]);
      if (!im.ready()) continue;
      // its light: its own cell's; a piece bigger than its cell (a canopy bay, its anchor under glass open to the sky)
      // takes the light a little way into the room it faces, where you see it from
      u8 l = w.getLight(p.x, p.y, p.z);
      if (radius[b] > 1.5f) { static const int FX[4] = {0, -1, 0, 1}, FZ[4] = {1, 0, -1, 0}; const int t = meta & 3; l = w.getLight(p.x + 2 * FX[t], p.y + 1, p.z + 2 * FZ[t]); }
      else if (solidProp[b]) { static const int FX[4] = {0, -1, 0, 1}, FZ[4] = {1, 0, -1, 0}; const int t = meta & 3; l = w.getLight(p.x + FX[t], p.y, p.z + FZ[t]); }   // (filling its cell: the light in front of it)
      const VoxelLight L{(l >> 4) / 15.f, (l & 15) / 15.f};
      const WorldShapeNb nb(w, p.x, p.y, p.z);
      const float drop = rests[b] ? dropOnto(w.getBlock(p.x, p.y - 1, p.z)) : 0.f;   // (clutter: onto the top of what's under it)
      const mat4 m = glm::translate(mat4(1), rel + vec3(0, drop, 0)) * propCellMatrix(w.placeRec(p.x, p.y, p.z), sinkOffset(b, nb), meta);
      if (!begun) { VR.begin(f, f.cam.viewProj); begun = true; }
      // the fabricator (sim/fabricator.h): its body, its print head sweeping along the gantry while it prints (parked aside
      // when the part is done), and the part itself on the bed, growing up from it layer by layer
      if (openings[b] && openings[b]->printer) {
        const VoxelModel& base = itemModel(keys[b] + "@base");
        const VoxelModel& head = itemModel(keys[b] + "@part0");
        if (base.ready() && head.ready()) {
          const FabState fs = s.level ? fabState(*s.level, w, p) : FabState();
          const float dx = fs.printing ? 0.2f * std::sin((float)f.time * 4.1f) : fs.ready ? -0.3f : 0.f;
          VR.draw(base.gl, m * base.matrix(), L);
          VR.draw(head.gl, m * glm::translate(mat4(1), vec3(dx, fs.printing ? 0.01f * std::sin((float)f.time * 9.f) : 0.f, 0)) * head.matrix(), L);
          if (!fs.out.empty()) {
            const VoxelModel& part = itemModel(fs.out);
            if (part.ready()) {
              const float grow = fs.ready ? 1.f : std::max(0.06f, fs.progress), sc = 0.3f;
              const mat4 pm = m * glm::translate(mat4(1), vec3(0.02f, 0.09f, 0.03f)) * glm::scale(mat4(1), vec3(sc, sc * grow, sc)) * glm::translate(mat4(1), vec3(0, 0.5f, 0));
              VR.draw(part.gl, pm * part.matrix(), L);
            }
          }
          continue;
        }
      }
      // the upgrade bench (sim/tool_bench.h): what's laid on it lies flat on its mat, its top up
      if (benches[b]) {
        const ItemStack on = benchItem(w, p);
        if (!on.empty()) {
          std::string k = partToolModelKey(on); if (k.empty()) k = on.id;
          const VoxelModel& tm = itemModel(k);
          if (tm.ready()) {
            if (!begun) { VR.begin(f, f.cam.viewProj); begun = true; }
            const mat4 lay = m * glm::translate(mat4(1), vec3(0.02f, 0.395f, 0.04f)) * glm::rotate(mat4(1), -PI / 2, vec3(1, 0, 0)) * glm::rotate(mat4(1), PI / 4, vec3(0, 0, 1)) * glm::scale(mat4(1), vec3(0.62f));
            VR.draw(tm.gl, lay * tm.matrix(), L);
          }
        }
      }
      // a container standing open (or swinging): its body and its lid or doors, each turned on its hinge
      if (own && openings[b] && !openings[b]->printer) {   // (seen through a window: shut)
        auto it = opened.find({p.x, p.y, p.z});
        if (it != opened.end() && it->second.t > 0.001f) {
          const VoxelModel& base = itemModel(keys[b] + "@base");
          bool parts = base.ready();
          for (int k = 0; k < openings[b]->parts && parts; k++) parts = itemModel(keys[b] + "@part" + std::to_string(k)).ready();
          if (parts) {
            const float e = it->second.t * it->second.t * (3 - 2 * it->second.t);
            VR.draw(base.gl, m * base.matrix(), L);
            const mat4 turn = glm::rotate(mat4(1), it->second.side * PI / 2, vec3(0, 1, 0));   // (a lid hinged on the edge away from its opener)
            for (int k = 0; k < openings[b]->parts; k++) {   // (a lid about its own back edge, as it was cut)
              const VoxelModel& pm = itemModel(keys[b] + "@part" + std::to_string(k));
              VR.draw(pm.gl, m * turn * propPartMatrix(*openings[b], k, e, pm.frame.toModel(pm.gl.lo).z) * glm::inverse(turn) * pm.matrix(), L);
            }
            continue;
          }
        }
      }
      // a refiner (sim/refiner.h): what's in its hoppers lies in them (turning slowly while it works), its output on its tray
      if (refiners[b] && s.level) {
        const RefinerView rv = refinerView(*s.level, w, p);
        const DataProp& dp = *refiners[b];
        auto pile = [&](const ItemStack& st, vec3 at, float spin) {
          if (st.empty()) return;
          const VoxelModel& it = itemModel(st.id);
          if (!it.ready()) return;
          const int copies = std::min(3, 1 + st.n / 16);
          for (int k = 0; k < copies; k++) {
            const mat4 pm = m * glm::translate(mat4(1), at + vec3(0.03f * k, 0.035f * k, -0.02f * k)) * glm::rotate(mat4(1), spin + k * 0.9f, vec3(0, 1, 0)) * glm::scale(mat4(1), vec3(0.24f));
            VR.draw(it.gl, pm * it.matrix(), L);
          }
        };
        for (size_t k = 0; k < rv.in.size() && k < dp.spotsIn.size(); k++) pile(rv.in[k], dp.spotsIn[k], rv.running ? (float)f.time * 0.8f : 0.3f * k);
        pile(rv.out, dp.spotOut, 0.4f);
      }
      VR.draw(im.gl, m * im.matrix(), L);
    }
    if (begun) VR.end();
  }
  // which containers stand open: yours (its screen open: the tablet's page of it, render/chest_layer.h chestScreenWants)
  // and the others' (Player::stationKind 21 at it); each swings to open in a third of a second, with its sound
  void update(GameSession& s, double dt) override {
    if (!s.player || openings.empty()) return;
    World& w = s.world();
    std::set<std::tuple<int, int, int>> want, byHand;
    bool mine = false; ivec3 mineAt{0};
    for (const ivec3& p : found) {
      const BlockId b = w.getBlock(p.x, p.y, p.z);
      if (b >= openings.size() || !openings[b] || openings[b]->printer) continue;
      if (chestScreenWants(p)) { want.insert({p.x, p.y, p.z}); if (!mine) { mine = true; mineAt = p; } continue; }
      // its lid or doors opened by hand where it stands (sim/chest_work.h: kept in its meta, so the others see it too; its
      // sound made where it stands by whoever opened it)
      if (chestLidOpen(w, p)) { want.insert({p.x, p.y, p.z}); byHand.insert({p.x, p.y, p.z}); continue; }
      for (auto& e : s.level->entities()) if (e && e.get() != s.player && !e->removed && e->isPlayer() && e->realm == s.player->realm) {
        const Player& o = *static_cast<const Player*>(e.get());
        if (o.stationKind == 21 && glm::distance(o.workAt, vec3(p) + vec3(0.5f, 0.9f, 0.5f)) < 0.6f) want.insert({p.x, p.y, p.z});
      }
    }
    // yours, to the others: you at that crate (no reach: the tablet is up in both hands)
    Player& me = *s.player;
    if (mine) { me.stationKind = 21; me.workAt = vec3(mineAt) + vec3(0.5f, 0.9f, 0.5f); }
    else if (me.stationKind == 21) me.stationKind = -1;
    for (const auto& k : want) if (!opened.count(k)) opened[k] = Swing{};
    for (auto it = opened.begin(); it != opened.end();) {
      const bool on = want.count(it->first) > 0;
      if (on) it->second.hand = byHand.count(it->first) > 0;
      {   // which edge its lid lifts on: its record's (opened by hand: the same for everyone), else away from you (a screen's)
        const ivec3 q(std::get<0>(it->first), std::get<1>(it->first), std::get<2>(it->first));
        if (openings[w.getBlock(q.x, q.y, q.z)] && openings[w.getBlock(q.x, q.y, q.z)]->doors) it->second.side = 0;
        else if (on && it->second.hand) it->second.side = chestLidSide(w, q);
        else if (on && it->second.t <= 0.001f) it->second.side = chestLidSideFrom(w, q, vec3(s.player->pos));
      }
      const ivec3 p(std::get<0>(it->first), std::get<1>(it->first), std::get<2>(it->first));
      if (on != it->second.wasOn && s.app.audio && !it->second.hand) {
        const bool doors = openings[w.getBlock(p.x, p.y, p.z)] && openings[w.getBlock(p.x, p.y, p.z)]->doors;
        s.app.audio->playAt(on ? (doors ? "door_open" : "chest") : (doors ? "door_close" : "chest_close"), vec3(p) + vec3(0.5f), 12, 0.7f, doors ? 1.3f : 1.1f);
        it->second.wasOn = on;
      }
      it->second.t = std::clamp(it->second.t + (on ? 3.2f : -2.6f) * (float)dt, 0.f, 1.f);
      if (!on && it->second.t <= 0) it = opened.erase(it); else ++it;
    }
  }
  PropLayer() { live() = this; }
  ~PropLayer() override { if (live() == this) live() = nullptr; }
  static PropLayer*& live() { static PropLayer* p = nullptr; return p; }
  float openAt(ivec3 p) const { auto it = opened.find({p.x, p.y, p.z}); return it == opened.end() ? 0.f : it->second.t; }
  int sideAt(ivec3 p) const { auto it = opened.find({p.x, p.y, p.z}); return it == opened.end() ? 0 : it->second.side; }
private:
  struct Swing { float t = 0; bool wasOn = false, hand = false; int side = 0; };   // (hand: opened by hand, its sound the sim's)
  std::map<std::tuple<int, int, int>, Swing> opened;   // containers open or swinging
  std::vector<const PropOpening*> openings;            // per block: how it opens (null: it doesn't)
  std::vector<const DataProp*> refiners;               // per block: a refiner's data prop (its hoppers' and tray's spots), null: not one
  // how far a thing resting on a block is drawn down: onto its prop's top (the highest point of its model), else none
  float dropOnto(BlockId below) {
    if (below >= keys.size() || keys[below].empty()) return 0.f;
    if (tops[below] < 0) {
      const VoxelModel& im = itemModel(keys[below]);
      if (!im.ready()) return 0.f;
      const float top = im.frame.toModel(im.gl.hi).y;   // (its vertices' box: the CPU mesh is gone once it's up)
      tops[below] = std::clamp(top + 0.5f, 0.f, 1.f);   // (over its cell's floor)
    }
    return tops[below] - 1.f;
  }
  std::vector<u8> rests;     // drawn resting on the prop under it
  std::vector<u8> benches;   // an upgrade bench: what's laid on it drawn on its mat
  std::vector<u8> six;       // a six-way machine (its meta its front's way)
  std::vector<u8> solidProp; // fills its cell, light-tight (its light read in front of it)
  std::vector<float> tops;   // each prop's top over its cell's floor (-1: not measured yet)
  std::vector<std::string> keys, headKeys;
  std::vector<float> radius;   // each prop's reach round its cell's middle (for the view's test)
  std::vector<ivec3> found;
  u64 frameNo = 0;
  struct FarScan { std::vector<ivec3> found; ivec3 at{INT32_MIN}; u64 n = 0; double used = 0; };
  std::map<int, FarScan> farScans;   // the props seen through portal windows, by realm (round the window's camera)
};

}  // namespace

float propOpenNow(ivec3 pos) { return PropLayer::live() ? PropLayer::live()->openAt(pos) : 0.f; }
int propLidSideNow(ivec3 pos) { return PropLayer::live() ? PropLayer::live()->sideAt(pos) : 0; }
void registerPropLayer() { registerRenderLayer([](GameSession&) { return std::make_shared<PropLayer>(); }); }

} // namespace dq
