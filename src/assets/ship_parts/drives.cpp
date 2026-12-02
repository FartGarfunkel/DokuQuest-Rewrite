// assets/ship_parts/drives.cpp — the drive family (tools/port/ship_parts/drives.py): engines and thrusters.
//   engine_stern     a spine engine section whose stern is a plated bulkhead with a framed socket for a rear engine: taller
//                    flanks (louvred columns, a rust-framed heat vent with pipes over it), shoulders, a stepped roof, the
//                    belly; on the bulkhead plates round the socket, three small ports glowing in it (the drive's own nozzles,
//                    seen when no rear engine is fitted), nav lights at its corners.
//                    params: outline, wall (the bulkhead's z), roofSteps, segW, vent [z0, z1, y0, y1], socket [half width,
//                    y0, y1], flankSeed
//   rear engines     on an aft face (the host's stern, its z1 + gap): each a housing that fills the stern, its nozzles out
//                    behind with their glow rings, throats, flares and plumes
//     drive_twin     twin bells under a fairing (a chamfered housing, its top in plates round a cross groove, a hood over
//                    the bells, a fin between them). params: y, hw, hh, len, ch, bells [x, r, len], hood, plume
//     drive_ring     one big ring engine: a flange, a wide drum with a glow ring, clamps round its rim, a big bell.
//                    params: y, r, len, bell [len, r as a share of the drum's], clamps, plume
//     drive_pods     nacelle pods: two rounded pods joined by a braced truss, plates down them, a nozzle each.
//                    params: x, y, r, len, nozzle [r, len], plume
//     drive_caged    caged twin drums: a ribbed drum in each braced cage, a spike in each bell. params: x, y, cage [half
//                    x, y, z], r, spike, bar, plume
//   back thrusters   on a side (x from the host's flank, mirrored), pointing aft
//     thrusters_slot a flat housing down the side, its tall slot nozzle aft (a sheet of flame), a grille in its front, plates
//                    and a lit edge. params: y0, y1, z0, z1, out, plume
//     thrusters_cage drums in braced cages stacked up the side, a spike in each bell. params: y0, pitch, n, half, z0, z1,
//                    r, spike, bar, plume
//   rcs_quad         manoeuvring thrusters: small blocks on a side, each with nozzles up, down, fore, aft and out, short
//                    puffs of plume. params: at [[y, z]...], size, plume
// Idle and full burn: every plume and throat flare is a P_PLUME plane, burnt by the hull layer soft once the drive is mended
// and bright while the ship is under way (none while it's burnt out); the glow rings and throats always glow.
#include "assets/ship_parts/families.h"
#include "assets/ship_parts/engine_bits.h"

