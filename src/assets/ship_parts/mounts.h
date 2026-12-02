// assets/ship_parts/mounts.h — what the add-on families share (scanners.cpp, shields.cpp, turrets.cpp, generators.cpp,
// hoppers.cpp, cargo_pods.cpp, lights.cpp, decorations.cpp): where a mount stands on its host's face, its own frame there,
// and the pieces they're built of. A part is built in its frame (n out of the face, a along the ship), so the same part
// stands on a roof, hangs under a belly or juts from a flank.
//
// A mount's place, its "at" param (from its host's fore cell, as every mount's measures are):
//   top     [x, z]       on the roof: on what the roof carries there (the planes its host built facing up under its foot: a
//                        segment of a stepped spine, a raked cowl), else its flat or the shoulder; or [x, z, y] at y
//   belly   [x, z]       under the keel (what's built there facing down), or [x, z, y]
//   flanks  [z, y]       on the flank (x the host's flank, the plates' face), or [z, y, x] out at |x|
#pragma once
#include "assets/ship_parts/families.h"

namespace dq::hull {

// the add-on families (one file each), all registered by registerAddonParts (families.h)
void registerScannerParts();
void registerShieldParts();
void registerTurretParts();
void registerGeneratorParts();
void registerHopperParts();
void registerCargoPodParts();
void registerLightParts();
void registerDecorationParts();

// a mount's builder registered with its default scale: it builds the part at its own size about its foot, then the part is
// scaled (its "scale" param, else `scale`) with its moving parts; its plates' cells stay about a block, its fills' pictures
// a picture a block
void registerMountBuilder(const std::string& name, PartBuilder fn, float scale);

struct MountFrame {
  vec3 o{0};              // its foot on the face
  vec3 n{0, 1, 0};        // out of the face
  vec3 a{0, 0, 1};        // along the ship (aft)
  vec3 w{1, 0, 0};        // n x a: across on the roof, up the port flank, down the starboard one, across under the belly
  vec3 up{0, 1, 0};       // the part's "up" (on the roof or under the belly n; on a flank the world's up)
  bool flank = false;
  vec3 at(float along, float across, float out) const { return o + a * along + w * across + n * out; }
};
MountFrame mountFrame(const PartCtx& c, const char* key = "at");

// a face laid with plate pictures a cell at a time (cells about a block: `cell`), its middle fc, its normal N, its "up" V
// (its across is V x N): plates where it's big enough, a fill where it's too small for a plate picture to read
void plateFace(Builder& b, vec3 fc, vec3 N, vec3 V, float w, float h, const std::vector<int>& mats, float proud = 0.05f, int smallFill = M_MID, float cell = 1.f);
// a chamfered box whose faces are laid with plates (faces: which of +U, -U, +V, -V, +W, -W: bits 1, 2, 4, 8, 16, 32)
enum : unsigned { FU = 1, FNU = 2, FV = 4, FNV = 8, FW = 16, FNW = 32, FALL = 63 };
void platedBox(Builder& b, vec3 c, vec3 U, vec3 V, vec3 W, vec3 h, float ch, int body, const std::vector<int>& mats, unsigned faces, float proud = 0.05f);
// an octagonal foot: from `sink` under the face (so it meets a raked or curved one) up to h, its rim lit, a plated top
// ring round `topR` (the part on it)
void plinth(Builder& b, const MountFrame& F, float r, float h, float sink = 0.25f, int sides = 8);
// a ring standing out of a drum's surface (c on its axis, t0..t1 along it, radius r, standing `out` proud): a glow band or
// a lit collar
void collar(Builder& b, vec3 c, vec3 axis, vec3 up, int n, float t0, float t1, float r, float out, int mat, int sideMat = -1);
// a bar between two points (a square section `hw` half wide, chamfered): frames, struts, rails
void bar(Builder& b, vec3 p, vec3 q, float hw, int mat, vec3 upHint = vec3(0, 1, 0));
// a whip antenna: a thin mast from p along d, h long, a nav light at its tip
void whip(Builder& b, vec3 p, vec3 d, float h, int tip = M_NAV_RED);
// a rotation as one turn (axis, angle): q2 after q1, about axes through one point (a turret's barrels: their elevation,
// then the head's traverse)
void composeTurns(vec3 axis1, float angle1, vec3 axis2, float angle2, vec3& axis, float& angle);

} // namespace dq::hull
