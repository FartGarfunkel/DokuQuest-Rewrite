// render/multitool_beam.h — where each player's multitool muzzle was drawn this frame (render/char_layer.cpp notes it as it
// draws the tool in their hand; render/multitool_beam_layer.cpp starts their beam there)
#pragma once
#include "common/common.h"

namespace dq {
void noteMultitoolMuzzle(u32 player, glm::dvec3 world);
bool multitoolMuzzle(u32 player, glm::dvec3& world);   // false: none drawn lately
}
