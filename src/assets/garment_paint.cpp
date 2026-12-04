// assets/garment_paint.cpp — the clothes compositor (see garment_paint.h). Every cut is a small pattern over the skin's
// boxes (the standard 64x64 layout): which rows of which faces it covers, its seams, hems, cuffs, buttons and laces, in its
// three colours with the cloth's own weave (a hash per texel: the same every time, so a dressed skin caches by what's worn).
#include <cstdio>
#include <cstdlib>
#include "assets/garment_paint.h"
#include "common/noise.h"
#include "assets/look_parts.h"

namespace dq {

namespace {
struct Col { vec3 c{0}; bool on = false; };
const Col NONE{};
Col hexc(const std::string& h) {
  if (h.size() < 7 || h[0] != '#') return {vec3(128), true};
  const unsigned v = (unsigned)std::strtoul(h.c_str() + 1, nullptr, 16);
  return {vec3((v >> 16) & 255, (v >> 8) & 255, v & 255), true};
}
Col sh(Col c, float k) { if (c.on) c.c = glm::min(c.c * k, vec3(255)); return c; }
Col mixc(Col a, Col b, float t) { a.c = a.c + (b.c - a.c) * t; return a; }

enum Face { TOP, BOTTOM, RIGHT, FRONT, LEFT, BACK };
enum PartId { HEAD, BODY, ARM_R, ARM_L, LEG_R, LEG_L };
struct Box { int u, v, w, h, d; };
Box partBox(int p, bool outer, bool slim) {
  const int aw = slim ? 3 : 4;
  switch (p) {
    case HEAD: return outer ? Box{32, 0, 8, 8, 8} : Box{0, 0, 8, 8, 8};
    case BODY: return outer ? Box{16, 32, 8, 12, 4} : Box{16, 16, 8, 12, 4};
    case ARM_R: return outer ? Box{40, 32, aw, 12, 4} : Box{40, 16, aw, 12, 4};
    case ARM_L: return outer ? Box{48, 48, aw, 12, 4} : Box{32, 48, aw, 12, 4};
    case LEG_R: return outer ? Box{0, 32, 4, 12, 4} : Box{0, 16, 4, 12, 4};
    default: return outer ? Box{0, 48, 4, 12, 4} : Box{16, 48, 4, 12, 4};
  }
}
bool side(int f) { return f == RIGHT || f == FRONT || f == LEFT || f == BACK; }

// x, y: where on the face; w, h: the face's size. The arms' and legs' rows run from the top (0: the shoulder, the hip)
struct At { int f, x, y, w, h, part; };

struct Pen {
  SkinImage& s;
  u32 seed;
  bool slim;
  bool outerToBase = false;   // (a picture of a garment alone: its loose pieces on the skin's own layer, which the item reads)
  bool solidHats = false;     // the skin carries a 3D look: hats and the hood are its solid shapes, not paint on the head
  int layerSeed = 0;
  // the hand the game's own character pictures are painted in (the Base pack's skins and armour): a grainy cloth, each
  // texel a shade either way of its colour, the weave's faint checker, folds as darker streaks down the cloth with a
  // lighter edge beside them, each face a little lighter at its top and darker toward its bottom, its edges darker
  void put(int x, int y, Col c, float weave, float shade = 1) {
    if (!c.on || x < 0 || y < 0 || x >= 64 || y >= 64) return;
    const float n = ((int)(hash32(x, y, (int)seed, 77 + layerSeed) % 1000) / 1000.f - 0.5f) * 2 * weave;
    const float k = (1 + n + (((x + y) & 1) ? weave * 0.3f : -weave * 0.3f)) * shade;
    // (the pack's cloth is muted: a little greyer and darker than the dye's own colour)
    const float lum = c.c.r * 0.3f + c.c.g * 0.59f + c.c.b * 0.11f;
    const vec3 g = (c.c + (vec3(lum) - c.c) * 0.14f) * 0.94f;
    u8* o = s.at(x, y);
    for (int i = 0; i < 3; i++) o[i] = (u8)clampv((int)std::lround(g[i] * k), 0, 255);
    o[3] = 255;
  }
  template <class Fn> void part(int p, bool outer, Fn fn, float weave = 0.07f) {
    const Box b = partBox(p, outer && !outerToBase, slim);
    struct FR { int f, x0, y0, fw, fh; } F[6] = {{TOP, b.u + b.d, b.v, b.w, b.d}, {BOTTOM, b.u + b.d + b.w, b.v, b.w, b.d}, {RIGHT, b.u, b.v + b.d, b.d, b.h},
                                                {FRONT, b.u + b.d, b.v + b.d, b.w, b.h}, {LEFT, b.u + b.d + b.w, b.v + b.d, b.d, b.h}, {BACK, b.u + b.d + b.w + b.d, b.v + b.d, b.w, b.h}};
    const bool body = p != HEAD;
    for (auto& f : F) for (int y = 0; y < f.fh; y++) for (int x = 0; x < f.fw; x++) {
      const Col c = fn(At{f.f, x, y, f.fw, f.fh, p});
      float sh = 1;
      if (body && side(f.f)) {
        sh *= 1.05f - 0.17f * (float)y / std::max(1, f.fh - 1);                       // light from above
        if (f.fw > 2 && (x == 0 || x == f.fw - 1)) sh *= 0.87f;                        // the face's edges
        const u32 h = hash32(f.x0 + x, p * 7 + f.f, (int)seed, 31 + layerSeed);       // a fold down the cloth here and there
        if (h % 4 == 0 && f.fh > 4) sh *= y > f.fh / 3 ? 0.8f : 0.9f;
        else if (h % 4 == 1 && f.fh > 4) sh *= 1.05f;
      } else if (body && f.f == BOTTOM) sh *= 0.8f;
      put(f.x0 + x, f.y0 + y, c, weave, sh);
    }
  }
  template <class Fn> void arms(bool outer, Fn fn, float weave = 0.07f) { part(ARM_R, outer, fn, weave); part(ARM_L, outer, fn, weave); }
  template <class Fn> void legs(bool outer, Fn fn, float weave = 0.07f) { part(LEG_R, outer, fn, weave); part(LEG_L, outer, fn, weave); }
};

// the three colours of a garment, its shades
struct Pal { Col a, b, c; };
Pal palOf(const Garment& g) { return {hexc(g.cols[0]), hexc(g.cols[1]), hexc(g.cols[2])}; }

// a row's hem: the last row a little darker (cloth folded under)
Col hem(Col c, const At& a, int last) { return a.y == last ? sh(c, 0.82f) : c; }
// is this texel on the front face's middle two columns
bool mid(const At& a) { return a.f == FRONT && (a.x == a.w / 2 - 1 || a.x == a.w / 2); }
// the outer side of a limb (the face away from the body), the inner side
bool outerSide(const At& a) { return (a.part == ARM_R || a.part == LEG_R) ? a.f == RIGHT : a.f == LEFT; }
bool innerSide(const At& a) { return (a.part == ARM_R || a.part == LEG_R) ? a.f == LEFT : a.f == RIGHT; }

// ------------------------------------------------------------------ shirts (the skin's own layer: torso and sleeves)
void paintShirt(Pen& P, const Garment& g) {
  const Pal C = palOf(g);
  const std::string& k = g.cut;
  const int sleeve = k == "tee" ? 4 : k == "wrap" ? 6 : k == "tunic" ? 7 : k == "striped" ? 9 : k == "workshirt" || k == "laced" ? 10 : k == "sleeveless" ? -1 : 11;   // the last row of the sleeve
  const bool untucked = k == "tunic" || k == "smock" || k == "longshirt" || k == "sweater";
  const int last = untucked ? 11 : 8;
  P.part(BODY, false, [&](const At& a) -> Col {
    if (a.f == BOTTOM) return untucked ? C.a : NONE;
    if (a.f == TOP) return k == "sleeveless" && (a.x <= 0 || a.x >= a.w - 1) ? sh(C.a, 0.9f) : C.a;
    if (a.y > last) return NONE;
    Col c = C.a;
    if (k == "striped" && a.y % 2 == 1) c = C.b;
    if (k == "sweater") { if (a.y >= 10) c = a.x % 2 ? sh(C.a, 0.84f) : C.a; else if ((a.x + a.y) % 4 == 0) c = sh(C.a, 0.9f); }   // the knit, its ribbed hem
    if (k == "turtleneck" && a.y == 0) c = sh(C.a, 0.85f);
    if (k == "smock" && a.f == FRONT && a.y >= 2 && a.y <= 7 && a.x % 2 == 0) c = sh(c, 0.88f);      // gathered pleats
    if (k == "wrap" && a.f == FRONT && (a.x == a.y || a.x == a.y - 1) && a.y <= 7) c = C.b;           // the wrap's edge across
    if (k == "workshirt" && mid(a) && a.y >= 1) c = a.x == a.w / 2 - 1 ? sh(C.a, 0.86f) : C.a;      // the placket
    if (k == "workshirt" && a.f == FRONT && a.x == a.w / 2 - 1 && a.y % 2 == 1 && a.y >= 1 && a.y <= 7) c = C.c;   // buttons
    if (k == "workshirt" && a.f == FRONT && a.y == 0 && (a.x == 2 || a.x == 5)) c = C.b;              // collar points
    if (k == "longshirt" && a.f == FRONT && mid(a) && a.y <= 2) c = sh(C.a, 0.8f);
    if (k == "laced" && a.f == FRONT && mid(a) && a.y <= 4) return a.y == 0 ? NONE : ((a.x + a.y) % 2 ? C.b : C.c);   // the laces across the opening
    if ((k == "tunic" || k == "smock") && a.f == FRONT && a.y == 0 && mid(a)) return NONE;           // a slit at the throat
    if (k == "tunic" && a.y == 0 && a.f == FRONT && (a.x == 2 || a.x == 5)) c = C.c;                // its neckline's trim
    if ((k == "tee" || k == "longsleeve" || k == "striped" || k == "sleeveless") && a.f == FRONT && a.y == 0 && mid(a)) c = C.b;   // a round neck
    if (untucked && a.y == last) c = k == "tunic" ? C.c : sh(c, 0.82f);
    if (k == "sleeveless" && (a.f == RIGHT || a.f == LEFT) && a.y <= 1) c = sh(c, 0.86f);
    return c;
  });
  if (sleeve < 0) return;
  P.arms(false, [&](const At& a) -> Col {
    if (a.f == TOP) return C.a;
    if (a.f == BOTTOM || a.y > sleeve) return NONE;
    Col c = C.a;
    if (k == "striped" && a.y % 2 == 1) c = C.b;
    if (a.y == sleeve) c = k == "tunic" || k == "longsleeve" || k == "laced" ? C.c : k == "workshirt" ? C.b : sh(c, 0.82f);   // the cuff
    if (k == "workshirt" && a.y == sleeve - 1) c = C.b;   // rolled up
    if (k == "smock" && a.y >= 9) c = sh(c, 1.06f);       // full at the wrist
    if (k == "sweater" && a.y >= 10) c = a.x % 2 ? sh(C.a, 0.84f) : C.a;   // ribbed cuffs
    return c;
  });
}

// ------------------------------------------------------------------ trousers, skirts (the skin's own layer)
void paintBib(Pen& P, const Pal& C) {   // the overalls' bib up the chest, its straps over the shoulders, brass buttons
  P.part(BODY, false, [&](const At& a) -> Col {
    if (a.f == FRONT && a.y >= 2 && a.y <= 9 && a.x >= 1 && a.x <= a.w - 2) return a.y == 2 ? (a.x == 1 || a.x == a.w - 2 ? C.b : sh(C.a, 0.9f)) : (a.y == 5 && (a.x == 3 || a.x == 4) ? sh(C.a, 0.8f) : C.a);
    if ((a.f == FRONT || a.f == BACK) && a.y < 2 && (a.x == 1 || a.x == a.w - 2)) return C.a;   // the straps
    if (a.f == TOP && (a.x == 1 || a.x == a.w - 2)) return C.a;
    if (a.f == BACK && a.y >= 2 && a.y <= 4 && (a.x == 2 || a.x == a.w - 3)) return C.a;
    return NONE;
  });
}
void paintLegs(Pen& P, const Garment& g) {
  const Pal C = palOf(g);
  const std::string& k = g.cut;
  if (k == "overalls") paintBib(P, C);
  const int last = k == "shorts" ? 4 : k == "breeches" ? 7 : k == "skirt" || k == "kilt" ? 6 : 11;
  const bool tartan = k == "kilt";
  auto cloth = [&](const At& a, Col c) {
    if (tartan) { const bool u = (a.x + (a.f == FRONT ? 0 : 1)) % 3 == 0, v = a.y % 3 == 0; c = u && v ? C.c : u || v ? C.b : C.a; }
    return c;
  };
  P.part(BODY, false, [&](const At& a) -> Col {
    if (a.f == BOTTOM) return C.a;
    if (!side(a.f) || a.y < 9) return NONE;
    if (a.y == 9) return k == "leggings" ? sh(C.a, 0.85f) : sh(C.b, 0.95f);   // the waistband
    return cloth(a, C.a);
  });
  P.legs(false, [&](const At& a) -> Col {
    if (a.f == TOP) return C.a;
    if (a.f == BOTTOM) return last >= 11 ? C.a : NONE;
    if (a.y > last) return NONE;
    Col c = cloth(a, C.a);
    if (k == "leggings" && outerSide(a)) c = C.b;                                   // a seam down the outside
    if ((k == "trousers" || k == "breeches") && outerSide(a) && a.x == a.w / 2) c = sh(C.a, 0.86f);
    if (k == "trousers" && a.f == FRONT && a.y == 5 && a.x == 1) c = sh(C.a, 0.84f);  // the knee's crease
    if (k == "breeches" && a.y == last) c = C.b;                                    // tied at the knee
    if (k == "overalls" && a.f == FRONT && a.y == 3 && a.x == 1) c = C.b;           // a knee patch's stitch
    if ((k == "skirt" || k == "longskirt") && a.y == last) c = C.c;                 // its hem
    if (k == "longskirt" && a.y >= 4 && a.f == FRONT && a.x == 0) c = sh(c, 0.88f); // folds
    if (k == "shorts" && a.y == last) c = sh(c, 0.84f);
    return c;
  });
}

// ------------------------------------------------------------------ feet (the bottom rows of the legs, the soles)
void paintFeet(Pen& P, const Garment& g) {
  const Pal C = palOf(g);
  const std::string& k = g.cut;
  const int top = k == "tallboots" ? 3 : k == "boots" ? 8 : k == "furboots" ? 6 : k == "wraps" ? 8 : 10;
  P.legs(false, [&](const At& a) -> Col {
    if (a.f == TOP) return NONE;
    if (a.f == BOTTOM) return k == "sandals" ? sh(C.b, 0.8f) : sh(C.a, 0.62f);   // the sole
    if (a.y < top) return NONE;
    if (k == "sandals") return a.y == 11 ? sh(C.b, 0.75f) : (a.f == FRONT && a.x % 2 == 0) || a.y == 10 && !innerSide(a) ? C.a : NONE;
    if (k == "wraps") return ((a.x + a.y) % 3 == 0) ? C.b : (a.y == 11 ? sh(C.a, 0.8f) : C.a);
    if (k == "furboots") return a.y <= top + 1 ? ((a.x + a.y) % 2 ? C.b : sh(C.b, 0.88f)) : a.y == 11 ? sh(C.a, 0.7f) : C.a;   // a fur cuff over the boot
    if (k == "moccasins") return a.y == 10 ? (a.f == FRONT && a.x % 2 ? C.c : C.b) : sh(C.a, 0.9f);   // soft leather, a laced top
    Col c = C.a;
    if (a.y == top) c = k == "shoes" ? sh(C.a, 0.85f) : sh(C.b, 1.08f);              // a turned top
    if (a.y == 11) c = sh(C.a, 0.7f);                                               // the welt
    if (k == "boots" && a.f == FRONT && a.y >= 9 && a.y <= 10 && (a.x == 1 || a.x == 2)) c = C.c;   // laces
    if (k == "shoes" && a.f == FRONT && a.y == 10 && (a.x == 1 || a.x == 2)) c = C.c;               // a buckle
    if (k == "tallboots" && outerSide(a) && a.y >= 4 && a.y <= 9 && a.x == a.w / 2) c = sh(C.a, 0.82f);
    return c;
  }, 0.04f);
}

// ------------------------------------------------------------------ socks (under the feet: the slot paints first)
void paintSocks(Pen& P, const Garment& g) {
  const Pal C = palOf(g);
  const bool wraps = g.cut == "legwraps";
  P.legs(false, [&](const At& a) -> Col {
    if (a.f == TOP) return NONE;
    if (a.f == BOTTOM) return C.a;
    if (a.y < (wraps ? 5 : 9)) return NONE;
    if (wraps) return (a.x + a.y) % 3 == 0 ? C.b : C.a;
    return a.y == 9 ? C.b : C.a;
  });
}

// ------------------------------------------------------------------ hands
void paintHands(Pen& P, const Garment& g) {
  const Pal C = palOf(g);
  const std::string& k = g.cut;
  P.arms(false, [&](const At& a) -> Col {
    if (a.f == TOP) return NONE;
    if (a.f == BOTTOM) return k == "fingerless" ? NONE : C.a;
    if (k == "handwraps") return a.y >= 8 ? ((a.x + a.y) % 3 == 0 ? C.b : C.a) : NONE;
    if (k == "fingerless") return a.y >= 9 && a.y <= 10 ? (a.y == 9 ? C.b : C.a) : NONE;
    return a.y >= 9 ? (a.y == 9 ? C.b : C.a) : NONE;   // work gloves: a cuff, then the glove
  });
}

// ------------------------------------------------------------------ the waist
void paintWaist(Pen& P, const Garment& g) {
  const Pal C = palOf(g);
  const std::string& k = g.cut;
  if (k == "apron") {
    P.part(BODY, false, [&](const At& a) -> Col {
      if (a.f == FRONT && a.y >= 3 && a.x >= 1 && a.x <= a.w - 2) return a.y == 3 ? sh(C.a, 0.9f) : C.a;
      if (a.f == FRONT && a.y < 3 && (a.x == 1 || a.x == a.w - 2)) return C.b;   // the neck strap
      if (side(a.f) && a.y == 8) return C.b;                                     // the ties round the back
      return NONE;
    });
    P.legs(false, [&](const At& a) -> Col { return a.f == FRONT && a.y <= 6 && !innerSide(a) ? hem(C.a, a, 6) : NONE; });
    return;
  }
  P.part(BODY, false, [&](const At& a) -> Col {
    if (!side(a.f)) return NONE;
    const bool band = a.y == 8 || (k == "sash" && a.y == 9);
    if (band) {
      if (k == "ropebelt") return (a.x + a.y) % 2 ? C.a : C.b;
      if ((k == "belt" || k == "pouchbelt") && mid(a)) return C.b;   // the buckle
      return C.a;
    }
    if (k == "sash" && a.f == FRONT && a.x == a.w - 2 && a.y >= 9) return sh(C.a, 0.9f);     // its knot's tails
    if (k == "pouchbelt" && a.f == FRONT && a.x >= a.w - 3 && a.x <= a.w - 2 && a.y >= 9 && a.y <= 10) return a.y == 9 ? C.b : C.c;   // the pouch
    if (k == "ropebelt" && a.f == FRONT && a.x == 2 && a.y >= 9 && a.y <= 10) return C.a;
    return NONE;
  });
}

// ------------------------------------------------------------------ coats (the outer layer: a little proud of the body)
void paintCoat(Pen& P, const Garment& g) {
  const Pal C = palOf(g);
  const std::string& k = g.cut;
  const int last = k == "waistcoat" ? 9 : k == "jacket" || k == "hoodie" ? 10 : k == "poncho" ? 9 : 11;
  P.part(BODY, true, [&](const At& a) -> Col {
    if (k == "hoodie") {   // a pullover, a pocket across the front, the hood down behind the neck, ribbed at its hem
      if (a.f == BOTTOM) return NONE;
      if (a.f == TOP) return C.a;
      if (a.y > last) return NONE;
      if (a.f == BACK && a.y <= 2) return a.y == 2 ? sh(C.a, 0.8f) : sh(C.a, 0.92f);
      if (a.f == FRONT && a.y >= 6 && a.y <= 8 && a.x >= 1 && a.x <= a.w - 2) return a.y == 6 ? sh(C.a, 0.82f) : C.a;
      if (a.f == FRONT && a.y <= 3 && (a.x == 3 || a.x == 4)) return a.y == 3 ? C.b : (a.y >= 1 ? C.b : C.a);   // the drawstrings
      if (a.y == last) return a.x % 2 ? sh(C.a, 0.84f) : C.a;
      return C.a;
    }
    if (a.f == BOTTOM) return k == "robe" || k == "longcoat" ? C.a : NONE;
    if (a.f == TOP) return k == "poncho" ? C.a : (a.x == 0 || a.x == a.w - 1 || a.y == 0 || a.y == a.h - 1) ? C.a : NONE;   // round the neck
    if (a.y > last) return NONE;
    const bool open = k != "poncho" && k != "robe";
    if (open && a.f == FRONT && mid(a)) return NONE;                                       // open down the front: the shirt shows
    Col c = C.a;
    if (k == "poncho") { if (a.y == 3 || a.y == 6) c = C.b; if (a.y == last) c = (a.x % 2) ? C.c : NONE; return c; }
    if (k == "robe" && a.f == FRONT && mid(a)) return C.b;                                 // the panel down its front
    if (open && a.f == FRONT && (a.x == a.w / 2 - 2 || a.x == a.w / 2 + 1) && a.y <= 3) c = C.b;   // lapels
    if (k == "waistcoat" && a.f == FRONT && a.x == a.w / 2 - 2 && a.y >= 4 && a.y % 2 == 0) c = C.b;   // buttons
    if (a.y == last) c = k == "robe" ? C.b : sh(c, 0.82f);
    if (k == "longcoat" && a.f == BACK && mid(a) && a.y >= 8) return NONE;                // the vent
    return c;
  });
  if (k == "waistcoat") return;
  const int sleeve = k == "poncho" ? 4 : k == "jacket" ? 10 : 11;
  P.arms(true, [&](const At& a) -> Col {
    if (a.f == TOP) return C.a;
    if (a.f == BOTTOM || a.y > sleeve) return NONE;
    if (k == "poncho") return innerSide(a) ? NONE : a.y == sleeve ? ((a.x % 2) ? C.c : NONE) : C.a;   // draped over the arms
    if (a.y == sleeve) return k == "robe" ? C.b : C.c;
    if (k == "robe" && a.y >= 9) return sh(C.a, 1.06f);
    return C.a;
  });
  if (k == "robe" || k == "longcoat") P.legs(false, [&](const At& a) -> Col {   // the skirt over the legs (the 3D look's skirt over it)
    if (!side(a.f) || a.y > (k == "robe" ? 11 : 7)) return NONE;
    if (k == "longcoat" && a.f == FRONT) return NONE;
    return hem(C.a, a, k == "robe" ? 11 : 7);
  });
}

// ------------------------------------------------------------------ the neck
void paintNeck(Pen& P, const Garment& g) {
  const Pal C = palOf(g);
  const std::string& k = g.cut;
  if (k == "mantle") {   // fur over the shoulders: the outer layer, a lighter tip to the fur
    P.part(BODY, true, [&](const At& a) -> Col {
      if (a.f == TOP) return (a.x + a.y) % 3 == 0 ? sh(C.b, 1.05f) : C.a;
      if (side(a.f) && a.y <= 2) return a.y == 2 ? ((a.x % 2) ? sh(C.a, 0.85f) : NONE) : ((a.x + a.y) % 3 == 0 ? C.b : C.a);
      return NONE;
    }, 0.12f);
    P.arms(true, [&](const At& a) -> Col { return a.f == TOP || (side(a.f) && a.y <= 1 && !innerSide(a)) ? ((a.x + a.y) % 2 ? C.b : C.a) : NONE; }, 0.12f);
    return;
  }
  if (k == "shawl") {   // over the shoulders, its ends down the front, fringed
    P.part(BODY, true, [&](const At& a) -> Col {
      if (a.f == TOP) return C.a;
      if (a.f == BACK && a.y <= 4) return a.y == 4 ? (a.x % 2 ? C.c : NONE) : C.a;
      if ((a.f == RIGHT || a.f == LEFT) && a.y <= 2) return C.a;
      if (a.f == FRONT && (a.x <= 1 || a.x >= a.w - 2) && a.y <= 6) return a.y == 6 ? (a.x % 2 ? C.c : NONE) : (a.y % 3 == 1 ? C.b : C.a);
      return NONE;
    }, 0.09f);
    P.arms(true, [&](const At& a) -> Col { return a.f == TOP || (side(a.f) && a.y <= 1 && !innerSide(a)) ? C.a : NONE; }, 0.09f);
    return;
  }
  P.part(BODY, false, [&](const At& a) -> Col {
    if (k == "neckerchief") {
      if (a.f == FRONT && ((a.y == 0 && a.x >= 1 && a.x <= a.w - 2) || (a.y == 1 && a.x >= 2 && a.x <= a.w - 3) || (a.y == 2 && mid(a)))) return a.y == 0 ? sh(C.a, 0.9f) : C.a;
      if (side(a.f) && a.y == 0) return sh(C.a, 0.9f);
      return NONE;
    }
    // a scarf: wound round the neck, an end hanging down the front
    if (a.f == TOP) return a.x >= 1 && a.x <= a.w - 2 ? C.a : NONE;
    if (side(a.f) && a.y <= 1) return a.y == 1 ? sh(C.a, 0.85f) : C.a;
    if (a.f == FRONT && a.x == a.w - 3 && a.y <= 5) return a.y == 4 ? C.b : C.a;
    return NONE;
  });
}

// ------------------------------------------------------------------ the face (on the head's outer layer)
void paintFace(Pen& P, const Garment& g) {
  const Pal C = palOf(g);
  const std::string& k = g.cut;
  P.part(HEAD, true, [&](const At& a) -> Col {
    if (!side(a.f)) return NONE;
    if (k == "spectacles") {
      if (a.f == FRONT) { if (a.y == 3 && (a.x == 0 || a.x == 3 || a.x == 4 || a.x == 7)) return C.a; if (a.y == 2 && (a.x == 1 || a.x == 2 || a.x == 5 || a.x == 6)) return C.a; return NONE; }
      return a.y == 3 && (a.f == RIGHT || a.f == LEFT) && a.x >= 4 ? C.a : NONE;
    }
    if (k == "monocle") {
      if (a.f == FRONT) return (a.y == 3 && (a.x == 4 || a.x == 7)) || (a.y == 2 && (a.x == 5 || a.x == 6)) ? C.a : (a.x == 7 && a.y >= 4 && a.y <= 6) ? C.c : NONE;
      return NONE;
    }
    if (k == "eyepatch") {
      if (a.f == FRONT) return (a.x == 5 || a.x == 6) && (a.y == 3 || a.y == 4) ? sh(C.a, 0.8f) : a.y == 2 && (a.x < 5 || a.x > 6) ? C.b : NONE;
      return a.y == 2 ? C.b : NONE;
    }
    if (k == "goggles") {
      if (a.y == 2 || (a.f == FRONT && a.y == 3)) {
        if (a.f == FRONT && (a.x == 1 || a.x == 2 || a.x == 5 || a.x == 6)) return a.y == 2 ? sh(C.c, 0.9f) : mixc(C.b, Col{vec3(255), true}, (a.x == 1 || a.x == 5) ? 0.3f : 0.f);
        return C.a;
      }
      return NONE;
    }
    // a face scarf over the nose and mouth
    if (a.y >= 5) return a.y == 5 ? sh(C.a, 1.06f) : C.a;
    return NONE;
  });
}

// ------------------------------------------------------------------ the head (the outer layer; hats and the hood are also solid)
void paintHead(Pen& P, const Garment& g) {
  const Pal C = palOf(g);
  const std::string& k = g.cut;
  if (P.solidHats && (k == "hood" || k == "cap" || k == "straw" || k == "widehat")) return;   // (built as a shape: assets/gear3d.cpp)
  P.part(HEAD, true, [&](const At& a) -> Col {
    if (a.f == BOTTOM) return NONE;
    if (k == "hood") {
      if (a.f == TOP) return C.a;
      if (a.f == FRONT) return a.y == 0 || a.x == 0 || a.x == a.w - 1 ? (a.y == 0 ? C.b : C.a) : NONE;
      return C.a;
    }
    if (k == "headscarf") {
      if (a.f == TOP) return C.a;
      if (a.f == FRONT) return a.y == 0 ? C.a : a.y == 1 ? C.b : NONE;
      if (a.f == BACK && a.y >= 3 && a.y <= 5 && mid(a)) return C.b;   // the knot
      return a.y <= (a.f == BACK ? 4 : 3) ? C.a : NONE;
    }
    if (k == "bandana") {
      if (a.f == TOP) return (a.x + a.y) % 4 == 0 ? C.b : C.a;
      if (a.y == 0) return C.a;
      if (a.f == BACK && a.y <= 3 && (a.x == 3 || a.x == 4)) return C.a;
      return NONE;
    }
    if (k == "headband") {
      if (a.f == TOP) return NONE;
      if (a.y == 1) return a.f == BACK && (a.x == 3 || a.x == 4) ? C.b : C.a;
      if (a.f == BACK && a.y >= 2 && a.y <= 3 && (a.x == 3 || a.x == 4)) return C.a;   // its tails
      return NONE;
    }
    if (k == "beanie") {
      if (a.f == TOP) return a.x % 2 ? C.a : sh(C.a, 0.9f);
      if (a.y <= 1) return a.x % 2 ? C.a : sh(C.a, 0.9f);
      if (a.y == 2) return C.b;
      return NONE;
    }
    // cap, straw hat, wide hat: their crowns are solid; the band round the head under them
    if (a.f == TOP) return k == "straw" ? ((a.x + a.y) % 2 ? C.a : sh(C.a, 0.86f)) : C.a;
    if (a.y == 0) return k == "cap" ? C.a : C.b;
    if (k == "cap" && a.f == FRONT && a.y == 1) return sh(C.a, 0.75f);
    return NONE;
  });
}

// ------------------------------------------------------------------ underwear
void paintUnder(Pen& P, const std::string& cut, Col c) {
  const bool drawers = cut == "drawers", band = cut == "band", vest = cut == "vest", one = cut == "onepiece";
  const Col trim = sh(c, 0.8f);
  P.part(BODY, false, [&](const At& a) -> Col {
    if (a.f == BOTTOM) return c;
    if (a.f == TOP) return (vest || one) && a.x >= 1 && a.x <= a.w - 2 && (a.x == 1 || a.x == a.w - 2) ? c : NONE;   // the straps
    if (!side(a.f)) return NONE;
    if (a.y >= 10) return a.y == 10 ? trim : c;                          // the smalls
    if ((vest || one) && a.y >= 1) return a.y == 1 && a.f == FRONT && mid(a) ? NONE : c;
    if ((vest || one) && a.y == 0 && (a.f == FRONT || a.f == BACK) && (a.x == 1 || a.x == a.w - 2)) return c;
    if (band && a.y >= 2 && a.y <= 4) return a.y == 4 ? trim : c;       // the chest band
    if (one && a.y >= 9) return c;
    return NONE;
  }, 0.03f);
  P.legs(false, [&](const At& a) -> Col {
    if (a.f == TOP) return c;
    if (a.f == BOTTOM || !side(a.f)) return NONE;
    const int last = drawers ? 6 : 1;
    if (a.y > last) return NONE;
    if (!drawers && innerSide(a) && a.y == 1) return trim;
    return a.y == last ? trim : c;
  }, 0.03f);
}
}  // namespace

void paintUnderwear(SkinImage& skin, const std::string& cut, const std::string& col) {
  Pen P{skin, 0x5eed1u, skin.slim};
  paintUnder(P, cut.empty() ? "smalls" : cut, hexc(col.empty() ? "#e8e0cc" : col));
}

static void paintOne(Pen& P, const Garment& g) {
  switch (g.slot()) {
    case CL_SHIRT: paintShirt(P, g); break;
    case CL_LEGS: paintLegs(P, g); break;
    case CL_FEET: paintFeet(P, g); break;
    case CL_SOCKS: paintSocks(P, g); break;
    case CL_HANDS: paintHands(P, g); break;
    case CL_WAIST: paintWaist(P, g); break;
    case CL_COAT: paintCoat(P, g); break;
    case CL_NECK: paintNeck(P, g); break;
    case CL_FACE: paintFace(P, g); break;
    case CL_HEAD: paintHead(P, g); break;
    default: break;
  }
}

void garmentGearLook(GearLook& G, const std::array<Garment, CL_COUNT>& c, const WornSet* worn) {
  WornSet w; if (worn) w = *worn;
  w.clothes = c;
  auto shown = [&](int s) { return !c[s].empty() && clothLayer(w, s).shapeShown; };
  auto col = [&](int s, int i) { return hexc(c[s].cols[(size_t)i]).c; };
  // the head: a hat's crown and brim, or a hood
  G.hat = "none"; G.hood = false;
  if (shown(CL_HEAD)) {
    const std::string& h = c[CL_HEAD].cut;
    if (h == "hood") G.hood = true;
    else if (h == "cap") G.hat = "cap";
    else if (h == "straw") G.hat = "straw";
    else if (h == "widehat") G.hat = "wide";
    G.hatCol = col(CL_HEAD, 0);
  }
  // the colours the shapes take: the coat's (else the shirt's) main and trim, the legs', the feet's
  if (!c[CL_COAT].empty()) { G.cols[0] = col(CL_COAT, 0); G.cols[1] = col(CL_COAT, 1); }
  else if (!c[CL_SHIRT].empty()) { G.cols[0] = col(CL_SHIRT, 0); G.cols[1] = col(CL_SHIRT, 1); }
  if (!c[CL_LEGS].empty()) G.cols[2] = col(CL_LEGS, 0);
  if (!c[CL_FEET].empty()) G.cols[3] = col(CL_FEET, 0);
  G.extra = G.hood ? col(CL_HEAD, 0) : !c[CL_WAIST].empty() ? col(CL_WAIST, 0) : G.extra;
  G.robe = shown(CL_COAT) && c[CL_COAT].cut == "robe";
  G.coatTails = shown(CL_COAT) && c[CL_COAT].cut == "longcoat";
  G.skirt = shown(CL_LEGS) ? (c[CL_LEGS].cut == "longskirt" ? 2 : c[CL_LEGS].cut == "skirt" || c[CL_LEGS].cut == "kilt" ? 1 : 0) : 0;
  G.mantle = shown(CL_NECK) && c[CL_NECK].cut == "mantle";
  G.apron = shown(CL_WAIST) && c[CL_WAIST].cut == "apron";
  G.gloves = shown(CL_HANDS);
  G.beltPick = !(shown(CL_WAIST) && (c[CL_WAIST].cut == "belt" || c[CL_WAIST].cut == "pouchbelt"));
  G.tabard = false;
}

void dressSkin(SkinImage& skin, const std::array<Garment, CL_COUNT>& clothes, const WornSet* worn) {
  bool any = false;
  for (auto& g : clothes) any |= !g.empty();
  if (!any) return;
  Pen P{skin, 0x0c107u, skin.slim};
  auto G = gearRead(skin.px.data());
  P.solidHats = G.has_value();
  for (int s : clothPaintOrder()) {
    if (clothes[s].empty() || clothes[s].slot() != s) continue;
    P.layerSeed = s * 13 + 1;
    paintOne(P, clothes[s]);
  }
  // the shapes the clothes make, in the 3D look the skin carries (a plain skin has none: its clothes are paint)
  auto LP = lookPartsRead(skin.px.data());
  if (G) {
    if (!G->outfit.empty()) G->outfit.clear();   // (an old look's outfit: what's worn now is these clothes)
    garmentGearLook(*G, clothes, worn);
    if (LP) G->beltPick = true;   // (a made character's belt is its own piece, below)
    gearWrite(skin.px.data(), *G);
  }
  // a made character's parts: the belt its waist garment is (strap, buckle, loops: assets/look_parts.cpp), and the shoes'
  // height (bare feet without any)
  if (LP) {
    WornSet w = worn ? *worn : WornSet();
    w.clothes = clothes;
    const std::string& wk = clothes[CL_WAIST].cut;
    const bool shown = !wk.empty() && clothLayer(w, CL_WAIST).shapeShown;
    LP->belt = !shown ? 0 : wk == "belt" ? 1 : wk == "pouchbelt" ? 2 : wk == "sash" ? 3 : wk == "ropebelt" ? 4 : 0;
    if (LP->belt) {
      const Pal C = palOf(clothes[CL_WAIST]);
      auto mute = [](vec3 c) { const float l = c.r * 0.3f + c.g * 0.59f + c.b * 0.11f; return (c + (vec3(l) - c) * 0.14f) * 0.94f; };
      LP->beltCol = mute(C.a.c); LP->buckleCol = LP->belt == 3 || LP->belt == 4 ? mute(C.a.c) : mute(C.b.c);
    }
    const std::string& fk = clothes[CL_FEET].cut;
    LP->boots = fk == "boots" ? 4 : fk == "tallboots" ? 7 : fk == "furboots" ? 5 : fk == "shoes" ? 2 : 0;
    lookPartsWrite(skin.px.data(), *LP);
  }
}

SkinImage garmentPicture(const Garment& g, bool slim) {
  SkinImage s;
  s.slim = slim;
  for (size_t i = 3; i < s.px.size(); i += 4) s.px[i] = 0;
  if (g.empty()) return s;
  Pen P{s, 0x17e3u, slim};
  P.outerToBase = true;
  paintOne(P, g);
  return s;
}

} // namespace dq
