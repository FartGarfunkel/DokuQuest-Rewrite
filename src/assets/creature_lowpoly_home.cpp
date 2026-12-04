// assets/creature_lowpoly_home.cpp — the pieces a home creature made on the creature kit carries that its body plan's
// shaper does not know (tools/port/home_beasts.py: the "f_" parts): a platypus's bill and its paddle of a tail, a
// rhinoceros's horns, a hammerhead's hammer, a mushroom's cap, barbels and whiskers, fins and crests, a beard, a crown,
// a glowing heart, the gem of a phage's head. Each is shaped from its box by its kind (the name between "f_" and the
// next "_"), rooted in the part it grows from where it stands out of it (its root is the end at its pivot).
// Then whatever is left of a kit creature after its plan's shaper and its trappings is shaped by what it is
// (creature_lowpoly_kit.h shapeRest), so no part of it stays a box of voxels.
#include "assets/creature_lowpoly_kit.h"
#include "assets/creature_lowpoly_small.h"
#include <cmath>
#include <algorithm>

namespace dq::lpc {
namespace {

vec3 halfOf(const Part& P) { return glm::max(P.mx - P.mn, vec3(1e-3f)) * 0.5f; }

// a mushroom's cap: a dome over a flat underside, wider than its stalk, its rim rounded under
void cap(Part& P) {
  const vec3 h = halfOf(P);
  Loft L = sm::loftOf(1, {{0, 0.82f, 0.82f}, {0.18f, 1, 1}, {0.45f, 0.94f, 0.94f}, {0.8f, 0.66f, 0.66f}, {1, 0.34f, 0.34f}}, h.x * 0.42f, h.z * 0.42f, 1);
  L.dome[1] = h.y * 0.35f; L.dome[0] = -h.y * 0.12f;
  P.loft(L);
}
// a gem of a head (a phage's capsid): an eight-sided bead, pointed top and bottom
void gem(Part& P) {
  const vec3 h = halfOf(P);
  Loft L = sm::loftOf(1, {{0, 0.42f, 0.42f}, {0.3f, 1, 1}, {0.7f, 1, 1}, {1, 0.42f, 0.42f}}, h.x * 0.42f, h.z * 0.42f, 0);
  L.dome[0] = L.dome[1] = h.y * 0.25f;
  P.loft(L);
}
// a crown: a squat band round the head, points standing up from its rim
void crown(Part& P) {
  const vec3 h = halfOf(P), c = (P.mn + P.mx) * 0.5f;
  const float band = std::max(0.6f, h.y * 0.7f);
  Loft L = sm::loftOf(1, {{0, 1, 1}, {1, 1.04f, 1.04f}}, h.x * 0.25f, h.z * 0.25f, 0.5f);
  L.ownBox = true; L.mn = P.mn; L.mx = vec3(P.mx.x, P.mn.y + band, P.mx.z);
  P.loft(L);
  const u32 col = shadeCol(P.mean(), 1.08f);
  for (int i = 0; i < 6; i++) {
    const float a = i * PI / 3 + PI / 6;
    const vec3 at(c.x + std::sin(a) * h.x * 0.86f, P.mn.y + band - 0.15f, c.z + std::cos(a) * h.z * 0.86f);
    P.tube({{at, vec3(1, 0, 0), 0.38f, 0.38f, col}, {at + vec3(0, h.y * 2 - band + 0.15f, 0), vec3(1, 0, 0), 0.05f, 0.05f, col}}, 4, true, true);
  }
}

} // namespace

void shapeFeatures(Build& B) {
  for (const RigPart& r : B.M.parts) {
    if (r.name.rfind("f_", 0) != 0 || B.isShaped(B.M.find(r.name))) continue;
    Part* P = B.part(r.name);
    if (!P) continue;
    const size_t e = r.name.find('_', 2);
    const std::string k = r.name.substr(2, e == std::string::npos ? std::string::npos : e - 2);
    Gen g;
    if (k == "bill") { g.bev = 0.45f; g.round = 1; g.tip = 1.12f; g.ends = 0.9f; g.axis = 2; rooted(*P, g); }        // flat, flaring to a round end
    else if (k == "paddle") { g.bev = 0.45f; g.round = 1; g.tip = 0.82f; g.ends = 0.9f; g.axis = 2; generic(*P, g); }  // a flat tail
    else if (k == "horn") { g.bev = 0.45f; g.tip = 0.14f; rooted(*P, g); }
    else if (k == "tusk") { g.bev = 0.45f; g.tip = 0.24f; g.curve = vec2(0, 0.8f); rooted(*P, g); }
    else if (k == "spike") { g.bev = 0.45f; g.tip = 0.1f; rooted(*P, g); }
    else if (k == "hammer") { g.bev = 0.42f; g.round = 1; g.ends = 0.72f; g.axis = 0; generic(*P, g); }
    else if (k == "cap") cap(*P);
    else if (k == "gem") gem(*P);
    else if (k == "crown") crown(*P);
    else if (k == "whisker" || k == "feeler" || k == "proboscis") { g.bev = 0.5f; g.tip = 0.25f; rooted(*P, g); }
    else if (k == "fin" || k == "crest" || k == "frill") { g.bev = 0.32f; g.tip = 0.35f; g.ends = 0.9f; rooted(*P, g); }
    else if (k == "beard") { g.bev = 0.4f; g.tip = 0.4f; g.puff = 0.15f; rooted(*P, g); }
    else if (k == "tuft") { g.bev = 0.45f; g.round = 1; g.tip = 0.55f; g.puff = 0.3f; generic(*P, g); }
    else { g.bev = 0.45f; g.round = 1; g.ends = 0.8f; g.puff = 0.12f; generic(*P, g); }   // a heart, a nose, a lump, an eye, a sac
  }
}

void finishKitCreature(Build& B) {
  shapeFeatures(B);
  sm::shapeTrappings(B);
  shapeRest(B);
}

} // namespace dq::lpc
