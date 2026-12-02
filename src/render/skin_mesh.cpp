// render/skin_mesh.cpp — the rooms' low-poly skin (see skin_mesh.h; docs/research/DIRECTION_NOTES.md B5). Per face of a skin
// cell that looks into a sealed room (a fill through the air from the face closes within SKIN_ROOM_SPAN and SKIN_ROOM_CELLS
// without meeting the unknown; the outside of a hull, open to the world, is left bare under its hull model):
//   wall     bands by height over the room's floor: the skirt (0..0.5), the lower plate (0.5..1.4: one plate along three
//            blocks, its ends capped where the wall turns), the waist strip, the upper plates (to under the ceiling's
//            chamfer: portrait pairs, their tops and feet kept whatever the room's height, the middle repeating; wood infill
//            in a cabin's frame), the edge strip, a dark trim, the chamfer up to the ceiling; a heavy light rib every
//            third block (its face slotted, a foot plate); the fillet down to the floor. The strips are thin and dashed,
//            the waist one the room's first colour, the edge one its second
//   floor    the deck plan along the room's long way: a twill aisle two wide, an amber runner on its left and an azure one
//            on its right (dashed), light plates two by two outside them (riveted in their corners), hazard edging where
//            a door is
//   ceiling  plates three blocks by two; between two lamps along the room's long way, the trough's channel
//   lamp     a lamp set into the frame (a ceiling's trough light, a ship's lamp): a segment of the trough, its diffuser
//            lit warm white or dark with the lamp
//   window   a frame round a run of windows (stiles only at its ends, a mullion every second block), a hairline of light
// Every face's corners are shaded by how near they are to where it meets another (the creases: 0.70 within a quarter
// block, blended open over 0.4). Pictures are read in their own texels (32 a block, y down the picture).
#include "render/skin_mesh.h"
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

