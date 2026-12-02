// ui/wallet_ui.cpp — see wallet_ui.h
#include "ui/wallet_ui.h"
#include "ui/ui.h"
#include "ui/theme.h"
#include "sim/wallet.h"
#include "sim/player.h"
#include <imgui.h>

namespace dq {
using namespace ui;

namespace {
float chipW(float h, const std::string& t) {
  const float sc = h * 0.62f / Z() / fontPx(F_SMALL);
  return h * 0.82f + h * 0.3f * 3 + textSize(F_SMALL, t.c_str(), 0, sc).x;
}
}
float walletChipWidth(float h) { return chipW(h, "88,888"); }

void drawWalletChip(ImDrawList* dl, float right, float y, float h, Player& p) {
  const std::string t = coinNumber(walletBalance(p));
  const float z = Z();
  const float sc = h * 0.62f / z / fontPx(F_SMALL);
  const ImVec2 ts = textSize(F_SMALL, t.c_str(), 0, sc);
  const float is = h * 0.82f, pad = h * 0.3f;
  const float w = chipW(h, t);
  const ImVec2 a(std::round(right - w), std::round(y)), b(std::round(right), std::round(y + h));
  dl->AddRectFilled(a, b, IM_COL32(110, 180, 235, 34), h * 0.25f);
  dl->AddRect(a, b, IM_COL32(150, 215, 255, 150), h * 0.25f, 0, std::max(1.f, h * 0.05f));
  drawIcon(dl, WALLET_COIN, ImVec2(a.x + pad, std::round(y + (h - is) * 0.5f)), is, 1.f);
  text(dl, F_SMALL, ImVec2(a.x + pad * 2 + is, std::round(y + (h - ts.y) * 0.5f)), IM_COL32(255, 222, 140, 240), t.c_str(), 0, sc);
}

void walletStatsRows(Book& book, BookRows& r, Player& p) {
  const float z = Z();
  book.gap(r, 6 * z);
  book.heading(r, "Bank account");
  {
    const std::string bal = coinText(walletBalance(p));
    const float lh = textSize(F_BODY, "Ag").y, ih = std::round(lh * 1.25f);
    BookRow row; row.h = ih + 4 * z;
    row.draw = [bal, ih, z](ImDrawList* dl, ImVec2 q, float w) {
      drawIcon(dl, WALLET_COIN, q, ih, 1.f);
      text(dl, F_BODY, ImVec2(q.x + ih + 5 * z, q.y + (ih - textSize(F_BODY, "Ag").y) * 0.5f), ink::head, "Balance");
      const ImVec2 vs = textSize(F_BODY, bal.c_str());
      text(dl, F_BODY, ImVec2(q.x + w - vs.x - 2 * z, q.y + (ih - vs.y) * 0.5f), ink::text, bal.c_str());
    };
    r.push_back(std::move(row));
  }
  book.para(r, "Carried: " + coinText(coinsCarried(p)) + ". Coins are cashed in and drawn out at a station's bank; a station's stalls, "
               "its trade terminal and its jobs deal in the account.", ink::muted, F_SMALL);
  const json& L = walletLog(p);
  for (int i = (int)L.size() - 1, k = 0; i >= 0 && k < 4; i--, k++) {
    const i64 n = L[i].value("n", (i64)0);
    book.para(r, std::string(n >= 0 ? "+" : "-") + coinNumber(n < 0 ? -n : n) + "  " + L[i].value("w", std::string()), n >= 0 ? ink::good : ink::bad, F_SMALL, 8 * z);
  }
}

} // namespace dq