namespace dq::hull {
namespace {
using namespace bits;

// the host's outline's half width at height y (the keel's chine, the flank, the shoulder)
float halfAt(const Outline& o, float y) {
  if (y <= o.yKeel) return o.xb;
  if (y <= o.yFoot) return o.xb + (o.x - o.xb) * (y - o.yKeel) / std::max(1e-3f, o.yFoot - o.yKeel);
  if (y <= o.yTop) return o.x;
  if (y <= o.yRoof) return o.x + (o.xr - o.x) * (y - o.yTop) / std::max(1e-3f, o.yRoof - o.yTop);
  return 0.f;
}

// ---------------------------------------------------------------- the engine section with its bulkhead
void bulkhead(Builder& b, PartCtx& c, const Outline& o, float z) {
  std::vector<vec3> P;
  for (vec2 q : o.pts()) P.push_back(vec3(q, z));
  b.poly(P, M_SEAM, AZ);
  const auto so = c.nums("socket");
  const float sw = so.size() >= 3 ? so[0] : 3.f, sy0 = so.size() >= 3 ? so[1] : -0.4f, sy1 = so.size() >= 3 ? so[2] : 3.4f;
  // the socket: a dark recess in a thick frame, a grille across it and three small ports glowing (the drive's nozzles)
  b.quad(vec3(-sw, sy0, z + 0.01f), vec3(sw, sy0, z + 0.01f), vec3(sw, sy1, z + 0.01f), vec3(-sw, sy1, z + 0.01f), M_DARK, AZ);
  if (!b.detail) return;
  {
    const float fw = 0.3f;
    const float R[4][4] = {{-sw - fw, sw + fw, sy0 - fw, sy0}, {-sw - fw, sw + fw, sy1, sy1 + fw}, {-sw - fw, -sw, sy0, sy1}, {sw, sw + fw, sy0, sy1}};
    for (auto& r : R) b.plate1(vec3(r[0], r[2], z), AX, AY, AZ, r[1] - r[0], r[3] - r[2], M_FRAME, 0.14f, 0.04f, M_RIM_DARK);
    const float gy0 = sy0 + 0.5f, gy1 = sy1 - 0.5f;
    b.quad(vec3(-sw + 0.3f, gy0, z + 0.03f), vec3(sw - 0.3f, gy0, z + 0.03f), vec3(sw - 0.3f, gy1, z + 0.03f), vec3(-sw + 0.3f, gy1, z + 0.03f), M_VENT, AZ);
    for (float x : {-sw * 0.6f, 0.f, sw * 0.6f})
      b.drum(vec3(x, (sy0 + sy1) * 0.5f, z + 0.03f), AZ, AY, 8, {{0.f, 0.6f, M_RIM_DARK}, {0.22f, 0.55f, M_DARK}, {0.22f, 0.42f, M_DARK}, {0.06f, 0.3f, M_GLOW_AZURE}}, -1, M_GLOW_HOT, PI / 8);
  }
  // plates a block square in rows up the bulkhead, inside the outline and round the socket
  const u32 keep = b.seed; b.seed = (u32)c.num("flankSeed", 41.f) * 977u + 5;
  for (float y = o.yKeel + 0.08f; y + 0.6f <= o.yRoof - 0.04f; y += 1.f) {
    const float hh = std::min(0.92f, o.yRoof - 0.04f - y);
    const float half = std::min(halfAt(o, y), halfAt(o, y + hh)) - 0.06f;
    // columns on whole blocks (the flanks' seams), the outer ones cut to the outline
    for (int k = (int)std::floor(-half); k < (int)std::ceil(half); k++) {
      const float x0 = std::max((float)k, -half) + 0.04f, x1 = std::min((float)k + 1.f, half) - 0.04f;
      const int i = k + 64;
      if (x1 - x0 < 0.35f) continue;
      if (x1 > -sw - 0.3f && x0 < sw + 0.3f && y + hh > sy0 - 0.3f && y < sy1 + 0.3f) {   // (the socket's frame: a plate cut round it)
        if (x0 < -sw - 0.3f && -sw - 0.3f - x0 > 0.35f) b.plate1(vec3(x0, y, z), AX, AY, AZ, -sw - 0.34f - x0, hh, M_PLATE_B, 0.05f);
        if (x1 > sw + 0.3f && x1 - sw - 0.3f > 0.35f) b.plate1(vec3(sw + 0.34f, y, z), AX, AY, AZ, x1 - sw - 0.34f, hh, M_PLATE_E, 0.05f);
        continue;
      }
      const float q = b.rnd();
      const int m = q < 0.35f ? M_PLATE : q < 0.55f ? M_PLATE_B : q < 0.7f ? M_PLATE_D : q < 0.85f ? M_PLATE_C : q < 0.93f ? M_PLATE_E : M_LIGHT;
      b.plate1(vec3(x0, y, z), AX, AY, AZ, x1 - x0, hh, m, 0.05f + 0.03f * (float)(i & 1));
    }
  }
  b.seed = keep;
  navLight(b, vec3(0, o.yRoof - 0.35f, z + 0.02f), AZ, M_NAV_WHITE);
  for (int s : {-1, 1}) navLight(b, vec3((o.x - 0.3f) * (float)s, o.yTop - 0.2f, z + 0.02f), AZ, s < 0 ? M_NAV_RED : M_NAV_GREEN);
}

void engineStern(Builder& b, PartCtx& c) {
  const Outline o = outlineOf(c.p);
  const Section& S = c.host();
  const ShipModuleDef& D = *c.placed.def;
  const float xIn = (float)D.halfWidth + 0.5f, wall = c.z0 + c.num("wall", (float)D.length);
  const auto v = c.nums("vent");
  const bool hasVent = v.size() >= 4;
  const u32 seed = (u32)c.num("flankSeed", 41.f);
  for (int side : {-1, 1}) {
    const float s = (float)side;
    FlankSpec e; e.side = side; e.x = o.x; e.xIn = xIn; e.z0 = S.z0; e.z1 = wall; e.y0 = o.yFoot; e.y1 = o.yTop; e.seed = seed + (side > 0 ? 1u : 0u);
    if (hasVent) e.holes = {{c.z0 + v[0], c.z0 + v[1], v[2], v[3], false}};
    e.lightCols = 0.16f; e.louvreCols = 0.32f; e.screens = false;
    flank(b, e);
    ShoulderSpec sh; sh.side = side; sh.x = o.x; sh.yTop = o.yTop; sh.xr = o.xr; sh.yRoof = o.yRoof; sh.z0 = S.z0; sh.z1 = wall; sh.seed = seed * 3u + 5u + (side > 0 ? 1u : 0u);
    shoulder(b, sh);
    if (hasVent) {   // the heat vent: a louvred grille in a rust frame on its own backing, pipes over it
      const float z0 = c.z0 + v[0], z1 = c.z0 + v[1];
      b.quad(vec3(o.x * s, v[2], z0), vec3(o.x * s, v[2], z1), vec3(o.x * s, v[3], z1), vec3(o.x * s, v[3], z0), M_SEAM, AX * s);
      vent(b, vec3(o.x * s, v[2] + 0.05f, side < 0 ? z0 + 0.05f : z1 - 0.05f), side < 0 ? AZ : -AZ, AY, AX * s, z1 - z0 - 0.1f, v[3] - v[2] - 0.1f, M_LOUVRE);
      if (b.detail && v[3] + 0.45f < o.yTop) pipes(b, vec3((o.x + 0.12f) * s, v[3] + 0.42f, z0 - 0.2f), vec3((o.x + 0.12f) * s, v[3] + 0.42f, wall - 0.3f), AX * s, 2, 0.09f);
    }
  }
  RoofSpec r; r.xr = o.xr; r.y = o.yRoof; r.z0 = S.z0; r.z1 = wall; r.steps = c.nums("roofSteps"); r.segW = c.num("segW", 2.6f); r.seed = seed;
  roofRun(b, r);
  // the raked brow: where the section before stops its roof short of its end (a hab leaves its last row's roof to the
  // engine section), a slope from its roof line up to this one's, over the gap and across the roof's width
  if (c.index > 0) {
    const Section& Pv = c.sections[(size_t)c.index - 1];
    const float end = Pv.def && Pv.def->params.contains("roofEnd") && Pv.def->params["roofEnd"].is_number() ? Pv.z0 + Pv.def->params["roofEnd"].get<float>() : Pv.z1;
    const float reach = std::max(0.f, S.z0 - end), xr = std::min(o.xr, Pv.o.xr);
    if (reach > 0.05f && o.yRoof > Pv.o.yRoof) {
      const float zf = S.z0 - reach;
      const vec3 f0(-xr, Pv.o.yRoof, zf), f1(xr, Pv.o.yRoof, zf), t0(-xr, o.yRoof, S.z0), t1(xr, o.yRoof, S.z0);
      const vec3 V = glm::normalize(t0 - f0), N = glm::normalize(glm::cross(-AX, V));
      b.quad(f0, f1, t1, t0, M_SEAM, N);
      // its foot closed down to the section before's flank top (inside that one's hull, as a cowl's front is): the
      // engine room's ceiling is sealed whatever the roof before it does
      b.poly({vec3(-Pv.o.x, Pv.o.yTop, zf), vec3(Pv.o.x, Pv.o.yTop, zf), vec3(Pv.o.xr, Pv.o.yRoof, zf), vec3(-Pv.o.xr, Pv.o.yRoof, zf)}, M_DARK, -AZ);
      for (float sx : {-1.f, 1.f}) {   // its shoulders, from the one before's to this one's, and the fillet down to the flank
        const vec3 a0(sx * Pv.o.x, Pv.o.yTop, zf), a1(sx * Pv.o.xr, Pv.o.yRoof, zf), c0(sx * o.x, o.yTop, S.z0), c1(sx * o.xr, o.yRoof, S.z0);
        b.quad(a0, a1, c1, c0, M_MID_B, vec3(sx, 1, -0.5f), 0.95f);
        if (o.yTop > Pv.o.yTop) b.tri(a0, c0, vec3(sx * o.x, Pv.o.yTop, S.z0), M_MID_B, AX * sx, 0.9f);
      }
      const float L = glm::length(t0 - f0);
      const int cols = std::max(1, (int)std::lround(2 * xr - 0.2f));
      std::vector<int> mats;
      for (int i = 0; i < cols; i++) mats.push_back(i % 4 == 1 ? M_PLATE_C : i % 3 == 2 ? M_LIGHT : i & 1 ? M_PLATE_B : M_PLATE);
      b.plate(vec3(xr - 0.1f, Pv.o.yRoof, S.z0 - reach) + V * 0.06f, -AX, V, N, 2 * xr - 0.2f, L - 0.12f, cols, 1, mats.data(), (int)mats.size(), 0.06f);
    }
  }
  belly(b, BellySpec{o.xb, o.yKeel, o.x, o.yFoot, S.z0, wall});
  bulkhead(b, c, o, wall);
}

// ---------------------------------------------------------------- rear engines
// where a rear engine sits: the host's stern (its last cell's face), a gap behind it
float aftZ(const PartCtx& c) { return c.host().z1 + c.num("gap", 0.f); }

// the engine's mounting plate over its host's socket (the bulkhead's framed recess, its "socket" param): plates a block
// across in the frame, bolts at the corners; what's round the engine's own housing reads as its mount
void adapter(Builder& b, const PartCtx& c, float z) {
  const Section& H = c.host();
  if (!H.def || !H.def->params.contains("socket") || !H.def->params["socket"].is_array() || H.def->params["socket"].size() < 3) return;
  const json& s = H.def->params["socket"];
  const float sw = s[0].get<float>(), y0 = s[1].get<float>(), y1 = s[2].get<float>();
  if (!b.detail) { b.quad(vec3(-sw, y0, z + 0.02f), vec3(sw, y0, z + 0.02f), vec3(sw, y1, z + 0.02f), vec3(-sw, y1, z + 0.02f), M_MID_B, AZ); return; }
  const int cols = std::max(1, (int)std::lround(2 * sw)), rows = std::max(1, (int)std::lround(y1 - y0));
  const float cw = 2 * sw / (float)cols, ch = (y1 - y0) / (float)rows;
  for (int j = 0; j < rows; j++) for (int i = 0; i < cols; i++) {
    const int m = (i + 2 * j) % 5 == 0 ? M_PLATE_D : (i + j) % 3 == 1 ? M_PLATE_B : (i * 3 + j) % 7 == 2 ? M_PLATE_C : M_PLATE;
    b.plate1(vec3(-sw + cw * (float)i + 0.03f, y0 + ch * (float)j + 0.03f, z + 0.012f), AX, AY, AZ, cw - 0.06f, ch - 0.06f, m, 0.04f + 0.02f * (float)((i + j) & 1));
  }
  for (float sx : {-1.f, 1.f}) for (float yy : {y0 + 0.22f, y1 - 0.22f}) b.stud(vec3(sx * (sw - 0.22f), yy, z + 0.07f), AZ, AX, 0.08f, 0.08f, 0.06f, M_RIM_LIGHT, 0.02f);
}

// plates down a flat face of a housing: cells a block (or less) across in rows, picked in turn; U x V = N
void facePlates(Builder& b, vec3 o, vec3 U, vec3 V, vec3 N, float w, float h, const std::vector<int>& mats, float proud = 0.05f) {
  if (!b.detail || w < 0.4f || h < 0.4f) return;
  const int cols = std::max(1, (int)std::lround(w)), rows = std::max(1, (int)std::lround(h));
  const float cw = w / (float)cols, chh = h / (float)rows;
  int k = 0;
  for (int j = 0; j < rows; j++) for (int i = 0; i < cols; i++, k++)
    b.plate1(o + U * (cw * (float)i + 0.03f) + V * (chh * (float)j + 0.03f), U, V, N, cw - 0.06f, chh - 0.06f, mats[(size_t)(k + j) % mats.size()], proud + 0.025f * (float)((i + j) & 1));
}

void driveTwin(Builder& b, PartCtx& c) {
  const float z = aftZ(c), y = c.num("y", 1.55f), hw = c.num("hw", 3.6f), hh = c.num("hh", 1.6f), L = c.num("len", 2.4f), ch = c.num("ch", 0.55f);
  const auto bl = c.nums("bells");
  const float bx = bl.size() >= 3 ? bl[0] : 1.85f, br = bl.size() >= 3 ? bl[1] : 1.f, blen = bl.size() >= 3 ? bl[2] : 1.5f;
  const float hood = c.num("hood", 1.1f), pl = c.num("plume", 4.6f);
  adapter(b, c, z);
  const vec3 p0(0, y, z);
  // the housing: full size from the bulkhead, its back edge drawn in
  loft(b, {oct(p0, AX, AY, hw, hh, ch), oct(p0 + AZ * (L * 0.72f), AX, AY, hw, hh, ch), oct(p0 + AZ * L, AX, AY, hw - 0.22f, hh - 0.2f, ch * 0.8f)},
       {M_MID, M_MID_B}, -1, M_DARK);
  const float zb = z + L;
  // the hood: the fairing's top carried back over the bells, its end raked
  if (hood > 0.05f) {
    const float ht = 0.32f, yt = y + hh - 0.2f - ht * 0.5f;
    loft(b, {oct(vec3(0, yt, zb - 0.6f), AX, AY, hw - 0.3f, ht * 0.5f, 0.12f), oct(vec3(0, yt, zb + hood * 0.7f), AX, AY, hw - 0.3f, ht * 0.5f, 0.12f),
             oct(vec3(0, yt + 0.06f, zb + hood), AX, AY, hw - 0.5f, ht * 0.3f, 0.08f)}, {M_MID_B, M_RIM_MID}, -1, M_RIM_DARK);
    if (b.detail) for (float sx : {-1.f, 1.f}) b.stud(vec3(sx * (hw - 0.55f), yt + ht * 0.5f, zb + hood * 0.4f), AY, AX, 0.18f, 0.25f, 0.05f, M_GLOW_AZURE, 0.03f);
  }
  // the fin between the bells
  b.cbox(vec3(0, y - 0.1f, zb + 0.45f), AX, AY, AZ, vec3(0.16f, hh * 0.72f, 0.5f), 0.06f, M_MID, M_RIM_MID, false);
  for (float sx : {-1.f, 1.f}) {
    nozzle(b, vec3(sx * bx, y - 0.1f, zb), AZ, AY, br, blen, pl, 12);
    petals(b, vec3(sx * bx, y - 0.1f, zb), AZ, AY, 10, br * 0.93f, blen * 0.35f, br * 1.1f, blen + 0.22f, 0.78f, 0.06f, M_RIM_DARK, M_DRUM, PI / 12);   // (the bell's flaps)
  }
  if (!b.detail) return;
  // its top in plates round a cross groove; its sides plated, louvred at the back; a grille between the bells' collars
  const float yt = y + hh, xi = hw - ch;
  for (float sx : {-1.f, 1.f}) {
    const float x0 = sx < 0 ? -xi + 0.08f : 0.12f, x1 = sx < 0 ? -0.12f : xi - 0.08f;
    for (int k = 0; k < 2; k++) {
      const float za = z + 0.15f + (L * 0.72f - 0.2f) * 0.5f * (float)k + (k ? 0.06f : 0.f), zz = za + (L * 0.72f - 0.2f) * 0.5f - 0.06f;
      facePlates(b, vec3(x0, yt, zz), AX, -AZ, AY, x1 - x0, zz - za, k ? std::vector<int>{M_PLATE_D, M_PLATE} : std::vector<int>{M_PLATE, M_PLATE_B, M_LIGHT});
    }
    const float xs = sx * hw;
    const vec3 U = sx < 0 ? AZ : -AZ;
    facePlates(b, vec3(xs, y - hh + ch, sx < 0 ? z + 0.1f : z + L * 0.72f - 0.1f), U, AY, AX * sx, L * 0.72f - 0.2f, 2 * (hh - ch), {M_PLATE_C, M_PLATE, M_PLATE_E});
  }
  b.quad(vec3(-bx + br, y - hh + 0.4f, zb + 0.01f), vec3(bx - br, y - hh + 0.4f, zb + 0.01f), vec3(bx - br, y + hh - 0.6f, zb + 0.01f), vec3(-bx + br, y + hh - 0.6f, zb + 0.01f), M_VENT, AZ);
  navLight(b, vec3(0, y + hh + 0.02f, z + L * 0.6f), AY, M_NAV_WHITE);
}

void driveRing(Builder& b, PartCtx& c) {
  const float z = aftZ(c), y = c.num("y", 2.f), r = c.num("r", 2.3f), L = c.num("len", 2.1f), pl = c.num("plume", 6.2f);
  const auto be = c.nums("bell");
  const float blen = be.size() >= 2 ? be[0] : 1.8f, bk = be.size() >= 2 ? be[1] : 0.88f;
  const int nc = (int)c.num("clamps", 12.f), n = b.detail ? 16 : 8;
  adapter(b, c, z);
  const vec3 p0(0, y, z);
  // the flange on the bulkhead (eight-sided, a plate a block across), the drum, its glow ring, a stepped rim
  b.cbox(p0 + AZ * 0.18f, AX, AY, AZ, vec3(r * 0.98f, r * 0.98f, 0.18f), r * 0.42f, M_MID_B, M_DARK, false);
  if (b.detail)
    b.drum(p0 + AZ * 0.36f, AZ, AY, n, {{0.f, r * 0.9f, M_DARK}, {0.f, r, M_RIM_DARK}, {0.22f, r, M_RIM_DARK}, {0.22f, r * 0.96f, M_DRUM}, {L * 0.42f, r * 0.96f, M_DRUM},
                                        {L * 0.42f, r * 1.01f, M_GLOW_AZURE}, {L * 0.56f, r * 1.01f, M_GLOW_AZURE}, {L * 0.56f, r * 0.96f, M_DRUM}, {L - 0.36f, r * 0.96f, M_DRUM},
                                        {L - 0.36f, r * 1.03f, M_RIM_DARK}, {L - 0.12f, r * 1.03f, M_RIM_DARK}, {L - 0.12f, r * 0.92f, M_MID}},
           -1, M_DARK, PI / n);
  else b.drum(p0 + AZ * 0.36f, AZ, AY, n, {{0.f, r, M_DRUM}, {L - 0.12f, r, M_DRUM}}, -1, M_DARK, PI / n);
  // the exhaust: a cone drawn in from the drum, its lip, deep rings in it and a hot centre body
  const vec3 e0 = p0 + AZ * (0.24f + L);
  const float re = r * bk;
  if (b.detail) {
    b.drum(e0, AZ, AY, n, {{0.f, r * 0.94f, M_RIM_DARK}, {0.12f, r * 0.94f, M_RIM_DARK}, {0.12f, re, M_DRUM}, {blen, re * 0.8f, M_DRUM}, {blen, re * 0.66f, M_RIM_MID},
                           {blen * 0.72f, re * 0.6f, M_DARK}, {blen * 0.72f, re * 0.5f, M_GLOW_AZURE}, {blen * 0.55f, re * 0.5f, M_DARK}, {blen * 0.55f, re * 0.4f, M_GLOW_AZURE},
                           {blen * 0.35f, re * 0.36f, M_DARK}},
           -1, M_GLOW_HOT, PI / n);
    b.drum(e0 + AZ * (blen * 0.35f), AZ, AY, n / 2, {{0.f, re * 0.2f, M_GLOW_HOT}, {blen * 0.5f, re * 0.12f, M_GLOW_HOT}, {blen * 0.62f, 0.02f, M_GLOW_HOT}}, -1, -1, 0.f);   // (the centre body)
    flare(b, e0 + AZ * (blen * 0.4f), AZ, AY, re * 0.55f, 1.2f, 12);
    plume(b, e0 + AZ * (blen * 0.45f), AZ, AY, re * 0.62f, pl + blen * 0.55f, M_PLUME, 1.f, 12);
  } else b.drum(e0, AZ, AY, n, {{0.f, re, M_DRUM}, {blen, re * 0.8f, M_DRUM}}, -1, M_GLOW_AZURE, PI / n);
  if (!b.detail) return;
  // clamps round the rim: blocks standing out of it, along it, like the teeth of a ring
  for (int i = 0; i < nc; i++) {
    const float a = TAU * ((float)i + 0.5f) / (float)nc;
    const vec3 rad(std::cos(a), std::sin(a), 0), tan(-std::sin(a), std::cos(a), 0);
    b.cbox(p0 + AZ * (L * 0.82f) + rad * (r * 1.03f + 0.14f), tan, rad, AZ, vec3(0.24f, 0.15f, 0.34f), 0.05f, (i & 1) ? M_MID : M_MID_B, M_DARK, true);
    if ((i % 3) == 0) b.stud(p0 + AZ * (L * 0.3f) + rad * (r * 0.96f), rad, AZ, 0.22f, 0.32f, 0.06f, M_RIM_MID, 0.03f);   // (a boss on the drum)
  }
  navLight(b, p0 + AY * (r * 1.02f) + AZ * (L * 0.5f), AY, M_NAV_WHITE);
}

void drivePods(Builder& b, PartCtx& c) {
  const float z = aftZ(c), x = c.num("x", 2.6f), y = c.num("y", 1.4f), r = c.num("r", 1.15f), L = c.num("len", 4.2f), pl = c.num("plume", 4.2f);
  const auto nz = c.nums("nozzle");
  const float nr = nz.size() >= 2 ? nz[0] : 0.66f, nl = nz.size() >= 2 ? nz[1] : 0.9f;
  adapter(b, c, z);
  for (float sx : {-1.f, 1.f}) {
    const vec3 p(sx * x, y, z);
    const float ch = r * 0.42f;
    // a rounded pod: a flat face on the bulkhead, swelling to full, a glow ring, drawn in to the nozzle
    loft(b, {oct(p, AX, AY, r * 0.86f, r * 0.86f, ch * 0.9f), oct(p + AZ * 0.45f, AX, AY, r, r, ch), oct(p + AZ * (L * 0.62f), AX, AY, r, r, ch),
             oct(p + AZ * (L * 0.62f + 0.01f), AX, AY, r * 1.03f, r * 1.03f, ch * 1.03f), oct(p + AZ * (L * 0.7f), AX, AY, r * 1.03f, r * 1.03f, ch * 1.03f),
             oct(p + AZ * (L * 0.7f + 0.01f), AX, AY, r, r, ch), oct(p + AZ * (L - 0.25f), AX, AY, r * 0.9f, r * 0.9f, ch * 0.9f),
             oct(p + AZ * L, AX, AY, nr * 1.15f, nr * 1.15f, nr * 0.45f)},
         {M_MID_B, M_MID, M_GLOW_AZURE, M_GLOW_AZURE, M_GLOW_AZURE, M_MID_B, M_DARK}, -1, M_DARK);
    nozzle(b, p + AZ * L, AZ, AY, nr, nl, pl, 10);
    if (!b.detail) continue;
    // plates down its outer side and its top, a hatch near the front
    const vec3 U = sx < 0 ? AZ : -AZ;
    facePlates(b, vec3(sx * (x + r), y - r + ch, sx < 0 ? z + 0.5f : z + L * 0.62f - 0.05f), U, AY, AX * sx, L * 0.62f - 0.55f, 2 * (r - ch), {M_PLATE, M_PLATE_C, M_PLATE_B});
    facePlates(b, vec3(sx * x - (r - ch), y + r, z + L * 0.62f - 0.05f), AX, -AZ, AY, 2 * (r - ch), L * 0.62f - 0.55f, {M_PLATE_B, M_LIGHT, M_PLATE, M_PLATE_D});
    navLight(b, p + AY * (r + 0.02f) + AZ * (L * 0.8f), AY, M_NAV_WHITE);
  }
  // the truss between them: rails top and bottom, braced across, a spine block to the bulkhead
  const float xi = x - r * 0.7f, zt = z + L * 0.35f;
  for (float yy : {y + r * 0.55f, y - r * 0.55f}) bar(b, vec3(-xi, yy, zt), vec3(xi, yy, zt), 0.2f, M_MID_B, AZ);
  if (b.detail) {
    bar(b, vec3(-xi, y + r * 0.55f, zt), vec3(xi, y - r * 0.55f, zt), 0.14f, M_RIM_MID, AZ);
    bar(b, vec3(-xi, y - r * 0.55f, zt), vec3(xi, y + r * 0.55f, zt), 0.14f, M_RIM_MID, AZ);
  }
  b.cbox(vec3(0, y, z + L * 0.2f), AX, AY, AZ, vec3(0.6f, r * 0.6f, L * 0.2f), 0.15f, M_MID_B, M_DARK, false);
  if (b.detail) vent(b, vec3(-0.5f, y - r * 0.45f, z + L * 0.4f + 0.01f), AX, AY, AZ, 1.f, r * 0.9f, M_LOUVRE);
}

void driveCaged(Builder& b, PartCtx& c) {
  const float z = aftZ(c), x = c.num("x", 2.25f), y = c.num("y", 1.45f), r = c.num("r", 0.95f), sp = c.num("spike", 1.4f), t = c.num("bar", 0.16f), pl = c.num("plume", 4.f);
  const auto cg = c.nums("cage");
  const vec3 h = cg.size() >= 3 ? vec3(cg[0], cg[1], cg[2]) : vec3(1.3f, 1.3f, 1.65f);
  adapter(b, c, z);
  for (float sx : {-1.f, 1.f}) {
    const vec3 m(sx * x, y, z + h.z);
    cage(b, m, AX * sx, AY, AZ, h, t, M_MID_B, 1 | 4 | 8);
    // the drum: a collar on the bulkhead, ribbed, a glow ring, then the bell out of the cage's back with its spike
    const float L = 2 * h.z - 0.35f;
    if (b.detail)
      b.drum(vec3(sx * x, y, z + 0.02f), AZ, AY, 12, {{0.f, r * 0.75f, M_DARK}, {0.25f, r * 0.8f, M_RIM_DARK}, {0.25f, r, M_DRUM}, {L * 0.35f, r, M_DRUM},
                                                      {L * 0.35f, r * 1.04f, M_RIM_DARK}, {L * 0.45f, r * 1.04f, M_RIM_DARK}, {L * 0.45f, r, M_DRUM}, {L * 0.62f, r, M_DRUM},
                                                      {L * 0.62f, r * 1.03f, M_GLOW_AZURE}, {L * 0.75f, r * 1.03f, M_GLOW_AZURE}, {L * 0.75f, r, M_DRUM}, {L, r * 0.92f, M_DRUM}},
             -1, M_DARK, PI / 12);
    else b.drum(vec3(sx * x, y, z + 0.02f), AZ, AY, 6, {{0.f, r, M_DRUM}, {L, r, M_DRUM}}, -1, M_DARK);
    const vec3 th = nozzle(b, vec3(sx * x, y, z + L), AZ, AY, r * 0.95f, 0.85f, pl, 12);
    petals(b, vec3(sx * x, y, z + L), AZ, AY, 12, r * 0.9f, 0.62f, r * 1.32f, 0.92f, 0.9f, 0.04f, M_RIM_MID, M_RIM_DARK);   // (its flared skirt)
    if (b.detail) b.drum(th, AZ, AY, 8, {{0.f, r * 0.3f, M_RIM_LIGHT}, {sp * 0.25f, r * 0.26f, M_RIM_LIGHT}, {sp, 0.05f, M_RIM_MID}}, -1, M_RIM_MID, PI / 8);
    // the drum's mounts: struts from the cage's corners in to the drum
    if (b.detail) for (float a : {0.25f, 0.75f, 1.25f, 1.75f}) {
      const vec3 d(std::cos(a * PI), std::sin(a * PI), 0);
      bar(b, vec3(sx * x, y, z + h.z * 0.9f) + d * (r * 0.98f), vec3(sx * x + d.x * h.x, y + d.y * h.y, z + h.z * 0.9f), t * 0.8f, M_RIM_MID, AZ);
    }
  }
  // a beam across the cages' tops and feet, against the bulkhead
  for (float yy : {y + h.y - t * 0.5f, y - h.y + t * 0.5f}) bar(b, vec3(-x + h.x, yy, z + t * 0.6f), vec3(x - h.x, yy, z + t * 0.6f), t * 1.2f, M_MID_B, AY);
  if (b.detail) navLight(b, vec3(0, y + h.y + 0.02f, z + 0.3f), AY, M_NAV_WHITE);
}

// ---------------------------------------------------------------- back thrusters and manoeuvring thrusters (on a side)
void thrustersSlot(Builder& b, PartCtx& c) {
  const int side = c.side ? c.side : -1;
  const float s = (float)side;
  const Outline& o = c.host().o;
  const float y0 = c.num("y0", -0.3f), y1 = c.num("y1", 3.5f), z0 = c.z0 + c.num("z0", 1.4f), z1 = c.z0 + c.num("z1", 5.7f), out = c.num("out", 1.f), pl = c.num("plume", 3.6f);
  const float xf = o.x - 0.06f, hx = out * 0.5f + 0.03f, hy = (y1 - y0) * 0.5f, xc = xf + hx, yc = (y0 + y1) * 0.5f, ch = std::min(0.4f, hx * 0.7f);
  const vec3 U = AX * s;
  // the housing: raked in at its front (an intake), full down its length, its back face the slot
  loft(b, {oct(vec3(xc * s - s * 0.12f, yc, z0), U, AY, hx - 0.12f, hy - 0.35f, ch * 0.8f), oct(vec3(xc * s, yc, z0 + 0.7f), U, AY, hx, hy, ch),
           oct(vec3(xc * s, yc, z1 - 0.35f), U, AY, hx, hy, ch), oct(vec3(xc * s, yc, z1), U, AY, hx - 0.05f, hy - 0.05f, ch * 0.9f)},
       {M_MID_B, M_MID, M_RIM_MID}, M_DARK, M_DARK);
  // the slot: a dark lip round a glowing slit, the white-hot line down it; its flare and its sheet of flame
  const float sw = std::max(0.12f, hx * 0.42f), sh = hy - 0.45f;
  const vec3 sc(xc * s, yc, z1 + 0.012f);
  b.quad(sc + AX * (sw + 0.12f) + AY * (sh + 0.12f), sc - AX * (sw + 0.12f) + AY * (sh + 0.12f), sc - AX * (sw + 0.12f) - AY * (sh + 0.12f), sc + AX * (sw + 0.12f) - AY * (sh + 0.12f), M_SEAM, AZ);
  b.quad(sc + AX * sw + AY * sh + AZ * 0.01f, sc - AX * sw + AY * sh + AZ * 0.01f, sc - AX * sw - AY * sh + AZ * 0.01f, sc + AX * sw - AY * sh + AZ * 0.01f, M_GLOW_AZURE, AZ);
  b.quad(sc + AX * (sw * 0.3f) + AY * (sh - 0.1f) + AZ * 0.02f, sc - AX * (sw * 0.3f) + AY * (sh - 0.1f) + AZ * 0.02f, sc - AX * (sw * 0.3f) - AY * (sh - 0.1f) + AZ * 0.02f,
         sc + AX * (sw * 0.3f) - AY * (sh - 0.1f) + AZ * 0.02f, M_GLOW_HOT, AZ);
  if (!b.detail) return;
  for (float k : {-1.f, 1.f})   // the lip: bars round the slit
    b.cbox(sc + AX * (k * (sw + 0.07f)) + AZ * 0.05f, AX, AY, AZ, vec3(0.06f, sh + 0.12f, 0.06f), 0.02f, M_RIM_DARK, M_RIM_MID, false);
  glowQuad(b, sc + AX * sw + AY * sh + AZ * 0.03f, sc - AX * sw + AY * sh + AZ * 0.03f, sc - AX * sw - AY * sh + AZ * 0.03f, sc + AX * sw - AY * sh + AZ * 0.03f, 0.9f, 0.9f, 0.9f, 0.9f, M_GLOW_HOT);
  plumeSlot(b, sc + AZ * 0.03f, AZ, AX, AY, sw * 2.f, sh * 2.f, pl);
  // its outer face in columns of plates a block wide, louvred near the back; plates on its top; a grille in its intake
  const vec3 Uo = side < 0 ? AZ : -AZ;
  const float xo = (xc + hx) * s;
  {
    const float za = z0 + 0.75f, zb = z1 - 0.4f, ya = y0 + ch + 0.05f, yb = y1 - ch - 0.05f;
    const int cols = std::max(1, (int)std::lround(zb - za));
    const float cw = (zb - za) / (float)cols;
    for (int i = 0; i < cols; i++) {
      const float c0 = za + cw * (float)i + 0.03f, c1 = c0 + cw - 0.06f;
      const int rows = std::max(1, (int)std::lround(yb - ya));
      std::vector<int> mats((size_t)rows, i == cols - 1 ? M_PLATE_C : M_TALL_M);
      if (i != cols - 1 && rows > 1) { mats[0] = M_TALL_F; mats[(size_t)rows - 1] = M_TALL_T; }
      if (i == 1 && rows > 1) { mats[0] = M_LIGHT_F; mats[(size_t)rows - 1] = M_LIGHT_T; }   // (a light column, the owner's pale squares)
      b.plate(vec3(xo, ya, side < 0 ? c0 : c1), Uo, AY, AX * s, c1 - c0, yb - ya, 1, rows, mats.data(), rows, 0.05f + 0.03f * (float)(i & 1));
    }
  }
  {   // a grille in the intake (its face looks forward: U x V = -z)
    const float vx = (hx - 0.12f) - 0.05f, vy = (hy - 0.35f) - ch * 0.8f - 0.05f, cx = xc * s - s * 0.12f;
    vent(b, vec3(cx + vx, yc - vy, z0 - 0.005f), -AX, AY, -AZ, 2 * vx, 2 * vy, M_VENT);
  }
  // the lit edge down its outer top corner
  const vec3 e0((xc + hx - ch * 0.5f) * s, y1 - ch * 0.5f, z0 + 0.9f), e1((xc + hx - ch * 0.5f) * s, y1 - ch * 0.5f, z1 - 0.5f);
  const vec3 en = glm::normalize(vec3(s, 1, 0)), ea = glm::normalize(vec3(-s, 1, 0)) * 0.07f;
  b.quad(e0 + en * 0.015f - ea, e1 + en * 0.015f - ea, e1 + en * 0.015f + ea, e0 + en * 0.015f + ea, M_GLOW_AZURE, en);
}

void thrustersCage(Builder& b, PartCtx& c) {
  const int side = c.side ? c.side : -1;
  const float s = (float)side;
  const Outline& o = c.host().o;
  const float y0 = c.num("y0", 0.35f), pitch = c.num("pitch", 2.15f), half = c.num("half", 1.f), z0 = c.z0 + c.num("z0", 1.6f), z1 = c.z0 + c.num("z1", 5.6f);
  const float r = c.num("r", 0.74f), sp = c.num("spike", 1.1f), t = c.num("bar", 0.13f), pl = c.num("plume", 3.6f);
  const int n = std::max(1, (int)c.num("n", 2.f));
  const float hz = (z1 - z0) * 0.5f, xc = (o.x + half + 0.02f) * s;
  for (int i = 0; i < n; i++) {
    const float y = y0 + pitch * (float)i;
    const vec3 m(xc, y, z0 + hz);
    cage(b, m, AX * s, AY, AZ, vec3(half, half, hz), t, M_MID_B, 1 | (i == n - 1 ? 4 : 0));
    const float L = 2 * hz - 0.55f;
    if (b.detail)
      b.drum(vec3(xc, y, z0 + 0.2f), AZ, AY, 12, {{0.f, r * 0.6f, M_DARK}, {0.2f, r * 0.75f, M_RIM_DARK}, {0.2f, r, M_DRUM}, {L * 0.3f, r, M_DRUM},
                                                   {L * 0.3f, r * 1.05f, M_GLOW_AZURE}, {L * 0.42f, r * 1.05f, M_GLOW_AZURE}, {L * 0.42f, r, M_DRUM},
                                                   {L * 0.7f, r, M_DRUM}, {L * 0.7f, r * 1.04f, M_RIM_DARK}, {L * 0.8f, r * 1.04f, M_RIM_DARK}, {L * 0.8f, r, M_DRUM}, {L, r * 0.94f, M_DRUM}},
             M_DARK, -1, PI / 12);
    else b.drum(vec3(xc, y, z0 + 0.2f), AZ, AY, 6, {{0.f, r, M_DRUM}, {L, r, M_DRUM}}, M_DARK, -1);
    const vec3 th = nozzle(b, vec3(xc, y, z0 + 0.2f + L), AZ, AY, r * 0.96f, 0.75f, pl, 12);
    petals(b, vec3(xc, y, z0 + 0.2f + L), AZ, AY, 12, r * 0.9f, 0.55f, r * 1.3f, 0.82f, 0.9f, 0.04f, M_RIM_MID, M_RIM_DARK);
    if (b.detail) {
      b.drum(th, AZ, AY, 8, {{0.f, r * 0.3f, M_RIM_LIGHT}, {sp * 0.25f, r * 0.26f, M_RIM_LIGHT}, {sp, 0.05f, M_RIM_MID}}, -1, M_RIM_MID, PI / 8);
      for (float a : {0.25f, 0.75f, 1.25f, 1.75f}) {   // the drum's mounts, out to the cage's edges
        const vec3 d(std::cos(a * PI), std::sin(a * PI), 0);
        bar(b, vec3(xc, y, z0 + hz) + d * (r * 0.98f), vec3(xc + d.x * half, y + d.y * half, z0 + hz), t * 0.8f, M_RIM_MID, AZ);
      }
    }
  }
  // brackets to the flank at the cages' inner corners
  if (b.detail) for (float zz : {z0 + 0.3f, z1 - 0.3f}) b.stud(vec3(o.x * s, y0 - half + 0.3f, zz), AX * s, AZ, 0.18f, 0.18f, 0.08f, M_DARK, 0.04f);
}

void rcsQuad(Builder& b, PartCtx& c) {
  if (!b.detail) return;   // (the far silhouette leaves them out)
  const int side = c.side ? c.side : -1;
  const float s = (float)side;
  const Outline& o = c.host().o;
  const float k = c.num("size", 0.34f), pl = c.num("plume", 0.7f);
  for (const auto& a : c.rows("at")) {
    if (a.size() < 2) continue;
    const float y = a[0], z = c.z0 + a[1];
    const float xw = halfAt(o, y);
    const vec3 m((xw + k) * s, y, z);
    // the block: a chamfered box on a plate, a hazard square on its face
    b.cbox(m, AX * s, AY, AZ, vec3(k, k * 0.9f, k * 1.05f), k * 0.3f, M_MID, M_MID_B, true);
    b.plate1(vec3((xw + 0.02f) * s, y - k * 1.2f, side < 0 ? z - k * 1.3f : z + k * 1.3f), side < 0 ? AZ : -AZ, AY, AX * s, k * 2.6f, k * 2.4f, M_PLATE_B, 0.04f);
    b.plate1(vec3((xw + 2 * k + 0.001f) * s, y - k * 0.58f, side < 0 ? z - k * 0.5f : z + k * 0.5f), side < 0 ? AZ : -AZ, AY, AX * s, k, k * 0.5f, M_STENCIL, 0.02f, 0.02f);
    // its nozzles: up, down, fore, aft, and out (each a small bell with its puff)
    const vec3 dirs[5] = {AY, -AY, -AZ, AZ, AX * s};
    const float ext[5] = {k * 0.9f, k * 0.9f, k * 1.05f, k * 1.05f, k};
    for (int i = 0; i < 5; i++) {
      const vec3 d = dirs[i];
      const vec3 base = m + d * ext[i] + (i == 4 ? AY * (k * 0.3f) : vec3(0));
      const vec3 up = std::fabs(d.y) > 0.5f ? AZ : AY;
      if (i == 4) jet(b, base, d, up, k * 0.3f, k * 0.45f, pl * 0.7f);
      else jet(b, base, d, up, k * 0.36f, k * 0.5f, pl);
    }
  }
}

} // namespace

void registerDriveParts() {
  registerPartBuilder("engine_stern", engineStern);
  registerPartBuilder("drive_twin", driveTwin);
  registerPartBuilder("drive_ring", driveRing);
  registerPartBuilder("drive_pods", drivePods);
  registerPartBuilder("drive_caged", driveCaged);
  registerPartBuilder("thrusters_slot", thrustersSlot);
  registerPartBuilder("thrusters_cage", thrustersCage);
  registerPartBuilder("rcs_quad", rcsQuad);
}

} // namespace dq::hull
