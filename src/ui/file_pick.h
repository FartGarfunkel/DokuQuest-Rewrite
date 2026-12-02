// ui/file_pick.h — choosing a file like the original's <input type="file"> and dropping one on the window:
// in the game, its own chooser (ui/file_browser.h: a screen the pad, the keyboard and the mouse all drive); elsewhere (the
// launcher's tools) the system's own file chooser (Windows: the common Open dialog; Linux: zenity / kdialog; macOS:
// osascript), run off the main thread so the program keeps drawing; and files dragged onto the window (SDL_DROPFILE).
#pragma once
#include <functional>
#include <memory>
#include <string>

namespace dq {

// what the game's chooser shows of the file under its highlight: nothing, the picture, or a skin worn by a character
enum class FilePreview { None, Picture, Skin };
// The game's own chooser, set by the game at start-up (ui/ui_main.cpp registerUi): when set, FilePicker::open() opens it
// instead of the system's window (which a controller can't drive). done(path) once: the file chosen, "" when cancelled.
using InGameFilePicker = std::function<void(const std::string& title, const std::string& ext, const std::string& startDir, FilePreview preview,
                                            std::function<void(const std::string& path)> done)>;
void setInGameFilePicker(InGameFilePicker f);

// a file chooser for one file with an extension ("png", "zip"); poll take() every frame
class FilePicker {
public:
  void open(const std::string& title, const std::string& ext, const std::string& startDir = "", FilePreview preview = FilePreview::Picture);
  bool busy() const;
  // true once: the path picked ("" when cancelled; error() says why when no chooser could be shown)
  bool take(std::string& path);
  const std::string& error() const { return err; }
  struct State;
private:
  std::shared_ptr<State> st;
  std::string err;
};

// files dropped on the window: installs the watch on first use; true (once per file) for a file with that extension
bool takeDroppedFile(std::string& path, const std::string& ext);
void watchDroppedFiles();   // start watching (call when a screen that takes drops opens)

} // namespace dq
