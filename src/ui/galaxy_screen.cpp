// ui/galaxy_screen.cpp — the tablet's galaxy map, the open-space reference's way (the owner: "an actual galaxy map in our
// tablet like [its] galaxy map"): the stars round your ship's star in three dimensions, turned and zoomed, each a dot of its
// colour (faint past the drive's reach); the reach a ring round your star, the stars been to ringed green, the fragment
// trail's star violet with its guide stars dotted to it, the way to the Centre an arrow off your star. Pick a star (click it,
// or step through them nearest first with left / right) and its card says what it is, how far, whether the drive reaches it
// and what a jump costs; A (or Enter) makes it the ship's chosen star, the one its star table lights and its nav jumps to.
// Mouse: drag to turn, wheel to zoom. A pad: the right stick turns, the triggers zoom, the d-pad steps, A chooses, X the
// filter (all, in reach, been to), B closes. Read from the same records as every map aboard (sim/galaxy_view.h).
#include "ui/tablet_screens.h"
#include "ui/ui.h"
#include "ui/theme.h"
#include "ui/book.h"
#include "client/app.h"
#include "client/session.h"
#include "sim/galaxy_view.h"
#include "sim/ship.h"
#include "sim/player.h"
#include "gen/space_bodies.h"
#include <imgui.h>
#include <algorithm>
#include <cmath>

