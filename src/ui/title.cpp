// ui/title.cpp — the title screen: space where you last were (render/menu_scene.h: the world from orbit, the station,
// your ship), the name across the top in the heading font with a cyan glow and the old splash line by it, the menu as
// tabs of the tablet's glass stacked low on the left (the pad: up / down, A; Start opens Single Player), where you are
// and the version (What's new) low on the right.
#include "ui/ui.h"
#include "ui/theme.h"
#include "client/app.h"
#include "client/session.h"
#include "render/menu_scene.h"
#include "render/sky.h"
#include "render/gl.h"
#include "common/noise.h"
#include "sim/rules.h"
#include <imgui.h>

namespace dq {

static const char* const SPLASHES[] = {
  "Removed Herobrine!", "Now called DokuQuest!", "Now with weather!", "Listen to the caves...", "Wear a cape!", "Pet the wolf!", "Mind the puddles!", "Now with redstone!", "Minecarts!", "Swim like a fish!", "Lanterns sway in the wind!",
  "Hearts, not hunger!", "Graves keep your stuff!", "Pistons push!", "Saplings plant themselves!", "Grass creeps!",
  "Mind the creepers!", "Build a windmill!", "Tame a moa!", "Brew a potion!", "Mine deeper!",
  "Made with WebGL!", "100% voxels!", "Alpha!", "The Ember Depths await!", "//wand!", "Now as an AppImage!",
  "Dragons are coming!", "Better than ever?", "Punch a tree!", "Blocky grass!", "Water flows by itself!",
  "Works offline!", "Couch co-op!", "Sail the seas!", "Windmills!", "Mind the Cinder Golem!", "Splash!",
};

// rotate + scale the vertices added to a draw list since `start` around `c` (the bouncing splash)
static void transformVerts(ImDrawList* dl, int start, ImVec2 c, float ang, float k) {
  float cs = std::cos(ang), sn = std::sin(ang);
  for (int i = start; i < dl->VtxBuffer.Size; i++) {
    ImVec2& p = dl->VtxBuffer[i].pos; float x = (p.x - c.x) * k, y = (p.y - c.y) * k;
    p = ImVec2(c.x + x * cs - y * sn, c.y + x * sn + y * cs);
  }
}

// the title's tab: a pane of the tablet's glass reaching in from the left edge, its right end cut on a slant, a lit cyan
// strip along the cut; under the pointer or the pad's highlight it slides out, brighter, its edge glowing
static bool glassTab(const char* label, ImVec2 p, float w, float h, float slide, float z, bool& hot) {
  using namespace ui;
  ImGui::SetCursorScreenPos(p);
  const bool hit = ImGui::InvisibleButton(label, ImVec2(w + slide + h * 0.5f, h), ImGuiButtonFlags_EnableNav);
  hot = ImGui::IsItemHovered() || (ImGui::IsItemFocused() && (navVisible() || app().input.usingPad()));   // (the pad's first highlight shows before any move)
  const bool held = ImGui::IsItemActive();
  ImDrawList* dl = ImGui::GetWindowDrawList();
  const float x0 = p.x - 2 * z, x1 = p.x + w + slide, cut = h * 0.42f, y0 = p.y, y1 = p.y + h;
  const ImVec2 pane[4] = {ImVec2(x0, y0), ImVec2(x1 + cut, y0), ImVec2(x1, y1), ImVec2(x0, y1)};
  dl->AddConvexPolyFilled(pane, 4, hot ? IM_COL32(30, 100, 180, 205) : IM_COL32(8, 44, 96, 170));
  dl->AddRectFilledMultiColor(ImVec2(x0, y0 + 1), ImVec2(x1, y0 + h * 0.45f), IM_COL32(150, 215, 255, hot ? 46 : 24), IM_COL32(150, 215, 255, hot ? 46 : 24), IM_COL32(150, 215, 255, 0), IM_COL32(150, 215, 255, 0));
  // the lit strip along the cut, and the edge round the pane (a glow under the highlight)
  const ImVec2 strip[4] = {ImVec2(x1 + cut + 3 * z, y0), ImVec2(x1 + cut + 9 * z, y0), ImVec2(x1 + 9 * z, y1), ImVec2(x1 + 3 * z, y1)};
  dl->AddConvexPolyFilled(strip, 4, hot ? IM_COL32(170, 240, 255, 255) : IM_COL32(110, 210, 255, 190));
  if (hot) for (int g = 3; g >= 1; g--) dl->AddPolyline(pane, 4, IM_COL32(120, 230, 255, 30 + 15 * (3 - g)), ImDrawFlags_Closed, (1.2f + g * 2.2f) * z);
  dl->AddPolyline(pane, 4, hot ? IM_COL32(170, 238, 255, 235) : IM_COL32(90, 180, 240, 150), ImDrawFlags_Closed, std::max(1.f, 1.1f * z));
  std::string t = label; const size_t hh = t.find("##"); if (hh != std::string::npos) t.resize(hh);
  const ImVec2 ts = textSize(F_BIG, t.c_str());
  const ImVec2 tp(std::round(p.x + 14 * z + slide * 0.6f), std::round(y0 + (h - ts.y) * 0.5f + (held ? 1 : 0)));
  text(dl, F_BIG, tp + ImVec2(1, 1) * std::max(1.f, z), IM_COL32(0, 14, 34, 200), t.c_str());
  text(dl, F_BIG, tp, hot ? IM_COL32(255, 255, 255, 255) : GLASS_TEXT, t.c_str());
  if (hit) playClick();
  return hit;
}

class TitleScreen;
static TitleScreen* g_title = nullptr;   // (the title open now: its view drawn behind the menus over it)
class TitleScreen : public Screen {
public:
  ~TitleScreen() override { if (g_title == this) g_title = nullptr; }
  const char* id() const override { return "title"; }
  bool showsWorld() const override { return false; }
  bool pausesGame() const override { return false; }
  std::string splash;
  MenuScene scene;   // space where you last were (render/menu_scene.h)
  float slide[6] = {};
  bool focusPending = true, newsChecked = false; double newsAt = -1;
  void onOpen(App& a) override {
    g_title = this;
    splash = SPLASHES[(size_t)(unixMillis() / 7) % (sizeof SPLASHES / sizeof SPLASHES[0])];
    if (!a.session) {
      MenuPlace mp = lastMenuPlace(a.savesDir(), a.settings.playerName);
      if (const char* w = std::getenv("DQ_MENU_PLACE"); w && *w) {   // (shots: "moon", "station", "ship"; "station@0.25": a quarter of the way through the day)
        std::string ws = w; LevelInfo li = mp.info;
        if (const size_t at = ws.find('@'); at != std::string::npos) { li.time = std::atof(ws.c_str() + at + 1) * DAY_LEN; ws.resize(at); }
        MenuPlace o = menuPlaceNamed(ws, li); o.world = mp.world; o.folder = mp.folder; mp = o;
      }
      scene.start(mp, a.height > 0 ? (float)a.width / a.height : 16.f / 9.f);
    }
    newsCheck(a);
  }
  std::string versionText() const {
    std::string v = DQ_VERSION; size_t p = v.find("-alpha"); if (p != std::string::npos) v.erase(p, 6);
    return "DokuQuest Alpha v" + v + " \xC2\xB7 What's new";
  }
  // The first time a new version runs, the title screen opens its notes once (players new to the game just get the "New" tag)
  void newsCheck(App& a) {
    std::string seen = a.settings.extra.value("seenVersion", "");
    if (seen == DQ_VERSION || a.args.smokeFrames > 0 || !a.args.screen.empty()) return;
    bool played = !seen.empty() || a.settings.extra.value("played", false);
    if (played) newsAt = a.time + 0.4;
  }
  void markSeen(App& a) { a.settings.extra["seenVersion"] = DQ_VERSION; a.settings.save(); }
  void update(App& a, double) override {
    if (newsAt > 0 && a.time >= newsAt && a.topScreen() == this) { newsAt = -1; markSeen(a); a.pushScreen(makeNewsScreen()); }
    if (a.topScreen() == this && a.input.pressed(Act::MenuStart)) uiDefer([](App& app) { app.pushScreen(makeWorldsScreen()); });
  }
  void draw(App& a) override {
    using namespace ui;
    if (!a.session) scene.render(a);
    float z = Z(), W = (float)a.width, H = (float)a.height;
    ImDrawList* bg = ImGui::GetBackgroundDrawList();
    if (a.session || !scene.ok()) bg->AddRectFilled(ImVec2(0, 0), ImVec2(W, H), col::rgb(0x05070d));
    // a soft shade low on the left, so the tabs read over a bright world
    bg->AddRectFilledMultiColor(ImVec2(0, H * 0.45f), ImVec2(W * 0.5f, H), IM_COL32(0, 6, 18, 0), IM_COL32(0, 6, 18, 0), IM_COL32(0, 6, 18, 0), IM_COL32(0, 6, 18, 120));
    if (a.topScreen() != this) return;
    ImGui::SetNextWindowPos(ImVec2(0, 0)); ImGui::SetNextWindowSize(ImVec2(W, H));
    ImGui::Begin("##title", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float uvw = W / z / 100.f, uvh = H / z / 100.f;
    // ---- the name across the top: the heading font, "Doku" in the tablet's amber, "Quest" in its cool white, a cyan glow
    {
      const float k = clampv(std::min(12.f * uvw, 15.f * uvh), 40.f, 132.f) / fontPx(F_HUGE);
      const char* w1 = "Doku"; const char* w2 = "Quest";
      const ImVec2 s1 = textSize(F_HUGE, w1, 0, k), s2 = textSize(F_HUGE, w2, 0, k);
      const float tw = s1.x + s2.x, y = std::round(std::max(10 * z, H * 0.05f));
      const ImVec2 p1(std::round((W - tw) * 0.5f), y), p2(p1.x + s1.x, y);
      const float g = std::max(1.f, 1.9f * z);
      for (int r = 3; r >= 1; r--) for (int i = 0; i < 8; i++) {   // (the glow: the letters spread out round themselves, faint)
        const float ang = i * PI / 4, d = g * r * 1.7f;
        const ImVec2 o(std::cos(ang) * d, std::sin(ang) * d);
        const ImU32 c = IM_COL32(90, 200, 255, 12 + 7 * (3 - r));
        text(dl, F_HUGE, p1 + o, c, w1, 0, k); text(dl, F_HUGE, p2 + o, c, w2, 0, k);
      }
      const ImVec2 sh(0, std::max(2.f, 3 * z));
      text(dl, F_HUGE, p1 + sh, IM_COL32(0, 10, 28, 230), w1, 0, k); text(dl, F_HUGE, p2 + sh, IM_COL32(0, 10, 29, 230), w2, 0, k);   // (each word's own shadow: read as such)
      text(dl, F_HUGE, p1, IM_COL32(255, 217, 135, 255), w1, 0, k); text(dl, F_HUGE, p2, IM_COL32(232, 244, 255, 255), w2, 0, k);
      // a lit rule under it, fading at its ends
      const float ry = y + s1.y * 0.96f, rw = tw * 0.62f, cx = W * 0.5f, rh = std::max(1.f, 1.5f * z);
      dl->AddRectFilledMultiColor(ImVec2(cx - rw * 0.5f, ry), ImVec2(cx, ry + rh), IM_COL32(120, 230, 255, 0), IM_COL32(120, 230, 255, 220), IM_COL32(120, 230, 255, 220), IM_COL32(120, 230, 255, 0));
      dl->AddRectFilledMultiColor(ImVec2(cx, ry), ImVec2(cx + rw * 0.5f, ry + rh), IM_COL32(120, 230, 255, 220), IM_COL32(120, 230, 255, 0), IM_COL32(120, 230, 255, 0), IM_COL32(120, 230, 255, 220));
      // the splash, the old game's way: a line by the name, tipped and pulsing
      const float fs = clampv(2.f * uvw, 12.f, 20.f) / fontPx(F_BIG);
      const ImVec2 ts = textSize(F_BIG, splash.c_str(), 0, fs);
      const ImVec2 br(p2.x + s2.x * 1.02f, y + s1.y * 1.1f), sp(br.x - ts.x, br.y - ts.y);
      const int start = dl->VtxBuffer.Size;
      textShadow(dl, F_BIG, sp, IM_COL32(255, 217, 135, 255), splash.c_str(), ImVec2(1, 1) * std::max(1.f, z), IM_COL32(40, 22, 0, 220), 0, fs);
      float ph = std::fmod((float)a.time, 1.1f) / 0.55f; float tt = ph < 1 ? ph : 2 - ph; tt = tt * tt * (3 - 2 * tt);
      transformVerts(dl, start, ImVec2(sp.x + ts.x * 0.5f, sp.y + ts.y * 0.5f), -14.f * PI / 180.f, 1 + 0.06f * tt);
    }
    // ---- the tabs, stacked low on the left, each a little shorter than the one over it
    static const char* const TABS[6] = {"Single Player", "Multiplayer", "Players & Skins", "How to Play", "Options", "Quit Game"};
    const float th = std::round(clampv(5.2f * uvh, 30.f, 44.f) * z), gap = std::round(5 * z);
    float wMax = 0; for (const char* t : TABS) wMax = std::max(wMax, textSize(F_BIG, t).x);
    const float w0 = std::max(wMax + 5 * 14 * z + 40 * z, std::min(W * 0.26f, 300 * z));
    float y = std::round(H - 6 * (th + gap) - 18 * z);
    int act = -1;
    for (int i = 0; i < 6; i++) {
      if (i == 0 && focusPending && a.input.padCount() > 0) { ImGui::SetKeyboardFocusHere(); ImGui::SetNavCursorVisible(true); }
      if (a.input.padCount() > 0) focusPending = false;   // a pad picked up later still gets its highlight
      ImGui::PushID(i);
      ImGui::PushStyleColor(ImGuiCol_NavCursor, IM_COL32(0, 0, 0, 0));   // (the tab's own glow is the highlight)
      bool hot = false;
      if (glassTab(TABS[i], ImVec2(0, y), w0 - i * 14 * z, th, slide[i], z, hot)) act = i;
      ImGui::PopStyleColor();
      slide[i] += ((hot ? 16 * z : 0) - slide[i]) * std::min(1.f, (float)a.dt * 12);
      ImGui::PopID();
      y += th + gap;
    }
    switch (act) {
      case 0: a.pushScreen(makeWorldsScreen()); break;
      case 1: a.pushScreen(makeMultiplayerScreen()); break;
      case 2: a.pushScreen(makePlayersScreen()); break;
      case 3: a.pushScreen(makeHowToScreen()); break;
      case 4: a.pushScreen(makeOptionsScreen()); break;
      case 5: a.quit = true; break;
      default: break;
    }
    // ---- low on the right: where this is, and the version (What's new)
    std::string ver = versionText();
    bool isNew = a.settings.extra.value("seenVersion", "") != DQ_VERSION;
    ImVec2 vs = textSize(F_BODY, ver.c_str());
    const float newW = isNew ? textSize(F_SMALL, "New").x + 18 * z : 0;
    const float hintLift = a.input.usingPad() ? textSize(F_SMALL, "Ag").y + 22 * baseZoom() : 0;   // (over the pad's button hints, ui/theme.cpp drawPadHints)
    ImVec2 vp(std::round(W - 12 * z - vs.x - newW), std::round(H - 10 * z - vs.y - hintLift));
    ImGui::SetCursorScreenPos(vp);
    bool vClick = ImGui::InvisibleButton("##version", vs);
    bool vHot = ImGui::IsItemHovered() || (ImGui::IsItemFocused() && (navVisible() || a.input.usingPad()));
    text(dl, F_BODY, vp, vHot ? IM_COL32(255, 255, 255, 255) : GLASS_DIM, ver.c_str());
    if (vHot) dl->AddLine(ImVec2(vp.x, vp.y + vs.y), ImVec2(vp.x + vs.x, vp.y + vs.y), GLASS_CYAN, 1 * z);
    if (isNew) {
      ImVec2 tp(vp.x + vs.x + 8 * z, vp.y); ImVec2 ts = textSize(F_SMALL, "New");
      glassKey(dl, tp, tp + ImVec2(ts.x + 10 * z, vs.y), true, false, 3 * z);
      text(dl, F_SMALL, tp + ImVec2(5 * z, (vs.y - ts.y) * 0.5f), GLASS_TEXT, "New");
    }
    if (vClick) { ui::playClick(); markSeen(a); a.pushScreen(makeNewsScreen()); }
    if (scene.ok() && !a.session) {
      const MenuPlace& mp = scene.place();
      const std::string c = mp.caption, w = mp.world.empty() ? std::string("A new journey") : mp.world;
      const ImVec2 cs = textSize(F_BIG, c.c_str()), ws = textSize(F_MID, w.c_str());
      const float cy = vp.y - 10 * z - ws.y - cs.y, right = W - 12 * z;
      dl->AddRectFilled(ImVec2(right - std::max(cs.x, ws.x), cy - 6 * z), ImVec2(right, cy - 6 * z + std::max(1.f, 1.2f * z)), IM_COL32(110, 210, 255, 170));
      text(dl, F_BIG, ImVec2(std::round(right - cs.x), std::round(cy)), GLASS_TEXT, c.c_str());
      text(dl, F_MID, ImVec2(std::round(right - ws.x), std::round(cy + cs.y + 2 * z)), IM_COL32(255, 217, 135, 230), w.c_str());
    }
    ImGui::End();
  }
};

std::unique_ptr<Screen> makeTitleScreen() { return std::make_unique<TitleScreen>(); }
void drawTitleBackdrop(App& a) {
  if (!g_title || a.session || a.topScreen() == g_title || !g_title->scene.ok()) return;
  g_title->scene.render(a);
}

} // namespace dq
