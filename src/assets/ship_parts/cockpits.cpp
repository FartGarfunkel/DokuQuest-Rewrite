// assets/ship_parts/cockpits.cpp — the cockpit family (spine modules at the nose).
//   cockpit_d        the reference's cockpit d measured (tools/port/ship_parts/cockpits.py: its stations, glass, silhouettes
//                    and details as numbers): one mesh inside and out lofted through its shape (module_mesh.h), a low wedge
//                    of a bridge with a raked windscreen in three panes and a big triangle of glass each side, a round
//                    doorway at its back; on it the roof's spine, the skid rails with their teeth, the belly's pods, a cap
//                    each side by its back, the bumper bar ahead of the nose, nav and landing lights. Inside: the carbon
//                    deck, plated walls with timber over them, the ceiling's light run, cool light along the windows'
//                    sills, the room seen out of through its own glass.
//                    params: outline, keel (the step ring's and the gear's), shape (gen/module_shape.h), details
//   cockpit_c9       the reference's cockpit c9 measured (cockpits.py): one mesh inside and out lofted through its shape, a
//                    narrow faceted head with glass up its roof's chamfers and over its ridge and a glass bubble of a nose, a
//                    round doorway at its back; on it the sides piece (a block either side of the head's back with a round
//                    intake facing forward, stepping down to a tail, pipes running on along the head's flanks, louvres), the
//                    masts, the nose's lamps. Inside the narrow cabin: the carbon deck, plated walls, the ceiling's light run.
//                    params: outline, keel, shape (gen/module_shape.h), details
//   cockpit_measured the rest of the reference's cockpits measured by our study tools (cockpits_measured.py: a, b, the
//                    canopies' heads 1 and 2 on their four sides pieces, e): its head one mesh inside and out lofted through
//                    seven-point sections, its glass where the reference's is, the round doorway at its back; the pieces
//                    beside it (sides, a turret's dome) eight-sided lofts (module_mesh.h measuredPieces); nav and landing
//                    lights. params: outline, keel, shape, silhouette, pieces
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

