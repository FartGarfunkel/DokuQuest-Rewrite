// gen/ship_realm.h — the ship you start aboard (world type "ship", the side realm REALM_SHIP; gen/ship_realm.cpp)
#pragma once

namespace dq {

// the ship's deck: band-local y you stand at aboard (the realm is one band, stored as the Overworld's); its teleporter pad
// is in the deck at (0, SHIP_DECK_Y, 0), and you come aboard standing beside it
constexpr int SHIP_DECK_Y = 128;
constexpr int SHIP_PAD_X = 0, SHIP_PAD_Z = 0;

void registerShipWorldGen();

} // namespace dq