namespace dq {
namespace {
using namespace ui;

Player* mePlayer(App& a) { return a.session && a.session->player && !a.session->player->dead ? a.session->player : nullptr; }
ImU32 tintOf(const std::string& cls, int alpha) {
  const vec3 c = galaxyClassTint(cls);
  return IM_COL32((int)std::clamp(c.x * 255.f, 0.f, 255.f), (int)std::clamp(c.y * 255.f, 0.f, 255.f), (int)std::clamp(c.z * 255.f, 0.f, 255.f), alpha);
}
std::string lyWords(double ly) {
  const long n = std::lround(ly); std::string t = std::to_string(n);
  for (int i = (int)t.size() - 3; i > 0; i -= 3) t.insert((size_t)i, ",");
  return t + " ly";
}
std::string starName(const GalaxyStar& s) {
  if (s.home) return "Home";
  if (s.centre) return "The Centre";
  if (const StarSystem* st = starSystem(s.key)) if (!st->name.empty()) return st->name;
  return s.key;
}

class GalaxyScreen : public Screen {
public:
  const char* id() const override { return "galaxy"; }
  bool pausesGame() const override { return false; }
  void update(App& a, double dt) override {
    frames++;
    if (!mePlayer(a) || !a.session->level) { a.popScreen(); return; }
    if (frames > 1 && inventoryClosePressed(a, true)) { a.popScreen(); return; }
    Input& in = a.input;
    for (const PadState& ps : in.pads()) {   // (a pad: the right stick turns, the triggers zoom)
      yaw += ps.rstick.x * (float)dt * 1.8f; pitch = std::clamp(pitch + ps.rstick.y * (float)dt * 1.4f, -1.45f, 1.45f);
      dist *= std::pow(1.6f, (ps.lt - ps.rt) * (float)dt * 2.f);
    }
    if (in.pressed(Act::MenuRight)) step = +1;
    if (in.pressed(Act::MenuLeft)) step = -1;
    if (in.pressed(Act::MenuX)) filter = (filter + 1) % 3;
    if (in.pressed(Act::MenuOk)) choose = true;
    dist = std::clamp(dist, 6.f, 900.f);
  }
  void draw(App& a) override {
    Player* p = mePlayer(a);
    if (!p || !a.session->level) return;
    Level& lv = *a.session->level;
    const GalaxyMapView V = galaxyMapView(lv, 2);   // (the widest: the camera's distance shows as much of it as it reaches)
    const float z = Z();
    const ImGuiIO& io = ImGui::GetIO();
    // the chosen star (the ship's star table's choice), stepped through nearest first
    std::string chosen = galaxyMapChoice();
    int ci = galaxyMapStarIndex(V, chosen);
    if (ci < 0) {   // (none chosen yet: the nearest not been to in reach shown, as the star table does; chosen only when you say)
      for (int i = 0; i < (int)V.stars.size() && ci < 0; i++) if (!V.stars[(size_t)i].here && V.stars[(size_t)i].reach && !V.stars[(size_t)i].visited) ci = i;
      for (int i = 0; i < (int)V.stars.size() && ci < 0; i++) if (!V.stars[(size_t)i].here) ci = i;
    }
    std::vector<int> shown;
    for (int i = 0; i < (int)V.stars.size(); i++) {
      const GalaxyMapStar& m = V.stars[(size_t)i];
      if (m.here || m.s.centre || m.trail || m.course) { shown.push_back(i); continue; }
      if (filter == 1 && !m.reach) continue;
      if (filter == 2 && !m.visited) continue;
      shown.push_back(i);
    }
    if (step != 0 && !shown.empty()) {
      int at = 0; for (int k = 0; k < (int)shown.size(); k++) if (shown[(size_t)k] == ci) at = k;
      do { at = (at + step + (int)shown.size()) % (int)shown.size(); } while (V.stars[(size_t)shown[(size_t)at]].here && shown.size() > 1);
      ci = shown[(size_t)at]; chosen = V.stars[(size_t)ci].s.key;
      if (!lv.isRemote()) setGalaxyMapChoice(chosen);
      step = 0;
    }
    if (choose && ci >= 0 && !lv.isRemote()) setGalaxyMapChoice(V.stars[(size_t)ci].s.key);
    choose = false;
    // the camera: round the chosen star (eased toward it; your own star when none), turned by yaw / pitch, dist ly out
    const glm::dvec3 focusWant = ci >= 0 ? V.stars[(size_t)ci].s.pos : V.herePos;
    if (!haveFocus) { focus = focusWant; haveFocus = true; }
    focus += (focusWant - focus) * std::min(1.0, (double)io.DeltaTime * 4.0);
    const float cy = std::cos(yaw), sy = std::sin(yaw), cp = std::cos(pitch), sp = std::sin(pitch);

    book.keysTurn = false;
    book.begin(a, "##galaxy", {{"Galaxy", "compass"}});
    BookRows R;
    // ---- the left page: the map, a window onto the stars ----
    const float mapH = book.pageH() * 0.97f;
    BookRow mapRow; mapRow.h = mapH;
    int clicked = -1;
    mapRow.draw = [&](ImDrawList* dl, ImVec2 lo, float w) {
      const float h = mapH;
      const ImVec2 hi(lo.x + w, lo.y + h), C(lo.x + w * 0.5f, lo.y + h * 0.5f);
      const float f = std::min(w, h) * 0.9f;
      dl->AddRectFilled(lo, hi, IM_COL32(4, 8, 20, 245), 6 * z);
      dl->PushClipRect(lo, hi, true);
      const bool inMap = io.MousePos.x >= lo.x && io.MousePos.x <= hi.x && io.MousePos.y >= lo.y && io.MousePos.y <= hi.y;
      if (inMap && ImGui::IsMouseDragging(0)) { const ImVec2 d = io.MouseDelta; yaw += d.x * 0.006f; pitch = std::clamp(pitch + d.y * 0.006f, -1.45f, 1.45f); if (std::fabs(d.x) + std::fabs(d.y) > 0) dragged = true; }
      if (inMap && io.MouseWheel != 0) dist = std::clamp(dist * std::pow(0.85f, io.MouseWheel), 6.f, 900.f);
      auto project = [&](const glm::dvec3& g, ImVec2& out, float& depth) {
        const glm::dvec3 d = g - focus;
        const float x1 = (float)(d.x * cy - d.z * sy), z1 = (float)(d.x * sy + d.z * cy);   // (turned round the up axis)
        const float y2 = (float)d.y * cp - z1 * sp, z2 = (float)d.y * sp + z1 * cp;        // (then tipped)
        depth = z2 + dist;
        if (depth < 0.5f) return false;
        out = ImVec2(C.x + x1 / depth * f, C.y - y2 / depth * f);
        return true;
      };
      for (int k = -4; k <= 4; k++) {   // a faint grid on the galaxy's plane through the focus
        ImVec2 a0, a1; float d0, d1; const double s = dist * 0.5;
        if (project(focus + glm::dvec3(k * s * 0.25, 0, -s), a0, d0) && project(focus + glm::dvec3(k * s * 0.25, 0, s), a1, d1)) dl->AddLine(a0, a1, IM_COL32(60, 110, 170, 30), 1 * z);
        if (project(focus + glm::dvec3(-s, 0, k * s * 0.25), a0, d0) && project(focus + glm::dvec3(s, 0, k * s * 0.25), a1, d1)) dl->AddLine(a0, a1, IM_COL32(60, 110, 170, 30), 1 * z);
      }
      {   // the reach: a ring round your star on the plane
        ImVec2 prev; bool have = false;
        for (int k = 0; k <= 64; k++) {
          const double an = 6.2831853 * k / 64; ImVec2 q; float dq;
          if (project(V.herePos + glm::dvec3(std::cos(an) * V.shownRange, 0, std::sin(an) * V.shownRange), q, dq)) { if (have) dl->AddLine(prev, q, V.range > 0 ? IM_COL32(110, 200, 255, 160) : IM_COL32(110, 130, 160, 90), 1.5f * z); prev = q; have = true; } else have = false;
        }
      }
      {   // the way to the Centre: dashed out from your star
        const glm::dvec3 dir = glm::normalize(V.toCore);
        for (int k = 0; k < 10; k++) {
          ImVec2 p0, p1; float e0, e1;
          if (project(V.herePos + dir * (V.shownRange * (0.2 + k * 0.18)), p0, e0) && project(V.herePos + dir * (V.shownRange * (0.29 + k * 0.18)), p1, e1)) dl->AddLine(p0, p1, IM_COL32(255, 190, 90, 180), 1.5f * z);
        }
        ImVec2 tip; float et;
        if (project(V.herePos + dir * (V.shownRange * 2.0), tip, et)) text(dl, F_SMALL, tip, IM_COL32(255, 200, 110, 235), ("THE CENTRE " + lyWords(V.coreLy)).c_str());
      }
      struct Dot { ImVec2 q; float depth; int i; };
      std::vector<Dot> dots;
      for (int i : shown) { ImVec2 q; float d; if (project(V.stars[(size_t)i].s.pos, q, d)) dots.push_back({q, d, i}); }
      std::sort(dots.begin(), dots.end(), [](const Dot& x, const Dot& y) { return x.depth > y.depth; });
      int hover = -1; float hoverD = 12 * z;
      for (const Dot& o : dots) {
        const GalaxyMapStar& m = V.stars[(size_t)o.i];
        const float r = std::clamp((1.2f + m.s.size * 0.9f) * 60.f / o.depth, 1.5f, 9.f) * z;
        const int al = m.reach || m.here ? 255 : 120;
        dl->AddCircleFilled(o.q, r * 2.2f, tintOf(m.s.cls, al / 8), 16);
        dl->AddCircleFilled(o.q, r, tintOf(m.s.cls, al), 16);
        if (m.visited && !m.here) dl->AddCircle(o.q, r + 3 * z, IM_COL32(120, 230, 140, 200), 16, 1.5f * z);
        if (m.here) dl->AddCircle(o.q, r + 5 * z, IM_COL32(255, 210, 120, std::fmod(ImGui::GetTime(), 0.8) < 0.5 ? 255 : 110), 20, 2 * z);
        if (m.trail) dl->AddCircle(o.q, r + 6 * z, IM_COL32(196, 136, 255, 230), 20, 2 * z);
        if (m.guide) dl->AddCircle(o.q, r + 3 * z, IM_COL32(196, 136, 255, 140), 12, 1 * z);
        if (m.s.centre) dl->AddCircle(o.q, r + 8 * z, IM_COL32(255, 200, 110, 230), 24, 2 * z);
        const float dm = std::hypot(io.MousePos.x - o.q.x, io.MousePos.y - o.q.y);
        if (inMap && dm < hoverD) { hoverD = dm; hover = o.i; }
      }
      if (hover >= 0 && ImGui::IsMouseReleased(0) && !dragged && !V.stars[(size_t)hover].here) clicked = hover;
      if (ImGui::IsMouseReleased(0)) dragged = false;
      if (!V.to.empty()) if (const int ti = galaxyMapStarIndex(V, V.to); ti >= 0) {   // under way: the course, the ship along it
        ImVec2 a0, b0; float d0, d1;
        if (project(V.herePos, a0, d0) && project(V.stars[(size_t)ti].s.pos, b0, d1)) { dl->AddLine(a0, b0, IM_COL32(255, 210, 120, 230), 2 * z); dl->AddCircleFilled(ImVec2(a0.x + (b0.x - a0.x) * V.progress, a0.y + (b0.y - a0.y) * V.progress), 4 * z, IM_COL32(255, 210, 120, 255)); }
      }
      if (ci >= 0) {   // chosen: the line out to it, a ring round it, its name
        ImVec2 a0, b0; float d0, d1;
        if (project(V.herePos, a0, d0) && project(V.stars[(size_t)ci].s.pos, b0, d1)) {
          dl->AddLine(a0, b0, IM_COL32(110, 200, 255, 170), 1.5f * z);
          dl->AddCircle(b0, 11 * z, IM_COL32(110, 200, 255, std::fmod(ImGui::GetTime(), 1.0) < 0.6 ? 255 : 140), 24, 2 * z);
          text(dl, F_SMALL, ImVec2(b0.x + 14 * z, b0.y - 8 * z), IM_COL32(200, 235, 255, 255), starName(V.stars[(size_t)ci].s).c_str());
        }
      }
      if (V.trailStep > 0) {   // the trail's guide stars dotted from here to the fragment's star
        ImVec2 prev; float dp; bool have = project(V.herePos, prev, dp);
        for (const std::string& g : V.trailGuides) if (const int gi = galaxyMapStarIndex(V, g); gi >= 0) {
          ImVec2 q; float dq; if (project(V.stars[(size_t)gi].s.pos, q, dq)) { if (have) dl->AddLine(prev, q, IM_COL32(196, 136, 255, 120), 1 * z); prev = q; have = true; }
        }
        ImVec2 q; float dq; if (have && project(V.trailPos, q, dq)) dl->AddLine(prev, q, IM_COL32(196, 136, 255, 120), 1 * z);
      }
      if (hover >= 0 && hover != ci) { ImVec2 q; float d; if (project(V.stars[(size_t)hover].s.pos, q, d)) text(dl, F_SMALL, ImVec2(q.x + 10 * z, q.y - 8 * z), IM_COL32(220, 235, 255, 255), starName(V.stars[(size_t)hover].s).c_str()); }
      dl->PopClipRect();
    };
    R.push_back(std::move(mapRow));
    // ---- the right page: the chosen star's card, then your own star's and the keys ----
    const char* FL[3] = {"every star", "the stars in reach", "the stars you've been to"};
    if (ci >= 0) {
      const GalaxyMapStar& m = V.stars[(size_t)ci];
      book.heading(R, starName(m.s), ink::head, true);
      book.para(R, galaxyClassWord(m.s.cls) + ", " + lyWords(m.ly) + " away");
      book.para(R, m.reach ? "In the drive's reach" : "Out of the drive's reach", m.reach ? ink::good : ink::bad);
      if (m.visited) book.para(R, "You have been there", ink::good);
      if (m.trail) book.para(R, "The next Realm Fragment's star (" + std::to_string(V.trailStep) + " of 10)", ink::head);
      if (m.guide) book.para(R, "On the way to the next fragment", ink::head);
      if (m.sitesLocated) book.para(R, std::to_string(m.sitesLocated) + " places located on its worlds", ink::head);
      if (const StarSystem* st = starSystem(m.s.key)) book.para(R, std::to_string(st->worlds.size()) + " worlds" + (st->station ? ", a station" : "") + ", " + st->people, ink::muted, F_SMALL);
      NavDest d;
      if (shipJumpDest(lv, m.s.key, d)) book.para(R, d.can ? "A jump: " + std::to_string(d.cost) + " fuel cells" : d.why, d.can ? ink::good : ink::bad, F_SMALL);
      book.para(R, "Chosen: the ship's star table lights it, and its nav jumps there", ink::muted, F_SMALL);
    } else book.heading(R, "Pick a star", ink::head, true);
    book.gap(R, 8 * z);
    book.sub(R, "Your star");
    book.para(R, lyWords(V.coreLy) + " to the Centre", ink::text, F_SMALL);
    book.para(R, V.range > 0 ? "The drive reaches " + lyWords(V.range) : std::string("No jump drive yet: mend the jump coil"), ink::text, F_SMALL);
    book.gap(R, 8 * z);
    book.sub(R, std::string("Showing ") + FL[filter]);
    if (a.input.usingPad()) { book.keyRow(R, "Right stick", "Turn the map"); book.keyRow(R, "Triggers", "Zoom"); book.keyRow(R, "D-pad", "The next star"); book.keyRow(R, "A", "Choose it"); book.keyRow(R, "X", "What's shown"); }
    else { book.keyRow(R, "Drag", "Turn the map"); book.keyRow(R, "Wheel", "Zoom"); book.keyRow(R, "Click / Left / Right", "Pick a star"); book.keyRow(R, "Enter", "Choose it"); book.keyRow(R, "F", "What's shown"); }
    book.draw({R});
    book.end();
    if (clicked >= 0 && !lv.isRemote()) setGalaxyMapChoice(V.stars[(size_t)clicked].s.key);
    if (a.input.keyDown(SDL_SCANCODE_F) && !fWas) filter = (filter + 1) % 3;
    fWas = a.input.keyDown(SDL_SCANCODE_F);
  }
private:
  int frames = 0, filter = 0, step = 0;
  float yaw = 0.6f, pitch = 0.55f, dist = 160.f;
  bool choose = false, dragged = false, haveFocus = false, fWas = false;
  Book book;
  glm::dvec3 focus{0};
};

}  // namespace

std::unique_ptr<Screen> makeGalaxyScreen() { return std::make_unique<GalaxyScreen>(); }

} // namespace dq
