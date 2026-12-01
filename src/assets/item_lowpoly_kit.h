// assets/item_lowpoly_kit.h — the pieces the low-poly tools and weapons are built from (internal to
// assets/item_lowpoly*.cpp; see item_lowpoly.h). Model space as the voxel item models (x, y across the picture, -0.5..0.5,
// y up; z out of it): the same hand, drop and frame transforms hold them.
//
//   loft   stations along a path, each a closed section (the same number of points) in its own across/depth frame,
//          joined by planes; a section shrunk to a point closes it to a tip. Hafts, blades, a pick's arms, a bow's limbs.
//   plate  a flat piece seen face on (an axe's blade, a hoe's, shears'): its outline round a middle, each outline point
//          with its own thickness and bevel, the faces fanned from the middle (so a wedge thins to its edge in planes).
//   ball / box / gem   a faceted ball, a chamfered box, a cut stone in its setting.
//
// Every plane is painted by a Paint: from the item's picture (texel for texel where the plane lies over it), from a patch
// of a tile (a bow's wood, a rod's cork), or in one colour (glowing or not).
#pragma once
#include "assets/item_lowpoly.h"
#include "assets/voxel_paint.h"
#include <array>

namespace dq::lpi {

constexpr float RT2 = 0.70710678f;
// along the diagonal of the picture, as the voxel builders lay tools: u up the handle from the bottom-left corner, v across
// it, z out of the picture
inline vec3 diag(float u, float v = 0, float z = 0) { return vec3(-0.44f + RT2 * u - RT2 * v, -0.44f + RT2 * u + RT2 * v, z); }
const vec3 DU(RT2, RT2, 0), DV(-RT2, RT2, 0), DZ(0, 0, 1);

// what a mixed tool's recolouring does with a plane: decide by its colour (the voxel model's rule: a stick's browns are the
// haft, the rest the head), always the head, always the haft, or never
enum Role : u8 { R_COLOUR = 0, R_HEAD, R_HAFT, R_KEEP };

struct Paint {
  enum Mode : u8 { Pic, Tile, Flat } mode = Pic;
  float k = 1;                 // brighter (> 1, at most 1.12 like the voxel models' parts) or darker
  u32 col = 0;                 // Flat: its colour (alpha VOXEL_GLOW: unlit)
  int tile = -1; vec4 rect{0, 0, 16, 16};   // Tile: which, and the patch of it (16-pixel units: x0, y0, x1, y1)
  Role role = R_COLOUR;
  vec2 zs{0}, off{0};          // Pic: where a point reads the picture: its x, y moved by zs for each unit out of it, and by off (a
                               // plate lying through the picture, a hoe's blade, reads the picture's blade, not one line of it)
  vec2 at(vec3 p) const { return vec2(p) + zs * p.z + off; }
  bool operator==(const Paint& o) const { return mode == o.mode && k == o.k && col == o.col && tile == o.tile && rect == o.rect && role == o.role && zs == o.zs && off == o.off; }
};
inline Paint pic(float k = 1, Role r = R_COLOUR) { Paint p; p.k = k; p.role = r; return p; }
inline Paint picZ(vec2 zs, vec2 off, float k = 1) { Paint p; p.k = k; p.zs = zs; p.off = off; return p; }
inline Paint flatP(u32 c, float k = 1, Role r = R_KEEP) { Paint p; p.mode = Paint::Flat; p.col = c; p.k = k; p.role = r; return p; }
inline Paint glowP(u32 c) { Paint p; p.mode = Paint::Flat; p.col = (c & 0xFFFFFFu) | (u32)VOXEL_GLOW << 24; p.role = R_KEEP; return p; }
inline Paint glassP(u32 c) { Paint p; p.mode = Paint::Flat; p.col = (c & 0xFFFFFFu) | (u32)VOXEL_GLASS << 24; p.role = R_KEEP; return p; }   // see-through (drawn blended after the rest)
inline Paint woodP(float k = 1) { return flatP(voxRGBA(122, 86, 48), k, R_HAFT); }   // a stick's brown: always the haft
inline Paint tileP(int tile, vec4 rect, float k = 1) { Paint p; p.mode = Paint::Tile; p.tile = tile; p.rect = rect; p.k = k; p.role = R_KEEP; return p; }

// one station of a loft: its middle, its frame (a across, d depth), its section in (a, d), and how far along (0..1: where a
// tile patch is read)
struct Sec { vec3 c{0}, a{1, 0, 0}, d{0, 0, 1}; std::vector<vec2> pts; float t = 0; };
// sections
std::vector<vec2> ngon(int n, float ra, float rd, float phase = 0);       // n points round an ellipse (half widths)
std::vector<vec2> scaled(const std::vector<vec2>& s, float ka, float kd);
// a frame for a station on a path: across = in the picture's plane square to the tangent (ref = z), depth = z
Sec station(vec3 c, vec3 tangent, std::vector<vec2> pts, float t = 0, vec3 ref = vec3(0, 0, 1));

struct LVert { vec3 p; vec2 st; };
struct LQuad { LVert v[4]; int paint = 0; int group = 0; u32 over = 0; };   // over: a colour set by the recolouring (0: none)

struct MixSpec {   // a mixed tool's make-up (the "pt:" key)
  std::string kind; std::vector<std::string> mats; std::string haft, gem;
  bool any() const { return !mats.empty() || !gem.empty() || !haft.empty(); }
};

class Kit {
public:
  Kit(const TileSet& ts, const SpriteInfo& I) : ts(ts), I(I) {}
  const TileSet& ts;
  const SpriteInfo& I;
  int group = 0;                               // the piece the next planes belong to (a flail's haft 0, its links 1..)
  std::vector<Paint> paints;
  std::vector<LQuad> quads;

