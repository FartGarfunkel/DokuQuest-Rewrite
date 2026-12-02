// ui/touch_screen.h — screens used where they stand (the owner, 2026-12-01: "screens need clickable touch style button
// interactions"): a screen's face in the world, where a line of sight meets it (the spot on its picture your finger is
// on), which of its buttons is under a point, and the small touch kit the screens' apps are drawn with (ui/screen_apps.h):
// big flat buttons that light under the finger and press in when touched, text in the screens' own faces, lists that
// scroll. The kit lays out and hit-tests without drawing (dl null: the press is worked out in the frame's update) and
// draws the same layout into the screen's picture (render/world_screens_layer.cpp), so what you see is what you press.
#pragma once
#include "common/common.h"
#include <string>
#include <vector>

struct ImDrawList;

namespace dq {

// a screen's face: its middle, half its width along `right`, half its height along `up` (any space, as long as the ray's
// the same); it faces cross(right, up)
struct ScreenFace { vec3 c{0}, right{1, 0, 0}, up{0, 1, 0}; };
vec3 screenNormal(const ScreenFace& s);
// where the ray o + t d (d need not be unit) meets the face, seen from its front: uv across the picture (x 0..1 left to
// right as you face it, y 0..1 top to bottom) and t. False when it misses (past its edges by more than `margin` of the
// picture: within it uv is outside 0..1), passes behind the eye, or comes from behind the face.
bool screenRayHit(const ScreenFace& s, vec3 o, vec3 d, vec2& uv, float& t, float margin = 0.f);
vec3 screenPoint(const ScreenFace& s, vec2 uv);
// a prop's screen (model space: assets/prop_lowpoly.h PropScreen) placed by its cell's matrix (propCellMatrix)
ScreenFace screenFaceOf(const mat4& cell, vec3 c, vec3 right, vec3 up);

// a button laid out on a screen's picture (its pixels, the top left at 0, 0)
struct TouchButton { int id = 0; vec2 lo{0}, hi{0}; bool enabled = true; };
int touchHit(const std::vector<TouchButton>& bs, vec2 px);                // the topmost (last laid out) enabled one under px, -1 none
int touchNearest(const std::vector<TouchButton>& bs, vec2 from, vec2 dir);   // the pad's d-pad: the next enabled one that way, -1 none

// the screens' looks: a green tube, an amber board, an azure holo
struct TouchTheme { u32 bg, scan, ink, dim, hot, warn, good, accent; bool holo = false, seeThrough = false; };
const TouchTheme& themeGreen();
const TouchTheme& themeAmber();
const TouchTheme& themeAzure();
const TouchTheme& themeHolo();    // a holo sheet: lines and letters of light, the world seen between its rows
const TouchTheme& themeSpeech();  // a word said: warm paper and brown ink (a settler's talk sheet)

// the kit: begin() each pass, then the app's calls. A button returns true on the pass that has the tap on it.
struct TouchUi {
  ImDrawList* dl = nullptr;   // null: lay out and hit-test only
  vec2 size{320, 240};
  vec2 ptr{-1};               // the pointer (picture pixels; off the picture: none)
  bool tap = false;           // a press this pass, at ptr
  bool padNav = false;        // the pad's d-pad: the highlight steps between buttons (the pointer snaps to them)
  double time = 0;            // seconds (the flash, the cursor's blink)
  TouchTheme th = themeGreen();
  // filled in by the pass
  std::vector<TouchButton> buttons;
  int tapped = -1;            // the button the tap landed on
  int hot = -1;               // the button under the pointer
  bool passUse = false;       // the button tapped stands for using the block itself (the press is left to the world)
  // kept between passes (the screen's): the button just pressed, lit and pushed in for a moment
  int flashId = -1; double flashAt = -10;

  void begin();
  bool on(vec2 lo, vec2 hi) const { return ptr.x >= lo.x && ptr.y >= lo.y && ptr.x < hi.x && ptr.y < hi.y; }
  // a button: lit under the finger, pressed in when tapped (selected: shown chosen); returns true when tapped
  bool button(int id, vec2 lo, vec2 hi, const char* label, bool enabled = true, bool selected = false, bool big = false);
  // a spot that takes a press without a button's look (a star on a map: the app draws it); returns true when tapped
  bool spot(int id, vec2 lo, vec2 hi, bool enabled = true);
  // text in the screen's face (size 1: its letters 13 px high; 2 double); returns its width. It always fits: a line too
  // wide for the room left to the picture's right edge shrinks (to three quarters at most), then loses its end; a line
  // below the picture's foot isn't drawn. Every line drawn is kept in `texts` (the fit check: tools/test_world_screens.cpp,
  // the playtests' screenFit)
  float text(vec2 at, const std::string& t, u32 rgb, float size = 1, int alpha = 255);
  // a paragraph wrapped at words to width w (a word longer than the line is broken); returns the lines it took
  int wrap(vec2 at, float w, const std::string& t, u32 rgb, float size = 1, int maxLines = 99, float lineH = 14);
  std::vector<std::string> wrapLines(const std::string& t, float w, float size = 1) const;
  struct TextBox { vec2 lo, hi; std::string t; };
  std::vector<TextBox> texts;
  float edge = 3;   // no letter nearer the picture's sides than this
  float textWidth(const std::string& t, float size = 1) const;
  float lineH(float size = 1) const { return 14.f * size; }
  void rect(vec2 lo, vec2 hi, u32 rgb, int alpha = 255);
  void frame(vec2 lo, vec2 hi, u32 rgb, int alpha = 255, float thick = 1);
  void line(vec2 a, vec2 b, u32 rgb, int alpha = 255, float thick = 1);
  void dot(vec2 c, float r, u32 rgb, int alpha = 255);
  void ring(vec2 c, vec2 r, u32 rgb, int alpha = 255, float thick = 1);
  void bar(vec2 lo, vec2 hi, float v, u32 rgb);   // a meter filled to v (0..1) in segments
  void background();                              // the face's own ground: scanlines on a tube, a grid on a holo
  void finger();                                  // the pointer drawn where it is (a fingertip), over everything
  bool flashing(int id) const;
};

int touchId(const char* s);   // a stable id from a name

} // namespace dq
