// ui/visor_hud.h — the helmet seen from inside in first person (the owner: "our helmets show first person"): with a suit
// helmet on, its padded rim round the edges of the view (the pack's grey wool, as its lining: assets/suit_model.cpp, in the
// pack's own texels), the seal ring where the visor meets it, the glass faintly tinted with a reflection, a few scuffs and a
// breath of condensation low down; the middle of the view clear. On the glass, the visor's readout (sim/visor.h): the tank's
// O2 and seconds, the air line it's on, the air out here, the visor sealed, the jetpack's charge, the warnings across the
// top — moving a little behind your look and with your step, as a helmet does. With the helmet off, none of it: the plain HUD.
#pragma once

struct ImDrawList;

namespace dq {
class GameSession;

bool visorHudOn(GameSession& s);   // a helmet worn, seen from your own eyes (first person, not through a spyglass)
// the rim and the glass (always, while it's on), the readout on it (not while the HUD is hidden)
void drawVisor(GameSession& s, ImDrawList* dl, float W, float H, float z, bool hudHidden);

} // namespace dq