void cockpitC9(Builder& b, PartCtx& c) {
  mshape::Shape S;
  if (!c.p.contains("shape") || !mshape::shapeFrom(c.p["shape"], c.z0, S)) return;
  const RoomPics& R = roomPics();
  ModuleLook L;
  L.outer = {M_PLATE_D, M_PLATE_B, M_PLATE, M_PLATE_C, M_PLATE_B, M_PLATE};
  L.inner = {R.deck, R.skirt, R.wall, R.wall, R.upper, R.ceiling};
  L.glass = R.glass; L.bulkhead = R.bulkhead; L.tunnel = R.bulkhead;
  L.crossAt = {7, 9, 12, 13};                          // (frames across the glass: the cabin's and the nose's)
  L.mullions = {0.0f};                                 // (a bar down the ridge's glass)
  moduleMesh(b, S, L);
  measuredPieces(b, S, c.p.value("pieces", json::array()));   // (its cuts on the other sides pieces: their sides measured)
  const json& D = c.p.value("details", json::object());
  auto H = [&](float x, float y, float z) { return S.hull(vec3(x, y, z)); };
  auto rowsOf = [&](const char* k) { std::vector<std::vector<float>> v; if (D.contains(k) && D[k].is_array()) for (const json& r : D[k]) if (r.is_array()) { std::vector<float> q; for (const json& x : r) if (x.is_number()) q.push_back(x.get<float>()); v.push_back(q); } return v; };
  auto arr = [&](const char* k) { std::vector<float> v; if (D.contains(k) && D[k].is_array()) for (const json& x : D[k]) if (x.is_number()) v.push_back(x.get<float>()); return v; };
  const vec3 fwd(0, 0, S.dir);
  // ---- the sides piece: a block either side, its section stepping down and in toward its tail, its outer top edge
  // chamfered, plated a cell at a time; its tail's face closed
  const auto sd = rowsOf("sides");
  for (float s : {-1.f, 1.f}) {
    std::vector<std::vector<vec3>> secs;
    for (const auto& r : sd) if (r.size() >= 5) {
      const float ch = std::min(0.25f, (r[2] - r[1]) * 0.3f);
      secs.push_back({H(r[1] * s, r[3], r[0]), H(r[2] * s, r[3], r[0]), H(r[2] * s, r[4] - ch, r[0]), H((r[2] - ch) * s, r[4], r[0]), H(r[1] * s, r[4], r[0])});
    }
    for (size_t i = 0; i + 1 < secs.size(); i++) for (size_t k = 0; k < 5; k++) {
      const size_t j = (k + 1) % 5;
      if (k == 4) continue;   // (its inner face against the head: unseen)
      const vec3 out = k == 0 ? -AY : k == 1 ? AX * s : k == 2 ? glm::normalize(AX * s + AY) : AY;
      platePatch(b, secs[i][k], secs[i][j], secs[i + 1][j], secs[i + 1][k], k == 0 ? M_PLATE_D : k == 2 ? M_PLATE_B : M_PLATE, out);
    }
    if (!secs.empty()) b.poly(secs.back(), M_MID_B, fwd);
  }
  if (!b.detail) return;
  // ---- the intakes: a round drum set in each block, open to the front: a lit ring round its mouth, dark inside
  if (const auto in = arr("intake"); in.size() >= 5)
    for (float s : {-1.f, 1.f}) {
      const vec3 a = H(in[0] * s, in[1], in[3]), e = H(in[0] * s, in[1], in[4]);
      const float r = in[2] * S.metre, Lz = glm::length(e - a);
      b.drum(a, e - a, AY, 12, {{0.f, r, M_RIM_MID}, {Lz - 0.12f, r, M_DRUM}, {Lz - 0.12f, r + 0.06f, M_RIM_LIGHT}, {Lz, r + 0.06f, M_RIM_LIGHT}, {Lz, r * 0.86f, M_GLOW_AZURE},
                                    {Lz - 0.04f, r * 0.8f, M_DARK}, {Lz - 0.5f, r * 0.45f, M_DARK}}, -1, M_DARK, PI / 12);
    }
  // ---- the pipes running on from the tails along the head's flanks
  for (const auto& run : D.value("pipes", json::array())) if (run.is_array() && run.size() >= 2)
    for (float s : {-1.f, 1.f}) for (size_t i = 0; i + 1 < run.size(); i++) {
      const json &p = run[i], &q = run[i + 1];
      rod(b, H(p[0].get<float>() * s, p[1].get<float>(), p[2].get<float>()), H(q[0].get<float>() * s, q[1].get<float>(), q[2].get<float>()), 0.07f, M_MID);
    }
  // ---- louvres on the blocks' outer faces; the masts; the nose's lamps
  if (const auto lv = arr("louvres"); lv.size() >= 4 && !sd.empty() && sd[0].size() >= 5)
    for (float s : {-1.f, 1.f}) {
      const float x = sd[0][2] * S.metre + 0.01f;
      const vec3 o = s < 0 ? H(-sd[0][2], lv[2], lv[0]) : H(sd[0][2], lv[2], lv[1]);
      const vec3 U = s < 0 ? (H(0, 0, lv[1]) - H(0, 0, lv[0])) : (H(0, 0, lv[0]) - H(0, 0, lv[1]));
      const float w = glm::length(U), h = (lv[3] - lv[2]) * S.metre;
      vent(b, vec3(x * s, o.y, o.z), glm::normalize(U), AY, AX * s, w, h, M_LOUVRE);
    }
  for (const auto& m : rowsOf("masts")) if (m.size() >= 3)
    for (float s : (m[0] == 0.f ? std::vector<float>{1.f} : std::vector<float>{-1.f, 1.f})) {
      const vec3 base = H(m[0] * s, 0, m[1]), top = H(m[0] * s, m[2], m[1]);
      const float y0 = std::max(shapeRoofAt(S, base.z) - 0.05f, 0.f);
      rod(b, vec3(base.x, y0, base.z), top, 0.035f, M_RIM_MID);
      b.stud(top, AY, AX, 0.05f, 0.05f, 0.05f, M_NAV_WHITE, 0.01f);
    }
  if (const auto la = arr("lamps"); la.size() >= 3)
    for (float s : {-1.f, 1.f}) b.stud(H(la[0] * s, la[1], la[2]), AX * s, AZ, 0.08f, 0.08f, 0.04f, s < 0 ? M_NAV_RED : M_NAV_GREEN, 0.02f);
  for (float s : {-1.f, 1.f}) b.stud(H(0.7f * s, -0.02f, 4.3f), -AY, AX, 0.12f, 0.12f, 0.04f, M_NAV_WHITE, 0.03f);   // (landing lights)
}

