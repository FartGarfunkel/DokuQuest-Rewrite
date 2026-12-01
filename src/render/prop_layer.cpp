// render/prop_layer.cpp — the low-poly props drawn where their blocks stand (assets/prop_lowpoly.h): every block that names
// a prop ("lowpoly") near the camera is drawn as that prop's model, placed as the mesher places a model block
// (assets/prop_lowpoly.h propCellMatrix): turned as the block is (its back toward -z at meta 0, +x at 1, +z at 2, -x at 3),
// sunk onto a bottom slab under it, and set down where it was aimed with its own turn (and on a Smooth world its height and
// lean: world/placement.h), lit by the light in its cell. The blocks themselves draw nothing (world/shapes.cpp); their
// boxes stay for standing on and picking (placed the same way). Found by a light scan round the camera a few times a
// second; a block broken since is skipped at once.
#include "render/item_layers.h"
#include "assets/item_models.h"
#include "assets/prop_lowpoly.h"
#include "client/app.h"
#include "world/placement.h"
#include "world/shapes.h"

namespace dq {
namespace {

constexpr int SCAN_R = 24, SCAN_EVERY = 20;

class PropLayer : public RenderLayer {
public:
  const char* name() const override { return "props"; }
  int order() const override { return 112; }
  void drawOpaque(GameSession& s, const FrameCtx& f) override {
    if (!s.player) return;
    World& w = s.world();
    const Registry& R = reg();
    if (keys.empty()) {   // (a bed's head half, meta bit 4, may be its own prop: "lowpolyHead")
      keys.assign(R.blocks.size(), std::string()); headKeys.assign(R.blocks.size(), std::string()); radius.assign(R.blocks.size(), 0.9f);
      for (size_t i = 1; i < R.blocks.size(); i++) {
        const std::string p = R.blocks[i].str("lowpoly"), h = R.blocks[i].str("lowpolyHead");
        if (!p.empty()) {
          keys[i] = "prop:" + p; headKeys[i] = h.empty() ? keys[i] : "prop:" + h;
          vec3 lo, hi; propBounds(p, lo, hi); radius[i] = std::max(glm::length(lo), glm::length(hi)) + 0.2f;   // (a hull piece reaches past its cell)
        }
      }
    }
    if (frameNo++ % SCAN_EVERY == 0) {
      found.clear();
      const ivec3 c = ivec3(glm::floor(vec3(s.player->pos)));
      for (int x = c.x - SCAN_R; x <= c.x + SCAN_R; x++) for (int z = c.z - SCAN_R; z <= c.z + SCAN_R; z++) for (int y = c.y - SCAN_R; y <= c.y + SCAN_R; y++) {
        const BlockId b = w.getBlock(x, y, z);
        if (b < keys.size() && !keys[b].empty()) found.push_back(ivec3(x, y, z));
      }
    }
    if (found.empty()) return;
    VoxelRenderer& VR = voxelRenderer();
    bool begun = false;
    for (const ivec3& p : found) {
      const BlockId b = w.getBlock(p.x, p.y, p.z);
      if (b >= keys.size() || keys[b].empty()) continue;
      const vec3 rel = f.cam.rel(glm::dvec3(p.x, p.y, p.z));
      if (!f.cam.frustum.sphere(rel + vec3(0.5f), radius[b])) continue;
      const u8 meta = w.getMeta(p.x, p.y, p.z);
      const VoxelModel& im = itemModel(R.tShape[b] == ShapeKind::Bed && (meta & 4) ? headKeys[b] : keys[b]);
      if (!im.ready()) continue;
      // its light: its own cell's; a piece bigger than its cell (a canopy bay, its anchor under glass open to the sky)
      // takes the light a little way into the room it faces, where you see it from
      u8 l = w.getLight(p.x, p.y, p.z);
      if (radius[b] > 1.5f) { static const int FX[4] = {0, -1, 0, 1}, FZ[4] = {1, 0, -1, 0}; const int t = meta & 3; l = w.getLight(p.x + 2 * FX[t], p.y + 1, p.z + 2 * FZ[t]); }
      const VoxelLight L{(l >> 4) / 15.f, (l & 15) / 15.f};
      const WorldShapeNb nb(w, p.x, p.y, p.z);
      const mat4 m = glm::translate(mat4(1), rel) * propCellMatrix(w.placeRec(p.x, p.y, p.z), sinkOffset(b, nb), meta);
      if (!begun) { VR.begin(f, f.cam.viewProj); begun = true; }
      VR.draw(im.gl, m * im.matrix(), L);
    }
    if (begun) VR.end();
  }
private:
  std::vector<std::string> keys, headKeys;
  std::vector<float> radius;   // each prop's reach round its cell's middle (for the view's test)
  std::vector<ivec3> found;
  u64 frameNo = 0;
};

}  // namespace

void registerPropLayer() { registerRenderLayer([](GameSession&) { return std::make_shared<PropLayer>(); }); }

} // namespace dq
