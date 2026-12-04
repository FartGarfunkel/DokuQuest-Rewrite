// render/world_renderer.h — draws one realm's loaded sections: meshing on workers, uploading within
// a time budget, frustum culling, opaque / cutout / translucent passes.
// Every section's vertices live in ONE big vertex buffer (a free-list arena). Modern path (GL 4.3+):
// each pass is a single glMultiDrawElementsIndirect with per-draw section origins as an instanced
// attribute. Legacy path (GL 3.3): one glDrawElementsBaseVertex per visible section.
#pragma once
#include "render/frame.h"
#include "render/mesher.h"
#include <unordered_set>
#include <map>
#include <mutex>

namespace dq {

struct TileSet;

class WorldRenderer {
public:
  WorldRenderer() = default;
  ~WorldRenderer();
  bool init(const Settings& s, const TileTextures& tex);
  void setWorld(World* w);
  World* world() const { return w; }
  void update(const Camera& cam, ThreadPool& pool, double budgetMs);   // light flush, schedule meshing, upload
  void drawOpaque(const FrameCtx& f);
  void drawCutout(const FrameCtx& f);
  void drawTranslucent(const FrameCtx& f);
  // loose meshes (render/moving_layer.cpp: a moving piece; render/felled_layer.cpp: a felled tree): meshed once like a
  // section, drawn with a model matrix that takes its section-local vertices to camera-relative space; 0 = none.
  // tipped: the matrix tips it off the block axes (a tree falling), so it keeps the shade it was meshed with
  u32 looseBuild(const MeshInput& in);
  void looseFree(u32 id);
  void drawLoose(const FrameCtx& f, int pass, u32 id, const mat4& model, bool tipped = false);
  void reloadShaders();
  void remeshAll();
  void setTiles(const TileSet& ts);          // the plant builder's copy of the tiles (+ remesh)
  // a shader pack's gbuffers need one texel per tile, so greedy merging (a quad that spans tiles) stays off while a pack is on
  void setPackGeometry(bool on);
  // the frame's visible sections, with whatever program is already bound (the pack's gbuffers_terrain)
  void drawSections(const FrameCtx& f, int pass);
  // every meshed section of this band within radius of the camera, frustum and cave cull ignored (sun shadows)
  void drawShadowSections(const FrameCtx& f, int pass, float radius, vec3 centre = vec3(0), bool aroundCentre = false);
  // the built-in sun shadows (render/world_fx.cpp): the land within radius into the bound shadow map, with the terrain shader
  // seen from the sun (its uShadowPass: only the alpha test)
  void drawShadowMap(const FrameCtx& f, const mat4& lightVP, vec3 centre, float radius, bool cutout);
  GLuint blockAtlas() const { return atlasTex; }
  int atlasGrid() const { return atlasGridN; }
  int atlasTileSize() const { return atlasTile; }
  GLuint climateTexture() const { return climateTex; }
  GLuint tintTexture() const { return tintLut; }
  void setTileTextures(const TileTextures& t) { tex = t; }
  // clip plane for portal views (render only what lies beyond the portal plane), all zero => off
  vec4 clipPlane{0};
  // same-realm portal windows into another land: the far ends to keep meshed (portal_view.cpp)
  std::vector<vec3> keepNear;
  // portal views draw the same sections from another camera in between the main passes: keep the main list
  void pushView() { viewStack.push_back({drawnSections, std::move(visible)}); visible.clear(); }
  void popView() { if (viewStack.empty()) return; drawnSections = viewStack.back().first; visible = std::move(viewStack.back().second); viewStack.pop_back(); }

  // what meshing found, for other systems (particles: waterfall splashes, drips, emitters)
  void forEachFx(const std::function<void(const SectionKey&, const MeshFx&)>& fn) const;
  std::vector<ivec3> waterfallBases(const vec3& near, float radius) const;

