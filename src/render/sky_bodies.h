// render/sky_bodies.h — the Sky Kit's body layer (render/sky_bodies.cpp): the star system's planets and moons as smooth
// globes shaded a pixel at a time, their cloud shells, their air's rims and halos, and their rings
#pragma once
#include "render/gl.h"

namespace dq {
struct BodyLook;
// its painted picture (1024 x 512, longitude across; a: how much is sea) and its cloud shell, made once, painted on a thread
// of their own: 0 until they are ready
GLuint skyBodyTexture(const BodyLook* look);
GLuint skyBodyClouds(const BodyLook* look);
void registerSkyBodiesLayer();
// the bodies of this frame's sky (f.sky) drawn without a world open (the title screen's view: render/menu_scene.cpp)
struct FrameCtx;
void drawSkyGlobes(const FrameCtx& f);
} // namespace dq
