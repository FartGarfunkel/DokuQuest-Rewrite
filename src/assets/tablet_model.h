// assets/tablet_model.h — the menu tablet's measures (its model: assets/prop_tablet.cpp, the item model "prop:menu_tablet";
// drawn in your hands by render/item_layers.cpp, in the others' by render/char_layer.cpp, its glass by
// render/tablet_glass.h). Model units: the case TABLET_CASE_W across; the screen inside its lip, its face at TABLET_SCREEN_Z.
#pragma once

namespace dq {
constexpr float TABLET_CASE_W = 1.0f, TABLET_CASE_H = 0.66f;
constexpr float TABLET_SCREEN_W = 0.80f, TABLET_SCREEN_H = 0.50f;   // the glass (the menus' spread is fitted to it)
constexpr float TABLET_SCREEN_Z = 0.03f;                            // its face, a little inside the lip
constexpr const char* TABLET_MODEL = "prop:menu_tablet";
} // namespace dq
