// render/monitor_layer.cpp — the ship computers' monitors (sim/shipcomp.h): the picture a computer shows, in the monitor
// block's entity ("scr": 384 cell words; "font" and "pal" when the program maps its own; "border"), painted 128 x 96 dots
// with its border round it and drawn glowing on the screen of the block's front face. Cells marked to blink blink twice
// a second. Switched off, the block's own dark screen shows. A monitor drawn as a low-poly prop (the tube set: assets/
// prop_computers.cpp) takes the picture on its prop's screen (assets/prop_lowpoly.h propScreens, kind 5).
#include "render/item_layers.h"
#include "render/be_scan.h"
#include "render/content_draw.h"
#include "sim/shipcomp_font.h"
#include "client/app.h"
#include "assets/prop_lowpoly.h"
#include "ui/world_screens.h"
#include "world/placement.h"
#include "world/shapes.h"
#include <map>

namespace dq {
namespace {

const u16 PALETTE[16] = {0x000, 0x00a, 0x0a0, 0x0aa, 0xa00, 0xa0a, 0xa50, 0xaaa, 0x555, 0x55f, 0x5f5, 0x5ff, 0xf55, 0xf5f, 0xff5, 0xfff};
constexpr int B = 4, W = 128 + 2 * B, H = 96 + 2 * B;

struct MonTex { GLuint tex = 0; std::string key; u64 frame = 0; };

std::vector<u8> paintScreen(const json& e, bool blinkOn) {
  std::vector<u8> px((size_t)W * H * 4, 255);
  u16 pal[16]; for (int i = 0; i < 16; i++) pal[i] = PALETTE[i];
  if (e.contains("pal") && e["pal"].is_array()) for (int i = 0; i < 16 && i < (int)e["pal"].size(); i++) pal[i] = (u16)e["pal"][i].get<int>();
  u16 font[256]; for (int i = 0; i < 256; i++) font[i] = SHIPCOMP_FONT[i];
  if (e.contains("font") && e["font"].is_array()) for (int i = 0; i < 256 && i < (int)e["font"].size(); i++) font[i] = (u16)e["font"][i].get<int>();
  auto put = [&](int x, int y, u16 c) { u8* d = &px[((size_t)y * W + x) * 4]; d[0] = (u8)(((c >> 8) & 15) * 17); d[1] = (u8)(((c >> 4) & 15) * 17); d[2] = (u8)((c & 15) * 17); d[3] = 255; };
  const u16 border = pal[e.value("border", 0) & 15];
  for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) put(x, y, border);
  const json& scr = e.value("scr", json::array());
  for (int cy = 0; cy < 12; cy++) for (int cx = 0; cx < 32; cx++) {
    const int i = cy * 32 + cx;
    const u16 w = i < (int)scr.size() && scr[i].is_number() ? (u16)scr[i].get<int>() : 0;
    const int ch = w & 0x7f, bg = (w >> 8) & 15, fg = (w >> 12) & 15;
    const bool show = !(w & 0x80) || blinkOn;
    const u16 c0 = font[ch * 2], c1 = font[ch * 2 + 1];
    const u8 cols[4] = {(u8)(c0 >> 8), (u8)(c0 & 255), (u8)(c1 >> 8), (u8)(c1 & 255)};
    for (int x = 0; x < 4; x++) for (int y = 0; y < 8; y++) put(B + cx * 4 + x, B + cy * 8 + y, show && (cols[x] >> y & 1) ? pal[fg] : pal[bg]);
  }
  return px;
}

class MonitorLayer : public RenderLayer {
public:
  const char* name() const override { return "monitors"; }
  int order() const override { return 113; }
  void drawOpaque(GameSession& s, const FrameCtx& f) override {
    if (!s.player) return;
    World& w = s.world();
    frameNo++;
    ContentDraw& cd = contentDraw();
    bool begun = false;
    const bool blinkOn = std::fmod(f.time, 1.0) < 0.5;
    struct Pic { GLuint tex; mat4 m; };
    std::vector<Pic> pics;
    forBlockEntities(w, f, 48.f, [&](const Chunk&, json& e, int x, int y, int z) {
      if (e.value("type", "") != "monitor" || !e.value("on", false)) return;
      const BlockId mb = w.getBlock(x, y, z);
      const BlockDef& md = reg().block(mb);
      if (!md.has("monitor")) return;
      if (worldScreenCovers(ivec3(x, y, z), -1)) return;   // (shown live with its apps: ui/world_screens.h)
      const vec3 rel = f.cam.rel(glm::dvec3(x, y, z));
      if (!f.cam.frustum.sphere(rel + vec3(0.5f), 1.f)) return;
      const int meta = w.getMeta(x, y, z) & 3;
      static const float ANG[4] = {0.f, PI * 0.5f, PI, -PI * 0.5f};   // (the front: +z, +x, -z, -x: render/mesher.cpp FACING_FACE)
      const PropScreen* ps = nullptr;
      for (const PropScreen& sc : propScreens(md.str("lowpoly"))) if (sc.kind == 5) ps = &sc;
      const vec3 n(std::sin(ANG[meta]), 0, std::cos(ANG[meta]));
      if (!ps && glm::dot(-(rel + vec3(0.5f) + n * 0.5f), n) < 0) return;   // (seen from behind)
      bool blinks = false;
      if (e.contains("scr") && e["scr"].is_array()) for (auto& v : e["scr"]) if (v.is_number() && (v.get<int>() & 0x80)) { blinks = true; break; }
      const std::string key = e.dump() + (blinks && blinkOn ? "*" : "");
      const u64 pk = ((u64)(u32)x << 40) ^ ((u64)(u32)y << 20) ^ (u64)(u32)z;
      MonTex& mt = cache[pk];
      if (mt.key != key || !mt.tex) {
        auto px = paintScreen(e, blinkOn);
        if (mt.tex) updateTexRGBA(mt.tex, W, H, px.data(), false);
        else mt.tex = makeTexRGBA(W, H, px.data(), true, false);
        mt.key = key;
      }
      mt.frame = frameNo;
      if (ps) {   // on the prop's screen, placed as the prop is (assets/prop_lowpoly.h propCellMatrix)
        const WorldShapeNb nb(w, x, y, z);
        mat4 F(1); F[0] = vec4(ps->right * 2.f, 0); F[1] = vec4(ps->up * 2.f, 0); F[2] = vec4(glm::normalize(glm::cross(ps->right, ps->up)), 0); F[3] = vec4(ps->c, 1);
        pics.push_back({mt.tex, glm::translate(mat4(1), rel) * propCellMatrix(w.placeRec(x, y, z), sinkOffset(mb, nb), w.getMeta(x, y, z)) * F});
        return;
      }
      mat4 m = glm::translate(mat4(1), rel + vec3(0.5f));
      m = glm::rotate(m, ANG[meta], vec3(0, 1, 0));
      m = glm::translate(m, vec3(0, 0, 0.5f + 0.003f));
      m = glm::scale(m, vec3(0.75f, 0.75f * H / W, 1));
      pics.push_back({mt.tex, m});
    });
    for (auto& p : pics) {
      if (!begun) { if (!cd.begin(f, f.cam.viewProj)) return; begun = true; }
      cd.picture(p.tex, p.m, vec4(0, 0, 1, 1), vec4(1), vec2(1, 1), false);   // (a screen: its own light)
    }
    if (begun) cd.end();
    if (frameNo % 600 == 0)
      for (auto it = cache.begin(); it != cache.end();) { if (frameNo - it->second.frame > 600) { glDeleteTextures(1, &it->second.tex); it = cache.erase(it); } else ++it; }
  }
private:
  std::map<u64, MonTex> cache;
  u64 frameNo = 0;
};

}  // namespace

void registerMonitorLayer() { registerRenderLayer([](GameSession&) { return std::make_shared<MonitorLayer>(); }); }

} // namespace dq
