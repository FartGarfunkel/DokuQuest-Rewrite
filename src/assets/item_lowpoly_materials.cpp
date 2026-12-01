// assets/item_lowpoly_materials.cpp — the other worlds' materials in hand, in planes like the low-poly tools (see
// assets/item_lowpoly.h): each built on its own picture's silhouette and painted from that picture texel for texel (the
// game's own art: tools/port/starting_system.py takes each from its pack neighbour), so the face you see is the picture
// and the bevels and sides take its edge colours. An item with "spaceModel" of one of these kinds (data/items.json):
//   ingot, gem, shard, meat, plate, membrane, bundle   a slab of the picture's outline (its hull), bevelled: an ingot's
//                                                       square, a cut stone's facets down to a sharp rim, a thin hide
//   lump, bulb, puff, dust, root, orb                  a faceted ball filling the picture's outline, deep as it's wide
//   cell, flask                                        turned round its middle, row by row as wide as the picture is
//                                                       there (a bottle's body, its shoulders, its neck)
// With no picture (a pack missing it) it falls back to "spaceCol": the same shapes in its three colours.
#include "assets/item_lowpoly.h"
#include "assets/item_lowpoly_kit.h"
#include "assets/tileset.h"
#include "core/registry.h"
#include <algorithm>

namespace dq {

using namespace lpi;

namespace {

struct Sil {   // the picture's opaque pixels as model-space points (x, y in -0.5..0.5, y up)
  std::vector<vec2> pts;
  vec2 lo{1e9f}, hi{-1e9f};
  bool empty() const { return pts.empty(); }
};
Sil silhouette(const SpriteInfo& I) {
  Sil s;
  if (I.empty()) return s;
  const float px = 1.f / I.R;
  for (const SpritePx& p : I.px) {
    const float x = (p.i + 0.5f) * px - 0.5f, y = 0.5f - (p.j + 0.5f) * px;
    for (float dx : {-0.5f, 0.5f}) for (float dy : {-0.5f, 0.5f}) {   // (the pixel's corners: the hull wraps them whole)
      const vec2 q(x + dx * px, y + dy * px);
      s.pts.push_back(q); s.lo = glm::min(s.lo, q); s.hi = glm::max(s.hi, q);
    }
  }
  return s;
}
// the convex hull, counter-clockwise (monotone chain), thinned to at most n points
std::vector<vec2> hull(std::vector<vec2> P, size_t n = 14) {
  std::sort(P.begin(), P.end(), [](vec2 a, vec2 b) { return a.x < b.x || (a.x == b.x && a.y < b.y); });
  P.erase(std::unique(P.begin(), P.end()), P.end());
  if (P.size() < 3) return P;
  auto cr = [](vec2 o, vec2 a, vec2 b) { return (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x); };
  std::vector<vec2> H(2 * P.size());
  size_t k = 0;
  for (size_t i = 0; i < P.size(); i++) { while (k >= 2 && cr(H[k - 2], H[k - 1], P[i]) <= 0) k--; H[k++] = P[i]; }
  for (size_t i = P.size() - 1, t = k + 1; i > 0; i--) { while (k >= t && cr(H[k - 2], H[k - 1], P[i - 1]) <= 0) k--; H[k++] = P[i - 1]; }
  H.resize(k - 1);
  // thinned: drop the point that bends the outline least till few enough are left
  while (H.size() > n) {
    size_t best = 0; float bend = 1e9f;
    for (size_t i = 0; i < H.size(); i++) {
      const vec2 a = H[(i + H.size() - 1) % H.size()], b = H[i], c = H[(i + 1) % H.size()];
      const float area = std::fabs(cr(a, b, c));
      if (area < bend) { bend = area; best = i; }
    }
    H.erase(H.begin() + best);
  }
  return H;
}
// how wide the picture is across a row band (y), and where its middle lies there
bool rowSpan(const Sil& s, float y0, float y1, float& lo, float& hi) {
  lo = 1e9f; hi = -1e9f;
  for (const vec2& p : s.pts) if (p.y >= y0 && p.y <= y1) { lo = std::min(lo, p.x); hi = std::max(hi, p.x); }
  return hi > lo;
}

}  // namespace

bool materialShapeKind(const std::string& k) {
  static const char* K[] = {"ingot", "gem", "shard", "meat", "plate", "membrane", "bundle", "lump", "bulb", "puff", "dust", "root", "orb", "cell", "flask"};
  for (const char* x : K) if (k == x) return true;
  return false;
}

bool buildMaterialItem(const std::string& key, const std::string& kind, const TileSet& ts, VoxelModel& out) {
  const ItemDef* def = reg().item(key);
  if (!def || !materialShapeKind(kind)) return false;
  auto it = ts.index.find(def->icon);
  const SpriteInfo I = SpriteInfo::of(ts, it == ts.index.end() ? -1 : it->second);
  Kit K(ts, I);
  // its paints: the picture (lighter on the face, darker on the bevels), or its own colours when there is none
  int face, bevel, rim;
  Sil s = silhouette(I);
  if (!s.empty()) { face = K.paint(pic(1.04f)); bevel = K.paint(pic(0.84f)); rim = K.paint(pic(0.7f)); }
  else {
    vec3 c[3] = {vec3(160), vec3(110), vec3(220)};
    if (def->props.contains("spaceCol") && def->props["spaceCol"].is_array())
      for (int i = 0; i < 3 && i < (int)def->props["spaceCol"].size(); i++) { const json& q = def->props["spaceCol"][i]; if (q.is_array() && q.size() == 3) c[i] = vec3(q[0].get<float>(), q[1].get<float>(), q[2].get<float>()); }
    face = K.paint(flatP(voxRGBA((int)c[0].x, (int)c[0].y, (int)c[0].z))); bevel = K.paint(flatP(voxRGBA((int)c[1].x, (int)c[1].y, (int)c[1].z))); rim = K.paint(flatP(voxRGBA((int)c[2].x, (int)c[2].y, (int)c[2].z)));
    for (vec2 q : {vec2(-0.3f, -0.22f), vec2(0.3f, -0.22f), vec2(0.34f, 0.2f), vec2(-0.26f, 0.26f)}) { s.pts.push_back(q); s.lo = glm::min(s.lo, q); s.hi = glm::max(s.hi, q); }
  }
  const vec2 mid = (s.lo + s.hi) * 0.5f, half = (s.hi - s.lo) * 0.5f;
  const float size = std::max(half.x, half.y);
  if (kind == "ingot" || kind == "gem" || kind == "shard" || kind == "meat" || kind == "plate" || kind == "membrane" || kind == "bundle") {
    // a slab of the outline: thick (t) through its middle, its bevel (b) running in from the rim to the face, the rim
    // itself e thick (0: a sharp edge)
    float t = 0.1f, e = 0.05f, b = 0.05f;
    if (kind == "ingot") { t = 0.13f; e = 0.08f; b = 0.045f; }
    if (kind == "gem") { t = 0.11f; e = 0.0f; b = size * 0.45f; }
    if (kind == "shard") { t = 0.07f; e = 0.0f; b = size * 0.3f; }
    if (kind == "meat") { t = 0.09f; e = 0.035f; b = 0.07f; }
    if (kind == "plate") { t = 0.05f; e = 0.02f; b = 0.05f; }
    if (kind == "membrane") { t = 0.025f; e = 0.012f; b = 0.03f; }
    if (kind == "bundle") { t = 0.07f; e = 0.03f; b = 0.05f; }
    const std::vector<vec2> H = hull(s.pts, kind == "gem" ? 10 : 16);
    vec2 m(0); for (const vec2& p : H) m += p; m /= (float)std::max<size_t>(1, H.size());
    std::vector<Kit::PlatePt> P;
    for (const vec2& p : H) P.push_back({p, t, e, b});
    K.plate(vec3(0), vec3(1, 0, 0), vec3(0, 1, 0), m, t + (kind == "gem" ? 0.03f : 0.f), P, face, bevel, rim);
  } else if (kind == "cell" || kind == "flask") {
    // turned: each band of the picture's rows a ring as wide as the picture is there (and as deep), joined top to bottom
    const int bands = 9;
    std::vector<Sec> S; std::vector<int> seg;
    const float y0 = s.lo.y, y1 = s.hi.y, dy = (y1 - y0) / bands;
    for (int k = 0; k <= bands; k++) {
      const float y = y0 + dy * k;
      float lo, hi;
      if (!rowSpan(s, y - dy * 0.6f, y + dy * 0.6f, lo, hi)) continue;
      const float r = std::max(0.02f, (hi - lo) * 0.5f * (k == 0 || k == bands ? 0.85f : 1.f));
      Sec q; q.c = vec3((lo + hi) * 0.5f, y, 0); q.a = vec3(1, 0, 0); q.d = vec3(0, 0, 1); q.pts = ngon(10, r, r * 0.9f, 0.31f); q.t = (float)k / bands;
      S.push_back(q); seg.push_back(k == 0 || k == bands ? bevel : face);
    }
    if (S.size() < 2) return false;
    seg.pop_back();
    K.loft(S, seg, true, true);
  } else {
    // a faceted ball filling the outline (a dust pile: low and wide; a puff: round; an orb: a true sphere)
    const float depth = kind == "dust" ? 0.55f : kind == "orb" ? 1.f : kind == "puff" ? 0.85f : 0.7f;
    const int rings = kind == "orb" ? 6 : kind == "puff" ? 5 : 4, segs = kind == "orb" ? 12 : 8;
    K.ball(vec3(mid, 0), vec3(half.x, half.y, std::min(half.x, half.y) * depth), face, rings, segs);
    if (kind == "root") K.ball(vec3(mid.x, mid.y + half.y * 0.75f, 0), vec3(half.x * 0.35f, half.y * 0.3f, half.x * 0.3f), rim, 3, 6);
  }
  if (K.quads.empty()) return false;
  Kit::Finish f; f.sz = itemSize(key);
  K.finish(out, f);
  out.key = key;
  return true;
}

} // namespace dq
