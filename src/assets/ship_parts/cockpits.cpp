// assets/ship_parts/cockpits.cpp — the cockpit family (spine modules at the nose).
//   cockpit_d        the reference's cockpit d measured (tools/port/ship_parts/cockpits.py: its stations, glass, silhouettes
//                    and details as numbers): one mesh inside and out lofted through its shape (module_mesh.h), a low wedge
//                    of a bridge with a raked windscreen in three panes and a big triangle of glass each side, a round
//                    doorway at its back; on it the roof's spine, the skid rails with their teeth, the belly's pods, a cap
//                    each side by its back, the bumper bar ahead of the nose, nav and landing lights. Inside: the carbon
//                    deck, plated walls with timber over them, the ceiling's light run, cool light along the windows'
//                    sills, the room seen out of through its own glass.
//                    params: outline, keel (the step ring's and the gear's), shape (gen/module_shape.h), details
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
#include "assets/ship_parts/module_mesh.h"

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

void cockpitD(Builder& b, PartCtx& c) {
  mshape::Shape S;
  if (!c.p.contains("shape") || !mshape::shapeFrom(c.p["shape"], c.z0, S)) return;
  const RoomPics& R = roomPics();
  ModuleLook L;
  // outside: plates, the waist's facets the plainest, the chamfers the panelled ones; inside: the carbon deck, plated walls
  // under timber, the plates' upper band, the ceiling's panels
  L.outer = {M_PLATE_D, M_PLATE_B, M_PLATE, M_PLATE_C, M_PLATE_B, M_PLATE};
  L.inner = {R.deck, R.skirt, R.wall, R.timber, R.upper, R.ceiling};
  L.glass = R.glass; L.bulkhead = R.bulkhead; L.tunnel = R.bulkhead;
  L.crossAt = {5, 8};                                  // (the side glass in three panes: frames across at 2.9 m and 4.4 m)
  L.mullions = {0.6f * S.metre};                       // (the windscreen in three: its middle pane 1.2 m wide)
  moduleMesh(b, S, L);
  const json& D = c.p.value("details", json::object());
  auto H = [&](float x, float y, float z) { return S.hull(vec3(x, y, z)); };
  auto arr = [&](const char* k) { std::vector<float> v; if (D.contains(k) && D[k].is_array()) for (const json& x : D[k]) if (x.is_number()) v.push_back(x.get<float>()); return v; };
  // ---- the roof's spine: a ridge standing on the falling roof up to a cap plate, the cap narrowing toward the nose
  if (const auto sp = arr("spine"); sp.size() >= 7) {
    const float r = sp[2] * S.metre, y0 = H(0, sp[5], 0).y, y1 = H(0, sp[6], 0).y;
    const vec3 a = H(0, 0, sp[0]), e = H(0, 0, sp[1]);
    const float ra = shapeRoofAt(S, a.z + S.dir * 0.02f) - 0.03f, re = shapeRoofAt(S, e.z - S.dir * 0.02f) - 0.03f;
    for (float s : {-1.f, 1.f}) platePatch(b, vec3(r * s, y0, a.z), vec3(r * s, y0, e.z), vec3(r * s, re, e.z), vec3(r * s, ra, a.z), M_PLATE_B, AX * s);
    b.quad(vec3(-r, re, e.z), vec3(r, re, e.z), vec3(r, y0, e.z), vec3(-r, y0, e.z), M_MID_B, vec3(0, 0, S.dir));
    const float wa = sp[3] * S.metre, we = sp[4] * S.metre;
    std::vector<vec3> A = {vec3(-wa, y0, a.z), vec3(wa, y0, a.z), vec3(wa, y1, a.z), vec3(-wa, y1, a.z)};
    std::vector<vec3> E = {vec3(-we, y0, e.z), vec3(we, y0, e.z), vec3(we, y1, e.z), vec3(-we, y1, e.z)};
    b.bands(A, E, M_RIM_MID, vec3(0, (y0 + y1) * 0.5f, (a.z + e.z) * 0.5f), true);
    b.poly(E, M_RIM_MID, vec3(0, 0, S.dir));
    b.poly(A, M_RIM_MID, vec3(0, 0, -S.dir));
  }
  // ---- the skid rails under the belly, converging toward the nose, teeth along their outer sides
  if (const auto sk = arr("skids"); sk.size() >= 4) {
    const float za = 0.05f, ze = 5.30f, hw = sk[2], yb = sk[3];
    for (float s : {-1.f, 1.f}) {
      auto rect = [&](float zr, float xm) {
        const vec3 p = H(xm * s, yb, zr); const float top = shapeKeelAt(S, p.z) + 0.02f, w = hw * S.metre;
        return std::vector<vec3>{vec3(p.x - w, p.y, p.z), vec3(p.x + w, p.y, p.z), vec3(p.x + w, top, p.z), vec3(p.x - w, top, p.z)};
      };
      const auto A = rect(za, sk[0]), E = rect(ze, sk[1]);
      b.bands(A, E, M_DARK, (A[0] + A[2] + E[0] + E[2]) * 0.25f, true);
      b.poly(A, M_DARK, vec3(0, 0, -S.dir)); b.poly(E, M_MID_B, vec3(0, 0, S.dir));
      if (const auto pr = arr("prongs"); pr.size() >= 6) {   // (its prong on under the nose)
        const vec3 lo = H(std::min(pr[0], pr[1]) * s, pr[2], pr[4]), hi = H(std::max(pr[0], pr[1]) * s, pr[3], pr[5]);
        b.cbox((lo + hi) * 0.5f, AX, AY, AZ, glm::abs(hi - lo) * 0.5f, 0.05f, M_DARK, M_MID_B);
      }
      if (!b.detail) continue;
      for (float zt : arr("teeth")) {   // (a tooth on the rail's outer side)
        const float t = (zt - za) / (ze - za), xm = sk[0] + (sk[1] - sk[0]) * t;
        const vec3 p = H((xm + sk[2] + 0.05f) * s, (yb + shapeKeelAt(S, H(0, 0, zt).z) / S.metre + S.floorY) * 0.5f, zt);
        b.cbox(p, AX, AY, AZ, vec3(0.07f, 0.13f, 0.2f), 0.03f, M_RIM_DARK);
      }
    }
  }
  if (!b.detail) return;
  // ---- the belly's pods between the rails
  if (D.contains("pods") && D["pods"].is_array()) for (const json& p : D["pods"]) if (p.is_array() && p.size() >= 4) {
    const float x = p[0].get<float>(), z0 = p[1].get<float>(), z1 = p[2].get<float>(), w = p[3].get<float>() * S.metre;
    for (float s : {-1.f, 1.f}) b.cbox(H(x * s, -0.215f, (z0 + z1) * 0.5f), AX, AY, AZ, vec3(w, 0.125f * S.metre, (z1 - z0) * 0.5f * S.metre), 0.1f, M_DRUM, M_MID_B);
  }
  // ---- the balls by its back: a shallow cap on each flank, a lit ring at its crown
  if (const auto bl = arr("balls"); bl.size() >= 5) {
    const float r = bl[3] * S.metre, h = bl[4] * S.metre;
    for (float s : {-1.f, 1.f})
      b.drum(H(bl[0] * s, bl[1], bl[2]) - AX * s * 0.04f, AX * s, AY, 8, {{0.f, r, M_DRUM}, {0.04f + h * 0.3f, r * 0.92f, M_DRUM}, {0.04f + h * 0.65f, r * 0.7f, M_MID_B}, {0.04f + h, r * 0.15f, M_MID_B}}, -1, M_GLOW_AZURE, 0.39f);
  }
  // ---- the bumper bar ahead of the nose, on two struts up from under its lip
  if (const auto bu = arr("bumper"), st = arr("struts"); bu.size() >= 3 && st.size() >= 2) {
    const vec3 l = H(-bu[0], bu[1], bu[2]), r = H(bu[0], bu[1], bu[2]);
    b.cbox((l + r) * 0.5f, AX, AY, AZ, vec3(glm::length(r - l) * 0.5f, 0.06f, 0.06f), 0.02f, M_RIM_MID);
    for (float s : {-1.f, 1.f}) rod(b, H(bu[0] * 0.95f * s, st[0], st[1]), H(bu[0] * 0.95f * s, bu[1], bu[2]), 0.055f, M_RIM_MID);
  }
  // ---- lights: the nose lip's two lamps red to port and green to starboard, landing lights under the nose
  if (const auto la = arr("lamps"); la.size() >= 3)
    for (float s : {-1.f, 1.f}) b.stud(H(la[0] * s, la[1], la[2]), vec3(0, 0, S.dir), AX, 0.11f, 0.06f, 0.05f, s < 0 ? M_NAV_RED : M_NAV_GREEN, 0.02f);
  for (float s : {-1.f, 1.f}) b.stud(H(0.6f * s, -0.01f, 4.95f), -AY, AX, 0.12f, 0.12f, 0.04f, M_NAV_WHITE, 0.03f);
}

} // namespace

void registerCockpitParts() {
  registerPartBuilder("cockpit_d", cockpitD);
  registerPartBuilder("cockpit_glazed", cockpitGlazed);
}

} // namespace dq::hull
