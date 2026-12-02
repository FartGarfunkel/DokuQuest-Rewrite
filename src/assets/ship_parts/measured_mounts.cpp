// assets/ship_parts/measured_mounts.cpp — the corvette's wings, side boosters, thrusters and rear engines measured from the
// open-space reference (tools/port/ship_parts/mounts_measured.py: our study tools' numbers, never its meshes): each a mount
// built from the pieces it was measured into (each of its parts a loft of eight-sided sections along its longest way,
// module_mesh.h measuredPiecesAt), plated a cell at a time in the hull's pictures, the flame plumes out of its nozzles while
// the drive burns.
//   measured_mount   params, per face it was measured on ("side": the port side's part, mirrored to starboard; "top";
//                    "belly"; "aft": a rear engine on a section's stern): {pieces, nozzles [[x, y, z (the aft end), r]...],
//                    silhouette}; fold (degrees): a wing that folds up standing landed and lies out flat in flight; offset
//                    [x, y, z] (metres, its own frame) where it was measured round its cell's middle; a face it wasn't
//                    measured for takes its roof's cut turned (under the belly upside down, on a side its up outward)
// The reference's frame for a part: x out from the face it's on (the port side's part: +x out to port), y up from the
// face's middle height (top: from the roof, belly: from the keel), z forward from the middle of the section it's on (a
// rear engine: back from its stern, z <= 0); metres, 7/6 blocks a metre.
#include "assets/ship_parts/families.h"
#include "assets/ship_parts/module_mesh.h"
#include "assets/ship_parts/engine_bits.h"

namespace dq::hull {

mat4 measuredMountFrame(const Section& h, const std::string& face) {
  const float m = 7.f / 6.f, zmid = (h.z0 + h.z1) * 0.5f, ymid = (h.o.yFoot + h.o.yTop) * 0.5f;
  // hull = T + diag(sx, 1, -1) * metre * ref: the reference's forward (+z) the bow (-z); its +x out from a port face (or to
  // port on a top, belly or stern: -x), mirrored for a starboard face
  float sx = -1.f, tx = 0.f, ty = ymid, tz = zmid;
  if (face == "port") { sx = -1.f; tx = -h.o.x; }
  else if (face == "starboard") { sx = 1.f; tx = h.o.x; }
  else if (face == "top") ty = h.o.yRoof;
  else if (face == "belly") ty = h.o.yKeel;
  else if (face == "aft") tz = h.z1;
  return glm::translate(mat4(1), vec3(tx, ty, tz)) * glm::scale(mat4(1), vec3(sx * m, m, -m));
}

mat4 measuredCutLocal(const json& params, const json& cut) {
  const json& o = cut.is_object() && cut.contains("offset") ? cut["offset"] : params.value("offset", json());
  vec3 off(0); if (o.is_array() && o.size() >= 3) off = vec3(o[0].get<float>(), o[1].get<float>(), o[2].get<float>());
  const float turn = cut.is_object() ? cut.value("turn", 0.f) : 0.f;
  return glm::translate(mat4(1), off) * glm::rotate(mat4(1), glm::radians(turn), AY);
}

namespace {

const char* cutOf(const std::string& face) { return face == "top" ? "top" : face == "belly" ? "belly" : face == "aft" ? "aft" : "side"; }

void measuredMount(Builder& b, PartCtx& c) {
  const std::string& face = c.placed.face;
  // its own cut for the face, else one measured for another face turned to this one: a roof's part under the belly
  // upside down, on a side lying on it (its up out from the side)
  std::string cut = cutOf(face);
  mat4 turn(1);
  if (!c.p.value(cut, json()).is_object() && c.p.value("top", json()).is_object()) {
    cut = "top";
    if (face == "belly") turn = glm::scale(mat4(1), vec3(1, -1, 1));
    else if (face == "port" || face == "starboard") turn = mat4(vec4(0, -1, 0, 0), vec4(1, 0, 0, 0), vec4(0, 0, 1, 0), vec4(0, 0, 0, 1));   // (ref up -> out, ref out -> down)
  }
  const json& G = c.p.value(cut, json());
  if (!G.is_object()) return;
  const Section& h = c.host();
  // (an offset in the part's own frame first: a part measured round its cell's middle set out beside its face; a turn about
  // its up before that: a fairing stood out from a side)
  mat4 M = measuredMountFrame(h, face) * turn * measuredCutLocal(c.p, G);
  // a folding wing: built folded up (landed), lying out flat in flight (a moving part about the line it's hinged on)
  const float fold = c.num("fold", 0.f);
  const u8 keep = b.part;
  if (fold != 0.f && b.detail && (face == "port" || face == "starboard")) {
    const float s = face == "port" ? -1.f : 1.f, a = glm::radians(fold) * s;
    const vec3 pivot(s * h.o.x, (h.o.yFoot + h.o.yTop) * 0.5f, (h.z0 + h.z1) * 0.5f);
    M = glm::translate(mat4(1), pivot) * glm::rotate(mat4(1), a, AZ) * glm::translate(mat4(1), -pivot) * M;
    Mover mv; mv.name = "fold"; mv.pivot = pivot; mv.axis = AZ; mv.angle = -a; mv.t0 = 0.f; mv.t1 = 0.6f;
    b.part = c.mover(mv);
  }
  measuredPiecesAt(b, M, G.value("pieces", json::array()));
  b.part = keep;
  if (!b.detail) return;
  // its nozzles: a glowing throat set in the aft end, the plume out of it while the drive burns
  const mat3 R = mat3(M);
  for (const json& n : G.value("nozzles", json::array())) {
    if (!n.is_array() || n.size() < 4) continue;
    const vec3 root = vec3(M * vec4(n[0].get<float>(), n[1].get<float>(), n[2].get<float>(), 1.f));
    const vec3 axis = glm::normalize(R * vec3(0, 0, -1));   // (its aft)
    const float r = n[3].get<float>() * 7.f / 6.f;
    const vec3 U = glm::normalize(glm::cross(std::fabs(axis.y) < 0.9f ? AY : AX, axis)), V = glm::cross(axis, U);
    std::vector<vec3> disc;
    for (int k = 0; k < 10; k++) { const float t = (float)k * TAU / 10.f; disc.push_back(root + axis * 0.02f + (U * std::cos(t) + V * std::sin(t)) * r * 0.8f); }
    b.poly(disc, M_GLOW_AZURE, axis);
    bits::plume(b, root + axis * 0.04f, axis, V, r * 0.7f, std::max(1.6f, r * 4.5f));
  }
}

} // namespace

void registerMeasuredMounts() { registerPartBuilder("measured_mount", measuredMount); }

} // namespace dq::hull
