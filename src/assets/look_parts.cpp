// assets/look_parts.cpp — a made character's chosen parts (see look_parts.h): the lists, the peoples, the record in the
// skin's corner, the pictures the parts are painted with, and the pieces, built in planes with the low-poly kit
// (assets/item_lowpoly_kit.h) and painted texel for texel.
#include <cmath>
#include "assets/look_parts.h"
#include "assets/item_lowpoly_kit.h"
#include "assets/char_lowpoly.h"
#include "assets/tileset.h"
#include "common/noise.h"
#include <mutex>

namespace dq {

using namespace lpi;

// ------------------------------------------------------------------ the lists
const std::vector<PartChoice>& lookHairStyles() {
  static const std::vector<PartChoice> L = {
    {"bald", "Bald"},
    // short (above the ears and the nape)
    {"buzz", "Buzzed", 0}, {"crew", "Crew cut", 0}, {"crop", "Cropped", 0}, {"short", "Short", 0}, {"sidepart", "Side part", 0},
    {"curtains", "Middle part", 0}, {"messy", "Messy", 0}, {"slicked", "Slicked back", 0}, {"quiff", "Quiff", 0},
    {"spiky", "Spiky", 0}, {"undercut", "Undercut", 0}, {"sides", "Shaved sides", 0}, {"mohawk", "Crest", 0},
    {"fauxhawk", "Short crest", 0}, {"bowl", "Bowl cut", 0}, {"shortcurls", "Short curls", 0}, {"pixie", "Pixie cut", 0},
    // medium (to the jaw or the neck)
    {"bob", "Bob", 1}, {"longbob", "Long bob", 1}, {"fringe", "Straight fringe", 1}, {"shag", "Shaggy", 1},
    {"wavy", "Wavy", 1}, {"mullet", "Long at the back", 1}, {"bun", "Topknot", 1}, {"lowbun", "Low bun", 1},
    {"twinbuns", "Twin buns", 1}, {"pigtails", "Pigtails", 1}, {"curly", "Curly", 1},
    // long (to the shoulder blades)
    {"long", "Long", 2}, {"waves", "Long waves", 2}, {"longcurls", "Long curls", 2}, {"tail", "Ponytail", 2},
    {"lowtail", "Low ponytail", 2}, {"halfup", "Half up", 2}, {"braids", "Two braids", 2}, {"braid", "One braid", 2},
    {"sidebraid", "Side braid", 2}, {"locs", "Locs", 2}, {"crown", "Braided crown", 1},
    // big
    {"afro", "Big curls", 3}, {"puffs", "Two puffs", 3},
    // the peoples' own: feathers, fronds, fins, plates
    {"feathers", "Feather crest", 3}, {"plumes", "Swept plumes", 3}, {"fronds", "Leaf fronds", 3}, {"petals", "Petals", 3},
    {"finned", "Fin crest", 3}, {"antenna", "Antenna", 3}, {"plates", "Head plates", 0}, {"mane", "Mane", 2},
  };
  return L;
}
const std::vector<PartChoice>& lookBeards() {
  static const std::vector<PartChoice> L = {
    {"none", "None"}, {"stubble", "Stubble"}, {"moustache", "Moustache"}, {"handlebar", "Handlebar"}, {"walrus", "Walrus"},
    {"chevron", "Thick moustache"}, {"goatee", "Goatee"}, {"soulpatch", "Soul patch"}, {"chinstrap", "Chin strap"},
    {"mutton", "Side whiskers"}, {"short", "Short beard"}, {"full", "Full beard"}, {"long", "Long beard"},
    {"braided", "Braided"}, {"forked", "Forked"}, {"wizard", "Wizard (long)"},
  };
  return L;
}
const std::vector<PartChoice>& lookEars() {
  static const std::vector<PartChoice> L = {
    {"none", "Plain"}, {"round", "Round"}, {"small", "Small pointed"}, {"pointed", "Pointed"}, {"long", "Long pointed"},
    {"wide", "Wide"}, {"fox", "Fox ears"}, {"cat", "Cat ears"}, {"floppy", "Floppy"}, {"fins", "Fins"}, {"robot", "Discs"},
  };
  return L;
}
const std::vector<PartChoice>& lookMuzzles() {
  static const std::vector<PartChoice> L = {
    {"none", "None"}, {"fox", "Fox muzzle"}, {"ape", "Broad muzzle"}, {"beak", "Short beak"}, {"hooked", "Hooked beak"},
    {"longbeak", "Long beak"}, {"snout", "Long snout"}, {"frog", "Wide mouth"},
  };
  return L;
}
const std::vector<PartChoice>& lookTails() {
  static const std::vector<PartChoice> L = {{"none", "None"}, {"thin", "Thin"}, {"bushy", "Bushy"}, {"thick", "Thick"}, {"fin", "Fin"}, {"plumes", "Plumes"}};
  return L;
}
int partIndex(const std::vector<PartChoice>& l, const std::string& k) { for (size_t i = 0; i < l.size(); i++) if (k == l[i].key) return (int)i; return 0; }

// the peoples: our own, each the base body with its own tones and its usual parts
const std::vector<People>& lookPeoples() {
  static const std::vector<People> P = {
    {"human", "Human", "The base body, as it is", {}, "short", "none", "none", "none", 1.0f, 1.0f, "round"},
    {"elf", "Elf", "Tall and slight, with long pointed ears", {}, "long", "long", "none", "none", 1.06f, 0.92f, "almond"},
    {"dwarf", "Dwarf", "Short and broad, often bearded", {}, "short", "round", "none", "none", 0.86f, 1.18f, "narrow"},
    {"halfling", "Halfling", "Small, round-cheeked, curly-haired", {}, "shortcurls", "small", "none", "none", 0.8f, 1.0f, "large"},
    {"gnome", "Gnome", "Small and quick, a big nose and pointed ears", {}, "shag", "small", "none", "none", 0.78f, 0.95f, "round"},
    {"goliath", "Goliath", "A head taller than anyone, stone-grey", {"#9a9ca0", "#8a8c90", "#7a7c80", "#a8a49a", "#6a6c70", "#b0ada4"}, "bald", "round", "none", "none", 1.15f, 1.15f, "narrow"},
    {"plumed", "Plumed", "Bird folk: a beak, a crest of feathers", {"#c8a070", "#a07850", "#e0c8a0", "#8a8c90", "#5a6a8a", "#c86a4a", "#e8e0d0", "#6a5040"},
     "feathers", "none", "beak", "plumes", 0.98f, 0.9f, "bright"},
    {"leafkin", "Leafkin", "Plant folk: leaves for hair, bark and moss for skin", {"#8aa66a", "#6a8a4a", "#4e6e3a", "#a0b060", "#7a9a5a", "#5a7a4a", "#b0c080", "#8a7a4a"},
     "fronds", "small", "none", "none", 0.96f, 0.95f, "large"},
    {"finfolk", "Finfolk", "Sea folk: fins, scales and wide eyes", {"#7ab0c0", "#5a90a8", "#4a7a9a", "#8ac0b0", "#6aa098", "#a0c8d0", "#5a6a9a", "#9ab0c8"},
     "finned", "fins", "none", "fin", 1.0f, 1.0f, "large"},
    {"vulpin", "Vulpin", "Fox folk: tall ears, a muzzle, a bushy tail", {"#c87a40", "#a85a2a", "#e0b070", "#6a4a3a", "#e8e0d0", "#8a6a50", "#504040", "#d89a60"},
     "short", "fox", "fox", "bushy", 0.97f, 0.95f, "almond"},
    {"simian", "Simian", "Ape folk: a broad muzzle, a heavy brow, strong arms", {"#8a6a50", "#6a5040", "#a08060", "#5a4a40", "#c0a080", "#4a3a30"},
     "mane", "round", "ape", "none", 1.0f, 1.12f, "narrow"},
    {"frogkin", "Frogkin", "Small marsh folk: a wide mouth and great eyes", {"#8ab04a", "#6a9a3a", "#a8c860", "#c8b84a", "#5a8a6a", "#9a7a3a"},
     "bald", "none", "frog", "none", 0.82f, 1.05f, "large"},
    {"automaton", "Automaton", "Made folk: plated metal, glowing eyes, an antenna", {"#a8acb4", "#8a8e96", "#6a6e76", "#c0a070", "#b08060", "#d0d4dc", "#4a4e56"},
     "antenna", "robot", "none", "none", 1.0f, 1.05f, "glow"},
  };
  return P;
}
const People* lookPeople(const std::string& k) { for (auto& p : lookPeoples()) if (k == p.key) return &p; return nullptr; }

// ------------------------------------------------------------------ the record in the skin's corner
namespace {
constexpr int LP_X = 56, LP_Y = 20, LP_N = 32;   // 32 pixels: 96 bytes
constexpr u8 MAGIC0 = 76, MAGIC1 = 80, VER = 1;
}
bool LookParts::operator==(const LookParts& o) const {
  return people == o.people && hair == o.hair && beard == o.beard && ears == o.ears && muzzle == o.muzzle && tail == o.tail && belt == o.belt && boots == o.boots &&
         tips == o.tips && hairCol == o.hairCol && tipCol == o.tipCol && beardCol == o.beardCol && skin == o.skin && extraCol == o.extraCol && beltCol == o.beltCol && buckleCol == o.buckleCol;
}
static std::vector<u8> lpBytes(const LookParts& P) {
  std::vector<u8> b = {MAGIC0, MAGIC1, VER, P.people, P.hair, P.beard, P.ears, P.muzzle, P.tail, P.belt, P.boots, (u8)(P.tips ? 1 : 0)};
  for (vec3 c : {P.hairCol, P.tipCol, P.beardCol, P.skin, P.extraCol, P.beltCol, P.buckleCol}) for (int k = 0; k < 3; k++) b.push_back((u8)clampv((int)std::lround(c[k]), 0, 255));
  int s = 0; for (u8 v : b) s = (s + v) & 255;
  b.push_back((u8)s);
  return b;
}
u64 LookParts::hash() const { u64 h = 1469598103934665603ull; for (u8 v : lpBytes(*this)) { h ^= v; h *= 1099511628211ull; } return h; }
void lookPartsWrite(u8* px, const LookParts& P) {
  auto b = lpBytes(P);
  for (int i = 0; i < LP_N; i++) {
    u8* o = px + ((size_t)(LP_Y + i / 8) * 64 + LP_X + (i % 8)) * 4;
    for (int k = 0; k < 3; k++) o[k] = (u8)(i * 3 + k < (int)b.size() ? b[(size_t)(i * 3 + k)] : 0);
    o[3] = 255;
  }
}
std::optional<LookParts> lookPartsRead(const u8* px) {
  if (!px) return std::nullopt;
  std::vector<u8> b;
  for (int i = 0; i < LP_N; i++) {
    const u8* o = px + ((size_t)(LP_Y + i / 8) * 64 + LP_X + (i % 8)) * 4;
    if (o[3] != 255) return std::nullopt;
    b.push_back(o[0]); b.push_back(o[1]); b.push_back(o[2]);
  }
  if (b[0] != MAGIC0 || b[1] != MAGIC1 || b[2] != VER) return std::nullopt;
  const size_t n = 12 + 7 * 3;
  int s = 0; for (size_t i = 0; i < n; i++) s = (s + b[i]) & 255;
  if (s != b[n]) return std::nullopt;
  LookParts P;
  P.people = b[3]; P.hair = b[4]; P.beard = b[5]; P.ears = b[6]; P.muzzle = b[7]; P.tail = b[8]; P.belt = b[9]; P.boots = b[10]; P.tips = b[11] & 1;
  auto C = [&](size_t i) { return vec3(b[i], b[i + 1], b[i + 2]); };
  P.hairCol = C(12); P.tipCol = C(15); P.beardCol = C(18); P.skin = C(21); P.extraCol = C(24); P.beltCol = C(27); P.buckleCol = C(30);
  if (P.hair >= lookHairStyles().size()) P.hair = 0;
  if (P.beard >= lookBeards().size()) P.beard = 0;
  if (P.ears >= lookEars().size()) P.ears = 0;
  if (P.muzzle >= lookMuzzles().size()) P.muzzle = 0;
  if (P.tail >= lookTails().size()) P.tail = 0;
  if (P.people >= lookPeoples().size()) P.people = 0;
  return P;
}

// ------------------------------------------------------------------ the pictures
// One picture for a record: 64 x 96 texels, six 32 x 32 regions, each painted in the pack's hand
namespace {
enum Region { R_HAIR, R_BEARD, R_SKIN, R_HORN, R_LEATHER, R_METAL, R_COUNT };
const ivec2 REG[R_COUNT] = {{0, 0}, {32, 0}, {0, 32}, {32, 32}, {0, 64}, {32, 64}};
std::shared_ptr<VoxelTexture> paintPictures(const LookParts& P) {
  auto T = std::make_shared<VoxelTexture>();
  T->w = 64; T->h = 96; T->px.assign((size_t)T->w * T->h * 4, 255);
  auto put = [&](int r, int x, int y, vec3 c) {
    u8* o = T->px.data() + ((size_t)(REG[r].y + y) * T->w + REG[r].x + x) * 4;
    for (int k = 0; k < 3; k++) o[k] = (u8)clampv((int)std::lround(c[k]), 0, 255);
    o[3] = 255;
  };
  auto n = [](int x, int y, int s) { return ((int)(hash32(x, y, s, 911) % 1000) / 1000.f - 0.5f); };
  for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) {
    // hair: strands down the piece, every third darker and a lighter one beside it, a sheen at the top, darker ends
    {
      // (clumped as the pack's hair is: strands of two or three texels, a dark parting between some, a lit one on others)
      const u32 hx = hash32(x / 2, 0, 17, 5) % 6, h1 = hash32(x, 1, 17, 6) % 4;
      const float strand = (x % 2 == 0 && hx < 2) ? 0.74f : hx == 5 ? 1.12f : h1 == 0 ? 0.9f : 1.0f;
      const float k = strand * (1 + n(x, 0, 3) * 0.12f + n(x, y, 4) * 0.08f) * (y < 4 ? 1.08f : y > 25 ? 0.86f : 1.f);
      vec3 c = P.hairCol;
      if (P.tips && y > 22) c = c + (P.tipCol - c) * std::min(1.f, (y - 22) / 6.f);
      put(R_HAIR, x, y, c * k);
    }
    // a beard: finer strands
    put(R_BEARD, x, y, P.beardCol * ((x % 2 ? 0.86f : 1.06f) * (1 + n(x, y, 5) * 0.1f)));
    // skin: smooth, a faint grain
    put(R_SKIN, x, y, P.skin * (1 + n(x, y, 6) * 0.05f));
    // horn, beak, fin: growth bands across, a darker tip end
    put(R_HORN, x, y, P.extraCol * ((y % 4 == 0 ? 0.86f : 1.0f) * (1 + n(x, y, 7) * 0.08f) * (y > 24 ? 0.82f : 1.f)));
    // worn leather: grain, stitching along both edges, darker borders
    {
      float k = 1 + n(x, y, 8) * 0.16f;
      if (y == 0 || y == 31 || x == 0 || x == 31) k *= 0.72f;
      if ((y == 2 || y == 29) && x % 3 != 2) k *= 1.28f;   // the stitches
      put(R_LEATHER, x, y, P.beltCol * k);
    }
    // metal: lit from the top left, darker to the bottom right, dark edges, a glint
    {
      float k = 1.18f - 0.36f * (x + y) / 62.f;
      if (x == 0 || y == 0) k *= 1.15f;
      if (x == 31 || y == 31) k *= 0.6f;
      if (x == 6 && y == 6) k *= 1.4f;
      put(R_METAL, x, y, P.buckleCol * k);
    }
  }
  return T;
}

// ---- building: the kit's planes, each paint a picture's region
struct Build {
  Kit K;
  std::vector<int> regionOf;   // paint index -> region (or -1: glowing, flat)
  std::vector<u32> glowOf;
  int fit = PF_FREE;           // what covers the head: what wouldn't fit under it left out
  bool helm = false;           // (fit == PF_SUIT)
  explicit Build(const TileSet& ts, const SpriteInfo& si) : K(ts, si) {}
  int region(Region r) { const int p = K.paint(flatP(voxRGBA(10 + (int)r, 0, 0))); if ((int)regionOf.size() <= p) { regionOf.resize((size_t)p + 1, 0); glowOf.resize((size_t)p + 1, 0); } regionOf[(size_t)p] = r; return p; }
  int glow(u32 c) { const int p = K.paint(glowP(c)); if ((int)regionOf.size() <= p) { regionOf.resize((size_t)p + 1, 0); glowOf.resize((size_t)p + 1, 0); } regionOf[(size_t)p] = -1; glowOf[(size_t)p] = c; return p; }
};

// the head (rounded, as made characters have it): how far out the hair sits round it at an angle (a rounded square)
float headR(float a) { return 4.45f + 0.15f * std::fabs(std::sin(2 * a)); }
constexpr float FRONT = -PI / 2;   // the face: -z
float fromFront(float a) { float d = std::fabs(std::remainder(a - FRONT, TAU)); return d; }   // 0 at the face .. PI at the back
float smooth01(float e0, float e1, float x) { const float t = clampv((x - e0) / (e1 - e0), 0.f, 1.f); return t * t * (3 - 2 * t); }

// a cap of hair over the head: n columns round it, each from its hairline up to the crown, `thick` off the head, its edge
// closed back to the head (no hollow showing); front, side, back: the hairline's height at the face, the ears, the nape
void cap(Build& B, int paint, float front, float side, float back, float thick, float crown = 8.85f, float bulk = 1.f) {
  Kit& K = B.K;
  const int n = 16;
  auto hairline = [&](float a) {
    const float d = fromFront(a);
    const float s = d < PI / 2 ? front + (side - front) * smooth01(0.85f, 1.45f, d) : side + (back - side) * smooth01(1.75f, 2.6f, d);
    return B.helm ? std::max(s, -0.4f) : s;
  };
  if (B.fit != PF_FREE) { thick = std::min(thick, 0.18f); bulk = 1; crown = std::min(crown, 8.8f); }   // (pressed close under a hat or a helmet)
  const float bottomY = std::min(front, std::min(side, back));
  auto P = [&](float a, float y, float out) {
    float r = headR(a) + out;
    if (bulk != 1) { const float t = clampv((y - bottomY) / std::max(0.5f, crown - bottomY), 0.f, 1.f); r *= 1 + (bulk - 1) * std::sin(PI * std::min(1.f, t * 1.25f)); }
    if (y > 7.2f) r *= std::max(0.f, 1 - std::pow((y - 7.2f) / (crown - 7.2f), 1.8f));   // the crown rounded over
    else if (y < 2.f) r *= 1 - (2.f - y) * 0.015f;
    return vec3(std::cos(a) * r, y, std::sin(a) * r);
  };
  for (int j = 0; j < n; j++) {
    const float a0 = FRONT + (j - 0.5f) * TAU / n, a1 = a0 + TAU / n;
    const float b0 = hairline(a0), b1 = hairline(a1);
    // the rows up the column: from the hairline to 7.2, then over the crown
    const float ys[] = {0, 0.34f, 0.67f, 1.f};
    for (int k = 0; k < 3; k++) {
      const float y00 = b0 + (7.2f - b0) * ys[k], y01 = b0 + (7.2f - b0) * ys[k + 1], y10 = b1 + (7.2f - b1) * ys[k], y11 = b1 + (7.2f - b1) * ys[k + 1];
      K.quad(P(a0, y00, thick), P(a1, y10, thick), P(a1, y11, thick), P(a0, y01, thick), paint, vec3(std::cos((a0 + a1) / 2), 0, std::sin((a0 + a1) / 2)));
    }
    for (float y : {7.2f, 8.0f, 8.5f}) {
      const float y2 = y == 7.2f ? 8.0f : y == 8.0f ? 8.5f : crown;
      K.quad(P(a0, y, thick), P(a1, y, thick), P(a1, y2, thick), P(a0, y2, thick), paint, vec3(std::cos((a0 + a1) / 2), 1, std::sin((a0 + a1) / 2)));
    }
    // the edge turned in to the head
    K.quad(P(a0, b0, thick), P(a1, b1, thick), P(a1, b1, -0.3f), P(a0, b0, -0.3f), paint, vec3(std::cos((a0 + a1) / 2), -1, std::sin((a0 + a1) / 2)));
  }
}
// a lock: a tapering piece of hair from a to b (w wide across, t thick), its strands down it
void lock(Build& B, int paint, vec3 a, vec3 b, float w0, float w1, float t0, float t1, vec3 across = vec3(1, 0, 0)) {
  const vec3 d = b - a;
  if (glm::length(d) < 1e-4f) return;
  const vec3 T = glm::normalize(d);
  vec3 A = glm::normalize(across - T * glm::dot(across, T));
  const vec3 D = glm::normalize(glm::cross(T, A));
  auto sec = [&](vec3 c, float w, float t, float s) {
    Sec q; q.c = c; q.a = A; q.d = D; q.t = s;
    q.pts = {{w, 0}, {w * 0.7f, t}, {-w * 0.7f, t}, {-w, 0}, {-w * 0.7f, -t}, {w * 0.7f, -t}};
    return q;
  };
  B.K.loft({sec(a, w0, t0, 0), sec((a + b) * 0.5f, (w0 + w1) * 0.5f * 1.04f, (t0 + t1) * 0.5f, 0.5f), sec(b, w1, t1, 1)}, {paint}, true, true);
}
void bun(Build& B, int paint, vec3 c, vec3 r) { B.K.ball(c, r, paint, 3, 8); }

// ---- the hair styles
void hair(Build& B, const std::string& k, int H) {
  Kit& K = B.K;
  if (k == "bald") return;
  const bool helm = B.fit != PF_FREE;   // (under anything: nothing standing up off the head)
  // the leafkin's fronds, the plumed folk's feathers, a fin, an antenna, plates: their own pieces, over a close cap
  if (k == "fronds" || k == "petals") {
    cap(B, H, 7.4f, 4.6f, 3.6f, 0.2f);
    if (helm) return;
    const int n = k == "fronds" ? 7 : 9;
    for (int i = 0; i < n; i++) {
      const float a = FRONT + TAU * (i + 0.5f) / n + 0.2f, r = k == "fronds" ? 4.2f : 3.6f;
      const vec3 root(std::cos(a) * 2.6f, 8.4f, std::sin(a) * 2.6f), tip(std::cos(a) * (r + 3.6f), k == "fronds" ? 9.4f : 10.4f, std::sin(a) * (r + 3.6f));
      lock(B, H, root, tip, 1.5f, 0.15f, 0.25f, 0.1f, vec3(-std::sin(a), 0, std::cos(a)));
    }
    if (k == "petals") bun(B, H, vec3(0, 9.4f, 0), vec3(1.4f, 0.9f, 1.4f));
    return;
  }
  if (k == "feathers" || k == "plumes") {
    cap(B, H, 7.0f, 4.8f, 3.2f, 0.3f);
    if (helm) return;
    const int n = k == "feathers" ? 4 : 5;
    for (int i = 0; i < n; i++) {
      const float z = -2.4f + i * 1.5f, h = k == "feathers" ? 2.6f + (i % 2) * 0.8f : 1.4f;
      const vec3 root(0, 8.6f - std::max(0.f, z) * 0.15f, z);
      lock(B, H, root, root + (k == "feathers" ? vec3(0, h, 2.2f) : vec3(0, h * 0.5f, 3.8f + i * 0.4f)), 0.9f, 0.12f, 0.6f, 0.1f, vec3(0, 0, 1));
    }
    return;
  }
  if (k == "finned") {
    cap(B, H, 7.6f, 5.2f, 4.2f, 0.15f);
    if (helm) return;
    K.plate(vec3(0, 8.8f, 0.2f), vec3(0, 0, 1), vec3(0, 1, 0), vec2(0, 0.8f), 0.18f,
            {{{-4.0f, -0.4f}, 0.18f, 0.05f, 0.3f}, {{-2.0f, 2.2f}, 0.18f, 0.05f, 0.3f}, {{1.0f, 2.8f}, 0.18f, 0.05f, 0.3f}, {{4.4f, 1.0f}, 0.18f, 0.05f, 0.3f}, {{4.6f, -0.6f}, 0.18f, 0.05f, 0.3f}},
            H, H, H);
    return;
  }
  if (k == "antenna") {
    if (helm) return;
    K.shaft(vec3(1.6f, 8.0f, 0.6f), vec3(2.2f, 11.4f, 1.2f), 0.28f, 0.18f, B.region(R_METAL), 5);
    K.ball(vec3(2.2f, 11.6f, 1.2f), vec3(0.55f), B.glow(voxRGBA(120, 230, 255)), 2, 6);
    return;
  }
  if (k == "plates") {   // a made head's plating: plates over the crown (under a hat or helmet: its own crown alone)
    if (B.fit != PF_FREE) return;
    const int M = B.region(R_METAL);
    for (int i = 0; i < 3; i++) K.box(vec3(0, 8.25f, -2.6f + i * 2.6f), vec3(1, 0, 0), vec3(0, 1, 0), vec3(0, 0, 1), vec3(3.9f - std::fabs(i - 1.f) * 0.4f, 0.4f, 1.15f), 0.2f, M);
    return;
  }
  // ---- caps: the hairline at the face, the ears, the nape; how thick
  struct Cap { float f, s, b, t; };
  Cap c{7.0f, 4.2f, 2.6f, 0.4f};
  const int len = [&] { for (auto& p : lookHairStyles()) if (k == p.key) return p.length; return 0; }();
  if (k == "buzz") c = {7.2f, 5.0f, 3.6f, 0.12f};
  else if (k == "crew") c = {7.1f, 4.6f, 3.0f, 0.22f};
  else if (k == "crop") c = {7.0f, 4.4f, 2.8f, 0.3f};
  else if (k == "undercut" || k == "sides" || k == "mohawk" || k == "fauxhawk") c = {7.2f, 5.6f, 4.0f, 0.1f};
  else if (k == "bowl") c = {6.0f, 4.0f, 3.0f, 0.55f};
  else if (len == 1) c = {6.9f, 1.4f, 1.0f, 0.6f};
  else if (len == 2) c = {6.9f, 1.0f, 0.6f, 0.55f};
  else if (len == 3) c = {6.8f, 2.6f, 1.6f, 0.7f};
  if (k == "mullet") c = {7.0f, 3.6f, 0.4f, 0.45f};
  if (k == "pixie") c = {6.6f, 3.6f, 2.2f, 0.45f};
  if (k == "tail" || k == "lowtail" || k == "bun" || k == "lowbun" || k == "braid" || k == "braids" || k == "crown" || k == "twinbuns" || k == "puffs" || k == "pigtails")
    c = {7.0f, 3.6f, 2.6f, 0.35f};   // (pulled back: close to the head)
  if (k == "afro" && !helm) {   // a big round head of curls over a close cap: fullest over the crown, the face and the ears clear
    cap(B, H, 6.9f, 3.0f, 1.8f, 0.35f);
    K.ball(vec3(0, 8.3f, 1.1f), vec3(5.9f, 4.1f, 5.6f), H, 4, 12);
    return;
  }
  if (B.fit == PF_SUIT && len >= 1) c.s = std::max(c.s, 0.0f), c.b = std::max(c.b, 0.0f);
  if (k == "curly" && !helm) c.t = 0.9f;
  cap(B, H, c.f, c.s, c.b, c.t);
  // ---- the fringe (in front of the brow, never over the eyes)
  auto fr = [&](float x0, float x1, float yTop, float yBot, float z = -4.55f) {
    if (helm) { x0 = clampv(x0, -2.5f, 2.5f); x1 = clampv(x1, -2.5f, 2.5f); z = -4.35f; yTop = std::min(yTop, 7.0f); if (x1 - x0 < 0.6f) return; }   // (pressed close under a hat or a helmet)
    lock(B, H, vec3((x0 + x1) * 0.5f, yTop, z), vec3((x0 + x1) * 0.5f, yBot, z - 0.15f), (x1 - x0) * 0.5f, (x1 - x0) * 0.48f, helm ? 0.25f : 0.35f, helm ? 0.22f : 0.3f);
  };
  if (k == "fringe" || k == "bowl" || k == "bob" || k == "longbob") fr(-3.9f, 3.9f, 7.4f, 6.05f);
  else if (k == "sidepart" || k == "short" || k == "messy" || k == "shag") fr(-3.8f, 1.2f, 7.4f, 6.3f);
  else if (k == "curtains" || k == "long" || k == "wavy" || k == "waves" || k == "halfup") { fr(-3.9f, -1.2f, 7.4f, 6.1f); fr(1.2f, 3.9f, 7.4f, 6.1f); }
  else if (k == "pixie") fr(-3.6f, 2.0f, 7.3f, 6.2f);
  if (k == "spiky" || k == "messy") for (int i = 0; i < 5; i++) {   // points from the front of the crown
    const float x = -2.8f + i * 1.4f;
    if (!helm) lock(B, H, vec3(x, 7.4f, -3.6f), vec3(x * 1.1f, helm ? 7.9f : 8.6f + (i % 2) * 0.6f, -5.0f), 0.7f, 0.08f, 0.5f, 0.08f);
  }
  // ---- what stands up off the head (left out under a helmet)
  if (!helm) {
    if (k == "quiff") bun(B, H, vec3(0, 8.6f, -2.6f), vec3(3.0f, 1.3f, 1.9f));
    if (k == "slicked") lock(B, H, vec3(0, 8.4f, -2.8f), vec3(0, 8.2f, 3.6f), 3.6f, 3.4f, 0.5f, 0.4f);
    if (k == "mohawk") for (int i = 0; i < 5; i++) lock(B, H, vec3(0, 8.5f - std::fabs(i - 2.f) * 0.25f, -3.2f + i * 1.6f), vec3(0, 11.0f - std::fabs(i - 2.f) * 0.5f, -3.0f + i * 1.7f), 0.95f, 0.5f, 0.9f, 0.15f, vec3(0, 0, 1));
    if (k == "fauxhawk") lock(B, H, vec3(0, 8.6f, -3.0f), vec3(0, 9.6f, 2.6f), 1.4f, 0.8f, 0.9f, 0.5f, vec3(1, 0, 0));
    if (k == "bun") { bun(B, H, vec3(0, 9.7f, 0.8f), vec3(1.7f, 1.3f, 1.7f)); }
    if (k == "twinbuns") for (float s : {-1.f, 1.f}) bun(B, H, vec3(s * 2.9f, 8.9f, 1.0f), vec3(1.4f));
    if (k == "puffs") for (float s : {-1.f, 1.f}) bun(B, H, vec3(s * 3.4f, 8.6f, 0.6f), vec3(2.3f));
    if (k == "curly" || k == "shortcurls" || k == "longcurls") for (int i = 0; i < 10; i++) {
      const float a = TAU * i / 10, y = 6.6f + (i % 3) * 0.7f;
      const float rr = headR(a) + (k == "shortcurls" ? 0.25f : 0.55f);
      bun(B, H, vec3(std::cos(a) * rr, y, std::sin(a) * rr), vec3(k == "shortcurls" ? 0.6f : 0.85f, k == "shortcurls" ? 0.55f : 0.8f, k == "shortcurls" ? 0.6f : 0.85f));
    }
    if (k == "crown") for (int i = 0; i < 12; i++) {   // a braid round the head
      const float a = TAU * i / 12;
      bun(B, H, vec3(std::cos(a) * (headR(a) + 0.5f), 7.5f, std::sin(a) * (headR(a) + 0.5f)), vec3(0.8f, 0.6f, 0.8f));
    }
    if (k == "pigtails") for (float s : {-1.f, 1.f}) {
      lock(B, H, vec3(s * 4.6f, 5.6f, 1.6f), vec3(s * 5.6f, 0.4f, 2.4f), 1.0f, 0.7f, 0.9f, 0.6f, vec3(0, 0, 1));
      bun(B, H, vec3(s * 4.7f, 5.4f, 1.6f), vec3(0.6f));
    }
    if (k == "tail") {   // a high tail from the back of the crown, out behind the head
      bun(B, H, vec3(0, 7.2f, 4.7f), vec3(1.1f));
      lock(B, H, vec3(0, 7.0f, 5.3f), vec3(0, 1.6f, 6.6f), 1.1f, 0.5f, 1.0f, 0.4f);
    }
    if (k == "lowbun") bun(B, H, vec3(0, 2.6f, 5.0f), vec3(1.5f, 1.3f, 1.2f));
    if (k == "halfup") bun(B, H, vec3(0, 7.6f, 4.6f), vec3(1.1f));
  }
}
// what hangs from the nape down the back: on the torso (it lies on the back, it doesn't swing through it when the head
// turns), outside the back and anything worn on it, never past the shoulder blades
void hairBack(Build& B, const std::string& k, int H) {
  if (B.helm) return;
  const float z0 = 3.45f, yTop = 12.9f;   // (torso space: the nape at the top of the back, out past a coat or armour's back)
  if (k == "long" || k == "waves" || k == "halfup" || k == "mane") {
    const float w = k == "mane" ? 4.6f : 4.0f, y1 = k == "mane" ? 8.4f : 6.4f;
    B.K.loft({[&] { Sec s; s.c = vec3(0, yTop, z0 + 0.1f); s.a = vec3(1, 0, 0); s.d = vec3(0, 0, 1); s.pts = {{w, -0.3f}, {w * 0.8f, 0.45f}, {-w * 0.8f, 0.45f}, {-w, -0.3f}, {-w * 0.8f, -0.42f}, {w * 0.8f, -0.42f}}; s.t = 0; return s; }(),
              [&] { Sec s; s.c = vec3(0, (yTop + y1) * 0.5f, z0 + 0.35f); s.a = vec3(1, 0, 0); s.d = vec3(0, 0, 1); s.pts = {{w * 1.04f, -0.35f}, {w * 0.82f, 0.55f}, {-w * 0.82f, 0.55f}, {-w * 1.04f, -0.35f}, {-w * 0.82f, -0.6f}, {w * 0.82f, -0.6f}}; s.t = 0.5f; return s; }(),
              [&] { Sec s; s.c = vec3(0, y1, z0 + 0.55f); s.a = vec3(1, 0, 0); s.d = vec3(0, 0, 1); s.pts = {{w * 0.92f, -0.3f}, {w * 0.7f, 0.45f}, {-w * 0.7f, 0.45f}, {-w * 0.92f, -0.3f}, {-w * 0.7f, -0.45f}, {w * 0.7f, -0.45f}}; s.t = 1; return s; }()},
             {H}, true, true);
    if (k == "waves") for (int i = 0; i < 4; i++) lock(B, H, vec3(-3.0f + i * 2.0f, yTop - 1.0f, z0 + 0.85f), vec3(-3.0f + i * 2.0f + 0.4f, y1 + 0.3f, z0 + 1.1f), 0.7f, 0.5f, 0.35f, 0.3f);
  } else if (k == "longcurls") {
    for (int i = 0; i < 5; i++) for (int j = 0; j < 3; j++) bun(B, H, vec3(-3.2f + i * 1.6f, yTop - 1.4f - j * 1.8f, z0 + 0.55f), vec3(1.0f, 1.1f, 0.7f));
  } else if (k == "lowtail") {
    bun(B, H, vec3(0, yTop - 0.3f, z0 + 0.6f), vec3(0.9f));
    lock(B, H, vec3(0, yTop - 0.6f, z0 + 0.7f), vec3(0, 7.0f, z0 + 0.9f), 0.9f, 0.5f, 0.7f, 0.4f);
  } else if (k == "braids" || k == "braid") {
    for (float x : k == "braid" ? std::vector<float>{0.f} : std::vector<float>{-2.2f, 2.2f}) {
      for (int i = 0; i < 5; i++) bun(B, H, vec3(x, yTop - 0.6f - i * 1.15f, z0 + 0.55f), vec3(0.75f, 0.7f, 0.6f));
      B.K.box(vec3(x, yTop - 6.2f, z0 + 0.55f), vec3(1, 0, 0), vec3(0, 1, 0), vec3(0, 0, 1), vec3(0.5f, 0.3f, 0.5f), 0.1f, B.region(R_LEATHER));
    }
  } else if (k == "sidebraid") {
    for (int i = 0; i < 5; i++) bun(B, H, vec3(-2.8f - i * 0.15f, yTop - 0.4f - i * 1.1f, z0 + 0.4f - i * 0.05f), vec3(0.7f, 0.65f, 0.6f));
  } else if (k == "locs") {
    for (int i = 0; i < 6; i++) lock(B, H, vec3(-3.4f + i * 1.36f, yTop, z0 + 0.4f), vec3(-3.6f + i * 1.44f, 7.0f - (i % 2) * 0.6f, z0 + 0.7f), 0.45f, 0.35f, 0.45f, 0.35f);
  } else if (k == "mullet") {
    lock(B, H, vec3(0, yTop, z0 + 0.2f), vec3(0, 9.4f, z0 + 0.5f), 3.2f, 2.8f, 0.5f, 0.4f);
  }
}

// ---- beards (on the face's lower half: the mouth at y 2..3, the chin 0..2, the face at z -4)
void beard(Build& B, const std::string& k, int H) {
  if (k == "none" || k == "stubble") return;
  const bool helm = B.helm;
  auto bar = [&](vec3 a, vec3 b, float w0, float w1, float t) { lock(B, H, a, b, w0, w1, t, t * 0.8f); };
  auto must = [&](float w = 1.7f, float drop = 0.f) { bar(vec3(-w, 3.25f, -4.3f), vec3(w, 3.25f - drop * 0.2f, -4.3f), 0.42f, 0.42f, 0.28f); };
  auto jaw = [&](float bottom, float t = 0.45f) {   // along the jaw from the ears down to the chin and under it, the mouth left clear
    if (helm) bottom = std::max(bottom, -0.2f);   // (the helmet's bowl draws in at the neck seal: the beard tucked up inside it)
    for (float s : {-1.f, 1.f}) {
      lock(B, H, vec3(s * 3.95f, 4.2f, -0.6f), vec3(s * 3.7f, 1.2f, -2.2f), 0.9f, 1.1f, 0.45f, 0.5f, vec3(0, 0, 1));   // (the sideburn down the cheek)
      lock(B, H, vec3(s * 3.55f, 1.4f, -2.3f), vec3(s * 2.5f, bottom + 0.6f, -3.6f), 0.85f, 0.75f, 0.42f, 0.4f, vec3(0, 0, 1));   // (round the jaw's corner)
    }
    lock(B, H, vec3(0, 2.0f, -4.3f), vec3(0, bottom, -4.25f), 3.15f, helm ? 2.2f : 2.5f, t, t);
    lock(B, H, vec3(0, 0.3f, -3.9f), vec3(0, 0.25f, -0.6f), 3.2f, 2.8f, 0.3f, 0.3f, vec3(1, 0, 0));   // (under the chin)
  };
  if (k == "moustache") must();
  else if (k == "chevron") bar(vec3(-2.0f, 3.2f, -4.35f), vec3(2.0f, 3.2f, -4.35f), 0.6f, 0.6f, 0.4f);
  else if (k == "walrus") { bar(vec3(-2.2f, 3.3f, -4.4f), vec3(2.2f, 3.3f, -4.4f), 0.55f, 0.55f, 0.4f); for (float s : {-1.f, 1.f}) bar(vec3(s * 1.6f, 3.1f, -4.4f), vec3(s * 2.0f, 1.9f, -4.45f), 0.55f, 0.3f, 0.35f); }
  else if (k == "handlebar") { must(1.5f); for (float s : {-1.f, 1.f}) bar(vec3(s * 1.5f, 3.2f, -4.3f), vec3(s * 2.8f, 4.0f, -4.35f), 0.35f, 0.12f, 0.22f); }
  else if (k == "goatee") { must(1.4f); bar(vec3(0, 1.9f, -4.3f), vec3(0, -0.6f, -4.45f), 1.1f, 0.7f, 0.4f); }
  else if (k == "soulpatch") bar(vec3(0, 1.85f, -4.25f), vec3(0, 1.0f, -4.3f), 0.5f, 0.35f, 0.25f);
  else if (k == "chinstrap") { for (float s : {-1.f, 1.f}) { lock(B, H, vec3(s * 3.95f, 4.2f, -0.6f), vec3(s * 3.7f, 1.2f, -2.2f), 0.5f, 0.5f, 0.3f, 0.3f, vec3(0, 0, 1)); lock(B, H, vec3(s * 3.7f, 1.3f, -2.3f), vec3(s * 1.2f, 0.15f, -4.1f), 0.22f, 0.22f, 0.4f, 0.35f, vec3(0, 1, 0)); } }
  else if (k == "mutton") { for (float s : {-1.f, 1.f}) lock(B, H, vec3(s * 3.95f, 4.4f, -0.8f), vec3(s * 3.75f, 1.6f, -2.0f), 1.0f, 1.4f, 0.45f, 0.55f, vec3(0, 0, 1)); must(1.6f); }
  else if (k == "short") { jaw(0.2f, 0.35f); must(); }
  else if (k == "full") { jaw(-1.4f); must(1.9f); }
  else {   // long, braided, forked, wizard: a full beard and what hangs from it (trimmed to the full beard in a helmet)
    jaw(-1.4f); must(1.9f);
    if (helm) return;
    if (k == "long") lock(B, H, vec3(0, -1.0f, -4.4f), vec3(0, -4.6f, -4.6f), 3.0f, 1.4f, 0.5f, 0.4f);
    if (k == "braided") { for (int i = 0; i < 4; i++) bun(B, H, vec3(0, -1.6f - i * 1.0f, -4.55f), vec3(0.7f, 0.6f, 0.5f)); B.K.box(vec3(0, -5.6f, -4.55f), vec3(1, 0, 0), vec3(0, 1, 0), vec3(0, 0, 1), vec3(0.5f, 0.3f, 0.45f), 0.1f, B.region(R_METAL)); }
    if (k == "forked") for (float s : {-1.f, 1.f}) lock(B, H, vec3(s * 1.2f, -1.0f, -4.4f), vec3(s * 1.6f, -4.8f, -4.6f), 1.1f, 0.25f, 0.45f, 0.2f);
    if (k == "wizard") lock(B, H, vec3(0, -1.0f, -4.4f), vec3(0, -8.0f, -4.7f), 3.4f, 0.4f, 0.6f, 0.3f);
  }
}

// ---- ears (on the sides of the head at y 3..5.5)
void ears(Build& B, const std::string& k, int Sk, int Hr) {
  if (k == "none") return;
  const bool helm = B.helm;
  if (helm && k != "round" && k != "small" && k != "pointed" && k != "robot") return;   // (folded inside the helmet)
  if (B.fit == PF_HAT && (k == "fox" || k == "cat")) return;   // (under the hat)
  for (float s : {-1.f, 1.f}) {
    const vec3 root(s * 4.3f, 4.2f, 0.6f);
    if (k == "round") B.K.ball(root + vec3(s * 0.25f, 0, 0), vec3(0.45f, 1.1f, 0.9f), Sk, 2, 6);
    else if (k == "small") lock(B, Sk, root, root + vec3(s * 0.9f, 1.4f, 0.5f), 1.0f, 0.12f, 0.3f, 0.1f, vec3(0, 0, 1));
    else if (k == "pointed") lock(B, Sk, root, root + vec3(s * (helm ? 0.9f : 1.5f), helm ? 1.6f : 2.4f, 0.9f), 1.1f, 0.12f, 0.3f, 0.1f, vec3(0, 0, 1));
    else if (k == "long") lock(B, Sk, root, root + vec3(s * 3.6f, 2.2f, 1.2f), 1.1f, 0.12f, 0.3f, 0.1f, vec3(0, 1, 0));
    else if (k == "wide") B.K.ball(root + vec3(s * 0.5f, 0, 0), vec3(0.6f, 1.6f, 1.4f), Sk, 2, 6);
    else if (k == "floppy") lock(B, Hr, root + vec3(0, 1.4f, 0), root + vec3(s * 1.0f, -3.4f, 0.4f), 1.4f, 1.0f, 0.35f, 0.3f, vec3(0, 0, 1));
    else if (k == "fins") B.K.plate(root, vec3(0, 0, 1), vec3(0, 1, 0), vec2(0.4f, 0.4f), 0.12f,
                                   {{{-0.6f, -1.2f}, 0.12f, 0.04f, 0.2f}, {{-0.4f, 1.6f}, 0.12f, 0.04f, 0.2f}, {{1.8f, 2.6f}, 0.12f, 0.04f, 0.2f}, {{2.6f, 0.2f}, 0.12f, 0.04f, 0.2f}},
                                   B.region(R_HORN), B.region(R_HORN), B.region(R_HORN));
    else if (k == "robot") { B.K.shaft(root - vec3(s * 0.2f, 0, 0), root + vec3(s * 0.7f, 0, 0), 1.3f, 1.2f, B.region(R_METAL), 8, true, true, 0, 0, PI / 8); B.K.ball(root + vec3(s * 0.8f, 0, 0), vec3(0.3f, 0.5f, 0.5f), B.glow(voxRGBA(120, 230, 255)), 2, 6); }
    else if (k == "fox" || k == "cat") {   // up on the head
      const vec3 base(s * 2.6f, 8.2f, 0.4f);
      lock(B, Hr, base, base + vec3(s * 0.6f, k == "fox" ? 3.4f : 2.2f, 0.3f), k == "fox" ? 1.5f : 1.3f, 0.1f, 0.45f, 0.1f, vec3(1, 0, 0));
      lock(B, Sk, base + vec3(0, 0.3f, -0.3f), base + vec3(s * 0.5f, k == "fox" ? 2.8f : 1.7f, -0.05f), k == "fox" ? 1.0f : 0.8f, 0.08f, 0.15f, 0.05f, vec3(1, 0, 0));
    }
  }
}

// ---- muzzles and beaks (on the face's lower half, out in front)
void muzzle(Build& B, const std::string& kIn, int Sk) {
  if (kIn == "none") return;
  const std::string k = B.helm && (kIn == "hooked" || kIn == "longbeak") ? "beak" : kIn;   // (a long or hooked beak folds to a short one in the helmet)
  auto len = [&](float l) { return B.helm ? std::min(l, 0.9f) : l; };   // (shortened inside the helmet's visor)
  const int Ho = B.region(R_HORN);
  const int nose = B.region(R_HAIR);
  if (k == "fox") { lock(B, Sk, vec3(0, 2.2f, -3.9f), vec3(0, 1.8f, -3.9f - len(2.6f)), 1.9f, 0.7f, 1.2f, 0.5f); B.K.ball(vec3(0, 2.1f, -3.9f - len(2.6f)), vec3(0.45f, 0.4f, 0.35f), nose, 2, 6); }
  else if (k == "ape") lock(B, Sk, vec3(0, 1.8f, -3.9f), vec3(0, 1.7f, -3.9f - len(1.4f)), 3.0f, 2.6f, 1.4f, 1.1f);
  else if (k == "beak") lock(B, Ho, vec3(0, 3.0f, -3.9f), vec3(0, 2.2f, -3.9f - len(2.6f)), 1.6f, 0.1f, 1.1f, 0.1f);
  else if (k == "hooked") { lock(B, Ho, vec3(0, 3.3f, -3.9f), vec3(0, 2.8f, -3.9f - len(2.0f)), 1.5f, 0.7f, 1.2f, 0.6f); lock(B, Ho, vec3(0, 2.8f, -3.9f - len(2.0f)), vec3(0, 1.3f, -3.9f - len(2.4f)), 0.7f, 0.08f, 0.6f, 0.08f); }
  else if (k == "longbeak") lock(B, Ho, vec3(0, 3.0f, -3.9f), vec3(0, 2.4f, -3.9f - len(5.0f)), 1.3f, 0.12f, 0.9f, 0.12f);
  else if (k == "snout") lock(B, Sk, vec3(0, 2.4f, -3.9f), vec3(0, 2.0f, -3.9f - len(3.4f)), 2.4f, 1.6f, 1.5f, 1.0f);
  else if (k == "frog") lock(B, Sk, vec3(0, 1.9f, -3.95f), vec3(0, 1.9f, B.helm ? -4.4f : -4.6f), B.helm ? 3.0f : 3.6f, B.helm ? 2.9f : 3.5f, 1.0f, 0.9f);
}

// ---- tails (on the torso: from the base of the spine)
void tail(Build& B, const std::string& k, int Sk, int Hr) {
  if (k == "none") return;
  const vec3 root(0, 1.4f, 2.4f);
  if (k == "thin") { lock(B, Sk, root, root + vec3(0, -4.0f, 3.6f), 0.7f, 0.5f, 0.7f, 0.5f); lock(B, Sk, root + vec3(0, -4.0f, 3.6f), root + vec3(0, -3.0f, 7.6f), 0.5f, 0.3f, 0.5f, 0.3f); }
  else if (k == "bushy") { lock(B, Hr, root, root + vec3(0, -3.2f, 4.4f), 1.2f, 2.0f, 1.2f, 2.0f); lock(B, Hr, root + vec3(0, -3.2f, 4.4f), root + vec3(0, -4.4f, 8.6f), 2.0f, 0.3f, 2.0f, 0.3f); }
  else if (k == "thick") lock(B, Sk, root, root + vec3(0, -8.6f, 6.4f), 2.2f, 0.3f, 2.0f, 0.3f);
  else if (k == "fin") { lock(B, Sk, root, root + vec3(0, -5.0f, 4.2f), 1.4f, 0.6f, 1.0f, 0.4f); B.K.plate(root + vec3(0, -5.0f, 4.2f), vec3(0, 1, 0), vec3(0, 0, 1), vec2(0, 0.8f), 0.12f, {{{-2.6f, 0.2f}, 0.12f, 0.04f, 0.2f}, {{0, -0.4f}, 0.12f, 0.04f, 0.2f}, {{2.6f, 0.2f}, 0.12f, 0.04f, 0.2f}, {{0, 2.4f}, 0.12f, 0.04f, 0.2f}}, B.region(R_HORN), B.region(R_HORN), B.region(R_HORN)); }
  else if (k == "plumes") for (int i = 0; i < 3; i++) lock(B, Hr, root + vec3((i - 1) * 0.8f, 0, 0), root + vec3((i - 1) * 1.8f, -4.0f + std::fabs(i - 1.f), 5.4f), 0.9f, 0.15f, 0.25f, 0.1f, vec3(1, 0, 0));
}

// ---- the belt (on the torso: round the waist, the torso's own shape there, over what's worn under it)
void belt(Build& B, int kind) {
  if (kind <= 0) return;
  Kit& K = B.K;
  const int L = B.region(R_LEATHER), M = B.region(R_METAL);
  // a strap, not a slab: a narrow band (a sash a little wider), hugging the waist (the torso there about 7.4 across and 4.3
  // deep with clothes over it) as a rounded oval, its edges rolled; seen from above it's a loop round the body, not a
  // box with flat sides
  const float y0 = kind == 3 ? 2.45f : 2.75f, y1 = kind == 3 ? 3.85f : 3.55f;
  auto ring = [&](float y, float grow) {
    Sec s; s.c = vec3(0, y, 0.1f); s.a = vec3(1, 0, 0); s.d = vec3(0, 0, 1); s.t = (y - y0) / (y1 - y0);
    const float hx = 4.0f + grow, hz = 2.42f + grow;
    s.pts.clear();
    for (int i = 0; i < 20; i++) {   // (round: a superellipse, fuller than an oval at the hips, the front a little flatter)
      const float a = (float)i / 20 * 6.2831853f, c = std::cos(a), sn = std::sin(a);
      const float k = 0.72f;   // (exponent: < 1 squarer, 1 an oval)
      const float x = (c < 0 ? -1.f : 1.f) * std::pow(std::fabs(c), k) * hx, z = (sn < 0 ? -1.f : 1.f) * std::pow(std::fabs(sn), k) * hz;
      s.pts.push_back({x, z});
    }
    return s;
  };
  if (kind == 4) {   // a rope: two twists round, a knot at the side and its ends
    for (int t = 0; t < 2; t++) K.loft({ring(y0 + 0.2f + t * 0.5f, 0.05f), ring(y0 + 0.65f + t * 0.5f, 0.05f)}, {L}, false, false);
    lock(B, L, vec3(2.6f, y0 + 0.3f, -2.9f), vec3(2.9f, y0 - 2.4f, -3.0f), 0.35f, 0.25f, 0.35f, 0.25f);
    K.ball(vec3(2.6f, y0 + 0.4f, -3.0f), vec3(0.55f), L, 2, 6);
    return;
  }
  K.loft({ring(y0, 0.02f), ring(y0 + 0.12f, 0.13f), ring(y1 - 0.12f, 0.13f), ring(y1, 0.02f)}, {L}, false, false);
  if (kind == 3) {   // a sash: knotted at the left hip, its two ends hanging
    K.ball(vec3(-3.1f, (y0 + y1) * 0.5f, -1.9f), vec3(0.7f, 0.65f, 0.5f), L, 2, 8);
    for (float d : {-0.35f, 0.4f}) lock(B, L, vec3(-3.1f + d, y0, -2.05f), vec3(-3.35f + d * 1.6f, y0 - 2.8f, -2.25f), 0.5f, 0.4f, 0.12f, 0.1f, vec3(1, 0, 0));
    return;
  }
  // a buckle: a metal frame on the front, its prong across, the strap's end through it and out past it
  const float yc = (y0 + y1) * 0.5f, zf = -2.62f;
  for (float x : {-0.8f, 0.8f}) K.box(vec3(x, yc, zf), vec3(1, 0, 0), vec3(0, 1, 0), vec3(0, 0, 1), vec3(0.14f, 0.55f, 0.12f), 0.04f, M);
  for (float y : {y0 - 0.08f, y1 + 0.08f}) K.box(vec3(0, y, zf), vec3(1, 0, 0), vec3(0, 1, 0), vec3(0, 0, 1), vec3(0.94f, 0.12f, 0.12f), 0.04f, M);
  K.box(vec3(-0.15f, yc, zf - 0.06f), vec3(1, 0, 0), vec3(0, 1, 0), vec3(0, 0, 1), vec3(0.6f, 0.08f, 0.06f), 0.02f, M);   // the prong
  K.box(vec3(1.6f, yc, zf + 0.08f), vec3(1, 0, 0), vec3(0, 1, 0), vec3(0, 0, 1), vec3(0.65f, (y1 - y0) * 0.4f, 0.08f), 0.04f, L);   // the strap's end
  // loops on the trousers holding it, front and back and at the hips
  for (vec2 p : {vec2(-2.4f, -1.f), vec2(2.4f, -1.f), vec2(-4.0f, 0.f), vec2(4.0f, 0.f), vec2(0, 1.f)}) {
    const vec3 c(p.x, yc, p.y < 0 ? -2.45f : p.y > 0 ? 2.45f : 0.f);
    const vec3 n = p.y < 0 ? vec3(0, 0, -1) : p.y > 0 ? vec3(0, 0, 1) : vec3(p.x > 0 ? 1.f : -1.f, 0, 0);
    if (p.y == 0) K.box(vec3(p.x * 1.03f, yc, 0), vec3(0, 0, 1), vec3(0, 1, 0), vec3(1, 0, 0), vec3(0.2f, (y1 - y0) * 0.7f, 0.08f), 0.03f, L);
    else K.box(c + n * 0.05f, vec3(1, 0, 0), vec3(0, 1, 0), vec3(0, 0, 1), vec3(0.2f, (y1 - y0) * 0.7f, 0.08f), 0.03f, L);
  }
  if (kind == 2) {   // a pouch at the right hip: its body, its flap, a stud
    K.box(vec3(3.0f, y0 - 0.9f, -2.2f), vec3(1, 0, 0), vec3(0, 1, 0), vec3(0, 0, 1), vec3(0.95f, 1.1f, 0.55f), 0.2f, L);
    K.box(vec3(3.0f, y0 - 0.15f, -2.7f), vec3(1, 0, 0), vec3(0, 1, 0), vec3(0, 0, 1), vec3(1.0f, 0.45f, 0.12f), 0.08f, L);
    K.box(vec3(3.0f, y0 - 0.45f, -2.85f), vec3(1, 0, 0), vec3(0, 1, 0), vec3(0, 0, 1), vec3(0.18f, 0.18f, 0.06f), 0.03f, M);
  }
}

// ---- the kit's planes to the body's own vertices (planes painted from the picture, texel for texel)
struct Emitted { std::vector<vec3> pts; std::vector<VoxelVertex> verts; vec3 lo{0}; };
Emitted emit(const Build& B) {
  Emitted E;
  vec3 lo(1e9f);
  for (auto& q : B.K.quads) for (auto& v : q.v) lo = glm::min(lo, v.p);
  E.lo = lo - vec3(0.05f);
  constexpr float G = 64;   // grid units a model pixel
  for (auto& q : B.K.quads) {
    const int r = q.paint < (int)B.regionOf.size() ? B.regionOf[(size_t)q.paint] : 0;
    const vec3 p[4] = {q.v[0].p, q.v[1].p, q.v[2].p, q.v[3].p};
    // the picture's strands run down the plane: its edge nearer upright is the picture's down
    const vec3 e1 = p[1] - p[0], e3 = p[3] - p[0];
    const float l1 = glm::length(e1), l3 = glm::length(e3);
    const bool swap = l1 > 1e-5f && l3 > 1e-5f && std::fabs(e1.y) / l1 > std::fabs(e3.y) / l3;
    const float W = std::min(30.f, (swap ? l3 : l1) * 2.f), H = std::min(30.f, (swap ? l1 : l3) * 2.f);
    vec2 uv[4] = {{0, 0}, {W, 0}, {W, H}, {0, H}};
    if (swap) { uv[1] = {0, H}; uv[3] = {W, 0}; }
    const bool flipV = (swap ? e1.y : e3.y) > 0;   // (down the picture is down the world)
    for (int k = 0; k < 4; k++) {
      VoxelVertex v;
      const vec3 g = (p[k] - E.lo) * G;
      v.x = (u16)clampv((int)std::lround(g.x), 0, 65535); v.y = (u16)clampv((int)std::lround(g.y), 0, 65535); v.z = (u16)clampv((int)std::lround(g.z), 0, 65535);
      v.pad = 0;
      if (r < 0) { v.nao = (u8)(VOXEL_FACE_FLAT | 3 << 3); v.rgba = (B.glowOf[(size_t)q.paint] & 0xFFFFFFu) | (u32)VOXEL_GLOW << 24; }
      else {
        vec2 t = uv[k];
        if (flipV) t.y = H - t.y;
        v.nao = (u8)(VOXEL_FACE_TEX | 3 << 3);
        v.rgba = voxelPackUV(vec2(REG[r].x + 1 + t.x, REG[r].y + 1 + t.y));
      }
      E.verts.push_back(v);
      E.pts.push_back(p[k]);
    }
  }
  return E;
}

struct Built { std::map<std::string, Emitted> parts; std::shared_ptr<VoxelTexture> tex; };
Built buildAll(const LookParts& P, float aw, int fit) {
  const bool inHelmet = fit == PF_SUIT;
  (void)aw;
  static const TileSet ts0;
  static const SpriteInfo none;
  Built out;
  out.tex = paintPictures(P);
  auto hairKey = lookHairStyles()[P.hair].key;
  // the head: the hair, the beard, the ears, a muzzle or beak
  {
    Build B(ts0, none); B.helm = inHelmet; B.fit = fit;
    const int H = B.region(R_HAIR), Bd = B.region(R_BEARD), Sk = B.region(R_SKIN);
    hair(B, hairKey, H);
    beard(B, lookBeards()[P.beard].key, Bd);
    ears(B, lookEars()[P.ears].key, Sk, H);
    muzzle(B, lookMuzzles()[P.muzzle].key, Sk);
    if (!B.K.quads.empty()) out.parts["head"] = emit(B);
  }
  // the back: long hair lying on it, a tail, the belt
  {
    Build B(ts0, none); B.helm = inHelmet; B.fit = fit;
    const int H = B.region(R_HAIR), Sk = B.region(R_SKIN);
    hairBack(B, hairKey, H);
    if (!inHelmet) tail(B, lookTails()[P.tail].key, Sk, H);
    belt(B, inHelmet ? 0 : P.belt);
    if (!B.K.quads.empty()) out.parts["body"] = emit(B);
  }
  return out;
}

struct Cache { std::mutex mu; std::map<u64, std::unique_ptr<LookPartMeshes>> m; std::vector<std::unique_ptr<CharMesh>> meshes; };
Cache& cache() { static auto* c = new Cache(); return *c; }
}  // namespace

