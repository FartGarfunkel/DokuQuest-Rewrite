// render/ship_screens_layer.cpp — the ship kit's live screens (tools/port/ship_kit.py): a status screen shows the ship's
// power, fuel, where it is and any fault, in green; a power board shows amber bars for the power, the fuel, the keel's Mk
// and the repairs done. Both read the ship's record (lv.info.data["ship"], synced to guests), so every screen aboard
// agrees. Painted into small pictures (only when what they say changes) and drawn glowing on the block's front face, over
// the dark screen its picture has there. The blocks are found by a light scan round the camera a few times a second.
// The helm console (assets/prop_ship.cpp) shows all three on its monitors (assets/prop_lowpoly.h propScreens): the status,
// the power, and in the middle the system map, live from the system model (sim/system_model.h): the sun, each world on its
// orbit where it is now, the ship at its world or, under way, along its course to where it's going, the course drawn.
#include "render/item_layers.h"
#include "render/content_draw.h"
#include "sim/ship.h"
#include "sim/shipcomp_font.h"
#include "client/app.h"
#include "assets/prop_lowpoly.h"
#include "sim/system_model.h"
#include "gen/space_bodies.h"
#include "world/placement.h"
#include "world/shapes.h"
#include <map>

namespace dq {
namespace {

constexpr int TW = 64, TH = 40;          // 16 characters by 5 lines of the computers' 4 x 8 font
constexpr int SCAN_R = 16, SCAN_EVERY = 15;

void glyphs(std::vector<u8>& px, int x0, int y0, const std::string& s, u32 rgb) {
  for (size_t i = 0; i < s.size() && x0 + (int)i * 4 < TW; i++) {
    const int ch = (unsigned char)s[i] & 0x7f;
    const u16 c0 = SHIPCOMP_FONT[ch * 2], c1 = SHIPCOMP_FONT[ch * 2 + 1];
    const u8 cols[4] = {(u8)(c0 >> 8), (u8)(c0 & 255), (u8)(c1 >> 8), (u8)(c1 & 255)};
    for (int x = 0; x < 4; x++) for (int y = 0; y < 8; y++) if (cols[x] >> y & 1) {
      const int X = x0 + (int)i * 4 + x, Y = y0 + y;
      if (X < 0 || X >= TW || Y < 0 || Y >= TH) continue;
      u8* d = &px[((size_t)Y * TW + X) * 4]; d[0] = rgb >> 16 & 255; d[1] = rgb >> 8 & 255; d[2] = rgb & 255; d[3] = 255;
    }
  }
}

std::vector<u8> blank(u32 bg, u32 scan) {
  std::vector<u8> px((size_t)TW * TH * 4, 255);
  for (int y = 0; y < TH; y++) for (int x = 0; x < TW; x++) {
    const u32 c = (y & 1) ? scan : bg; u8* d = &px[((size_t)y * TW + x) * 4];
    d[0] = c >> 16 & 255; d[1] = c >> 8 & 255; d[2] = c & 255;
  }
  return px;
}

// a line for a screen: upper case, at most 15 characters (a character's margin inside the bezel; the texture holds 16)
std::string upper(std::string s) { for (char& c : s) c = (char)std::toupper((unsigned char)c); return s.size() > 15 ? s.substr(0, 15) : s; }
// a place's short name for a screen ("HOME", "THE MOON", "RUST"): the body's short name, else its name without "the"
std::string shortPlace(const std::string& key) {
  if (key.empty() || key == "home") return "HOME";
  if (const BodyCard* b = bodyCard(key)) {
    if (!b->shortName.empty()) return b->shortName;
    std::string n = b->name; if (n.rfind("the ", 0) == 0 || n.rfind("The ", 0) == 0) n = n.substr(4);
    return n;
  }
  return key;
}

// what each screen says, as the text that also keys its picture
std::vector<std::string> statusLines(Level& lv) {
  const json& sh = lv.info.data.value("ship", json::object());
  const bool power = sh.value("power", false);
  std::vector<std::string> L;
  L.push_back(power ? "POWER  ON" : "POWER  OFF");
  L.push_back("FUEL   " + std::to_string(shipFuel(lv)) + "/" + std::to_string(shipFuelCap(lv)));
  if (shipInTransit(lv)) L.push_back("UNDER WAY " + std::to_string((int)std::ceil(shipTransitLeft(lv))) + "S");
  else L.push_back(upper("AT " + shortPlace(shipOrbitKey(lv))));
  const std::string f = shipFaultKind(lv);
  L.push_back(f.empty() ? (power ? "SYSTEMS OK" : "SYSTEMS DOWN") : upper("FAULT " + (f == "coil" ? std::string("drive") : f == "leak" ? std::string("fuel leak") : f)));
  L.push_back("REPAIRS " + std::to_string(sh.value("level", 0)) + "/8");
  return L;
}

struct Bar { std::string label; float v; };
std::vector<Bar> powerBars(Level& lv) {
  const json& sh = lv.info.data.value("ship", json::object());
  return {{"PWR", sh.value("power", false) ? 1.f : 0.f}, {"FUEL", std::clamp(shipFuel(lv) / (float)shipFuelCap(lv), 0.f, 1.f)},
          {"KEEL", std::clamp(shipKeel(lv) / (float)std::max(1, shipKeelMax()), 0.f, 1.f)}, {"REP", std::clamp(sh.value("level", 0) / 8.f, 0.f, 1.f)}};
}

std::vector<u8> paintStatus(const std::vector<std::string>& L) {
  auto px = blank(0x06140B, 0x0B2414);
  for (size_t i = 0; i < L.size() && i < 5; i++) glyphs(px, 2, (int)i * 8, L[i], (i == 3 && L[i].rfind("FAULT", 0) == 0) ? 0xFF3B30 : 0x39FF6A);
  return px;
}

std::vector<u8> paintPower(const std::vector<Bar>& B) {
  auto px = blank(0x1A0F00, 0x2A1800);
  for (size_t i = 0; i < B.size(); i++) {
    const int y = 2 + (int)i * 10;
    glyphs(px, 2, y, B[i].label, 0xFFB000);
    const int x0 = 20, x1 = TW - 2, fill = x0 + (int)std::lround((x1 - x0) * B[i].v);
    for (int yy = y + 1; yy < y + 7; yy++) for (int x = x0; x < x1; x++) {
      const bool on = x < fill, edge = yy == y + 1 || yy == y + 6 || x == x0 || x == x1 - 1;
      const u32 c = on ? ((x - x0) % 4 == 3 ? 0xB06A00 : 0xFFB000) : edge ? 0x8A5A00 : 0x1A0F00;
      u8* d = &px[((size_t)yy * TW + x) * 4]; d[0] = c >> 16 & 255; d[1] = c >> 8 & 255; d[2] = c & 255;
    }
  }
  return px;
}

// the system map: the sun in the middle, each world on its orbit where it is now (sizes by the square root of their
// distances, so the inner worlds don't crowd), moons by their worlds, the ship a bright blip at its world or along its
// course, the course dashed to where it's going; the place it's at, or going to, written along the top
std::string mapKey(Level& lv) {
  const json& sh = lv.info.data.value("ship", json::object());
  std::string to = shipInTransit(lv) && sh.contains("travel") ? sh["travel"].value("to", std::string()) : std::string();
  return shipOrbitKey(lv) + ">" + to + "@" + std::to_string((long long)(nowSeconds() * 2.0)) + (shipInTransit(lv) ? std::to_string((int)shipTransitLeft(lv)) : std::string());
}
std::vector<u8> paintMap(Level& lv) {
  auto px = blank(0x050B14, 0x081220);
  auto put = [&](int x, int y, u32 c) { if (x < 0 || y < 0 || x >= TW || y >= TH) return; u8* d = &px[((size_t)y * TW + x) * 4]; d[0] = c >> 16 & 255; d[1] = c >> 8 & 255; d[2] = c & 255; };
  const std::string here = shipOrbitKey(lv);
  const SystemModel* S = systemOfPlace(here);
  const json& sh = lv.info.data.value("ship", json::object());
  const bool moving = shipInTransit(lv);
  const std::string to = moving && sh.contains("travel") ? sh["travel"].value("to", std::string()) : std::string();
  const std::string toName = shortPlace(to);
  glyphs(px, 2, 0, upper(moving ? "TO " + toName : "AT " + shortPlace(shipOrbitKey(lv))), moving ? 0x39FF6A : 0x8FD6FF);
  if (!S) return px;
  const auto pos = systemPositions(*S, lv.info);
  double amax = 1e-9; for (size_t i = 0; i < S->bodies.size(); i++) if (S->bodies[i].parent < 0) amax = std::max(amax, glm::length(glm::dvec2(pos[i])));
  const vec2 C(TW * 0.5f, 9 + (TH - 9) * 0.5f); const float R = (TH - 11) * 0.5f;
  auto at = [&](glm::dvec3 p) { const double L = glm::length(glm::dvec2(p)); const double k = L > 1e-12 ? std::sqrt(L / amax) * R / L : 0; return C + vec2((float)(p.x * k), (float)(-p.y * k)); };
  for (size_t i = 0; i < S->bodies.size(); i++) if (S->bodies[i].parent < 0) {   // the orbits, dotted
    const float r = glm::length(at(pos[i]) - C);
    for (int a = 0; a < 64; a += 2) put((int)std::lround(C.x + std::cos(a * 0.0982f) * r), (int)std::lround(C.y + std::sin(a * 0.0982f) * r), 0x1E5A80);
  }
  for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) put((int)C.x + dx, (int)C.y + dy, dx || dy ? 0xFF9A3C : 0xFFF0C8);   // the sun
  auto bodyAt = [&](int i) { const SysBody& b = S->bodies[(size_t)i]; return b.parent < 0 ? at(pos[(size_t)i]) : at(pos[(size_t)b.parent]) + vec2(2, -1); };
  for (size_t i = 0; i < S->bodies.size(); i++) {
    const vec2 q = bodyAt((int)i); const vec3 c = S->bodies[i].look.col[0];
    const u32 col = (u32)std::clamp((int)(c.x * 255), 40, 255) << 16 | (u32)std::clamp((int)(c.y * 255), 40, 255) << 8 | (u32)std::clamp((int)(c.z * 255), 40, 255);
    put((int)q.x, (int)q.y, col); if (S->bodies[i].parent < 0) { put((int)q.x + 1, (int)q.y, col); put((int)q.x, (int)q.y + 1, col); put((int)q.x + 1, (int)q.y + 1, col); }
  }
  const int hi = S->find(here), ti = to.empty() ? -1 : S->find(to);
  vec2 ship = hi >= 0 ? bodyAt(hi) + vec2(0, -3) : C;
  if (moving && ti >= 0) {   // along the course, so far as it has come; the rest dashed
    const vec2 from = ship, dest = bodyAt(ti);
    const float total = sh["travel"].value("cruise", 1.0f), f = std::clamp(1.f - shipTransitLeft(lv) / std::max(1.f, total), 0.f, 1.f);
    const int n = (int)glm::length(dest - from) + 1;
    for (int k = 0; k <= n; k++) { const vec2 q = glm::mix(from, dest, k / (float)n); if ((k / 2) % 2 == 0 || k / (float)n < f) put((int)q.x, (int)q.y, k / (float)n < f ? 0x39FF6A : 0x1E8A3A); }
    ship = glm::mix(from, dest, f);
  }
  const bool blink = ((long long)(nowSeconds() * 3.0)) % 2 == 0;
  for (auto [dx, dy] : {std::pair{0, 0}, {1, 0}, {-1, 0}, {0, 1}, {0, -1}}) put((int)ship.x + dx, (int)ship.y + dy, (dx || dy) ? (blink ? 0xFFB45C : 0x8A5A00) : 0xFFFFFF);
  return px;
}

struct Tex { GLuint tex = 0; std::string key; };

class ShipScreensLayer : public RenderLayer {
public:
  const char* name() const override { return "ship screens"; }
  int order() const override { return 114; }
  void drawOpaque(GameSession& s, const FrameCtx& f) override {
    if (!s.player || !s.level) return;
    World& w = s.world();
    const Registry& R = reg();
    if (kinds.empty()) {   // which blocks are live screens, and of what
      kinds.assign(R.blocks.size(), 0);
      for (size_t i = 1; i < R.blocks.size(); i++) {
        const std::string k = R.blocks[i].str("shipScreen");
        kinds[i] = k == "status" ? 1 : k == "power" ? 2 : R.blocks[i].str("lowpoly") == "helm_console" ? HELM : 0;   // (the helm: all three, on its monitors)
      }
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
    Level& lv = *s.level;
    std::string keys[4];
    keys[1] = ""; for (auto& l : statusLines(lv)) keys[1] += l + "\n";
    for (auto& b : powerBars(lv)) keys[2] += b.label + std::to_string((int)(b.v * 100)) + ";";
    bool helm = false; for (auto& f2 : found) helm |= f2.second == HELM;
    if (helm) keys[3] = mapKey(lv);
    for (int k = 1; k <= (helm ? 3 : 2); k++) if (tex[k].key != keys[k] || !tex[k].tex) {
      auto px = k == 1 ? paintStatus(statusLines(lv)) : k == 2 ? paintPower(powerBars(lv)) : paintMap(lv);
      if (tex[k].tex) updateTexRGBA(tex[k].tex, TW, TH, px.data(), false); else tex[k].tex = makeTexRGBA(TW, TH, px.data(), true, false);
      tex[k].key = keys[k];
    }
    ContentDraw& cd = contentDraw();
    bool begun = false;
    static const float ANG[4] = {0.f, PI * 0.5f, PI, -PI * 0.5f};   // (a front picture's face: +z, +x, -z, -x: render/mesher.cpp FACING_FACE)
    for (auto& [p, k] : found) {
      if (w.getBlock(p.x, p.y, p.z) >= kinds.size() || kinds[w.getBlock(p.x, p.y, p.z)] != k) continue;   // (gone since the scan)
      const vec3 rel = f.cam.rel(glm::dvec3(p.x, p.y, p.z));
      if (!f.cam.frustum.sphere(rel + vec3(0.5f), 1.f)) continue;
      if (k == HELM) {   // the helm console's monitors: each its own picture, where the prop's screens are
        const WorldShapeNb nb(w, p.x, p.y, p.z);
        const mat4 cell = glm::translate(mat4(1), f.cam.rel(glm::dvec3(p.x, p.y, p.z))) * propCellMatrix(w.placeRec(p.x, p.y, p.z), sinkOffset(w.getBlock(p.x, p.y, p.z), nb), w.getMeta(p.x, p.y, p.z));
        for (const PropScreen& sc : propScreens("helm_console")) {
          if (sc.kind < 1 || sc.kind > 3 || !tex[sc.kind].tex) continue;
          mat4 F(1); F[0] = vec4(sc.right * 2.f, 0); F[1] = vec4(sc.up * 2.f, 0); F[2] = vec4(glm::normalize(glm::cross(sc.right, sc.up)), 0); F[3] = vec4(sc.c, 1);
          if (!begun) { if (!cd.begin(f, f.cam.viewProj)) return; begun = true; }
          cd.picture(tex[sc.kind].tex, cell * F, vec4(0, 0, 1, 1), vec4(1), vec2(1, 1), false);
        }
        continue;
      }
      const int meta = w.getMeta(p.x, p.y, p.z) & 3;
      const vec3 n(std::sin(ANG[meta]), 0, std::cos(ANG[meta]));
      if (glm::dot(-(rel + vec3(0.5f) + n * 0.5f), n) < 0) continue;   // (seen from behind)
      mat4 m = glm::translate(mat4(1), rel + vec3(0.5f, 0.5f + 1.f / 32, 0.5f));   // (the screen sits a pixel above the middle)
      m = glm::rotate(m, ANG[meta], vec3(0, 1, 0));
      m = glm::translate(m, vec3(0, 0, 0.5f + 0.003f));
      m = glm::scale(m, vec3(26.f / 32, 22.f / 32, 1));   // (the dark screen in the block's picture: 26 x 22 of its 32 x 32)
      if (!begun) { if (!cd.begin(f, f.cam.viewProj)) return; begun = true; }
      cd.picture(tex[k].tex, m, vec4(0, 0, 1, 1), vec4(1), vec2(1, 1), false);   // (a screen: its own light)
    }
    if (begun) cd.end();
  }
private:
  std::vector<u8> kinds;
  std::vector<std::pair<ivec3, u8>> found;
  Tex tex[4];
  static constexpr u8 HELM = 10;
  u64 frameNo = 0;
};

}  // namespace

void registerShipScreensLayer() { registerRenderLayer([](GameSession&) { return std::make_shared<ShipScreensLayer>(); }); }

} // namespace dq
