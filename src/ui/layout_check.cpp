// ui/layout_check.cpp — see layout_check.h
#include "ui/layout_check.h"
#include <imgui_internal.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <unordered_map>

namespace dq {

namespace {

struct GlyphInfo { unsigned cp; float u0, v0, u1, v1, y0, h, fontSize, space; };   // y0, h: its top and height in the font, space: the font's space (pixels at FontSize)
struct Glyph {
  int list; int seq;          // which draw list, its order in it
  int quad = 0;               // its quad's number in the list, boxes and pictures counted too (letters drawn back to back: one piece)
  ImVec2 a, b;                // its quad
  ImVec4 clip;                // the clip rect it was drawn under
  unsigned cp; float size;    // the letter (0: not known) and its font's size here
  float top = 0, space = 0;   // the top of its line, a space's width (here)
  ImU32 col;
  bool cutX = false, cutY = false;   // drawn cut by the CPU (ImGui's fine clipping), across or down
};
struct Run {
  int list; int first, last;  // glyph indices (into the glyph array)
  ImVec2 a, b; float size; ImU32 col; float top;   // (a, b: its line's box, the line's full height)
  std::string text;
};

std::uint64_t uvKey(float u, float v) { return ((std::uint64_t)(std::uint32_t)std::lround(u * 1048576.f) << 32) | (std::uint64_t)(std::uint32_t)std::lround(v * 1048576.f); }

void utf8(std::string& s, unsigned c) {
  if (c < 0x80) s += (char)c;
  else if (c < 0x800) { s += (char)(0xC0 | (c >> 6)); s += (char)(0x80 | (c & 63)); }
  else { s += (char)(0xE0 | (c >> 12)); s += (char)(0x80 | ((c >> 6) & 63)); s += (char)(0x80 | (c & 63)); }
}
bool letter(unsigned c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= 0xC0 && c < 0x250); }

}  // namespace

