// render/travel_fx_layer.cpp — see travel_fx.h. The timings are the reference's, in our own words:
//   the drive's trip   the spool-up (the trip's first 3 s): a rising shake, the stars starting to draw out ahead; the kick
//                      into the cruise: a flash of 0.9 fading over 0.9 s and the view widening; the cruise: streaks
//                      streaming past while the world ahead grows (render/sky.cpp moves the eye there for real); the last
//                      3 s the streaks slow and fade as the ship turns into its orbit; the arrival a soft flash
//   the jump           the coil's charge: a harder rising shake, streaks; the jump in: a flash, the tunnel opening over
//                      0.3 s (eased in and out), the view widening; the tunnel for the whole jump, a deep shudder under it;
//                      the drop out at the arrival: a flash of 0.98 s, the tunnel gone, and 3 s of slowdown: the streaks
//                      racing then slowing to nothing in the new system's light, the view easing back over 4 s
// With screen shake turned off in the options (reduce motion) there is no shake and no widening, and the flashes are softer.
#include "gen/derelict_realm.h"
#include "render/travel_fx.h"
#include "render/sky.h"
#include "render/space_backdrop.h"
#include "client/session.h"
#include "client/app.h"
#include "sim/trip_phase.h"
#include "sim/system_model.h"
#include "sim/player.h"
#include "world/dims.h"
#include <cmath>

namespace dq {

class PlayerController; PlayerController* localController(GameSession& s);   // client/play.h
float& controllerShake(PlayerController& c);                                   // client/play.cpp

namespace {

float g_fovKick = 0;
inline float sat(float v) { return std::clamp(v, 0.f, 1.f); }
inline float smooth(float v) { v = sat(v); return v * v * (3 - 2 * v); }
inline float easeInOutQuad(float x) { x = sat(x); return x < 0.5f ? 2 * x * x : 1 - (-2 * x + 2) * (-2 * x + 2) / 2; }

constexpr float PULSE_FLASH = 0.9f, PULSE_FLASH_S = 0.9f;      // the drive's kick
constexpr float JUMP_IN_S = 0.3f;                              // the tunnel opening
constexpr float WARP_FLASH_S = 0.98f;                          // the drop out's flash
constexpr float SLOWDOWN_S = 3.f;                              // after the jump
constexpr float FOV_OUT_S = 4.f;                               // the view easing back after it
constexpr float WARP_FOV = 9.f, PULSE_FOV = 6.f;               // degrees wider

class TravelFxLayer : public RenderLayer {
public:
  const char* name() const override { return "travel_fx"; }
  int order() const override { return -90; }   // (after the sky's bodies: the tunnel hides them)

