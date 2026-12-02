// render/space_backdrop.h — space's backdrop for a star system (render/space_backdrop.cpp, assets/shaders/space_bake.glsl):
// its bands of colour, its nebulae, its lanes of dust and the galaxy's band of light, painted once on the card into a
// picture of the whole sky in the system's own frame (longitude across, latitude up) and kept while you are there. The
// sky (render/sky.cpp, sky.glsl) lays it behind the stars, the sun and the bodies.
#pragma once
#include "render/gl.h"

namespace dq {
struct SystemModel; struct SkyPalette;
// the picture for this system with these colours: 0 until it is painted (a few strips a frame, so no frame stalls)
GLuint spaceBackdrop(const SystemModel& S, const SkyPalette& pal);
// a small picture of noise that tiles (256 x 256: r soft octaves, g finer ones, b ridged, a fine grain), for what the
// sky draws every frame (the cloud decks, the jump's tunnel, the ground's grain from orbit): a texture lookup costs far
// less than the noise worked out a pixel at a time
GLuint spaceNoiseTexture();
} // namespace dq