namespace {

constexpr int REACH = 32;   // (how far down and up to look for a wall's floor and ceiling)
constexpr float LIFT = 0.03f, STRIP_T = 0.1f, RIB_W = 0.4f, RIB_D = 0.25f, FILLET = 0.2f, CHAMFER = 0.4f, DASH = 1.5f, DASH_ON = 1.2f;
const u32 C_AZURE = skinRGB(143, 214, 255), C_AMBER = skinRGB(255, 180, 92), C_GREEN = skinRGB(107, 255, 138), C_WHITE = skinRGB(226, 236, 246);
const u32 C_LIGHT = skinRGB(255, 226, 184), C_LAMP_OFF = skinRGB(74, 78, 84);
const ivec3 DIRS[6] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
const ivec3 FLAT4[4] = {{1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}};
inline bool wallKind(int k) { return k == SKIN_WALL || k == SKIN_WALL_WOOD; }

struct Out {
  std::vector<SkinQuad>& q;
  ivec3 cell{0};   // the air the face being dressed looks into
  // a quad, flat (pic < 0) or painted (its picture's texels at each corner); turned to face n
  void quad(vec3 a, vec3 b, vec3 c, vec3 d, vec3 n, u32 col, bool glow, int pic = -1, vec2 ta = {}, vec2 tb = {}, vec2 tc = {}, vec2 td = {}) {
    const vec3 P[4] = {a, b, c, d}; const vec2 T[4] = {ta, tb, tc, td};
    int o[4] = {0, 1, 2, 3};
    if (glm::dot(glm::cross(b - a, c - a), n) < 0) { o[1] = 3; o[3] = 1; }
    SkinQuad s;
    for (int k = 0; k < 4; k++) { s.p[k] = P[o[k]]; s.uv[k] = T[o[k]]; }
    s.rgba = col; s.glow = glow; s.cell = cell; s.pic = pic;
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
  void block(vec3 fc, vec3 u, vec3 v, vec3 n, float u0, float u1, float v0, float v1, float l0, float l1, int pic, float x0, float x1, float yv0, float yv1, int side) {
    paint(fc, u, v, n, l1, u0, u1, v0, v1, pic, x0, x1, yv0, yv1);
    const vec3 b = fc + n * l0, t = fc + n * l1;
    const float dl = std::min(32.f, (l1 - l0) * 32.f), dv = std::min(32.f, (v1 - v0) * 32.f), du = std::min(32.f, (u1 - u0) * 32.f);
    auto atEdge = [](float e) { return std::fabs(std::fabs(e) - 0.5f) < 1e-3f; };   // (a side lying on the face's edge is against the next cell: hidden)
    if (!atEdge(u0)) quad(b + u * u0 + v * v0, b + u * u0 + v * v1, t + u * u0 + v * v1, t + u * u0 + v * v0, -u, 0, false, side, {0, 0}, {0, dv}, {dl, dv}, {dl, 0});
    if (!atEdge(u1)) quad(b + u * u1 + v * v0, b + u * u1 + v * v1, t + u * u1 + v * v1, t + u * u1 + v * v0, u, 0, false, side, {0, 0}, {0, dv}, {dl, dv}, {dl, 0});
    if (!atEdge(v1)) quad(b + u * u0 + v * v1, b + u * u1 + v * v1, t + u * u1 + v * v1, t + u * u0 + v * v1, v, 0, false, side, {0, 0}, {du, 0}, {du, dl}, {0, dl});
    if (!atEdge(v0)) quad(b + u * u0 + v * v0, b + u * u1 + v * v0, t + u * u1 + v * v0, t + u * u0 + v * v0, -v, 0, false, side, {0, 0}, {du, 0}, {du, dl}, {0, dl});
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
        if (cells > SKIN_ROOM_CELLS || glm::any(glm::greaterThanEqual(R.hi - R.lo, ivec3(SKIN_ROOM_SPAN)))) { open = true; break; }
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
// the lit lengths of a dashed strip along [w0, w1] (on DASH_ON of every DASH, by where along the room it is)
template <class F> void dashes(float w0, float w1, F fn) {
  for (float p = std::floor(w0 / DASH) * DASH; p < w1; p += DASH) { const float a = std::max(w0, p), b = std::min(w1, p + DASH_ON); if (b > a + 1e-3f) fn(a, b); }
}

} // namespace

void buildSkin(const std::function<int(ivec3)>& skinAt, ivec3 lo, ivec3 hi, std::vector<SkinQuad>& out, const std::function<int(ivec3)>* tagAt) {
  Out O{out};
  Rooms rooms(skinAt, tagAt);
  auto air = [&](ivec3 c) { return skinAt(c) == SKIN_AIR; };
  for (int x = lo.x; x <= hi.x; x++) for (int y = lo.y; y <= hi.y; y++) for (int z = lo.z; z <= hi.z; z++) {
    const ivec3 c(x, y, z);
    const int kind = skinAt(c);
    if (kind <= 0 || kind == SKIN_DOOR) continue;
    for (const ivec3& d : DIRS) {
      const ivec3 a = c + d;
      const Rooms::Room* room = rooms.inside(a);
      if (!room) continue;
      O.cell = a;
      vec3 u, v; axes(d, u, v);
      const vec3 n(d), fc = vec3(c) + vec3(0.5f) + n * 0.5f;
      const ivec3 longAx = room->hi.x - room->lo.x >= room->hi.z - room->lo.z ? ivec3(1, 0, 0) : ivec3(0, 0, 1);   // (the room's long way)
      const size_t n0 = out.size();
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
      if (kind == SKIN_WINDOW) {   // ---- a window: a frame round its run, a mullion every second block, a hairline of light
        const int along = (int)std::floor(glm::dot(vec3(c), u));
        auto same = [&](vec3 h) { const ivec3 hh(h); return skinAt(c + hh) == SKIN_WINDOW && air(a + hh); };
        const bool prev = same(-u), next = same(u), below = same(-v), above = same(v);
        auto bar = [&](float u0, float u1, float v0, float v1) { O.block(fc, u, v, n, u0, u1, v0, v1, 0.f, 0.05f, SP_DARK, 0, (u1 - u0) * 32, (v1 - v0) * 32, 0, SP_LIGHT); };
        if (!above) { bar(-0.5f, 0.5f, 0.41f, 0.5f); O.rect(fc + v * 0.395f, u, v, 0.5f, 0.006f, n, 0.03f, C_AZURE, true); }
        if (!below) bar(-0.5f, 0.5f, -0.5f, -0.41f);
        if (!prev) bar(-0.5f, -0.41f, -0.5f, 0.5f);
        if (!next) bar(0.41f, 0.5f, -0.5f, 0.5f);
        else if ((along & 1) == 1) { bar(0.47f, 0.5f, -0.5f, 0.5f); bar(0.5f, 0.53f, -0.5f, 0.5f); }   // (a mullion every second block)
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
          dashes((float)cl, cl + 1.f, [&](float s0, float s1) {
            O.quad(P(w - 0.06f, s0, 0.018f), P(w + 0.06f, s0, 0.018f), P(w + 0.06f, s1, 0.018f), P(w - 0.06f, s1, 0.018f), vec3(0, 1, 0), s ? C_AZURE : C_AMBER, true);
          });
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
          const float b0 = air(a - longAx) ? -0.7f : -0.5f;   // (straddling the joint, unless a wall ends there)
          if (timber) O.block(fc, alx, acx, n, b0, b0 + 0.45f, -0.5f, 0.5f, 0.02f, 0.3f, SP_BEAM, 2, 30, 0, 32, SP_BEAM);
          else O.block(fc, alx, acx, n, b0, b0 + 0.4f, -0.5f, 0.5f, 0.02f, 0.24f, SP_RIB, 0, 32, 0, 32, SP_LIGHT);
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
      int k = 0; while (k < REACH && air(a - ivec3(0, k + 1, 0))) k++;            // (cells of air under this one: its height's floor)
      int up = 0; while (up < REACH && air(a + ivec3(0, up + 1, 0))) up++;
      const float H = (float)(k + 1 + up);
      const bool wood = kind == SKIN_WALL_WOOD;
      // across: the run along the wall as you face it (left to right), its ends where the wall turns
      const vec3 right = glm::cross(-n, vec3(0, 1, 0));
      const bool flip = glm::dot(right, u) < 0;
      const int along = (int)std::floor(glm::dot(vec3(c), u)), sRun = flip ? -along : along;
      auto continuing = [&](int side) { const ivec3 h = ivec3(u) * (flip ? -side : side); return wallKind(skinAt(c + h)) && air(a + h) && rooms.inside(a + h) == room; };
      const bool prevOn = continuing(-1), nextOn = continuing(1);
      const int m3 = ((along % 3) + 3) % 3;
      int piece = flip ? 2 - m3 : m3;   // (the plates run between the ribs, which stand where along is a multiple of three)
      (void)sRun;
      if (!nextOn) piece = 2; else if (!prevOn) piece = 0;
      auto tx = [&](float uu) { return flip ? (0.5f - uu) * 32.f : (uu + 0.5f) * 32.f; };
      auto hv = [&](float h) { return h - k - 0.5f; };   // (height over the floor -> the face's v)
      // a band from height b0 to b1, its picture's rows yb0 at b0 to yb1 at b1, cut to this face
      auto band = [&](float b0, float b1, int pic, float yb0, float yb1, float lift) {
        const float h0 = std::max(b0, (float)k), h1 = std::min(b1, (float)k + 1);
        if (h1 <= h0 + 1e-4f) return;
        auto row = [&](float h) { return yb0 + (yb1 - yb0) * (h - b0) / (b1 - b0); };
        O.paint(fc, u, v, n, lift, -0.5f, 0.5f, hv(h0), hv(h1), pic, tx(-0.5f), tx(0.5f), row(h0), row(h1));
      };
      // a dashed lit strip at height h0..h0 + STRIP_T, along this face (by where along the room it is)
      auto strip = [&](float h0, u32 col) {
        if (h0 + STRIP_T <= k || h0 >= k + 1) return;
        const float a0 = std::max(h0, (float)k), a1 = std::min(h0 + STRIP_T, (float)k + 1);
        const vec3 o = fc + n * (LIFT + 0.012f);
        dashes((float)along, along + 1.f, [&](float w0, float w1) {
          const float u0 = w0 - along - 0.5f, u1 = w1 - along - 0.5f;
          O.quad(o + u * u0 + v * hv(a0), o + u * u1 + v * hv(a0), o + u * u1 + v * hv(a1), o + u * u0 + v * hv(a1), n, col, true);
        });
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
        strip(1.4f, room->first);
        strip(top + 0.02f, room->second);
      } else {   // (a low space: one plate, no strips)
        band(0.f, H, LOW[piece], 32, 3.2f, LIFT);
      }
      // the rib, every third block, standing on the joint at the left end of its plate (its foot plate at the floor)
      const bool lowOn = flip ? nextOn : prevOn;   // (the wall carries on past its low end along u)
      if (m3 == 0 && H >= 2.f) {
        const float edge = -0.5f, sgn = 1.f;
        const float c0 = lowOn ? edge - sgn * RIB_W * 0.5f : edge, c1 = c0 + sgn * RIB_W;
        const float u0 = std::min(c0, c1), u1 = std::max(c0, c1);
        const float r0 = std::max(FILLET, (float)k), r1 = std::min(H - CHAMFER, (float)k + 1);
        if (r1 > r0) O.block(fc, u, v, n, u0, u1, hv(r0), hv(r1), LIFT, LIFT + RIB_D, wood ? SP_POST : SP_RIB, 0, 32, (k + 1 - r0) * 32, (k + 1 - r1) * 32, wood ? SP_POST : SP_LIGHT);   // (in a wood frame: a timber post)
        // a bold lit bar up its face, between the waist strip and the chamfer (the room's first colour)
        const float g0 = std::max(1.55f, (float)k), g1 = std::min(H - CHAMFER - 0.25f, (float)k + 1);
        if (H >= 2.4f && g1 > g0 + 0.05f) O.rect(fc + u * ((u0 + u1) * 0.5f) + v * ((hv(g0) + hv(g1)) * 0.5f), u, v, 0.035f, (g1 - g0) * 0.5f, n, LIFT + RIB_D + 0.004f, room->first, true);
        const float f0 = lowOn ? u0 - 0.05f : u0, f1 = u1 + 0.05f;   // (at a corner: not into the wall beside)
        if (k == 0) O.block(fc, u, v, n, f0, f1, hv(0.f), hv(0.16f), LIFT, LIFT + RIB_D + 0.06f, SP_DARK, 0, 16, 5, 0, SP_DARK);
      }
      if (k == 0) {   // the fillet down to the floor, a bold lit bar along the floor's edge above it (the room's second colour)
        const vec3 w0 = fc + v * hv(FILLET) + n * LIFT, f0 = fc + v * hv(0.f) + n * FILLET;
        O.quad(w0 - u * 0.5f, w0 + u * 0.5f, f0 + u * 0.5f, f0 - u * 0.5f, glm::normalize(n + v), 0, false, SP_DARK, {tx(-0.5f), 0}, {tx(0.5f), 0}, {tx(0.5f), 9}, {tx(-0.5f), 9});
        if (H >= 2.4f) dashes((float)along, along + 1.f, [&](float d0, float d1) {
          const float a0 = d0 - along - 0.5f, a1 = d1 - along - 0.5f;
          const vec3 o = fc + n * (LIFT + 0.01f);
          O.quad(o + u * a0 + v * hv(0.24f), o + u * a1 + v * hv(0.24f), o + u * a1 + v * hv(0.31f), o + u * a0 + v * hv(0.31f), n, room->second, true);
        });
      }
      if (up == 0) {   // the chamfer up to the ceiling
        const vec3 w0 = fc + v * hv(H - CHAMFER) + n * LIFT, c0 = fc + v * hv(H) + n * CHAMFER;
        O.quad(w0 - u * 0.5f, w0 + u * 0.5f, c0 + u * 0.5f, c0 - u * 0.5f, glm::normalize(n - v), 0, false, SP_DARK, {tx(-0.5f), 18}, {tx(0.5f), 18}, {tx(0.5f), 0}, {tx(-0.5f), 0});
      }
      if (k == 0) edgeIf(ivec3(0, -1, 0));
      if (up == 0) edgeIf(ivec3(0, 1, 0));
      for (float sg : {-1.f, 1.f}) { const ivec3 h = ivec3(u * sg); if (!air(a + h) && !air(c + h)) edgeIf(h); }   // (an inner corner)
      O.crease(n0, creases);
    }
  }
}

} // namespace dq
