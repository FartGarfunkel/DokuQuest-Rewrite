// ui/screen.h — a menu or overlay (title, world list, options, pause, inventory, chat...).
// Screens are drawn with Dear ImGui styled like the original (styles.css): dark Doku panels,
// classic grey menu buttons, Pixelify Sans / Jersey 15 fonts. Controllers navigate every screen.
#pragma once
#include "common/common.h"

namespace dq {

class App;

class Screen {
public:
  virtual ~Screen() = default;
  virtual const char* id() const = 0;
  virtual void update(App& a, double dt) {}
  virtual void draw(App& a) = 0;                 // ImGui calls
  virtual bool pausesGame() const { return true; }      // single player sim pauses underneath
  virtual bool showsWorld() const { return true; }      // world keeps rendering behind it
  virtual bool wantsMouse() const { return true; }      // release mouse capture
  virtual bool onBack(App& a) { return false; }         // Esc / B: true if handled (else the screen closes)
  virtual bool showView(App& a, const std::string& view, int page) { return false; }   // (playtests, shots: one of its inner views)
  virtual void onOpen(App& a) {}
  virtual void onClose(App& a) {}
  // controllers (ui/ui_main.cpp padNavAfterScreens): the highlight this screen had when another went over it, put
  // back when it is on top again; the frame it opened (a screen opened with the pad gets a first highlight)
  struct NavKeep { unsigned item = 0, window = 0; void* ctx = nullptr; float rect[4] = {}; int layer = 0; bool back = false; int tries = 0; };
  NavKeep navKeep;
  unsigned long long openedFrame = 0;
};

// Built-in screen factories (implemented in ui/*.cpp)
std::unique_ptr<Screen> makeTitleScreen();
// the title's live view (render/menu_scene.h) drawn behind a menu opened from the title (the worlds, Options...: their
// glass over it); nothing in a world or with the title itself on top (it draws its own)
void drawTitleBackdrop(App& a);
std::unique_ptr<Screen> makePauseScreen();
// the voxel character creator and the skin editor (ui/creator_screen.cpp, ui/skineditor_screen.cpp)
std::unique_ptr<Screen> makeCreatorScreen();
std::unique_ptr<Screen> makeSkinEditorScreen();

} // namespace dq
