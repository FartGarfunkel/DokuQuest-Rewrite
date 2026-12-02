// ui/layout_check.h — finds writing laid out wrong in a picture ImGui drew (the tablet's pages: ui/book_ui.cpp; the
// playtest step "layout": client/test_script.cpp). Read back from the draw lists, letter by letter:
//   overlap  two pieces of writing over each other (a letter's own shadow or outline is not another piece)
//   cut      writing cut off at the side of its box or field (clipped across), or at the foot of a box that doesn't scroll
//   off      writing outside the bounds given (the tablet's glass)
//   broken   a word broken across two lines (its line too narrow for it)
#pragma once
#include <imgui.h>
#include <string>
#include <vector>

struct ImGuiContext;

namespace dq {

struct LayoutIssue {
  std::string kind;   // "overlap", "cut", "off", "broken"
  std::string text;   // the writing concerned (both pieces for an overlap)
  ImVec2 a, b;        // where (picture pixels)
};
// ctx: the context that drew dd (its windows tell a scrolling box from a fixed one); bounds: where writing may be
std::vector<LayoutIssue> layoutIssues(ImGuiContext* ctx, ImDrawData* dd, ImVec2 boundsA, ImVec2 boundsB);
std::string layoutIssueLine(const LayoutIssue& i);
// the window's own (flat) menus checked the same way: ask, then App::frameLoop's layoutAfterRender reads the next picture
// of the main context (bounds: the window), and layoutMainFound gives the lines found (false: not drawn yet)
void layoutAskMain();
void layoutAfterRender(ImDrawData* dd, ImVec2 size);
bool layoutMainFound(std::vector<std::string>& issues);

} // namespace dq
