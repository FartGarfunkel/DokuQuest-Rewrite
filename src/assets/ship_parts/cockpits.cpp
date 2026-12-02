// assets/ship_parts/cockpits.cpp — the cockpit family (spine modules at the nose).
//   cockpit_glazed   the owner's example (the reference's corvette cockpit c7: its head_03 on sides_01): a glass tube
//                    running out ahead of the body, about half its width and below its roof, its sides glass from the deck
//                    up through the roof's edge and its roof in panes, thin light frames on the cells' joints; the bay
//                    (gen/canopy_bay.h) its raked, tapering glass nose glazed over its top; a slim plated underside with a
//                    light strip; at its back a collar of the body's own section, its front face the plated bulkhead the
//                    tube comes out of; landing lights under the nose.
//                    params: outline (the body's: the collar's, and the spine's step), tube [keel half width, side x, foot,
//                    top, roof edge x, roof] and tubeKeel (the tube's section), collar (its length), bayZ (the bay's anchor
//                    middle), front (the tube's fore edge), sideGlass [z0, z1, y1, y0] (both sides' glass; y0 default the
//                    deck), solid [[z, y]...] (cells left solid in it), roofPanes [half width, z0, z1] (none: a plated
//                    roof), ribs (the frames' spacing in blocks), spines (the roof's spine bars' x, 0: none), glassNose
//                    (the bay glazed over its top), frames ("light" or "dark"), chinLight ("amber" or "azure")
#include "assets/ship_parts/families.h"

namespace dq::hull {
namespace {

Outline tubeOf(const PartCtx& c, const Outline& o) {
  Outline t = o;
  const auto v = c.nums("tube");
  if (v.size() >= 6) { t.xb = v[0]; t.x = v[1]; t.yFoot = v[2]; t.yTop = v[3]; t.xr = v[4]; t.yRoof = v[5]; }
  t.yKeel = c.num("tubeKeel", o.yKeel);
  return t;
}

void cockpitGlazed(Builder& b, PartCtx& c) {
  const Outline o = outlineOf(c.p), t = tubeOf(c, o);
  const Section& S = c.host();
  const float collar = c.num("collar", 0.f), zc = S.z1 - collar;   // (the collar's front: the body's front face)
  CanopySpec cs;
  cs.zBay = c.z0 + c.num("bayZ", 0.5f); cs.zFront = c.z0 + c.num("front", 2.f); cs.z1 = zc;
  cs.xSide = t.x; cs.xIn = (float)c.placed.def->halfWidth + 0.5f; cs.yRoof = t.yRoof; cs.yFoot = t.yFoot; cs.yKeel = t.yKeel;
  const auto sg = c.nums("sideGlass");   // [z0, z1, y1, y0] from the module's fore cell
  if (sg.size() >= 3) { cs.gz0 = c.z0 + sg[0]; cs.gz1 = c.z0 + sg[1]; cs.gy1 = sg[2]; if (sg.size() >= 4) cs.gy0 = sg[3]; }
  cs.edge = (float)c.placed.def->roof + 1.f;
  for (const auto& r : c.rows("solid")) if (r.size() >= 2) cs.solid.push_back(vec2(c.z0 + r[0], r[1]));
  const auto rp = c.nums("roofPanes");
  if (rp.size() >= 3) { cs.rx = rp[0]; cs.rz0 = c.z0 + rp[1]; cs.rz1 = c.z0 + rp[2]; cs.yGlass = (float)c.placed.def->roof + 1.f; }
  cs.ribs = c.num("ribs", 1.f); cs.spines = c.num("spines", 1.5f);
  cs.chinGlow = c.p.value("chinLight", std::string("amber")) == "azure" ? M_GLOW_AZURE : M_GLOW_AMBER;
  cs.glassNose = c.p.value("glassNose", false);
  cs.frame = c.p.value("frames", std::string("dark")) == "light" ? M_RIM_LIGHT : M_RIM_DARK;
  canopy(b, cs);
  belly(b, BellySpec{t.xb, t.yKeel, t.x, t.yFoot, cs.zFront - 0.15f, zc});
  if (b.detail) for (float x : {-0.9f, 0.9f}) b.stud(vec3(x, t.yKeel, c.z0 + 0.8f), -AY, AX, 0.2f, 0.2f, 0.06f, M_NAV_WHITE, 0.06f);   // landing lights
  if (collar <= 0.f) return;
  // ---- the collar: the body's section from its front face (plated round the tube: the bulkhead it comes out of) back to
  // the next section
  ringFace(b, zc - 0.02f, o, t, -1.f);
  const float xIn = o.x - 0.85f;
  const int seed = (int)c.num("collarSeed", 5.f);
  for (int side : {-1, 1}) {
    FlankSpec f; f.side = side; f.x = o.x; f.xIn = xIn; f.z0 = zc; f.z1 = S.z1; f.y0 = o.yFoot; f.y1 = o.yTop; f.seed = (u32)(seed + (side > 0));
    f.lightCols = 0.f; f.louvreCols = 0.f; f.screens = false;
    flank(b, f);
    ShoulderSpec sh; sh.side = side; sh.x = o.x; sh.yTop = o.yTop; sh.xr = o.xr; sh.yRoof = o.yRoof; sh.z0 = zc; sh.z1 = S.z1; sh.seed = (u32)(seed + 2 + (side > 0)); sh.hatches = false;
    shoulder(b, sh);
  }
  b.quad(vec3(-o.xr, o.yRoof, zc), vec3(o.xr, o.yRoof, zc), vec3(o.xr, o.yRoof, S.z1), vec3(-o.xr, o.yRoof, S.z1), M_SEAM, AY);
  if (b.detail) {
    const float w = 2 * o.xr - 0.2f, l = S.z1 - zc - 0.1f;
    const int cols = std::max(1, (int)std::lround(w)), rows = std::max(1, (int)std::lround(l));
    std::vector<int> mats; for (int k = 0; k < cols * rows; k++) mats.push_back(k % 3 == 1 ? M_PLATE_B : k % 4 == 2 ? M_PLATE_D : M_PLATE);
    b.plate(vec3(-o.xr + 0.1f, o.yRoof, S.z1 - 0.05f), AX, -AZ, AY, w, l, cols, rows, mats.data(), (int)mats.size(), 0.05f);
  }
  belly(b, BellySpec{o.xb, o.yKeel, o.x, o.yFoot, zc, S.z1});
}

} // namespace

void registerCockpitParts() {
  registerPartBuilder("cockpit_glazed", cockpitGlazed);
}

} // namespace dq::hull
