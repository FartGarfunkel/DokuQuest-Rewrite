// render/hull_layer.h — the ship's outside as the game draws it (render/hull_layer.cpp: its body and modules as one model,
// its moving parts, its glass and plumes, the same shader and pictures) in a picture with no world open: the title's view
// of your ship (render/menu_scene.cpp). Whatever the game's ship drawing gains (new modules, their glass) shows here too.
#pragma once
#include "common/common.h"
#include <memory>

namespace dq {
class App;
struct FrameCtx;
namespace hull { struct Model; }

class ShipHullPicture {
public:
  explicit ShipHullPicture(App& a);
  ~ShipHullPicture();
  // the model at `model` in frame f: gear and ramps stowed (in orbit), the drive's idle burn `burn` (0..1: 0.45 once
  // mended, as the game), every corner lit as under the open sky; dt runs its flicker
  void draw(const hull::Model& M, const FrameCtx& f, const mat4& model, float burn, double dt, float deploy = 0, vec4 haze = vec4(0));   // haze: the air over it (render/sky.h skyAirHaze); deploy: 1 gear and ramp let down (landed)
private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

} // namespace dq
