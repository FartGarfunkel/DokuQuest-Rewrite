// render/eye_exposure.h — the eyes' exposure as the grade pass has it (render/post_layer.cpp: the picture's brightness, the
// exposure easing toward what it wants, medium shaders and up), read back a frame late without a stall. A portal's window
// (render/portal_view.cpp) uses it to show the far side at the exposure its own light would give, not this side's.
#pragma once

namespace dq {

struct EyeExposure {
  bool on = false;     // the eyes adapt (else the picture is shown as drawn: exposure 1)
  float now = 1;       // the exposure now
  float lo = 0.82f, hi = 1;   // its range: broad daylight .. the darkest it lifts (the shader level's cap)
};
const EyeExposure& eyeExposure();

} // namespace dq
