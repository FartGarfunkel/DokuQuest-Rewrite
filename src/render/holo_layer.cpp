// render/holo_layer.cpp — the ship kit's holograms (tools/port/ship_kit.py): a holo panel's sheet hangs a little off the
// wall above its projector (bright line art, corner brackets, a faint grid, a ship's outline, a scan band sweeping down
// every two seconds; filled in scanlines so it reads as light you can see through), and the star table's orrery turns
// above its projector (the system's orbits as rings of light, the sun and its worlds going round, a beam from the table).
// Drawn with the content kit (assets/shaders/content.glsl, a cutout pass: the see-through fill is every other row).
// The blocks are found by a light scan round the camera a few times a second, as render/ship_screens_layer.cpp does.
#include "render/item_layers.h"
#include "render/content_draw.h"
#include "ui/world_screens.h"
#include "client/app.h"

namespace dq {
namespace {

constexpr int PW = 64, PH = 48, FRAMES = 8, DOT = 8;
constexpr int SCAN_R = 16, SCAN_EVERY = 15;

void put(std::vector<u8>& px, int w, int x, int y, u32 rgb) {
  if (x < 0 || y < 0 || x >= w || (size_t)((y * w + x) * 4) >= px.size()) return;
  u8* d = &px[((size_t)y * w + x) * 4]; d[0] = rgb >> 16 & 255; d[1] = rgb >> 8 & 255; d[2] = rgb & 255; d[3] = 255;
}
void line(std::vector<u8>& px, int w, int x0, int y0, int x1, int y1, u32 rgb) {
  const int n = std::max(std::abs(x1 - x0), std::abs(y1 - y0));
  for (int i = 0; i <= n; i++) put(px, w, x0 + (x1 - x0) * i / std::max(1, n), y0 + (y1 - y0) * i / std::max(1, n), rgb);
}

// one frame of the panel's sheet: the scan band at row `band`
std::vector<u8> paintSheet(int band) {
  std::vector<u8> px((size_t)PW * PH * 4, 0);
  const u32 FILL = 0x0B2A44, GRID = 0x1E5A80, LINE = 0x4FC3FF, HI = 0xBFEAFF;
  for (int y = 1; y < PH - 1; y += 2) for (int x = 1; x < PW - 1; x++) put(px, PW, x, y, FILL);   // the see-through fill
  for (int x = 8; x < PW; x += 8) for (int y = 2; y < PH - 2; y += 2) put(px, PW, x, y, GRID);
  for (int y = 8; y < PH; y += 8) for (int x = 2; x < PW - 2; x += 2) put(px, PW, x, y, GRID);
  for (int i = 0; i < 6; i++) {   // corner brackets
    put(px, PW, i, 0, HI); put(px, PW, 0, i, HI); put(px, PW, PW - 1 - i, 0, HI); put(px, PW, PW - 1, i, HI);
    put(px, PW, i, PH - 1, HI); put(px, PW, 0, PH - 1 - i, HI); put(px, PW, PW - 1 - i, PH - 1, HI); put(px, PW, PW - 1, PH - 1 - i, HI);
  }
  // a ship's outline, nose to the right: hull, canopy, wing, the drive
  const int P[][2] = {{10, 26}, {16, 20}, {38, 18}, {50, 22}, {54, 26}, {50, 30}, {38, 32}, {16, 32}, {10, 26}};
  for (int i = 0; i + 1 < 9; i++) line(px, PW, P[i][0], P[i][1], P[i + 1][0], P[i + 1][1], LINE);
  line(px, PW, 38, 18, 44, 22, LINE); line(px, PW, 44, 22, 50, 22, LINE);
  line(px, PW, 22, 32, 30, 42, LINE); line(px, PW, 30, 42, 36, 42, LINE); line(px, PW, 36, 42, 34, 32, LINE);
  line(px, PW, 6, 24, 10, 24, HI); line(px, PW, 6, 28, 10, 28, HI);
  for (int i = 0; i < 5; i++) { line(px, PW, 4, 4 + i * 2, 4 + 4 + (i * 7) % 12, 4 + i * 2, i == 0 ? HI : LINE); }   // readout bars
  for (int x = 1; x < PW - 1; x++) { put(px, PW, x, band, HI); if (band + 1 < PH - 1) put(px, PW, x, band + 1, LINE); }
  return px;
}

std::vector<u8> paintDot(u32 core, u32 rim) {
  std::vector<u8> px((size_t)DOT * DOT * 4, 0);
  for (int y = 0; y < DOT; y++) for (int x = 0; x < DOT; x++) {
    const float r = std::hypot(x - 3.5f, y - 3.5f);
    if (r < 2.2f) put(px, DOT, x, y, core); else if (r < 3.6f) put(px, DOT, x, y, rim);
  }
  return px;
}

class HoloLayer : public RenderLayer {
public:
  const char* name() const override { return "holograms"; }
  int order() const override { return 115; }
  void drawOpaque(GameSession& s, const FrameCtx& f) override {
    if (!s.player) return;
    World& w = s.world();
    const Registry& R = reg();
    if (kinds.empty()) {
      kinds.assign(R.blocks.size(), 0);
      for (size_t i = 1; i < R.blocks.size(); i++) { const std::string k = R.blocks[i].str("holo"); kinds[i] = k == "panel" ? 1 : k == "globe" ? 2 : 0; }
    }
    if (frameNo++ % SCAN_EVERY == 0) {
      found.clear();
      const ivec3 c = ivec3(glm::floor(vec3(s.player->pos)));
      for (int x = c.x - SCAN_R; x <= c.x + SCAN_R; x++) for (int z = c.z - SCAN_R; z <= c.z + SCAN_R; z++) for (int y = c.y - SCAN_R; y <= c.y + SCAN_R; y++) {
        const BlockId b = w.getBlock(x, y, z);
        if (b < kinds.size() && kinds[b]) found.push_back({ivec3(x, y, z), kinds[b]});
      }
    }
    if (found.empty()) return;
    if (!sheet[0]) {
      for (int i = 0; i < FRAMES; i++) { auto px = paintSheet(1 + i * (PH - 3) / FRAMES); sheet[i] = makeTexRGBA(PW, PH, px.data(), true, false); }
      const u32 C[5][2] = {{0xFFE2B0, 0xFF8A1F}, {0x8FD6FF, 0x2FA8FF}, {0x9CF5B4, 0x3BE36B}, {0xFF7A6E, 0xFF3B30}, {0xE0D0FF, 0x9A7AFF}};
      for (int i = 0; i < 5; i++) { auto px = paintDot(C[i][0], C[i][1]); dot[i] = makeTexRGBA(DOT, DOT, px.data(), true, false); }
    }
    ContentDraw& cd = contentDraw();
    bool begun = false;
    auto begin = [&] { if (!begun) begun = cd.begin(f, f.cam.viewProj); return begun; };
    // a model's front (its back against the wall it was turned to: tools/port/ship_kit_models.py)
    static const float ANG[4] = {0.f, -PI * 0.5f, PI, PI * 0.5f};
    const float t = (float)f.time;
    for (auto& [p, k] : found) {
      const BlockId b = w.getBlock(p.x, p.y, p.z);
      if (b >= kinds.size() || kinds[b] != k) continue;
      const vec3 rel = f.cam.rel(glm::dvec3(p.x, p.y, p.z));
      if (!f.cam.frustum.sphere(rel + vec3(0.5f, 1.f, 0.5f), 1.5f)) continue;
      if (!begin()) return;
      if (k == 1 && worldScreenCovers(p, 0)) continue;   // (shown live with its apps: ui/world_screens.h)
      if (k == 1) {
        const int meta = w.getMeta(p.x, p.y, p.z) & 3;
        const vec3 n(std::sin(ANG[meta]), 0, std::cos(ANG[meta]));
        mat4 m = glm::translate(mat4(1), rel + vec3(0.5f, 0.58f, 0.5f) - n * 0.375f);
        m = glm::rotate(m, ANG[meta], vec3(0, 1, 0));
        m = glm::scale(m, vec3(0.86f, 0.86f * PH / PW, 1));
        cd.picture(sheet[(int)(t * FRAMES / 2.f) % FRAMES], m, vec4(0, 0, 1, 1), vec4(1), vec2(1, 1), false);
      } else {
        const vec3 c = rel + vec3(0.5f, 1.25f, 0.5f);
        // the beam up from the projector, and the orbits as rings of light (each a little tilted, as a real system's are)
        cd.lines({rel + vec3(0.5f, 0.57f, 0.5f), c}, vec4(0.31f, 0.76f, 1.f, 1), vec2(1, 1));
        static const float RAD[4] = {0.18f, 0.28f, 0.38f, 0.47f}, SPD[4] = {1.1f, 0.7f, 0.45f, 0.3f}, TILT[4] = {0.05f, -0.08f, 0.1f, -0.04f};
        for (int i = 0; i < 4; i++) {
          std::vector<vec3> ring;
          for (int a = 0; a <= 40; a++) { const float th = a * TAU / 40; ring.push_back(c + vec3(std::cos(th) * RAD[i], std::sin(th) * RAD[i] * TILT[i], std::sin(th) * RAD[i])); }
          cd.lines(ring, vec4(0.12f, 0.45f, 0.65f, 1), vec2(1, 1));
        }
        // the sun and the worlds, as dots that face you
        const vec3 toCam = -c; const float yaw = std::atan2(toCam.x, toCam.z);
        auto dotAt = [&](vec3 q, int col, float size) {
          mat4 m = glm::translate(mat4(1), q); m = glm::rotate(m, yaw, vec3(0, 1, 0)); m = glm::scale(m, vec3(size));
          cd.picture(dot[col], m, vec4(0, 0, 1, 1), vec4(1), vec2(1, 1), false);
        };
        dotAt(c, 0, 0.12f);
        for (int i = 0; i < 4; i++) {
          const float th = t * SPD[i] + i * 1.7f;
          dotAt(c + vec3(std::cos(th) * RAD[i], std::sin(th) * RAD[i] * TILT[i], std::sin(th) * RAD[i]), 1 + i, 0.06f);
        }
      }
    }
    if (begun) cd.end();
  }
private:
  std::vector<u8> kinds;
  std::vector<std::pair<ivec3, u8>> found;
  GLuint sheet[FRAMES] = {}, dot[5] = {};
  u64 frameNo = 0;
};

}  // namespace

void registerHoloLayer() { registerRenderLayer([](GameSession&) { return std::make_shared<HoloLayer>(); }); }

} // namespace dq
