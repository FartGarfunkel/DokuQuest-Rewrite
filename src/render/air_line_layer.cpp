// render/air_line_layer.cpp — the air line drawn (sim/air_lines.h): a thin cord from each linked tether post back to the one
// it takes its air from (or the oxygenator's outlet, or the ship's beam-down point), sagging between them; a cord from the
// node a player is on to the clip at their belt (every player on the line: your own in first person too, as your real
// body); each post's lamp lit steady blue while it carries air and blinking slowly red when its line is cut; and at the
// ship's beam-down point the motes of its beam rising, where its cord comes down. The cord's colours are the Base pack's (its
// grey wool for the sheath, its blue wool for the stripe wound round it); small voxel models, lit like the world.
#include "client/session.h"
#include "render/item_layers.h"
#include "render/frame.h"
#include "render/particles.h"
#include "assets/voxel.h"
#include "assets/voxel_paint.h"
#include "assets/item_build.h"
#include "assets/tileset.h"
#include "assets/prop_lowpoly.h"
#include "sim/air_lines.h"
#include "sim/suit.h"
#include "sim/player.h"
#include "core/registry.h"
#include "world/world.h"
#include "world/shapes.h"
#include "world/land.h"
#include <cmath>

namespace dq {

namespace {

constexpr float V = 1.f / 32.f;

struct Models { VoxelMeshGL cord, blue, red; bool built = false; };

// a pack picture's average colour, and its darkest and lightest (null tiles: the fallback)
struct Swatch { u32 mid, dark, light; };
Swatch swatch(const TileSet* ts, const char* tile, u32 fb) {
  Swatch s{fb, voxShade(fb, 0.75f), voxShade(fb, 1.15f)};
  if (!ts) return s;
  auto it = ts->index.find(tile);
  if (it == ts->index.end()) return s;
  long r = 0, g = 0, b = 0; int n = 0; float lo = 1e9f, hi = -1;
  for (int y = 0; y < ts->size; y++) for (int x = 0; x < ts->size; x++) {
    const u32 c = tileVoxel(*ts, it->second, x, y);
    if ((c >> 24) < 128) continue;
    const int R = c & 255, G = (c >> 8) & 255, B = (c >> 16) & 255;
    r += R; g += G; b += B; n++;
    const float l = R * 0.3f + G * 0.59f + B * 0.11f;
    if (l < lo) { lo = l; s.dark = voxRGBA(R, G, B); }
    if (l > hi) { hi = l; s.light = voxRGBA(R, G, B); }
  }
  if (n) s.mid = voxRGBA((int)(r / n), (int)(g / n), (int)(b / n));
  return s;
}

Models& models() {
  static Models M;
  if (M.built) return M;
  auto tsp = itemTilesSnapshot();
  if (!tsp) return M;   // (the tiles not made yet: next frame)
  M.built = true;
  const TileSet* ts = tsp.get();
  auto up = [](VoxelMeshGL& gl, const VoxelGrid& g) { VoxelMeshData d; buildVoxelMesh(g, d); gl.upload(d); };
  const Swatch sheath = swatch(ts, "light_gray_wool", voxRGBA(160, 160, 164)), stripe = swatch(ts, "light_blue_wool", voxRGBA(70, 140, 210));
  {   // the cord's length: a two-voxel sheath, a blue stripe wound round it
    VoxelGrid g({2, 8, 2});
    for (int y = 0; y < 8; y++) for (int z = 0; z < 2; z++) for (int x = 0; x < 2; x++) {
      const int k = (x + z * 2 + 3) % 4;   // round the cord
      g.set(x, y, z, (y + k * 2) % 8 == 0 ? stripe.mid : (x + z) % 2 ? sheath.mid : voxShade(sheath.mid, 1.08f));
    }
    up(M.cord, g);
  }
  auto glow = [&](VoxelMeshGL& gl, u32 c) {   // a post's lamp, lit: inside its glass
    VoxelGrid g({3, 4, 3});
    for (int y = 0; y < 4; y++) for (int z = 0; z < 3; z++) for (int x = 0; x < 3; x++) if (!((x == 0 || x == 2) && (z == 0 || z == 2))) g.set(x, y, z, (c & 0xFFFFFFu) | (u32)VOXEL_GLOW << 24);
    up(gl, g);
  };
  glow(M.blue, voxRGBA(143, 214, 255)); glow(M.red, voxRGBA(255, 70, 56));
  return M;
}

// a frame along `dir` (its y), the rest square to it
mat4 along(vec3 at, vec3 dir, float roll) {
  const vec3 y = glm::normalize(dir);
  vec3 x = std::fabs(y.y) > 0.95f ? vec3(1, 0, 0) : glm::normalize(glm::cross(y, vec3(0, 1, 0)));
  vec3 z = glm::cross(x, y);
  if (roll) { const vec3 x2 = x * std::cos(roll) + z * std::sin(roll); z = glm::cross(x2, y); x = x2; }
  mat4 m(1); m[0] = vec4(x, 0); m[1] = vec4(y, 0); m[2] = vec4(z, 0); m[3] = vec4(at, 1);
  return m;
}

// where a node's cord ties on, and a post's lamp, as its prop is drawn there (its turn, sink and a Smooth world's set-down)
vec3 propPoint(const World& w, ivec3 c, vec3 model) {
  const BlockId b = w.getBlock(c.x, c.y, c.z);
  const WorldShapeNb nb(w, c.x, c.y, c.z);
  const mat4 m = propCellMatrix(w.placeRec(c.x, c.y, c.z), sinkOffset(b, nb), propMeta(reg().block(b).has("facing6"), w.getMeta(c.x, c.y, c.z)));
  return vec3(c) + vec3(m * vec4(model, 1));
}
// the ground's top in a column, looked for from y0 down a few cells: a Smooth world's land surface where its distance
// crosses zero between two cells, else a solid block's top (-1e9: none near)
float groundAtCol(const World& w, int x, int z, int y0);
// ...under p, smoothed between the four columns round it (their middles), so a cord over the land doesn't step at each cell
float groundUnder(const World& w, vec3 p) {
  const float fx = p.x - 0.5f, fz = p.z - 0.5f;
  const int x0 = ifloor(fx), z0 = ifloor(fz), y0 = ifloor(p.y) + 2;
  const float tx = fx - x0, tz = fz - z0;
  float h[4], best = -1e9f;
  for (int i = 0; i < 4; i++) { h[i] = groundAtCol(w, x0 + (i & 1), z0 + (i >> 1), y0); best = std::max(best, h[i]); }
  if (best < -1e8f) return best;
  for (float& v : h) if (v < -1e8f) v = best;   // (a column with nothing near: as its neighbours)
  return (h[0] * (1 - tx) + h[1] * tx) * (1 - tz) + (h[2] * (1 - tx) + h[3] * tx) * tz;
}
float groundAtCol(const World& w, int x, int z, int y0) {
  for (int y = y0; y >= y0 - 5; y--) {
    if (w.smooth) {
      const i8 d = w.getDens(x, y, z);
      if (landInside(d)) {
        const float d0 = landDecode(d), d1 = std::max(0.01f, landDecode(w.getDens(x, y + 1, z)));
        return y + 0.5f + std::clamp(-d0 / (d1 - d0), 0.f, 1.f);
      }
    }
    const BlockId b = w.getBlock(x, y, z);
    if (b != AIR && reg().tSolid[b]) return (float)(y + 1);
  }
  return -1e9f;
}

vec3 tieOf(const World& w, const AirNode& n) {
  if (n.kind == AirKind::Ship) return n.at - vec3(0, 0.92f, 0);              // (where the ship's beam meets the ground)
  if (n.kind == AirKind::Oxygenator) return propPoint(w, n.cell, vec3(0, 0.47f, 0.02f));   // (its outlet)
  return propPoint(w, n.cell, vec3(0, 0.08f, 0));                            // (a post: its collar, where the cord is wound)
}

class AirLineLayer : public RenderLayer {
public:
  const char* name() const override { return "air_lines"; }
  int order() const override { return 123; }
  void drawOpaque(GameSession& s, const FrameCtx& f) override {
    if (!s.level || !s.player) return;
    Level& lv = *s.level;
    const int realm = s.player->realm;
    if (realmAir(realm) == PlaceAir::Breathable) return;   // (home: no air line)
    const AirNet& N = airNet(lv, realm);
    if (N.nodes.empty()) return;
    Models& M = models();
    if (!M.built) return;
    World& w = s.world();
    VoxelRenderer& VR = voxelRenderer();
    bool begun = false;
    auto light = [&](vec3 p) {   // (its cell's light, or the one over it where the cord lies in the land's top cell)
      const u8 a = w.getLight(ifloor(p.x), ifloor(p.y), ifloor(p.z)), b = w.getLight(ifloor(p.x), ifloor(p.y) + 1, ifloor(p.z));
      return VoxelLight{std::max(a >> 4, b >> 4) / 15.f, std::max(a & 15, b & 15) / 15.f};
    };
    auto near = [&](vec3 p, float r) { const vec3 rp = f.cam.rel(glm::dvec3(p)); return glm::dot(rp, rp) < 112.f * 112.f && f.cam.frustum.sphere(rp, r); };
    // a cord from a to b, its sag
    auto cord = [&](vec3 a, vec3 b, float sag) {
      const float len = glm::distance(a, b);
      if (len < 0.05f || !near((a + b) * 0.5f, len * 0.5f + 1.f)) return;
      if (!begun) { VR.begin(f, f.cam.viewProj); begun = true; }
      // (where the land rises between its ends, the cord lies over it: never through a hill)
      auto P = [&](float t) { vec3 p = a + (b - a) * t - vec3(0, sag * 4 * t * (1 - t), 0); if (t > 0.001f && t < 0.999f) p.y = std::max(p.y, groundUnder(w, p) + 0.05f); return p; };
      const int n = std::clamp((int)std::ceil(len / (8 * V)), 2, 400);
      for (int i = 0; i < n; i++) {
        const vec3 p0 = P((float)i / n), p1 = P((float)(i + 1) / n), m = (p0 + p1) * 0.5f;
        const float k = glm::distance(p0, p1) / (8 * V);
        VR.draw(M.cord, along(f.cam.rel(glm::dvec3(m)), p1 - p0, i * 0.5f) * glm::scale(mat4(1), vec3(V, V * k, V)) * glm::translate(mat4(1), vec3(-1, -4, -1)), light(m));
      }
    };
    // the posts' cords back up the line, and their lamps
    const bool blink = std::fmod(f.time, 1.6) < 0.5;
    bool motes = false;
    for (const AirNode& n : N.nodes) {
      if (n.kind == AirKind::Post) {
        const vec3 lamp = propPoint(w, n.cell, vec3(0, 0.37f, 0));
        if (near(lamp, 0.5f) && (n.live || blink)) {
          if (!begun) { VR.begin(f, f.cam.viewProj); begun = true; }
          VR.draw(n.live ? M.blue : M.red, glm::translate(mat4(1), f.cam.rel(glm::dvec3(lamp))) * glm::scale(mat4(1), vec3(V)) * glm::translate(mat4(1), vec3(-1.5f, -2, -1.5f)), VoxelLight{1, 1});
        }
        if (n.live && n.from >= 0) {
          const vec3 a = tieOf(w, n), b = tieOf(w, N.nodes[n.from]);
          cord(a, b, 0.08f + glm::distance(a, b) * 0.035f);
        }
      } else if (n.kind == AirKind::Ship && near(n.at, 3.f) && f.time >= moteAt) {   // the ship's beam where it reaches the ground:
        // its motes rising, as the teleporter's beam shows (sim/ship.cpp beamFx), a few a second
        const vec3 foot = n.at - vec3(0, 1, 0);
        const float r = (float)std::fmod(f.time * 7.31, 1.0), q = (float)std::fmod(f.time * 3.17, 1.0);
        particles().spawn("end_mote", foot + vec3((r - 0.5f) * 0.4f, 0.2f + q * 2.2f, (q - 0.5f) * 0.4f), 1);
        motes = true;
      }
    }
    // every player on the line: a cord from its node to their belt
    for (auto& e : lv.entities()) {
      auto* p = dynamic_cast<Player*>(e.get());
      if (!p || p->removed || p->dead || p->realm != realm || !(p->airFlags & AIR_LINE)) continue;
      const Tether T = tetherOf(lv, *p);
      if (!T.on()) continue;
      const vec3 a = tieOf(w, N.nodes[T.node]), b = beltOf(*p);
      cord(a, b, 0.1f + glm::distance(a, b) * 0.03f);
    }
    if (motes) moteAt = f.time + 0.18;
    if (begun) VR.end();
  }
private:
  double moteAt = 0;
};
}

void registerAirLineLayer() { static bool done = false; if (done) return; done = true; registerRenderLayer([](GameSession&) { return std::make_shared<AirLineLayer>(); }); }

} // namespace dq
