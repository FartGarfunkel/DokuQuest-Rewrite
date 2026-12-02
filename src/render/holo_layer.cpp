// render/holo_layer.cpp — the ship kit's holograms (tools/port/ship_kit.py): a holo panel's sheet hangs a little off the
// wall above its projector (bright line art, corner brackets, a faint grid, a ship's outline, a scan band sweeping down
// every two seconds; filled in scanlines so it reads as light you can see through), and over a star table (the nav table,
// the kit's star table) the galaxy round the ship stands in light (sim/galaxy_view.h): every star within the map's reach
// a dot of its colour where it really is, the ship's star at the middle, the hyperdrive's reach a sphere of rings, the
// stars been to ringed in green, the way to the Centre a dashed arrow, the star chosen on the table's map (ui/screen_apps.h
// STARS) ringed with the course drawn to it, a jump under way its course with the ship along it. Turned with the table, so
// the map on its top and the holo over it agree.
// Drawn with the content kit (assets/shaders/content.glsl, a cutout pass: the see-through fill is every other row).
// The blocks are found by a light scan round the camera a few times a second, as render/ship_screens_layer.cpp does.
#include "render/item_layers.h"
#include "render/content_draw.h"
#include "ui/world_screens.h"
#include "client/app.h"
#include "client/session.h"
#include "sim/galaxy_view.h"
#include "sim/level.h"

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

// a star on the galaxy holo: a bright core in a ring of its colour, round (16 texels, drawn filtered)
constexpr int STAR = 16;
std::vector<u8> paintStar(u32 core, u32 rim) {
  std::vector<u8> px((size_t)STAR * STAR * 4, 0);
  for (int y = 0; y < STAR; y++) for (int x = 0; x < STAR; x++) {
    const float r = std::hypot(x - 7.5f, y - 7.5f);
    if (r < 3.6f) put(px, STAR, x, y, core); else if (r < 7.2f) put(px, STAR, x, y, rim);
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
      // a star's dot by its colour (data/space/galaxy.json tints: a lighter core, the tint round it), and the ship's star white
      for (int i = 0; i < 5; i++) {   // (round and smooth up close: 16 texels, filtered)
        const vec3 t = galaxyClassTint(CLASSES[i]), core = glm::mix(t, vec3(1), 0.6f);
        auto hex = [](vec3 c) { return (u32)std::clamp((int)(c.x * 255), 0, 255) << 16 | (u32)std::clamp((int)(c.y * 255), 0, 255) << 8 | (u32)std::clamp((int)(c.z * 255), 0, 255); };
        auto px = paintStar(hex(core), hex(t)); dot[i] = makeTexRGBA(STAR, STAR, px.data(), false, false);
      }
      { auto px = paintStar(0xFFFFFF, 0xBFEAFF); dot[5] = makeTexRGBA(STAR, STAR, px.data(), false, false); }
    }
    ContentDraw& cd = contentDraw();
    bool begun = false, galaxyDrawn = false;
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
        if (!galaxyDrawn) { view = s.level ? galaxyMapView(*s.level, 0) : GalaxyMapView(); chosen = galaxyMapChoice(); galaxyDrawn = true; }
        drawGalaxy(cd, f, rel, ANG[w.getMeta(p.x, p.y, p.z) & 3], t);
      }
    }
    if (begun) cd.end();
  }
