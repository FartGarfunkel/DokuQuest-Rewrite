// assets/ship_parts/cockpits.cpp — the cockpit family (spine modules at the nose).
//   cockpit_glazed   the owner's example: one glass cockpit round the faceted bay (gen/canopy_bay.h), its side panes and
//                    roof panes in light frames, a chin under the glass with a light strip, landing lights under it.
//                    params: outline, bayZ (the bay's anchor middle), front (the flanks' fore edge), panes [[z0, z1, y0,
//                    y1]...] (side glass, both sides), roofPanes [half width, z0, z1], ribs (the roof frame's rib spacing,
//                    0: none), spines (the roof's spine bars' x, 0: none), chinLight ("amber" or "azure")
#include "assets/ship_parts/families.h"

namespace dq::hull {
namespace {

void cockpitGlazed(Builder& b, PartCtx& c) {
  const Outline o = outlineOf(c.p);
  const Section& S = c.host();
  CanopySpec cs;
  cs.zBay = c.z0 + c.num("bayZ", 0.5f); cs.zFront = c.z0 + c.num("front", 2.f); cs.z1 = S.z1;
  cs.xSide = o.x; cs.xIn = (float)c.placed.def->halfWidth + 0.5f; cs.yRoof = o.yRoof; cs.yFoot = o.yFoot; cs.yKeel = o.yKeel;
  for (const auto& r : c.rows("panes")) if (r.size() >= 4) cs.panes.push_back({c.z0 + r[0], c.z0 + r[1], r[2], r[3], true});
  const auto rp = c.nums("roofPanes");
  if (rp.size() >= 3) { cs.rx = rp[0]; cs.rz0 = c.z0 + rp[1]; cs.rz1 = c.z0 + rp[2]; cs.yGlass = (float)c.placed.def->roof + 1.f; }
  cs.ribs = c.num("ribs", 1.f); cs.spines = c.num("spines", 1.6f);
  cs.chinGlow = c.p.value("chinLight", std::string("amber")) == "azure" ? M_GLOW_AZURE : M_GLOW_AMBER;
  canopy(b, cs);
  belly(b, BellySpec{o.xb, o.yKeel, o.x, o.yFoot, cs.zFront - 0.15f, S.z1});
  if (b.detail) for (float x : {-1.6f, 1.6f}) b.stud(vec3(x, o.yKeel, c.z0 + 0.8f), -AY, AX, 0.22f, 0.22f, 0.06f, M_NAV_WHITE, 0.06f);   // landing lights
}

} // namespace

void registerCockpitParts() {
  registerPartBuilder("cockpit_glazed", cockpitGlazed);
}

} // namespace dq::hull
