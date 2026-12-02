// ui/theme.h — the look of styles.css in Dear ImGui: Doku panels (dirt-textured body, planks header,
// Jersey 15 titles), the classic grey menu buttons, .btn buttons, sunk inventory slots, item icons with
// counts and durability bars, the HUD sprites (hearts, shields, bubbles), text with pixel shadows.
// Sizes are CSS pixels times the interface zoom Z() (settings.guiScale: "auto" or a percentage;
// auto is 100% on 1080p, 125% on 2K, 150% on 3K, 200% on 4K — common/ui_scale.h).
#pragma once
#include "common/common.h"
#include "core/itemstack.h"
#include <imgui.h>

namespace dq {
class App;
namespace ui {

// ---- palette (:root and .inv variables) ----
namespace col {
constexpr ImU32 rgb(u32 hex, u8 a = 255) { return IM_COL32((hex >> 16) & 255, (hex >> 8) & 255, hex & 255, a); }
// menus in the classic greys (the launcher's Options tab): white-grey text, grey labels, black lines, its yellow highlight
constexpr ImU32 ink = rgb(0x0f0f0f), panel2 = rgb(0x2a2a2a), slot = rgb(0x221c17), slotHi = rgb(0x3a3027), line = rgb(0x3f3f3f),
  lineHi = rgb(0x8a8a8a), text = rgb(0xe0e0e0), muted = rgb(0xa0a0a0), ember = rgb(0xffffa0), emberDeep = rgb(0xa0a040), heart = rgb(0xe5484d),
  xp = rgb(0x9bd34a), frost = rgb(0x8fe3ff), gold = rgb(0xe2b84f), epic = rgb(0xc88cff), bad = rgb(0xff6b5e),
  pn = rgb(0x2b2520), pnHi = rgb(0x6d5a47), pnLo = rgb(0x0c0907), sl = rgb(0x17130f), slHi = rgb(0x3c3128), slLo = rgb(0x050403),
  ink2 = rgb(0xe0e0e0), dim = rgb(0x909090), white = IM_COL32_WHITE, black = IM_COL32_BLACK;
}

enum FontId { F_SMALL, F_BODY, F_MID, F_BTN, F_BIG, F_H3, F_DISP, F_TITLE, F_HUGE, F_MONO, F_COUNT };
// F_SMALL 12.5 · F_BODY 15 · F_MID 13 · F_BTN 17 · F_BIG 20 (Pixelify) · F_H3 24 · F_DISP 32 · F_TITLE 56 · F_HUGE 84 (Jersey) · F_MONO 12
ImFont* font(FontId f);
float fontPx(FontId f);            // the CSS size the font stands for (before zoom)
float Z();                         // interface zoom (hud.js uiZoomFor)
inline float px(float cssPx) { return cssPx * Z(); }

void beginFrame(App& a);           // fonts at the current zoom (rebuilds the atlas when it changes), pad → ImGui nav
void feedNav(App& a);              // the active input source's controller(s) -> ImGui nav keys (current ImGui context)
float baseZoom();                  // interface zoom of the whole window (Z() while a split-screen viewport shrinks it)
float guiScaleRelative(const App& a);   // Options → GUI Scale against Auto for this window (1 at Auto; 1.5 at 150% where Auto is 100%)
// the tablet's pages (ui/book_ui.cpp): their zoom for a picture of the glass W x H window pixels. Auto: the page as tall as
// TABLET_DESIGN_H design pixels; GUI Scale's steps scale that; Text Size grows the writing. Never so large that the pages'
// writing has less than TABLET_FIT_W x TABLET_FIT_H to lay out in (the size every page is laid out for), never so small the
// body writing is under TABLET_MIN_TEXT_PX.
constexpr float TABLET_DESIGN_H = 920.f, TABLET_FIT_H = 600.f, TABLET_MIN_TEXT_PX = 12.f;   // (heights of the glass: the spread)
float tabletZoom(float W, float H, float guiRel, float textK);
void localZoom(float k);           // split screen: scale the interface for a smaller viewport (1 = normal); call before NewFrame, undo with localZoom(1)
void init(App& a);                 // style, sprites; after App::initImGui
bool navVisible();                 // keyboard / controller focus is being shown

// text
ImVec2 textSize(FontId f, const char* t, float wrap = 0, float scale = 1);
void text(ImDrawList* dl, FontId f, ImVec2 pos, ImU32 c, const char* t, float wrap = 0, float scale = 1);
void textShadow(ImDrawList* dl, FontId f, ImVec2 pos, ImU32 c, const char* t, ImVec2 off, ImU32 shadow, float wrap = 0, float scale = 1);
void textOutline(ImDrawList* dl, FontId f, ImVec2 pos, ImU32 c, const char* t, float w, ImU32 outline, float scale = 1);
void textCentered(ImDrawList* dl, FontId f, ImVec2 center, ImU32 c, const char* t, ImU32 shadow = 0, ImVec2 off = ImVec2(2, 2));
void label(FontId f, ImU32 c, const char* t, float wrap = -1);   // ImGui layout text in a font and colour

// tiles (block textures from the tile set, resource pack aware) for backgrounds
void drawTiled(ImDrawList* dl, const char* tileName, ImVec2 a, ImVec2 b, float tilePx, ImU32 tint);

// .mcbtn — the classic grey menu button (title, pause)
bool greyButton(const char* label, ImVec2 size, bool disabled = false);
// .btn — panel buttons
enum BtnStyle { BTN_NORMAL, BTN_PRIMARY, BTN_GHOST, BTN_DANGER };
bool button(const char* label, BtnStyle st = BTN_NORMAL, bool tiny = false, float width = 0, bool disabled = false);
// form widgets in the panel style (label above or left); they read pad left/right on sliders
bool checkbox(const char* label, bool* v, const char* desc = nullptr);
bool slider(const char* id, float* v, float mn, float mx, float step, const char* shown, float width = -1);   // width < 0: the rest of the row
bool combo(const char* id, int* cur, const std::vector<std::string>& items, float width = -1);
bool inputText(const char* id, std::string* s, const char* hint = nullptr, size_t maxLen = 0, float width = -1, int flags = 0);
void padScrollHere();              // right stick scrolls the current scrolling region
// after an ImGui slider: while the pad's highlight is on it, left / right move it by `step` (no A first), and the
// highlight stays put; true when it changed
bool padSliderAdjust(float* v, float lo, float hi, float step);

// .panel-screen with a .panel: backdrop, header (title + close button), body (scrolls), optional footer
class Panel {
public:
  // returns false if the window is hidden; closed is set when the header button was pressed
  bool begin(const char* id, const char* title, float maxW, const char* closeLabel = "Back", float fixedH = 0);
  void beginBody(float footerH = 0);
  void endBody();
  void beginFooter();
  void endFooter();
  void end();
  // in the journal (ui/book_ui.h) the panel is the open book: its title heads the left page (the close button under it),
  // the body goes on the right page — or, after splitPages() (called before beginBody), starts on the left page under
  // the title and goes on to the right one at nextPage(). Outside the book both do nothing.
  void splitPages() { split_ = true; }
  void nextPage();
  bool inBook() const { return book_; }
  bool closed = false;
  ImVec2 bodyMin, bodyMax;
  float width = 0;
private:
  ImDrawList* dl = nullptr; ImVec2 pos, size; float headH = 0, footH = 0; bool hasFooter = false;
  bool book_ = false, split_ = false, left_ = false; ImVec2 bL, bR, bS; std::string id_;
  void beginRightPage();
};

// slots and items
struct SlotLook { bool sel = false, focus = false, hover = false, out = false, ready = false, full = false, inv = true, dimmed = false, round = false; ImU32 bg = 0; };   // round: a circle (the tablet's equipped slots)
// the tablet's glass (Options > User Interface > Menus on: tablet, the default; ui/book.h): the menus' slots as rounded
// glass tiles, the pages as the tablet's screen. Set with the book's theme each frame a menu draws (ui/book.cpp)
void setGlassUi(bool on);
bool glassUi();
// the glass's light: a lit line with a soft glow round it (layers of fainter lines outward and inward), and the corner
// brackets that mark a panel on it (a lit L at each corner)
void glowRect(ImDrawList* dl, ImVec2 a, ImVec2 b, float rounding, ImU32 col, float width, float spread);
void glowCorners(ImDrawList* dl, ImVec2 a, ImVec2 b, float len, ImU32 col, float width);
// light writing on the glass gets a soft dark shadow under it (set while the menus are drawn onto the tablet)
void setGlassTextShadow(bool on);
bool onGlass();   // drawing in the tablet's glass look right now: on the tablet (ui/book_ui.cpp bookUiRender) or a flat menu in it
// the glass off the tablet: the flat menus (the title's own, the worlds, Options and Players & Skins from the title, the
// creator, death, joining...) in the tablet's glass too. App::frameLoop sets it round each screen's draw while the menus
// are the tablet's (ui/book.h tabletMenus); onTablet(): on the tablet's own glass only (its pages, inside the spread)
void setGlassFlat(bool on);
bool glassFlat();
bool onTablet();
// a whole screen of the glass where a flat menu had its dirt: the deep blue pane, its sheen, the display's small crosses
// and its lit rim (as the tablet's own screen, ui/book.cpp)
void glassScreen(ImDrawList* dl, ImVec2 a, ImVec2 b, float rounding = -1);
// ImGui's own widgets on the window's context: the glass (fields, ticks, buttons, scroll bars, pop-ups, windows) or the
// classic grey ui::init gave them; every frame (beginFrame) by the menus' setting
void menuStyle(bool glass);
// the tablet's glass pieces: a panel (a deeper pane of glass with a glowing cyan edge) and a key (a button, a tab, a tick
// box: lit when on, brighter under the pointer)
void glassPanel(ImDrawList* dl, ImVec2 a, ImVec2 b, float rounding = -1);
// a tooltip on the tablet's glass for the thing at [a, b]: under it (over it with no room below), never over it, all of
// it on the glass, on top of everything (the foreground)
void glassTip(const char* text, ImVec2 a, ImVec2 b);
void glassKey(ImDrawList* dl, ImVec2 a, ImVec2 b, bool on, bool hot, float rounding = -1);
constexpr ImU32 GLASS_TEXT = IM_COL32(232, 244, 255, 255), GLASS_DIM = IM_COL32(165, 200, 230, 255), GLASS_CYAN = IM_COL32(120, 240, 255, 255),
  GLASS_EDGE = IM_COL32(110, 210, 255, 200), GLASS_FIELD = IM_COL32(6, 34, 76, 170);
void drawSlot(ImDrawList* dl, ImVec2 p, float size, const SlotLook& lk);
void drawItem(ImDrawList* dl, const ItemStack& s, ImVec2 p, float size, float alpha = 1, bool count = true);
void drawIcon(ImDrawList* dl, const std::string& key, ImVec2 p, float size, float alpha = 1);
void drawGlint(ImDrawList* dl, const std::string& key, ImVec2 p, float size, float alpha = 1);   // the enchantment shimmer (ui/icon_glint.cpp)

// HUD sprites (hud.js installHudSprites): 9×9 pixel art
enum Sprite { SP_HEART, SP_HEART_HALF, SP_HEART_EMPTY, SP_SHIELD = 12, SP_SHIELD_GLOW, SP_BUBBLE, SP_BUBBLE_POP, SP_COUNT };
enum HeartTint { HT_NONE = 0, HT_POISON = 3, HT_CHILL = 6, HT_WITHER = 9 };
void drawSprite(ImDrawList* dl, int sprite, ImVec2 p, float size, float alpha = 1);

// small helpers
inline ImVec2 operator+(ImVec2 a, ImVec2 b) { return ImVec2(a.x + b.x, a.y + b.y); }
inline ImVec2 operator-(ImVec2 a, ImVec2 b) { return ImVec2(a.x - b.x, a.y - b.y); }
inline ImVec2 operator*(ImVec2 a, float k) { return ImVec2(a.x * k, a.y * k); }
ImU32 withAlpha(ImU32 c, float a);
void bevel(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 tl, ImU32 br, float w);   // 2-colour border (CSS outset/inset)
// radial-gradient(ellipse at c, transparent inner, colour at radius) — and solid beyond, to the screen edge
void radialVignette(ImDrawList* dl, ImVec2 c, ImVec2 radius, float inner, ImU32 outer, float reach = 3);
std::string ellipsize(FontId f, const std::string& s, float maxW);
std::string ellipsizeFront(FontId f, const std::string& s, float maxW);   // (the end kept: a folder's path)
float buttonWidth(const char* label, bool tiny = false);   // button()'s own width for a label
void flowLine(float nextW, float maxX);   // before an item nextW wide: beside the last one if it fits before maxX (screen x), else under it
// the face of a .btn (gradient, inset shadows, 2px border inside the box) for rows that lay out their own label
void btnFace(ImDrawList* dl, ImVec2 a, ImVec2 b, bool hot, bool held = false, float alpha = 1);
// box-shadow: 0 offY blur rgba(0,0,0,alpha) under the box a..b (stacked translucent rects, so the edge fades)
void dropShadow(ImDrawList* dl, ImVec2 a, ImVec2 b, float offY, float blur, float alpha);
// text wrapped to `wrap` pixels and laid on a CSS line-height of `lineH` pixels (each line centred in its line box);
// the draw call returns the height it took, textLinesSize measures. wrap <= 0: only '\n' breaks lines.
float textLines(ImDrawList* dl, FontId f, ImVec2 pos, ImU32 c, const char* t, float wrap, float lineH, float scale = 1);
ImVec2 textLinesSize(FontId f, const char* t, float wrap, float lineH, float scale = 1);
// y of the text baseline for a text drawn with its top at 0 (to line texts of different fonts up like a CSS baseline row)
float baselineOf(FontId f, float scale = 1);
void playClick();                  // the menu click sound

// ---- tooltips: every tooltip goes through these, so it follows whatever points ----
// The controller was used last: tooltips sit by the highlighted item, not the mouse (moving the mouse hands them back).
bool tipsFollowPad();
// the item ImGui's navigation highlights in the current context (screen rect); false: none
bool navItemRect(ImVec2& a, ImVec2& b);
// top-left for a tooltip of `size` on the current display: with the pad, right of the item a..b (else its left), top
// aligned, kept on screen (no rect given: the highlighted ImGui item; none of either: the mouse); else by the mouse
ImVec2 tipPlace(ImVec2 size, const ImVec2* a = nullptr, const ImVec2* b = nullptr);
// before ImGui::BeginTooltip: with the pad, beside a..b (none given: the highlighted ImGui item)
void tipNextAt(const ImVec2* a = nullptr, const ImVec2* b = nullptr);
void setTooltip(const char* fmt, ...) IM_FMTARGS(1);   // ImGui::SetTooltip, placed by tipNextAt
// the last tooltip placed (playtests): the frame, whether it went by an item (the pad) and that item's box, where it went
struct LastTip { u64 frame = 0; bool byItem = false; ImVec2 a, b, pos, size; };
const LastTip& lastTooltip();
// ---- the controller's button hints along the bottom of a menu ----
// a pad button's name as printed on the controller used last (A / Cross / ..., LB / L1 / L ...): standard index 0..15
std::string padHintName(int k);
void padHint(int k1, int k2, const char* what);   // a hint for this frame beside the usual A / B (k2 -1: one button)
void drawPadHints(App& a);                        // the bar, while a menu is up and the controller was used last
std::vector<std::string> navLabels(bool withRect = false);   // the labels the pad's highlight sat on last frame, every context (ui/nav_probe.cpp)

} // namespace ui
} // namespace dq
