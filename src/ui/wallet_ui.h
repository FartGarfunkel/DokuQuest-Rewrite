// ui/wallet_ui.h — your bank account on the tablet (sim/wallet.h): the balance on the glass's header strip, at its right
// end beside the tabs (a gold coin and the number, in the strip's own light-on-blue), and a section on the Stats page (the
// balance, the coins you carry, the last few entries).
#pragma once
#include "ui/book.h"

namespace dq {
class Player;
// on the tablet's header strip: right edge at `right`, the strip's top `y` and height `h` (screen px)
void drawWalletChip(ImDrawList* dl, float right, float y, float h, Player& p);
float walletChipWidth(float h);   // the room the strip keeps for it (the tabs centre in what's left)
// the Stats page's section
void walletStatsRows(ui::Book& book, ui::BookRows& r, Player& p);
} // namespace dq
