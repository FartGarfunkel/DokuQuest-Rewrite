// assets/creature_lowpoly_crawl.cpp — the snakes, the stone mite, the spiders, the scorpions, the lobster and the frog in
// the low-poly look (see creature_lowpoly.h, creature_lowpoly_small.h). Profiles run along each part's box from its low
// end (t 0) to its high end (t 1): along z from the front, along y from the bottom, along x from the left.
#include "assets/creature_lowpoly_small.h"
#include <cmath>
#include <functional>

namespace dq::lpc::sm {
namespace {
vec3 half(const Part& P) { return (P.mx - P.mn) * 0.5f; }
// a part's box, by name, in model pixels (it may be hidden or absent: zero)
vec3 boxSize(const Build& B, const std::string& n) { const int i = B.M.find(n); return i < 0 ? vec3(0) : (B.M.parts[i].max - B.M.parts[i].min) * 16.f; }

// ------------------------------------------------------------------ snakes and the stone mite
// The segmented rig: a head, then segments each on the last. A snake: a wedge of a head wide at the jaw, round segments
// each running into the next, tapering to a pointed tail (or a rattle of beads), a forked tongue. The stone mite:
// arched shell plates on short legs, long feelers, two tails.
void shapeSegmented(Build& B) {
  const bool mite = kindOf(B) == "stone_mite";
  std::vector<std::string> segs;
  for (int i = 1; i <= 12; i++) if (B.M.find("seg" + std::to_string(i)) >= 0) segs.push_back("seg" + std::to_string(i));
  if (Part* P = B.part("head")) {
    const vec3 h = half(*P);
    const vec3 next = boxSize(B, segs.empty() ? "" : segs[0]);
    const float su1 = next.x > 0 ? next.x * 0.5f / h.x : 0.8f, sv1 = next.y > 0 ? next.y * 0.5f / h.y : 0.9f;
    Loft L = mite ? loftOf(2, {{0, 0.65f, 0.55f, 0, -0.5f, 0.75f, 1.05f}, {0.4f, 0.9f, 0.85f, 0, -0.1f, 0.75f, 1.05f}, {1, 0.95f, 0.95f, 0, 0, 0.75f, 1.05f}}, h.x * 0.6f, h.y * 0.55f)
                  : loftOf(2, {{0, 0.62f, 0.6f, 0, -0.12f, 0.85f}, {0.3f, 0.85f, 0.85f, 0, 0, 0.88f}, {0.7f, 1.0f, 1.0f, 0, 0, 0.9f}, {1, su1, sv1, 0, -(1 - sv1) * h.y, 0.92f}}, h.x * 0.55f, h.y * 0.5f);
    L.dome[0] = 0.3f;
    P->loft(L);
    if (mite) {   // feelers, long and curving out
      const u32 c = shadeCol(P->mean(), 0.75f);
      for (float s : {-1.f, 1.f}) limb(*P, {{s * h.x * 0.35f, P->mx.y * 0.55f, P->mn.z + 0.6f}, {s * h.x * 0.9f, P->mx.y * 0.85f, P->mn.z - 1.6f}, {s * h.x * 1.35f, P->mx.y * 0.7f, P->mn.z - 2.8f}}, 0.2f, 0.07f, c, 4);
    }
  }
  for (size_t i = 0; i < segs.size(); i++) if (Part* P = B.part(segs[i])) {
    const vec3 h = half(*P);
    const bool last = i + 1 == segs.size();
    const vec3 next = last ? vec3(0) : boxSize(B, segs[i + 1]);
    float su1, sv1;
    if (!last) { su1 = next.x * 0.5f / h.x; sv1 = next.y * 0.5f / h.y; }
    else if (B.M.find("rattle") >= 0) { su1 = 0.85f; sv1 = 0.85f; }
    else { su1 = mite ? 0.6f : 0.15f; sv1 = mite ? 0.6f : 0.25f; }
    // the belly kept on the ground: each cross-section scaled about the middle, so lifted back down by what it lost
    auto K = [&](float t, float su, float sv, float wTop, float wBot) { return Key{t, su, sv, 0, -(1 - sv) * h.y, wTop, wBot}; };
    Loft L = mite ? loftOf(2, {K(0, 1, 1, 0.7f, 1.05f), K(0.5f, 1.04f, 1.02f, 0.7f, 1.05f), K(1, su1, sv1, 0.7f, 1.05f)}, h.x * 0.45f, h.y * 0.55f)
                  : loftOf(2, last && su1 < 0.5f ? std::vector<Key>{K(0, 1, 1, 0.92f, 1.05f), K(0.45f, 0.75f, 0.78f, 0.92f, 1.05f), K(1, su1, sv1, 0.92f, 1.05f)}
                                                  : std::vector<Key>{K(0, 1, 1, 0.92f, 1.05f), K(0.5f, 0.5f + 0.5f * su1 + 0.02f, 0.5f + 0.5f * sv1 + 0.02f, 0.92f, 1.05f), K(1, su1, sv1, 0.92f, 1.05f)},
                           h.x * 0.75f, h.y * 0.7f);
    L.dome[0] = L.dome[1] = mite ? 0.1f : 0.2f; L.puff = mite ? 0.2f : 0;
    P->loft(L);
    if (mite) {
      const u32 c = shadeCol(P->mean(), 0.7f);
      if (i < 3) for (float s : {-1.f, 1.f})   // a pair of short legs
        limb(*P, {{s * h.x * 0.55f, 0.6f, h.z}, {s * (h.x + 0.5f), 0.45f, h.z * 0.9f}, {s * (h.x + 0.75f), 0.05f, h.z * 0.7f}}, 0.22f, 0.1f, c, 4);
      if (last) for (float s : {-1.f, 1.f}) limb(*P, {{s * h.x * 0.3f, h.y, P->mx.z - 0.3f}, {s * (h.x + 0.6f), h.y * 1.1f, P->mx.z + 1.8f}}, 0.16f, 0.06f, c, 4);
    }
  }
  if (Part* P = B.part("rattle")) {   // a string of beads
    const vec3 h = half(*P);
    P->loft(loftOf(2, {{0, 0.6f, 0.6f}, {0.12f, 0.95f, 0.95f}, {0.3f, 0.6f, 0.6f}, {0.45f, 0.9f, 0.9f}, {0.62f, 0.55f, 0.55f}, {0.78f, 0.8f, 0.8f}, {1, 0.35f, 0.4f}}, h.x * 0.5f, h.y * 0.5f));
  }
  if (Part* P = B.part("tongue")) {   // forked at its tip
    const u32 c = P->mean();
    const float y = (P->mn.y + P->mx.y) * 0.5f, z0 = P->mx.z, z1 = P->mn.z + (P->mx.z - P->mn.z) * 0.35f;
    limb(*P, {{0, y, z0}, {0, y, z1}}, 0.08f, 0.07f, c, 4);
    for (float s : {-1.f, 1.f}) limb(*P, {{0, y, z1 + 0.05f}, {s * 0.19f, y, P->mn.z + 0.04f}}, 0.07f, 0.03f, c, 4);
  }
}

// ------------------------------------------------------------------ spiders, scorpions, the lobster
// The spider's rig: a thorax, an abdomen behind it, a head before it, eight legs of two parts each, glowing eyes on the
// face. A spider: a round thorax, an egg of an abdomen with spinnerets, a head with two fangs under the face, legs
// tapering from the hip to a point. A scorpion (and the lobster, on the same rig): a flat armoured body, arms ending in
// pincers, a tail of rounded segments ending in a hooked sting (the lobster's in a fan, and long feelers).
std::vector<Key> legKeys() { return {{0, 0.88f, 0.88f}, {0.2f, 1, 1}, {1, 0.72f, 0.72f}}; }      // the hip to the knee
std::vector<Key> shinKeys() { return {{0, 0.18f, 0.18f}, {0.65f, 0.62f, 0.62f}, {1, 0.78f, 0.78f}}; }   // the foot to the knee
const float HEAD_FRONT = 0.8f;   // a spider's face: its head's front this much of its box

// the glowing eyes: each spot of the eye picture a small dome on the face
void spiderEyes(Part& P) {
  const int N = 32;
  std::vector<int> lab(N * N, -1);
  struct Spot { int n = 0; float s = 0, t = 0; u32 bright = 0; float bl = -1; };
  std::vector<Spot> spots;
  auto lumOf = [](u32 c) { return (c & 255) * 0.3f + ((c >> 8) & 255) * 0.59f + ((c >> 16) & 255) * 0.11f; };
  for (int j = 0; j < N; j++) for (int i = 0; i < N; i++) {
    if (lab[j * N + i] >= 0 || !P.texel(5, (i + 0.5f) / N, (j + 0.5f) / N)) continue;
    Spot sp; std::vector<int> st{j * N + i}; lab[j * N + i] = (int)spots.size();
    while (!st.empty()) {
      const int q = st.back(); st.pop_back();
      const int x = q % N, y = q / N; const u32 c = P.texel(5, (x + 0.5f) / N, (y + 0.5f) / N);
      sp.n++; sp.s += x + 0.5f; sp.t += y + 0.5f;
      if (lumOf(c) > sp.bl) { sp.bl = lumOf(c); sp.bright = c; }
      const int nb[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
      for (auto& d : nb) {
        const int a = x + d[0], b = y + d[1];
        if (a < 0 || b < 0 || a >= N || b >= N || lab[b * N + a] >= 0 || !P.texel(5, (a + 0.5f) / N, (b + 0.5f) / N)) continue;
        lab[b * N + a] = lab[j * N + i]; st.push_back(b * N + a);
      }
    }
    spots.push_back(sp);
  }
  const vec3 n = P.mx - P.mn, c = (P.mn + P.mx) * 0.5f;
  for (const Spot& sp : spots) {
    if (sp.n > N * N / 6) continue;   // (no spots: a plain picture)
    const float s = sp.s / sp.n / N, t = sp.t / sp.n / N;
    const float x = c.x + ((P.mn.x + (1 - s) * n.x) - c.x) * HEAD_FRONT, y = c.y + ((P.mn.y + (1 - t) * n.y) - c.y) * HEAD_FRONT;
    const float r = std::max(0.22f, std::sqrt(sp.n / PI) / N * n.x * HEAD_FRONT * 1.1f), z = P.mx.z + 0.12f;
    P.tube({{vec3(x, y, z), vec3(1, 0, 0), r, r, sp.bright}, {vec3(x, y, z - r * 0.35f), vec3(1, 0, 0), r * 0.95f, r * 0.95f, sp.bright}, {vec3(x, y, z - r * 0.6f), vec3(1, 0, 0), r * 0.5f, r * 0.5f, sp.bright}}, 6, false, true);
  }
}

void shapeSpider(Build& B) {
  const std::string k = kindOf(B);
  const bool armoured = k == "scorpion" || k == "lobster", lobster = k == "lobster";
  if (Part* P = B.part("thorax")) {
    const vec3 h = half(*P);
    Loft L = loftOf(2, {{0, 0.82f, armoured ? 0.65f : 0.8f}, {0.4f, 1, armoured ? 0.75f : 0.95f}, {1, 0.85f, armoured ? 0.65f : 0.8f}}, h.x * 0.6f, h.y * 0.55f);
    L.dome[0] = L.dome[1] = 0.3f;
    for (Key& q : L.keys) q.wTop = 0.85f;
    P->loft(L);
  }
  if (Part* P = B.part("abdomen")) {
    const vec3 h = half(*P);
    if (!armoured) {   // an egg, fullest behind its middle, spinnerets under its tip
      Loft L = loftOf(2, {{0, 0.55f, 0.55f, 0, -0.1f * h.y}, {0.15f, 0.85f, 0.85f}, {0.55f, 1.05f, 1.05f, 0, 0.05f * h.y}, {0.85f, 0.95f, 0.95f}, {1, 0.55f, 0.55f, 0, -0.12f * h.y}},
                      h.x * 0.7f, h.y * 0.75f);
      L.dome[0] = 0.4f; L.dome[1] = 1.2f; L.puff = 0.4f;
      P->loft(L);
      const u32 c = shadeCol(P->mean(), 0.7f);
      for (float s : {-1.f, 1.f}) limb(*P, {{s * 0.4f, -h.y * 0.45f, P->mx.z + 0.2f}, {s * 0.6f, -h.y * 0.55f, P->mx.z + 1.2f}}, 0.4f, 0.12f, c, 4);
    } else {           // armoured plates, ridged across
      std::vector<Key> K;
      const float W = lobster ? 1.05f : 1.f;
      for (int i = 0; i <= 8; i++) { const float t = i / 8.f, w = (i & 1 ? 0.93f : 1.f) * W * (1 - 0.25f * t * t); K.push_back({t, w * (i == 0 ? 0.85f : 1.f), (i & 1 ? 0.62f : 0.68f) * (1 - 0.2f * t), 0, -0.1f * h.y, 0.85f}); }
      Loft L = loftOf(2, K, h.x * 0.45f, h.y * 0.35f);
      L.dome[1] = 0.3f;
      P->loft(L);
    }
  }
  if (Part* P = B.part("head")) {
    const vec3 h = half(*P);
    Loft L = armoured ? loftOf(2, {{0, 0.7f, 0.55f, 0, -0.25f * h.y, 0.8f}, {0.3f, 0.9f, 0.68f, 0, -0.15f * h.y, 0.8f}, {1, 0.92f, 0.72f, 0, -0.1f * h.y, 0.8f}}, h.x * 0.5f, h.y * 0.35f)
                      : loftOf(2, {{0, HEAD_FRONT, HEAD_FRONT}, {0.3f, 0.98f, 0.98f}, {0.75f, 0.95f, 0.95f}, {1, 0.78f, 0.78f}}, h.x * 0.5f, h.y * 0.5f);
    L.dome[1] = 0.3f; L.dome[0] = armoured ? 0.3f : 0;
    P->loft(L);
    if (!armoured) {   // two fangs hanging under the face, curving in
      for (float s : {-1.f, 1.f}) {
        const vec3 root(s * h.x * 0.33f, -h.y * 0.62f, P->mn.z + 0.6f);
        const u32 c = shadeCol(colAt(*P, 5, vec3(root.x, -h.y * 0.85f, P->mn.z)), 0.85f);
        limb(*P, {root, {s * h.x * 0.3f, -h.y * 1.15f, P->mn.z - 0.3f}, {s * h.x * 0.14f, -h.y * 1.38f, P->mn.z + 0.2f}}, h.x * 0.2f, 0.06f, c, 5);
      }
    }
    if (lobster) {   // long feelers, swept out and back over it
      const u32 c = shadeCol(P->mean(), 0.85f);
      for (float s : {-1.f, 1.f})
        limb(*P, {{s * h.x * 0.35f, h.y * 0.4f, P->mn.z + 0.4f}, {s * h.x * 0.75f, h.y * 0.85f, P->mn.z - 2.2f}, {s * h.x * 1.2f, h.y * 0.7f, P->mn.z - 4.6f}, {s * h.x * 1.6f, h.y * 0.25f, P->mn.z - 6.2f}}, 0.22f, 0.05f, c, 4);
    }
  }
  if (Part* P = B.part("eyes")) { if (P->rig().glow) spiderEyes(*P); }
  B.each([](const RigPart& p) { return p.role == "sleg"; }, [&](Part& P) {
    const vec3 h = half(P);
    std::vector<Key> K = legKeys();
    if (lobster) for (Key& q : K) { q.su *= 0.7f; q.sv *= 0.7f; }
    Loft L = loftOf(0, P.side() > 0 ? K : flipped(K), h.z * 0.45f, h.y * 0.45f, 0.6f);
    // (closed at both ends: left open for the hip in the body and the knee in the shin, the knee showed a hole as it bent)
    P.loft(L);
  });
  B.each([](const RigPart& p) { return p.role == "sshin"; }, [&](Part& P) {
    const vec3 h = half(P);
    std::vector<Key> K = shinKeys();
    if (lobster) for (Key& q : K) { q.su *= 0.7f; q.sv *= 0.7f; }
    Loft L = loftOf(1, K, h.x * 0.45f, h.z * 0.45f, 0.6f);
    // (closed at both ends: the point and the knee)
    P.loft(L);
  });
  for (const char* a : {"armR", "armL"}) if (Part* P = B.part(a)) {
    const vec3 h = half(*P);
    P->loft(loftOf(2, {{0, 0.7f, 0.7f}, {0.5f, 1, 0.95f}, {1, 0.75f, 0.75f}}, h.x * 0.45f, h.y * 0.45f, 0.6f));
  }
  for (const char* c : {"clawR", "clawL"}) if (Part* P = B.part(c)) {   // a swollen palm, two fingers closing to points
    const vec3 h = half(*P);
    const float big = lobster ? 1.2f : 1.f, split = P->mn.z + (P->mx.z - P->mn.z) * 0.45f;
    Loft palm = loftOf(2, {{0, 0.8f * big, 0.75f * big}, {0.5f, big, big}, {1, 0.7f, 0.7f}}, h.x * 0.45f, h.y * 0.45f);
    palm.ownBox = true; palm.mn = vec3(P->mn.x, P->mn.y, split); palm.mx = P->mx;
    P->loft(palm);
    for (float s : {-1.f, 1.f}) {
      Loft f = loftOf(2, {}, h.x * 0.15f, h.y * 0.2f, 0.6f);
      f.ownBox = true;
      f.mn = vec3(s > 0 ? 0.08f : P->mn.x * 0.88f, P->mn.y * 0.7f, P->mn.z); f.mx = vec3(s > 0 ? P->mx.x * 0.88f : -0.08f, P->mx.y * 0.7f, split + 0.4f);
      const float w = (f.mx.x - f.mn.x) * 0.5f;
      f.keys = {{0, 0.3f, 0.35f, -s * 0.35f * w}, {0.5f, 0.7f, 0.7f, -s * 0.14f * w}, {1, 0.9f, 0.85f}};
      f.cap[1] = false;
      P->loft(f);
    }
  }
  for (int i = 1; i <= 8; i++) if (Part* P = B.part("tail" + std::to_string(i))) {
    const vec3 h = half(*P);
    const float th = 1 - 0.04f * i;
    Loft L = lobster ? loftOf(2, {{0, 1.2f, 0.7f, 0, -0.2f, 0.75f}, {0.5f, 1.3f, 0.78f, 0, -0.15f, 0.75f}, {1, 1.15f, 0.7f, 0, -0.2f, 0.75f}}, h.x * 0.5f, h.y * 0.4f)
                     : loftOf(2, {{0, 0.85f * th, 0.85f * th}, {0.5f, th, th}, {1, 0.85f * th, 0.85f * th}}, h.x * 0.55f, h.y * 0.55f);
    L.dome[0] = L.dome[1] = 0.2f;
    P->loft(L);
  }
  if (Part* P = B.part("sting")) {
    const u32 c = P->mean();
    if (lobster) {   // a fan of five flat plates
      const float y = (P->mn.y + P->mx.y) * 0.5f;
      for (int i = -2; i <= 2; i++) {
        const float a = i * 0.55f, L = i == 0 ? 2.1f : 1.9f - 0.15f * std::abs(i);
        leaf(*P, vec3(0, y, 0.15f), vec3(std::sin(a) * L, y, 0.15f + std::cos(a) * L), vec3(0, 1, 0), 0.5f, 0.25f, i & 1 ? shadeCol(c, 0.92f) : c, 0.55f);
      }
    } else {         // a bulb, and a barb hooking down from it
      Loft b = loftOf(2, {{0, 0.8f, 0.8f}, {0.5f, 1, 1}, {1, 0.6f, 0.6f}}, 0.25f, 0.3f);
      b.ownBox = true; b.mn = vec3(P->mn.x, -0.6f, P->mn.z); b.mx = vec3(P->mx.x, 0.6f, P->mn.z + 1.0f);
      b.dome[0] = 0.2f; b.dome[1] = 0.3f;
      P->loft(b);
      limb(*P, {{0, -0.25f, 0.8f}, {0, -1.1f, 1.2f}, {0, -1.95f, 0.75f}}, 0.34f, 0.05f, shadeCol(c, 0.75f), 5);
    }
  }
  shapeTrappings(B);   // (a look's own moss, barnacles, crystals...)
}

// ------------------------------------------------------------------ the frog
// A squat body broadest at the haunches, a wide flat head with a round snout, bulging eyes on top, a pouch of a throat,
// thin front legs on splayed fingers, folded back legs on webbed feet.
void shapeFrog(Build& B) {
  if (Part* P = B.part("body")) {
    const vec3 h = half(*P);
    Loft L = loftOf(2, {{0, 0.85f, 0.9f, 0, 0, 0.85f}, {0.35f, 0.95f, 1, 0, 0, 0.85f}, {0.75f, 1.08f, 0.95f, 0, 0, 0.85f}, {1, 0.85f, 0.7f, 0, -0.4f, 0.85f}}, h.x * 0.5f, h.y * 0.4f);
    L.dome[1] = 0.5f; L.puff = 0.2f;
    P->loft(L);
  }
  if (Part* P = B.part("head")) {
    const vec3 h = half(*P);
    Loft L = loftOf(2, {{0, 0.68f, 0.55f, 0, -0.3f, 0.85f}, {0.3f, 0.92f, 0.85f, 0, -0.05f, 0.85f}, {0.75f, 1, 1, 0, 0, 0.85f}, {1, 0.95f, 0.95f, 0, 0, 0.85f}}, h.x * 0.55f, h.y * 0.6f);
    L.dome[0] = 0.6f;
    P->loft(L);
    // the mouth: a dark line round the jaw from cheek to cheek, laid on the head where it is
    const float ym = P->mn.y + h.y * 0.62f, zc = (P->mn.z + P->mx.z) * 0.5f;
    std::vector<vec3> line;
    for (int i = 0; i <= 8; i++) {
      const float a = -1.75f + 3.5f * i / 8;
      const vec3 d(std::sin(a), 0, -std::cos(a)), from = vec3(0, ym, zc) + d * 20.f;
      const float s = P->hit(from, -d);
      if (s >= 0) line.push_back(from - d * (s - 0.04f));
    }
    if (line.size() >= 2) limb(*P, line, 0.13f, 0.13f, shadeCol(colAt(*P, 5, vec3(0, ym, P->mn.z)), 0.6f), 4);
    // brows: the head raised under each eye
    for (const char* e : {"eyeL", "eyeR"}) {
      const int ei = B.M.find(e);
      if (ei < 0) continue;
      const vec3 at = B.M.parts[ei].pivot * 16.f;
      const float s = P->hit(vec3(at.x, P->mx.y + 10, at.z), vec3(0, -1, 0));
      if (s < 0) continue;
      const vec3 top(at.x, P->mx.y + 10 - s, at.z);
      const u32 c = colAt(*P, 2, top);
      P->tube({{top - vec3(0, 0.4f, 0), vec3(1, 0, 0), 1.25f, 1.1f, c}, {top + vec3(0, 0.4f, 0), vec3(1, 0, 0), 1.05f, 0.9f, c}, {top + vec3(0, 0.75f, 0), vec3(1, 0, 0), 0.6f, 0.5f, shadeCol(c, 0.95f)}}, 6, true, true);   // (closed under: its ring stood out of the head round its side)
    }
  }
  for (const char* e : {"eyeL", "eyeR"}) if (Part* P = B.part(e)) {
    const vec3 h = half(*P);
    Loft L = loftOf(1, {{0, 0.85f, 0.85f}, {0.45f, 1, 1}, {1, 0.62f, 0.62f}}, h.x * 0.75f, h.z * 0.75f);
    L.dome[1] = 0.35f;
    P->loft(L);
  }
  if (Part* P = B.part("throat")) {
    const vec3 h = half(*P);
    Loft L = loftOf(2, {{0, 0.7f, 0.7f}, {0.5f, 1, 1.1f}, {1, 0.8f, 0.8f}}, h.x * 0.6f, h.y * 0.6f);
    L.dome[0] = L.dome[1] = 0.3f;
    P->loft(L);
  }
  if (Part* P = B.part("tongue")) {   // a long tongue, a sticky blob at its tip
    const vec3 h = half(*P);
    Loft L = loftOf(2, {{0, 1.4f, 1.4f}, {0.08f, 0.7f, 0.7f}, {1, 1, 1}}, h.x * 0.4f, h.y * 0.4f);
    L.dome[0] = 0.3f;
    P->loft(L);
  }
  // the legs hang from the body's underside at its edges (their boxes meet the body's only along an edge): each grows up
  // into the body, a back leg's haunch rounding in under it, so none floats loose of the rounded body
  const int bi = B.M.find("body");
  const float rise = bi < 0 ? 1.2f : clampv((B.M.parts[bi].max.y - B.M.parts[bi].min.y) * 16 * 0.45f, 1.f, 2.2f);
  for (const char* l : {"legFL", "legFR", "legBL", "legBR"}) if (Part* P = B.part(l)) {
    const vec3 h = half(*P);
    const float s = P->side();
    const u32 c = shadeCol(P->mean(), 0.92f);
    if (P->rig().front) {
      Loft L = loftOf(1, {}, h.x * 0.4f, h.z * 0.4f);
      L.ownBox = true; L.mn = P->mn; L.mx = P->mx; L.mx.y += rise;
      const float tTop = (P->mx.y - P->mn.y) / (L.mx.y - L.mn.y);
      L.keys = {{0, 0.6f, 0.6f}, {0.5f * tTop, 0.55f, 0.55f}, {tTop, 0.85f, 0.85f}, {1, 0.78f, 0.8f}};
      P->loft(L);
      const vec3 o(0, P->mn.y + 0.15f, 0);
      toes(*P, o, {{s * 0.9f, P->mn.y + 0.08f, -1.3f}, {-s * 0.5f, P->mn.y + 0.08f, -1.4f}, {s * 0.3f, P->mn.y + 0.08f, 0.95f}}, 0.22f, c);
    } else {
      const float cx = (P->mn.x + P->mx.x) * 0.5f, y = P->mn.y + 0.06f;
      // folded: a thick thigh at the hip, the knee, a thin shin forward low along the ground to the foot
      P->loft(loftOf(2, {{0, 0.5f, 0.35f, 0, -0.6f * h.y}, {0.4f, 0.6f, 0.5f, 0, -0.45f * h.y}, {0.75f, 1, 1}, {1, 0.8f, 0.85f}}, h.x * 0.5f, h.y * 0.5f));
      // the haunch: from the thigh's inner half up and in under the body (the body's side is on the leg's inner face)
      const bool inMin = std::fabs(P->mn.x) < std::fabs(P->mx.x);   // (the inner face: the one at the pivot, on the body's edge)
      const float in = inMin ? P->mn.x : P->mx.x, w = (P->mx.x - P->mn.x) * 0.65f, len = P->mx.z - P->mn.z;
      lpc::joint(*P, vec3(inMin ? in - rise : in - w, P->mn.y + h.y * 0.8f, P->mn.z + len * 0.42f), vec3(inMin ? in + w : in + rise, P->mx.y + rise, P->mx.z - len * 0.04f));
      P->plate({{cx - 0.4f, y, P->mn.z + 0.4f}, {cx - 1.5f, y, P->mn.z - 1.4f}, {cx - 0.5f, y, P->mn.z - 1.7f}, {cx + 0.3f, y, P->mn.z - 1.8f}, {cx + 1.3f, y, P->mn.z - 1.3f}, {cx + 0.4f, y, P->mn.z + 0.4f}},
               vec3(0, 1, 0), 0.16f, c);
    }
  }
  shapeTrappings(B);   // (a look's own moss, barnacles, crystals...)
}
} // namespace

void crawlSpecies(std::vector<Species>& out) {
  // budgets: the whole creature, every part built, about 10% over what it is now (a snake 810, the rattlesnake 978
  // with its rattle and tongue, the stone mite 902; a spider 1226: sixteen leg parts; the scorpion 2218 and the lobster
  // 2292 with their pincers and tails; the frog 1000 with its tongue. Since: the legs closed at the hip and knee (a
  // spider 1898 in its webbed look, the scorpion 2602, the lobster 2676), the frog's legs grown into its body (1454 with
  // its lily pad))
  for (const char* k : {"green_snake", "adder"}) out.push_back(on("segmented", k, 890, shapeSegmented));
  out.push_back(on("segmented", "rattlesnake", 1080, shapeSegmented));
  out.push_back(on("segmented", "stone_mite", 990, shapeSegmented));
  for (const char* k : {"spider", "cave_spider", "broodmother"}) out.push_back(on("spider", k, 2020, shapeSpider, 1.25f));   // (its mossy and webbed looks)
  out.push_back(on("spider", "scorpion", 2760, shapeSpider, 1.15f));
  out.push_back(on("spider", "lobster", 2840, shapeSpider, 1.15f));
  out.push_back(on("frog", "frog", 1540, shapeFrog, 1.3f, 0.8f));   // (its lily pad)
  // the other worlds' (tools/port/starting_system.py: models of their own on these body plans): the Moon's regolith
  // hopper, Rust's six-legged rust beetle with its horn, Brimstone's sulphur crab with crystals on its back and its slug
  out.push_back(on("frog", "regolith_hopper", 1540, shapeFrog, 1.3f, 0.8f));
  out.push_back(on("spider", "rust_beetle", 2200, shapeSpider, 1.15f));
  out.push_back(on("spider", "sulphur_crab", 2860, shapeSpider, 1.15f));
  out.push_back(on("segmented", "magma_slug", 990, shapeSegmented));
}

} // namespace dq::lpc::sm