  int paint(const Paint& p);
  // a plane (corners in order round it); hint: a way it faces (its corners are turned to suit). A triangle: d == c.
  void quad(vec3 a, vec3 b, vec3 c, vec3 d, int paint, vec3 hint, vec2 sa = vec2(0), vec2 sb = vec2(0), vec2 sc = vec2(0), vec2 sd = vec2(0));
  void tri(vec3 a, vec3 b, vec3 c, int paint, vec3 hint) { quad(a, b, c, c, paint, hint); }
  // stations joined in order; segPaint[i]: the planes between station i and i + 1 (the last one given holds on); caps close
  // the ends (a station shrunk to a point needs none)
  void loft(const std::vector<Sec>& S, const std::vector<int>& segPaint, bool cap0 = true, bool cap1 = true);
  // a tapered shaft from a to b: n sides, half widths r0 -> r1 (ellipses: rd = depth half width; 0 = round)
  void shaft(vec3 a, vec3 b, float r0, float r1, int paint, int n = 6, bool cap0 = true, bool cap1 = true, float rd0 = 0, float rd1 = 0, float phase = 0);
  // a plate in the plane through o spanned by A, B (its face toward cross(A, B) and away): outline points in (A, B) units
  // round m (the middle the faces fan from); per point: t (half thickness at the bevel's inner line), e (half thickness at
  // the very edge: 0 = sharp), b (bevel width, toward the middle); tm: the middle's half thickness
  struct PlatePt { vec2 p; float t, e, b; int edgePaint = -1; };
  void plate(vec3 o, vec3 A, vec3 B, vec2 m, float tm, const std::vector<PlatePt>& pts, int facePaint, int bevelPaint, int rimPaint);
  void ball(vec3 c, vec3 r, int paint, int rings = 4, int segs = 6, vec3 up = vec3(0, 1, 0));
  // a box between lo and hi along an axis frame (u, v, w unit axes), its long edges and ends chamfered by ch
  void box(vec3 c, vec3 U, vec3 V, vec3 W, vec3 half, float ch, int paint, int endPaint = -1);
  // a cut stone in a bezel on a face (n outward): r its bezel's radius, h how high it stands
  void cabochon(vec3 c, vec3 n, float r, float h, u32 col, bool glow);

  size_t triangles() const { return quads.size() * 2; }
  // the model: atlas, recolouring (mix: a mixed tool's make-up), the gem; sz: the item's size (sculpt.js itemSize).
  // gemAxis: the way the gem's faces look (z: the picture's faces); gemAt: where it sits when the builder knows better
  // (nan: found from the head as the voxel model finds it)
  struct Finish {
    const MixSpec* mix = nullptr; float sz = 1; VoxelModel::Kind kind = VoxelModel::Flat; bool torch3d = false, stand = false;
    vec3 gemAt{NAN}, gemN{0, 0, 1}; float gemR = 0.08f;
    vec3 secAxis{0};   // a mixed tool's head sections along this axis (0: the head's long axis in the picture, as the voxel model)
    std::vector<std::pair<vec3, vec3>> loose;   // a flail's links: each one's ends (model space), groups 1..n
  };
  void finish(VoxelModel& out, const Finish& f);
};

bool stickBrown(u32 c);   // the voxel model's haft test: a stick's browns

} // namespace dq::lpi
