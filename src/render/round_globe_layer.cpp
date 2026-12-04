// render/round_globe_layer.cpp — a round planet (world/cube_sphere.h) seen from space: the planet itself, not a painted
// picture. Its six faces gridded and each point's ground read from the world's own land (its height, its sea, its
// climate: green and gold land, snow on the peaks and the poles, shallows and deep sea), on a thread of its own, once.
// Drawn where the planet really is from the ship (sim/ship_fly.h shipRoundPlanetFrame: its own space into the ship's),
// at its real size, behind everything (the sky's way: scaled in toward the eye, the camera's turn only), lit by the sun.
// The land under the ship from orbit is the land the ship comes down onto (sim/ship_flight.h spaceToAirRound).
#include "client/session.h"
#include "render/frame.h"
#include "render/gl.h"
#include "sim/ship_fly.h"
#include "sim/level.h"
#include "gen/generator.h"
#include "gen/structures.h"
#include "world/cube_sphere.h"
#include "world/world.h"
#include "world/dims.h"
#include <future>
#include <memory>
#include <cmath>

namespace dq {

namespace {

constexpr int GN = 144;   // a face's grid (points per side)

struct GlobeVert { float x, y, z; u32 rgba; };
struct GlobeMesh { std::vector<GlobeVert> v; std::vector<u32> idx; };

vec3 mixc(vec3 a, vec3 b, float t) { return a + (b - a) * std::clamp(t, 0.f, 1.f); }
u32 pack(vec3 c) { c = glm::clamp(c, vec3(0), vec3(1)); return (u32)(c.r * 255) | ((u32)(c.g * 255) << 8) | ((u32)(c.b * 255) << 16) | 0xFF000000u; }

// the planet's ground on its grid: every face's points, their height over the sea and their colour
GlobeMesh buildGlobe(const CubeSphere S, const TerrainQuery* tq, const DimGenerator* g) {
  GlobeMesh M;
  M.v.reserve((size_t)6 * GN * GN);
  for (int f = 0; f < 6; f++) for (int b = 0; b < GN; b++) for (int a = 0; a < GN; a++) {
    const double fa = a / (double)(GN - 1), fb = b / (double)(GN - 1);
    const glm::dvec3 d = CubeSphere::dirOf(f, fa * 2 - 1, fb * 2 - 1);
    const int i = std::clamp((int)(fa * S.side()), 0, S.side() - 1), j = std::clamp((int)(fb * S.side()), 0, S.side() - 1);
    int y = SEA_LEVEL; double temp = 0.5, humid = 0.5;
    if (tq) { const TerrainColumn c = tq->terrainColumn(CubeSphere::faceX0(f) + i, j); y = c.y; temp = c.temp; humid = c.humid; }
    else if (g) { ColumnSample cs; g->sample(CubeSphere::faceX0(f) + i, j, cs); y = cs.height; }
    const double h = y - SEA_LEVEL;
    vec3 col;
    if (h < 0) col = mixc(vec3(0.16f, 0.42f, 0.62f), vec3(0.04f, 0.14f, 0.34f), (float)(-h / 30.0));   // shallows to the deep
    else {
      const float t = (float)std::clamp(temp, -1.0, 1.0), w = (float)std::clamp(humid, -1.0, 1.0);
      col = t > 0.45f && w < -0.1f ? vec3(0.78f, 0.7f, 0.46f)               // the deserts
          : t < -0.35f ? vec3(0.86f, 0.9f, 0.94f)                            // the snows
          : mixc(vec3(0.42f, 0.56f, 0.24f), vec3(0.18f, 0.38f, 0.16f), (w + 1) * 0.5f);   // grass to forest
      if (h < 2) col = vec3(0.8f, 0.76f, 0.56f);                             // the beaches
      col = mixc(col, vec3(0.52f, 0.5f, 0.48f), (float)((h - 40) / 40.0));   // bare rock high up
      col = mixc(col, vec3(0.95f, 0.96f, 0.98f), (float)((h - 85) / 20.0));  // snow on the peaks
    }
    const double r = S.radius + std::max(0.0, h);   // (the land as tall as it is: seen from orbit a planet's hills are small)
    const glm::dvec3 p = d * r;
    M.v.push_back({(float)p.x, (float)p.y, (float)p.z, pack(col)});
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
  void update(GameSession& s, double) override {   // (built ahead: a few seconds on a thread, before the ship ever leaves)
    if (s.level && s.level->world(REALM_MAIN).sphere.chunks > 0) ensureMesh(s, s.level->world(REALM_MAIN).sphere);
  }
  void drawOpaque(GameSession& s, const FrameCtx& f) override {
    glm::dmat3 T; glm::dvec3 off; const CubeSphere* S = nullptr;
    if (!s.level || !shipRoundPlanetFrame(*s.level, nowSeconds(), T, off, S) || !S) return;
    if (!ensureMesh(s, *S)) return;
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
    GLboolean cull = glIsEnabled(GL_CULL_FACE), blend = glIsEnabled(GL_BLEND);
    glEnable(GL_CULL_FACE); glCullFace(GL_BACK); glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glDepthMask(GL_TRUE);
    glBindVertexArray(vao);
    glDrawElements(GL_TRIANGLES, (GLsizei)nIdx, GL_UNSIGNED_INT, nullptr);
    glBindVertexArray(0);
    glDepthMask(GL_TRUE);
    if (!cull) glDisable(GL_CULL_FACE);
    if (blend) glEnable(GL_BLEND);
  }

private:
  bool ensureMesh(GameSession& s, const CubeSphere& S) {
    if (vao && builtFor == S.radius) return true;
    if (!job.valid()) {
      const DimGenerator* g = s.level->gen ? s.level->gen->forDim(DIM_OVERWORLD) : nullptr;
      const TerrainQuery* tq = g ? g->terrain() : nullptr;
      const CubeSphere SS = S;
      job = std::async(std::launch::async, [SS, tq, g] { return buildGlobe(SS, tq, g); });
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
    nIdx = m.idx.size(); builtFor = S.radius;
    DQ_LOG("round planet: its globe seen from space built (%zu points)", m.v.size());
    return true;
  }
  std::future<GlobeMesh> job;
  GLuint vao = 0, vbo = 0, ibo = 0; size_t nIdx = 0; double builtFor = -1;
  std::unique_ptr<Shader> prog; bool failed = false;
};

}  // namespace

void registerRoundGlobeLayer() { registerRenderLayer([](GameSession&) { return std::make_shared<RoundGlobeLayer>(); }); }

}  // namespace dq
