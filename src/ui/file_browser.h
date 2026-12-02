// ui/file_browser.h — the game's own file chooser, in the menus' glass: the places (the skins folder, home, Downloads,
// Pictures, Desktop, Documents, the computer's drives), a folder's sub-folders and its files of one kind (".png"), and the
// file under the highlight shown beside the list (a skin worn by a character turning, or the picture). The pad drives it
// all (the d-pad the list, A opens a folder or chooses, Y up a folder, LB / RB the places, the right stick turns the
// model, B cancels), the keyboard too (arrows, Enter, Backspace up, Esc) and the mouse. FilePicker::open (ui/file_pick.h)
// opens it in the game: "Choose skin.png...", the creator's "Import a skin picture...", the skin and cape editors' imports.
#pragma once
#include "ui/screen.h"
#include "ui/file_pick.h"
#include <functional>

namespace dq {

// done(path) once: the file chosen, "" when it was cancelled (or closed)
std::unique_ptr<Screen> makeFileBrowserScreen(const std::string& title, const std::string& ext, const std::string& startDir, FilePreview preview,
                                              std::function<void(const std::string& path)> done);

} // namespace dq
