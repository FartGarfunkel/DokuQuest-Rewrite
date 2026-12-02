// render/creature_sheet.h — a sheet of creatures posed still, for looking at models side by side (smoke scripts:
// {"do":"creatureSheet", ...}, client/test_script.cpp). Each cell is one creature (or the local player's body, for
// scale) seen from a turn about it, all at one scale, lit as the world lights them at noon, drawn the way the world
// draws them (render/creature_layer.cpp's shader and models), into a PNG.
//   {"do":"creatureSheet", "path":"sheet.png", "cell":[320,320], "span":2.4,
//    "rows":[[{"player":true,"yaw":135}, {"type":"pig","yaw":90}, {"type":"sheep","yaw":135,"sheared":true},
//             {"type":"sheep","color":"red","baby":true,"look":0}]]}
// yaw in degrees: 90 its side (facing left), 135 three-quarter front, 45 three-quarter back. look: 0 voxel, 1 low-poly
// (default: the current one). span: blocks from the bottom of a cell to its top (a cell may give its own).
// fly: in the air (a dragon's or bird's flying pose); phase: where a dragon's wing beat is (3.14: level and open);
// saddled: wearing its saddle. focus: a part's name, to centre the cell on it (with a small span: a close look at a head).
// water: swimming (a fish upright, a squid hanging under its mantle). puffed: a pufferfish blown up. tilt: [pitch, roll]
// radians, on a wall (1.57, 0) or a ceiling (0, 3.14) as a spider climbs. camPitch: the camera's look down (0.2; higher
// sees a flier's wings from above). A creature's own tint (mobs.json "tint") shows. walk: mid-stride at this phase of its
// walk (radians; walkAmt, speed); fit: the cell framed to the creature's own size. data: its state merged in (a guardian
// standing open: {"gExposed": 2}); swing: mid-blow (its swing's seconds left).
#pragma once
#include "common/fs.h"

namespace dq {
class GameSession;
bool renderCreatureSheet(GameSession& s, const json& spec, const std::string& path);
} // namespace dq