  // stats
  int drawnSections = 0, totalSections = 0, pendingJobs = 0;
  size_t arenaBytes = 0, usedBytes = 0;
  size_t freeBlocks() const { return freeList.size(); }
  // the terrain's memory budget (Options > Terrain memory; 0 = none): past it, the sections farthest out are let go and
  // the ring is drawn by the far land instead (render/distant.cpp), the meshed radius pulled in a chunk at a time; it
  // reaches back out as memory frees up
  size_t budgetBytes = 0;
  float budgetR = 1e9f;   // blocks from the camera that are meshed (1e9 = all that's loaded)
  double meshMsAvg = 0; int meshCount = 0; double uploadMs = 0;
  bool timing = false; double gpuMs = 0;     // GL timer query around the terrain passes (stats mode)
  MesherOptions mopt;
  int microVoxels = 1;
  float microDist = 48;
  int plantDetail = 1;                       // 0 off, 1 near (PLANT_DETAIL_R), 2 all
  static constexpr float PLANT_DETAIL_R = 36;   // (was 44: 3D plants are most of the terrain memory where they grow thick)

private:
  struct Loose { GLuint vao = 0, vbo = 0; u32 nq[3] = {0, 0, 0}; };
  std::map<u32, Loose> loose; u32 looseNext = 1;
  void bindPass(const FrameCtx& f, int pass);
  // a Smooth world's land surface for a section: its own buffer of triangles (render/land_mesh.h), freed with the section
  struct LandBuf { GLuint vao = 0, vbo = 0; u32 n = 0, cap = 0; LandBuf() = default; LandBuf(const LandBuf&) = delete; ~LandBuf(); };
  struct SecMesh { u32 base = 0, cap = 0; u32 nq[3] = {0, 0, 0}; vec3 origin{0}; MeshFx fx; bool detail = true; LandBuf land; };
  void uploadLand(SecMesh& m, const std::vector<LandVertex>& v);
  void drawLand(const FrameCtx& f, bool shadow = false);
  void drawLandShadow(const FrameCtx& f, const mat4& lightVP, vec3 centre, float radius);   // a Smooth world's land into the sun's shadow map
  Shader landShader;
  bool landMatsDirty = true;   // the blocks' pictures changed: the land shader's table is made again (render/land_materials.h)
  struct Result { SectionKey k; MeshOutput out; u32 gen = 0; };
  u32 generation = 0;   // bumped by setWorld: results from the world before are dropped
  struct Shared { std::mutex mx; std::vector<Result> done; };
  void submit(const SectionKey& k, ThreadPool& pool, float pri, bool detail);
  void upload(Result& r);
  void drawPass(const FrameCtx& f, int pass);
  void emitSections(const FrameCtx& f, int pass, GLint originLoc);
  void rebuildAtlas(const TileSet& ts);
  bool wantDetail(const SectionKey& k, const vec3& cam) const;
  // arena (units: vertices)
  u32 alloc(u32 n);
  void release(u32 base, u32 n);
  void grow(u32 need);
  World* w = nullptr;
  std::unordered_map<SectionKey, std::unique_ptr<SecMesh>, SectionKeyHash> meshes;
  // cave culling: each meshed section's face-to-face visibility (sections not here count as open), and the sections a
  // walk from the camera through open faces can reach this frame
  std::unordered_map<SectionKey, u16, SectionKeyHash> secVis;
  // (the reached sections are a flat grid round the camera's section, not a hash set: walking 40 sections out into a
  // set cost 11 ms a frame on an i5-6300U)
  std::vector<u8> reachGrid; SectionKey reachAt{}; int reachR = 0; bool reachAll = false; size_t reachN = 0;
  int reachFace = -1;   // (a round planet: the camera's face; the walk keeps to it, every other face's sections pass)
  bool reached(const SectionKey& k) const {
    if (reachAll) return true;
    if (reachFace >= 0 && CubeSphere::faceOfX(k.cx * 16) != reachFace) return true;
    const int W = 2 * reachR + 1, dx = k.cx - reachAt.cx + reachR, dz = k.cz - reachAt.cz + reachR;
    if (dx < 0 || dz < 0 || dx >= W || dz >= W || k.sy < 0 || k.sy >= SECS) return false;
    return reachGrid[((size_t)dz * W + dx) * SECS + k.sy] != 0;
  }
  void caveWalk(const FrameCtx& f, int band);
  std::unordered_set<SectionKey, SectionKeyHash> inFlight, again, parked;   // parked: another land's sections, meshed when needed
  std::unordered_set<SectionKey, SectionKeyHash> dirtyQ;   // changed sections waiting to be meshed (a time budget a frame)
  double parkT = 0;
  double lastUpdateAt = 0;   // (update: the real time since the last one, for the half-second and quarter-second chores)
  bool wanted(const SectionKey& k) const;
  std::shared_ptr<Shared> shared = std::make_shared<Shared>();
  Shader shader;
  TileTextures tex;
  std::vector<std::pair<float, SecMesh*>> visible;
  std::vector<std::pair<int, std::vector<std::pair<float, SecMesh*>>>> viewStack;
  // the arena: pages of up to PAGE_V vertices, each its own buffer (one buffer past 4 GB fails on Mesa: width is 32-bit).
  // A vertex address is page * PAGE_V + offset; a free block never crosses a page.
  static inline u32 PAGE_V = 1u << 25;       // 32M vertices = 640 MB (DQ_ARENA_PAGE_MB to test small pages)
  struct Page { GLuint vao = 0, vbo = 0; u32 cap = 0; };
  std::vector<Page> pages;
  GLuint ibo = 0, instVbo = 0, cmdBuf = 0;
  void setupVao(Page& pg);
  void addFree(u32 base, u32 n);
  std::map<u32, u32> freeList;               // base -> count
  u32 maxQuads = 0;
  vec3 camPos{0};
  double detailT = 0;
  GLuint tq[2] = {0, 0}; int tqi = 0; bool tqActive = false, tqUsed[2] = {false, false};
  // the tint the vertices no longer carry (mesher.h): each land's climate per column, 1024 x 1024 wrapping round the
  // camera (RG8 temperature/humidity, a layer per land), and the colour for a climate (256 x 256 by temperature and
  // humidity: grass, foliage, water; the resource pack's colormaps when it has them)
  GLuint climateTex = 0, tintLut = 0;
  GLuint atlasTex = 0;
  int atlasGridN = 1, atlasTile = 32;
  bool packGeom = false;
  std::vector<i64> climateOwner;              // which chunk each 16 x 16 slot holds, per land
  u32 lutSig = 0, lutSeen = 0; double lutCheckT = -10;
  void climateFor(int dim, int cx, int cz);
  void buildTintLut();
};

void registerTerrainLayers();   // client start-up: the terrain RenderLayer (terrain_fx.cpp) and the "showcase" world type

} // namespace dq
