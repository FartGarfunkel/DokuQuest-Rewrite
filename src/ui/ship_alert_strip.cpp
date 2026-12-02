// ui/ship_alert_strip.cpp — the ship's warnings on the tablet (sim/ship_alerts.h): while any is on, a strip along the foot of
// the tablet's glass names them, the worst first, red for a warning or worse and amber for a caution, its lamp blinking with
// the alarm's own beat. Heard and shown together: the sound engine plays the same list (audio/ship_director.h).
#include "ui/book.h"
#include "client/app.h"
#include "client/session.h"
#include "sim/ship_alerts.h"
#include "sim/player.h"
#include <imgui.h>
#include <cmath>

namespace dq::ui {

void drawShipAlertStrip(ImDrawList* dl, ImVec2 o, ImVec2 b, float k) {
  App& a = app();
  if (!a.session || !a.session->player || !a.session->level) return;
  static std::vector<ShipAlert> list; static double at = -1;
  const double now = ImGui::GetTime();
  if (now - at > 0.25 || now < at) { at = now; list = shipAlerts(*a.session->level, a.session->player); }
  if (list.empty()) return;
  if (a.session->player->realm != REALM_SHIP) {   // (off the ship: only your own suit's)
    bool own = false; for (auto& x : list) own |= x.key == "air" || x.key == "crewair";
    if (!own) return;
  }
  std::string text;
  for (const ShipAlert& x : list) { if (a.session->player->realm != REALM_SHIP && x.key != "air" && x.key != "crewair") continue; text += (text.empty() ? "" : "   \xC2\xB7   ") + x.text; }
  const int lvl = list[0].level;
  const ImU32 col = lvl >= SHIP_WARNING ? IM_COL32(255, 96, 80, 255) : IM_COL32(255, 196, 90, 255);
  const float fs = ImGui::GetFontSize() * 1.05f;
  const ImVec2 ts = ImGui::GetFont()->CalcTextSizeA(fs, 1e9f, 0, text.c_str());
  const float h = ts.y + 8 * k * 0.25f + 6, w = ts.x + fs * 2.4f;
  const ImVec2 c((o.x + b.x) * 0.5f, b.y - 6 * k);
  const ImVec2 p0(c.x - w * 0.5f, c.y - h), p1(c.x + w * 0.5f, c.y);
  dl->AddRectFilled(p0, p1, IM_COL32(20, 6, 6, 200), h * 0.5f);
  dl->AddRect(p0, p1, col, h * 0.5f, 0, std::max(1.f, 0.5f * k));
  const bool lit = std::fmod(now, lvl >= SHIP_CRITICAL ? 0.8 : 1.6) < (lvl >= SHIP_CRITICAL ? 0.4 : 0.8);
  dl->AddCircleFilled(ImVec2(p0.x + fs * 0.9f, (p0.y + p1.y) * 0.5f), fs * 0.3f, lit ? col : IM_COL32(90, 30, 25, 255));
  dl->AddText(ImGui::GetFont(), fs, ImVec2(p0.x + fs * 1.7f, (p0.y + p1.y - ts.y) * 0.5f), col, text.c_str());
}

} // namespace dq::ui
