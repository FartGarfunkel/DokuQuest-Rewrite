// ui/visor_hud.cpp — see visor_hud.h
#include "ui/visor_hud.h"
#include "ui/theme.h"
#include "sim/visor.h"
#include "sim/suit.h"
#include "sim/player.h"
#include "sim/level.h"
#include "sim/first_hour.h"
#include "core/registry.h"
#include "assets/tileset.h"
#include "assets/voxel_paint.h"
#include "client/app.h"
#include "client/session.h"
#include <imgui.h>
#include <algorithm>
#include <cmath>
#include <string>

namespace dq {
using namespace ui;

namespace {
// the helmet's look (its suit piece's: assets/suit_model.cpp), for the seal ring's colour
std::string helmetLook(const Player& p) {
  if (p.suit.empty() || p.suit[0].empty()) return {};
  const ItemDef* d = reg().item(p.suit[0].id);
  return d && d->props.contains("suit") && d->props["suit"].is_object() ? d->props["suit"].value("look", std::string()) : std::string();
}
u32 sealColour(const std::string& look) {   // (the suit looks' dark trim, as assets/suit_model.cpp paints them)
  if (look == "voidwalker") return IM_COL32(40, 42, 48, 255);
  if (look == "pathfinder") return IM_COL32(90, 70, 50, 255);
  if (look == "deepfarer") return IM_COL32(26, 30, 44, 255);
  if (look == "starborn") return IM_COL32(70, 60, 96, 255);
  return IM_COL32(84, 88, 96, 255);
}
ImU32 shade(u32 c, float k, int a = 255) {
  const int r = std::clamp((int)((c & 255) * k), 0, 255), g = std::clamp((int)(((c >> 8) & 255) * k), 0, 255), b = std::clamp((int)(((c >> 16) & 255) * k), 0, 255);
  return IM_COL32(r, g, b, a);
}
u32 hash2(int x, int y) { u32 h = (u32)x * 374761393u + (u32)y * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; return h ^ (h >> 16); }

// the visor's opening: a rounded rectangle inset from the screen's edges, rounder low down (the jaw of the helmet)
struct Opening {
  float x0, y0, x1, y1, rTop, rBot;
  // the distance outside the opening (negative inside), px
  float outside(float px, float py) const {
    const float cx = (x0 + x1) * 0.5f, cy = (y0 + y1) * 0.5f, hx = (x1 - x0) * 0.5f, hy = (y1 - y0) * 0.5f;
    const float r = py > cy ? rBot : rTop;
    const float qx = std::fabs(px - cx) - hx + r, qy = std::fabs(py - cy) - hy + r;
    return std::hypot(std::max(qx, 0.f), std::max(qy, 0.f)) + std::min(std::max(qx, qy), 0.f) - r;
  }
};

struct VisorSway { float yaw = 0, pitch = 0, ox = 0, oy = 0, phase = 0; double at = -1; bool seen = false; };
VisorSway& sway() { static VisorSway s; return s; }
}  // namespace

bool visorHudOn(GameSession& s) {
  if (!s.player || s.viewMode != 0) return false;
  const Player& p = *s.player;
  if (p.dead || p.sleeping || p.scoping) return false;
  return suitOf(p).airMax > 0;
}

// (the first column whose centre is at or past W - reach is ceil((W - reach) / px - 0.5); never one behind gx: the old
// floor((W - reach) / px) - 1 landed back inside the middle whenever that fraction was over a half, and the walk went round
// the same column for ever — the game froze as a helmet went on)
int visorSkipTo(float W, float reach, float px, int gx) {
  int first = (int)std::ceil((W - reach) / px - 0.5f);
  while ((first + 0.5f) * px < W - reach) first++;   // (float rounding)
  return std::max(gx, first - 1);
}

extern float g_minimapBottom;   // (ui/hud.cpp: where the minimap ends, 0 when it doesn't show)
void drawObjective(GameSession& s, ImDrawList* dl, float W, float H, float z, bool visor, float ox, float oy, float top) {
  if (!s.player || !s.level || s.app.topScreen()) return;
  static Objective o; static double at = -1;   // (read twice a second: it changes when the bags or the ship do)
  if (at < 0 || s.app.time - at > 0.5 || s.app.time < at) { o = shipObjective(*s.level, *s.player); at = s.app.time; }
  if (!o.on || o.head.empty()) return;
  const float wrap = std::min(W * 0.3f, 560 * z);
  const ImVec2 hs = textSize(F_SMALL, o.head.c_str()), ls = textSize(F_SMALL, o.line.c_str(), wrap);
  const float w = std::max(hs.x, ls.x), h = hs.y + 4 * z + ls.y;
  const float y0 = std::max(top, g_minimapBottom > 0 ? g_minimapBottom + 8 * z : 0.f) + oy;
  const ImVec2 q(W - w - (visor ? 0.f : 14 * z) + ox, y0 + (visor ? 0.f : 12 * z));
  if (visor) {   // (on the glass: the readout's cyan, a bracket down its side)
    const ImU32 CYAN = IM_COL32(130, 222, 242, 235), DIM = IM_COL32(130, 222, 242, 170), outline = IM_COL32(0, 12, 20, 150);
    dl->AddLine(ImVec2(q.x - 8 * z, q.y), ImVec2(q.x - 8 * z, q.y + h), DIM, 2 * z);
    textOutline(dl, F_SMALL, q, CYAN, o.head.c_str(), 1 * z, outline);
    text(dl, F_SMALL, ImVec2(q.x + 1 * z, q.y + hs.y + 5 * z), IM_COL32(0, 12, 20, 160), o.line.c_str(), wrap);
    text(dl, F_SMALL, ImVec2(q.x, q.y + hs.y + 4 * z), DIM, o.line.c_str(), wrap);
  } else {
    dl->AddRectFilled(ImVec2(q.x - 10 * z, q.y - 6 * z), ImVec2(q.x + w + 10 * z, q.y + h + 6 * z), IM_COL32(0, 0, 0, 120), 3 * z);
    dl->AddRectFilled(ImVec2(q.x - 10 * z, q.y - 6 * z), ImVec2(q.x - 7 * z, q.y + h + 6 * z), IM_COL32(232, 190, 90, 220));
    text(dl, F_SMALL, q, IM_COL32(240, 206, 120, 255), o.head.c_str());
    text(dl, F_SMALL, ImVec2(q.x, q.y + hs.y + 4 * z), col::text, o.line.c_str(), wrap);
  }
}

void drawVisor(GameSession& s, ImDrawList* dl, float W, float H, float z, bool hudHidden) {
  if (!visorHudOn(s)) { sway().seen = false; return; }
  Player& p = *s.player;
  App& a = s.app;
  const double now = a.time;
  // ---- the helmet's own sway: the readout lags a little behind your look and rides your step (the reference's helmet:
  // a lag of 0.02 of the view, at most 0.05, a bob of 0.02 walking)
  VisorSway& sw = sway();
  const float dt = sw.at < 0 ? 0.f : (float)std::clamp(now - sw.at, 0.0, 0.1);
  sw.at = now;
  if (!sw.seen) { sw.yaw = p.yaw; sw.pitch = p.pitch; sw.seen = true; }
  float dyaw = std::remainder(p.yaw - sw.yaw, TAU); if (!std::isfinite(dyaw)) dyaw = 0;   // (wrapped once: a loop on a huge yaw never ended)
  const float dpitch = p.pitch - sw.pitch;
  sw.yaw = p.yaw; sw.pitch = p.pitch;
  const float tx = std::clamp(dyaw * 0.9f * W, -0.05f * W, 0.05f * W), ty = std::clamp(dpitch * 0.9f * H, -0.05f * H, 0.05f * H);
  const float follow = 1 - std::exp(-dt * 9.f);
  sw.ox += (tx - sw.ox) * follow; sw.oy += (ty - sw.oy) * follow;
  const float speed = std::hypot(p.vel.x, p.vel.z);
  if (p.onGround && speed > 0.5f) sw.phase += dt * speed * 1.9f;
  const float bob = p.onGround ? std::sin(sw.phase) * 0.02f * H * std::min(1.f, speed / 4.3f) * 0.25f : 0.f;
  const float OX = std::clamp(sw.ox, -0.05f * W, 0.05f * W), OY = std::clamp(sw.oy, -0.05f * H, 0.05f * H) + bob;

  // ---- the rim: the helmet's padded lining round the visor (the pack's grey wool, texel for texel, in the helmet's shade),
  // the seal ring where the glass meets it
  const Opening O{W * 0.018f, H * 0.03f, W * (1 - 0.018f), H * (1 - 0.045f), H * 0.16f, H * 0.24f};
  const TileSet& ts = a.tiles;
  int wool = reg().tile("gray_wool"); if (wool < 0) wool = reg().tile("black_wool");
  const int S = std::max(1, ts.size);
  const u32 seal = sealColour(helmetLook(p));
  const float px = std::max(4.f, std::round(H / 150.f));   // (a texel of the lining)
  const int nx = (int)std::ceil(W / px), ny = (int)std::ceil(H / px);
  const float reach = std::max(O.rBot, O.rTop) + std::max(O.x0, H - O.y1) + px;
  for (int gy = 0; gy < ny; gy++) {
    const float cy = (gy + 0.5f) * px;
    for (int gx = 0; gx < nx; gx++) {
      const float cx = (gx + 0.5f) * px;
      if (cx > reach && cx < W - reach && cy > reach && cy < H - reach) { gx = visorSkipTo(W, reach, px, gx); continue; }   // (the middle: nothing)
      const float d = O.outside(cx, cy);
      if (d < 0) continue;
      const int k = (int)(d / px);   // (texels out from the glass)
      ImU32 c;
      if (k == 0) c = shade(seal, 0.95f);                          // the seal ring, catching a little light
      else if (k == 1) c = shade(seal, 0.55f);
      else {
        u32 t = wool >= 0 ? tileVoxel(ts, wool, ((gx % S) + S) % S, ((gy % S) + S) % S) : 0u;
        if (!t) t = IM_COL32(110, 112, 118, 255);
        const float fall = 0.42f + 0.1f * std::min(1.f, (k - 2) / 5.f) + ((hash2(gx, gy) & 7) - 3.5f) * 0.006f;   // (in the helmet's shadow)
        c = shade(t, fall);
      }
      dl->AddRectFilled(ImVec2(gx * px, gy * px), ImVec2((gx + 1) * px, (gy + 1) * px), c);
    }
  }
  // ---- the glass: a faint tint of the visor's own colour, a reflection across a top corner, a few scuffs, a breath of
  // condensation along its foot (all faint: the view stays clear)
  dl->AddRectFilled(ImVec2(O.x0, O.y0), ImVec2(O.x1, O.y1), IM_COL32(150, 205, 225, 9), O.rTop);
  {
    const ImVec2 a0(W * 0.12f, O.y0 + 2), a1(W * 0.21f, O.y0 + 2), a2(W * 0.07f, H * 0.36f), a3(W * 0.035f, H * 0.33f);
    dl->AddQuadFilled(a0, a1, a2, a3, IM_COL32(236, 244, 250, 10));
    const ImVec2 b0(W * 0.225f, O.y0 + 2), b1(W * 0.245f, O.y0 + 2), b2(W * 0.09f, H * 0.39f), b3(W * 0.08f, H * 0.38f);
    dl->AddQuadFilled(b0, b1, b2, b3, IM_COL32(236, 244, 250, 14));
  }
  for (int i = 0; i < 5; i++) {   // scuffs, fixed on the glass
    const u32 h = hash2(i, 77);
    const float x = W * (0.62f + (h % 1000) / 1000.f * 0.3f), y = H * (0.66f + ((h >> 10) % 1000) / 1000.f * 0.22f);
    const float len = W * (0.012f + ((h >> 20) % 100) / 100.f * 0.025f), ang = -0.35f + ((h >> 4) % 100) / 100.f * 0.5f;
    dl->AddLine(ImVec2(x, y), ImVec2(x + std::cos(ang) * len, y + std::sin(ang) * len), IM_COL32(230, 238, 245, 22), std::max(1.f, z));
  }
  for (int i = 0; i < 46; i++) {   // condensation: fine beads low on the glass, thickest at its foot
    const u32 h = hash2(i, 191);
    const float x = O.x0 + O.rBot * 0.6f + (h % 1000) / 1000.f * (O.x1 - O.x0 - O.rBot * 1.2f);
    const float up = ((h >> 10) % 1000) / 1000.f; const float y = O.y1 - 2 - up * up * H * 0.05f;
    dl->AddCircleFilled(ImVec2(x, y), std::max(1.f, z * (0.8f + ((h >> 20) % 3) * 0.4f)), IM_COL32(220, 232, 240, (int)(26 - up * 14)));
  }
  if (hudHidden) return;

  // ---- the readout on the glass (sim/visor.h)
  drawObjective(s, dl, O.x1 - O.rTop * 0.55f, H, z, true, OX, OY, O.y0 + H * 0.05f);   // (the objective, top right in from the curve)
  const VisorReadout r = visorReadout(s.level.get(), p, now);
  const ImU32 CYAN = IM_COL32(130, 222, 242, 235), AMBER = IM_COL32(255, 186, 84, 240), RED = IM_COL32(244, 96, 72, 245), DIM = IM_COL32(130, 222, 242, 60);
  auto bandCol = [&](O2Band b) { return b == O2_RED ? RED : b == O2_AMBER ? AMBER : CYAN; };
  const ImU32 outline = IM_COL32(0, 12, 20, 150);
  // the cluster low on the right of the glass, in from the visor's curve (the left is the game's words and hints)
  const float bx = O.x1 - O.rBot * 0.5f - 262 * z + OX, by = O.y1 - H * 0.2f + OY;
  float y = by;
  {   // O2: its ten cells, its seconds (and the reserve's)
    textOutline(dl, F_MID, ImVec2(bx, y), bandCol(r.band), "O2", 1 * z, outline);
    const float cx = bx + 30 * z, cw = 13 * z, ch = 9 * z, gap = 3 * z;
    const int lit = (int)std::ceil(r.air * 10 - 1e-3f);
    for (int i = 0; i < 10; i++) {
      const ImVec2 c0(cx + i * (cw + gap), y + 3 * z), c1(c0.x + cw, c0.y + ch);
      const bool on = i < lit && r.lit;
      dl->AddRectFilled(c0, c1, on ? bandCol(r.band) : DIM, 1.5f * z);
      if (r.line && i == (int)std::fmod(now * 6, 10.0)) dl->AddRect(c0, c1, IM_COL32(235, 250, 255, 220), 1.5f * z, 0, 1 * z);   // (filling on the line)
    }
    std::string t = std::to_string((int)std::ceil(r.airSecs)) + "s";
    if (r.reserve > 0) t += "  +" + std::to_string((int)std::ceil(r.reserve)) + "s";
    textOutline(dl, F_SMALL, ImVec2(cx + 10 * (cw + gap) + 6 * z, y + 2 * z), bandCol(r.band), t.c_str(), 1 * z, outline);
    y += 20 * z;
  }
  {   // the line, the visor, the air out here
    std::string t = r.line ? "LINE \xC2\xB7 " + (r.lineName.empty() ? std::string("ON") : r.lineName) : std::string("TANK");
    t += std::string("   \xC2\xB7   ") + (r.sealed ? "SEALED" : "VISOR OPEN");
    textOutline(dl, F_SMALL, ImVec2(bx, y), CYAN, t.c_str(), 1 * z, outline);
    y += 16 * z;
    if (!r.place.empty()) {
      const std::string q = "AIR OUT  " + r.place;
      textOutline(dl, F_SMALL, ImVec2(bx, y), r.place == "BREATHABLE" ? CYAN : r.place == "THIN" ? AMBER : RED, q.c_str(), 1 * z, outline);
      y += 16 * z;
    }
  }
  if (r.pack) {   // the jetpack: its charge (amber; red when too low to light), dampening while adrift
    y += 4 * z;
    const ImU32 jc = r.packLow ? RED : AMBER;
    textOutline(dl, F_SMALL, ImVec2(bx, y), jc, "JET", 1 * z, outline);
    const float cx = bx + 30 * z, bw = 10 * (16 * z) - 3 * z, bh = 6 * z;
    dl->AddRectFilled(ImVec2(cx, y + 4 * z), ImVec2(cx + bw, y + 4 * z + bh), IM_COL32(255, 186, 84, 50), 1.5f * z);
    if (r.packFrac > 0) dl->AddRectFilled(ImVec2(cx, y + 4 * z), ImVec2(cx + bw * r.packFrac, y + 4 * z + bh), jc, 1.5f * z);
    if (r.packFiring) dl->AddRect(ImVec2(cx - 1, y + 3 * z), ImVec2(cx + bw + 1, y + 5 * z + bh), IM_COL32(255, 230, 190, 200), 1.5f * z);
    y += 16 * z;
    if (r.adrift) {
      const std::string d = std::string(p.dampOff ? "DAMPENING OFF \xC2\xB7 DRIFT" : "DAMPENING ON") + strFormat("   %.1f m/s", glm::length(p.vel));
      textOutline(dl, F_SMALL, ImVec2(bx, y), p.dampOff ? AMBER : CYAN, d.c_str(), 1 * z, outline);
    }
  }
  if (!r.warn.empty()) {   // the warning across the top of the glass, swelling with the suit's chime
    const ImU32 wc = r.warn == "TOXIC AIR" ? AMBER : RED;
    const int al = (int)(255 * r.warnGlow);
    const ImVec2 ts = textSize(F_H3, r.warn.c_str());
    const ImVec2 at(W * 0.5f - ts.x * 0.5f + OX, O.y0 + H * 0.07f + OY);
    textOutline(dl, F_H3, at, (wc & 0x00FFFFFF) | ((u32)al << 24), r.warn.c_str(), 1.5f * z, outline);
    const float lx = 26 * z;   // (brackets either side)
    dl->AddLine(ImVec2(at.x - lx, at.y + ts.y * 0.5f), ImVec2(at.x - 8 * z, at.y + ts.y * 0.5f), (wc & 0x00FFFFFF) | ((u32)(al * 0.7f) << 24), 2 * z);
    dl->AddLine(ImVec2(at.x + ts.x + 8 * z, at.y + ts.y * 0.5f), ImVec2(at.x + ts.x + lx, at.y + ts.y * 0.5f), (wc & 0x00FFFFFF) | ((u32)(al * 0.7f) << 24), 2 * z);
  }
}

} // namespace dq
