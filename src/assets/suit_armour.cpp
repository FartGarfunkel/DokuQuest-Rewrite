// assets/suit_armour.cpp — the space suits' pictures (space, stage 3; sim/suit.h): each Mk painted here as an armour
// material of its own, both layers of the armour picture's layout (128 x 64, twice the 64 x 32 layout), so a suit worn
// shows on the body as armour does, in either look, and its pieces stand as items like armour's (assets/item_lowpoly_armour).
// What's painted, round the same pattern in each Mk's colours: the helmet a shell with a wide visor across its face, a
// grey collar ring; the suit's chest a panel and a small control box with three lit dots, its back the air pack (two
// tanks), a stripe down each side; the arms with a shoulder stripe, padded elbows and gloves; the legs knee pads and a
// stripe down the front; the boots heavy, with a darker sole and a toe cap. The first, the Patchwork, is sewn from patches.
#include "assets/pack_armor.h"
#include "common/noise.h"

namespace dq {

namespace {

struct Pal { const char* mat; u32 base, base2, accent, joint, dark, visor, visorHi, glow; bool patches; };
constexpr u32 C(int r, int g, int b) { return (u32)r | (u32)g << 8 | (u32)b << 16 | 0xFF000000u; }
const Pal PALS[] = {
  {"patchwork",  C(222, 218, 206), C(204, 198, 182), C(222, 118, 40),  C(118, 122, 130), C(64, 66, 72),  C(28, 58, 70),  C(120, 190, 210), C(120, 255, 150), true},
  {"voidwalker", C(112, 120, 132), C(98, 106, 118),  C(40, 196, 190),  C(70, 74, 84),    C(36, 38, 44),  C(20, 40, 48),  C(110, 220, 230), C(80, 240, 255),  false},
  {"pathfinder", C(196, 180, 140), C(180, 164, 124), C(214, 168, 60),  C(116, 98, 70),   C(70, 58, 44),  C(48, 40, 24),  C(240, 200, 110), C(255, 200, 80),  false},
  {"deepfarer",  C(44, 58, 96),    C(38, 50, 84),    C(214, 58, 52),   C(200, 204, 214), C(26, 30, 44),  C(16, 20, 30),  C(150, 170, 230), C(255, 90, 80),   false},
  {"starborn",   C(238, 236, 244), C(222, 220, 232), C(222, 186, 84),  C(150, 120, 200), C(70, 60, 96),  C(36, 20, 60),  C(200, 160, 255), C(210, 150, 255), false},
};

struct Paint {
  ArmorLayer& L; int k;   // k: pixels a layout unit
  void rect(int x0, int y0, int x1, int y1, u32 c) {   // layout units, end exclusive
    for (int y = y0 * k; y < y1 * k; y++) for (int x = x0 * k; x < x1 * k; x++) put(x, y, c);
  }
  void put(int x, int y, u32 c) {
    if (x < 0 || y < 0 || x >= L.w || y >= L.h) return;
    u8* q = &L.rgba[((size_t)y * L.w + x) * 4]; q[0] = c & 255; q[1] = (c >> 8) & 255; q[2] = (c >> 16) & 255; q[3] = c >> 24;
  }
  u32 get(int x, int y) const { const u8* q = &L.rgba[((size_t)y * L.w + x) * 4]; return (u32)q[0] | (u32)q[1] << 8 | (u32)q[2] << 16 | (u32)q[3] << 24; }
  // the cloth's weave: each pixel a shade either way of its colour (a hash: the same every time)
  void weave(int x0, int y0, int x1, int y1, int seed) {
    for (int y = y0 * k; y < y1 * k; y++) for (int x = x0 * k; x < x1 * k; x++) {
      const u32 c = get(x, y); if (!(c >> 24)) continue;
      const int d = (int)(hash32(x, y, seed, 41) % 15) - 7;   // (the grain of the game's own cloth pictures)
      auto ch = [&](int s) { return std::clamp((int)((c >> s) & 255) + d, 0, 255); };
      put(x, y, (u32)ch(0) | (u32)ch(8) << 8 | (u32)ch(16) << 16 | 0xFF000000u);
    }
  }
  // a patch sewn on: a slightly other cloth, its edge stitched
  void patch(int x0, int y0, int x1, int y1, u32 c, u32 stitch) {
    for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) {
      const bool edge = x == x0 || y == y0 || x == x1 - 1 || y == y1 - 1;
      put(x, y, edge && ((x + y) % 2 == 0) ? stitch : c);
    }
  }
};

ArmorLayer blank() { ArmorLayer L; L.w = 128; L.h = 64; L.rgba.assign((size_t)L.w * L.h * 4, 0); return L; }

// a box of the skin layout (u, v; w x h x d): its six faces as the layout lays them
struct Box { int u, v, w, h, d; };
void faces(Paint& P, Box b, u32 side, u32 top, u32 bottom) {
  P.rect(b.u + b.d, b.v, b.u + b.d + b.w, b.v + b.d, top);
  P.rect(b.u + b.d + b.w, b.v, b.u + b.d + 2 * b.w, b.v + b.d, bottom);
  P.rect(b.u, b.v + b.d, b.u + 2 * (b.d + b.w), b.v + b.d + b.h, side);
}

void paintLayer1(const Pal& c, ArmorLayer& L) {
  Paint P{L, L.w / 64};
  const int k = P.k;
  // the helmet: a shell, the visor across its face, the collar ring
  faces(P, {0, 0, 8, 8, 8}, c.base, c.base, c.dark);
  P.rect(8, 0, 16, 2, c.accent);                         // a stripe over the crown, front to back
  P.rect(0, 15, 32, 16, c.joint);                        // the collar ring
  P.rect(9, 9, 15, 14, c.visor);                         // the visor
  for (int i = 0; i < 4 * k; i++) P.put(9 * k + 1 + i, 9 * k + 1 + i / 2, c.visorHi);   // its gleam
  P.rect(0, 10, 1, 13, c.joint); P.rect(23, 10, 24, 13, c.joint);   // the ear pieces
  // the suit's chest and back
  faces(P, {16, 16, 8, 12, 4}, c.base, c.base, c.dark);
  // (the chest unit, its lights and the air pack are solid pieces now: assets/suit_model.cpp) the cloth's seams: a zip
  // down the front, quilting across the chest and back, a stripe down each side
  for (int y = 20 * k; y < 32 * k; y++) { P.put(24 * k - 1, y, c.joint); P.put(24 * k, y, c.dark); }
  for (int y : {23, 26, 29}) for (int x = 16 * k; x < 40 * k; x++) if (x % 3) P.put(x, y * k, c.base2);
  P.rect(16, 21, 20, 23, c.accent); P.rect(28, 21, 32, 23, c.accent);   // a stripe down each side
  P.rect(16, 30, 40, 32, c.joint);                       // the belt
  // the arms: shoulder stripe, padded elbows, gloves
  faces(P, {40, 16, 4, 12, 4}, c.base, c.accent, c.dark);
  P.rect(40, 21, 56, 22, c.accent);
  P.rect(40, 25, 56, 27, c.joint);
  P.rect(40, 29, 56, 32, c.dark);
  for (int y : {23, 28}) for (int x = 40 * k; x < 56 * k; x++) if (x % 3) P.put(x, y * k, c.base2);   // quilting
  // the boots (the legs' box, worn low): heavy, a toe cap, a darker sole
  faces(P, {0, 16, 4, 12, 4}, 0, c.dark, c.dark);
  P.rect(0, 26, 16, 32, c.dark);
  P.rect(4, 29, 8, 31, c.joint);                         // the toe cap
  P.rect(0, 31, 16, 32, C(28, 28, 32));                  // the sole
  P.rect(0, 26, 16, 27, c.joint);                        // the cuff
  P.weave(0, 0, 64, 32, 1);
  if (c.patches) {   // sewn from patches: a few on the chest, the arms and the back
    const int pk = k;
    P.patch(17 * pk, 26 * pk, 20 * pk, 29 * pk, c.base2, c.joint);
    P.patch(29 * pk, 24 * pk, 32 * pk, 28 * pk, C(214, 206, 186), c.joint);
    P.patch(41 * pk, 22 * pk, 44 * pk, 25 * pk, c.base2, c.joint);
    P.patch(53 * pk, 22 * pk, 56 * pk, 25 * pk, C(212, 200, 176), c.joint);
    P.patch(25 * pk, 9 * pk, 31 * pk, 13 * pk, c.base2, c.joint);
  }
}

void paintLayer2(const Pal& c, ArmorLayer& L) {
  Paint P{L, L.w / 64};
  // the waist
  faces(P, {16, 16, 8, 12, 4}, c.base, c.base, c.dark);
  P.rect(16, 20, 40, 22, c.joint);
  // the legs: a stripe down the front, knee pads
  faces(P, {0, 16, 4, 12, 4}, c.base, c.base, c.dark);
  P.rect(5, 20, 7, 32, c.accent);
  P.rect(0, 25, 16, 28, c.joint);
  P.rect(4, 25, 8, 28, c.dark);
  P.weave(0, 0, 64, 32, 2);
  if (c.patches) { const int pk = P.k; P.patch(9 * pk, 21 * pk, 12 * pk, 24 * pk, c.base2, c.joint); P.patch(1 * pk, 28 * pk, 4 * pk, 31 * pk, C(214, 206, 186), c.joint); }
}

}  // namespace

void paintSuitArmour() {
  for (const Pal& c : PALS) {
    ArmorLayer l1 = blank(), l2 = blank();
    paintLayer1(c, l1); paintLayer2(c, l2);
    addPaintedArmor(c.mat, std::move(l1), std::move(l2));
  }
}

u32 suitGloveColour(const std::string& mat) {
  for (const Pal& c : PALS) if (mat == c.mat) return c.dark | 0xFF000000u;
  return 0;
}
bool suitArmourMat(const std::string& mat) {
  for (const Pal& c : PALS) if (mat == c.mat) return true;
  return false;
}

} // namespace dq
