// assets/item_lowpoly_weapons.cpp — the shapes of the low-poly weapons (see item_lowpoly.h): swords of every length (a
// faceted pommel, a wrapped grip, a crossguard whose quillons turn toward the blade, the blade bevelled to its edges with
// a fuller down it), spears and javelins (a leaf-shaped head with a midrib), the flail (its chain loose, link by link), the
// war hammer, the battle axe, the throwing axe, the club, staffs, and bows (limbs, grip, nocks, string; drawn, its arrow).
#include "assets/item_lowpoly_shapes.h"
#include "assets/item_build.h"

namespace dq::lpi {
namespace {

// a blade's section: edges at +-W (sharp), bevels in by B to the flats at +-T, a fuller (half width F, depth G) down its
// middle
std::vector<vec2> bladeSec(float W, float T, float B, float F, float G) {
  B = std::min(B, W * 0.8f); F = std::min(F, W - B - 0.002f);
  if (F < 0.003f) { F = 0; G = 0; }
  return {{W, 0}, {W - B, T}, {F, T}, {0, T - G}, {-F, T}, {-W + B, T}, {-W, 0}, {-W + B, -T}, {-F, -T}, {0, -T + G}, {F, -T}, {W - B, -T}};
}

// a sword (the voxel model's proportions): L its length along the diagonal, bw its blade's width, guard the crossguard's
// half span, gripTo where the grip ends (the guard just past it, the blade after)
void sword(Ctx& C, float L, float bw, float guard, float gripTo = 0.25f) {
  Kit& K = C.K;
  const int g0 = K.group; K.group = HAFT_GROUP;   // (the pommel and grip: what a loose blade leaves off)
  K.ball(diag(-0.008f), vec3(0.054f, 0.048f, 0.054f), K.paint(pic(0.9f)), 3, 6, DU);   // the pommel: a faceted knob
  {   // the grip: wrapped (its facets turn round it as a wrap does), a ferrule at each end
    const int grip = K.paint(pic()), fer = K.paint(pic(0.78f));
    std::vector<Sec> S; std::vector<int> seg;
    auto st = [&](float u, float r, int p, float ph = 0) { S.push_back(station(diag(u), DU, ngon(6, r, r, ph))); seg.push_back(p); };
    st(0.03f, 0.026f, fer); st(0.042f, 0.036f, fer); st(0.06f, 0.036f, fer); st(0.064f, 0.032f, grip);
    const int n = std::max(3, (int)std::lround((gripTo - 0.1f) / 0.035f));
    for (int i = 1; i < n; i++) st(0.064f + (gripTo - 0.1f) * i / n, i & 1 ? 0.0355f : 0.0335f, grip, i * 0.32f);
    st(gripTo - 0.036f, 0.032f, fer, n * 0.32f); st(gripTo - 0.032f, 0.036f, fer); st(gripTo - 0.008f, 0.036f, fer); st(gripTo, 0.03f, fer);
    seg.pop_back();
    K.loft(S, seg, true, true);
  }
  K.group = g0;
  const float gu = gripTo + 0.02f;
  {   // the crossguard: its quillons turned up a touch toward the blade, flared at their ends
    const int gp = K.paint(pic(0.88f)), gt = K.paint(pic(1.04f));
    auto gsec = [](float a, float d) { return ngon(6, a, d, PI / 6); };
    std::vector<vec3> p = {diag(gu + 0.024f, -guard), diag(gu + 0.018f, -guard * 0.82f), diag(gu + 0.006f, -guard * 0.45f), diag(gu, 0),
                           diag(gu + 0.006f, guard * 0.45f), diag(gu + 0.018f, guard * 0.82f), diag(gu + 0.024f, guard)};
    const float gk = clampv(bw / 0.15f, 0.6f, 1.25f);   // (a knife's guard is a small one)
    std::vector<std::vector<vec2>> s = {gsec(0.03f * gk, 0.044f * gk), gsec(0.032f * gk, 0.048f * gk), gsec(0.03f * gk, 0.046f * gk), gsec(0.04f * gk, 0.058f * gk),
                                        gsec(0.03f * gk, 0.046f * gk), gsec(0.032f * gk, 0.048f * gk), gsec(0.03f * gk, 0.044f * gk)};
    pathLoft(K, p, s, {gt, gp, gp, gp, gp, gt}, true, true);
  }
  {   // the blade: bevelled to both edges, a fuller down it, narrowing to the point
    const float b0 = gu + 0.04f, T = 0.022f, W0 = bw * 0.6f, W1 = bw * 0.475f;
    const bool full = L - 0.22f > b0 + 0.12f;
    const float f0 = b0 + 0.035f, f1 = L - 0.22f;
    auto W = [&](float u) { return W0 + (W1 - W0) * clampv((u - b0) / std::max(0.01f, L - 0.14f - b0), 0.f, 1.f); };
    auto at = [&](float u, float g) { return station(diag(u), DU, bladeSec(W(u), T * (1 - 0.15f * (u - b0) / (L - b0)), W(u) * 0.48f, W(u) * 0.22f, g), (u - b0) / (L - b0)); };
    std::vector<Sec> S = {at(b0, 0)};
    if (full) { S.push_back(at(f0, 0)); S.push_back(at(f0 + 0.04f, T * 0.5f)); S.push_back(at(f1 - 0.04f, T * 0.5f)); S.push_back(at(f1, 0)); }
    S.push_back(at(L - 0.14f, 0));
    Sec tip = at(L, 0); for (auto& q : tip.pts) q = vec2(0); S.push_back(tip);
    const int face = K.paint(pic()), point = K.paint(pic(1.05f));
    std::vector<int> seg(S.size() - 1, face); seg.back() = point;
    K.loft(S, seg, true, false);
  }
  C.fin.gemR = std::min(0.07f, bw * 0.4f);
}

// a leaf-shaped head on a socket: from u0 (round) widening to its widest at uw, to the point at u1; a midrib down both faces
void leafHead(Kit& K, float u0, float uw, float u1, float Wmax, float T) {
  auto leaf = [&](float W, float t) { return std::vector<vec2>{{W, 0}, {W * 0.5f, t * 0.62f}, {0, t}, {-W * 0.5f, t * 0.62f}, {-W, 0}, {-W * 0.5f, -t * 0.62f}, {0, -t}, {W * 0.5f, -t * 0.62f}}; };
  const float a = (uw - u0), b = (u1 - uw);
  std::vector<Sec> S = {station(diag(u0), DU, ngon(8, 0.036f, 0.036f, PI / 8), 0), station(diag(u0 + a * 0.35f), DU, leaf(Wmax * 0.55f, T * 1.05f), 0.2f),
                        station(diag(uw), DU, leaf(Wmax, T), 0.45f), station(diag(uw + b * 0.45f), DU, leaf(Wmax * 0.72f, T * 0.85f), 0.7f),
                        station(diag(uw + b * 0.82f), DU, leaf(Wmax * 0.32f, T * 0.6f), 0.9f), station(diag(u1), DU, std::vector<vec2>(8, vec2(0)), 1)};
  const int f = K.paint(pic(1.04f));
  K.loft(S, {f}, true, false);
}

void spear(Ctx& C) {
  Kit& K = C.K;
  haft(K, 1.35f, 0.065f);
  sleeve(K, 1.27f, 1.37f, 0.042f, K.paint(pic(0.85f)), 0, 8);
  leafHead(K, 1.34f, 1.5f, 1.78f, 0.092f, 0.03f);
  C.fin.gemAt = diag(1.46f); C.fin.gemR = 0.04f;
}

void javelin(Ctx& C) {
  Kit& K = C.K;
  haft(K, 0.86f);
  sleeve(K, 0.8f, 0.88f, 0.042f, K.paint(pic(0.85f)), 0, 8);
  leafHead(K, 0.86f, 0.98f, 1.14f, 0.08f, 0.03f);
  C.fin.gemAt = diag(0.95f); C.fin.gemR = 0.04f;
}

// the flail: a short haft, a knob and a ring at its head, a chain of four links each turned a quarter from the last
// hanging straight down the picture, and a spiked ball. Each link and the ball are pieces of their own (VoxelModel::loose)
// so a held flail swings them, as the voxel one does.
void flail(Ctx& C) {
  Kit& K = C.K;
  K.group = 0;
  haft(K, 0.62f, 0.075f);
  K.loft({station(diag(0.58f), DU, ngon(6, 0.042f, 0.042f), 0), station(diag(0.64f), DU, ngon(6, 0.046f, 0.046f), 0.5f), station(diag(0.69f), DU, ngon(6, 0.03f, 0.03f), 1)},
         {K.paint(pic(0.9f))}, true, true);
  const float head = 0.68f, step = 0.11f;
  const int iron = K.paint(pic(0.82f));
  loop(K, diag(head + 0.025f), DU, DV, 0.03f, 0.03f, 6, 0.011f, 0.011f, iron, 4);
  vec3 prev = diag(head);
  for (int i = 0; i < 4; i++) {
    K.group = i + 1;
    const vec3 nxt = diag(head - (i + 1) * step, -(i + 1) * step);
    const vec3 Y = glm::normalize(nxt - prev), X = (i & 1) ? vec3(0, 0, 1) : glm::normalize(glm::cross(Y, vec3(0, 0, 1)));
    const float half = glm::length(nxt - prev) * 0.5f;
    loop(K, (prev + nxt) * 0.5f, X, Y, 0.026f, 0.026f, 6, 0.0105f, 0.0105f, iron, 4, half - 0.026f + 0.012f);
    C.fin.loose.push_back({prev, nxt});
    prev = nxt;
  }
  K.group = 5;
  const vec3 cen = diag(head - 4.65f * step, -4.65f * step);
  const int ball = K.paint(pic(1.06f)), stud = K.paint(pic(1.12f));
  K.ball(cen, vec3(0.1f), ball, 4, 6);
  for (vec3 d : {vec3(1, 0, 0), vec3(-1, 0, 0), vec3(0, -1, 0), vec3(0, 0, 1), vec3(0, 0, -1), glm::normalize(vec3(1, -1, 0)), glm::normalize(vec3(-1, -1, 0))})
    spike(K, cen + d * 0.08f, cen + d * 0.16f, 0.032f, 0.032f, stud, 4);
  C.fin.loose.push_back({prev, cen});
  K.group = 0;
  C.fin.gemAt = cen; C.fin.gemR = 0.045f;
}

void warhammer(Ctx& C) {
  Kit& K = C.K;
  haft(K, 0.88f, 0.085f);
  sleeve(K, 0.74f, 0.8f, 0.052f, K.paint(pic(0.82f)));
  const vec3 c = diag(0.88f, -0.02f);
  K.box(c, DU, DZ, DV, vec3(0.1f, 0.09f, 0.27f), 0.026f, K.paint(pic()), K.paint(pic(1.06f)));   // the head
  K.box(diag(0.88f, -0.31f), DU, DZ, DV, vec3(0.108f, 0.098f, 0.025f), 0.02f, K.paint(pic(1.12f)), K.paint(pic(1.12f)));   // its striking face
  spike(K, diag(0.88f, 0.24f), diag(0.88f, 0.42f), 0.06f, 0.055f, K.paint(pic(1.1f)), 4);   // a spike on the back
}

void battleaxe(Ctx& C) {
  Kit& K = C.K;
  haft(K, 1.02f);
  sleeve(K, 0.62f, 0.98f, 0.06f, K.paint(pic(0.82f)));
  axeBladeFor(C, 0.78f, 1.06f, 1.f, 0.046f);
  axeBladeFor(C, 0.78f, 1.06f, -1.f, 0.046f);
  C.fin.gemAt = diag(0.8f); C.fin.gemR = 0.05f;
}

void throwingAxe(Ctx& C) {
  Kit& K = C.K;
  haft(K, 0.52f, 0.07f, false, 0.08f, 0.3f);
  sleeve(K, 0.38f, 0.54f, 0.045f, K.paint(pic(0.82f)));
  axeBladeFor(C, 0.48f, 0.72f, 1.f, 0.034f);
}

void club(Ctx& C) {   // a knotted log, widening to its head, studded
  Kit& K = C.K;
  K.shaft(diag(-0.03f), diag(0.34f), 0.044f, 0.05f, K.paint(pic(0.92f)), 6, true, false);
  const float us[] = {0.3f, 0.46f, 0.64f, 0.82f, 0.98f, 1.08f, 1.13f};
  const float rs[] = {0.055f, 0.074f, 0.1f, 0.118f, 0.13f, 0.11f, 0.05f};
  std::vector<Sec> S;
  for (int i = 0; i < 7; i++) {   // (each section a little uneven: a branch, not a turned pole)
    std::vector<vec2> p = ngon(7, rs[i], rs[i] * 0.96f, i * 0.4f);
    for (size_t j = 0; j < p.size(); j++) p[j] *= 1.f + 0.07f * std::sin((float)(i * 7 + (int)j) * 2.3f);
    S.push_back(station(diag(us[i]), DU, p, (float)i / 6));
  }
  K.loft(S, {K.paint(pic())}, true, true);
  auto rAt = [&](float u) { for (int i = 0; i + 1 < 7; i++) if (u <= us[i + 1]) return rs[i] + (rs[i + 1] - rs[i]) * (u - us[i]) / (us[i + 1] - us[i]); return rs[6]; };
  const int stud = K.paint(pic(1.12f));
  for (vec2 uv : {vec2(0.6f, 1), vec2(0.75f, -1), vec2(0.9f, 1), vec2(1.0f, -1), vec2(0.68f, 0)}) {
    const float r = rAt(uv.x);
    if (uv.y != 0) spike(K, diag(uv.x, uv.y * r * 0.8f), diag(uv.x, uv.y * (r + 0.065f)), 0.026f, 0.026f, stud);
    for (float z : {1.f, -1.f}) if (uv.y == 0 || (uv.x > 0.85f && z * uv.y > 0)) spike(K, diag(uv.x, 0, z * r * 0.8f), diag(uv.x, 0, z * (r + 0.065f)), 0.026f, 0.026f, stud);
  }
}

void staff(Ctx& C) {   // a long shaft with three rings, a cradle of three prongs at its top, holding a glowing stone
  Kit& K = C.K;
  const int sh = K.paint(pic()), ring = K.paint(pic(0.75f));
  std::vector<Sec> S; std::vector<int> seg;
  auto st = [&](float u, float r, int p) { S.push_back(station(diag(u), DU, ngon(6, r, r))); seg.push_back(p); };
  st(-0.045f, 0.022f, sh); st(-0.03f, 0.03f, sh);
  for (float u : {0.2f, 0.28f, 0.6f}) { st(u - 0.002f, 0.029f, ring); st(u + 0.012f, 0.039f, ring); st(u + 0.026f, 0.029f, sh); }
  st(0.95f, 0.027f, sh); st(0.99f, 0.036f, sh); st(1.01f, 0.03f, sh);
  seg.pop_back();
  K.loft(S, seg, true, true);
  const int claw = K.paint(pic(0.95f));
  for (vec3 o : {DV, -DV, DZ * 1.2f}) {
    std::vector<vec3> p = {diag(0.98f) + o * 0.025f, diag(1.06f) + o * 0.085f, diag(1.16f) + o * 0.07f, diag(1.2f) + o * 0.035f};
    pathLoft(K, p, {ngon(4, 0.016f, 0.016f, PI / 4), ngon(4, 0.014f, 0.014f, PI / 4), ngon(4, 0.011f, 0.011f, PI / 4), std::vector<vec2>(4, vec2(0))}, {claw}, true, false);
  }
  // the stone: its colour where the picture has it, lit from within
  u32 sc = C.I.fillAt(diag(1.12f).x, diag(1.12f).y);
  if (const SpritePx* g = C.I.best([](const SpritePx& p) { return p.sat * 255 + p.lum * 0.3f; }, [](const SpritePx& p) { return p.i + (15 - p.j) > 18; })) sc = voxRGBA(g->r, g->g, g->b);
  const int stone = K.paint(glowP(sc)), stone2 = K.paint(glowP(voxShade(sc, 1.12f)));
  K.loft({station(diag(1.03f), DU, std::vector<vec2>(6, vec2(0))), station(diag(1.08f), DU, ngon(6, 0.058f, 0.058f, PI / 6)), station(diag(1.15f), DU, ngon(6, 0.058f, 0.058f, PI / 6)),
          station(diag(1.22f), DU, std::vector<vec2>(6, vec2(0)))}, {stone, stone, stone2}, false, false);
  C.fin.gemAt = diag(0.6f); C.fin.gemR = 0.035f;
}

// the bow (the voxel one's curve and tiles): its limbs tapering to the nocks, a leather grip, the string; drawn back
// (pull 0..1) the limbs bend, the string comes back to the nock point with the arrow on it
vec2 bowPoint(float u, float pull) {
  const vec2 t0 = vec2(-0.43f) * (1 - pull * 0.09f), t1 = vec2(0.43f) * (1 - pull * 0.09f), c = vec2(-0.47f, 0.47f) * (1 + pull * 0.3f);
  return (1 - u) * (1 - u) * t0 + 2 * (1 - u) * u * c + u * u * t1;
}
void bow(Ctx& C, float pull) {
  Kit& K = C.K;
  const int limb = K.paint(tileP(C.tile("stripped_oak_log_side"), vec4(4, 2, 6, 14))), leather = K.paint(tileP(C.tile("leather"), vec4(5, 5, 9, 9))),
            nock = K.paint(tileP(C.tile("dark_oak_planks"), vec4(6, 6, 10, 10))), str = K.paint(tileP(C.tile("white_wool"), vec4(6, 6, 10, 10)));
  {
    std::vector<vec3> p; std::vector<std::vector<vec2>> s;
    for (float u : {0.f, 0.08f, 0.2f, 0.34f, 0.44f, 0.56f, 0.66f, 0.8f, 0.92f, 1.f}) {
      const float mid = std::fabs(u - 0.5f), w = (0.085f - mid * 0.08f) * 0.5f, d = (0.07f - mid * 0.03f) * 0.5f;
      p.push_back(vec3(bowPoint(u, pull), 0)); s.push_back(ngon(6, w, d));
    }
    pathLoft(K, p, s, {limb}, true, true);
  }
  {   // the grip, wrapped in leather
    std::vector<vec3> p; std::vector<std::vector<vec2>> s;
    for (auto [u, r] : std::vector<std::pair<float, float>>{{0.41f, 0.044f}, {0.425f, 0.054f}, {0.5f, 0.056f}, {0.575f, 0.054f}, {0.59f, 0.044f}}) { p.push_back(vec3(bowPoint(u, pull), 0)); s.push_back(ngon(6, r, r * 1.05f)); }
    pathLoft(K, p, s, {leather}, true, true);
  }
  for (float u : {0.f, 1.f}) {   // the nocks
    const vec2 t = bowPoint(u, pull), d = glm::normalize(bowPoint(u == 0 ? 0.03f : 0.97f, pull) - t);
    K.shaft(vec3(t - d * 0.025f, 0), vec3(t + d * 0.035f, 0), 0.03f, 0.036f, nock, 6, true, true, 0.038f, 0.04f);
  }
  const vec2 t0 = bowPoint(0, pull), t1 = bowPoint(1, pull), nk(pull * 0.27f, -pull * 0.27f);
  if (pull > 0) {
    K.shaft(vec3(t0, 0), vec3(nk, 0), 0.008f, 0.008f, str, 3, false, false);
    K.shaft(vec3(t1, 0), vec3(nk, 0), 0.008f, 0.008f, str, 3, false, false);
    const vec2 d(-0.7071f, 0.7071f);   // the arrow on the string, pointing through the grip
    auto at = [&](float u, float z = 0) { return vec3(nk + d * u, z); };
    K.shaft(at(0), at(0.74f), 0.017f, 0.017f, K.paint(tileP(C.tile("stripped_oak_log_side"), vec4(5, 3, 6, 12))), 4, true, true);
    const int head = K.paint(tileP(C.tile("iron_block"), vec4(4, 4, 8, 8)));
    K.loft({station(at(0.71f), vec3(d, 0), ngon(4, 0.02f, 0.012f), 0), station(at(0.76f), vec3(d, 0), ngon(4, 0.042f, 0.014f), 0.4f),
            station(at(0.87f), vec3(d, 0), std::vector<vec2>(4, vec2(0)), 1)}, {head}, true, false);
    const int fl = K.paint(tileP(C.tile("white_wool"), vec4(4, 4, 8, 8)));
    for (int i = 0; i < 3; i++) {   // three vanes round the shaft
      const float a = TAU * i / 3 + 0.4f;
      const vec3 o = glm::normalize(vec3(-d.y, d.x, 0)) * std::cos(a) + vec3(0, 0, 1) * std::sin(a);
      card(K, at(0.03f) + o * 0.012f, at(0.17f) + o * 0.012f, at(0.15f) + o * 0.05f, at(0.04f) + o * 0.056f, fl);
    }
  } else K.shaft(vec3(t0, 0), vec3(t1, 0), 0.008f, 0.008f, str, 3, false, false);
}
} // namespace

bool buildWeapon(const std::string& kind, Ctx& C) {
  if (kind == "sword") sword(C, 1.22f, 0.15f, 0.22f);
  else if (kind == "dagger") sword(C, 0.92f, 0.13f, 0.16f);
  else if (kind == "throwing_knife") sword(C, 0.70f, 0.10f, 0.08f, 0.22f);
  else if (kind == "longsword") sword(C, 1.48f, 0.18f, 0.28f, 0.32f);
  else if (kind == "greatsword") sword(C, 1.72f, 0.26f, 0.38f, 0.42f);
  else if (kind == "spear") spear(C);
  else if (kind == "javelin") javelin(C);
  else if (kind == "mace") flail(C);
  else if (kind == "warhammer") warhammer(C);
  else if (kind == "battleaxe") battleaxe(C);
  else if (kind == "throwing_axe") throwingAxe(C);
  else if (kind == "club") club(C);
  else if (kind == "staff") staff(C);
  else if (kind == "bow") {
    const std::string& k = C.base;
    const float pull = k == "bow" ? 0.f : startsWith(k, "bow_pq") ? clampv(k.back() - '0', 0, 8) / 8.f : std::array<float, 3>{0.35f, 0.65f, 1.f}[(size_t)clampv(k.back() - '0', 0, 2)];
    bow(C, pull);
  } else return false;
  return true;
}

} // namespace dq::lpi
