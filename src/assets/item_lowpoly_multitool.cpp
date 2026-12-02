// assets/item_lowpoly_multitool.cpp — the multitool, its battery and the upgrade modules in planes, like the other gadgets
// in hand (assets/item_lowpoly_planet.cpp), painted from the DokuQuest Base pack's own pictures (iron, the ship kit's dark
// and light plates, leather, copper, and each class's own stone: lapis for C, emerald for B, amethyst for A, gold for S),
// only the lit parts (the emitter, the screen, the cells) in flat light.
//
// A multitool is built from its part pick (core/tech_modules.h multitoolParts; data/parts/multitool.json): the frame (the
// body over the grip), the barrel with its own fittings, the stock behind, the screen on its back, the clip under it and a
// piece of side kit, the grip and its wrap. Its key "mt:<seed>:<class>:<mk>" is the stack's (core/tool_parts.h
// partToolModelKey), so its icon, its shape in the hand, on the ground and on a bench are all the same tool.
// Laid like the tools in the picture: the barrel up the picture's diagonal (forward in the hand), the grip hanging from the
// body's back half where the hand closes round a tool's handle, the screen on top at the back where its holder sees it.
#include "assets/item_lowpoly.h"
#include "assets/item_lowpoly_kit.h"
#include "assets/tileset.h"
#include "core/tech_modules.h"
#include "core/registry.h"

