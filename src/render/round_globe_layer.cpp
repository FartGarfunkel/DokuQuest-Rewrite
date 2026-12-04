// render/round_globe_layer.cpp — a round planet (world/cube_sphere.h) seen from space: the planet itself, not a painted
// picture. Its six faces gridded and each point's ground read from the world's own land (its height, its sea, its
// climate: green and gold land, snow on the peaks and the poles, shallows and deep sea), on a thread of its own, once.
// Drawn where the planet really is from the ship (sim/ship_fly.h shipRoundPlanetFrame: its own space into the ship's),
// at its real size, behind everything (the sky's way: scaled in toward the eye, the camera's turn only), lit by the sun.
// The land under the ship from orbit is the land the ship comes down onto (sim/ship_flight.h spaceToAirRound).
#include "client/session.h"
#include "render/frame.h"
#include "render/gl.h"
#include "render/planet_bend.h"
#include "render/distant.h"
#include "render/mesher.h"
#include "client/app.h"
#include "core/registry.h"
#include "sim/ship_fly.h"
#include "sim/level.h"
#include "gen/generator.h"
#include "gen/structures.h"
#include "world/cube_sphere.h"
#include "world/world.h"
#include "world/dims.h"
#include "common/fs.h"
#include <cstring>
#include <future>
#include <memory>
#include <cmath>