  void update(GameSession& s, double dtD) override {
    const float dt = (float)std::clamp(dtD, 0.0, 0.1);
    clock += dt;
    streak = speed = len = tunnel = flash = shake = 0; fov = 0;
    if (!s.level || !s.player) { g_fovKick = 0; return; }
    const TripPhase P = tripPhase(s.level->info);
    const bool aboard = s.player->realm == REALM_SHIP;
    // the arrival: the trip's record gone, the ship in orbit where it was going
    if (was.on() && !P.on()) { arriveT = 0; arriveJump = was.jump; arriveCrawl = was.crawl; colourFor(was.to); }
    if (P.on()) { arriveT = -1; colourFor(P.to); }
    was = P;
    if (P.kind == TripPhase::CHARGE) {
      const float k = (float)P.charged();
      streak = (P.jump ? 0.9f : P.crawl ? 0.3f : 0.6f) * smooth((k - 0.35f) / 0.65f);
      speed = 0.3f + 1.4f * k * k; len = 0.12f + 0.3f * k;
      shake = (P.jump ? 0.32f : P.crawl ? 0.06f : 0.18f) * k * k;   // (rising as the coil or the drive comes up)
      fov = -1.5f * k;   // (a breath held before the kick)
      tunnelT = 0;
    } else if (P.kind == TripPhase::CRUISE) {
      const float ct = (float)(P.t - TRIP_CHARGE_S), left = (float)P.left;
      if (P.jump) {
        tunnel = easeInOutQuad(ct / JUMP_IN_S);
        flash = ct < WARP_FLASH_S ? 0.95f * std::pow(1.f - ct / WARP_FLASH_S, 2.f) : 0.f;
        flash = std::max(flash, 0.6f * sat(1.f - left / 0.4f));   // (the light swelling as it drops out)
        streak = 1.f - tunnel; speed = 6.f; len = 0.8f;
        shake = 0.45f * std::exp(-ct * 1.3f) + 0.07f;   // (the jump's jolt, then a steady shudder)
        fov = WARP_FOV * smooth(ct / 0.5f);
        tunnelT += dt;
      } else {
        const float end = sat(left / 3.f);   // the last 3 s: slowing into orbit
        const float base = P.crawl ? 0.35f : 1.f;
        streak = base * (0.55f + 0.45f * end) * smooth(end * 3.f);
        speed = (P.crawl ? 1.2f : 4.5f) * (0.25f + 0.75f * end); len = (P.crawl ? 0.25f : 0.6f) * (0.4f + 0.6f * end);
        flash = P.crawl ? 0.f : (ct < PULSE_FLASH_S ? PULSE_FLASH * std::pow(1.f - ct / PULSE_FLASH_S, 2.f) : 0.f);
        shake = P.crawl ? 0.03f : 0.3f * std::exp(-ct * 3.f) + 0.03f * end;
        fov = P.crawl ? 0.f : PULSE_FOV * smooth(ct / 0.4f) * (0.5f + 0.5f * end);
      }
    } else if (arriveT >= 0) {
      arriveT += dt;
      if (arriveJump) {
        const float x = arriveT / SLOWDOWN_S;
        flash = arriveT < WARP_FLASH_S ? 0.9f * std::pow(1.f - arriveT / WARP_FLASH_S, 1.5f) : 0.f;
        tunnel = 1.f - smooth(arriveT / 0.6f); tunnelT += dt;
        streak = sat(1.f - x) * smooth(arriveT / 0.25f); speed = 7.f * std::pow(sat(1.f - x), 2.f) + 0.1f; len = 0.9f * sat(1.f - x) + 0.05f;
        shake = 0.3f * std::exp(-arriveT * 2.f);
        fov = WARP_FOV * (1.f - smooth(arriveT / FOV_OUT_S));
        if (arriveT > FOV_OUT_S) arriveT = -1;
      } else {
        flash = arriveCrawl ? 0.f : 0.25f * std::pow(sat(1.f - arriveT / 0.5f), 2.f);
        shake = arriveCrawl ? 0.f : 0.08f * std::exp(-arriveT * 3.f);
        if (arriveT > 1.2f) arriveT = -1;
      }
    }
    if (!aboard) { streak = speed = len = tunnel = flash = shake = 0; fov = 0; }
    // down from orbit (the teleporter's beam) or back up: a glow of the beam and the air you come down into, fading over a
    // second (the sky's own fade from space to the land's air runs on under it: render/sky.cpp)
    {
      const int realm = s.player->realm;
      const bool up = realm == REALM_SHIP || isStationRealm(realm) || isDerelictRealm(realm);
      if (lastRealm != -999 && realm != lastRealm) {
        const bool wasUp = lastRealm == REALM_SHIP || isStationRealm(lastRealm) || isDerelictRealm(lastRealm);
        if (wasUp != up) { entryT = 0; entryCol = up ? vec3(0.75f, 0.88f, 1.f) : glm::mix(vec3(0.85f, 0.93f, 1.f), skyOf(s.frame).horizon, 0.45f); }
      }
      lastRealm = realm;
      if (entryT >= 0) {
        entryT += dt;
        const float k = std::pow(sat(1.f - entryT / 1.1f), 1.6f);
        if (k > flash) { flash = k * 0.85f; flashCol = entryCol; }
        if (entryT > 1.1f) entryT = -1;
      }
    }
    // reduce motion: no shake, no widening, softer light
    const bool calm = !s.app.settings.screenShake;
    if (calm) { shake = 0; fov = 0; flash *= 0.5f; }
    g_fovKick = fov;
    if (shake > 0.001f) if (PlayerController* c = localController(s)) { float& k = controllerShake(*c); k = std::max(k, shake); }
    // the streaks stream on their own clock, faster with the speed
    streakT += dt * speed;
  }

