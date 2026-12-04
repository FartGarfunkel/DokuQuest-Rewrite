// core/multitool_hold.h — how a multitool sits in the hand (no GL: tools/test_multitool.cpp checks it). Held as a hand gun
// is held: the grip's middle in the fist (the trigger just before it), the barrel along the look toward the crosshair, a
// few degrees in toward the middle of the view and up to meet it, its top up. The tool's model is laid in its picture
// (assets/item_lowpoly_multitool.cpp): f along the barrel up the picture's diagonal, u up off its top, z out of the
// picture; its layout (where its barrel starts and ends, its muzzle) comes from its part pick, so the model, the hold and
// the beam's start agree for every tool.
#pragma once
#include "common/common.h"

namespace dq {

constexpr float MT_HOLD_SCALE = 0.5f;      // a model unit in the hand (blocks)
constexpr float MT_TOE_IN = 0.055f;        // radians toward the middle of the view (about 3 degrees)
constexpr float MT_TOE_UP = 0.02f;         // and up

struct MtLayout {
  float frontF = 0.68f, f0 = 0.66f, f1 = 1.0f, topU = 0.2f, barrelK = 1;   // the receiver's front, the barrel's start and end
  vec2 muzzle{1.0f, 0.07f};                                                // where the beam leaves it (f, u)
};
MtLayout multitoolLayout(u32 seed, int cls);
vec3 multitoolModelPoint(float f, float u, float z = 0);   // the tool's side view -> its model space (the picture's diagonal)
vec3 multitoolGripModel();                                 // the grip's middle, where the fist closes (model space)
vec3 multitoolMuzzleModel(u32 seed, int cls);              // its muzzle (model space)
vec3 multitoolBarrelAxisModel();                           // the barrel's way, forward (model space)
bool parseMultitoolModelKey(const std::string& key, u32& seed, int& cls, int& mk);   // "mt:<seed>:<class>:<mk>" (core/tech_modules.h)
// a model point to where it's drawn, for a fist at `fist` and a look (yaw, pitch as lookVector takes them)
mat4 multitoolHoldMatrix(vec3 fist, float yaw, float pitch, float scale = MT_HOLD_SCALE);
// the same hold for another thing laid in its picture the same way (a gun: render/char_layer.cpp), its own grip in the fist
mat4 aimHoldMatrix(vec3 fist, float yaw, float pitch, float scale, vec3 gripModel);

} // namespace dq
