// render/skin_mesh.cpp — the rooms' low-poly skin (see skin_mesh.h). Per face of a skin cell that looks into a sealed
// room (a fill through the air from the face closes within SKIN_ROOM_SPAN and SKIN_ROOM_CELLS without meeting the unknown;
// the outside of a hull, open to the world, is left bare under its hull model; a hall of any width up to the span is a
// room):
//   wall     a dark seam frame, a raised panel with four bevels (lit from above), a rib every third cell along the run,
//            the accent strip at waist height (one cell over the floor) and at the ceiling's edge, and chamfered fillets
//            where it meets the floor and the ceiling
//   floor    a carbon plate with bevels, a glowing runner along the foot of every wall beside it
//   ceiling  a panel with bevels; between two lamps along the room's long way, the trough's dark channel
//   lamp     a lamp set into the frame (a ceiling's trough light, a ship's lamp): a segment of the trough, its diffuser
//            lit warm white or dark with the lamp
// Every face's corners are shaded by how near they are to where it meets another (the creases: 0.70 within a quarter
// block, blended open over 0.4): the cheapest depth cue there is.
//   window   a frame round the glass, an azure hairline inside it (the glass is the block's own)
#include "render/skin_mesh.h"
#include <deque>
#include <unordered_map>

namespace dq {
namespace {

constexpr int REACH = 32;   // (how far down to look for a floor under a wall's face)
constexpr float SEAM = 0.002f, PLATE = 0.03f, STRIP = 0.05f, RIB = 0.09f, FILLET = 0.22f;

u32 rgb(int r, int g, int b) { return (u32)r | (u32)g << 8 | (u32)b << 16; }
const u32 C_SEAM = rgb(30, 34, 38), C_WALL = rgb(58, 64, 72), C_BEV_HI = rgb(78, 85, 94), C_BEV_LO = rgb(40, 45, 51);
const u32 C_RIB = rgb(86, 94, 103), C_RIB_SIDE = rgb(52, 58, 65), C_FILLET = rgb(50, 56, 63);
const u32 C_FLOOR_SEAM = rgb(22, 24, 28), C_FLOOR = rgb(40, 44, 50), C_FLOOR_BEV = rgb(31, 34, 39), C_CEIL = rgb(50, 55, 62);
const u32 C_LIGHT = rgb(255, 226, 184), C_LAMP_OFF = rgb(74, 78, 84), C_AZURE = rgb(47, 168, 255), C_AMBER = rgb(255, 138, 31), C_FRAME = rgb(43, 48, 54);

struct Out {
  std::vector<SkinQuad>& q;
  ivec3 cell{0};   // the air the face being dressed looks into
  // a rectangle round c, half widths hu along u and hv along v, lifted `lift` along n, its face toward n
  void rect(vec3 c, vec3 u, vec3 v, float hu, float hv, vec3 n, float lift, u32 col, bool glow = false) {
    const vec3 o = c + n * lift;
    quad(o - u * hu - v * hv, o + u * hu - v * hv, o + u * hu + v * hv, o - u * hu + v * hv, n, col, glow);
  }
  // the creases' shade over the quads from n0 on: each corner darker the nearer it is to where this face meets another
  // (planes: an axis and where along it; 0.70 within a quarter block, 0.85 within 0.45, open past that)
  void crease(size_t n0, const std::vector<std::pair<vec3, float>>& planes) {
    for (size_t i = n0; i < q.size(); i++) for (int k = 0; k < 4; k++) {
      u8 ao = 3;
      for (auto& [ax, off] : planes) {
        const float d = std::fabs(glm::dot(q[i].p[k], ax) - off);
        ao = std::min<u8>(ao, d < 0.25f ? 1 : d < 0.45f ? 2 : 3);
      }
      q[i].ao[k] = ao;
    }
  }
  void quad(vec3 a, vec3 b, vec3 c, vec3 d, vec3 n, u32 col, bool glow = false) {
    SkinQuad s;
    if (glm::dot(glm::cross(b - a, c - a), n) >= 0) { s.p[0] = a; s.p[1] = b; s.p[2] = c; s.p[3] = d; }
    else { s.p[0] = a; s.p[1] = d; s.p[2] = c; s.p[3] = b; }
    s.rgba = col; s.glow = glow; s.cell = cell;
    q.push_back(s);
  }
  // a raised panel: a seam frame at the face, the plate lifted, four bevels between (the upper one lighter)
  void panel(vec3 c, vec3 u, vec3 v, vec3 n, float in, u32 plate, u32 hi, u32 lo, u32 seam) {
    rect(c, u, v, 0.5f, 0.5f, n, SEAM, seam);
    rect(c, u, v, in, in, n, PLATE, plate);
    const vec3 b = c + n * SEAM, t = c + n * PLATE;
    auto bevel = [&](vec3 s, vec3 a, u32 col) {   // the edge toward s; a: along it
      quad(b + s * 0.48f - a * 0.48f, b + s * 0.48f + a * 0.48f, t + s * in + a * in, t + s * in - a * in, glm::normalize(n + s * 0.6f), col);
    };
    bevel(v, u, hi); bevel(-v, u, lo); bevel(u, v, lo); bevel(-u, v, hi);
  }
};

const ivec3 DIRS[6] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};

// the rooms: each cell of air belongs to the room a fill from it finds. A fill that meets the unknown, outgrows the span or
// the cells, or runs into air already found to be open is no room (and every cell it reached is open air too, so the next
// fill from beside it stops at once).
struct Rooms {
  struct Room { bool sealed = true; ivec3 lo{0}, hi{0}; };
  struct H { size_t operator()(const ivec3& c) const { return (size_t)((u64)(u32)c.x * 0x9E3779B97F4A7C15ull ^ (u64)(u32)c.y * 0xC2B2AE3D27D4EB4Full ^ (u64)(u32)c.z * 0x165667B19E3779F9ull); } };
  const std::function<int(ivec3)>& at;
  std::unordered_map<ivec3, int, H> of;
  std::vector<Room> rooms;
  explicit Rooms(const std::function<int(ivec3)>& a) : at(a) { of.reserve(4096); }
  const Room* fill(ivec3 s) {
    if (auto it = of.find(s); it != of.end()) return &rooms[(size_t)it->second];
    const int id = (int)rooms.size();
    rooms.push_back(Room{true, s, s});
    of.emplace(s, id);
    std::deque<ivec3> q{s};
    int cells = 1;
    bool open = false;
    while (!q.empty() && !open) {
      const ivec3 c = q.front(); q.pop_front();
      for (const ivec3& d : DIRS) {
        const ivec3 n = c + d;
        const int k = at(n);
        if (k == SKIN_VOID) { open = true; break; }
        if (k != SKIN_AIR) continue;
        if (auto it = of.find(n); it != of.end()) { if (it->second != id) { open = true; break; } continue; }   // (open air found before)
        of.emplace(n, id); q.push_back(n); cells++;
        Room& R = rooms[(size_t)id];
        R.lo = glm::min(R.lo, n); R.hi = glm::max(R.hi, n);
        if (cells > SKIN_ROOM_CELLS || glm::any(glm::greaterThanEqual(R.hi - R.lo, ivec3(SKIN_ROOM_SPAN)))) { open = true; break; }
      }
    }
    rooms[(size_t)id].sealed = !open;
    return &rooms[(size_t)id];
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

void buildSkin(const std::function<int(ivec3)>& skinAt, ivec3 lo, ivec3 hi, std::vector<SkinQuad>& out) {
  Out O{out};
  Rooms rooms(skinAt);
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
      const float midZ = (room->lo.z + room->hi.z + 1) * 0.5f;   // (the room's own middle: the same however much of it is looked at)
      const u32 accent = fc.z < midZ ? C_AZURE : C_AMBER;
      const ivec3 longAx = room->hi.x - room->lo.x >= room->hi.z - room->lo.z ? ivec3(1, 0, 0) : ivec3(0, 0, 1);   // (the room's long way)
      const size_t n0 = out.size();
      std::vector<std::pair<vec3, float>> creases;   // (where this face meets another, for the shade)
      auto edgeIf = [&](ivec3 h) { if (!air(a + h)) creases.push_back({glm::abs(vec3(h)), glm::dot(vec3(a) + vec3(0.5f) + vec3(h) * 0.5f, glm::abs(vec3(h)))}); };
      if (kind == SKIN_LAMP_ON || kind == SKIN_LAMP_OFF) {   // a lamp set into the frame: a segment of the trough, lit or dark
        const vec3 al = glm::abs(glm::dot(vec3(longAx), u)) > 0.5f ? u : v, ac = al == u ? v : u;
        O.rect(fc, u, v, 0.5f, 0.5f, n, SEAM, C_SEAM);
        O.rect(fc, al, ac, 0.5f, 0.21f, n, SEAM * 2, C_FRAME);
        O.rect(fc, al, ac, 0.44f, 0.13f, n, PLATE * 0.6f, kind == SKIN_LAMP_ON ? C_LIGHT : C_LAMP_OFF, kind == SKIN_LAMP_ON);
        for (float sgn : {-1.f, 1.f}) O.rect(fc + ac * (0.19f * sgn), al, ac, 0.5f, 0.03f, n, PLATE, C_RIB);   // (its lips)
        for (const ivec3& h : {ivec3(1, 0, 0), ivec3(-1, 0, 0), ivec3(0, 1, 0), ivec3(0, -1, 0), ivec3(0, 0, 1), ivec3(0, 0, -1)}) if (h != d && h != -d) edgeIf(h);
        O.crease(n0, creases);
        continue;
      }
      if (kind == SKIN_WINDOW) {   // a frame round the glass, a hairline of light inside it
        for (float s : {-1.f, 1.f}) {
          O.rect(fc + v * (0.455f * s), u, v, 0.5f, 0.045f, n, STRIP * 0.4f, C_FRAME);
          O.rect(fc + u * (0.455f * s), u, v, 0.045f, 0.41f, n, STRIP * 0.4f, C_FRAME);
          O.rect(fc + v * (0.405f * s), u, v, 0.41f, 0.006f, n, STRIP * 0.4f, C_AZURE, true);
        }
        continue;
      }
      if (d.y == 1) {   // a floor: a carbon plate, a runner along the foot of each wall beside it
        O.panel(fc, u, v, n, 0.46f, C_FLOOR, C_FLOOR_BEV, C_FLOOR_BEV, C_FLOOR_SEAM);
        for (const ivec3& h : {ivec3(1, 0, 0), ivec3(-1, 0, 0), ivec3(0, 0, 1), ivec3(0, 0, -1)})
          if (!air(a + h)) {
            const vec3 hv(h), along = h.x != 0 ? vec3(0, 0, 1) : vec3(1, 0, 0);
            O.rect(fc + hv * (0.5f - FILLET - 0.04f), along, hv, 0.5f, 0.022f, n, PLATE + 0.004f, accent, true);
          }
        for (const ivec3& h : {ivec3(1, 0, 0), ivec3(-1, 0, 0), ivec3(0, 0, 1), ivec3(0, 0, -1)}) edgeIf(h);
        O.crease(n0, creases);
        continue;
      }
      if (d.y == -1) {   // a ceiling: a panel; between lamps along the room's long way, the trough's dark channel runs on
        O.panel(fc, u, v, n, 0.44f, C_CEIL, C_BEV_LO, C_BEV_LO, C_SEAM);
        bool toward[2] = {false, false};
        for (int sgn = 0; sgn < 2; sgn++) for (int k = 1; k <= 3; k++) {
          const int kk = skinAt(c + longAx * (sgn ? k : -k));
          if (kk == SKIN_LAMP_ON || kk == SKIN_LAMP_OFF) { toward[sgn] = true; break; }
          if (kk != SKIN_WALL) break;
        }
        if (toward[0] && toward[1]) {
          const vec3 al = longAx.x ? u : v, ac = al == u ? v : u;
          O.rect(fc, al, ac, 0.5f, 0.21f, n, PLATE + 0.004f, C_FRAME);
          for (float sgn : {-1.f, 1.f}) O.rect(fc + ac * (0.19f * sgn), al, ac, 0.5f, 0.03f, n, PLATE + 0.008f, C_RIB);
        }
        for (const ivec3& h : {ivec3(1, 0, 0), ivec3(-1, 0, 0), ivec3(0, 0, 1), ivec3(0, 0, -1)}) edgeIf(h);
        O.crease(n0, creases);
        continue;
      }
      // a wall
      O.panel(fc, u, v, n, 0.43f, C_WALL, C_BEV_HI, C_BEV_LO, C_SEAM);
      int floorDist = 0; while (floorDist < REACH && air(a - ivec3(0, floorDist + 1, 0))) floorDist++;
      const bool onFloor = floorDist == 0, underCeiling = !air(a + ivec3(0, 1, 0));
      if (floorDist == 1) O.rect(fc + v * 0.1f, u, v, 0.5f, 0.035f, n, STRIP, accent, true);          // the waist strip
      if (underCeiling && floorDist >= 1) O.rect(fc + v * 0.36f, u, v, 0.5f, 0.022f, n, STRIP, accent, true);   // the ceiling's edge
      const int along = d.x != 0 ? z : x;
      if (along % 3 == 0) {   // a rib: its face and its two sides
        O.rect(fc, u, v, 0.06f, 0.5f, n, RIB, C_RIB);
        for (float s : {-1.f, 1.f}) {
          const vec3 e = fc + u * (0.06f * s);
          O.quad(e + n * PLATE - v * 0.5f, e + n * RIB - v * 0.5f, e + n * RIB + v * 0.5f, e + n * PLATE + v * 0.5f, u * s, C_RIB_SIDE);
        }
      }
      if (onFloor) {   // the fillet down to the floor
        const vec3 w0 = fc - v * 0.5f + v * FILLET + n * PLATE, f0 = fc - v * 0.5f + n * FILLET + v * PLATE;
        O.quad(w0 - u * 0.5f, w0 + u * 0.5f, f0 + u * 0.5f, f0 - u * 0.5f, glm::normalize(n + v), C_FILLET);
      }
      if (underCeiling) {   // and up to the ceiling
        const vec3 w0 = fc + v * 0.5f - v * FILLET + n * PLATE, c0 = fc + v * 0.5f + n * FILLET - v * PLATE;
        O.quad(w0 - u * 0.5f, w0 + u * 0.5f, c0 + u * 0.5f, c0 - u * 0.5f, glm::normalize(n - v), C_FILLET);
      }
      if (onFloor) edgeIf(ivec3(0, -1, 0));
      if (underCeiling) edgeIf(ivec3(0, 1, 0));
      for (float sgn : {-1.f, 1.f}) { const ivec3 h = ivec3(u * sgn); if (!air(a + h) && !air(c + h)) edgeIf(h); }   // (an inner corner)
      O.crease(n0, creases);
    }
  }
}

} // namespace dq
