// ui/market_app.cpp — the trade terminal's market app (ui/station_apps.h): filled in with the system's market
#include "ui/station_apps.h"
#include "ui/ui.h"
#include "ui/book.h"
#include <imgui.h>

namespace dq {

void marketAppDraw(App& a, Level&, Player&, StationAppState&, const StationAppIn&, int page) {
  if (page == 0) ui::bookPageTitle(a, "Market");
  ImGui::TextDisabled("The market isn't open yet.");
}

} // namespace dq
