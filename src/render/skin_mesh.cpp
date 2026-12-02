// render/skin_mesh.cpp — the rooms' low-poly skin (see skin_mesh.h; docs/research/DIRECTION_NOTES.md B5). Per face of a skin
// cell that looks into a sealed room (a fill through the air from the face closes within SKIN_ROOM_SPAN and SKIN_ROOM_CELLS
// without meeting the unknown; the outside of a hull, open to the world, is left bare under its hull model):
//   wall     bands by height over the room's floor: the skirt (0..0.5), the lower plate (0.5..1.4: one plate along three
//            blocks, its ends capped where the wall turns), the waist strip, the upper plates (to under the ceiling's
//            chamfer: portrait pairs, their tops and feet kept whatever the room's height, the middle repeating; timber in
//            a wood frame), the edge strip, a dark trim, the chamfer up to the ceiling, the fillet down to the floor and a
//            bar along the wall's foot; a heavy rib (a timber post in a wood frame) on the joint every third block, with a
//            lit bar up it. The strips run whole: from a face's end to its other end, or to the side of a post, never
//            dashed. A rib stands only between two plates of one wall, all the way down to the floor (never at a wall's
//            end, never hung from a lintel), its top closed where the wall above doesn't carry it on. At an inside corner
//            every layer stops short at the panels across it; at an outside corner it runs on round the corner to meet the
//            end face's (a strip only where that face has the same strip); the fillets and chamfers are mitred there, or
//            squared off and capped where they stand clear
//   floor    the deck plan along the room's long way: a twill aisle two wide, an amber runner on its left and an azure one
//            on its right (whole lines), light plates two by two outside them (riveted in their corners), hazard edging
//            where a door is
//   ceiling  plates three blocks by two; a beam across every third block, straddling the joint where the ceiling runs on
//            and closed at its ends where it stops (a lamp, glass, an open edge); between two lamps along the room's long
//            way, the trough's channel
//   lamp     a lamp set into the frame (a ceiling's trough light, a ship's lamp): a segment of the trough, its diffuser
//            lit warm white or dark with the lamp
//   window   a frame round a run of windows (rails along its top and foot, stiles at its ends, a mullion every second
//            block between), a hairline of light along the top rail
//   doorway  a face looking into a door (an air curtain): plain, its threshold hazard-striped, nothing reaching into it
// Every face's corners are shaded by how near they are to where it meets another (the creases: 0.70 within a quarter
// block, blended open over 0.4). Pictures are read in their own texels (32 a block, y down the picture).
#include "render/skin_mesh.h"
#include "core/registry.h"
#include "sim/blockinfo.h"
#include "world/shapes.h"
#include <cmath>
#include <deque>
#include <unordered_map>