std::vector<LayoutIssue> layoutIssues(ImGuiContext* ctx, ImDrawData* dd, ImVec2 boundsA, ImVec2 boundsB) {
  std::vector<LayoutIssue> out;
  if (!dd || !ctx) return out;
  ImFontAtlas* atlas = ctx->IO.Fonts;
  const ImVec2 white = atlas->TexUvWhitePixel;
  // every letter of every font by where it sits in the atlas: its top-left corner, and its bottom-right (a letter cut at
  // its left or top keeps only that one)
  std::unordered_map<std::uint64_t, GlyphInfo> byTL, byBR;
  for (ImFont* f : atlas->Fonts) {
    const ImFontGlyph* sp = f->FindGlyphNoFallback(' ');
    const float spaceAdv = sp ? sp->AdvanceX : f->FontSize * 0.25f;
    for (const ImFontGlyph& g : f->Glyphs) {
      if (!g.Visible) continue;
      GlyphInfo gi{g.Codepoint, g.U0, g.V0, g.U1, g.V1, g.Y0, g.Y1 - g.Y0, f->FontSize, spaceAdv};
      byTL.emplace(uvKey(g.U0, g.V0), gi); byBR.emplace(uvKey(g.U1, g.V1), gi);
    }
  }
  // which window drew each list: a box that scrolls may cut its writing at its foot (scrolled), one that doesn't may not
  struct Owner { bool scrolls = false, tooltip = false; ImVec4 clip{0, 0, 0, 0}; };
  std::unordered_map<const ImDrawList*, Owner> owners;
  for (ImGuiWindow* w : ctx->Windows) {
    if (!w || !w->DrawList) continue;
    Owner o; o.scrolls = w->ScrollMax.y > 0.5f && w->ScrollbarY; o.tooltip = (w->Flags & ImGuiWindowFlags_Tooltip) != 0;
    o.clip = ImVec4(w->ClipRect.Min.x, w->ClipRect.Min.y, w->ClipRect.Max.x, w->ClipRect.Max.y);
    owners[w->DrawList] = o;
  }
  // ---- the letters ----
  std::vector<Glyph> G;
  for (int li = 0; li < dd->CmdListsCount; li++) {
    const ImDrawList* dl = dd->CmdLists[li];
    const ImDrawVert* V = dl->VtxBuffer.Data; const ImDrawIdx* I = dl->IdxBuffer.Data;
    int seq = 0, quadNo = 0;
    for (const ImDrawCmd& cmd : dl->CmdBuffer) {
      if (cmd.UserCallback) continue;
      if (cmd.GetTexID() != atlas->TexID) { quadNo += (int)cmd.ElemCount / 6; continue; }   // (a picture between letters)
      for (unsigned e = 0; e + 5 < cmd.ElemCount;) {
        const unsigned i0 = cmd.VtxOffset + I[cmd.IdxOffset + e];
        const bool quad = I[cmd.IdxOffset + e + 1] + cmd.VtxOffset == i0 + 1 && I[cmd.IdxOffset + e + 2] + cmd.VtxOffset == i0 + 2 &&
                          I[cmd.IdxOffset + e + 3] + cmd.VtxOffset == i0 && I[cmd.IdxOffset + e + 4] + cmd.VtxOffset == i0 + 2 && I[cmd.IdxOffset + e + 5] + cmd.VtxOffset == i0 + 3;
        if (!quad) { e += 3; continue; }
        e += 6; quadNo++;
        const ImDrawVert &t = V[i0], &r = V[i0 + 2];
        if (t.uv.x == white.x && t.uv.y == white.y) continue;   // (a filled box)
        if (std::fabs(V[i0 + 1].pos.y - t.pos.y) > 0.5f || std::fabs(V[i0 + 3].pos.x - t.pos.x) > 0.5f) continue;   // (a letter drawn turned, the title's splash: its box isn't its place)
        if ((t.col >> 24) < 40) continue;                        // (all but invisible)
        Glyph g; g.list = li; g.seq = seq++; g.quad = quadNo; g.a = t.pos; g.b = r.pos; g.clip = cmd.ClipRect; g.col = t.col; g.cp = 0; g.size = r.pos.y - t.pos.y;
        auto tl = byTL.find(uvKey(t.uv.x, t.uv.y));
        const GlyphInfo* gi = nullptr;
        if (tl != byTL.end()) {
          gi = &tl->second;
          if (std::fabs(r.uv.x - gi->u1) > 1e-6f) g.cutX = true;
          if (std::fabs(r.uv.y - gi->v1) > 1e-6f) g.cutY = true;
        } else if (auto br = byBR.find(uvKey(r.uv.x, r.uv.y)); br != byBR.end()) {
          gi = &br->second;
          if (std::fabs(t.uv.x - gi->u0) > 1e-6f) g.cutX = true;
          if (std::fabs(t.uv.y - gi->v0) > 1e-6f) g.cutY = true;
        } else continue;   // (a picture drawn from the atlas, not a letter)
        g.cp = gi->cp;
        float s = 1;   // (font pixels to picture pixels)
        if (!g.cutY && gi->h > 0.5f) { s = (g.b.y - g.a.y) / gi->h; g.size = s * gi->fontSize; }
        else if (gi->fontSize > 0) s = g.size / gi->fontSize;
        g.top = g.a.y - gi->y0 * s; g.space = gi->space * s;
        G.push_back(g);
      }
    }
  }
  // ---- cut and off ----
  const float tol = 1.5f;
  auto add = [&](const char* kind, const std::string& txt, ImVec2 a, ImVec2 b) {
    for (auto& o : out) if (o.kind == kind && o.text == txt) return;   // (once per piece)
    out.push_back({kind, txt, a, b});
  };
  // ---- pieces of writing: letters one after another on a line, in one colour and size ----
  std::vector<Run> R;
  for (size_t i = 0; i < G.size(); i++) {
    const Glyph& g = G[i];
    bool same = false;
    if (!R.empty()) {
      const Run& r = R.back(); const Glyph& p = G[(size_t)r.last];
      same = p.list == g.list && g.col == r.col && std::fabs(g.size - r.size) < r.size * 0.06f + 0.5f &&
             std::fabs(g.top - r.top) < r.size * 0.3f && g.a.x >= p.a.x - 0.5f && g.a.x - p.b.x < std::max(g.space * 2.6f, r.size * 0.5f);
    }
    if (!same) { Run r; r.list = g.list; r.first = r.last = (int)i; r.top = g.top; r.a = ImVec2(g.a.x, g.top); r.b = ImVec2(g.b.x, g.top + g.size); r.size = g.size; r.col = g.col; utf8(r.text, g.cp); R.push_back(r); continue; }
    Run& r = R.back(); const Glyph& p = G[(size_t)r.last];
    if (g.a.x - p.b.x > g.space * 0.55f) r.text += ' ';
    utf8(r.text, g.cp); r.last = (int)i;
    r.a.x = std::min(r.a.x, g.a.x); r.b.x = std::max(r.b.x, g.b.x);
  }
  for (const Run& r : R) {
    const Owner* ow = nullptr;
    if (auto it = owners.find(dd->CmdLists[r.list]); it != owners.end()) ow = &it->second;
    for (int i = r.first; i <= r.last; i++) {
      const Glyph& g = G[(size_t)i];
      // across: cut by ImGui itself, or past the side of the box it's drawn in
      if (g.cutX || g.a.x < g.clip.x - tol || g.b.x > g.clip.z + tol) { add("cut", r.text, r.a, r.b); break; }
      // down: at the foot of a box that doesn't scroll (a list with its own clip inside a window is one that does)
      const bool ownClip = ow && std::fabs(g.clip.y - ow->clip.y) < 1 && std::fabs(g.clip.w - ow->clip.w) < 1;
      if ((g.cutY || g.a.y < g.clip.y - tol || g.b.y > g.clip.w + tol) && ownClip && !(ow && ow->scrolls)) { add("cut", r.text, r.a, r.b); break; }
      if (g.a.x < boundsA.x - tol || g.a.y < boundsA.y - tol || g.b.x > boundsB.x + tol || g.b.y > boundsB.y + tol) { add("off", r.text, r.a, r.b); break; }
    }
  }
  // ---- broken: a word alone on its line, carried on at the start of the next (the line too narrow for it) ----
  for (size_t k = 0; k + 1 < R.size(); k++) {
    const Run &r1 = R[k], &r2 = R[k + 1];
    if (r1.list != r2.list || r2.first != r1.last + 1 || r1.col != r2.col || std::fabs(r1.size - r2.size) > r1.size * 0.04f) continue;
    const float step = r2.a.y - r1.a.y;
    if (step < r1.size * 0.8f || step > r1.size * 1.6f || std::fabs(r2.a.x - r1.a.x) > 2.5f) continue;
    if (r1.text.find(' ') != std::string::npos || r1.last - r1.first < 2) continue;
    if (G[(size_t)r2.first].quad != G[(size_t)r1.last].quad + 1) continue;   // (not one piece of writing: a button's frame between, a list of names)
    if (r1.b.x - r1.a.x < 0.85f * (r2.b.x - r2.a.x)) continue;              // (a short line before a longer one: a line ended on purpose; a word broken fills its line)
    if (G[(size_t)r1.last].clip.z - r1.b.x > 3.f * (r1.b.x - r1.a.x) / std::max(1, r1.last - r1.first + 1)) continue;   // (it stops short of its box's side: a list of names, not a word that ran out of room)
    if (!letter(G[(size_t)r1.last].cp) || !letter(G[(size_t)r2.first].cp)) continue;
    std::string w2 = r2.text.substr(0, r2.text.find(' '));
    add("broken", r1.text + "|" + w2, r1.a, r2.b);
  }
  // ---- overlap: two pieces over each other (not a piece and its own shadow or outline: the same words a little off) ----
  const ImDrawList* fg = nullptr;
  for (ImGuiViewportP* vp : ctx->Viewports) if (vp->BgFgDrawLists[1]) fg = vp->BgFgDrawLists[1];
  for (size_t i = 0; i < R.size(); i++)
    for (size_t j = i + 1; j < R.size(); j++) {
      const Run &p = R[i], &q = R[j];
      const float tp = p.size * 0.15f, tq = q.size * 0.15f;
      const ImVec4 cp = G[(size_t)p.first].clip, cq = G[(size_t)q.first].clip;   // (what each shows of itself: its box cut to where it's drawn)
      const ImVec2 a(std::max({p.a.x, q.a.x, cp.x, cq.x}), std::max({p.a.y + tp, q.a.y + tq, cp.y, cq.y})), b(std::min({p.b.x, q.b.x, cp.z, cq.z}), std::min({p.b.y - tp, q.b.y - tq, cp.w, cq.w}));
      if (b.x <= a.x || b.y <= a.y) continue;
      const float inter = (b.x - a.x) * (b.y - a.y);
      const float ap = (p.b.x - p.a.x) * (p.b.y - p.a.y - 2 * tp), aq = (q.b.x - q.a.x) * (q.b.y - q.a.y - 2 * tq);
      if (inter < 0.2f * std::min(ap, aq)) continue;
      if (p.text == q.text && std::fabs(p.a.x - q.a.x) <= p.size * 0.2f + 2 && std::fabs(p.a.y - q.a.y) <= p.size * 0.2f + 2) continue;   // (a shadow)
      const ImDrawList *lp = dd->CmdLists[p.list], *lq = dd->CmdLists[q.list];
      auto tip = [&](const ImDrawList* l) { auto it = owners.find(l); return l == fg || (it != owners.end() && it->second.tooltip); };
      if (lp != lq && (tip(lp) || tip(lq))) continue;   // (a tooltip lies over what it tells of)
      add("overlap", p.text + " / " + q.text, a, b);
    }
  return out;
}

namespace { bool g_mainAsked = false, g_mainDone = false; std::vector<std::string> g_mainIssues; }
void layoutAskMain() { g_mainAsked = true; g_mainDone = false; }
void layoutAfterRender(ImDrawData* dd, ImVec2 size) {
  if (!g_mainAsked) return;
  g_mainAsked = false; g_mainDone = true; g_mainIssues.clear();
  for (const LayoutIssue& i : layoutIssues(ImGui::GetCurrentContext(), dd, ImVec2(0, 0), size)) g_mainIssues.push_back(layoutIssueLine(i));
}
bool layoutMainFound(std::vector<std::string>& issues) { if (!g_mainDone) return false; issues = g_mainIssues; return true; }

std::string layoutIssueLine(const LayoutIssue& i) {
  char buf[96]; std::snprintf(buf, sizeof buf, " at %.0f,%.0f..%.0f,%.0f", i.a.x, i.a.y, i.b.x, i.b.y);
  return i.kind + ": \"" + i.text + "\"" + buf;
}

} // namespace dq