const LookPartMeshes& lookPartMeshes(const LookParts& P, float aw, int fit) {
  const u64 key = P.hash() * 31 + (u64)(aw * 10) * 7 + (u64)fit;
  Cache& C = cache();
  std::lock_guard<std::mutex> lk(C.mu);
  if (auto it = C.m.find(key); it != C.m.end()) return *it->second;
  if (C.m.size() > 64) { C.m.clear(); C.meshes.clear(); }
  auto res = std::make_unique<LookPartMeshes>();
  Built b = buildAll(P, aw, fit);
  for (auto& [part, e] : b.parts) {
    auto cm = std::make_unique<CharMesh>();
    VoxelMeshData md; md.verts = e.verts; md.tex = b.tex;
    cm->gl.upload(md); cm->origin = e.lo; cm->voxel = 1.f / 64.f;
    res->tris += e.verts.size() / 2;
    res->byPart[part].push_back(cm.get());
    C.meshes.push_back(std::move(cm));
  }
  return *C.m.emplace(key, std::move(res)).first->second;
}

LookPartGeometry lookPartGeometry(const LookParts& P, float aw, int fit) {
  LookPartGeometry g;
  Built b = buildAll(P, aw, fit);
  for (auto& [part, e] : b.parts) {
    g.points[part] = e.pts;
    g.tris += e.verts.size() / 2;
    for (auto& v : e.verts) if ((v.nao & 7) != VOXEL_FACE_TEX && (v.rgba >> 24) != VOXEL_GLOW) g.textured = false;
  }
  return g;
}

void lookPartsReset() { Cache& C = cache(); std::lock_guard<std::mutex> lk(C.mu); C.m.clear(); C.meshes.clear(); }

} // namespace dq