// a cockpit measured by our study tools (tools/port/ship_parts/cockpits_measured.py): its head one mesh inside and out
// through its seven-point sections, its pieces beside it; nav lamps on the nose's flanks, landing lights under it
void cockpitMeasured(Builder& b, PartCtx& c) {
  mshape::Shape S;
  if (!c.p.contains("shape") || !mshape::shapeFrom(c.p["shape"], c.z0, S)) return;
  const RoomPics& R = roomPics();
  ModuleLook L;
  if (S.points() >= 7) {   // (facets: 0 the keel, 1-2 the lower chamfers, 3-4 the flank, 5-6 the upper chamfers, 7 the roof)
    L.outer = {M_PLATE_D, M_PLATE_D, M_PLATE_B, M_PLATE, M_PLATE_C, M_PLATE_B, M_PLATE, M_PLATE};
    L.inner = {R.deck, R.skirt, R.skirt, R.wall, R.timber, R.upper, R.upper, R.ceiling};
  } else {
    L.outer = {M_PLATE_D, M_PLATE_B, M_PLATE, M_PLATE_C, M_PLATE_B, M_PLATE};
    L.inner = {R.deck, R.skirt, R.wall, R.timber, R.upper, R.ceiling};
  }
  L.glass = R.glass; L.bulkhead = R.bulkhead; L.tunnel = R.bulkhead;
  moduleMesh(b, S, L);
  measuredPieces(b, S, c.p.value("pieces", json::array()));
  // its masts: a rod up from the roof to each one's top ([x, z, top] metres; x mirrored when not 0), a light at its tip
  for (const json& m : c.p.value("masts", json::array())) if (m.is_array() && m.size() >= 3)
    for (float s : (m[0].get<float>() == 0.f ? std::vector<float>{1.f} : std::vector<float>{-1.f, 1.f})) {
      const vec3 base = S.hull(vec3(m[0].get<float>() * s, 0, m[1].get<float>())), top = S.hull(vec3(m[0].get<float>() * s, m[2].get<float>(), m[1].get<float>()));
      const float y0 = std::max(shapeRoofAt(S, base.z) - 0.05f, 0.f);
      if (top.y <= y0 + 0.05f) continue;
      rod(b, vec3(base.x, y0, base.z), top, 0.035f, M_RIM_MID);
      if (b.detail) b.stud(top, AY, AX, 0.05f, 0.05f, 0.05f, M_NAV_WHITE, 0.01f);
    }
  if (!b.detail) return;
  // lights: red to port and green to starboard on the nose's flanks a little back from its tip, white landing lights under
  const float zn = S.zNose() - S.dir * 0.45f * S.metre, zl = S.zNose() - S.dir * 1.6f * S.metre;
  std::vector<vec2> h;
  if (mshape::sectionAt(S, zn, false, h) && h.size() >= 5) {
    const vec2 w = h[h.size() / 2];
    for (float s : {-1.f, 1.f}) b.stud(vec3(w.x * s, w.y, zn), AX * s, AZ, 0.08f, 0.08f, 0.04f, s < 0 ? M_NAV_RED : M_NAV_GREEN, 0.02f);
  }
  if (mshape::sectionAt(S, zl, false, h) && !h.empty())
    for (float s : {-1.f, 1.f}) b.stud(vec3(h[0].x * 0.5f * s, h[0].y, zl), -AY, AX, 0.12f, 0.12f, 0.04f, M_NAV_WHITE, 0.03f);
}

} // namespace

void registerCockpitParts() {
  registerPartBuilder("cockpit_measured", cockpitMeasured);
  registerPartBuilder("cockpit_c9", cockpitC9);
  registerPartBuilder("cockpit_d", cockpitD);
  registerPartBuilder("cockpit_glazed", cockpitGlazed);
}

} // namespace dq::hull