namespace dq {

const char* skinPicTile(int pic) {
  static const char* N[SP_COUNT] = {"sk_skin_skirt", "sk_skin_lower_l", "sk_skin_lower_m", "sk_skin_lower_r", "sk_skin_upper_l", "sk_skin_upper_m",
      "sk_skin_upper_r", "sk_skin_wood_l", "sk_skin_wood_m", "sk_skin_wood_r", "sk_skin_ceil_la", "sk_skin_ceil_ma", "sk_skin_ceil_ra", "sk_skin_ceil_lb",
      "sk_skin_ceil_mb", "sk_skin_ceil_rb", "sk_skin_plate_tl", "sk_skin_plate_tr", "sk_skin_plate_bl", "sk_skin_plate_br", "sk_skin_rib",
      "sk_skin_twill", "sk_skin_dark", "sk_skin_light", "sk_skin_hazard", "sk_ship_wood", "sk_ship_beam", "sk_ship_post", "sk_skin_wlow_l",
      "sk_skin_wlow_m", "sk_skin_wlow_r"};
  return pic >= 0 && pic < SP_COUNT ? N[pic] : "";
}

void skinClassify(std::vector<signed char>& kinds, std::vector<signed char>& tags) {
  const Registry& R = reg();
  tags.assign(R.blocks.size(), 0);   // (its strips' colours: SkinTag)
  for (size_t i = 1; i < R.blocks.size(); i++) {
    const BlockDef& b = R.blocks[i]; const std::string& k = b.key; const BlockId id = (BlockId)i;
    auto has = [&](const char* t) { return k.find(t) != std::string::npos; };
    if (b.has("helm") || b.has("navTable") || has("helm_console") || has("ship_computer") || has("star_table")) tags[i] = TAG_BRIDGE;
    else if (has("med_bay") || has("cryo")) tags[i] = TAG_MED;
    else if (has("fuel_tank") || has("breaker") || has("refinery") || has("drive") || has("life_support")) tags[i] = TAG_ENGINE;
    else if (has("galley")) tags[i] = TAG_GALLEY;
    else if (bhas(id, BF::Bed)) tags[i] = TAG_CABIN;
    else if (bhas(id, BF::Container)) tags[i] = TAG_CARGO;
  }
  kinds.assign(R.blocks.size(), (signed char)SKIN_OTHER);
  for (size_t i = 0; i < R.blocks.size(); i++) {
    const BlockDef& b = R.blocks[i];
    const std::string k = b.str("skin");
    const BlockId id = (BlockId)i;
    if (k == "wall") kinds[i] = b.str("skinFamily") == "wood" ? SKIN_WALL_WOOD : SKIN_WALL; else if (k == "floor") kinds[i] = SKIN_FLOOR; else if (k == "window") kinds[i] = SKIN_WINDOW;
    else if (k == "canopy" || b.has("skinSolid")) kinds[i] = SKIN_OTHER;   // (a canopy bay's glass cell, a burnt panel: solid, closes its room, dressed by its model)
    else if (k == "lamp" || b.has("skinLamp")) kinds[i] = R.tLight[id] > 0 ? SKIN_LAMP_ON : SKIN_LAMP_OFF;   // (set into a frame: a trough segment)
    else if (i != AIR && (bhas(id, BF::Door) || R.tShape[id] == ShapeKind::Door || R.tShape[id] == ShapeKind::Trapdoor || b.has("sealsAir"))) kinds[i] = SKIN_DOOR;   // (an air curtain too)
    else if (i == AIR || !b.solid || b.has("lowpoly") || (b.render != Render::Cube && b.render != Render::Cutout) || R.tShape[id]) kinds[i] = SKIN_AIR;
  }
}

namespace {

constexpr int REACH = 32;   // (how far down and up to look for a wall's floor and ceiling)
constexpr float LIFT = 0.03f, STRIP_T = 0.1f, STRIP_L = LIFT + 0.012f, FOOT_L = LIFT + 0.012f, RIB_W = 0.4f, RIB_D = 0.25f, FILLET = 0.2f, CHAMFER = 0.4f;
const u32 C_AZURE = skinRGB(143, 214, 255), C_AMBER = skinRGB(255, 180, 92), C_GREEN = skinRGB(107, 255, 138), C_WHITE = skinRGB(226, 236, 246);
const u32 C_LIGHT = skinRGB(255, 226, 184), C_LAMP_OFF = skinRGB(74, 78, 84);
const ivec3 DIRS[6] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
const ivec3 FLAT4[4] = {{1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}};
inline bool wallKind(int k) { return k == SKIN_WALL || k == SKIN_WALL_WOOD; }

struct Out {
  std::vector<SkinQuad>& q;
  ivec3 cell{0};   // the air the face being dressed looks into
  ivec3 dir{0};    // the way the face looks
  // a quad, flat (pic < 0) or painted (its picture's texels at each corner); turned to face n
  void quad(vec3 a, vec3 b, vec3 c, vec3 d, vec3 n, u32 col, bool glow, int pic = -1, vec2 ta = {}, vec2 tb = {}, vec2 tc = {}, vec2 td = {}) {
    const vec3 P[4] = {a, b, c, d}; const vec2 T[4] = {ta, tb, tc, td};
    int o[4] = {0, 1, 2, 3};
    if (glm::dot(glm::cross(b - a, c - a), n) < 0) { o[1] = 3; o[3] = 1; }
    SkinQuad s;
    for (int k = 0; k < 4; k++) { s.p[k] = P[o[k]]; s.uv[k] = T[o[k]]; }
    s.rgba = col; s.glow = glow; s.cell = cell; s.dir = dir; s.pic = pic;
    q.push_back(s);
  }
  // a flat rectangle round c, half widths hu along u and hv along v, lifted along n
  void rect(vec3 c, vec3 u, vec3 v, float hu, float hv, vec3 n, float lift, u32 col, bool glow = false) {
    const vec3 o = c + n * lift;
    quad(o - u * hu - v * hv, o + u * hu - v * hv, o + u * hu + v * hv, o - u * hu + v * hv, n, col, glow);
  }
  // a painted rectangle over (u0..u1, v0..v1) of a face round fc, its picture read from x0..x1 along u, and from row yv0 at
  // v0 to row yv1 at v1
  void paint(vec3 fc, vec3 u, vec3 v, vec3 n, float lift, float u0, float u1, float v0, float v1, int pic, float x0, float x1, float yv0, float yv1) {
    const vec3 o = fc + n * lift;
    quad(o + u * u0 + v * v0, o + u * u1 + v * v0, o + u * u1 + v * v1, o + u * u0 + v * v1, n, 0, false, pic, {x0, yv0}, {x1, yv0}, {x1, yv1}, {x0, yv1});
  }
  // a painted box standing on a face: across u0..u1, up v0..v1, out lift0..lift1; its front from `pic`, its sides from `side`
  // force: sides drawn even on the face's edge, where the piece stands clear of the next cell (1 u0, 2 u1, 4 v0, 8 v1)
  void block(vec3 fc, vec3 u, vec3 v, vec3 n, float u0, float u1, float v0, float v1, float l0, float l1, int pic, float x0, float x1, float yv0, float yv1, int side, int force = 0) {
    paint(fc, u, v, n, l1, u0, u1, v0, v1, pic, x0, x1, yv0, yv1);
    const vec3 b = fc + n * l0, t = fc + n * l1;
    const float dl = std::min(32.f, (l1 - l0) * 32.f), dv = std::min(32.f, (v1 - v0) * 32.f), du = std::min(32.f, (u1 - u0) * 32.f);
    auto atEdge = [](float e) { return std::fabs(std::fabs(e) - 0.5f) < 1e-3f; };   // (a side lying on the face's edge is against the next cell: hidden)
    if (!atEdge(u0) || (force & 1)) quad(b + u * u0 + v * v0, b + u * u0 + v * v1, t + u * u0 + v * v1, t + u * u0 + v * v0, -u, 0, false, side, {0, 0}, {0, dv}, {dl, dv}, {dl, 0});
    if (!atEdge(u1) || (force & 2)) quad(b + u * u1 + v * v0, b + u * u1 + v * v1, t + u * u1 + v * v1, t + u * u1 + v * v0, u, 0, false, side, {0, 0}, {0, dv}, {dl, dv}, {dl, 0});
    if (!atEdge(v1) || (force & 8)) quad(b + u * u0 + v * v1, b + u * u1 + v * v1, t + u * u1 + v * v1, t + u * u0 + v * v1, v, 0, false, side, {0, 0}, {du, 0}, {du, dl}, {0, dl});
    if (!atEdge(v0) || (force & 4)) quad(b + u * u0 + v * v0, b + u * u1 + v * v0, t + u * u1 + v * v0, t + u * u0 + v * v0, -v, 0, false, side, {0, 0}, {du, 0}, {du, dl}, {0, dl});
  }
  // the creases' shade over the quads from n0 on: each corner darker the nearer it is to where this face meets another
  void crease(size_t n0, const std::vector<std::pair<vec3, float>>& planes) {
    for (size_t i = n0; i < q.size(); i++) for (int k = 0; k < 4; k++) {
      u8 ao = 3;
      for (auto& [ax, off] : planes) { const float d = std::fabs(glm::dot(q[i].p[k], ax) - off); ao = std::min<u8>(ao, d < 0.25f ? 1 : d < 0.45f ? 2 : 3); }
      q[i].ao[k] = ao;
    }
  }
};

// the rooms: each cell of air belongs to the room a fill from it finds. A fill that meets the unknown, outgrows the span or
// the cells, or runs into air already found to be open is no room (and every cell it reached is open air too, so the next
// fill from beside it stops at once). A room counts what its air holds (its purpose).
struct Rooms {
  struct Room { bool sealed = true; ivec3 lo{0}, hi{0}; int tags[7]{}; u32 first = C_AZURE, second = C_AMBER; };
  struct H { size_t operator()(const ivec3& c) const { return (size_t)((u64)(u32)c.x * 0x9E3779B97F4A7C15ull ^ (u64)(u32)c.y * 0xC2B2AE3D27D4EB4Full ^ (u64)(u32)c.z * 0x165667B19E3779F9ull); } };
  const std::function<int(ivec3)>& at;
  const std::function<int(ivec3)>* tagAt;
  std::unordered_map<ivec3, int, H> of;
  std::vector<Room> rooms;
  int maxSpan = SKIN_ROOM_SPAN, maxCells = SKIN_ROOM_CELLS;   // (a station's halls: bigger, render/skin_layer.cpp)
  Rooms(const std::function<int(ivec3)>& a, const std::function<int(ivec3)>* t) : at(a), tagAt(t) { of.reserve(4096); }
  const Room* fill(ivec3 s) {
    if (auto it = of.find(s); it != of.end()) return &rooms[(size_t)it->second];
    const int id = (int)rooms.size();
    rooms.push_back(Room{true, s, s});
    of.emplace(s, id);
    std::deque<ivec3> q{s};
    int cells = 1;
    bool open = false;
    auto tag = [&](ivec3 c) { if (tagAt) { const int t = (*tagAt)(c); if (t > 0 && t < 7) rooms[(size_t)id].tags[t]++; } };
    tag(s);
    while (!q.empty() && !open) {
      const ivec3 c = q.front(); q.pop_front();
      for (const ivec3& d : DIRS) {
        const ivec3 n = c + d;
        const int k = at(n);
        if (k == SKIN_VOID) { open = true; break; }
        if (k != SKIN_AIR) continue;
        if (auto it = of.find(n); it != of.end()) { if (it->second != id) { open = true; break; } continue; }   // (open air found before)
        of.emplace(n, id); q.push_back(n); cells++; tag(n);
        Room& R = rooms[(size_t)id];
        R.lo = glm::min(R.lo, n); R.hi = glm::max(R.hi, n);
        if (cells > maxCells || glm::any(glm::greaterThanEqual(R.hi - R.lo, ivec3(maxSpan)))) { open = true; break; }
      }
    }
    Room& R = rooms[(size_t)id];
    R.sealed = !open;
    // its colours, by its most telling fitting: a bridge or a cabin azure then amber; an engine room, a hold or a galley
    // amber then azure; a med bay green and white
    static const int ORDER[6] = {TAG_BRIDGE, TAG_MED, TAG_ENGINE, TAG_GALLEY, TAG_CABIN, TAG_CARGO};
    int purpose = TAG_NONE; for (int t : ORDER) if (R.tags[t] > 0) { purpose = t; break; }
    if (purpose == TAG_ENGINE || purpose == TAG_CARGO || purpose == TAG_GALLEY) { R.first = C_AMBER; R.second = C_AZURE; }
    else if (purpose == TAG_MED) { R.first = C_GREEN; R.second = C_WHITE; }
    return &R;
  }
  // the sealed room a face looking into a: the room of its air; a door's, the room beside it
  const Room* inside(ivec3 a) {
    const int k = at(a);
    if (k == SKIN_AIR) { const Room* r = fill(a); return r->sealed ? r : nullptr; }
    if (k == SKIN_DOOR) for (const ivec3& d : DIRS) if (at(a + d) == SKIN_AIR) { const Room* r = fill(a + d); if (r->sealed) return r; }
    return nullptr;
  }
};

void axes(ivec3 d, vec3& u, vec3& v) {   // across and up on a face looking along d (up: +y on walls, +z on floors and ceilings)
  if (d.y != 0) { u = vec3(1, 0, 0); v = vec3(0, 0, 1); }
  else if (d.x != 0) { u = vec3(0, 0, 1); v = vec3(0, 1, 0); }
  else { u = vec3(1, 0, 0); v = vec3(0, 1, 0); }
}
} // namespace

void buildSkin(const std::function<int(ivec3)>& skinAt, ivec3 lo, ivec3 hi, std::vector<SkinQuad>& out, const std::function<int(ivec3)>* tagAt, int maxSpan, int maxCells) {
  Out O{out};
  Rooms rooms(skinAt, tagAt);
  rooms.maxSpan = maxSpan; rooms.maxCells = maxCells;
  auto air = [&](ivec3 c) { return skinAt(c) == SKIN_AIR; };
  for (int x = lo.x; x <= hi.x; x++) for (int y = lo.y; y <= hi.y; y++) for (int z = lo.z; z <= hi.z; z++) {
    const ivec3 c(x, y, z);
    const int kind = skinAt(c);
    if (kind <= 0 || kind == SKIN_DOOR) continue;
    for (const ivec3& d : DIRS) {
      const ivec3 a = c + d;
      const Rooms::Room* room = rooms.inside(a);
      if (!room) continue;
      O.cell = a; O.dir = d;
      vec3 u, v; axes(d, u, v);
      const vec3 n(d), fc = vec3(c) + vec3(0.5f) + n * 0.5f;
      const ivec3 longAx = room->hi.x - room->lo.x >= room->hi.z - room->lo.z ? ivec3(1, 0, 0) : ivec3(0, 0, 1);   // (the room's long way)
      const size_t n0 = out.size();
      if (skinAt(a) == SKIN_DOOR) {   // ---- a doorway's frame (the face looks into a door, an air curtain): its jambs, lintel and
        // threshold plain, nothing reaching into the doorway; the threshold hazard-striped
        if (d.y == 1) O.paint(fc, u, v, n, LIFT, -0.5f, 0.5f, -0.5f, 0.5f, SP_HAZARD, 0, 32, 32, 0);
        else O.paint(fc, u, v, n, LIFT, -0.5f, 0.5f, -0.5f, 0.5f, SP_DARK, 0, 32, 32, 0);
        continue;
      }
      std::vector<std::pair<vec3, float>> creases;   // (where this face meets another, for the shade)
      auto edgeIf = [&](ivec3 h) { if (!air(a + h)) creases.push_back({glm::abs(vec3(h)), glm::dot(vec3(a) + vec3(0.5f) + vec3(h) * 0.5f, glm::abs(vec3(h)))}); };

      if (kind == SKIN_LAMP_ON || kind == SKIN_LAMP_OFF) {   // ---- a lamp set into the frame: a segment of the trough
        const vec3 al = glm::abs(glm::dot(vec3(longAx), u)) > 0.5f ? u : v, ac = al == u ? v : u;
        O.paint(fc, al, ac, n, 0.004f, -0.5f, 0.5f, -0.5f, 0.5f, SP_DARK, 0, 32, 32, 0);
        O.block(fc, al, ac, n, -0.5f, 0.5f, -0.21f, -0.15f, 0.004f, LIFT, SP_LIGHT, 0, 32, 2, 0, SP_LIGHT);   // (its lips)
        O.block(fc, al, ac, n, -0.5f, 0.5f, 0.15f, 0.21f, 0.004f, LIFT, SP_LIGHT, 0, 32, 2, 0, SP_LIGHT);
        if (kind == SKIN_LAMP_ON) O.rect(fc, al, ac, 0.44f, 0.12f, n, 0.012f, C_LIGHT, true);
        else O.paint(fc, al, ac, n, 0.012f, -0.44f, 0.44f, -0.12f, 0.12f, SP_LIGHT, 2, 30, 12, 4);   // (dark: its lens grey)
        for (const ivec3& h : DIRS) if (h != d && h != -d) edgeIf(h);
        O.crease(n0, creases);
        continue;
      }
      if (kind == SKIN_WINDOW) {   // ---- a window: a frame round its run (rails along its top and foot, stiles at its ends and a
        // mullion every second block between them), a hairline of light along the top rail's lower edge
        const int along = (int)std::floor(glm::dot(vec3(c), u));
        auto same = [&](vec3 h) { const ivec3 hh(h); return skinAt(c + hh) == SKIN_WINDOW && air(a + hh); };
        const bool prev = same(-u), next = same(u), below = same(-v), above = same(v);
        auto bar = [&](float u0, float u1, float v0, float v1, int force) { O.block(fc, u, v, n, u0, u1, v0, v1, 0.f, 0.05f, SP_DARK, 0, (u1 - u0) * 32, (v1 - v0) * 32, 0, SP_LIGHT, force); };
        const int ends = (prev ? 0 : 1) | (next ? 0 : 2);   // (a rail's end where the run ends: closed)
        const float sv0 = below ? -0.5f : -0.41f, sv1 = above ? 0.5f : 0.41f;   // (the stiles and mullions between the rails)
        if (!above) { bar(-0.5f, 0.5f, 0.41f, 0.5f, ends); O.rect(fc + v * 0.425f, u, v, 0.5f, 0.012f, n, 0.054f, C_AZURE, true); }
        if (!below) bar(-0.5f, 0.5f, -0.5f, -0.41f, ends);
        if (!prev) bar(-0.5f, -0.41f, sv0, sv1, 1);
        if (!next) bar(0.41f, 0.5f, sv0, sv1, 2);
        else if ((along & 1) == 1) bar(0.47f, 0.53f, sv0, sv1, 0);   // (a mullion every second block, on the joint)
        continue;
      }
      if (d.y == 1) {   // ---- a floor: the deck plan
        const vec3 acx = longAx.x ? vec3(0, 0, 1) : vec3(1, 0, 0), alx = vec3(longAx);   // (across the room; along it)
        const int ca = (int)std::floor(glm::dot(vec3(a), acx)), cl = (int)std::floor(glm::dot(vec3(a), alx));
        const float mid = (glm::dot(vec3(room->lo), acx) + glm::dot(vec3(room->hi), acx) + 1) * 0.5f;   // (the aisle's middle)
        const float fy = (float)a.y;
        auto P = [&](float w, float s, float lift) { return acx * w + alx * s + vec3(0, fy + lift, 0); };
        auto patch = [&](float w0, float w1, float s0, float s1, float lift, int pic) {   // (texels by where in its cell)
          const float tx0 = (w0 - ca) * 32, tx1 = (w1 - ca) * 32, ty0 = (s0 - cl) * 32, ty1 = (s1 - cl) * 32;
          O.quad(P(w0, s0, lift), P(w1, s0, lift), P(w1, s1, lift), P(w0, s1, lift), vec3(0, 1, 0), 0, false, pic, {tx0, ty0}, {tx1, ty0}, {tx1, ty1}, {tx0, ty1});
        };
        const int plateLR = (ca & 1) ? 1 : 0, plateTB = (cl & 1) ? 1 : 0;
        const int plate = plateTB ? (plateLR ? SP_PLATE_BR : SP_PLATE_BL) : (plateLR ? SP_PLATE_TR : SP_PLATE_TL);
        const float cuts[4] = {(float)ca, std::clamp(mid - 1.f, (float)ca, ca + 1.f), std::clamp(mid + 1.f, (float)ca, ca + 1.f), ca + 1.f};
        for (int i = 0; i < 3; i++) if (cuts[i + 1] > cuts[i] + 1e-4f) {
          const float m = (cuts[i] + cuts[i + 1]) * 0.5f;
          const bool inAisle = m > mid - 1.f && m < mid + 1.f;
          patch(cuts[i], cuts[i + 1], (float)cl, cl + 1.f, inAisle ? 0.006f : 0.012f, inAisle ? SP_TWILL : plate);
        }
        for (int s = 0; s < 2; s++) {   // the runners: amber on the aisle's left, azure on its right
          const float w = mid + (s ? 1.f : -1.f);
          if (w < ca || w >= ca + 1.f) continue;
          const float s0 = (float)cl, s1 = cl + 1.f;   // (whole, cell after cell, so the runner reads as one line)
          O.quad(P(w - 0.06f, s0, 0.018f), P(w + 0.06f, s0, 0.018f), P(w + 0.06f, s1, 0.018f), P(w - 0.06f, s1, 0.018f), vec3(0, 1, 0), s ? C_AZURE : C_AMBER, true);
        }
        for (const ivec3& h : FLAT4) if (skinAt(a + h) == SKIN_DOOR) {   // hazard edging at a door
          const vec3 hv(h), al2 = h.x ? vec3(0, 0, 1) : vec3(1, 0, 0);
          O.paint(fc + hv * 0.41f, al2, hv, n, 0.02f, -0.5f, 0.5f, -0.09f, 0.09f, SP_HAZARD, 0, 32, 32, 26);
        }
        for (const ivec3& h : FLAT4) edgeIf(h);
        O.crease(n0, creases);
        continue;
      }
      if (d.y == -1) {   // ---- a ceiling: plates three by two; the trough's channel between lamps
        const vec3 alx = vec3(longAx), acx = longAx.x ? vec3(0, 0, 1) : vec3(1, 0, 0);
        const int s = (int)std::floor(glm::dot(vec3(c), alx)), w = (int)std::floor(glm::dot(vec3(c), acx));
        const int col = ((s % 3) + 3) % 3, row = w & 1;
        static const int PIECE[2][3] = {{SP_CEIL_LA, SP_CEIL_MA, SP_CEIL_RA}, {SP_CEIL_LB, SP_CEIL_MB, SP_CEIL_RB}};
        const bool timber = kind == SKIN_WALL_WOOD;
        O.paint(fc, alx, acx, n, 0.02f, -0.5f, 0.5f, -0.5f, 0.5f, timber ? SP_TIMBER : PIECE[row][col], 0, 32, 0, 32);
        if (col == 0) {   // a beam across, over the walls' ribs: a heavy timber in a cabin, light steel elsewhere
          // (straddling the joint where the ceiling runs on over the room; else flush, its side closed; its ends closed where
          // the ceiling across stops: a lamp's trough, glass, the room's edge)
          auto ceilOn = [&](vec3 h) { const ivec3 hh(h); return wallKind(skinAt(c + hh)) && air(a + hh) && rooms.inside(a + hh) == room; };
          const bool straddle = ceilOn(-vec3(longAx));
          const float b0 = straddle ? -0.7f : -0.5f;
          auto open = [&](vec3 h) { const int kk = skinAt(a + ivec3(h)); return !ceilOn(h) && (kk == SKIN_AIR || kk == SKIN_DOOR); };   // (open past it: closed off)
          const int force = (open(-vec3(longAx)) ? 1 : 0) | (open(-acx) ? 4 : 0) | (open(acx) ? 8 : 0);
          if (timber) O.block(fc, alx, acx, n, b0, b0 + 0.45f, -0.5f, 0.5f, 0.02f, 0.3f, SP_BEAM, 2, 30, 0, 32, SP_BEAM, force);
          else O.block(fc, alx, acx, n, b0, b0 + 0.4f, -0.5f, 0.5f, 0.02f, 0.24f, SP_RIB, 0, 32, 0, 32, SP_LIGHT, force);
        }
        bool toward[2] = {false, false};
        for (int sg = 0; sg < 2; sg++) for (int k = 1; k <= 3; k++) {
          const int kk = skinAt(c + longAx * (sg ? k : -k));
          if (kk == SKIN_LAMP_ON || kk == SKIN_LAMP_OFF) { toward[sg] = true; break; }
          if (!wallKind(kk)) break;
        }
        if (toward[0] && toward[1]) {
          O.paint(fc, alx, acx, n, 0.024f, -0.5f, 0.5f, -0.21f, 0.21f, SP_DARK, 0, 32, 0, 13);
          O.block(fc, alx, acx, n, -0.5f, 0.5f, -0.21f, -0.15f, 0.024f, 0.045f, SP_LIGHT, 0, 32, 2, 0, SP_LIGHT);
          O.block(fc, alx, acx, n, -0.5f, 0.5f, 0.15f, 0.21f, 0.024f, 0.045f, SP_LIGHT, 0, 32, 2, 0, SP_LIGHT);
        }
        for (const ivec3& h : FLAT4) edgeIf(h);
        O.crease(n0, creases);
        continue;
      }
      // ---- a wall: its bands by height over the room's floor
      // a column of air's floor and height (cells of air under the cell, and the room's height there)
      auto column = [&](ivec3 aa, int& kk, int& hh) {
        kk = 0; while (kk < REACH && air(aa - ivec3(0, kk + 1, 0))) kk++;
        int uu = 0; while (uu < REACH && air(aa + ivec3(0, uu + 1, 0))) uu++;
        hh = kk + 1 + uu;
      };
      int k = 0, Hi = 0; column(a, k, Hi);
      int up = Hi - k - 1;
      const float H = (float)Hi;
      const bool wood = kind == SKIN_WALL_WOOD;
      // across: the run along the wall as you face it (left to right), its ends where the wall turns
      const vec3 right = glm::cross(-n, vec3(0, 1, 0));
      const bool flip = glm::dot(right, u) < 0;
      const ivec3 U(u), Y(0, 1, 0);
      auto alongOf = [&](ivec3 cc) { return (int)std::floor(glm::dot(vec3(cc), u)); };
      const int along = alongOf(c);
      auto runsOn = [&](ivec3 cc, ivec3 aa, ivec3 h) { return wallKind(skinAt(cc + h)) && air(aa + h) && rooms.inside(aa + h) == room; };
      const bool prevOn = runsOn(c, a, flip ? U : -U), nextOn = runsOn(c, a, flip ? -U : U);
      const int m3 = ((along % 3) + 3) % 3;
      int piece = flip ? 2 - m3 : m3;   // (the plates run between the ribs, which stand where along is a multiple of three)
      if (!nextOn) piece = 2; else if (!prevOn) piece = 0;
      // a rib stands on the joint at a face's low end (along u) where along is a multiple of three, between two plates of
      // the same wall: only where the wall runs on past that joint, all the way down to the floor (a post never hangs from
      // a lintel or stands at a wall's end), the room tall enough
      auto ribOn = [&](ivec3 cc, ivec3 aa) {
        if (!wallKind(skinAt(cc)) || !air(aa) || rooms.inside(aa) != room) return false;
        if (((alongOf(cc) % 3) + 3) % 3 != 0 || !runsOn(cc, aa, -U)) return false;
        int kk, hh; column(aa, kk, hh);
        if (hh < 2) return false;
        for (int j = 1; j <= kk; j++) if (!wallKind(skinAt(cc - Y * j)) || !runsOn(cc - Y * j, aa - Y * j, -U)) return false;   // (on down to the floor)
        return true;
      };
      const bool lowRib = ribOn(c, a), highRib = ribOn(c + U, a + U);
      // what the wall does past this face's end s (-1 its low end along u, +1 its high end): 0 runs on, 1 an inside corner
      // (something solid across the room's air; panelled if it's a frame), 2 an outside corner (the wall's end face looks into
      // the room; a partner if that face has the same bands and strips), 3 an opening in the wall's line (a window, glass,
      // something solid)
      struct End { int kind = 0; bool panelled = false, partner = false, partnerLow = false; };   // (partnerLow: its strips set by the floor alone: the foot's and the waist's)
      auto endOf = [&](int s) {
        const ivec3 h = U * s;
        const int kc = skinAt(c + h), ka = skinAt(a + h);
        End e;
        if (ka != SKIN_AIR) { e.kind = 1; e.panelled = wallKind(ka) || ka == SKIN_WINDOW; e.partner = e.partnerLow = wallKind(ka); return e; }
        if (wallKind(kc)) { e.kind = rooms.inside(a + h) == room ? 0 : 3; return e; }
        if (kc == SKIN_AIR) {
          int k2, h2; column(c + h, k2, h2);
          e.kind = 2; e.panelled = true; e.partnerLow = (c + h).y - k2 == a.y - k && h2 >= 3; e.partner = e.partnerLow && h2 == Hi;
          return e;
        }
        if (kc == SKIN_DOOR) { e.kind = 2; e.panelled = true; return e; }   // (a doorway beside: its jamb panelled plain)
        e.kind = 3; return e;
      };
      const End lowEnd = endOf(-1), highEnd = endOf(1);
      // where a layer lifted `lift` off the wall ends at end s: on to the face's edge; at an inside corner short of the
      // panels across it; at an outside corner on round to meet the end face's (its strips only with a partner)
      // (strip: 0 a band, 1 a strip set by the floor alone, 2 one set by the room's height too)
      auto endU = [&](const End& e, int s, float lift, int strip) {
        float x = 0.5f;
        if (e.kind == 1 && e.panelled) x -= lift;
        if (e.kind == 2 && (strip == 0 ? e.panelled : strip == 1 ? e.partnerLow : e.partner)) x += lift;
        return x * s;
      };
      auto tx = [&](float uu) { return flip ? (0.5f - uu) * 32.f : (uu + 0.5f) * 32.f; };
      auto hv = [&](float h) { return h - k - 0.5f; };   // (height over the floor -> the face's v)
      // a band from height b0 to b1, its picture's rows yb0 at b0 to yb1 at b1, cut to this face
      auto band = [&](float b0, float b1, int pic, float yb0, float yb1, float lift) {
        const float h0 = std::max(b0, (float)k), h1 = std::min(b1, (float)k + 1);
        if (h1 <= h0 + 1e-4f) return;
        auto row = [&](float h) { return yb0 + (yb1 - yb0) * (h - b0) / (b1 - b0); };
        const float u0 = endU(lowEnd, -1, lift, 0), u1 = endU(highEnd, 1, lift, 0);
        O.paint(fc, u, v, n, lift, u0, u1, hv(h0), hv(h1), pic, tx(u0), tx(u1), row(h0), row(h1));
      };
      // a lit strip at height h0..h0 + t, whole along this face: from its low end or the rib there to its high end or the
      // rib straddling it from the next face
      auto strip = [&](float h0, float t, float lift, u32 col, int byFloor) {
        if (h0 + t <= k || h0 >= k + 1) return;
        const float a0 = std::max(h0, (float)k), a1 = std::min(h0 + t, (float)k + 1);
        const float u0 = lowRib ? -0.5f + RIB_W * 0.5f : endU(lowEnd, -1, lift, byFloor ? 1 : 2), u1 = highRib ? 0.5f - RIB_W * 0.5f : endU(highEnd, 1, lift, byFloor ? 1 : 2);
        if (u1 <= u0 + 1e-3f) return;
        const vec3 o = fc + n * lift;
        O.quad(o + u * u0 + v * hv(a0), o + u * u1 + v * hv(a0), o + u * u1 + v * hv(a1), o + u * u0 + v * hv(a1), n, col, true);
      };
      static const int LOWM[3] = {SP_LOWER_L, SP_LOWER_M, SP_LOWER_R}, UP[3] = {SP_UPPER_L, SP_UPPER_M, SP_UPPER_R}, WOOD[3] = {SP_WOOD_L, SP_WOOD_M, SP_WOOD_R};
      static const int LOWW[3] = {SP_WLOW_L, SP_WLOW_M, SP_WLOW_R};
      const int* LOW = wood ? LOWW : LOWM;
      if (H >= 2.4f) {
        const float top = H - CHAMFER - 0.12f;   // (the upper band's top: under the edge strip and the trim)
        band(0.f, 0.5f, SP_SKIRT, 32, 16, LIFT * 0.6f);
        band(0.5f, 1.4f, LOW[piece], 32, 3.2f, LIFT);
        band(1.4f, 1.46f, SP_DARK, 2, 0, LIFT * 0.8f);
        // the upper plates: their foot and top a quarter block each as painted, the middle repeating half a block at a time
        const int pic = (wood ? WOOD : UP)[piece];
        const float b0 = 1.46f, b1 = top, cap = std::min(0.25f, (b1 - b0) * 0.5f);
        band(b0, b0 + cap, pic, 32, 32 - cap * 32, LIFT);
        for (float m = b0 + cap; m < b1 - cap - 1e-4f; m += 0.5f) band(m, std::min(m + 0.5f, b1 - cap), pic, 24, 24 - std::min(0.5f, b1 - cap - m) * 32, LIFT);
        band(b1 - cap, b1, pic, cap * 32, 0, LIFT);
        band(top, H - CHAMFER, SP_DARK, 6, 0, LIFT * 0.8f);
        strip(1.4f, STRIP_T, STRIP_L, room->first, 1);
        strip(top + 0.02f, STRIP_T, STRIP_L, room->second, 0);
        if (k == 0) strip(0.24f, 0.07f, FOOT_L, room->second, 1);   // (a bar along the wall's foot, over the fillet)
      } else {   // (a low space: one plate, no strips)
        band(0.f, H, LOW[piece], 32, 3.2f, LIFT);
      }
      if (lowRib) {   // the rib on the joint at the face's low end, its foot plate at the floor, a lit bar up its face
        const float u0 = -0.5f - RIB_W * 0.5f, u1 = u0 + RIB_W;
        const float r0 = std::max(FILLET, (float)k), r1 = std::min(H - CHAMFER, (float)k + 1);
        const int capTop = r1 >= k + 1 - 1e-4f && !ribOn(c + Y, a + Y) ? 8 : 0;   // (closed on top where the wall above doesn't carry it on)
        if (r1 > r0) O.block(fc, u, v, n, u0, u1, hv(r0), hv(r1), LIFT, LIFT + RIB_D, wood ? SP_POST : SP_RIB, 0, 32, (k + 1 - r0) * 32, (k + 1 - r1) * 32, wood ? SP_POST : SP_LIGHT, capTop);   // (in a wood frame: a timber post)
        const float g0 = std::max(1.55f, (float)k), g1 = std::min(H - CHAMFER - 0.25f, (float)k + 1);
        if (H >= 2.4f && g1 > g0 + 0.05f) O.rect(fc + u * ((u0 + u1) * 0.5f) + v * ((hv(g0) + hv(g1)) * 0.5f), u, v, 0.035f, (g1 - g0) * 0.5f, n, LIFT + RIB_D + 0.004f, room->first, true);
        if (k == 0) O.block(fc, u, v, n, u0 - 0.05f, u1 + 0.05f, hv(0.f), hv(0.16f), LIFT, LIFT + RIB_D + 0.06f, SP_DARK, 0, 16, 5, 0, SP_DARK);
      }
      // the fillet down to the floor and the chamfer up to the ceiling: mitred where the face round the corner has its own
      // (the end at the wall at the panels' lift, the end out on the floor or ceiling at its reach), squared off against a
      // window or a solid, and closed with a cap where it stands clear (a doorway, the end of a wall with no partner)
      auto slopeEnd = [&](const End& e, int s, float reach, bool byFloor, float& atWall, float& atFar) {
        const bool partner = byFloor ? e.partnerLow : e.partner;
        if (e.kind == 1) { if (e.partner) { atWall = 0.5f - LIFT; atFar = 0.5f - reach; } else atWall = atFar = e.panelled ? 0.5f - LIFT : 0.5f; }
        else if (e.kind == 2 && partner) { atWall = 0.5f + LIFT; atFar = 0.5f + reach; }
        else atWall = atFar = 0.5f;
        atWall *= s; atFar *= s;
        return (e.kind == 2 && !partner) || e.kind == 3;
      };
      auto slope = [&](float hWall, float hFar, float hCrease, float reach, bool byFloor, int pic, float t0, float t1, vec3 sn) {
        float a0, f0, a1, f1;
        const bool cap0 = slopeEnd(lowEnd, -1, reach, byFloor, a0, f0), cap1 = slopeEnd(highEnd, 1, reach, byFloor, a1, f1);
        const vec3 w = fc + v * hv(hWall) + n * LIFT, fl = fc + v * hv(hFar) + n * reach, cr = fc + v * hv(hCrease);
        O.quad(w + u * a0, w + u * a1, fl + u * f1, fl + u * f0, sn, 0, false, pic, {tx(a0), t0}, {tx(a1), t0}, {tx(f1), t1}, {tx(f0), t1});
        const float tc = (t0 + t1) * 0.5f;
        if (cap0) O.quad(cr + u * a0, w + u * a0, fl + u * a0, fl + u * a0, -u, 0, false, pic, {0, tc}, {0, t0}, {6, t1}, {6, t1});
        if (cap1) O.quad(cr + u * a1, w + u * a1, fl + u * a1, fl + u * a1, u, 0, false, pic, {0, tc}, {0, t0}, {6, t1}, {6, t1});
      };
      if (k == 0) slope(FILLET, 0.f, 0.f, FILLET, true, SP_DARK, 0, 9, glm::normalize(n + v));
      if (up == 0) slope(H - CHAMFER, H, H, CHAMFER, false, SP_DARK, 18, 0, glm::normalize(n - v));
      if (k == 0) edgeIf(ivec3(0, -1, 0));
      if (up == 0) edgeIf(ivec3(0, 1, 0));
      for (float sg : {-1.f, 1.f}) { const ivec3 h = ivec3(u * sg); if (!air(a + h) && !air(c + h)) edgeIf(h); }   // (an inner corner)
      O.crease(n0, creases);
    }
  }
}

} // namespace dq
