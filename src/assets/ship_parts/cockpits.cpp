// assets/ship_parts/cockpits.cpp — the cockpit family (spine modules at the nose).
//   cockpit_glazed    the owner's example: a glass box running out ahead of the body round the faceted bay
//                     (gen/canopy_bay.h): its sides glass from the deck up through the roof's edge, the roof in panes, thin
//                     dark frames; a slim plated underside with a light strip, landing lights under it.
//   cockpit_armoured  the same bridge behind a plated nose: a slit of glass along each side under a plated header and
//                     shoulder, a plated roof.
//                     params: outline, keel, bayZ (the bay's anchor middle), front (the flanks' fore edge), sideGlass [z0,
//                     z1, y1, y0] (both sides' glass; y0 default the deck), solid [[z, y]...] (cells left solid in it),
//                     roofPanes [half width, z0, z1] (none: a plated roof), ribs (the frames' spacing in blocks), spines
//                     (the roof's spine bars' x, 0: none), chinLight ("amber" or "azure")
#include "assets/ship_parts/families.h"

namespace dq::hull {
namespace {

void cockpitGlazed(Builder& b, PartCtx& c) {
  const Outline o = outlineOf(c.p);
  const Section& S = c.host();
  CanopySpec cs;
  cs.zBay = c.z0 + c.num("bayZ", 0.5f); cs.zFront = c.z0 + c.num("front", 2.f); cs.z1 = S.z1;
  cs.xSide = o.x; cs.xIn = (float)c.placed.def->halfWidth + 0.5f; cs.yRoof = o.yRoof; cs.yFoot = o.yFoot; cs.yKeel = o.yKeel;
  const auto sg = c.nums("sideGlass");   // [z0, z1, y1] from the module's fore cell
  if (sg.size() >= 3) { cs.gz0 = c.z0 + sg[0]; cs.gz1 = c.z0 + sg[1]; cs.gy1 = sg[2]; if (sg.size() >= 4) cs.gy0 = sg[3]; }
  cs.edge = (float)c.placed.def->roof + 1.f;
  for (const auto& r : c.rows("solid")) if (r.size() >= 2) cs.solid.push_back(vec2(c.z0 + r[0], r[1]));
  const auto rp = c.nums("roofPanes");
  if (rp.size() >= 3) { cs.rx = rp[0]; cs.rz0 = c.z0 + rp[1]; cs.rz1 = c.z0 + rp[2]; cs.yGlass = (float)c.placed.def->roof + 1.f; }
  cs.ribs = c.num("ribs", 1.f); cs.spines = c.num("spines", 1.5f);
  cs.chinGlow = c.p.value("chinLight", std::string("amber")) == "azure" ? M_GLOW_AZURE : M_GLOW_AMBER;
  canopy(b, cs);
  belly(b, BellySpec{o.xb, o.yKeel, o.x, o.yFoot, cs.zFront - 0.15f, S.z1});
  if (b.detail) for (float x : {-1.6f, 1.6f}) b.stud(vec3(x, o.yKeel, c.z0 + 0.8f), -AY, AX, 0.22f, 0.22f, 0.06f, M_NAV_WHITE, 0.06f);   // landing lights
}

} // namespace

void registerCockpitParts() {
  registerPartBuilder("cockpit_glazed", cockpitGlazed);
  registerPartBuilder("cockpit_armoured", cockpitGlazed);   // (the same pieces: a slit of glass under a plated header, a plated roof)
}

} // namespace dq::hull