  void drawOpaque(GameSession& s, const FrameCtx& f) override {
    (void)s;
    if (streak < 0.003f && tunnel < 0.003f) return;
    if (!ready()) return;
    const SkyEnv& e = skyOf(f);
    GLboolean cull = glIsEnabled(GL_CULL_FACE), blend = glIsEnabled(GL_BLEND);
    glDisable(GL_CULL_FACE); glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glDepthMask(GL_FALSE);
    glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    shader.use();
    shader.set("uMode", 0); shader.set("uDepth", 0.9999f);
    shader.set("uInvViewProj", glm::inverse(f.cam.proj * mat4(mat3(f.cam.view))));
    shader.set("uAxis", glm::length(e.tripAxis) > 0.5f ? glm::normalize(e.tripAxis) : vec3(0, 0, -1));
    shader.set("uStreak", streak); shader.set("uSpeed", 1.f); shader.set("uLen", len); shader.set("uTime", (float)std::fmod(streakT, 1000.0));
    shader.set("uTunnel", tunnel); shader.set("uTunnelT", (float)std::fmod(tunnelT, 1000.0));
    shader.set("uColA", colA); shader.set("uColB", colB); shader.set("uCore", core); shader.set("uStreakCol", streakCol);
    glActiveTexture(GL_TEXTURE0 + 12); glBindTexture(GL_TEXTURE_2D, spaceNoiseTexture()); glActiveTexture(GL_TEXTURE0); shader.set("uNoise", 12);
    glBindVertexArray(vao);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glDepthMask(GL_TRUE); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    if (!blend) glDisable(GL_BLEND);
    if (cull) glEnable(GL_CULL_FACE);
  }

  void drawOverlay(GameSession& s, const FrameCtx& f) override {
    (void)s; (void)f;
    if (flash < 0.003f || !ready()) return;
    GLboolean depth = glIsEnabled(GL_DEPTH_TEST), cull = glIsEnabled(GL_CULL_FACE), blend = glIsEnabled(GL_BLEND);
    glDisable(GL_DEPTH_TEST); glDisable(GL_CULL_FACE); glDepthMask(GL_FALSE);
    glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    shader.use();
    shader.set("uMode", 1); shader.set("uDepth", 0.f);
    shader.set("uFlash", vec4(flashCol, std::min(1.f, flash)));
    glBindVertexArray(vao);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glDepthMask(GL_TRUE); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    if (depth) glEnable(GL_DEPTH_TEST);
    if (cull) glEnable(GL_CULL_FACE);
    if (!blend) glDisable(GL_BLEND);
  }

private:
  Shader shader; GLuint vao = 0; bool failed = false;
  TripPhase was;
  double clock = 0, streakT = 0, tunnelT = 0;
  float arriveT = -1; bool arriveJump = false, arriveCrawl = false;
  int lastRealm = -999; float entryT = -1; vec3 entryCol{1};
  float streak = 0, speed = 0, len = 0, tunnel = 0, flash = 0, shake = 0, fov = 0;
  vec3 colA{0.3f, 0.7f, 1.f}, colB{0.6f, 0.3f, 1.f}, core{1.f}, streakCol{0.85f, 0.92f, 1.f}, flashCol{0.92f, 0.96f, 1.f};
  std::string colourKey;

