// render/creature_sheet.cpp — see creature_sheet.h
#include "render/creature_sheet.h"
#include "render/creature_draw.h"
#include "render/creature_models.h"
#include "render/creature_layer.h"
#include "render/char_layer.h"
#include "assets/garment_paint.h"
#include "assets/char_lowpoly.h"
#include "assets/tileset.h"
#include "client/session.h"
#include "sim/creature_rig.h"
#include "sim/player.h"

namespace dq {

bool renderCreatureSheet(GameSession& s, const json& spec, const std::string& path) {
  const json& rows = spec.value("rows", json::array());
  if (!rows.is_array() || rows.empty()) return false;
  const int cw = spec.value("cell", json::array({320, 320}))[0].get<int>(), ch = spec.value("cell", json::array({320, 320}))[1].get<int>();
  int cols = 0; for (auto& r : rows) cols = std::max(cols, (int)r.size());
  const int W = cols * cw, H = (int)rows.size() * ch;
  const float span = spec.value("span", 2.4f);
  GLuint fbo = 0, tex = 0, depth = 0;
  glGenFramebuffers(1, &fbo); glGenTextures(1, &tex); glGenRenderbuffers(1, &depth);
  glBindTexture(GL_TEXTURE_2D, tex);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, W, H, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
  glBindRenderbuffer(GL_RENDERBUFFER, depth); glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, W, H);
  GLint prevFbo = 0, vp[4]; glGetIntegerv(GL_FRAMEBUFFER_BINDING, &prevFbo); glGetIntegerv(GL_VIEWPORT, vp);
  glBindFramebuffer(GL_FRAMEBUFFER, fbo);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
  glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depth);
  bool ok = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
  const GLboolean scissor = glIsEnabled(GL_SCISSOR_TEST), blend = glIsEnabled(GL_BLEND);
  const int lookWas = charLook();
  if (ok) {
    glDisable(GL_SCISSOR_TEST); glDisable(GL_BLEND);
    glViewport(0, 0, W, H); glClearColor(0.62f, 0.69f, 0.74f, 1); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glDepthMask(GL_TRUE);
    glEnable(GL_CULL_FACE); glCullFace(GL_BACK); glFrontFace(GL_CCW);
    // noon, no fog, nothing glowing about
    FrameCtx f = s.frame;
    f.lightVolOn = false; f.roomOn = false; f.dyn.clear(); f.fogStart = 1e5f; f.fogEnd = 2e5f; f.nearFog = vec3(0); f.heightFog = vec4(0);
    f.underwater = false; f.eyeFluid = 0; f.mist = 0; f.rain = 0; f.flash = 0; f.daylight = 1; f.sunDir = glm::normalize(vec3(0.35f, 0.85f, 0.4f)); f.portalDepth = 0;
    for (size_t r = 0; r < rows.size(); r++) for (size_t c = 0; c < rows[r].size(); c++) {
      const json& e = rows[r][c];
      glViewport((int)c * cw, H - (int)(r + 1) * ch, cw, ch);
      glClear(GL_DEPTH_BUFFER_BIT);
      // the camera: a little above, looking down at a span-tall view of the ground under the creature (centred on it)
      float cspanFit = 0;   // (fit: the span the creature's own size asks for)
      const float cspan0 = e.value("span", span);   // (a cell's own span: a dragon beside its hatchling)
      bool aimY = false;   // (focused on a part: at its height)
      auto aim = [&](vec3 ctr) {
        const float cspan = cspanFit > 0 ? cspanFit : cspan0;
        const vec3 target(ctr.x, aimY ? ctr.y : cspan * 0.42f, ctr.z);
        const float fov = 0.32f, dist = cspan * 0.5f / std::tan(fov * 0.5f), pitch = e.value("camPitch", 0.2f);   // (camPitch: from higher up)
        const vec3 eye = target + vec3(0, std::sin(pitch), std::cos(pitch)) * dist;
        f.cam.pos = glm::dvec3(eye); f.cam.origin = glm::dvec3(0);
        f.cam.viewProj = glm::perspective(fov, (float)cw / ch, 0.05f, dist * 3) * glm::lookAt(eye, target, vec3(0, 1, 0));
      };
      aim(vec3(0));
      const float yaw = e.value("yaw", 135.f) * PI / 180.f;
      setCharLook(e.value("look", lookWas));
      if (e.value("player", false)) {
        if (!s.player) continue;
        // skin: another character to draw (a skin reference: "creator:<name>"), dressed in the clothes it was made in
        // unless "bare"; armor: four armour keys (a space suit's: "patchwork_helmet", "patchwork_chestplate"...);
        // headY: the height to look at (model blocks) for a close look at a head
        auto spec = resolveCharacter(e.value("skin", s.player->skin));
        CharWear wear;
        if (e.contains("armor") && e["armor"].is_array()) for (int i = 0; i < 4 && i < (int)e["armor"].size(); i++) if (e["armor"][i].is_string()) wear.armor[i] = e["armor"][i].get<std::string>();
        if (spec->baseBody && !e.value("bare", false)) {
          WornSet w; w.clothes = spec->creation;
          for (int i = 0; i < 4; i++) { const std::string m = wear.armor[i].empty() ? "" : wear.armor[i].substr(0, wear.armor[i].find('_')); const bool suit = m == "patchwork" || m == "voidwalker" || m == "pathfinder" || m == "deepfarer" || m == "starborn";
            if (suit) w.suit[(size_t)(i == 0 ? 0 : i == 3 ? 2 : 1)] = true; else if (!wear.armor[i].empty()) w.armour[(size_t)i] = true; }
          auto d = std::make_shared<CharacterSpec>(*spec);
          dressSkin(d->skin, w.clothes, &w);
          d->hash = d->skin.hash() ^ (d->body.hash() * 31) ^ 0x5eedull;
          spec = d;
        }
        if (e.contains("headY")) { aimY = true; aim(vec3(0, e.value("headY", 1.6f), 0)); }
        VoxelRenderer& VR = voxelRenderer();
        VR.begin(f, f.cam.viewProj, false);
        CharPose ps; ps.yaw = yaw; ps.hasBodyYaw = true; ps.bodyYaw = yaw; ps.time = e.value("time", 1.f);
        CharDrawOpts o; o.light = VoxelLight{1, 0};
        drawCharacter(*spec, ps, wear, mat4(1), o);
        VR.end();
        continue;
      }
      const std::string type = e.value("type", std::string("pig"));
      if (!creatureType(type)) continue;
      Creature m(type);
      m.variant = e.value("variant", std::string());
      m.baby = e.value("baby", false); m.sheared = e.value("sheared", false); m.color = e.value("color", std::string());
      m.saddled = e.value("saddled", false); m.stag = e.value("stag", false);
      m.pos = vec3(0); m.yaw = yaw; m.age = e.value("time", 1.f); m.onGround = true; m.walkAmt = 0;
      if (e.contains("walk")) { m.walk = e.value("walk", 0.f); m.walkAmt = e.value("walkAmt", 1.f); m.speedNow = e.value("speed", 2.f); }   // walk: mid-stride at this phase (radians)
      if (e.value("fly", false)) { m.onGround = false; m.noGravity = true; }   // fly: in the air (a dragon's wings spread)
      if (e.contains("phase")) m.life.tilt = e.value("phase", 0.f);   // where its wings are in their beat (a dragon: 3.14 level and open)
      m.saddled = e.value("saddled", false);
      m.inWater = e.value("water", false);   // water: swimming (a fish upright, a squid's arms spread)
      m.puffed = e.value("puffed", false);   // puffed: a pufferfish blown up
      // data: the creature's own state (a guardian standing open: {"gExposed": 2}; mid-move: {"gMove": {"k": "pulse", "t": 1}});
      // swing: mid-blow (seconds of its swing left)
      if (e.contains("data") && e["data"].is_object()) { if (!m.data.is_object()) m.data = json::object(); m.data.update(e["data"]); }
      if (e.contains("swing")) m.swingT = e.value("swing", 0.f);
      if (e.contains("tilt") && e["tilt"].is_array() && e["tilt"].size() == 2) {   // tilt: [pitch, roll] on a wall or a ceiling, as a spider climbs
        m.hasTilt = true; m.surfaceTilt = vec2(e["tilt"][0].get<float>(), e["tilt"][1].get<float>()); m.tp = m.surfaceTilt.x; m.tr = m.surfaceTilt.y; m.climbing = true;
      }
      const RigModel* RM = creatureDrawRig(m.modelKey());
      const CreatureModelGL* CM = creatureModel(m.modelKey());
      if (!RM || !CM) continue;
      rigPose(m, *RM, creatureBase(m, true));
      vec3 lo(1e9f), hi(-1e9f);
      const int focus = RM->find(e.value("focus", std::string()));   // focus: a part to look at (a dragon's head) instead of the whole
      for (size_t i = 0; i < RM->parts.size() && i < m.mats.size(); i++) {
        if (!rigPartPosed(m, (int)i) || !rigPartShown(m, RM->parts[i]) || (focus >= 0 && (int)i != focus)) continue;
        for (int k = 0; k < 8; k++) {
          const RigPart& p = RM->parts[i];
          const vec3 q = vec3(m.mats[i] * vec4((k & 1) ? p.max.x : p.min.x, (k & 2) ? p.max.y : p.min.y, (k & 4) ? p.max.z : p.min.z, 1));
          lo = glm::min(lo, q); hi = glm::max(hi, q);
        }
      }
      aimY = focus >= 0;
      if (e.value("fit", false) && lo.x <= hi.x && focus < 0) {   // fit: the cell's span set to the creature's own size (a bee beside a dragon)
        const vec3 sz = hi - lo; cspanFit = std::max({sz.y * 1.35f, std::max(sz.x, sz.z) * 1.3f, 0.3f});   // (room for what a low-poly shape grows past its boxes)
        aimY = true; aim(vec3((lo.x + hi.x) * 0.5f, std::max((lo.y + hi.y) * 0.5f, cspanFit * 0.42f), (lo.z + hi.z) * 0.5f));
      } else if (lo.x <= hi.x) aim((lo + hi) * 0.5f);
      CreatureDraw& D = creatureDraw();
      if (!D.begin(f)) continue;
      const vec4 wool = creatureWoolTint(m);
      for (size_t i = 0; i < RM->parts.size() && i < CM->parts.size(); i++) {
        const RigPart& p = RM->parts[i];
        const CreaturePartMesh& pm = *CM->parts[i];
        if (pm.hidden || !rigPartPosed(m, (int)i) || !rigPartShown(m, p) || p.alpha < 1) continue;
        const vec4 tint = (p.wool || p.undercoat) && wool.a > 0 ? wool : m.T->hasTint ? m.T->tint : vec4(0);   // (a creature's own tint: a cockatrice's)
        D.draw(pm.gl, m.mats[i] * pm.localFor(m.baby), p.glow ? VoxelLight{1, 1} : VoxelLight{1, 0}, tint);
      }
      // the see-through parts after (a slime's jelly, a wraith's cloth, a whirlwind), as the world draws them
      glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glDepthMask(GL_FALSE);
      for (size_t i = 0; i < RM->parts.size() && i < CM->parts.size(); i++) {
        const RigPart& p = RM->parts[i];
        const CreaturePartMesh& pm = *CM->parts[i];
        if (pm.hidden || !rigPartPosed(m, (int)i) || !rigPartShown(m, p) || p.alpha >= 1) continue;
        D.draw(pm.gl, m.mats[i] * pm.localFor(m.baby), p.glow ? VoxelLight{1, 1} : VoxelLight{1, 0}, m.T->hasTint ? m.T->tint : vec4(0), p.alpha);
      }
      glDisable(GL_BLEND); glDepthMask(GL_TRUE);
      D.end();
    }
    std::vector<u8> px((size_t)W * H * 4), flip(px.size());
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
    for (int y = 0; y < H; y++) std::copy(px.begin() + (size_t)y * W * 4, px.begin() + (size_t)(y + 1) * W * 4, flip.begin() + (size_t)(H - 1 - y) * W * 4);
    for (size_t i = 3; i < flip.size(); i += 4) flip[i] = 255;
    ok = savePng(path, W, H, flip.data());
  }
  setCharLook(lookWas);
  glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)prevFbo);
  glViewport(vp[0], vp[1], vp[2], vp[3]);
  if (scissor) glEnable(GL_SCISSOR_TEST);
  if (blend) glEnable(GL_BLEND);
  glDeleteFramebuffers(1, &fbo); glDeleteTextures(1, &tex); glDeleteRenderbuffers(1, &depth);
  DQ_LOG("creature sheet: %s (%d x %d)%s", path.c_str(), W, H, ok ? "" : " FAILED");
  return ok;
}

} // namespace dq
