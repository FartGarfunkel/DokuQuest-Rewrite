// ui/touch_screen.cpp — see touch_screen.h
#include "ui/touch_screen.h"
#include "ui/theme.h"
#include <imgui.h>
#include <cmath>

namespace dq {

vec3 screenNormal(const ScreenFace& s) { return glm::normalize(glm::cross(s.right, s.up)); }

bool screenRayHit(const ScreenFace& s, vec3 o, vec3 d, vec2& uv, float& t, float margin) {
  const vec3 n = screenNormal(s);
  const float den = glm::dot(d, n);
  if (den > -1e-6f) return false;                    // (along it, or from behind)
  t = glm::dot(s.c - o, n) / den;
  if (t <= 0) return false;
  const vec3 q = o + d * t - s.c;
  const float r2 = glm::dot(s.right, s.right), u2 = glm::dot(s.up, s.up);
  if (r2 < 1e-12f || u2 < 1e-12f) return false;
  const float u = glm::dot(q, s.right) / r2, v = glm::dot(q, s.up) / u2;   // -1..1 across, -1..1 up
  uv = vec2((u + 1) * 0.5f, (1 - v) * 0.5f);
  return uv.x >= -margin && uv.y >= -margin && uv.x <= 1 + margin && uv.y <= 1 + margin;
}

vec3 screenPoint(const ScreenFace& s, vec2 uv) { return s.c + s.right * (uv.x * 2 - 1) + s.up * (1 - uv.y * 2); }

ScreenFace screenFaceOf(const mat4& cell, vec3 c, vec3 right, vec3 up) {
  ScreenFace f;
  f.c = vec3(cell * vec4(c, 1)); f.right = vec3(cell * vec4(right, 0)); f.up = vec3(cell * vec4(up, 0));
  return f;
}

int touchHit(const std::vector<TouchButton>& bs, vec2 px) {
  for (int i = (int)bs.size() - 1; i >= 0; i--) {
    const TouchButton& b = bs[(size_t)i];
    if (b.enabled && px.x >= b.lo.x && px.y >= b.lo.y && px.x < b.hi.x && px.y < b.hi.y) return b.id;
  }
  return -1;
}

int touchNearest(const std::vector<TouchButton>& bs, vec2 from, vec2 dir) {
  int best = -1; float bd = 1e30f;
  dir = glm::normalize(dir);
  for (const TouchButton& b : bs) {
    if (!b.enabled) continue;
    const vec2 c = (b.lo + b.hi) * 0.5f, d = c - from;
    const float along = glm::dot(d, dir);
    if (along < 4) continue;
    const float across = std::fabs(d.x * dir.y - d.y * dir.x);
    const float score = along + across * 2.5f;
    if (score < bd) { bd = score; best = b.id; }
  }
  return best;
}

const TouchTheme& themeGreen() { static const TouchTheme T{0x06140B, 0x0A2012, 0x39FF6A, 0x1E8A3A, 0xB8FFC8, 0xFF5A40, 0x39FF6A, 0xFFB45C, false}; return T; }
const TouchTheme& themeAmber() { static const TouchTheme T{0x1A0F00, 0x241500, 0xFFB000, 0x8A5A00, 0xFFE0A0, 0xFF5A40, 0x9CFF6A, 0x8FD6FF, false}; return T; }
const TouchTheme& themeAzure() { static const TouchTheme T{0x050B14, 0x081422, 0x8FD6FF, 0x2C6E9A, 0xE0F6FF, 0xFF6A50, 0x6AFFA0, 0xFFB45C, true}; return T; }
const TouchTheme& themeSpeech() { static const TouchTheme T{0xE9DCBC, 0xE3D4B0, 0x3A2412, 0x8A6A44, 0x9A3A12, 0xB02020, 0x2E6A2A, 0x6A3A8A, false}; return T; }
const TouchTheme& themeHolo() { static const TouchTheme T{0x0B2A44, 0x081422, 0x4FC3FF, 0x1E5A80, 0xBFEAFF, 0xFF6A50, 0x6AFFA0, 0xFFB45C, true, true}; return T; }

int touchId(const char* s) { u32 h = 2166136261u; for (; *s; s++) { h ^= (u8)*s; h *= 16777619u; } return (int)(h & 0x3fffffff) + 1024; }

namespace {
ImU32 C(u32 rgb, int a = 255) { return IM_COL32(rgb >> 16 & 255, rgb >> 8 & 255, rgb & 255, std::clamp(a, 0, 255)); }
ImFont* faceFont() { return ImGui::GetCurrentContext() ? ui::font(ui::F_MONO) : nullptr; }
}  // namespace

void TouchUi::begin() { buttons.clear(); texts.clear(); tapped = -1; hot = -1; passUse = false; }

bool TouchUi::flashing(int id) const { return id == flashId && time - flashAt < 0.22; }

float TouchUi::textWidth(const std::string& t, float size) const {
  ImFont* f = faceFont();
  if (!f) return (float)t.size() * 7.f * size;
  return f->CalcTextSizeA(13.f * size, 1e9f, 0, t.c_str()).x;
}

float TouchUi::text(vec2 at, const std::string& t0, u32 rgb, float sz, int alpha) {
  std::string t = t0;
  float w = textWidth(t, sz);
  const float room = size.x - edge - at.x;
  if (w > room) {   // too wide for what's left of the line: smaller letters first, then its end goes
    if (room <= 0) return 0;
    const float k = std::max(0.75f, room / w);
    sz *= k; w = textWidth(t, sz);
    while (w > room && !t.empty()) { t.pop_back(); w = textWidth(t, sz); }
  }
  if (t.empty() || at.y < 0 || at.y + 13.f * sz > size.y) return w;   // (past the picture's foot: not drawn)
  texts.push_back({at, at + vec2(w, 13.f * sz), t});
  if (dl) if (ImFont* f = faceFont()) {
    if (th.holo) dl->AddText(f, 13.f * sz, ImVec2(at.x, at.y), C(rgb, alpha / 3), t.c_str());   // (a holo's soft glow under the letters)
    dl->AddText(f, 13.f * sz, ImVec2(std::round(at.x), std::round(at.y)), C(rgb, alpha), t.c_str());
  }
  return w;
}

std::vector<std::string> TouchUi::wrapLines(const std::string& t, float w, float sz) const {
  std::vector<std::string> out;
  std::string line;
  size_t i = 0;
  while (i < t.size()) {
    size_t j = t.find(' ', i); if (j == std::string::npos) j = t.size();
    std::string word = t.substr(i, j - i);
    i = j + 1;
    std::string tryLine = line.empty() ? word : line + " " + word;
    if (textWidth(tryLine, sz) <= w) { line = tryLine; continue; }
    if (!line.empty()) { out.push_back(line); line.clear(); }
    while (textWidth(word, sz) > w && word.size() > 1) {   // (a word longer than the line: broken)
      size_t k = word.size(); while (k > 1 && textWidth(word.substr(0, k), sz) > w) k--;
      out.push_back(word.substr(0, k)); word = word.substr(k);
    }
    line = word;
  }
  if (!line.empty()) out.push_back(line);
  return out;
}

int TouchUi::wrap(vec2 at, float w, const std::string& t, u32 rgb, float sz, int maxLines, float lh) {
  const auto L = wrapLines(t, w, sz);
  int n = 0;
  for (const std::string& l : L) { if (n >= maxLines) break; text(at + vec2(0, n * lh), l, rgb, sz); n++; }
  return n;
}

void TouchUi::rect(vec2 lo, vec2 hi, u32 rgb, int alpha) { if (dl) dl->AddRectFilled(ImVec2(lo.x, lo.y), ImVec2(hi.x, hi.y), C(rgb, alpha)); }
void TouchUi::frame(vec2 lo, vec2 hi, u32 rgb, int alpha, float thick) { if (dl) dl->AddRect(ImVec2(lo.x + 0.5f, lo.y + 0.5f), ImVec2(hi.x - 0.5f, hi.y - 0.5f), C(rgb, alpha), 0, 0, thick); }
void TouchUi::line(vec2 a, vec2 b, u32 rgb, int alpha, float thick) { if (dl) dl->AddLine(ImVec2(a.x, a.y), ImVec2(b.x, b.y), C(rgb, alpha), thick); }
void TouchUi::dot(vec2 c, float r, u32 rgb, int alpha) { if (dl) dl->AddCircleFilled(ImVec2(c.x, c.y), r, C(rgb, alpha), 12); }
void TouchUi::ring(vec2 c, vec2 r, u32 rgb, int alpha, float thick) { if (dl) dl->AddEllipse(ImVec2(c.x, c.y), ImVec2(r.x, r.y), C(rgb, alpha), 0, 40, thick); }

void TouchUi::bar(vec2 lo, vec2 hi, float v, u32 rgb) {
  if (!dl) return;
  frame(lo, hi, rgb, 150);
  const float w = hi.x - lo.x - 4, seg = 6;
  const int n = std::max(1, (int)(w / seg)), on = (int)std::lround(std::clamp(v, 0.f, 1.f) * n);
  for (int i = 0; i < n; i++) rect(vec2(lo.x + 2 + i * seg, lo.y + 2), vec2(lo.x + 2 + i * seg + seg - 2, hi.y - 2), rgb, i < on ? 255 : 28);
}

void TouchUi::background() {
  if (!dl) return;
  if (th.seeThrough) for (float y = 1; y < size.y; y += 2) rect(vec2(0, y), vec2(size.x, y + 1), th.bg);   // (a sheet of light: every other row, the world between)
  else rect(vec2(0), size, th.bg);
  if (th.holo) {   // a faint grid, brighter corners
    for (float x = 0; x < size.x; x += 16) line(vec2(x, 0), vec2(x, size.y), th.dim, 26);
    for (float y = 0; y < size.y; y += 16) line(vec2(0, y), vec2(size.x, y), th.dim, 26);
    const float k = 14;
    for (vec2 c : {vec2(1, 1), vec2(size.x - 1, 1), vec2(1, size.y - 1), vec2(size.x - 1, size.y - 1)}) {
      const float sx = c.x < size.x * 0.5f ? 1.f : -1.f, sy = c.y < size.y * 0.5f ? 1.f : -1.f;
      line(c, c + vec2(k * sx, 0), th.ink, 230, 2); line(c, c + vec2(0, k * sy), th.ink, 230, 2);
    }
  } else for (float y = 0; y < size.y; y += 2) rect(vec2(0, y + 1), vec2(size.x, y + 2), th.scan, 255);   // a tube's scanlines
}

bool TouchUi::button(int id, vec2 lo, vec2 hi, const char* label, bool enabled, bool selected, bool big) {
  buttons.push_back({id, lo, hi, enabled});
  const bool under = enabled && on(lo, hi);
  if (under) hot = id;
  const bool pressed = under && tap && tapped < 0;
  if (pressed) { tapped = id; flashId = id; flashAt = time; }
  if (dl) {
    const bool fl = flashing(id);
    const vec2 sink = fl ? vec2(0, 1.5f) : vec2(0);   // (pushed in)
    const u32 ink = !enabled ? th.dim : th.ink;
    if (fl) rect(lo + sink, hi + sink, th.hot, 255);
    else if (selected) rect(lo, hi, ink, 200);
    else if (under) rect(lo, hi, ink, 70);
    else rect(lo, hi, ink, 18);
    frame(lo + sink, hi + sink, ink, enabled ? 255 : 120, under || selected ? 2.f : 1.f);
    const float sz = big ? 2.f : 1.f, w = textWidth(label, sz);
    const vec2 at((lo.x + hi.x - w) * 0.5f, (lo.y + hi.y) * 0.5f - 7.f * sz);
    text(at + sink, label, fl || selected ? th.bg : under ? th.hot : ink, sz, enabled ? 255 : 150);
  }
  return pressed;
}

bool TouchUi::spot(int id, vec2 lo, vec2 hi, bool enabled) {
  buttons.push_back({id, lo, hi, enabled});
  const bool under = enabled && on(lo, hi);
  if (under) hot = id;
  const bool pressed = under && tap && tapped < 0;
  if (pressed) { tapped = id; flashId = id; flashAt = time; }
  return pressed;
}

void TouchUi::finger() {
  if (!dl || ptr.x < 0 || ptr.y < 0 || ptr.x > size.x || ptr.y > size.y) return;
  // a fingertip's mark: a soft ring with a bright middle (where it touches), pressed flat for a moment after a tap
  const bool fl = time - flashAt < 0.18;
  const float r = fl ? 5.f : 7.f;
  dot(ptr, r + 3, th.bg, 120);
  ring(ptr, vec2(r), th.hot, 240, 2.f);
  dot(ptr, fl ? 3.5f : 2.f, th.hot, 255);
}

} // namespace dq
