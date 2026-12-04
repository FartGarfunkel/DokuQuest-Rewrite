// render/sky_bodies.cpp — the Sky Kit's body layer: every planet and moon of the current star system (sim/system_model.h)
// drawn where it really is and at its real size from here, as a smooth globe shaded a pixel at a time (assets/shaders/
// sky_body.glsl, planet.glsl): its own painted picture (seas and land with their shallows and peaks, craters with bright
// rims, dunes, ice and its cracks, a giant's bands stirred into eddies and storms), its cloud shell drifting over it and
// throwing shadows, its air glowing along the rim and in a halo past it, and its rings (with the two shadows). Seen from a
// land with air, the air in front of it too. The pictures are painted once per look (1024 x 512 and a cloud shell to
// match, on a thread of their own; filtered smooth, with mip levels) and shared with the sky's world under the ship
// (render/sky.cpp). Drawn behind everything else at the far depth, far bodies first.
#include "render/sky.h"
#include "render/sky_bodies.h"
#include "render/space_backdrop.h"
#include "client/session.h"
#include "sim/system_model.h"
#include "gen/galaxy.h"
#include <chrono>
#include <future>
#include <map>

namespace dq {

namespace {

constexpr int PW = 1024, PH = 512, ROWS = 24, SEGS = 48, RING_SEGS = 128;
constexpr float SKY_D = 100.f;   // the sky's units: every body's centre this far out, its radius to match its size

// ---- painting a body's picture ----
inline u32 hsh(int x, int y, int z, u32 s) {
  u32 h = s ^ (u32)x * 0x8da6b343u ^ (u32)y * 0xd8163841u ^ (u32)z * 0xcb1ab31fu;
  h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15; return h;
}
inline float h01(int x, int y, int z, u32 s) { return (hsh(x, y, z, s) & 0xffffff) / (float)0x1000000; }
float vnoise(vec3 p, u32 s) {
  const vec3 i = glm::floor(p), f = p - i, u = f * f * (3.f - 2.f * f);
  const int x = (int)i.x, y = (int)i.y, z = (int)i.z;
  auto c = [&](int a, int b, int d) { return h01(x + a, y + b, z + d, s); };
  const float x00 = glm::mix(c(0, 0, 0), c(1, 0, 0), u.x), x10 = glm::mix(c(0, 1, 0), c(1, 1, 0), u.x);
  const float x01 = glm::mix(c(0, 0, 1), c(1, 0, 1), u.x), x11 = glm::mix(c(0, 1, 1), c(1, 1, 1), u.x);
  return glm::mix(glm::mix(x00, x10, u.y), glm::mix(x01, x11, u.y), u.z);
}
float fbm(vec3 p, u32 s, int oct = 5) {
  float sum = 0, a = 0.5f, n = 0;
  for (int k = 0; k < oct; k++) { sum += vnoise(p, s + k * 7919) * a; n += a; p = p * 2.03f + vec3(1.7f, 9.2f, 3.1f); a *= 0.5f; }
  return sum / n;
}
float ridged(vec3 p, u32 s, int oct = 5) {
  float sum = 0, a = 0.5f, n = 0;
  for (int k = 0; k < oct; k++) { const float r = 1.f - std::fabs(vnoise(p, s + k * 104729) * 2.f - 1.f); sum += r * r * a; n += a; p = p * 2.07f + vec3(5.3f, 1.1f, 7.7f); a *= 0.5f; }
  return sum / n;
}
vec3 rampAt(const std::vector<vec3>& R, float t) {
  if (R.empty()) return vec3(t);
  t = std::clamp(t, 0.f, 1.f) * (R.size() - 1);
  const int i = std::min((int)t, (int)R.size() - 2);
  return R.size() == 1 ? R[0] : glm::mix(R[i], R[i + 1], t - i);
}
inline float sat(float v) { return std::clamp(v, 0.f, 1.f); }
inline float sstep(float a, float b, float v) { const float t = sat((v - a) / (b - a)); return t * t * (3 - 2 * t); }

struct Painted { std::vector<u8> paint, clouds; };

Painted paint(const BodyLook& L) {
  Painted P;
  P.paint.resize((size_t)PW * PH * 4); P.clouds.resize((size_t)PW * PH * 4);
  const u32 s = L.seed;
  // craters: round pits (a direction and a size each), many small and a few great
  std::vector<vec4> pits;
  if (L.type == "cratered" || L.type == "volcanic" || L.type == "desert" || L.type == "ice") {
    const int n = L.type == "cratered" ? 90 : L.type == "ice" ? 18 : 26;
    for (int k = 0; k < n; k++) {
      const float z = h01(k, 1, 0, s) * 2 - 1, a = h01(k, 2, 0, s) * 6.2831853f, r = std::sqrt(1 - z * z);
      pits.push_back(vec4(r * std::cos(a), z, r * std::sin(a), 0.02f + 0.13f * std::pow(h01(k, 3, 0, s), 3.f)));
    }
  }
  // a giant's storms: ovals in the bands
  std::vector<vec4> storms;
  if (L.type == "gas") for (int k = 0; k < 5; k++) {
    const float lat = (h01(k, 5, 1, s) - 0.5f) * 1.6f, lon = h01(k, 6, 1, s) * 6.2831853f;
    storms.push_back(vec4(std::cos(lat) * std::cos(lon), std::sin(lat), std::cos(lat) * std::sin(lon), k == 0 ? 0.13f : 0.035f + 0.04f * h01(k, 7, 1, s)));
  }
  const bool airy = L.airThick > 0;
  // its storms: great spirals of cloud at middle latitudes, turning the way their hemisphere turns, a clear eye in each
  std::vector<vec4> cyclones;
  if (airy && L.type != "gas") for (int k = 0; k < 5; k++) {
    const float lat = (0.25f + 0.5f * h01(k, 9, 2, s)) * (h01(k, 10, 2, s) < 0.5f ? -1.f : 1.f) * 1.2f, lon = h01(k, 11, 2, s) * 6.2831853f;
    cyclones.push_back(vec4(std::cos(lat) * std::cos(lon), std::sin(lat), std::cos(lat) * std::sin(lon), 0.18f + 0.22f * h01(k, 12, 2, s)));
  }
  for (int y = 0; y < PH; y++) for (int x = 0; x < PW; x++) {
    const float lat = (0.5f - (y + 0.5f) / PH) * 3.14159265f, lon = (x + 0.5f) / PW * 6.2831853f;
    const vec3 p(std::cos(lat) * std::cos(lon), std::sin(lat), std::cos(lat) * std::sin(lon));
    const float al = std::fabs(p.y);
    vec3 c(0.5f); float water = 0;
    if (L.type == "terran") {
      const vec3 w(fbm(p * 1.3f + 7.f, s + 9, 3), fbm(p * 1.3f + 1.f, s + 10, 3), fbm(p * 1.3f + 4.f, s + 11, 3));
      const vec3 q = p + (w - 0.5f) * 0.6f;
      const float land = fbm(q * 2.1f + 3.f, s, 7), hi = fbm(q * 6.f + 11.f, s + 1, 6), wet = fbm(q * 3.f + 17.f, s + 12, 4);
      const float coast = sat((land - 0.47f) / 0.05f);
      if (land <= 0.52f) {   // sea: deep to the shallows along the coasts
        c = glm::mix(L.col[0] * 0.8f, L.col[3], std::pow(coast, 1.6f));
        c = glm::mix(c, glm::mix(L.col[3], L.col[2], 0.35f), sstep(0.505f, 0.52f, land) * 0.5f);
        water = 1;
      } else {   // land: greens to dry ground by the wet, darker in the hills, rock and snow on the peaks
        const float alt = sat((land - 0.52f) / 0.22f);
        c = glm::mix(L.col[2], L.col[1], sstep(0.35f, 0.65f, wet + (0.5f - al) * 0.25f));
        c *= 0.82f + 0.3f * hi;
        c = glm::mix(c, glm::mix(L.col[1], vec3(0.36f, 0.33f, 0.3f), 0.55f) * 0.85f, sstep(0.45f, 0.8f, alt + (hi - 0.5f) * 0.4f) * 0.75f);
        if (alt + (hi - 0.5f) * 0.5f > 0.8f) c = glm::mix(c, vec3(0.92f, 0.94f, 0.97f), 0.8f);
      }
      if (al + (fbm(p * 5.f, s + 2) - 0.5f) * 0.14f > 1 - L.caps) { c = glm::mix(vec3(0.86f, 0.9f, 0.96f), vec3(0.96f, 0.98f, 1.f), fbm(p * 9.f, s + 3, 3)); water = 0; }
    } else if (L.type == "gas") {   // bands by latitude, their edges torn into eddies, storms in them
      const vec3 w(fbm(p * vec3(2.f, 5.f, 2.f) + 3.f, s, 5), fbm(p * vec3(3.f, 9.f, 3.f) + 8.f, s + 1, 5), 0);
      float yy = p.y + (w.x - 0.5f) * 0.1f + (w.y - 0.5f) * 0.05f;
      float b = 0.5f + 0.3f * std::sin(yy * 17.f) + 0.14f * std::sin(yy * 41.f + 1.3f) + 0.06f * std::sin(yy * 97.f + 0.4f);
      b += (fbm(vec3(p.x * 2.5f, yy * 60.f, p.z * 2.5f), s + 3, 4) - 0.5f) * 0.25f;   // (fine streaks along the bands)
      b = 0.5f + (b - 0.5f) * L.bandContrast;
      c = rampAt(L.ramp, 0.4f + 0.6f * b);
      c = glm::mix(c, L.col[2], sstep(0.75f, 1.f, al) * 0.35f);
      for (size_t k = 0; k < storms.size(); k++) {
        const vec4& o = storms[k];
        const float sd = glm::length((p - vec3(o)) * vec3(0.7f, 1.8f, 0.7f)) / o.w;
        if (sd < 1.2f) {
          const float swirl = 0.5f + 0.5f * std::sin(sd * 14.f + std::atan2(p.y - o.y, glm::length(vec2(p.x - o.x, p.z - o.z))) * 2.f);
          c = glm::mix(c, glm::mix(L.col[3], L.col[0], 0.3f + 0.4f * swirl), (1 - sstep(0.6f, 1.2f, sd)) * (k == 0 ? 0.85f : 0.6f));
        }
      }
    } else {   // rock and dust, ice, spore, fire: its colours over noise, ridges, crater pits with bright rims
      const vec3 w(fbm(p * 1.6f + 2.f, s + 20, 3), fbm(p * 1.6f + 6.f, s + 21, 3), fbm(p * 1.6f + 9.f, s + 22, 3));
      const vec3 q = p + (w - 0.5f) * 0.5f;
      const float m = fbm(q * 2.6f + 7.f, s, 6), d = fbm(q * 9.f + 2.f, s + 5, 5), rr = ridged(q * 4.f, s + 6, 5);
      c = glm::mix(L.col[1], L.col[0], sat((m - 0.36f) / 0.22f));
      c = glm::mix(c, L.col[2], sat((d - 0.56f) / 0.14f) * (L.type == "desert" ? 0.6f : 0.75f));
      c *= 0.85f + 0.3f * rr;
      if (L.type == "desert") { const float dune = 0.5f + 0.5f * std::sin((q.x * 40.f + q.z * 25.f) + fbm(q * 6.f, s + 7) * 9.f); c *= 0.93f + 0.1f * dune * sat((m - 0.45f) / 0.2f); }
      if (L.type == "volcanic") { const float hot = fbm(q * 14.f + 4.f, s + 6), flow = ridged(q * 7.f, s + 8, 4); if (hot > 0.66f || flow > 0.8f) c = glm::mix(c, L.col[3], sat(std::max((hot - 0.66f) / 0.08f, (flow - 0.8f) / 0.1f))); }
      if (L.type == "ice") { const float cr = ridged(q * 5.f + 9.f, s + 7, 4); if (cr > 0.82f) c = glm::mix(c, L.col[3], sat((cr - 0.82f) / 0.1f) * 0.8f); }
      if (L.type == "spore") { const float pt = fbm(q * 4.f + 13.f, s + 8); if (pt > 0.6f) c = glm::mix(c, L.col[3], sat((pt - 0.6f) / 0.08f) * 0.8f); }
      for (const vec4& pq : pits) {   // a pit: its floor darker, its rim bright, rays of thrown dust round the big ones
        const float dd = glm::length(p - vec3(pq)) / pq.w;
        if (dd < 0.85f) c = glm::mix(c, (L.type == "volcanic" ? L.col[1] : L.col[3]) * 1.05f, 0.4f * (1 - dd * dd));
        else if (dd < 1.15f) c = glm::mix(c, L.col[2] * 1.1f, 0.4f * (1 - std::fabs(dd - 1.f) / 0.15f));
        else if (pq.w > 0.08f && dd < 2.4f) c = glm::mix(c, L.col[2], 0.08f * (2.4f - dd));
      }
      if (L.caps > 0 && al + (fbm(p * 5.f, s + 2) - 0.5f) * 0.12f > 1 - L.caps) c = glm::mix(vec3(0.88f, 0.89f, 0.92f), vec3(0.96f), fbm(p * 9.f, s + 3, 3));
    }
    u8* o = &P.paint[((size_t)y * PW + x) * 4];
    o[0] = (u8)std::clamp(c.x * 255.f, 0.f, 255.f); o[1] = (u8)std::clamp(c.y * 255.f, 0.f, 255.f); o[2] = (u8)std::clamp(c.z * 255.f, 0.f, 255.f); o[3] = (u8)(water * 255);
    // the cloud shell: weather swirls (bands by latitude, eddies, long streaks), thinner where the air is thin
    float cl = 0;
    if (airy && L.type != "gas") {
      vec3 pc = p; float eye = 1, spiral = 0;
      for (const vec4& cy : cyclones) {   // (wound round its centre, more the nearer: a spiral)
        const vec3 a(cy); const float r = std::acos(std::clamp(glm::dot(p, a), -1.f, 1.f));
        if (r >= cy.w) continue;
        const float k = 1.f - r / cy.w, turn = (a.y > 0 ? 1.f : -1.f) * 5.5f * k * k;
        const float c = std::cos(turn), sn = std::sin(turn);
        pc = pc * c + glm::cross(a, pc) * sn + a * glm::dot(a, pc) * (1 - c);
        eye = std::min(eye, sstep(0.04f, 0.1f, r / cy.w * 0.6f + 0.02f));
        spiral = std::max(spiral, k);
      }
      const vec3 w(fbm(pc * 2.f + 31.f, s + 40, 4), fbm(pc * 2.f + 37.f, s + 41, 4), fbm(pc * 2.f + 43.f, s + 42, 4));
      const vec3 q = pc + (w - 0.5f) * 0.9f * (1.f - spiral * 0.6f);
      const float belt = 0.5f + 0.25f * std::cos(lat * 6.f) + 0.15f * std::cos(lat * 2.f);   // (wet belts and dry ones by latitude)
      const float n = fbm(q * vec3(3.f, 5.f, 3.f) + 21.f, s + 43, 7), streak = fbm(vec3(q.x * 2.f, q.y * 14.f, q.z * 2.f), s + 44, 5);
      const float cover = std::max(L.clouds, 0.15f);
      cl = sstep(0.62f - 0.22f * cover, 0.78f - 0.1f * cover, n * 0.75f + streak * 0.3f + (belt - 0.5f) * 0.25f + spiral * 0.18f);
      cl *= (0.75f + 0.25f * fbm(q * 14.f, s + 45, 3)) * eye;
    }
    u8* k = &P.clouds[((size_t)y * PW + x) * 4];
    k[0] = k[1] = k[2] = (u8)(sat(cl) * 255); k[3] = 255;
  }
  return P;
}

struct Tex { GLuint paint = 0, clouds = 0; };
std::map<std::pair<const BodyLook*, u32>, Tex> g_tex;
std::map<std::pair<const BodyLook*, u32>, std::future<Painted>> g_jobs;   // (pictures being painted)

GLuint upload(const std::vector<u8>& px) {
  GLuint t = 0;
  glGenTextures(1, &t);
  glBindTexture(GL_TEXTURE_2D, t);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, PW, PH, 0, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
  glGenerateMipmap(GL_TEXTURE_2D);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  return t;
}

const Tex* bodyTex(const BodyLook* L) {
  if (!L) return nullptr;
  const auto key = std::make_pair(L, L->seed);
  if (auto it = g_tex.find(key); it != g_tex.end()) return &it->second;
  // painted off the render thread (a few hundred milliseconds each): until it's done the body isn't drawn
  auto job = g_jobs.find(key);
  if (job == g_jobs.end()) { BodyLook copy = *L; g_jobs.emplace(key, std::async(std::launch::async, [copy] { return paint(copy); })); return nullptr; }
  if (job->second.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return nullptr;
  const Painted P = job->second.get();
  g_jobs.erase(job);
  Tex t; t.paint = upload(P.paint); t.clouds = upload(P.clouds);
  glBindTexture(GL_TEXTURE_2D, 0);
  return &(g_tex[key] = t);
}

// the shell round a globe (y its axis), drawn a little bigger than the circle it must cover
void buildGlobe(std::vector<float>& v) {
  auto P = [](int r, int s) {
    const float la = 3.14159265f * (0.5f - (float)r / ROWS), lo = 6.2831853f * s / SEGS;
    return vec3(std::cos(la) * std::cos(lo), std::sin(la), std::cos(la) * std::sin(lo)) / std::cos(3.14159265f / ROWS);
  };
  auto tri = [&](vec3 a, vec3 b, vec3 c) {
    vec3 n = glm::normalize(glm::cross(b - a, c - a));
    if (glm::dot(n, a + b + c) < 0) { std::swap(b, c); n = -n; }   // (outward, counter-clockwise from outside)
    for (const vec3& q : {a, b, c}) { v.insert(v.end(), {q.x, q.y, q.z, n.x, n.y, n.z}); }
  };
  for (int r = 0; r < ROWS; r++) for (int s = 0; s < SEGS; s++) {
    const vec3 a = P(r, s), b = P(r, s + 1), c = P(r + 1, s), d = P(r + 1, s + 1);
    if (r > 0) tri(a, b, d);
    if (r < ROWS - 1) tri(a, d, c);
  }
}
void buildRing(std::vector<float>& v) {
  for (int s = 0; s < RING_SEGS; s++) {
    const float a0 = 6.2831853f * s / RING_SEGS, a1 = 6.2831853f * (s + 1) / RING_SEGS, R0 = 1.f, R1 = 2.75f / std::cos(3.14159265f / RING_SEGS);
    const vec3 p0(R0 * std::cos(a0), 0, R0 * std::sin(a0)), p1(R1 * std::cos(a0), 0, R1 * std::sin(a0));
    const vec3 p2(R0 * std::cos(a1), 0, R0 * std::sin(a1)), p3(R1 * std::cos(a1), 0, R1 * std::sin(a1));
    for (const vec3& q : {p0, p1, p3, p0, p3, p2}) v.insert(v.end(), {q.x, q.y, q.z, 0.f, 1.f, 0.f});
  }
}

// the galaxy's stars round a system (gen/galaxy.h): each a soft point where the galaxy has it, its class's colour, brighter
// and bigger the nearer it is; made once per system (a few thousand points, one draw)
struct GalaxyPoints {
  std::string key; Mesh mesh; bool on = false; Shader shader; bool failed = false;
  void build(const SystemModel& S, i32 seed) {
    key = S.key + "#" + std::to_string(seed); on = false;
    const auto stars = galaxyStarsNear(seed, S.galPos, 450.0);
    const json& classes = galaxyData().value("classes", json::object());
    std::vector<float> v; std::vector<u32> idx;
    const float C[6][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, -1}, {1, 1}, {-1, 1}};
    for (const GalaxyStar& g : stars) {
      const double d = glm::distance(g.pos, S.galPos);
      if (d < 1.0) continue;   // (this system's own)
      const vec3 dir = vec3(glm::normalize(S.galToSys * ((g.pos - S.galPos) / d)));
      const json& cl = classes.value(g.cls, json::object());
      vec3 tint(1);
      if (const std::string t = cl.value("tint", std::string()); t.size() == 7 && t[0] == '#') { const u32 h = (u32)std::stoul(t.substr(1), nullptr, 16); tint = vec3((h >> 16 & 255) / 255.f, (h >> 8 & 255) / 255.f, (h & 255) / 255.f); }
      const vec3 col = glm::mix(tint, vec3(1), 0.55f);
      const float sizeK = std::clamp(g.size / 4.f, 0.25f, 1.5f);
      const float b = std::clamp(1.9f * std::pow(40.f / (float)d, 1.1f) * (0.6f + 0.4f * sizeK), 0.09f, 2.4f);
      const float px = 1.5f + 2.4f * std::min(b, 1.6f) + (g.centre ? 3.f : 0.f);
      for (auto& c : C) { v.insert(v.end(), {dir.x, dir.y, dir.z, c[0], c[1], col.x * b, col.y * b, col.z * b, px}); idx.push_back((u32)idx.size()); }
    }
    if (idx.empty()) return;
    mesh.setup(36, {{0, 3, GL_FLOAT, GL_FALSE, false, 0}, {1, 2, GL_FLOAT, GL_FALSE, false, 12}, {2, 4, GL_FLOAT, GL_FALSE, false, 20}});
    mesh.upload(v.data(), v.size() * 4, idx.data(), idx.size());
    on = true;
  }
  void draw(const FrameCtx& f, const SkyEnv& e) {
    if (!e.spaceSys || !e.galaxySeed || e.stars <= 0.01f || e.underwater || failed) return;
    const std::string want = e.spaceSys->key + "#" + std::to_string(e.galaxySeed);
    if (want != key) build(*e.spaceSys, e.galaxySeed);
    if (!on) return;
    if (!shader.ok() && !shader.load("sky_stars.glsl", "sky_stars.glsl")) { failed = true; return; }
    GLint vp[4]; glGetIntegerv(GL_VIEWPORT, vp);
    glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glDepthMask(GL_FALSE); glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE);
    shader.use();
    shader.set("uViewProj", f.cam.proj * mat4(mat3(f.cam.view)));
    const mat3 toSky = glm::transpose(e.starRot);
    glUniformMatrix3fv(shader.loc("uToSky"), 1, GL_FALSE, &toSky[0][0]);
    shader.set("uPx", vec2(2.f / std::max(1, vp[2]), 2.f / std::max(1, vp[3])));
    shader.set("uBelow", e.space && glm::length(e.globeDir) > 1e-4f ? vec4(glm::normalize(e.globeDir), e.globeDist) : vec4(0));   // (none behind the world below)
    shader.set("uK", std::min(1.f, e.stars) * (e.space || e.spaceGrad ? 1.4f : 1.3f) * (1.f - std::clamp(e.mist, 0.f, 1.f)));
    mesh.draw();
  }
};
GalaxyPoints& galaxyPoints() { static GalaxyPoints P; return P; }

class SkyBodiesLayer : public RenderLayer {
public:
  const char* name() const override { return "sky_bodies"; }
  int order() const override { return -100; }
  void drawOpaque(GameSession& s, const FrameCtx& f) override { (void)s; drawGlobes(f); }
  void drawGlobes(const FrameCtx& f) {
    const SkyEnv& e = skyOf(f);
    {   // the galaxy's stars first (behind every body)
      GLboolean cull0 = glIsEnabled(GL_CULL_FACE), blend0 = glIsEnabled(GL_BLEND);
      galaxyPoints().draw(f, e);
      glDepthMask(GL_TRUE); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
      if (!blend0) glDisable(GL_BLEND);
      if (cull0) glEnable(GL_CULL_FACE);
    }
    if (e.globes.empty() || e.underwater || e.bodyVis < 0.01f) return;
    if (!ready && !init()) return;
    GLboolean cull = glIsEnabled(GL_CULL_FACE), blend = glIsEnabled(GL_BLEND);
    glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glDepthMask(GL_FALSE); glEnable(GL_BLEND);
    shader.use();
    f.apply(shader);
    shader.set("uViewProj", f.cam.proj * mat4(mat3(f.cam.view)));
    shader.set("uPaint", 15); shader.set("uClouds", 11); shader.set("uNoise", 12);
    glActiveTexture(GL_TEXTURE0 + 12); glBindTexture(GL_TEXTURE_2D, spaceNoiseTexture());
    shader.set("uLightCol", e.sysLight); shader.set("uNight", e.sysLight * 0.05f);
    // in space (aboard in orbit, the waystation, free flight; the title screen's ship) no air lies between you and a body:
    // each is whole and solid, nothing of the sky behind showing through it (the owner, 2026-12-03: see-through planets).
    // A land's day light, air and weather only wash and fade them seen from that land's ground
    const bool vac = e.space;
    const float dayAir = vac ? 0.f : e.bodyDay, thick = vac ? 0.f : e.bodyThick, vis = vac ? 1.f : std::clamp(e.bodyVis, 0.f, 1.f);
    shader.set("uDayAir", dayAir); shader.set("uThick", thick); shader.set("uHaze", vac ? vec3(0) : e.bodyHaze);
    shader.set("uBelow", e.space ? vec4(glm::normalize(e.globeDir), e.globeDist) : vec4(0));
    const float pix = 2.f / std::max(1.f, f.cam.proj[1][1] * (float)std::max(1, viewportH()));   // (radians a pixel)
    const double clock = std::fmod(f.time, 100000.0);
    for (const SkyGlobe& g : e.globes) {
      if (!g.look) continue;
      const BodyLook& L = *g.look;
      const Tex* T = bodyTex(&L);
      if (!T) continue;   // (its picture is still being painted)
      // its frame: the axis up, its centre out along its way; a radius making it angRadius across from the eye
      const vec3 up = glm::normalize(g.pole);
      vec3 x = glm::cross(up, g.dir); if (glm::length(x) < 1e-4f) x = glm::cross(up, vec3(1, 0, 0)); x = glm::normalize(x);
      const vec3 z = glm::cross(x, up);
      const mat3 B(x, up, z), Bt = glm::transpose(B);
      const float R = SKY_D * std::sin(std::min(g.angRadius, g.ground ? 1.54f : 1.2f));   // (the ground: nearly half the sky)
      const vec3 C = g.dir * SKY_D;
      const vec3 camL = Bt * (-C) / R;
      const float shell = L.hasAir() ? (1.035f + L.airThick * 0.07f) * 1.03f : 1.01f;
      shader.set("uCenter", C); glUniformMatrix3fv(shader.loc("uBasis"), 1, GL_FALSE, &B[0][0]); shader.set("uScale", R);
      shader.set("uShell", shell);
      shader.set("uSpin", g.spin);
      shader.set("uCloudSpin", g.spin * 1.04f + (float)std::fmod(clock * 0.004, 6.2831853));
      shader.set("uFlow", L.type == "gas" ? (float)std::fmod(clock * 0.006, 628.0) : 0.f);
      shader.set("uGas", L.type == "gas" ? 1 : 0);
      shader.set("uCover", L.hasAir() && L.type != "gas" ? std::max(L.clouds, 0.15f) * 1.6f : 0.f);
      shader.set("uLightL", Bt * g.light); shader.set("uCamL", camL);
      shader.set("uAirCol", L.air); shader.set("uAirThick", L.airThick);
      shader.set("uRing", L.rings ? vec4(L.ringIn, L.ringOut, L.ringAlpha, 1) : vec4(0));
      shader.set("uRingA", L.ringCol[0]); shader.set("uRingB", L.ringCol[1]);
      shader.set("uFade", g.ground ? 1.f : vis);   // (behind rain cloud, mist, a storm: faded out; the ground never; in space never)
      shader.set("uSolid", g.ground ? 1 : 0);
      shader.set("uFogCol", e.fog);
      shader.set("uDayAir", dayAir); shader.set("uThick", thick);
      // the picture's level: about a texel a pixel across its face
      const float rpx = g.angRadius / std::max(pix, 1e-6f);
      shader.set("uLod", std::max(0.f, std::log2((float)PW / std::max(1.f, 4.f * rpx))));
      glActiveTexture(GL_TEXTURE0 + 11); glBindTexture(GL_TEXTURE_2D, T->clouds);
      glActiveTexture(GL_TEXTURE0 + 15); glBindTexture(GL_TEXTURE_2D, T->paint);
      // the shell's outside faces, or (the eye inside it, near enough to touch its air) its inside ones
      glEnable(GL_CULL_FACE); glCullFace(glm::length(camL) > shell * 1.02f ? GL_BACK : GL_FRONT);
      glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
      shader.set("uMode", 0); globe.draw();
      if (L.rings) {
        glDisable(GL_CULL_FACE); glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        shader.set("uShell", 1.f);
        shader.set("uMode", 2); ring.draw();
      }
    }
    glActiveTexture(GL_TEXTURE0);
    glCullFace(GL_BACK);
    glDepthMask(GL_TRUE); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    if (!blend) glDisable(GL_BLEND);
    if (cull) glEnable(GL_CULL_FACE); else glDisable(GL_CULL_FACE);
  }
private:
  bool ready = false, failed = false;
  Shader shader;
  Mesh globe, ring;
  static int viewportH() { GLint vp[4]; glGetIntegerv(GL_VIEWPORT, vp); return vp[3]; }
  bool init() {
    if (failed) return false;
    if (!shader.load("sky_body.glsl", "sky_body.glsl")) { failed = true; return false; }
    std::vector<float> g, r; buildGlobe(g); buildRing(r);
    const std::vector<VertexAttrib> at = {{0, 3, GL_FLOAT, GL_FALSE, false, 0}, {1, 3, GL_FLOAT, GL_FALSE, false, 12}};
    std::vector<u32> gi(g.size() / 6), ri(r.size() / 6);
    for (u32 i = 0; i < gi.size(); i++) gi[i] = i;
    for (u32 i = 0; i < ri.size(); i++) ri[i] = i;
    globe.setup(24, at); globe.upload(g.data(), g.size() * 4, gi.data(), gi.size());
    ring.setup(24, at); ring.upload(r.data(), r.size() * 4, ri.data(), ri.size());
    ready = true;
    return true;
  }
};

}  // namespace

GLuint skyBodyTexture(const BodyLook* L) { const Tex* t = bodyTex(L); return t ? t->paint : 0; }
GLuint skyBodyClouds(const BodyLook* L) { const Tex* t = bodyTex(L); return t ? t->clouds : 0; }

void drawSkyGlobes(const FrameCtx& f) { static SkyBodiesLayer L; L.drawGlobes(f); }   // (the title screen's view: render/menu_scene.cpp)

void registerSkyBodiesLayer() { registerRenderLayer([](GameSession&) { return std::make_shared<SkyBodiesLayer>(); }); }

} // namespace dq
