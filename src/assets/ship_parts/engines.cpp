// assets/ship_parts/engines.cpp — the engine family (spine modules at the stern).
//   engine_cowled   the owner's example's engine section: taller flanks under a raked cowl that rises over the stern and
//                   overhangs what's mounted aft (the thruster stacks), a big rust-framed vent on each flank with pipes
//                   over it, the stern housing round the drive's nozzles between the stacks.
//                   params: outline, flankTop (the flanks' top, under the cowl), wall (the back wall's outer face),
//                   cowl [z0, yBase, yFront, z1, yTop, zUnder, yUnder], vent [z0, z1, y0, y1], stern [half width, zBack],
//                   flankSeed
#include "assets/ship_parts/families.h"

namespace dq::hull {
namespace {

int M_SLAB = M_LIGHT;   // the cowl's light slab (registered with the family: tools/port/ship_parts/engines.py paints it)

void engineCowled(Builder& b, PartCtx& c) {
  const Outline o = outlineOf(c.p);
  const Section& S = c.host();
  const float xIn = (float)c.placed.def->halfWidth + 0.5f, top = c.num("flankTop", 4.f), wall = c.z0 + c.num("wall", 5.f);
  const auto v = c.nums("vent");
  const bool hasVent = v.size() >= 4;
  const int seed = (int)c.num("flankSeed", 11.f);
  for (int side : {-1, 1}) {
    const float s = (float)side;
    FlankSpec e; e.side = side; e.x = o.x; e.xIn = xIn; e.z0 = S.z0; e.z1 = wall; e.y0 = o.yFoot; e.y1 = top; e.seed = (u32)(seed + (side > 0 ? 1 : 0));
    if (hasVent) e.holes = {{c.z0 + v[0], c.z0 + v[1], v[2], v[3], false}};
    e.lightCols = 0.3f; e.louvreCols = 0.2f; e.screens = false;
    flank(b, e);
    // where the section before steps up to this one's taller flank (under the cowl)
    if (c.index > 0) {
      const Outline& p = c.sections[(size_t)c.index - 1].o;
      if (p.yTop < top) b.tri(vec3(o.x * s, p.yTop, S.z0), vec3(o.x * s, top, S.z0), vec3((o.x - (top - p.yTop)) * s, top, S.z0), M_DARK, -AZ);
    }
    // the back beside the stern housing, and its chine
    b.quad(vec3(xIn * s, o.yFoot, wall), vec3(o.x * s, o.yFoot, wall), vec3(o.x * s, top, wall), vec3(xIn * s, top, wall), M_DARK, AZ);
    b.tri(vec3(xIn * s, o.yKeel + (xIn - o.xb) * (o.yFoot - o.yKeel) / (o.x - o.xb), wall), vec3(o.x * s, o.yFoot, wall), vec3(xIn * s, o.yFoot, wall), M_DARK, AZ);
    // the big vent (the owner's rust-framed grille) on its own backing, pipes over it
    if (hasVent) {
      const float z0 = c.z0 + v[0], z1 = c.z0 + v[1];
      b.quad(vec3(o.x * s, v[2], z0), vec3(o.x * s, v[2], z1), vec3(o.x * s, v[3], z1), vec3(o.x * s, v[3], z0), M_SEAM, AX * s);
      const vec3 U = side < 0 ? AZ : -AZ;
      vent(b, vec3(o.x * s, v[2] + 0.05f, side < 0 ? z0 + 0.05f : z1 - 0.05f), U, AY, AX * s, z1 - z0 - 0.1f, v[3] - v[2] - 0.1f, M_VENT);
      if (b.detail && v[3] + 0.4f < top) pipes(b, vec3((o.x + 0.12f) * s, v[3] + 0.4f, z0 - 0.1f), vec3((o.x + 0.12f) * s, v[3] + 0.4f, z1 - 0.05f), AX * s, 2, 0.09f);
    }
  }
  belly(b, BellySpec{o.xb, o.yKeel, o.x, o.yFoot, S.z0, wall});
  const auto cw = c.nums("cowl");
  if (cw.size() >= 7) {
    CowlSpec k; k.hw = o.x; k.z0 = c.z0 + cw[0]; k.yBase = cw[1]; k.yFront = cw[2]; k.z1 = c.z0 + cw[3]; k.yTop = cw[4]; k.zUnder = c.z0 + cw[5]; k.yUnder = cw[6]; k.slab = M_SLAB;
    cowl(b, k);
  }
  const auto st = c.nums("stern");
  if (st.size() >= 2) stern(b, SternSpec{st[0], o.yKeel, top, wall, c.z0 + st[1]});
}

} // namespace

void registerEngineParts() {
  if (M_SLAB == M_LIGHT) M_SLAB = registerHullMaterial("sk_hull_slab", 0x7E8483, MK_FILL);
  registerPartBuilder("engine_cowled", engineCowled);
}

} // namespace dq::hull
