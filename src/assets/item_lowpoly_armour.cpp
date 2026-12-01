// assets/item_lowpoly_armour.cpp — see item_lowpoly_armour.h. The armour pieces are the low-poly body's own worn shells
// (char_lowpoly.cpp lowPolyArmourShells) laid out as worn and turned to face you; the shield and mount armour are built
// here from planes (Planes: quads in model space, each one colour, lit by their own normals).
#include "assets/item_lowpoly_armour.h"
#include "assets/garment_paint.h"
#include "assets/suit_model.h"
#include "sim/clothing.h"
#include "assets/item_lowpoly.h"
#include "assets/char_lowpoly.h"
#include "assets/char_model.h"
#include "assets/shield3d.h"
#include "assets/skin.h"
#include "assets/tileset.h"
#include "assets/voxel_paint.h"
#include "core/registry.h"
#include "core/tool_parts.h"
#include "core/itemstack.h"
#include <cmath>
#include <algorithm>

namespace dq {
namespace {

const char* const SFX[4] = {"_helmet", "_chestplate", "_leggings", "_boots"};

// the slot of an armour piece (0 helmet .. 3 boots), -1: not a piece (a mob's head, a crown, skates keep their models)
int pieceSlot(const std::string& key) {
  if (startsWith(key, "pa:")) {
    const size_t c = key.find(':', 3);
    const ArmorPattern* P = armorPattern(key.substr(3, c == std::string::npos ? std::string::npos : c - 3));
    return P ? P->slot : -1;
  }
  const ItemDef* d = reg().item(key);
  // a space suit's piece (sim/suit.h): its helmet as a helmet, the suit itself as the chest piece, its boots as boots
  if (d && d->props.contains("suit") && d->props["suit"].is_object()) { const int s = d->props["suit"].value("slot", -1); return s == 0 ? 0 : s == 1 ? 1 : s == 2 ? 3 : -1; }
  if (d && startsWith(key, "unfinished_")) if (const ArmorPattern* P = armorPattern(key.substr(11))) return P->slot;   // (a piece off the anvil, not padded yet)
  if (!d || d->has("mobHead") || d->has("cape") || !d->props.contains("armor") || !d->props["armor"].is_object()) return -1;
  const int s = d->props["armor"].value("slot", -1);
  return s >= 0 && s <= 3 && endsWith(key, SFX[s]) ? s : -1;
}
bool isShield(const std::string& key) { const ItemDef* d = reg().item(key); return key == "shield" || (d && d->has("shield")); }
bool isMountArmour(const std::string& key) { const ItemDef* d = reg().item(key); return d && (d->props.contains("horseArmor") || d->props.contains("wolfArmor")); }

// ------------------------------------------------------------------ planes in one colour each
struct Planes {
  struct Q { vec3 p[4]; u32 col; u8 shade; };
  std::vector<Q> q;
  // a plane (a, b, c, d round its edge) facing `out`, in col; shade 3 full .. 0 dark
  void quad(vec3 a, vec3 b, vec3 c, vec3 d, u32 col, vec3 out, int shade = 3) {
    const vec3 n = glm::cross(b - a, c - a) + glm::cross(c - a, d - a);
    if (glm::dot(n, n) < 1e-12f) return;
    Q x; x.col = col & 0xFFFFFFu; x.shade = (u8)clampv(shade, 0, 3);
    if (glm::dot(n, out) < 0) { x.p[0] = a; x.p[1] = d; x.p[2] = c; x.p[3] = b; } else { x.p[0] = a; x.p[1] = b; x.p[2] = c; x.p[3] = d; }
    q.push_back(x);
  }
  void tri(vec3 a, vec3 b, vec3 c, u32 col, vec3 out, int shade = 3) { quad(a, b, c, c, col, out, shade); }
  // a box (lo..hi), its edges bevelled bev in, each face its colour times k (the top a little lighter, the bottom darker)
  void box(vec3 lo, vec3 hi, float bev, u32 col) {
    bev = std::min(bev, 0.45f * std::min({hi.x - lo.x, hi.y - lo.y, hi.z - lo.z}));
    const vec3 c = (lo + hi) * 0.5f, h = (hi - lo) * 0.5f;
    // a corner of the bevelled box: on the face along axis a (sign s), pulled in bev on the other two axes
    auto P = [&](int a, float s, float u, float v) {   // u, v: -1 / +1 along the other two axes
      vec3 p(0); const int b = (a + 1) % 3, e = (a + 2) % 3;
      p[a] = s * h[a]; p[b] = u * (h[b] - bev); p[e] = v * (h[e] - bev);
      return c + p;
    };
    for (int a = 0; a < 3; a++) for (float s : {-1.f, 1.f}) {
      vec3 n(0); n[a] = s;
      const float k = a == 1 ? (s > 0 ? 1.08f : 0.8f) : 1.f;
      quad(P(a, s, -1, -1), P(a, s, 1, -1), P(a, s, 1, 1), P(a, s, -1, 1), voxShade(col, k), n);
    }
    if (bev <= 0) return;
    // the twelve bevels, each between two faces, and the eight corners
    for (int a = 0; a < 3; a++) for (float s : {-1.f, 1.f}) for (float t : {-1.f, 1.f}) {
      const int b = (a + 1) % 3, e = (a + 2) % 3;   // the bevel along axis e between face (a, s) and face (b, t)
      vec3 p0(0), p1(0), q0(0), q1(0);
      p0[a] = s * h[a]; p0[b] = t * (h[b] - bev); p0[e] = -(h[e] - bev);
      p1 = p0; p1[e] = h[e] - bev;
      q0[a] = s * (h[a] - bev); q0[b] = t * h[b]; q0[e] = -(h[e] - bev);
      q1 = q0; q1[e] = h[e] - bev;
      vec3 n(0); n[a] = s; n[b] = t;
      quad(c + p0, c + p1, c + q1, c + q0, voxShade(col, 0.94f), n);
    }
    for (int k = 0; k < 8; k++) {
      const vec3 sg(k & 1 ? 1.f : -1.f, k & 2 ? 1.f : -1.f, k & 4 ? 1.f : -1.f);
      // (the corner's three bevel ends meet at points pulled in bev along two axes each)
      const vec3 px = c + vec3(sg.x * h.x, sg.y * (h.y - bev), sg.z * (h.z - bev)), py = c + vec3(sg.x * (h.x - bev), sg.y * h.y, sg.z * (h.z - bev)),
                 pz = c + vec3(sg.x * (h.x - bev), sg.y * (h.y - bev), sg.z * h.z);
      tri(px, py, pz, voxShade(col, 0.94f), sg);
    }
  }
  // into a model: model space as given (blocks), positions kept to `unit` blocks
  void finish(VoxelModel& out, float unit) const {
    out.data.verts.clear(); out.data.tex.reset();
    if (q.empty()) { out.size = ivec3(0); return; }
    vec3 lo(1e9f), hi(-1e9f);
    for (auto& x : q) for (auto& p : x.p) { lo = glm::min(lo, p); hi = glm::max(hi, p); }
    out.frame.voxel = unit; out.frame.origin = lo;
    out.size = ivec3(glm::ceil((hi - lo) / unit)) + 1;
    out.data.verts.reserve(q.size() * 4);
    for (auto& x : q) for (auto& p : x.p) {
      const vec3 g = (p - lo) / unit;
      VoxelVertex v;
      v.x = (u16)clampv((int)std::lround(g.x), 0, 65535); v.y = (u16)clampv((int)std::lround(g.y), 0, 65535); v.z = (u16)clampv((int)std::lround(g.z), 0, 65535);
      v.nao = (u8)(VOXEL_FACE_FLAT | x.shade << 3); v.pad = 0; v.rgba = x.col | 0xFF000000u;
      out.data.verts.push_back(v);
    }
  }
};

// ------------------------------------------------------------------ an armour piece standing on its own
// the worn pieces' pivots on the classic body (char_lowpoly.cpp buildArmourShells), model pixels
const vec3 PIVOT[CP_COUNT] = {{0, 24, 0}, {0, 12, 0}, {6, 22, 0}, {6, 18, 0}, {-6, 22, 0}, {-6, 18, 0}, {2, 12, 0}, {2, 6, 0}, {-2, 12, 0}, {-2, 6, 0}};
// how big each slot stands in its frame (its width or height, whichever is more): as the voxel models are
const float SPAN[4] = {0.7f, 0.92f, 0.86f, 0.78f};

// a chestplate's neck opening: the middle of the torso's top face taken out of its picture
void cutNeck(VoxelTexture& T) {
  const SkinPartDef& d = skinParts(false)[1];
  const auto R = skinRects(d.uv.x, d.uv.y, d.sz.x, d.sz.y, d.sz.z);
  const int K = ARMOUR_K;
  for (int ty = 1 * K; ty < 3 * K; ty++) for (int tx = 2 * K; tx < 6 * K; tx++) {
    const int x = R[2].x * K + tx, y = R[2].y * K + ty;
    if (x >= 0 && y >= 0 && x < T.w && y < T.h) T.px[((size_t)y * T.w + x) * 4 + 3] = 0;
  }
}

// the cracks one texel wide that looking at the voxel pieces from outside leaves (down a corner, between two plates)
// filled from either side: worn, the body shows through them; on its own a piece would be cut there
void fillCracks(VoxelTexture& T) {
  std::vector<u8> src = T.px;
  auto op = [&](int x, int y) { return x >= 0 && y >= 0 && x < T.w && y < T.h && src[((size_t)y * T.w + x) * 4 + 3] >= 128; };
  for (int y = 0; y < T.h; y++) for (int x = 0; x < T.w; x++) {
    if (op(x, y)) continue;
    int a = -1, b = -1;
    if (op(x - 1, y) && op(x + 1, y)) { a = y * T.w + x - 1; b = y * T.w + x + 1; }
    else if (op(x, y - 1) && op(x, y + 1)) { a = (y - 1) * T.w + x; b = (y + 1) * T.w + x; }
    if (a < 0) continue;
    u8* t = T.px.data() + ((size_t)y * T.w + x) * 4;
    for (int c = 0; c < 3; c++) t[c] = (u8)((src[(size_t)a * 4 + c] + src[(size_t)b * 4 + c]) / 2);
    t[3] = 255;
  }
}

// a pair of leggings' hem: their pictures leave the shin to the boots (a few stray texels, a dark band where the boots'
// tops would cover it); worn, the boots or the legs fill it in, but on its own that's a ragged edge. The legs' rows from the
// bottom up are left out while they're less covered than the legs' rows higher up, or far darker than the legs (a third
// of the way up at most)
void trimHem(VoxelTexture& T) {
  const int K = ARMOUR_K;
  auto lum = [](const u8* p) { return 0.3f * p[0] + 0.59f * p[1] + 0.11f * p[2]; };
  for (int leg : {4, 5}) {
    const SkinPartDef& d = skinParts(false)[leg];
    const auto R = skinRects(d.uv.x, d.uv.y, d.sz.x, d.sz.y, d.sz.z);
    const int rows = d.sz.y * K;
    auto at = [&](int f, int tx, int ty) -> u8* {
      const int x = R[f].x * K + tx, y = R[f].y * K + ty;
      return x >= 0 && y >= 0 && x < T.w && y < T.h ? T.px.data() + ((size_t)y * T.w + x) * 4 : nullptr;
    };
    // the legs' own shade: the middle of their covered texels
    std::vector<float> ls;
    for (int f : {0, 1, 4, 5}) for (int ty = 0; ty < rows; ty++) for (int tx = 0; tx < R[f].w * K; tx++) if (u8* p = at(f, tx, ty); p && p[3] >= 128) ls.push_back(lum(p));
    if (ls.size() < 8) continue;
    std::nth_element(ls.begin(), ls.begin() + ls.size() / 2, ls.end());
    const float mid = ls[ls.size() / 2];
    // (a row partly covered: against the legs' own rows higher up, so a mail of holes isn't cut away)
    auto cover = [&](int ty, float* mean) {
      int n = 0, on = 0; float sum = 0;
      for (int f : {0, 1, 4, 5}) for (int tx = 0; tx < R[f].w * K; tx++) if (u8* p = at(f, tx, ty)) { n++; if (p[3] >= 128) { on++; sum += lum(p); } }
      if (mean) *mean = on ? sum / on : 0.f;
      return n ? (float)on / n : 0.f;
    };
    std::vector<float> cv; for (int ty = 0; ty < rows * 2 / 3; ty++) cv.push_back(cover(ty, nullptr));
    std::nth_element(cv.begin(), cv.begin() + cv.size() / 2, cv.end());
    const float typical = cv[cv.size() / 2];
    for (int ty = rows - 1; ty >= rows / 3; ty--) {
      float mean = 0;
      const float c = cover(ty, &mean);
      const bool partly = c < typical * 0.85f, dark = c > 0 && mean < mid * 0.66f;
      if (!partly && !dark) break;   // (a whole row of its own shade: the hem from here up)
      for (int f : {0, 1, 4, 5}) for (int tx = 0; tx < R[f].w * K; tx++) if (u8* p = at(f, tx, ty)) p[3] = 0;
    }
  }
}

bool shellsToItem(const std::shared_ptr<VoxelTexture>& pic, int slot, bool sleeves, VoxelModel& out);

// clothes (sim/clothing.h) as items: the garment's own picture (assets/garment_paint.h garmentPicture) on the shells a piece
// of armour in that place would have: a shirt or a coat with its sleeves, trousers or a skirt, boots, a hat. Small things
// (gloves, a belt, a scarf, spectacles, socks) keep the plain item picture
int garmentShellSlot(const std::string& key) {
  const ItemDef* d = reg().item(key);
  switch (garmentItemSlot(d)) {
    case CL_SHIRT: case CL_COAT: return 1;
    case CL_LEGS: return 2;
    case CL_FEET: return 3;
    case CL_HEAD: return 0;
    default: return -1;
  }
}
bool buildGarment(const std::string& key, const std::string& cols, VoxelModel& out) {
  const int slot = garmentShellSlot(key);
  if (slot < 0) return false;
  const ItemDef* d = reg().item(key);
  Garment gm = makeGarment(d->props["garment"].value("cut", std::string()));
  for (size_t i = 0, at = 0; i < 3 && at + 6 <= cols.size(); i++, at += 7) gm.cols[i] = "#" + cols.substr(at, 6);   // ("rrggbb,rrggbb,rrggbb": its own colours)
  const SkinImage g = garmentPicture(gm);
  auto pic = std::make_shared<VoxelTexture>();
  pic->w = 64 * ARMOUR_K; pic->h = 64 * ARMOUR_K; pic->px.assign((size_t)pic->w * pic->h * 4, 0);
  for (int y = 0; y < pic->h; y++) for (int x = 0; x < pic->w; x++) std::copy(g.at(x / ARMOUR_K, y / ARMOUR_K), g.at(x / ARMOUR_K, y / ARMOUR_K) + 4, pic->px.data() + ((size_t)y * pic->w + x) * 4);
  return shellsToItem(pic, slot, true, out);
}

bool buildPiece(const std::string& wornKey, const std::string& dyeTrim, int slot, const TileSet& ts, VoxelModel& out) {
  std::vector<WornArmourGrid> grids;
  if (!wornArmourGrids(wornKey, dyeTrim, slot, false, ts, grids) || grids.empty()) return false;
  auto pic = armourPicture(grids, false);
  fillCracks(*pic);
  if (slot == 1) cutNeck(*pic);
  if (slot == 2) trimHem(*pic);
  return shellsToItem(pic, slot, false, out);
}

// a piece's shells from its picture, standing on their own as an item (sleeves: a chest piece keeps its forearms: a shirt)
bool shellsToItem(const std::shared_ptr<VoxelTexture>& pic, int slot, bool sleeves, VoxelModel& out) {
  LowPolyArmour L; lowPolyArmourShells(pic, slot, false, ARMOR_LOWPOLY, true, L);
  if (slot == 1 && !sleeves) { L.byPart.erase("armR_d"); L.byPart.erase("armL_d"); }   // (its shoulder guards, not its sleeves)
  // as worn, the body taken out of it, turned round to face you (+z, the front of an item)
  // (a pair of legs or boots a little apart, so they read as two: worn, they touch)
  const float spread = slot == 2 ? 0.5f : slot == 3 ? 1.25f : 0.f;
  struct V { vec3 p; const VoxelVertex* v; };
  std::vector<V> vs;
  for (auto& [part, m] : L.byPart) {
    int cp = -1; for (int i = 0; i < CP_COUNT; i++) if (part == charPartName(i)) cp = i;
    if (cp < 0) continue;
    const float dx = cp >= CP_LEGR_U ? (cp <= CP_LEGR_D ? spread : -spread) : 0.f;
    for (const VoxelVertex& v : m.md.verts) { const vec3 p = m.at(v) + PIVOT[cp] + vec3(dx, 0, 0); vs.push_back({vec3(-p.x, p.y, -p.z), &v}); }
  }
  if (vs.empty()) return false;
  vec3 lo(1e9f), hi(-1e9f);
  for (auto& x : vs) { lo = glm::min(lo, x.p); hi = glm::max(hi, x.p); }
  const vec3 ext = hi - lo;
  const float s = SPAN[slot] / std::max({ext.x, ext.y, 1e-3f});   // blocks a model pixel
  constexpr float G = 64;   // grid units a model pixel (the shells' own: every corner lies on it)
  out.frame.voxel = s / G; out.frame.origin = (lo - (lo + hi) * 0.5f) * s;
  out.size = ivec3(glm::ceil(ext * G)) + 1;
  out.depth = ext.z * 0.5f * s;
  out.data.verts.clear(); out.data.verts.reserve(vs.size()); out.data.tex = pic;
  for (auto& x : vs) {
    VoxelVertex v = *x.v;
    const vec3 g = (x.p - lo) * G;
    v.x = (u16)clampv((int)std::lround(g.x), 0, 65535); v.y = (u16)clampv((int)std::lround(g.y), 0, 65535); v.z = (u16)clampv((int)std::lround(g.z), 0, 65535);
    out.data.verts.push_back(v);
  }
  return true;
}

// ------------------------------------------------------------------ the shield
// The voxel shield's face (assets/shield3d.cpp, in its 32-voxel grid): 20 x 26, its corners cut 3; the boards bowed out
// 2.5 voxels at the middle; the iron rim 2 voxels round the edge, standing one proud of the boards front and back; the
// straps' loops behind it at x 10..12 and 20..22, y 11..22, their far side at z 8.
constexpr float X0 = 6, X1 = 26, Y0 = 3, Y1 = 29, CUT = 3, RIM = 2;
float zFront(float x) { const float u = (x - 16) / 10; return 18 + 2.5f * (1 - u * u); }   // the boards' front
float zBack(float x) { return zFront(x) - 2; }
vec3 M(float x, float y, float z) { return vec3(x, y, z) / 32.f - vec3(0.5f); }
u32 rgbk(float r, float g, float b, float k) { return voxRGBA((int)(r * k), (int)(g * k), (int)(b * k)); }

// the outline (counter-clockwise from the front), the long edges cut where the planks meet so the rim follows the bow
std::vector<vec2> outline() {
  return {{X0 + CUT, Y0}, {12, Y0}, {16, Y0}, {20, Y0}, {X1 - CUT, Y0}, {X1, Y0 + CUT}, {X1, Y1 - CUT}, {X1 - CUT, Y1}, {20, Y1}, {16, Y1}, {12, Y1},
          {X0 + CUT, Y1}, {X0, Y1 - CUT}, {X0, Y0 + CUT}};
}
// the outline taken in by w (each corner along its bisector: a convex outline stays parallel to itself)
std::vector<vec2> inset(const std::vector<vec2>& P, float w) {
  std::vector<vec2> out(P.size());
  const size_t n = P.size();
  for (size_t i = 0; i < n; i++) {
    const vec2 a = P[(i + n - 1) % n], b = P[i], c = P[(i + 1) % n];
    const vec2 d1 = glm::normalize(b - a), d2 = glm::normalize(c - b);
    const vec2 n1(-d1.y, d1.x), n2(-d2.y, d2.x);   // (inward: left of the way round)
    out[i] = b + w * (n1 + n2) / (1 + glm::dot(n1, n2));
  }
  return out;
}
// the inner outline's bottom and top at x (where the planks end)
vec2 spanAt(const std::vector<vec2>& in, float x) {
  float lo = 1e9f, hi = -1e9f;
  for (size_t i = 0; i < in.size(); i++) {
    const vec2 a = in[i], b = in[(i + 1) % in.size()];
    if ((x < std::min(a.x, b.x) - 1e-4f) || (x > std::max(a.x, b.x) + 1e-4f)) continue;
    if (std::fabs(b.x - a.x) < 1e-4f) { lo = std::min({lo, a.y, b.y}); hi = std::max({hi, a.y, b.y}); continue; }
    const float y = a.y + (b.y - a.y) * (x - a.x) / (b.x - a.x);
    lo = std::min(lo, y); hi = std::max(hi, y);
  }
  return vec2(lo, hi);
}

bool buildShield(VoxelModel& out) {
  Planes S;
  const float plank[4][3] = {{132, 80, 48}, {120, 72, 43}, {138, 86, 52}, {114, 68, 40}};
  const float IR = 206, IG = 210, IB = 216;   // the rim's iron
  const std::vector<vec2> O = outline(), I = inset(O, RIM), B = inset(O, 0.7f), Mid = inset(O, 1.f);
  // ---- the boards: four upright planks, their long front edges bevelled so each seam is a groove
  const float SEAM = 0.45f;
  std::vector<float> cuts;   // where a plank's face bends: its edges, the outline's corners under it
  for (auto& p : I) cuts.push_back(p.x);
  for (int k = 0; k < 4; k++) {
    const float xa = 8 + 4.f * k, xb = xa + 4;
    const float ea = k ? xa + SEAM : xa, eb = k < 3 ? xb - SEAM : xb;   // (its face; the bevels outside it)
    std::vector<float> xs{ea, eb};
    for (float c : cuts) if (c > ea + 1e-3f && c < eb - 1e-3f) xs.push_back(c);
    std::sort(xs.begin(), xs.end());
    const float grain = 0.96f + 0.05f * (k & 1);
    const u32 face = rgbk(plank[k][0], plank[k][1], plank[k][2], grain), bevel = rgbk(plank[k][0], plank[k][1], plank[k][2], 0.66f), back = rgbk(plank[k][0], plank[k][1], plank[k][2], 0.6f);
    for (size_t i = 0; i + 1 < xs.size(); i++) {
      const float u0 = xs[i], u1 = xs[i + 1];
      const vec2 s0 = spanAt(I, u0), s1 = spanAt(I, u1);
      S.quad(M(u0, s0.x, zFront(u0)), M(u1, s1.x, zFront(u1)), M(u1, s1.y, zFront(u1)), M(u0, s0.y, zFront(u0)), face, vec3(0, 0, 1));
      S.quad(M(u0, s0.x, zBack(u0)), M(u1, s1.x, zBack(u1)), M(u1, s1.y, zBack(u1)), M(u0, s0.y, zBack(u0)), back, vec3(0, 0, -1), 2);
    }
    // the seams' bevels: from the face down into the groove between two planks
    auto bev = [&](float xe, float xg) {
      const vec2 se = spanAt(I, xe), sg = spanAt(I, xg);
      S.quad(M(xe, se.x, zFront(xe)), M(xg, sg.x, zFront(xg) - SEAM), M(xg, sg.y, zFront(xg) - SEAM), M(xe, se.y, zFront(xe)), bevel, vec3(xg > xe ? 1.f : -1.f, 0, 1.2f));
    };
    if (k) bev(ea, xa);
    if (k < 3) bev(eb, xb);
    if (k < 3) {   // (and the boards' back where two planks meet: they're one surface behind)
      const vec2 a = spanAt(I, eb), b = spanAt(I, xb);
      S.quad(M(eb, a.x, zBack(eb)), M(xb, b.x, zBack(xb)), M(xb, b.y, zBack(xb)), M(eb, a.y, zBack(eb)), back, vec3(0, 0, -1), 2);
    }
    if (k) {
      const vec2 a = spanAt(I, xa), b = spanAt(I, ea);
      S.quad(M(xa, a.x, zBack(xa)), M(ea, b.x, zBack(ea)), M(ea, b.y, zBack(ea)), M(xa, a.y, zBack(xa)), back, vec3(0, 0, -1), 2);
    }
  }
  // ---- the rim: round the outline, one voxel proud of the boards front and back, its outer edges bevelled
  const size_t n = O.size();
  const u32 rimF = rgbk(IR, IG, IB, 1.04f), rimB = rgbk(IR, IG, IB, 0.94f), rimS = rgbk(IR, IG, IB, 0.88f), rimK = rgbk(IR, IG, IB, 0.72f);
  for (size_t i = 0; i < n; i++) {
    const size_t j = (i + 1) % n;
    const vec2 o0 = O[i], o1 = O[j], b0 = B[i], b1 = B[j], i0 = I[i], i1 = I[j];
    const vec2 dir = glm::normalize(o1 - o0);
    const vec3 outN(dir.y, -dir.x, 0);   // (outward: right of the way round)
    const float zo0 = zFront(o0.x) + 1, zo1 = zFront(o1.x) + 1, zb0 = zFront(b0.x) + 1, zb1 = zFront(b1.x) + 1, zi0 = zFront(i0.x) + 1, zi1 = zFront(i1.x) + 1;
    const float ko0 = zBack(o0.x) - 1, ko1 = zBack(o1.x) - 1, kb0 = zBack(b0.x) - 1, kb1 = zBack(b1.x) - 1, ki0 = zBack(i0.x) - 1, ki1 = zBack(i1.x) - 1;
    const float bv = 0.7f;
    // front band, its bevel, the outer side, the back bevel, the back band
    S.quad(M(i0.x, i0.y, zi0), M(i1.x, i1.y, zi1), M(b1.x, b1.y, zb1), M(b0.x, b0.y, zb0), rimF, vec3(0, 0, 1));
    S.quad(M(b0.x, b0.y, zb0), M(b1.x, b1.y, zb1), M(o1.x, o1.y, zo1 - bv), M(o0.x, o0.y, zo0 - bv), rimB, outN + vec3(0, 0, 1));
    S.quad(M(o0.x, o0.y, zo0 - bv), M(o1.x, o1.y, zo1 - bv), M(o1.x, o1.y, ko1 + bv), M(o0.x, o0.y, ko0 + bv), rimS, outN, 2);
    S.quad(M(o0.x, o0.y, ko0 + bv), M(o1.x, o1.y, ko1 + bv), M(b1.x, b1.y, kb1), M(b0.x, b0.y, kb0), rimK, outN - vec3(0, 0, 1), 2);
    S.quad(M(b0.x, b0.y, kb0), M(b1.x, b1.y, kb1), M(i1.x, i1.y, ki1), M(i0.x, i0.y, ki0), rimK, vec3(0, 0, -1), 2);
    // its inner lips: up from the boards' face to the rim, and from the rim's back to the boards' back
    S.quad(M(i0.x, i0.y, zi0 - 1), M(i1.x, i1.y, zi1 - 1), M(i1.x, i1.y, zi1), M(i0.x, i0.y, zi0), rimS, -outN, 2);
    S.quad(M(i0.x, i0.y, ki0 + 1), M(i1.x, i1.y, ki1 + 1), M(i1.x, i1.y, ki1), M(i0.x, i0.y, ki0), rimK, -outN, 1);
  }
  // ---- rivets on the rim: at each corner and where the planks meet, along the sides between
  auto rivet = [&](vec2 c) {
    const float r = 0.62f, h = 0.55f, z = zFront(c.x) + 1;
    const vec3 top = M(c.x, c.y, z + h);
    const vec3 q[4] = {M(c.x - r, c.y - r, z), M(c.x + r, c.y - r, z), M(c.x + r, c.y + r, z), M(c.x - r, c.y + r, z)};
    for (int k = 0; k < 4; k++) {
      const vec3 a = q[k], b = q[(k + 1) & 3], m = (a + b) * 0.5f;
      S.tri(a, b, top, rgbk(118, 120, 126, k == 1 || k == 2 ? 1.f : 0.85f), vec3(m.x - top.x, m.y - top.y, 0.02f) + vec3(0, 0, 0.5f));
    }
  };
  for (const vec2& p : Mid) rivet(p);
  for (float y : {10.f, 16.f, 22.f}) { rivet(vec2(X0 + 1, y)); rivet(vec2(X1 - 1, y)); }
  // ---- the boss: an iron dome in the middle, an eight-sided flange under it
  {
    const vec2 c(16, 16);
    const float zf = zFront(16) - 0.3f;
    const float rad[4] = {4.4f, 4.4f, 3.1f, 1.5f}, rise[4] = {0, 0.75f, 1.9f, 2.7f};
    auto ring = [&](int k, int a) { const float t = (a + 0.5f) * PI / 4; return M(c.x + rad[k] * std::cos(t), c.y + rad[k] * std::sin(t), zf + rise[k]); };
    for (int k = 0; k < 3; k++) for (int a = 0; a < 8; a++) {
      const float t = (a + 1.f) * PI / 4;
      const vec3 out = vec3(std::cos(t), std::sin(t), 0) * (k == 0 ? 1.f : k == 1 ? 0.8f : 0.5f) + vec3(0, 0, k == 0 ? 0.2f : 1.f);
      S.quad(ring(k, a), ring(k, (a + 1) & 7), ring(k + 1, (a + 1) & 7), ring(k + 1, a), rgbk(IR, IG, IB, k == 0 ? 0.86f : k == 1 ? 1.f : 1.08f), out);
    }
    const vec3 top = M(c.x, c.y, zf + 3.0f);
    for (int a = 0; a < 8; a++) S.tri(ring(3, a), ring(3, (a + 1) & 7), top, rgbk(IR, IG, IB, 1.12f), vec3(0, 0, 1));
  }
  // ---- two leather straps behind, each a loop the forearm goes through, an iron buckle on one side
  for (float sx : {10.f, 20.f}) {
    const float x0 = sx, x1 = sx + 2, zb = std::min(zBack(x0), zBack(x1)) + 0.2f;
    const u32 leather = rgbk(150, 98, 56, 1.f), dark = rgbk(142, 92, 52, 1.f);
    S.box(M(x0, 11, 8), M(x1, 12, zb), 0, leather);
    S.box(M(x0, 21, 8), M(x1, 22, zb), 0, leather);
    S.box(M(x0, 11, 8), M(x1, 22, 9), 0, dark);
    S.box(M(x0 - 0.25f, 20.7f, 9.6f), M(x1 + 0.25f, 22.3f, 11.2f), 0.3f / 32, rgbk(170, 172, 176, 1.f));
  }
  S.finish(out, 1.f / 2048);
  out.depth = 0.2f;   // (as the voxel shield: how far it stands off a frame, the ground)
  return !out.data.verts.empty();
}

// ------------------------------------------------------------------ horse and wolf armour
// Plates that arch over the animal as worn: a profile (an arch over the top, its edges hanging down as a skirt) swept along
// the body, the neck, the head; hollow, their insides darker; in the colours of the item's picture (its main colour, the
// trim on the bands and edges). Laid out as the voxel models are (assets/item_parts.cpp "barding", "wolf_armor"): the
// head toward -x, the back up.
struct Arch { float A = 1.95f; int n = 6; float skirt = 0; float flare = 0.1f; };
// the profile (s across, t up) of an arch of radius 1 over the top, from -A to +A radians, and a skirt hanging below its ends
std::vector<vec2> archProfile(const Arch& a) {
  std::vector<vec2> p;
  if (a.skirt > 0) p.push_back(vec2(-std::sin(a.A) - a.flare, std::cos(a.A) - a.skirt));
  for (int i = 0; i <= a.n; i++) { const float th = -a.A + 2 * a.A * i / a.n; p.push_back(vec2(std::sin(th), std::cos(th))); }
  if (a.skirt > 0) p.push_back(vec2(std::sin(a.A) + a.flare, std::cos(a.A) - a.skirt));
  return p;
}
// the profile swept from a to b (its top toward up), scaled r0 at a and r1 at b, thick deep: outside, inside, the ends
// and the long edges
void sweep(Planes& S, const std::vector<vec2>& prof, vec3 a, vec3 b, vec3 up, float r0, float r1, float thick, u32 col) {
  const vec3 dir = glm::normalize(b - a);
  up = glm::normalize(up - dir * glm::dot(up, dir));
  const vec3 w = glm::cross(dir, up);
  const size_t n = prof.size();
  std::vector<vec2> nrm(n);   // (each point's outward normal in the profile: left of the way along it)
  for (size_t i = 0; i < n; i++) {
    const vec2 d0 = glm::normalize(prof[std::min(i + 1, n - 1)] - prof[i > 0 ? i - 1 : 0]);
    nrm[i] = vec2(-d0.y, d0.x);
  }
  auto P = [&](size_t i, int end, bool inner) {
    const float r = end ? r1 : r0;
    const vec2 q = prof[i] * r - (inner ? nrm[i] * thick : vec2(0));
    return (end ? b : a) + w * q.x + up * q.y;
  };
  const u32 in = voxShade(col, 0.62f), edge = voxShade(col, 0.85f);
  for (size_t i = 0; i + 1 < n; i++) {
    const vec2 m = (nrm[i] + nrm[i + 1]) * 0.5f;
    const vec3 out = w * m.x + up * m.y;
    S.quad(P(i, 0, false), P(i + 1, 0, false), P(i + 1, 1, false), P(i, 1, false), col, out);
    S.quad(P(i, 0, true), P(i + 1, 0, true), P(i + 1, 1, true), P(i, 1, true), in, -out, 1);
    S.quad(P(i, 0, false), P(i + 1, 0, false), P(i + 1, 0, true), P(i, 0, true), edge, -dir, 2);
    S.quad(P(i, 1, false), P(i + 1, 1, false), P(i + 1, 1, true), P(i, 1, true), edge, dir, 2);
  }
  for (size_t i : {(size_t)0, n - 1}) {
    const vec2 d = i ? prof[n - 1] - prof[n - 2] : prof[0] - prof[1];
    S.quad(P(i, 0, false), P(i, 1, false), P(i, 1, true), P(i, 0, true), edge, w * d.x + up * d.y, 2);
  }
}

bool buildMount(const std::string& key, const TileSet& ts, VoxelModel& out) {
  const ItemDef* d = reg().item(key);
  if (!d) return false;
  auto it = ts.index.find(d->icon);
  const SpriteInfo I = SpriteInfo::of(ts, it == ts.index.end() ? -1 : it->second);
  // its colours: the picture's main one, and a trim (the most saturated that differs from it; else the main one darker)
  const SpritePx* mp = I.empty() ? nullptr : I.common([](const SpritePx& p) { return p.lum > 30 && p.lum < 235; });
  if (!mp && !I.empty()) mp = I.common();
  const u32 main = mp ? voxRGBA(mp->r, mp->g, mp->b) : voxRGBA(170, 172, 178);
  const SpritePx* tp = mp ? I.best([](const SpritePx& p) { return p.sat * 255; }, [&](const SpritePx& p) { return std::abs(p.r - mp->r) + std::abs(p.g - mp->g) + std::abs(p.b - mp->b) > 80 && p.lum > 40; }) : nullptr;
  const u32 trim = tp ? voxRGBA(tp->r, tp->g, tp->b) : voxShade(main, 0.72f);
  Planes S;
  const vec3 Y(0, 1, 0);
  if (d->props.contains("horseArmor")) {   // the body's plate and its skirt, the crupper, a girth band, the neck's plate, the chanfron
    Arch body; body.A = 2.05f; body.n = 7; body.skirt = 0.5f; body.flare = 0.12f;
    sweep(S, archProfile(body), vec3(-0.3f, -0.06f, 0), vec3(0.34f, -0.06f, 0), Y, 0.19f, 0.2f, 0.03f, main);
    Arch rump; rump.A = 1.9f; rump.n = 6;
    sweep(S, archProfile(rump), vec3(0.34f, -0.06f, 0), vec3(0.47f, -0.13f, 0), Y + vec3(0.3f, 0, 0), 0.2f, 0.13f, 0.03f, voxShade(main, 0.94f));
    Arch band; band.A = 2.2f; band.n = 7;
    sweep(S, archProfile(band), vec3(0.0f, -0.06f, 0), vec3(0.07f, -0.06f, 0), Y, 0.218f, 0.218f, 0.035f, trim);
    Arch neck; neck.A = 1.75f; neck.n = 5;
    sweep(S, archProfile(neck), vec3(-0.24f, 0.04f, 0), vec3(-0.34f, 0.27f, 0), vec3(0.9f, 0.4f, 0), 0.12f, 0.09f, 0.025f, voxShade(main, 0.96f));
    // (the chanfron down the face from the poll, where the neck's plate ends, to the nose)
    Arch face; face.A = 1.45f; face.n = 4;
    sweep(S, archProfile(face), vec3(-0.31f, 0.27f, 0), vec3(-0.5f, 0.18f, 0), vec3(-0.43f, 0.9f, 0), 0.095f, 0.07f, 0.02f, voxShade(main, 1.05f));
    sweep(S, archProfile(Arch{0.3f, 2, 0, 0}), vec3(-0.31f, 0.275f, 0), vec3(-0.49f, 0.19f, 0), vec3(-0.43f, 0.9f, 0), 0.108f, 0.08f, 0.015f, trim);   // (its ridge)
    out.depth = 0.24f;
  } else {   // a coat over the back, a strap round it, a cap over the head, a short guard down the tail
    Arch coat; coat.A = 2.0f; coat.n = 7; coat.skirt = 0.3f; coat.flare = 0.08f;
    sweep(S, archProfile(coat), vec3(-0.26f, -0.05f, 0), vec3(0.22f, -0.05f, 0), Y, 0.15f, 0.14f, 0.025f, main);
    Arch band; band.A = 2.25f; band.n = 7;
    sweep(S, archProfile(band), vec3(-0.04f, -0.05f, 0), vec3(0.04f, -0.05f, 0), Y, 0.168f, 0.166f, 0.03f, trim);
    Arch cap; cap.A = 1.7f; cap.n = 5;
    sweep(S, archProfile(cap), vec3(-0.22f, 0.08f, 0), vec3(-0.44f, 0.05f, 0), Y, 0.1f, 0.08f, 0.022f, voxShade(main, 1.04f));
    Arch tail; tail.A = 2.2f; tail.n = 5;
    sweep(S, archProfile(tail), vec3(0.22f, 0.0f, 0), vec3(0.42f, 0.07f, 0), Y, 0.05f, 0.032f, 0.015f, voxShade(main, 0.92f));
    out.depth = 0.17f;
  }
  S.finish(out, 1.f / 2048);
  return !out.data.verts.empty();
}
} // namespace

bool lowPolyArmourItem(const std::string& key) {
  if (key.empty() || startsWith(key, "lpa:")) return false;
  return pieceSlot(key) >= 0 || isShield(key) || isMountArmour(key) || garmentShellSlot(key) >= 0;
}

std::string lowPolyArmourItemKey(const std::string& key) {
  return itemModelLook() == 1 && lowPolyArmourItem(key) ? "lpa:" + key : key;
}

std::string lowPolyArmourStackKey(const ItemStack& s) {
  if (itemModelLook() != 1 || s.empty()) return "";
  if (garmentShellSlot(s.id) >= 0) {   // clothes in colours of their own: "lpa:<key>#rrggbb,rrggbb,rrggbb"
    if (!s.tag.is_object() || !s.tag.contains("cols")) return "";
    const Garment g = garmentOfStack(s);
    std::string c;
    for (auto& x : g.cols) c += (c.empty() ? "" : ",") + (x.size() == 7 ? x.substr(1) : std::string("808080"));
    return "lpa:" + s.id + "#" + c;
  }
  const std::string worn = partArmorWornLook(s);
  if (pieceSlot(worn) < 0) return "";
  const std::string dye = armourWornDye(s);
  return dye.empty() ? "" : "lpa:" + worn + "#" + dye;
}

bool buildLowPolyArmourItem(const std::string& key, const TileSet& ts, VoxelModel& out) {
  if (!startsWith(key, "lpa:")) return false;
  std::string base = key.substr(4), dye;
  if (const size_t h = base.find('#'); h != std::string::npos) { dye = base.substr(h + 1); base.resize(h); }
  out.key = key; out.built = true; out.kind = VoxelModel::Flat; out.stand = false; out.torch3d = false;
  if (isShield(base)) return buildShield(out);
  if (garmentShellSlot(base) >= 0) return buildGarment(base, dye, out);
  if (const ItemDef* d = reg().item(base); d && d->props.contains("suit") && d->props["suit"].is_object() && d->props["suit"].value("slot", -1) == 0)   // a space helmet: its worn model
    if (buildSuitPiece(d->props["suit"].value("look", std::string()), "helmet", 4, ts, out, true)) { out.key = key; out.built = true; return true; }
  if (isMountArmour(base)) return buildMount(base, ts, out);
  const int slot = pieceSlot(base);
  return slot >= 0 && buildPiece(base, dye, slot, ts, out);
}

} // namespace dq
