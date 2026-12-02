// render/tablet_glass.h — the menu tablet in the hands (docs/superpowers/specs/2026-12-01-tablet-inventory-design.md):
// its case (the low-poly model, assets/prop_tablet.cpp) and its screen, glass you see the world through, softly blurred
// and tinted, with the menus on it (assets/shaders/tablet_glass.glsl). In your own hands (render/item_layers.cpp) the
// world behind is the frame drawn so far, copied the moment before the glass goes in; in the others' (render/
// char_layer.cpp) their screen's picture comes over the network and the glass shows its own blue under it.
#pragma once
#include "render/frame.h"
#include "assets/voxel.h"

namespace dq {

// the case, in a voxel pass: `frame` maps the model's units (assets/tablet_model.h) to the pass's space
void drawTabletCase(VoxelRenderer& VR, const mat4& frame, VoxelLight L);
// the screen's place in the model's units: a unit quad (-0.5..0.5) scaled and moved onto the glass inside the lip
mat4 tabletScreenMatrix(const mat4& frame);
// copies what is drawn so far (the world, before the hands' things) for the glass to show through: call once in the
// overlay pass, before drawTabletGlass (cheap: only while a tablet is open)
void tabletGlassCaptureWorld();
// the glass with the menus' picture on it (menuTex 0: none, the glass alone; uv its part of the picture), the world
// behind from the copy (world false: the glass's own blue). lightK: how lit the place is (0.25 dark .. 1 day)
void drawTabletGlass(const FrameCtx& f, const mat4& viewProj, const mat4& screen, unsigned menuTex, vec4 uv, bool world, float lightK);

} // namespace dq
