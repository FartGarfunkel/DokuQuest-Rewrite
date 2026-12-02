// assets/ship_parts/cockpits.cpp — the cockpit family (spine modules at the nose).
//   cockpit_d         the reference's cockpit d measured (tools/port/ship_parts/cockpits.py: its stations, glass, silhouettes
//                     and details as numbers): one mesh inside and out lofted through its shape (module_mesh.h), a low wedge
//                     of a bridge with a raked windscreen in three panes and a big triangle of glass each side, a round
//                     doorway at its back; on it the roof's spine, the skid rails with their teeth, the belly's pods, a half
//                     ball each side by its back, the bumper bar ahead of the nose, nav and landing lights. Inside: the
//                     carbon deck, plated walls with timber over them, the ceiling's light run, cool light along the
//                     windows' sills, the room seen out of through its own glass.
//                     params: outline, keel (the step ring's and the gear's), shape (gen/module_shape.h), details
//   cockpit_glazed    the earlier glass box round the faceted bay (gen/canopy_bay.h): its sides glass from the deck up
//                     through the roof's edge, the roof in panes, thin dark frames; a slim plated underside with a light
//                     strip, landing lights under it (the add-on showcases' nose).
//   cockpit_armoured  the same bridge behind a plated nose: a slit of glass along each side under a plated header and
//                     shoulder, a plated roof.
//                     params: outline, keel, bayZ (the bay's anchor middle), front (the flanks' fore edge), sideGlass [z0,
//                     z1, y1, y0] (both sides' glass; y0 default the deck), solid [[z, y]...] (cells left solid in it),
//                     roofPanes [half width, z0, z1] (none: a plated roof), ribs (the frames' spacing in blocks), spines
//                     (the roof's spine bars' x, 0: none), chinLight ("amber" or "azure")
#include "assets/ship_parts/families.h"
#include "assets/ship_parts/module_mesh.h"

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

// the measured modules' shared looks: the glass, and the rooms' own pictures (the skin's: render/skin_mesh.h) on their walls
struct RoomPics { int glass, deck, skirt, wall, timber, upper, ceiling, bulkhead; };
const RoomPics& roomPics() {
  static const RoomPics P{registerHullMaterial("sk_window_glass", 0xD8C4A0, MK_GLASS), registerHullMaterial("sk_carbon_deck", 0x2E2B2A, MK_PLATE),
                          registerHullMaterial("sk_skin_lower_m", 0x5C5650, MK_PLATE), registerHullMaterial("sk_skin_upper_m", 0x6E6862, MK_PLATE),
                          registerHullMaterial("sk_skin_wood_m", 0x2E4A6A, MK_PLATE), registerHullMaterial("sk_skin_upper_m", 0x6E6862, MK_PLATE),
                          registerHullMaterial("sk_skin_ceil_ma", 0x5E5852, MK_PLATE), registerHullMaterial("sk_skin_dark", 0x4A4642, MK_FILL)};
  return P;
}

float roofAt(const mshape::Shape& S, float z) { std::vector<vec2> h; return mshape::sectionAt(S, z, false, h) ? h.back().y : 0.f; }
float keelAt(const mshape::Shape& S, float z) { std::vector<vec2> h; return mshape::sectionAt(S, z, false, h) ? h.front().y : 0.f; }
// a straight rod p..q, its square section h each way, ends capped
void rod(Builder& b, vec3 p, vec3 q, float h, int mat) {
  const vec3 W = glm::normalize(q - p), U = glm::normalize(glm::cross(std::fabs(W.y) < 0.9f ? AY : AX, W)), V = glm::cross(W, U);
  b.cbox((p + q) * 0.5f, U, V, W, vec3(h, h, glm::length(q - p) * 0.5f), h * 0.4f, mat);
}

void cockpitD(Builder& b, PartCtx& c) {
  mshape::Shape S;
  if (!c.p.contains("shape") || !mshape::shapeFrom(c.p["shape"], c.z0, S)) return;
  const RoomPics& R = roomPics();
  ModuleLook L;
  // outside: dark plates, the waist's facets the plainest, the chamfers the panelled ones; inside: the carbon deck, plated
  // walls under timber, the plates' upper band, the ceiling's panels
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
    const float z0 = sp[0], z1 = sp[1], r = sp[2] * S.metre, y0 = H(0, sp[5], 0).y, y1 = H(0, sp[6], 0).y;
    const vec3 a = H(0, 0, z0), e = H(0, 0, z1);
    const float ra = roofAt(S, a.z + S.dir * 0.02f) - 0.03f, re = roofAt(S, e.z - S.dir * 0.02f) - 0.03f;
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
        const vec3 p = H(xm * s, yb, zr); const float top = keelAt(S, p.z) + 0.02f, w = hw * S.metre;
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
        const vec3 p = H((xm + sk[2] + 0.05f) * s, (yb + keelAt(S, H(0, 0, zt).z) / S.metre + S.floorY) * 0.5f, zt);
        b.cbox(p, AX, AY, AZ, vec3(0.07f, 0.13f, 0.2f), 0.03f, M_RIM_DARK);
      }
    }
  }
  if (!b.detail) return;
  // ---- the belly's pods between the rails
  if (D.contains("pods") && D["pods"].is_array()) for (const json& p : D["pods"]) if (p.is_array() && p.size() >= 4) {
    const float x = p[0].get<float>(), z0 = p[1].get<float>(), z1 = p[2].get<float>(), w = p[3].get<float>() * S.metre;
    for (float s : {-1.f, 1.f}) {
      const vec3 a = H(x * s, -0.215f, (z0 + z1) * 0.5f);
      b.cbox(a, AX, AY, AZ, vec3(w, 0.125f * S.metre, (z1 - z0) * 0.5f * S.metre), 0.1f, M_DRUM, M_MID_B);
    }
  }
  // ---- the balls by its back: a shallow cap on each flank, a lit ring at its crown
  if (const auto bl = arr("balls"); bl.size() >= 5) {
    const float r = bl[3] * S.metre, h = bl[4] * S.metre;
    for (float s : {-1.f, 1.f}) {
      const vec3 cpt = H(bl[0] * s, bl[1], bl[2]);
      b.drum(cpt - AX * s * 0.04f, AX * s, AY, 8, {{0.f, r, M_DRUM}, {0.04f + h * 0.3f, r * 0.92f, M_DRUM}, {0.04f + h * 0.65f, r * 0.7f, M_MID_B}, {0.04f + h, r * 0.15f, M_MID_B}}, -1, M_GLOW_AZURE, 0.39f);
    }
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
  registerPartBuilder("cockpit_armoured", cockpitGlazed);   // (the same pieces: a slit of glass under a plated header, a plated roof)
}

} // namespace dq::hull