namespace dq {

using namespace lpi;

namespace {

int tileOr(const TileSet& ts, const char* a, const char* b) {
  auto it = ts.index.find(a); if (it != ts.index.end()) return it->second;
  it = ts.index.find(b); return it != ts.index.end() ? it->second : 0;
}

// the tool's own frame in the picture: f forward along the barrel, u up off its top, z out of the picture
const vec3 F = DU, U = DV, Zs = DZ;
inline vec3 P(float f, float u = 0, float z = 0) { return diag(f, u, z); }
// a direction in the tool's (f, u) plane turned by a (radians) from forward toward up
inline vec3 dirFU(float a) { return F * std::cos(a) + U * std::sin(a); }

struct Paints { int dark, light, panel, trim, trimD, copper, leather, iron, glow, glowDim, screen, gold; u32 glowCol; };

Paints paints(Kit& K, const TileSet& ts, int cls, int accent) {
  static const char* TRIM[4] = {"lapis_block", "emerald_block", "amethyst_block", "gold_block"};
  static const u32 GLOW[4] = {voxRGBA(110, 200, 255), voxRGBA(120, 240, 150), voxRGBA(210, 150, 255), voxRGBA(255, 200, 90)};
  static const char* PANEL[4] = {"sk_skin_light", "sk_container_teal", "sk_container_ochre", "sk_container_red"};
  Paints p;
  const vec4 R(4, 4, 28, 28);
  p.dark = K.paint(tileP(tileOr(ts, "sk_skin_dark", "iron_block"), R));
  p.light = K.paint(tileP(tileOr(ts, "sk_skin_light", "iron_block"), R));
  p.panel = K.paint(tileP(tileOr(ts, PANEL[accent & 3], "iron_block"), vec4(2, 2, 14, 14)));
  p.trim = K.paint(tileP(tileOr(ts, TRIM[cls & 3], "iron_block"), R));
  p.trimD = K.paint(tileP(tileOr(ts, TRIM[cls & 3], "iron_block"), R, 0.7f));
  p.copper = K.paint(tileP(tileOr(ts, "copper_block", "cut_copper"), vec4(6, 6, 26, 26)));
  p.leather = K.paint(tileP(tileOr(ts, "sk_leather", "leather"), vec4(5, 5, 9, 9)));
  p.iron = K.paint(tileP(tileOr(ts, "iron_block", "stone"), R));
  p.gold = K.paint(tileP(tileOr(ts, "gold_block", "iron_block"), R));
  p.glowCol = GLOW[cls & 3];
  p.glow = K.paint(glowP(p.glowCol));
  const u32 g = p.glowCol;
  p.glowDim = K.paint(glowP(voxRGBA((g & 255) * 3 / 5, ((g >> 8) & 255) * 3 / 5, ((g >> 16) & 255) * 3 / 5)));
  p.screen = K.paint(glowP(voxRGBA(8, 22, 30)));
  return p;
}

// a box in the tool's frame: middle (f, u), half lengths along f, u, z; `end` paints its fore and aft ends (the kit's box
// runs along its third axis)
void tbox(Kit& K, float f, float u, vec3 h, float ch, int paint, int end = -1, float z = 0) { K.box(P(f, u, z), U, Zs, F, vec3(h.y, h.z, h.x), ch, paint, end); }
// a box turned in the (f, u) plane by a
void tboxA(Kit& K, float f, float u, float a, vec3 h, float ch, int paint, int end = -1, float z = 0) { K.box(P(f, u, z), dirFU(a + PI / 2), Zs, dirFU(a), vec3(h.y, h.z, h.x), ch, paint, end); }
// a box along the grip (G down it, A across it): half lengths across, through (z), down
void gbox(Kit& K, vec3 c, vec3 A, vec3 G, vec3 h, float ch, int paint, int end = -1) { K.box(c, A, Zs, G, h, ch, paint, end); }
// a round piece along the barrel
void tube(Kit& K, float f0, float f1, float u, float r0, float r1, int paint, int n = 8, float z = 0) { K.shaft(P(f0, u, z), P(f1, u, z), r0, r1, paint, n); }

void buildTool(Kit& K, const TileSet& ts, u32 seed, int cls, int mk) {
  const PartPick pick = multitoolParts(seed, cls);
  auto id = [&](const char* slot) { const PartChoice* c = pick.bySlot(slot); return c ? c->id : std::string(); };
  auto val = [&](const char* k, float d) { auto it = pick.values.find(k); return it == pick.values.end() ? d : it->second; };
  const Paints C = paints(K, ts, cls, (int)val("accent", 0));
  const float bl = val("barrel", 1.f);
  const std::string frame = id("frame"), barrel = id("barrel"), stock = id("stock"), screen = id("screen"), clip = id("clip"), side = id("side"), grip = id("grip");
  const bool heavy = frame == "frame_heavy", sleek = frame == "frame_sleek" || frame == "frame_royal";
  // ---- the frame: the body over the grip, from f 0.1 to 0.62
  const float bodyU = heavy ? 0.125f : 0.105f, bodyZ = heavy ? 0.1f : 0.085f;   // (chunky, as the reference's hand tools are)
  const int accent = (int)val("accent", 0), shell = (accent & 1) ? C.light : C.dark, shellEnd = (accent & 1) ? C.dark : C.light;   // (half of them in light plate)
  if (sleek) {
    std::vector<Sec> S; std::vector<int> seg;
    const float fs[6] = {0.1f, 0.16f, 0.3f, 0.46f, 0.58f, 0.64f}, rs[6] = {0.05f, 0.085f, 0.095f, 0.09f, 0.075f, 0.06f};
    for (int i = 0; i < 6; i++) { S.push_back(station(P(fs[i], 0.06f), F, ngon(8, rs[i] * 1.15f, rs[i] * 0.95f, PI / 8), fs[i], Zs)); seg.push_back(i == 2 ? C.panel : shell); }
    seg.pop_back();
    K.loft(S, seg, true, true);
    tbox(K, 0.36f, 0.155f, vec3(0.2f, 0.012f, 0.03f), 0.006f, C.trim);   // the spine's trim
    if (frame == "frame_royal") {
      for (float f : {0.18f, 0.5f}) tube(K, f - 0.015f, f + 0.015f, 0.06f, 0.1f, 0.1f, C.gold, 8);
      K.tri(P(0.24f, 0.15f, 0), P(0.46f, 0.15f, 0), P(0.3f, 0.26f, 0), C.trim, Zs);   // the fin along its top
      K.tri(P(0.24f, 0.15f, 0), P(0.3f, 0.26f, 0), P(0.46f, 0.15f, 0), C.trim, -Zs);
    }
  } else {
    tbox(K, 0.36f, 0.06f, vec3(0.26f, bodyU, bodyZ), 0.025f, shell, shellEnd);                  // the body
    tbox(K, 0.36f, 0.06f, vec3(0.2f, bodyU * 0.62f, bodyZ + 0.008f), 0.012f, C.panel);           // its side panels
    tbox(K, 0.38f, 0.06f + bodyU + 0.015f, vec3(0.21f, 0.018f, 0.035f), 0.008f, C.light);       // the top rail
    tbox(K, 0.38f, 0.06f + bodyU + 0.036f, vec3(0.17f, 0.006f, 0.014f), 0.003f, C.trim);        // its class stripe
    if (heavy) for (float f : {0.2f, 0.52f}) tbox(K, f, 0.06f, vec3(0.018f, bodyU + 0.012f, bodyZ + 0.012f), 0.006f, C.trimD);   // the bands
  }
  tbox(K, 0.12f, 0.17f, vec3(0.025f, 0.035f, 0.02f), 0.008f, C.dark);   // the rear sight
  // ---- the grip, hanging from the back half, leaning back
  const float ga = -PI / 2 - 0.28f;   // (down and a little back)
  const vec3 G = dirFU(ga), GA = dirFU(ga + PI / 2);
  const vec3 gc = P(0.22f, -0.02f) + G * 0.17f;
  gbox(K, gc, GA, G, vec3(0.055f, 0.048f, 0.16f), 0.02f, grip == "grip_plain" ? C.dark : C.leather, C.dark);
  if (grip == "grip_wrapped") for (int i = 0; i < 3; i++) gbox(K, gc + G * (-0.08f + 0.08f * i), GA, G, vec3(0.06f, 0.053f, 0.012f), 0.004f, C.dark);
  gbox(K, gc + G * 0.165f, GA, G, vec3(0.06f, 0.052f, 0.016f), 0.008f, C.trimD);                    // its butt
  gbox(K, P(0.31f, -0.06f) + G * 0.02f, GA, G, vec3(0.01f, 0.018f, 0.03f), 0.004f, C.iron);         // the trigger
  if (grip == "grip_guard") {   // a guard round the trigger
    gbox(K, P(0.36f, -0.06f) + G * 0.06f, GA, G, vec3(0.012f, 0.02f, 0.06f), 0.004f, C.dark);
    gbox(K, P(0.31f, -0.06f) + G * 0.115f, GA, G, vec3(0.055f, 0.02f, 0.01f), 0.004f, C.dark);
  }
  // ---- the barrel, from the body's front (f 0.6)
  const float f0 = 0.6f, f1 = f0 + 0.32f * bl;
  if (barrel == "barrel_emitter") {
    tube(K, f0, f1 - 0.06f, 0.06f, 0.065f, 0.06f, C.light, 8);
    tube(K, f1 - 0.08f, f1, 0.06f, 0.085f, 0.095f, C.trim, 8);             // the emitter's bell
    K.ball(P(f1, 0.06f), vec3(0.055f, 0.055f, 0.055f), C.glow, 3, 8, F);   // its lit core
    tube(K, f0 + 0.04f, f0 + 0.1f, 0.06f, 0.08f, 0.08f, C.copper, 8);      // a coil at its root
    if (id("fins") == "fins_side") for (float z : {-1.f, 1.f}) tbox(K, f1 - 0.12f, 0.06f, vec3(0.08f, 0.05f, 0.008f), 0.004f, C.trimD, -1, z * 0.085f);
  } else if (barrel == "barrel_rail") {
    for (float u : {0.005f, 0.115f}) tbox(K, (f0 + f1 + 0.06f) / 2, u, vec3((f1 + 0.06f - f0) / 2, 0.018f, 0.045f), 0.008f, C.light);   // the two rails
    tbox(K, (f0 + f1) / 2, 0.06f, vec3((f1 - f0) / 2, 0.012f, 0.015f), 0.004f, C.glow);   // the beam's guide lit between them
    const std::string fl = id("flaps");
    const int nf = fl == "flaps_two" ? 2 : fl == "flaps_three" ? 3 : 0;
    for (int i = 0; i < nf; i++) tboxA(K, f0 + 0.08f + 0.08f * i, 0.15f, 0.35f, vec3(0.03f, 0.008f, 0.04f), 0.004f, C.trim);
    const std::string wh = id("wheel");
    if (wh == "wheel_coil") for (int i = 0; i < 3; i++) tube(K, f0 + 0.12f + i * 0.035f, f0 + 0.14f + i * 0.035f, 0.06f, 0.085f, 0.085f, C.copper, 8);
    if (wh == "wheel_ring") tube(K, f0 + 0.18f, f0 + 0.21f, 0.06f, 0.11f, 0.11f, C.trim, 10);
  } else if (barrel == "barrel_block") {
    tbox(K, f0 + 0.13f * bl, 0.06f, vec3(0.14f * bl, 0.1f, 0.075f), 0.03f, C.dark, C.light);
    tbox(K, f0 + 0.13f * bl, 0.06f, vec3(0.1f * bl, 0.06f, 0.08f), 0.01f, C.panel);
    const std::string cap = id("cap");
    if (cap == "cap_flat") tbox(K, f0 + 0.27f * bl, 0.06f, vec3(0.02f, 0.085f, 0.07f), 0.01f, C.trim);
    if (cap == "cap_vent") { tbox(K, f0 + 0.27f * bl, 0.06f, vec3(0.02f, 0.085f, 0.07f), 0.01f, C.dark); for (int i = 0; i < 3; i++) tbox(K, f0 + 0.29f * bl, 0.02f + 0.04f * i, vec3(0.006f, 0.008f, 0.055f), 0.f, C.glowDim); }
    if (cap == "cap_prong") for (float u : {0.0f, 0.12f}) K.shaft(P(f0 + 0.26f * bl, u), P(f0 + 0.38f * bl, u + (u > 0.06f ? 0.02f : -0.02f)), 0.025f, 0.008f, C.trim, 5);
    K.ball(P(f0 + 0.3f * bl, 0.06f), vec3(0.035f), C.glow, 3, 6, F);
  } else if (barrel == "barrel_tube") {
    tube(K, f0, f1 + 0.08f, 0.07f, 0.05f, 0.045f, C.light, 8);
    tube(K, f1 + 0.06f, f1 + 0.1f, 0.07f, 0.06f, 0.06f, C.trim, 8);
    const std::string co = id("coils");
    const int nc = co == "coils_two" ? 2 : co == "coils_three" ? 3 : 6;
    for (int i = 0; i < nc; i++) { const float f = f0 + 0.05f + (f1 - f0) * (i + 0.5f) / nc; tube(K, f - 0.015f, f + 0.015f, 0.07f, co == "coils_wrap" ? 0.062f : 0.075f, co == "coils_wrap" ? 0.062f : 0.075f, C.copper, 8); }
    K.ball(P(f1 + 0.1f, 0.07f), vec3(0.03f), C.glow, 3, 6, F);
  } else {   // barrel_prongs: three tapering prongs round a lit core
    tube(K, f0, f0 + 0.06f, 0.06f, 0.08f, 0.07f, C.trimD, 8);
    for (int i = 0; i < 3; i++) {
      const float a = TAU * i / 3 + PI / 2;
      const vec3 off = U * (std::cos(a) * 0.06f) + Zs * (std::sin(a) * 0.06f);
      K.shaft(P(f0 + 0.05f, 0.06f) + off, P(f1 + 0.04f, 0.06f) + off * 1.5f, 0.024f, 0.008f, C.trim, 5);
    }
    if (id("core") == "core_spike") K.shaft(P(f0 + 0.05f, 0.06f), P(f1 - 0.02f, 0.06f), 0.03f, 0.004f, C.glow, 6);
    else K.ball(P(f1 - 0.06f, 0.06f), vec3(0.045f), C.glow, 3, 8, F);
  }
  // ---- the stock, behind the body
  if (stock == "stock_stub") tbox(K, 0.07f, 0.07f, vec3(0.04f, 0.07f, 0.06f), 0.02f, C.dark);
  else if (stock == "stock_block") tbox(K, 0.02f, 0.06f, vec3(0.09f, 0.085f, 0.065f), 0.025f, C.dark, C.trimD);
  else if (stock == "stock_angled") tboxA(K, 0.0f, -0.01f, 0.35f, vec3(0.11f, 0.04f, 0.05f), 0.015f, C.light, C.dark);
  else if (stock == "stock_rail") { for (float u : {0.02f, 0.1f}) tbox(K, -0.02f, u, vec3(0.12f, 0.012f, 0.018f), 0.004f, C.light); tbox(K, -0.14f, 0.06f, vec3(0.015f, 0.07f, 0.045f), 0.006f, C.dark); }
  else if (stock == "stock_frame") { tboxA(K, -0.02f, 0.11f, 0.f, vec3(0.12f, 0.015f, 0.03f), 0.005f, C.dark); tboxA(K, -0.02f, -0.02f, -0.35f, vec3(0.13f, 0.015f, 0.03f), 0.005f, C.dark); tbox(K, -0.13f, 0.03f, vec3(0.018f, 0.09f, 0.04f), 0.006f, C.trimD); }
  else if (stock == "stock_hook") {   // a curved hook down behind the grip
    std::vector<Sec> S; std::vector<int> seg;
    for (int i = 0; i <= 5; i++) { const float a = -0.2f - 1.4f * i / 5; const vec3 c = P(0.06f, -0.04f) + (F * std::cos(a + PI) + U * std::sin(a + PI)) * -0.12f; const vec3 tg = F * -std::sin(a + PI) + U * std::cos(a + PI); S.push_back(station(c, tg, ngon(6, 0.025f, 0.035f), i / 5.f, Zs)); seg.push_back(C.trim); }
    seg.pop_back();
    K.loft(S, seg, true, true);
  }
  // ---- the screen, on the back of the top where the holder sees it
  if (screen == "screen_flat") { tbox(K, 0.2f, 0.17f, vec3(0.06f, 0.012f, 0.05f), 0.006f, C.dark); tbox(K, 0.2f, 0.183f, vec3(0.05f, 0.002f, 0.04f), 0.f, C.glowDim); }
  else if (screen == "screen_angled") { tboxA(K, 0.17f, 0.2f, 2.2f, vec3(0.012f, 0.06f, 0.05f), 0.006f, C.dark); tboxA(K, 0.162f, 0.195f, 2.2f, vec3(0.002f, 0.05f, 0.04f), 0.f, C.glowDim); }
  else { tboxA(K, 0.15f, 0.22f, 1.9f, vec3(0.012f, 0.075f, 0.045f), 0.006f, C.dark); tboxA(K, 0.141f, 0.22f, 1.9f, vec3(0.002f, 0.065f, 0.036f), 0.f, C.glowDim); }
  // ---- the clip under the body, before the grip
  if (clip == "clip_under") tboxA(K, 0.46f, -0.06f, -PI / 2 - 0.1f, vec3(0.06f, 0.035f, 0.045f), 0.012f, C.trimD, C.dark);
  else if (clip == "clip_long") tboxA(K, 0.45f, -0.1f, -PI / 2 - 0.15f, vec3(0.11f, 0.03f, 0.04f), 0.01f, C.dark, C.trimD);
  else { tube(K, 0.38f, 0.56f, -0.045f, 0.04f, 0.04f, C.iron, 8); tube(K, 0.42f, 0.52f, -0.045f, 0.043f, 0.043f, C.glow, 8); }   // a lit cell
  // ---- side kit
  if (side == "side_canister") { tube(K, 0.26f, 0.48f, 0.05f, 0.035f, 0.035f, C.copper, 8, bodyZ + 0.04f); tube(K, 0.3f, 0.44f, 0.05f, 0.038f, 0.038f, C.glowDim, 8, bodyZ + 0.04f); }
  else if (side == "side_coil") for (int i = 0; i < 4; i++) tube(K, 0.42f + i * 0.035f, 0.44f + i * 0.035f, 0.06f, bodyZ + 0.03f, bodyZ + 0.03f, C.copper, 8);
  else if (side == "side_vent") for (int i = 0; i < 4; i++) tbox(K, 0.42f + i * 0.04f, 0.06f, vec3(0.008f, bodyU * 0.7f, 0.006f), 0.f, C.glowDim, -1, bodyZ + 0.012f);
  else if (side == "side_aerial") { K.shaft(P(0.5f, 0.16f), P(0.42f, 0.36f), 0.012f, 0.008f, C.dark, 5); K.ball(P(0.42f, 0.365f), vec3(0.018f), C.glow, 2, 6); }
  else if (side == "side_fin") tboxA(K, 0.3f, 0.06f, 0.5f, vec3(0.1f, 0.03f, 0.008f), 0.004f, C.trim, -1, bodyZ + 0.015f);
  // ---- the mark's pips along the top rail (Mk1-5)
  for (int i = 0; i < mk; i++) tbox(K, 0.48f + i * 0.025f, 0.06f + bodyU + 0.04f, vec3(0.007f, 0.006f, 0.012f), 0.f, C.glow);
}

// a battery: a cell of iron with copper ends and a lit band
void buildBattery(Kit& K, const TileSet& ts) {
  const Paints C = paints(K, ts, 0, 0);
  K.shaft(vec3(0, -0.3f, 0), vec3(0, 0.26f, 0), 0.16f, 0.16f, C.dark, 10);
  K.shaft(vec3(0, -0.05f, 0), vec3(0, 0.12f, 0), 0.165f, 0.165f, C.glow, 10);
  K.shaft(vec3(0, -0.36f, 0), vec3(0, -0.3f, 0), 0.15f, 0.16f, C.copper, 10);
  K.shaft(vec3(0, 0.26f, 0), vec3(0, 0.33f, 0), 0.16f, 0.14f, C.copper, 10);
  K.shaft(vec3(0, 0.33f, 0), vec3(0, 0.4f, 0), 0.06f, 0.06f, C.iron, 8);   // its terminal
  K.box(vec3(0, -0.18f, 0.16f), vec3(1, 0, 0), vec3(0, 1, 0), vec3(0, 0, 1), vec3(0.07f, 0.06f, 0.01f), 0.f, C.light);   // its label
}

// an upgrade module in its class's colours: a cartridge for the multitool, a rounded pod for the suit, a long block for
// the ship; gold contacts at its end, a lit lens of the class's light
void buildModule(Kit& K, const TileSet& ts, const std::string& kind, int cls) {
  const Paints C = paints(K, ts, cls, 0);
  const vec3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);
  if (kind == "suit") {
    K.ball(vec3(0, 0, 0), vec3(0.24f, 0.3f, 0.12f), C.dark, 4, 10, Y);
    K.ball(vec3(0, 0.02f, 0.07f), vec3(0.17f, 0.22f, 0.08f), C.trim, 3, 10, Y);
    K.ball(vec3(0, 0.04f, 0.13f), vec3(0.07f, 0.07f, 0.04f), C.glow, 3, 8, Z);
    K.box(vec3(0, -0.32f, 0), X, Y, Z, vec3(0.12f, 0.03f, 0.06f), 0.01f, C.gold);
  } else if (kind == "ship") {
    K.box(vec3(0, 0, 0), X, Y, Z, vec3(0.16f, 0.36f, 0.09f), 0.03f, C.dark, C.light);
    K.box(vec3(0, 0.05f, 0.09f), X, Y, Z, vec3(0.12f, 0.22f, 0.01f), 0.006f, C.trim);
    for (int i = 0; i < 3; i++) K.box(vec3(0, -0.1f + i * 0.1f, 0.102f), X, Y, Z, vec3(0.08f, 0.012f, 0.004f), 0.f, C.glow);
    K.box(vec3(0, -0.39f, 0), X, Y, Z, vec3(0.12f, 0.03f, 0.06f), 0.01f, C.gold);
  } else {
    K.box(vec3(0, 0, 0), X, Y, Z, vec3(0.26f, 0.3f, 0.06f), 0.04f, C.dark, C.light);
    K.box(vec3(0, 0.03f, 0.06f), X, Y, Z, vec3(0.2f, 0.22f, 0.01f), 0.01f, C.trim);
    K.shaft(vec3(0, 0.05f, 0.06f), vec3(0, 0.05f, 0.1f), 0.1f, 0.1f, C.copper, 10);
    K.ball(vec3(0, 0.05f, 0.1f), vec3(0.08f, 0.08f, 0.03f), C.glow, 3, 10, Z);
    for (int i = 0; i < 4; i++) K.box(vec3(-0.15f + i * 0.1f, -0.33f, 0), X, Y, Z, vec3(0.03f, 0.04f, 0.04f), 0.006f, C.gold);   // its contacts
  }
}

} // namespace