namespace dq {

namespace {

constexpr int GN = 96;   // a face's grid (points per side)

struct GlobeVert { float x, y, z; u32 rgba; };
struct GlobeMesh { std::vector<GlobeVert> v; std::vector<u32> idx; };

vec3 mixc(vec3 a, vec3 b, float t) { return a + (b - a) * std::clamp(t, 0.f, 1.f); }
u32 pack(vec3 c) { c = glm::clamp(c, vec3(0), vec3(1)); return (u32)(c.r * 255) | ((u32)(c.g * 255) << 8) | ((u32)(c.b * 255) << 16) | 0xFF000000u; }

// the planet's ground on its grid: every face's points, their height over the sea and the colour of what's on top there
// (the land's own blocks as the far land paints them: their average colour, the grass and the leaves in the climate's tint,
// the sea deepening with its depth)
vec3 rgbOf(u32 c) { return vec3((c & 255) / 255.f, ((c >> 8) & 255) / 255.f, ((c >> 16) & 255) / 255.f); }
void buildFace(const CubeSphere& S, const DimGenerator* g, const lod::ColorTable* ct, int f, GlobeVert* out) {
  for (int b = 0; b < GN; b++) for (int a = 0; a < GN; a++) {
    const double fa = a / (double)(GN - 1), fb = b / (double)(GN - 1);
    const glm::dvec3 d = CubeSphere::dirOf(f, fa * 2 - 1, fb * 2 - 1);
    const int i = std::clamp((int)(fa * S.side()), 0, S.side() - 1), j = std::clamp((int)(fb * S.side()), 0, S.side() - 1);
    // (the land's plan, not its whole column: a few seconds for the planet where the full sample took forty)
    ColumnSample cs;
    if (const TerrainQuery* tq = g ? g->terrain() : nullptr) {
      const TerrainColumn tc = tq->terrainColumn(CubeSphere::faceX0(f) + i, j);
      cs.height = (i16)tc.y; cs.water = (i16)tc.water;
      cs.temp = (u8)std::clamp((int)std::lround(tc.temp * 127 + 128), 0, 255); cs.humid = (u8)std::clamp((int)std::lround(tc.humid * 127 + 128), 0, 255);
      const Registry& R = reg();
      static const BlockId grass = R.blockId("grass"), sand = R.blockId("sand"), snow = R.blockId("snow_block"), stone = R.blockId("stone"), water = R.blockId("water");
      const int h = tc.y - SEA_LEVEL;
      cs.top = h <= 0 && tc.water < 0 ? sand : tc.temp < -0.5 || h > 110 ? snow : h > 75 ? stone : tc.temp > 0.65 && tc.humid < -0.35 ? sand : grass;
      if (tc.water >= 0) { cs.fluid = water; if (tc.y >= tc.water - 1) cs.top = sand; }
    } else if (g) g->sample(CubeSphere::faceX0(f) + i, j, cs);
    if (cs.height < 0) cs.height = 0;
    const int land = cs.height;
    vec3 col(0.5f);
    auto blockCol = [&](BlockId id, bool top) {
      if (!ct || id >= (BlockId)ct->top.size()) return vec3(0.5f);
      vec3 c = rgbOf(top ? ct->top[id] : ct->side[id]);
      const u8 t = ct->tint[id];
      if (t == 1 || t == 2) c *= cs.tint != 0xFFFFFFFF ? rgbOf(cs.tint) : rgbOf(climateTint(t == 2 ? "foliage" : "grass", cs.temp, cs.humid));
      return c;
    };
    if (cs.tree && cs.leaves) col = blockCol(cs.leaves, true) * 0.85f;
    else col = blockCol(cs.top ? cs.top : (ct ? ct->dirt : (BlockId)0), true);
    double top = land;
    if (cs.water >= 0 && cs.water > land) {   // a sea over it: its colour, darker the deeper
      const bool lava = ct && cs.fluid == ct->lava;
      const vec3 wc = lava ? vec3(1.0f, 0.42f, 0.08f) : rgbOf(climateTint("water", cs.temp, cs.humid)) * 0.75f;
      col = lava ? wc : glm::mix(wc, wc * 0.35f, std::clamp((cs.water - land) / 30.f, 0.f, 1.f));
      top = cs.water;
    }
    const double r = S.radius + (top - (S.datumY - dimBase(DIM_OVERWORLD)));
    const glm::dvec3 p = d * r;
    out[b * GN + a] = {(float)p.x, (float)p.y, (float)p.z, pack(col)};
  }
}
GlobeMesh buildGlobe(const CubeSphere S, const DimGenerator* g, std::shared_ptr<lod::ColorTable> ct) {
  GlobeMesh M;
  M.v.resize((size_t)6 * GN * GN);
  std::vector<std::future<void>> parts;   // (a face each, side by side: the generator's sampling is the cost)
  for (int f = 0; f < 6; f++) parts.push_back(std::async(std::launch::async, [&, f] { buildFace(S, g, ct.get(), f, M.v.data() + (size_t)f * GN * GN); }));
  for (auto& p : parts) p.get();
  // smoothed: each point's height and colour the mean of the 3x3 round it (one sample a point ~40 blocks apart read as
  // spikes and blotches from orbit), the relief eased to 0.6 over the sea (a land's peaks seen from a thousand up)
  {
    const double seaR = S.radius + (SEA_LEVEL - (S.datumY - dimBase(DIM_OVERWORLD)));
    std::vector<GlobeVert> out = M.v;
    for (int f = 0; f < 6; f++) for (int b = 0; b < GN; b++) for (int a = 0; a < GN; a++) {
      double rs = 0; vec3 cs(0); int n = 0;
      for (int db = -1; db <= 1; db++) for (int da = -1; da <= 1; da++) {
        const GlobeVert& q = M.v[(size_t)f * GN * GN + std::clamp(b + db, 0, GN - 1) * GN + std::clamp(a + da, 0, GN - 1)];
        rs += glm::length(glm::dvec3(q.x, q.y, q.z)); cs += rgbOf(q.rgba); n++;
      }
      GlobeVert& o = out[(size_t)f * GN * GN + b * GN + a];
      const glm::dvec3 d = glm::normalize(glm::dvec3(o.x, o.y, o.z));
      const double r = seaR + std::max(0.0, rs / n - seaR) * 0.6;
      o.x = (float)(d.x * r); o.y = (float)(d.y * r); o.z = (float)(d.z * r); o.rgba = pack(cs / (float)n);
    }
    M.v.swap(out);
  }
  for (int f = 0; f < 6; f++) for (int b = 0; b + 1 < GN; b++) for (int a = 0; a + 1 < GN; a++) {
    const u32 o = (u32)(f * GN * GN), i00 = o + b * GN + a, i10 = i00 + 1, i01 = i00 + GN, i11 = i01 + 1;
    // (wound so the outside faces out: U x V = N for every face)
    M.idx.insert(M.idx.end(), {i00, i01, i10, i10, i01, i11});
  }
  return M;
}

class RoundGlobeLayer : public RenderLayer {
public:
  const char* name() const override { return "round_globe"; }
  int order() const override { return -90; }   // (after the sky's far bodies: in front of them)
  void update(GameSession& s, double) override {   // (the home world's built ahead: a few seconds on a thread, before the ship ever leaves)
    if (builtFor == -999 && !job.valid() && s.level && s.level->world(REALM_MAIN).sphere.chunks > 0) ensureMesh(s, REALM_MAIN, s.level->world(REALM_MAIN).sphere);
  }
  void drawOpaque(GameSession& s, const FrameCtx& f) override {
    glm::dmat3 T; glm::dvec3 off; const CubeSphere* S = nullptr;
    int realm = -1;
    if (!s.level) return;
    bool fromShip = f.cam.realm != REALM_MAIN && shipRoundPlanetFrame(*s.level, nowSeconds(), T, off, S, &realm) && S;
    if (!fromShip) {   // (high over a round planet, anyway you got there: its whole globe under you, past the land drawn)
      if (!s.player || f.cam.realm != REALM_MAIN) return;
      const CubeSphere& HS = s.level->world(REALM_MAIN).sphere;
      if (HS.chunks <= 0) return;
      const double alt = f.cam.pos.y - HS.datumY;
      if (alt < 150) return;
      S = &HS; realm = REALM_MAIN;
      const PlanetView V = planetView(f);   // (render/planet_bend.h: the sphere's space to the camera's cells)
      T = V.invJ;
      off = V.invJ * (-V.C) + glm::dvec3(f.cam.origin);   // (the planet's centre, in world terms so the code below works the same)
    }
    if (!ensureMesh(s, realm, *S)) return;
    if (!prog && !failed) {
      prog = std::make_unique<Shader>();
      if (!prog->load("round_globe.glsl", "round_globe.glsl")) { prog.reset(); failed = true; DQ_WARN("round planet: its globe's shader failed"); }
    }
    if (!prog) return;
    // its space -> the eye's, scaled in toward the eye (the sky's way: it's far past the far plane) keeping its size
    const glm::dvec3 c = off - f.cam.pos;
    const double dist = glm::length(c);
    if (dist < S->radius * 1.002) return;   // (inside it: the land itself is drawn)
    const double k = 400.0 / dist;
    glm::dmat4 M(1);
    for (int a = 0; a < 3; a++) M[a] = glm::dvec4(T[a] * k, 0);
    M[3] = glm::dvec4(c * k, 1);
    prog->use();
    prog->set("uViewProj", f.cam.proj * mat4(mat3(f.cam.view)));
    prog->set("uModel", mat4(M));
    prog->set("uCentre", vec3(c * k));
    prog->set("uSun", f.sunDir);
    prog->set("uRad", (float)S->radius);
    GLboolean cull = glIsEnabled(GL_CULL_FACE), blend = glIsEnabled(GL_BLEND);
    glEnable(GL_CULL_FACE); glCullFace(GL_BACK); glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glDepthMask(GL_TRUE);
    glBindVertexArray(vao);
    prog->set("uShell", 0.f);
    glDrawElements(GL_TRIANGLES, (GLsizei)nIdx, GL_UNSIGNED_INT, nullptr);
    {   // its air: a shell a little out from the ground, glowing at the rim where you look through the most of it, lit on
      // the day side (the open-space reference's blue ring round a world with air)
      glm::dmat4 MA = M; const double sk = 1.0 + std::max(0.02, 120.0 / S->radius);
      for (int a = 0; a < 3; a++) MA[a] = M[a] * sk;
      MA[3] = M[3];
      prog->set("uModel", mat4(MA)); prog->set("uShell", 1.f);
      glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE); glDepthMask(GL_FALSE);
      glCullFace(GL_FRONT);   // (its far inside: the glow behind the limb as well as over the ground)
      glDrawElements(GL_TRIANGLES, (GLsizei)nIdx, GL_UNSIGNED_INT, nullptr);
      glCullFace(GL_BACK); glDisable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    }
    glBindVertexArray(0);
    glDepthMask(GL_TRUE);
    if (!cull) glDisable(GL_CULL_FACE);
    if (blend) glEnable(GL_BLEND);
  }

private:
  bool ensureMesh(GameSession& s, int realm, const CubeSphere& S) {
    if (vao && builtFor == realm) return true;
    if (job.valid() && jobFor != realm) return false;   // (another world's still being built)
    if (!job.valid()) {
      const World& w = s.level->world(realm);
      const DimGenerator* g = w.gen ? w.gen->forDim(DIM_OVERWORLD) : nullptr;
      jobFor = realm; jobAt = nowSeconds();
      if (!colours) colours = lod::makeColorTable(s.app.tiles);
      const CubeSphere SS = S; auto ct = colours;
      // (kept in the save once made: the planet's land never changes its plan)
      const fs::path cache = s.level->folder / ("globe2_" + std::to_string(realm) + "_" + std::to_string((int)S.radius) + ".bin");
      job = std::async(std::launch::async, [SS, g, ct, cache] {
        GlobeMesh m;
        const auto raw = readFile(cache);
        if (raw && raw->size() == (size_t)6 * GN * GN * sizeof(GlobeVert)) {
          m.v.resize((size_t)6 * GN * GN); std::memcpy(m.v.data(), raw->data(), raw->size());
          for (int f = 0; f < 6; f++) for (int b = 0; b + 1 < GN; b++) for (int a = 0; a + 1 < GN; a++) {
            const u32 o = (u32)(f * GN * GN), i00 = o + b * GN + a, i10 = i00 + 1, i01 = i00 + GN, i11 = i01 + 1;
            m.idx.insert(m.idx.end(), {i00, i01, i10, i10, i01, i11});
          }
          return m;
        }
        m = buildGlobe(SS, g, ct);
        writeFileAtomic(cache, m.v.data(), m.v.size() * sizeof(GlobeVert));
        return m;
      });
      return false;
    }
    if (job.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return false;
    const GlobeMesh m = job.get();
    if (!vao) { glGenVertexArrays(1, &vao); glGenBuffers(1, &vbo); glGenBuffers(1, &ibo); }
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(m.v.size() * sizeof(GlobeVert)), m.v.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(GlobeVert), (void*)0);
    glEnableVertexAttribArray(1); glVertexAttribPointer(1, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(GlobeVert), (void*)12);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ibo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)(m.idx.size() * 4), m.idx.data(), GL_STATIC_DRAW);
    glBindVertexArray(0);
    nIdx = m.idx.size(); builtFor = jobFor;
    DQ_LOG("round planet: its globe seen from space built (%zu points, %.1f s)", m.v.size(), nowSeconds() - jobAt);
    return true;
  }
  std::future<GlobeMesh> job;
  GLuint vao = 0, vbo = 0, ibo = 0; size_t nIdx = 0; int builtFor = -999, jobFor = -999; double jobAt = 0;
  std::unique_ptr<Shader> prog; bool failed = false;
  std::shared_ptr<lod::ColorTable> colours;
};

}  // namespace

void registerRoundGlobeLayer() { registerRenderLayer([](GameSession&) { return std::make_shared<RoundGlobeLayer>(); }); }

}  // namespace dq
