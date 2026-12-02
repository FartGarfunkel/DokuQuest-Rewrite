// render/sky_bodies.h — the Sky Kit's body layer (render/sky_bodies.cpp): the star system's planets and moons as faceted
// lit globes, their air's rims and their rings
#pragma once
#include "render/gl.h"

namespace dq {
struct BodyLook;
// its painted picture (512 x 256, longitude across), made once, painted on a thread of its own: 0 until it is ready
GLuint skyBodyTexture(const BodyLook* look);
void registerSkyBodiesLayer();
// the bodies of this frame's sky (f.sky) drawn without a world open (the title screen's view: render/menu_scene.cpp)
struct FrameCtx;
void drawSkyGlobes(const FrameCtx& f);
} // namespace dq