bool buildMultitoolItem(const std::string& key, const TileSet& ts, VoxelModel& out) {
  static const SpriteInfo none;
  Kit K(ts, none);
  if (key.rfind("mt:", 0) == 0) {
    u32 seed; int cls, mk;
    if (!parseMultitoolModelKey(key, seed, cls, mk)) return false;
    buildTool(K, ts, seed, cls, mk);
  } else if (key.rfind("tm:", 0) == 0 && key.size() >= 8) {   // "tm:<tool|suit|ship>:<class>"
    const size_t c = key.find(':', 3);
    if (c == std::string::npos || c + 1 >= key.size()) return false;
    buildModule(K, ts, key.substr(3, c - 3), std::max(0, techClassOf(key[c + 1])));
  } else {
    const ItemDef* d = reg().item(key);
    const std::string k = d ? d->str("spaceModel") : std::string();
    if (k == "multitool") buildTool(K, ts, 0, CLS_C, 1);
    else if (k == "battery") buildBattery(K, ts);
    else if (k == "techmod") buildModule(K, ts, d->str("techModule", "tool"), CLS_C);
    else return false;
  }
  if (K.quads.empty()) return false;
  Kit::Finish f; f.sz = 1;
  K.finish(out, f);
  out.key = key;
  return true;
}

} // namespace dq
