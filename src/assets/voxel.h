// assets/voxel.h — voxel grids and their meshes, shared by items, dropped items, the first-person arm
// and (later) creatures and characters. A grid holds one RGBA colour per voxel; the mesher turns it
// into greedy-merged quads with per-voxel colours and baked ambient occlusion (no textures), and the
// voxel shader (assets/shaders/voxel.glsl) lights them like the world.
//
//   VoxelGrid g({16, 32, 8});  g.set(x, y, z, rgba(200, 40, 40));
//   VoxelMeshData md; buildVoxelMesh(g, md);          // any thread
//   VoxelMeshGL gm; gm.upload(md);                     // GL thread
//   voxelRenderer().begin(&frame, frame.cam.viewProj); voxelRenderer().draw(gm, modelMatrix, light);
//
// The model matrix maps GRID units (one unit = one voxel, origin at the grid's corner) to render
// space; VoxelFrame::matrix() gives the grid -> model-space part.
#pragma once
#include "common/common.h"
#include <memory>

namespace dq {

class Mesh;
class Shader;
struct FrameCtx;

constexpr u8 VOXEL_SOLID = 255;     // alpha of an ordinary voxel
constexpr u8 VOXEL_GLOW = 254;      // alpha of a voxel that glows (unlit: lava, flames, gems' light)
constexpr u8 VOXEL_GLASS = 253;     // glass: drawn see-through after the rest (VoxelRenderer::draw), hides nothing behind it
constexpr u8 VOXEL_LIQUID = 252;    // a liquid in a vessel (a potion's): its surface sloshes as it's carried (voxel.glsl)
inline u32 voxRGBA(int r, int g, int b, u8 a = VOXEL_SOLID) { return (u32)clampv(r, 0, 255) | (u32)clampv(g, 0, 255) << 8 | (u32)clampv(b, 0, 255) << 16 | (u32)a << 24; }
inline u32 voxShade(u32 c, float k) {   // brighten/darken keeping alpha
  if (!c) return 0;
  return voxRGBA((int)((c & 255) * k + 0.5f), (int)(((c >> 8) & 255) * k + 0.5f), (int)(((c >> 16) & 255) * k + 0.5f), (u8)(c >> 24));
}

struct VoxelGrid {
  ivec3 size{0};
  std::vector<u32> c;      // x fastest, then y, then z; 0 = empty
  VoxelGrid() = default;
  explicit VoxelGrid(ivec3 s) { resize(s); }
  void resize(ivec3 s) { size = s; c.assign((size_t)s.x * s.y * s.z, 0); }
  bool in(int x, int y, int z) const { return (unsigned)x < (unsigned)size.x && (unsigned)y < (unsigned)size.y && (unsigned)z < (unsigned)size.z; }
  size_t idx(int x, int y, int z) const { return ((size_t)z * size.y + y) * size.x + x; }
  u32 at(int x, int y, int z) const { return in(x, y, z) ? c[idx(x, y, z)] : 0; }
  bool solid(int x, int y, int z) const { return at(x, y, z) != 0; }
  void set(int x, int y, int z, u32 col) { if (in(x, y, z)) c[idx(x, y, z)] = col; }
  bool bounds(ivec3& lo, ivec3& hi) const;   // inclusive-exclusive box of the solid voxels; false if empty
  size_t count() const;
};

// where a grid sits in model space: voxel (i, j, k) covers origin + [i, i+1) * voxel (per axis)
struct VoxelFrame {
  vec3 origin{0};
  float voxel = 1.f / 32.f;
  mat4 matrix() const;       // grid units -> model space
  vec3 toModel(vec3 g) const { return origin + g * voxel; }
};

// one vertex of a voxel quad: 12 bytes. Positions in grid units (0..65535).
struct VoxelVertex { u16 x, y, z; u8 nao; u8 pad; u32 rgba; };   // nao = face (0..5: +x -x +y -y +z -z) | ao << 3 (0 dark .. 3 open)
// A picture a mesh's flat planes are painted with (a character's skin), sampled texel for texel. A vertex whose face is
// 6 carries a place in it instead of a colour: rgba = u | v << 12, in 1/32 texel (voxelUV / voxelPackUV).
constexpr u8 VOXEL_FACE_TEX = 6;
struct VoxelTexture {
  int w = 0, h = 0;
  std::vector<u8> px;                 // w * h * 4; alpha under 128 is a hole
  u32 gl = 0;                         // made on the first upload
  ~VoxelTexture();
  const u8* at(int x, int y) const { return px.data() + ((size_t)clampv(y, 0, h - 1) * w + clampv(x, 0, w - 1)) * 4; }
};
inline u32 voxelPackUV(vec2 uv) {
  const u32 U = (u32)clampv((int)(uv.x * 32 + 0.5f), 0, 4095), V = (u32)clampv((int)(uv.y * 32 + 0.5f), 0, 4095);
  return U | V << 12 | 0xFF000000u;
}
inline vec2 voxelUV(u32 rgba) { return vec2((float)(rgba & 4095), (float)((rgba >> 12) & 4095)) / 32.f; }
struct VoxelMeshData {
  std::vector<VoxelVertex> verts;     // 4 per quad, counter-clockwise from outside
  std::shared_ptr<VoxelTexture> tex;  // what its face-6 planes are painted with
  float glintScale = 1;               // its grid units to the voxel models' (1/32 block): the glint's stripes stay as wide (a low-poly item's finer grid)
  size_t quads() const { return verts.size() / 4; }
};
// greedy-merge the exposed faces of the solid voxels (thread-safe, no GL). By default a face takes its
// voxel's colour; faceColor (optional) picks the colour per face instead — then voxel values may be
// material ids (e.g. "box n of a block model"). A faceColor of 0 leaves that face out.
using VoxelFaceColor = std::function<u32(int x, int y, int z, int face, u32 voxel)>;
void buildVoxelMesh(const VoxelGrid& g, VoxelMeshData& out, const VoxelFaceColor* faceColor = nullptr);

// a mesh on the GPU
struct VoxelMeshGL {
  VoxelMeshGL();
  ~VoxelMeshGL();
  VoxelMeshGL(const VoxelMeshGL&) = delete; VoxelMeshGL& operator=(const VoxelMeshGL&) = delete;
  void upload(const VoxelMeshData& d);
  void release();
  bool ready() const { return quads > 0; }
  size_t quads = 0;
  bool glass = false;              // has glass faces (drawn in a second, blended pass)
  bool flat = false;               // has low-poly planes (a face past the six): drawn with the game's own shader under a pack that doesn't know them
  std::shared_ptr<VoxelTexture> tex;   // the picture its textured planes take (null: none)
  vec4 liquidXZ{0}; vec2 liquidY{0};   // the liquid's box in grid units (x0, x1, z0, z1; y0, y1); y1 == y0: none
  float glintScale = 1;                // VoxelMeshData::glintScale
  vec3 lo{0}, hi{0};                   // its vertices' box (grid units): what it covers, for an outline round what's drawn
  std::unique_ptr<Mesh> mesh;
};

// the shared voxel/entity shader
struct VoxelLight { float sky = 1, block = 0; };
class VoxelRenderer {
public:
  bool init();               // lazily called by begin()
  // world pass: lighting, fog and time from the frame; viewProj maps render space (camera-relative)
  void begin(const FrameCtx& f, const mat4& viewProj, bool fog = true);
  // neutral pass (icons, previews): fixed bright light, no fog
  void beginNeutral(const mat4& viewProj, vec3 lightDir = vec3(0.35f, 0.9f, 0.55f));
  // model: grid units -> render space. tint.a > 0 mixes the colour toward tint.rgb (hurt flash).
  void draw(const VoxelMeshGL& m, const mat4& model, VoxelLight light = {}, vec4 tint = vec4(0), float glint = 0);
  void end();
  Shader* shader() { return sh.get(); }
  // how far a carried vessel's liquid leans (x, z of its surface's slope, about +-0.35): the hand layer sets it for what's
  // in your hand and puts it back to 0 (render/item_layers.cpp); a gentle idle wobble is added in the shader
  vec2 slosh{0};
  vec4 clip{0, 0, 0, -1};   // draw only where dot(clip.xyz, p) + clip.w <= 0 (render space; the default cuts nothing)
  // 1: each vertex carries its own light in its pad byte (sky << 4 | block) in place of the draw's (render/skin_layer.cpp,
  // whose meshes span many cells); the layer that sets it puts it back to 0
  float vertexLight = 0;
private:
  std::unique_ptr<Shader> sh;
  std::unique_ptr<Shader> own;   // the game's own voxel.glsl, for meshes with planes when a shader pack's doesn't know them
  std::string ownFor = "?";      // the pack `own` was decided for
  Shader* cur = nullptr;         // the one in use since begin
  void ownCheck();
  bool tried = false;
  bool noteWorld = false;
  bool noteHand = false;
  bool handSuppress = false;
  double time = 0;
};
VoxelRenderer& voxelRenderer();

} // namespace dq
