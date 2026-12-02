// ui/nav_screen.cpp — the ship's navigation table (sim/ship.h): the places the ship can go, written in the book. On the
// left, the home world and the other worlds of the home system, the one the ship is over marked; on the right, the chosen
// one's card: what kind of world, how dangerous, its gravity, air, warmth by day and night, radiation, and the trip there:
// how long, the fuel there and back, the tank after. Up and down (or the d-pad) choose, the button or A sets off.
#include "ui/ui.h"
#include "ui/book.h"
#include "client/app.h"
#include "audio/audio.h"
#include "client/session.h"
#include "sim/ship.h"
#include "sim/level.h"
#include "sim/suit.h"
#include "gen/space_bodies.h"
#include <imgui.h>
#include <cmath>

namespace dq {

namespace {

const char* tierWord(int t) { return t <= 0 ? "safe" : t == 1 ? "harsh" : t == 2 ? "hostile" : t == 3 ? "deadly" : "lethal"; }
ImVec4 tierCol(int t) { return t <= 0 ? ImVec4(0.55f, 0.85f, 0.5f, 1) : t == 1 ? ImVec4(0.95f, 0.85f, 0.4f, 1) : t == 2 ? ImVec4(0.98f, 0.6f, 0.3f, 1) : ImVec4(0.95f, 0.35f, 0.3f, 1); }

// the system the ship is in, drawn small: its star in the middle, each world on its ring (the Moon round the home world,
// Brimstone round the ringed giant Thane), the waystation by the home world; where the ship is, ringed; the chosen place, lit. The worlds
// creep round their rings as the days go by.
struct MapDot { std::string key; vec2 at; float r; ImU32 col; };
std::vector<MapDot> systemMap(Level& lv, const StarSystem* sys, float t) {
  std::vector<MapDot> out;
  auto col = [](vec3 c) { return ImGui::ColorConvertFloat4ToU32(ImVec4(c.x, c.y, c.z, 1)); };
  auto orbit = [&](float radius, float phase, float speed) { const float a = phase + t * speed / std::max(0.2f, radius * std::sqrt(radius)); return vec2(std::cos(a), std::sin(a)) * radius; };
  if (!sys) {
    const vec2 home = orbit(0.42f, 0.6f, 0.05f);
    out.push_back({"home", home, 6, col(vec3(0.35f, 0.6f, 0.95f))});
    out.push_back({"waystation", home + vec2(0.07f, -0.06f), 2.5f, col(vec3(0.9f, 0.9f, 0.95f))});
    if (bodyCard("moon")) out.push_back({"moon", home + orbit(0.11f, 2.2f, 0.4f), 3.5f, col(vec3(0.7f, 0.7f, 0.72f))});
    if (bodyCard("rust")) out.push_back({"rust", orbit(0.64f, 3.4f, 0.05f), 5, col(vec3(0.82f, 0.45f, 0.3f))});
    const vec2 giant = orbit(0.9f, 5.1f, 0.05f);
    out.push_back({bodyCard("thane") ? "thane" : "", giant, 9, col(vec3(0.85f, 0.72f, 0.5f))});   // (the ringed giant: its islands a place too)
    if (bodyCard("brimstone")) out.push_back({"brimstone", giant + orbit(0.13f, 0.9f, 0.3f), 3.5f, col(vec3(0.95f, 0.6f, 0.2f))});
    return out;
  }
  const int n = (int)sys->worlds.size();
  for (int i = 0; i < n; i++) {
    const BodyCard* b = bodyCard(sys->worlds[i]);
    vec3 c = b ? (b->skyKind == "thin" ? b->haze : b->dust) : vec3(0.7f);
    if (b && b->air == "breathable") c = vec3(0.35f, 0.75f, 0.45f);
    const float radius = 0.3f + 0.6f * (n > 1 ? i / (float)(n - 1) : 0.5f);
    out.push_back({sys->worlds[i], orbit(radius, (float)(i * 2.4 + sys->index), 0.05f), 4.f + (b ? b->gravity * 2.5f : 2.f), col(c)});
  }
  return out;
}

class NavScreen : public Screen {
public:
  const char* id() const override { return "nav"; }
  bool pausesGame() const override { return false; }
  // the table's screen waking and going dark; its blips as you choose (audio/ship_sfx.cpp)
  void onOpen(App& a) override { if (a.audio) a.audio->play("ship_ui_open"); }
  void onClose(App& a) override { if (a.audio) a.audio->play("ship_ui_close"); }
  void update(App& a, double) override { if (a.input.pressed(Act::Inventory)) a.popScreen(); }
  void draw(App& a) override {
    GameSession* s = a.session && a.session->player ? a.session.get() : nullptr;
    if (!s) { a.popScreen(); return; }
    Level& lv = *s->level; Player& p = *s->player;
    const float z = ui::Z();
    ui::bookPagesBegin(a, "##nav");
    ui::bookPageTitle(a, "Navigation");
    const auto D = navDestinations(lv);
    ImGui::TextDisabled("In orbit over %s  \xC2\xB7  fuel %d/%d", shipOrbitName(lv).c_str(), shipFuel(lv), shipFuelCap(lv));
    if (shipInTransit(lv)) ImGui::TextColored(ImVec4(0.5f, 0.85f, 1, 1), "Under way: %d seconds to go", (int)std::ceil(shipTransitLeft(lv)));
    ImGui::Dummy(ImVec2(1, 6 * z));
    // up and down choose; A (or the button) sets off
    Input& in = a.input;
    const int n = (int)D.size();
    bool moved = false;
    const int was = sel;   // (a choice made this frame, by the pad or a click: its blip)
    if (n) {
      if (in.pressed(Act::MenuDown) || in.pressed(Act::MenuRight)) { sel = (sel + 1) % n; moved = true; }
      if (in.pressed(Act::MenuUp) || in.pressed(Act::MenuLeft)) { sel = (sel + n - 1) % n; moved = true; }
      sel = std::clamp(sel, 0, n - 1);
    }
    const bool ok = in.pressed(Act::MenuOk);
    std::string go;
    {   // the system map
      const std::string here = shipOrbitKey(lv);
      const StarSystem* sys = systemOfWorld(here);
      const float W = ImGui::GetContentRegionAvail().x, H = 112 * z;
      const ImVec2 o = ImGui::GetCursorScreenPos();
      ImDrawList* dl = ImGui::GetWindowDrawList();
      const ImVec2 c(o.x + W * 0.5f, o.y + H * 0.5f);
      const float Rx = W * 0.46f, Ry = H * 0.44f;   // (the rings seen a little from above: ellipses filling the box)
      dl->AddRectFilled(o, ImVec2(o.x + W, o.y + H), IM_COL32(8, 10, 20, 235), 6 * z);
      for (int k = 0; k < 40; k++) { const u32 h = (u32)(k * 2654435761u + (sys ? sys->index * 977u : 0u)); dl->AddCircleFilled(ImVec2(o.x + (h % 1000) / 1000.f * W, o.y + ((h >> 10) % 1000) / 1000.f * H), 0.8f * z, IM_COL32(200, 200, 220, 90 + (h >> 20) % 100)); }
      const vec3 sc = sys ? sys->starCol : vec3(1.f, 0.92f, 0.6f);
      dl->AddCircleFilled(c, 7 * z, ImGui::ColorConvertFloat4ToU32(ImVec4(sc.x, sc.y, sc.z, 1)));
      dl->AddCircle(c, 10 * z, ImGui::ColorConvertFloat4ToU32(ImVec4(sc.x, sc.y, sc.z, 0.35f)), 0, 2 * z);
      const float t = (float)(lv.info.day + lv.info.time / DAY_LEN);
      const auto dots = systemMap(lv, sys, t);
      const std::string chosen = n ? D[sel].key : std::string();
      for (const MapDot& m : dots) {   // the rings first (a moon's round its world)
        const float rr = glm::length(m.at);
        if (m.key == "moon" || m.key == "brimstone" || m.key == "waystation") continue;
        ImVec2 pts[48]; for (int k = 0; k < 48; k++) { const float a = k / 48.f * 6.2831853f; pts[k] = ImVec2(c.x + std::cos(a) * rr * Rx, c.y + std::sin(a) * rr * Ry); }
        dl->AddPolyline(pts, 48, IM_COL32(120, 130, 160, 70), ImDrawFlags_Closed, 1.f * z);
      }
      for (const MapDot& m : dots) {
        const ImVec2 at(c.x + m.at.x * Rx, c.y + m.at.y * Ry);
        dl->AddCircleFilled(at, m.r * z, m.col);
        if (m.key == "thane") dl->AddEllipse(at, ImVec2(m.r * 1.9f * z, m.r * 0.55f * z), IM_COL32(230, 215, 180, 170), -0.35f, 0, 1.5f * z);   // (its rings)
        if (!m.key.empty() && m.key == here) dl->AddCircle(at, (m.r + 4) * z, IM_COL32(120, 220, 255, 255), 0, 2 * z);   // (the ship's here)
        if (!m.key.empty() && m.key == chosen && chosen != here) dl->AddCircle(at, (m.r + 4) * z, IM_COL32(255, 210, 90, 255), 0, 2 * z);
      }
      ImGui::Dummy(ImVec2(W, H + 2 * z));
    }
    ImGui::BeginChild("##navlist", ImVec2(0, std::max(120.f * z, ImGui::GetContentRegionAvail().y - 8 * z)), false);   // (it scrolls: the jumps make it long)
    for (int i = 0; i < n; i++) {
      const NavDest& d = D[i];
      if (d.jump && (i == 0 || !D[i - 1].jump)) { ImGui::Dummy(ImVec2(1, 4 * z)); ImGui::TextDisabled("Other stars (the jump coil)"); }
      ImGui::PushID(i);
      const bool chosen = sel == i;
      if (chosen) ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonHovered));
      std::string label = (d.jump ? (d.star.empty() ? "Jump: " + d.name : "Jump: " + d.star) : d.name) + (d.here ? "  (here)" : "");
      if (ImGui::Button(label.c_str(), ImVec2(ImGui::GetContentRegionAvail().x, 30 * z))) sel = i;
      if (chosen && moved) ImGui::SetScrollHereY(0.4f);
      if (chosen) ImGui::PopStyleColor();
      ImGui::TextDisabled("   %s%s", d.kind.c_str(), d.tier ? (std::string(" \xC2\xB7 ") + tierWord(d.tier)).c_str() : "");
      ImGui::PopID();
    }
    ImGui::EndChild();
    ui::bookPagesRight("##nav-r");
    if (n) {
      const NavDest& d = D[sel];
      ui::bookPageTitle(a, d.name.c_str());
      ImGui::PushTextWrapPos(0);
      if (!d.star.empty()) ImGui::TextDisabled("%s%s", d.jump ? "Jump to " : "At ", d.star.c_str());
      if (d.tier) ImGui::TextColored(tierCol(d.tier), "Danger: %s", tierWord(d.tier));
      ImGui::TextUnformatted(d.kind.c_str());
      ImGui::Dummy(ImVec2(1, 4 * z));
      if (d.key != "home") {
        // the card, a tick or a cross against the suit you wear
        const SuitStats S = suitOf(p);
        auto mark = [&](bool good) { ImGui::SameLine(); ImGui::TextColored(good ? ImVec4(0.5f, 0.9f, 0.5f, 1) : ImVec4(0.95f, 0.4f, 0.35f, 1), good ? "ok" : "!"); };
        ImGui::Text("Gravity: %s of home's", d.gravity == 0.25f ? "a quarter" : d.gravity == 0.5f ? "half" : (std::to_string((int)std::lround(d.gravity * 100)) + "%").c_str());
        ImGui::Text("Air: %s", d.air == "none" ? "none (a helmet's tank)" : d.air == "thin" ? "thin (a tank lasts four times as long)" : d.air.c_str());
        mark(d.air == "breathable" || S.airMax > 0);
        ImGui::Text("Warmth: %d C by day, %d C by night", (int)d.tempDay, (int)d.tempNight);
        mark(S.mk > 0 && d.tempDay <= S.warmHi && d.tempNight >= S.warmLo);
        ImGui::Text("Radiation: %d", d.rad);
        mark(d.rad <= S.rad);
        if (!d.notes.empty()) { ImGui::Dummy(ImVec2(1, 4 * z)); ImGui::TextDisabled("%s", d.notes.c_str()); }
      } else ImGui::TextDisabled("%s", d.notes.c_str());
      ImGui::Dummy(ImVec2(1, 8 * z));
      if (!d.here) {
        ImGui::Text("The trip: about %d seconds", (int)std::lround(d.seconds + 3));
        if (d.jump) ImGui::Text("Fuel: %d for the jump, %d to jump back", d.cost, d.costBack);
        else ImGui::Text("Fuel: %d there%s", d.crawl ? 0 : d.cost, d.key == "home" ? "" : (", " + std::to_string(d.costBack) + (d.star.empty() ? " back home" : " back to the star")).c_str());
        ImGui::Text("The tank after: %d/%d", d.crawl ? shipFuel(lv) : shipFuel(lv) - d.cost, shipFuelCap(lv));
      }
      if (!d.why.empty()) ImGui::TextColored(d.can ? ImVec4(0.95f, 0.8f, 0.4f, 1) : ImVec4(0.95f, 0.45f, 0.35f, 1), "%s", d.why.c_str());
      ImGui::Dummy(ImVec2(1, 8 * z));
      ImGui::BeginDisabled(!d.can);
      const bool press = ImGui::Button(d.crawl ? "Crawl home##go" : "Set off##go", ImVec2(160 * z, 30 * z)) || ok;
      if (press && d.can) go = d.key;
      else if (ok && !d.can && !d.here && a.audio) a.audio->play(d.why.rfind("Not enough fuel", 0) == 0 ? "ship_no_fuel" : "ship_ui_deny");   // (it can't: the screen says no)
      ImGui::EndDisabled();
      ImGui::TextDisabled("Up and down choose \xC2\xB7 A sets off \xC2\xB7 E closes");
      ImGui::PopTextWrapPos();
    }
    ui::bookPagesEnd();
    if (sel != was && a.audio) a.audio->play("ship_ui_blip");
    if (!go.empty()) { if (a.audio) a.audio->play("ship_ui_confirm"); shipTravelOrSend(lv, p, go); a.popScreen(); }   // (a guest's goes to the host)
  }
private:
  int sel = 0;
};

}  // namespace

std::unique_ptr<Screen> makeNavScreen() { return std::make_unique<NavScreen>(); }

} // namespace dq
