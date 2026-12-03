// ui/tablet_screens.h — the tablet's own tabs (docs/superpowers/specs/2026-12-01-tablet-inventory-design.md), beside the
// inventory: Stats (K) — what your gear makes of you, each number with where it comes from (sim/gear_stats.h), and Tech —
// the suit's three active tech slots and the chips you carry (sim/tech.h). Written on the tablet's glass like every menu
// (ui/book.h); mouse, keyboard and controller (up / down choose, A fits or takes off, LB / RB the tabs).
#pragma once
#include "ui/screen.h"

namespace dq {
std::unique_ptr<Screen> makeStatsScreen();
std::unique_ptr<Screen> makeTechScreen();
std::unique_ptr<Screen> makeGalaxyScreen();   // the galaxy map (ui/galaxy_screen.cpp)
} // namespace dq