  bool ready() {
    if (failed) return false;
    if (shader.ok()) return true;
    if (!shader.load("travel_fx.glsl", "travel_fx.glsl")) { failed = true; return false; }
    glGenVertexArrays(1, &vao);
    return true;
  }
  // the colours of where it's going: its system's nebulae for the tunnel, its light for the streaks and the flash
  void colourFor(const std::string& place) {
    if (place == colourKey) return;
    colourKey = place;
    const SystemModel* S = systemOfPlace(place);
    if (!S) return;
    const SkyPalette& p = skyPalette(S->palette);
    colA = p.nebula[1]; colB = glm::mix(p.nebula[0], p.nebula[2], 0.4f);
    core = glm::mix(p.light, vec3(1), 0.5f);
    streakCol = glm::mix(vec3(0.9f, 0.95f, 1.f), p.light, 0.35f);
    flashCol = glm::mix(vec3(1), p.light, 0.4f);
  }
};

}  // namespace

float travelFovKick() { return g_fovKick; }

// a ship arriving out of a jump: a flash where it drops out (0.98 s), a line of light along its way, it fading in over 2 s
WarpFlash warpInFlash(double t) {
  WarpFlash w;
  const float x = (float)t;
  w.flash = x >= 0 && x < WARP_FLASH_S ? std::pow(1.f - x / WARP_FLASH_S, 1.5f) : 0.f;
  w.line = x >= 0 && x < 0.6f ? 1.f - x / 0.6f : 0.f;
  w.fadeIn = smooth(x / 2.f);
  return w;
}
// a ship leaving into a jump: it fades out over its last 2 s and goes in a flash
WarpFlash warpOutFlash(double left) {
  WarpFlash w;
  const float x = (float)left;
  w.fadeIn = smooth(x / 2.f);
  w.flash = x >= 0 && x < 0.5f ? 1.f - x / 0.5f : 0.f;
  w.line = w.flash;
  return w;
}

void drawWarpGlow(const FrameCtx& f, vec3 rel, float size, vec3 way, vec3 col, float flash, float line) {
  if (flash < 0.003f && line < 0.003f) return;
  static Shader sh; static GLuint vao = 0; static bool failed = false;
  if (failed) return;
  if (!sh.ok()) { if (!sh.load("travel_fx.glsl", "travel_fx.glsl")) { failed = true; return; } glGenVertexArrays(1, &vao); }
  const vec4 c = f.cam.viewProj * vec4(rel, 1.f);
  if (c.w <= 0.1f) return;
  const vec2 ndc = vec2(c) / c.w;
  const vec4 c2 = f.cam.viewProj * vec4(rel + way * size, 1.f);
  const vec2 dir = c2.w > 0.1f ? vec2(c2) / c2.w - ndc : vec2(1, 0);
  GLint vp[4]; glGetIntegerv(GL_VIEWPORT, vp);
  GLboolean cull = glIsEnabled(GL_CULL_FACE), blend = glIsEnabled(GL_BLEND);
  glDisable(GL_CULL_FACE); glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glDepthMask(GL_FALSE);
  glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
  sh.use();
  sh.set("uMode", 2); sh.set("uDepth", std::clamp(c.z / c.w, -1.f, 0.99999f));
  sh.set("uGlow", vec4(ndc, size * f.cam.proj[1][1] / c.w, (float)vp[2] / std::max(1, vp[3])));
  sh.set("uGlowCol", col); sh.set("uGlowK", flash); sh.set("uLineK", line); sh.set("uGlowLine", glm::length(dir) > 1e-5f ? dir : vec2(1, 0));
  glBindVertexArray(vao);
  glDrawArrays(GL_TRIANGLES, 0, 3);
  glDepthMask(GL_TRUE); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  if (!blend) glDisable(GL_BLEND);
  if (cull) glEnable(GL_CULL_FACE);
}

void registerTravelFxLayer() { registerRenderLayer([](GameSession&) { return std::make_shared<TravelFxLayer>(); }); }

} // namespace dq