private:
  static constexpr const char* CLASSES[5] = {"amber", "red", "green", "blue", "violet"};
  static int classIndex(const std::string& c) { for (int i = 0; i < 5; i++) if (c == CLASSES[i]) return i; return 0; }
  GalaxyMapView view;
  std::string chosen;
  // the galaxy over the table whose cell is at rel, turned by its facing
  void drawGalaxy(ContentDraw& cd, const FrameCtx& f, vec3 rel, float turn, float t) {
    // the galaxy is a disc: the holo a slab of it, its height drawn at SQUASH so the plane reads from where you stand
    constexpr float RADIUS = 0.42f, SQUASH = 0.45f;
    constexpr size_t SHOWN = 320;   // (the nearest: the table's own map shows them all)
    const vec3 c = rel + vec3(0.5f, 1.08f, 0.5f);
    const float k = (float)(RADIUS / std::max(1.0, view.radius));
    const mat3 R = mat3(glm::rotate(mat4(1), turn, vec3(0, 1, 0)));
    auto at = [&](const glm::dvec3& g) { const vec3 d = vec3(g - view.herePos) * k; return c + R * vec3(d.x, d.y * SQUASH, d.z); };
    const vec3 camR = f.cam.right(), camU = glm::normalize(glm::cross(camR, f.cam.forward()));
    const vec4 BEAM(0.31f, 0.76f, 1.f, 1), DIM(0.12f, 0.45f, 0.65f, 1), REACH(0.45f, 0.9f, 1.f, 1), HOT(1.f, 0.78f, 0.3f, 1), GOOD(0.4f, 1.f, 0.55f, 1);
    cd.lines({rel + vec3(0.5f, 0.6f, 0.5f), c - vec3(0, 0.03f, 0)}, BEAM, vec2(1, 1));   // the beam up from the projector
    auto circle = [&](vec3 o, vec3 a, vec3 b, float r, vec4 col, int n = 48) {
      std::vector<vec3> L; L.reserve((size_t)n + 1);
      for (int i = 0; i <= n; i++) { const float th = i * TAU / n; L.push_back(o + (a * std::cos(th) + b * std::sin(th)) * r); }
      cd.lines(L, col, vec2(1, 1));
    };
    // the map's edge, faint, and the reach: a ring in the plane and two upright (a sphere of light)
    circle(c, vec3(1, 0, 0), vec3(0, 0, 1), RADIUS, DIM, 64);
    const float rr = (float)(view.shownRange * k);
    if (rr < RADIUS * 1.05f) {
      const vec4 rc = view.range > 0 ? REACH : DIM;
      circle(c, vec3(1, 0, 0), vec3(0, 0, 1), rr, rc, 64);
      circle(c, R * vec3(1, 0, 0), vec3(0, SQUASH, 0), rr, rc * vec4(0.6f, 0.6f, 0.6f, 1), 48);
      circle(c, R * vec3(0, 0, 1), vec3(0, SQUASH, 0), rr, rc * vec4(0.6f, 0.6f, 0.6f, 1), 48);
    }
    // the way to the Centre: dashes out to the edge, an arrowhead
    {
      vec3 d = R * vec3(view.toCore); d.y = 0; d = glm::length(d) > 1e-4f ? glm::normalize(d) : vec3(0, 0, -1);
      for (float s0 = 0.06f; s0 < RADIUS * 1.42f; s0 += 0.045f) cd.lines({c + d * s0, c + d * std::min(s0 + 0.026f, RADIUS * 1.45f)}, HOT, vec2(1, 1));
      const vec3 tip = c + d * (RADIUS * 1.5f), side = glm::normalize(glm::cross(d, vec3(0, 1, 0)));
      for (float w : {0.f, 0.012f}) cd.lines({tip - d * (0.07f + w) + side * 0.045f, tip - d * w, tip - d * (0.07f + w) - side * 0.045f}, HOT, vec2(1, 1));
      circle(tip + d * 0.03f, camR, camU, 0.012f, HOT, 8);   // (the Centre's mark, out past the stars)
    }
    // the stars: one draw a colour, each a dot facing you, its size by its kind (the reference's map sizes)
    std::vector<float> tri[6];
    auto quad = [&](std::vector<float>& v, vec3 q, float h) {
      const vec3 a = q - camR * h - camU * h, b = q + camR * h - camU * h, e = q + camR * h + camU * h, g = q - camR * h + camU * h;
      const float P[6][5] = {{a.x, a.y, a.z, 0, 1}, {b.x, b.y, b.z, 1, 1}, {e.x, e.y, e.z, 1, 0}, {a.x, a.y, a.z, 0, 1}, {e.x, e.y, e.z, 1, 0}, {g.x, g.y, g.z, 0, 0}};
      for (auto& r : P) v.insert(v.end(), r, r + 5);
    };
    std::vector<std::pair<vec3, float>> visited;
    std::vector<std::pair<vec3, bool>> sited;   // (stars with places marked on their worlds: true while one is located, not yet found)
    vec3 herePt = c, chosenPt(0), toPt(0); bool haveChosen = false, haveTo = false;
    size_t n = 0;
    for (const GalaxyMapStar& m : view.stars) {
      if (n++ >= SHOWN && !m.course && m.s.key != chosen) continue;
      const vec3 q = at(m.s.pos);
      const float h = m.here ? 0.018f : (0.005f + m.s.size * 0.0015f) * (m.reach ? 1.f : 0.7f);
      quad(tri[m.here ? 5 : classIndex(m.s.cls)], q, h);
      if (m.here) herePt = q;
      if (m.visited && !m.here && visited.size() < 80) visited.push_back({q, h});
      if ((m.sitesFound || m.sitesLocated) && sited.size() < 40) { sited.push_back({q + camU * (h + 0.04f), m.sitesLocated > 0}); cd.lines({q + camU * h, q + camU * (h + 0.024f)}, m.sitesLocated ? HOT : GOOD, vec2(1, 1)); }
      if (m.s.key == chosen && !m.here) { chosenPt = q; haveChosen = true; }
      if (m.course) { toPt = q; haveTo = true; }
    }
    for (int i = 0; i < 6; i++) if (!tri[i].empty()) cd.tris(dot[i], tri[i], vec4(1), vec2(1, 1), false);
    for (auto& [q, h] : visited) circle(q, camR, camU, h + 0.008f, GOOD, 12);   // (been there)
    for (auto& [q, loc] : sited) {   // (places on its worlds: a small diamond over it, warm while one is still to find)
      const vec4 col = loc ? HOT : GOOD;
      for (const float r : {0.016f, 0.011f}) cd.lines({q + camU * r, q + camR * r, q - camU * r, q - camR * r, q + camU * r}, col, vec2(1, 1));
    }
    circle(herePt, camR, camU, 0.026f + 0.005f * std::sin(t * 4.f), BEAM, 16);   // (the ship's star)
    if (haveChosen) {
      cd.lines({herePt, chosenPt}, REACH, vec2(1, 1));
      circle(chosenPt, camR, camU, 0.018f + 0.006f * (0.5f + 0.5f * std::sin(t * 5.f)), REACH, 16);
    }
    if (haveTo) {   // under way: the course, the ship along it
      cd.lines({herePt, toPt}, HOT, vec2(1, 1));
      const vec3 sp = herePt + (toPt - herePt) * view.progress;
      circle(sp, camR, camU, 0.014f, HOT, 10);
    }
    // the fragment trail (sim/trail.h): the next fragment's star ringed in violet (or a violet dashed way to it past the
    // map's edge, a diamond at its tip), its guide stars ticked, a tuned rift well here a turning violet spiral
    if (view.trailStep > 0) {
      const vec4 RIFT(0.78f, 0.52f, 1.f, 1), RIFTDIM(0.5f, 0.32f, 0.72f, 1);
      const float pulse = 0.5f + 0.5f * std::sin(t * 3.f);
      const double far = glm::distance(view.trailPos, view.herePos);
      if (far * k < RADIUS) {
        const vec3 q = at(view.trailPos);
        circle(q, camR, camU, 0.022f + 0.008f * pulse, RIFT, 20);
        cd.lines({q + camU * 0.034f, q + camR * 0.02f, q - camU * 0.034f, q - camR * 0.02f, q + camU * 0.034f}, RIFT, vec2(1, 1));
        if (!view.trailReach) for (float s0 = 0; s0 < 1; s0 += 0.1f) cd.lines({herePt + (q - herePt) * s0, herePt + (q - herePt) * (s0 + 0.05f)}, RIFTDIM, vec2(1, 1));
        else cd.lines({herePt, q}, RIFT, vec2(1, 1));
      } else {
        vec3 d = R * vec3(view.trailPos - view.herePos); d.y = 0; d = glm::length(d) > 1e-4f ? glm::normalize(d) : vec3(0, 0, -1);
        for (float s0 = 0.05f; s0 < RADIUS * 1.25f; s0 += 0.04f) cd.lines({c + d * s0, c + d * std::min(s0 + 0.02f, RADIUS * 1.28f)}, RIFT, vec2(1, 1));
        const vec3 tip = c + d * (RADIUS * 1.34f);
        cd.lines({tip + camU * 0.03f, tip + camR * 0.018f, tip - camU * 0.03f, tip - camR * 0.018f, tip + camU * 0.03f}, RIFT, vec2(1, 1));
      }
      for (const GalaxyMapStar& m : view.stars) if (m.guide) circle(at(m.s.pos), camR, camU, 0.013f, RIFTDIM, 10);
      if (!view.trailWell.empty() || view.trailHeart) {   // (the well: a spiral turning about the ship's star)
        std::vector<vec3> L;
        for (int i = 0; i <= 40; i++) { const float u = i / 40.f, th = u * TAU * 2.f + t * 2.f; L.push_back(herePt + (camR * std::cos(th) + camU * std::sin(th)) * (0.012f + 0.03f * u)); }
        cd.lines(L, RIFT, vec2(1, 1));
      }
    }
  }
  std::vector<u8> kinds;
  std::vector<std::pair<ivec3, u8>> found;
  GLuint sheet[FRAMES] = {}, dot[6] = {};
  u64 frameNo = 0;
};

}  // namespace

void registerHoloLayer() { registerRenderLayer([](GameSession&) { return std::make_shared<HoloLayer>(); }); }

} // namespace dq
