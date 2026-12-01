// render/skin_layer.cpp — the rooms' low-poly skin drawn (render/skin_mesh.h): round the camera, every frame block's face
// that looks into a room gets its panelling. Built on the main thread when the world changes (World::editSerial) or the
// camera has moved on, from a scan of the cells round it; quads grouped by the light in the cell each face looks into
// (one mesh per light, drawn with it, so a lamp's corner is bright and a dark one dark), glowing parts unlit. What counts
// as open air to the skin: air, and anything that doesn't fill its cell (a fitting, a lamp, a low-poly prop).
#include "render/item_layers.h"
#include "render/skin_mesh.h"
#include "assets/char_lowpoly.h"
#include "client/app.h"
#include <map>

namespace dq {
namespace {

constexpr int R_SKIN = 20;            // cells round the camera
constexpr float GRID = 1.f / 256.f;   // the meshes' grid (a vertex's place, in blocks)

class SkinLayer : public RenderLayer {
public:
  const char* name() const override { return "room skin"; }
  int order() const override { return 111; }
  void drawOpaque(GameSession& s, const FrameCtx& f) override {
    if (!s.player) return;
    World& w = s.world();
    const Registry& R = reg();
    if (kinds.empty()) {
      kinds.assign(R.blocks.size(), (i8)SKIN_OTHER);
      for (size_t i = 0; i < R.blocks.size(); i++) {
        const BlockDef& b = R.blocks[i];
        const std::string k = b.str("skin");
        if (k == "wall") kinds[i] = SKIN_WALL; else if (k == "window") kinds[i] = SKIN_WINDOW;
        else if (i == AIR || !b.solid || b.has("lowpoly") || (b.render != Render::Cube && b.render != Render::Cutout) || R.tShape[(BlockId)i]) kinds[i] = SKIN_AIR;
        if (!k.empty()) anySkin = true;
      }
    }
    if (!anySkin) return;
    const ivec3 cam = ivec3(glm::floor(vec3(s.player->pos)));
    if (w.editSerial != serial || &w != world || glm::any(glm::greaterThan(glm::abs(cam - centre), ivec3(6)))) rebuild(w, cam);
    if (meshes.empty()) return;
    const vec3 rel = f.cam.rel(glm::dvec3(origin));
    const mat4 m = glm::scale(glm::translate(mat4(1), rel), vec3(GRID));
    VoxelRenderer& VR = voxelRenderer();
    VR.begin(f, f.cam.viewProj);
    for (auto& [l, mg] : meshes) if (mg->ready()) VR.draw(*mg, m, VoxelLight{(l >> 4) / 15.f, (l & 15) / 15.f});
    VR.end();
  }
private:
  std::vector<i8> kinds;
  bool anySkin = false;
  u64 serial = ~0ull;
  const World* world = nullptr;
  ivec3 centre{1 << 30}, origin{0};
  std::map<u8, std::unique_ptr<VoxelMeshGL>> meshes;

  void rebuild(World& w, ivec3 cam) {
    serial = w.editSerial; world = &w; centre = cam;
    meshes.clear();
    const ivec3 lo = cam - ivec3(R_SKIN), hi = cam + ivec3(R_SKIN);
    origin = lo - ivec3(1);
    auto skinAt = [&](ivec3 c) -> int { if (!inWorldY(c.y)) return SKIN_AIR; const BlockId b = w.getBlock(c.x, c.y, c.z); return b < kinds.size() ? kinds[b] : SKIN_OTHER; };
    bool any = false;
    for (int x = lo.x; x <= hi.x && !any; x++) for (int y = lo.y; y <= hi.y && !any; y++) for (int z = lo.z; z <= hi.z; z++) { const int k = skinAt({x, y, z}); if (k == SKIN_WALL || k == SKIN_WINDOW) { any = true; break; } }
    if (!any) return;
    std::vector<SkinQuad> Q;
    buildSkin(skinAt, lo, hi, Q);
    std::map<u8, VoxelMeshData> parts;
    for (const SkinQuad& q : Q) {
      // the light of the cell the face looks into: a hair out along its face
      const vec3 mid = (q.p[0] + q.p[1] + q.p[2] + q.p[3]) * 0.25f, n = glm::normalize(glm::cross(q.p[1] - q.p[0], q.p[2] - q.p[0]));
      const ivec3 a = ivec3(glm::floor(mid + n * 0.2f));
      const u8 l = inWorldY(a.y) ? w.getLight(a.x, a.y, a.z) : (u8)0xF0;
      VoxelMeshData& md = parts[l];
      for (int k = 0; k < 4; k++) {
        const vec3 g = (q.p[k] - vec3(origin)) / GRID;
        VoxelVertex v;
        v.x = (u16)std::clamp((int)std::lround(g.x), 0, 65535); v.y = (u16)std::clamp((int)std::lround(g.y), 0, 65535); v.z = (u16)std::clamp((int)std::lround(g.z), 0, 65535);
        v.pad = 0; v.nao = (u8)(VOXEL_FACE_FLAT | 3 << 3);
        v.rgba = (q.rgba & 0xFFFFFFu) | (q.glow ? (u32)VOXEL_GLOW << 24 : 0xFF000000u);
        md.verts.push_back(v);
      }
    }
    for (auto& [l, md] : parts) { auto g = std::make_unique<VoxelMeshGL>(); g->upload(md); meshes[l] = std::move(g); }
  }
};

}  // namespace

void registerSkinLayer() { registerRenderLayer([](GameSession&) { return std::make_shared<SkinLayer>(); }); }

} // namespace dq
