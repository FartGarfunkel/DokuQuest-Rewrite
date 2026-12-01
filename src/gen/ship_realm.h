// gen/ship_realm.h — the ship you start aboard (world type "ship", the side realm REALM_SHIP; gen/ship_realm.cpp)
#pragma once

namespace dq {

// the ship's deck: band-local y you stand at aboard (the realm is one band, stored as the Overworld's); its teleporter pad
// is in the deck at (0, SHIP_DECK_Y, 0), and you come aboard standing beside it
constexpr int SHIP_DECK_Y = 128;
constexpr int SHIP_PAD_X = 0, SHIP_PAD_Z = 0;

// the ship's lamps (x, z; in its roof, band-local y SHIP_DECK_Y + 4): dark on emergency power; the first two light when the
// main breaker is thrown, the last two stay out till the power couplings are mended. The emergency lights (red, on the
// deck) go out when the power comes back. The breaker panel, in the engine room's wall; the status board on the bridge.
constexpr int SHIP_LAMPS[4][2] = {{0, -4}, {0, 4}, {0, 0}, {0, 8}};
constexpr int SHIP_EMERGENCY[2][2] = {{-3, -4}, {3, 5}};
constexpr int SHIP_BREAKER[3] = {-4, SHIP_DECK_Y + 1, 7};
constexpr int SHIP_STATUS[3] = {-2, SHIP_DECK_Y, -6};
// the status board's four lines for the ship as it is (power on or not)
inline void shipStatusLines(bool power, const char* out[4]) {
  out[0] = power ? "POWER: ON" : "POWER: EMERGENCY"; out[1] = "TELEPORT: LOCAL"; out[2] = "DRIVE: BURNT OUT"; out[3] = "FUEL: EMPTY";
}

void registerShipWorldGen();

} // namespace dq
