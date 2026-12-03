// sim/creature_rig.cpp — rigs, their animation and dismemberment (see creature_rig.h).
// Ports render/rigs.js (RIG_ANIM biped/quad/spider/bird/slime/pod, rigMatrices, rigPartShown, rigHitPart),
// render/rigdefs2.js (fish, squid, bat, bee, turtle, frog; RIG_POST sit/ram/bear/swimTuck/fan/perch/fuse),
// render/monstex.js (slither, sting, drift, orbit), game/aquatic.js (squid & stranded fish), render/rigs2.js
// (rigLife), game/anim.js (creature walk additions) and game/dismember.js.
#include "sim/creature_rig.h"
#include "sim/hallow.h"
#include "sim/creature_entities.h"
#include "sim/attack_moves.h"
#include "core/registry.h"
#include "gen/far_life.h"

namespace dq {

static constexpr float RPX = 1.f / 16;

// ------------------------------------------------------------------ models
static std::unordered_map<std::string, RigModel>& rigCache() { static std::unordered_map<std::string, RigModel> m; return m; }
static vec3 v3(const json& a, vec3 d = vec3(0)) { return a.is_array() && a.size() >= 3 ? vec3(a[0].get<float>(), a[1].get<float>(), a[2].get<float>()) : d; }
static float num(const json& j, const char* k, float d) { auto it = j.find(k); return it != j.end() && it->is_number() ? it->get<float>() : d; }
static bool flag(const json& j, const char* k) { auto it = j.find(k); return it != j.end() && !it->is_null() && *it != false && *it != 0; }

static RigModel parseRig(const std::string& key, const json& d) {
  RigModel M; M.key = key;
  M.rig = d.value("rig", ""); M.post = d.value("post", "");
  M.scale = num(d, "scale", 1); M.hipY = num(d, "hipY", 0); M.hasRollY = d.contains("rollY"); M.rollY = num(d, "rollY", 0);
  M.bodyDepth = num(d, "bodyDepth", 4); M.height = num(d, "height", 16); M.bodyY = num(d, "bodyY", 0); M.bodyLen = num(d, "bodyLen", 12);
  M.legH = num(d, "legH", 6); M.pitch0 = num(d, "pitch0", 0); M.seatY = num(d, "seatY", 0);
  M.packBase = d.value("packBase", std::string()); M.packTint = d.value("packTint", json());
  M.lowPolyAs = d.value("lowPolyAs", std::string());
  M.farPalette = d.value("farPalette", json());
  if (d.contains("packTex") && d["packTex"].is_array()) for (auto& t : d["packTex"]) if (t.is_string()) M.packTex.push_back(t.get<std::string>());
  M.uvTex = d.value("uvTex", std::string()); M.uvTexW = (int)num(d, "uvTexW", 64);
  M.zyx = d.value("rotOrder", std::string()) == "zyx";
  M.gallop = flag(d, "gallop"); M.armsReach = flag(d, "armsReach"); M.heavy = flag(d, "heavy"); M.flukes = flag(d, "flukes");
  for (auto& pj : d["parts"]) {
    RigPart p;
    p.name = pj.value("name", ""); p.role = pj.value("role", ""); p.limb = pj.is_object() && pj.contains("limb") && pj["limb"].is_string() ? pj["limb"].get<std::string>() : "";
    p.only = pj.contains("only") && pj["only"].is_string() ? pj["only"].get<std::string>() : "";
    p.notFlag = pj.contains("not") && pj["not"].is_string() ? pj["not"].get<std::string>() : "";
    p.side = (int)num(pj, "side", 0); p.idx = (int)num(pj, "idx", 0); p.front = flag(pj, "front");
    p.antler = flag(pj, "antler"); p.wool = flag(pj, "wool"); p.undercoat = flag(pj, "undercoat"); p.glow = flag(pj, "glow"); p.unlit = flag(pj, "unlit"); p.noCull = flag(pj, "noCull"); p.eyes = flag(pj, "eyes");
    p.alpha = num(pj, "alpha", 1);
    p.pal = pj.is_object() && pj.contains("pal") && pj["pal"].is_string() ? pj["pal"].get<std::string>() : "";
    p.pivot = v3(pj["pivot"]); p.min = v3(pj["min"]); p.max = v3(pj["max"]); p.rest = v3(pj.value("rest", json()));
    p.hasHand = pj.contains("hand"); p.hand = v3(pj.value("hand", json()));
    p.tex = pj.value("tex", json());
    p.uv = pj.value("uv", json()); p.vox = pj.value("vox", json()); p.uvMirror = flag(pj, "mirror"); p.res = num(pj, "res", 0);
    if (pj.contains("item") && pj["item"].is_string()) p.item = pj["item"].get<std::string>();
    p.swing = num(pj, "swing", 0); p.look = pj.contains("look") ? (pj["look"].is_number() ? pj["look"].get<float>() : 1.f) : 0; p.hop = num(pj, "hop", 0);
    p.flap = num(pj, "flap", 0); p.reach = num(pj, "reach", 0); p.slam = num(pj, "slam", 0);
    std::string par = pj.contains("parent") && pj["parent"].is_string() ? pj["parent"].get<std::string>() : "";
    p.parent = par.empty() ? -1 : M.find(par);
    if (p.name == "neck") M.hasNeck = true;
    M.index[p.name] = (int)M.parts.size();
    M.parts.push_back(std::move(p));
  }
  return M;
}
const RigModel* rigModel(const std::string& key) {
  auto& C = rigCache();
  auto it = C.find(key);
  const bool far = isFarSpeciesKey(key);
  static std::unordered_map<std::string, i32> madeFor;   // (a far species: the world seed it was made for; another world's: made again)
  if (it != C.end() && !(far && (!reg().models.contains(key) || madeFor[key] != farLifeSeed()))) return &it->second;
  const json& all = reg().models;
  if ((!all.is_object() || !all.contains(key)) && !(far && ensureFarSpecies(key))) return nullptr;
  if (far) madeFor[key] = farLifeSeed();
  return &(C[key] = parseRig(key, reg().models[key]));
}
const RigModel* ownRigModel(const std::string& key) {
  static std::unordered_map<std::string, RigModel> C;
  auto it = C.find(key);
  if (it != C.end()) return &it->second;
  const json& own = reg().ownModels;
  if (!own.is_object() || !own.contains(key)) return nullptr;
  RigModel M = parseRig(key, own[key]);
  M.own = true;
  return &(C[key] = std::move(M));
}

// ------------------------------------------------------------------ pose buffers
struct Pose {
  const RigModel& M;
  std::vector<vec3> P; std::vector<u8> has; std::vector<vec3> T;   // T: parts moved off their pivots
  float lift = 0, pitch = 0, roll = 0, headShift = 0, headLift = 0;   // headLift: the head raised off its jaw (an angry enderman)
  vec3 scratch{0};
  explicit Pose(const RigModel& m) : M(m), P(m.parts.size(), vec3(0)), has(m.parts.size(), 0), T(m.parts.size(), vec3(0)) {}
  bool any(const char* n) const { int i = M.find(n); return i >= 0 && has[i]; }
  vec3& at(const std::string& n) { int i = M.find(n); if (i < 0) { scratch = vec3(0); return scratch; } if (!has[i]) { has[i] = 1; P[i] = vec3(0); } return P[i]; }
  void set(const std::string& n, vec3 v) { int i = M.find(n); if (i >= 0) { has[i] = 1; P[i] = v; } }
  void add(const std::string& n, float x, float y, float z) { vec3& p = at(n); p += vec3(x, y, z); }
  vec3& atI(int i) { if (!has[i]) { has[i] = 1; P[i] = vec3(0); } return P[i]; }
};
static float age(const Creature& m) { return m.age; }
// lifelike walking (per-individual seed, warped steps): each its own 0..1 from its id; a step's quick lift and
// slow plant (sin of a phase warped by cos/3); the smooth 0..1 ease
static float seed01(u32 id, int salt) { u32 h = id * 2654435761u ^ (u32)salt * 40503u; h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; return (h & 0xFFFF) / 65535.f; }
static float warp(float ph) { return ph + std::cos(ph) / 3.f; }
static float ease01(float x) { x = clampv(x, 0.f, 1.f); return 0.5f - 0.5f * std::cos(PI * x); }
static bool inAir(const Creature& m) { return !m.onGround && !m.inWater && !m.ghost; }

// ------------------------------------------------------------------ RIG_ANIM (+ anim.js additions)
static float rigTurnLean(Creature& m, float k) {
  float t = m.age, dt = m.life.anT < 0 ? 0 : clampv(t - m.life.anT, 0.f, 0.1f); m.life.anT = t;
  float rate = dt > 0 ? wrapAngle(m.yaw - m.life.anYaw) / dt : 0; m.life.anYaw = m.yaw;
  float want = clampv(rate * k * std::min(1.f, m.walkAmt * 1.5f), -0.16f, 0.16f);
  m.life.anLean += (want - m.life.anLean) * std::min(1.f, dt * 6);
  return m.life.anLean;
}

static void animBiped(Creature& m, const RigModel& d, Pose& P) {
  float a = m.walkAmt, ph = warp(m.walk + seed01(m.id, 1) * TAU), t = age(m) * (0.88f + 0.24f * seed01(m.id, 2));
  float run = clampv(m.speedNow / 4.6f, 0.f, 1.f); bool air = inAir(m);
  float sL = std::sin(ph), cL = std::cos(ph), amp = (0.7f + 0.3f * run) * a;
  bool crawl = m.lost.count("legL") || m.lost.count("legR") || m.lost.count("shinL") || m.lost.count("shinR");
  P.set("legL", {sL * amp, 0, 0}); P.set("legR", {-sL * amp, 0, 0});
  P.set("shinL", {-a * (0.08f + (0.75f + 0.4f * run) * std::max(0.f, cL)), 0, 0});
  P.set("shinR", {-a * (0.08f + (0.75f + 0.4f * run) * std::max(0.f, -cL)), 0, 0});
  float idle = 1 - a, breathe = std::sin(t * 1.9f);
  P.set("armR", {sL * amp * 0.85f, 0, 0.06f * idle + 0.03f * breathe * idle}); P.set("armL", {-sL * amp * 0.85f, 0, -0.06f * idle - 0.03f * breathe * idle});
  P.set("foreR", {0.12f + 0.35f * run * a + 0.05f * idle, 0, 0}); P.set("foreL", {0.12f + 0.35f * run * a + 0.05f * idle, 0, 0});
  P.set("body", {-0.14f * run * a, sL * 0.11f * a, 0});
  P.lift = (1 - std::fabs(sL)) * 0.045f * a + breathe * 0.004f * idle;
  {   // breathing in the chest (a 4 s breath), the head and arms trailing it
    const float B = t * TAU / 4.f + seed01(m.id, 3) * 4 * PI;
    P.at("body").x += 0.025f * std::sin(B) * idle;
    P.add("head", -0.02f * std::sin(B - PI / 4) * idle, 0, 0);
    P.add("armR", 0, 0.05f * std::sin(B - PI / 3) * idle, 0); P.add("armL", 0, -0.05f * std::sin(B - PI / 3) * idle, 0);
  }
  if (air) {
    float fall = clampv(-m.vel.y / 10, 0.f, 1.f);
    P.set("legL", {0.55f, 0, 0.05f}); P.set("shinL", {-1.0f, 0, 0}); P.set("legR", {-0.15f, 0, -0.05f}); P.set("shinR", {-0.45f, 0, 0});
    P.set("armR", {0.3f + fall * 2.2f, 0, 0.35f + fall * 0.5f}); P.set("armL", {0.3f + fall * 2.2f, 0, -0.35f - fall * 0.5f});
  }
  if (m.landT > 0) {
    const float u = 1 - m.landT / 0.18f, k = std::sin(std::min(1.f, u * 1.5f) * PI) * (1 - u * 0.3f) * m.life.landK; P.lift -= 0.09f * k;   // (a squash, with a little rebound, as hard as the drop)
    P.at("legL").x += 0.5f * k; P.at("legR").x += 0.5f * k; P.at("shinL").x -= 1.0f * k; P.at("shinR").x -= 1.0f * k; P.at("body").x -= 0.25f * k;
  }
  float sw = 0;
  if (m.atkMove && m.atkMove < MV_COUNT) {
    const AttackMove& mv = attackMove(m.atkMove);
    const float hit = std::max(mv.hitTo, 0.05f);
    sw = std::sin(std::clamp(m.atkT / hit, 0.f, 1.f) * PI);
  } else if (m.swingT > 0) sw = std::sin(std::min(1.f, m.swingT / 0.3f) * PI);
  // the arms come up only while it hunts you (eased in at 1.6/s, down at 2/s), and point where it looks
  {
    const bool hunting = d.armsReach && m.T->hostile && !m.calm && (m.sees || m.huntT > 0 || m.alertT > 0 || m.swingT > 0);
    const float dtA = clampv(m.age - m.life.anT, 0.f, 0.1f);   // (rigTurnLean below keeps anT; read before it updates)
    m.life.aggro = clampv(m.life.aggro + (hunting ? 1.6f : -2.f) * std::max(dtA, 1 / 60.f), 0.f, 1.f);
  }
  const float ag = ease01(m.life.aggro);
  bool reach = ag > 0.01f;
  if (reach) {
    float sway = std::sin(t * 2.3f) * 0.06f, up = (1.45f + 0.75f * m.headPitch) * ag;
    const vec3 ar = P.at("armR"), al = P.at("armL");
    P.set("armR", {ar.x * (1 - ag) + up + (sway - sw * 0.6f) * ag, 0.05f * ag, ar.z * (1 - ag) + 0.02f * ag});
    P.set("armL", {al.x * (1 - ag) + up + (-sway - sw * 0.6f) * ag, -0.05f * ag, al.z * (1 - ag) - 0.02f * ag});
    P.set("foreR", {0.05f + sw * 0.5f, 0, 0}); P.set("foreL", {0.05f + sw * 0.5f, 0, 0});
  } else if (m.aiming) {
    float dk = clampv(1 - m.shootT / 1.6f, 0.f, 1.f);
    P.set("armL", {1.52f, 0.1f, 0}); P.set("foreL", {0.04f, 0, 0}); P.set("armR", {1.45f, -0.45f - 0.25f * dk, 0}); P.set("foreR", {0.1f + 0.15f * dk, 0, -1.1f * dk});
  } else if (sw) {
    vec3 ar = P.at("armR"); P.set("armR", {ar.x + sw * 1.9f, -sw * 0.25f, 0}); P.set("foreR", {0.25f + sw * 0.5f, 0, 0}); P.at("body").y -= sw * 0.25f;
  }
  if (m.atkMove && m.atkMove < MV_COUNT) {
    const AttackMove& mv = attackMove(m.atkMove);
    const float wind = mv.hitFrom > 1e-4f ? std::clamp(m.atkT / mv.hitFrom, 0.f, 1.f) : 1.f;
    const float chop = m.atkT <= mv.hitFrom ? 0.f : std::clamp((m.atkT - mv.hitFrom) / std::max(mv.len - mv.hitFrom, 0.05f), 0.f, 1.f);
    const float back = (1.f - chop) * wind, through = chop;
    P.set("armR", {0.35f + back * 1.55f - through * 1.05f, back * 0.4f - through * 0.5f, back * 0.6f - through * 1.15f});
    P.set("foreR", {0.12f + through * 0.85f, 0, -through * 0.45f});
    P.at("body").y -= through * 0.28f;
    P.at("body").x -= m.atkPitch * 0.45f;
  }
  if (m.attack.on && m.state == "tele") {
    float k = m.attack.progress;
    if (m.attack.kind == "slam") { P.set("armR", {PI * 0.95f * k, 0, 0.1f}); P.set("armL", {PI * 0.95f * k, 0, -0.1f}); P.at("body").x += 0.25f * k; }
    else if (m.attack.kind == "volley") { P.set("armR", {1.5f * k, 0, 0}); P.set("armL", {1.5f * k, 0, 0}); }
  }
  if (m.state == "volleying") { P.set("armR", {1.5f, 0, 0}); P.set("armL", {1.5f, 0, 0}); }
  if (crawl) {
    P.pitch = -1.35f; P.lift = -(d.hipY * RPX) + (d.bodyDepth * RPX) * 0.55f;
    float pull = std::sin(ph * 0.8f);
    P.set("armR", {2.9f + pull * 0.45f, 0, 0.15f}); P.set("armL", {2.9f - pull * 0.45f, 0, -0.15f}); P.set("foreR", {0.3f - pull * 0.3f, 0, 0}); P.set("foreL", {0.3f + pull * 0.3f, 0, 0});
    P.set("legL", {0.1f, 0, 0.1f}); P.set("legR", {-0.1f, 0, -0.1f}); P.set("shinL", {-0.3f, 0, 0}); P.set("shinR", {-0.3f, 0, 0});
    P.set("head", {1.1f, 0, 0});
  }
  vec3& hd = P.at("head");
  hd.x += m.headPitch; hd.y += m.headYawRel - P.at("body").y;
  // anim.js: hips and shoulders, a roll from foot to foot, the head nods with each step
  float lean = rigTurnLean(m, 0.05f);
  if (m.sleeping || !m.lost.empty()) return;
  if (a == 0) { vec3& h2 = P.at("head"); h2.y += std::sin(t * 0.41f + m.id) * 0.06f; h2.x += std::sin(t * 0.29f + m.id * 2) * 0.03f; return; }
  vec3& b = P.at("body"); b.y += sL * 0.06f * a; b.z += sL * 0.03f * a + lean;
  P.at("legL").y -= sL * 0.08f * a; P.at("legR").y -= sL * 0.08f * a;
  if (!m.aiming && !(m.swingT > 0) && !reach) { vec3& r = P.at("armR"); vec3& l = P.at("armL"); r.x *= 1.2f; l.x *= 1.2f; r.z += 0.05f * a; l.z -= 0.05f * a; }
  P.at("head").x += std::fabs(cL) * 0.05f * a;
}

static void animQuad(Creature& m, const RigModel& d, Pose& P) {
  float a = m.walkAmt, ph = m.walk, t = age(m);
  float run = clampv(m.speedNow / 5, 0.f, 1.f);
  ph += seed01(m.id, 1) * TAU;
  {   // trot to gallop, eased (3/s): the legs' timing slides between them instead of popping at a speed
    const float dtG = clampv(m.age - m.life.anT, 0.f, 0.1f);
    m.life.gallopW = clampv(m.life.gallopW + ((d.gallop && run > 0.55f) ? 3.f : -3.f) * std::max(dtG, 1 / 60.f), 0.f, 1.f);
  }
  const float gw = ease01(m.life.gallopW);
  bool gallop = gw > 0.5f;
  const bool hop = m.T && m.T->hopper;   // (a rabbit, a kangaroo: both hind legs together, the front ones together)
  for (size_t i = 0; i < d.parts.size(); i++) {
    const RigPart& p = d.parts[i];
    if (p.role != "qleg") continue;
    const float offT = (p.front == (p.side > 0)) ? 0 : PI, offG = (p.front ? 0 : PI) + (p.side > 0 ? 0.45f : 0);
    const float off = hop ? (p.front ? 0 : PI) : offT + wrapAngle(offG - offT) * gw;
    float s = std::sin(warp(ph + off)), c = std::cos(warp(ph + off));
    P.atI((int)i) = vec3(s * (0.65f + 0.25f * run) * a, 0, 0);
    std::string shin = "shin" + p.name.substr(3);
    P.set(shin, {p.front ? -std::max(0.f, c) * (0.7f + 0.4f * run) * a : std::max(0.f, -c) * 0.55f * a, 0, 0});
  }
  if (inAir(m)) for (size_t i = 0; i < d.parts.size(); i++) if (d.parts[i].role == "qleg") P.atI((int)i) = vec3(d.parts[i].front ? 0.6f : -0.6f, 0, 0);
  P.lift = std::fabs(std::sin(ph * 2)) * 0.025f * a * (gallop ? 2.5f : 1);
  P.set("body", {std::sin(ph) * 0.035f * a * (gallop ? 2.5f : 1), 0, 0});
  float graze = m.grazeT > 0 ? std::min({1.f, m.grazeT * 3, (m.grazeMax - m.grazeT + 0.001f) * 3}) : 0;
  P.set("head", {std::sin(ph * 2) * 0.07f * a + m.headPitch * (1 - graze) - graze * 1.05f, m.headYawRel * (1 - graze), 0});
  if (graze) P.at("head").x += std::sin(t * 14) * 0.05f * graze;
  if (d.hasNeck) { vec3& h = P.at("head"); P.set("neck", {h.x * 0.4f - graze * 0.5f, h.y * 0.4f, 0}); h.x *= 0.6f; h.y *= 0.6f; }
  P.set("tail", {std::sin(t * 1.3f) * 0.08f + run * a * 0.6f, std::sin(t * 2.2f) * 0.22f + std::sin(ph) * 0.15f * a, 0});
  float flick = std::max(0.f, std::sin(t * 0.7f + m.id) - 0.93f) * 6;
  P.set("earL", {0, 0, -flick * 0.5f}); P.set("earR", {0, 0, flick * 0.5f});
  if (m.landT > 0) P.lift -= 0.06f * (m.landT / 0.18f);
  // anim.js: a rocking walk, a lean into turns; standing, a slow look round now and then, breathing
  P.roll += std::sin(ph) * 0.035f * a + rigTurnLean(m, 0.06f);
  P.lift += std::fabs(std::cos(ph)) * 0.015f * a;
  if (!(m.grazeT > 0)) P.at("head").y += std::sin(t * 0.33f + m.id) * 0.12f * (1 - a);
  P.at("body").z += std::sin(t * 1.1f + m.id) * 0.012f * (1 - a);
  // the head holds steady while the body rocks under it
  { vec3& h = P.at("head"); const vec3 bd = P.at("body"); h.x -= bd.x + 0.7f * P.pitch; h.z -= bd.z + 0.7f * P.roll; }
}

static void animSpider(Creature& m, const RigModel& d, Pose& P) {
  float a = m.walkAmt, ph = m.walk * 1.6f, t = age(m);
  float sink = 0;   // how far the body is let down to put the feet on the ground (model units)
  for (size_t i = 0; i < d.parts.size(); i++) {
    const RigPart& p = d.parts[i];
    if (p.role != "sleg") continue;
    float off = ((p.idx % 2 == 0) == (p.side > 0)) ? 0 : PI;
    float s = std::sin(ph + off + p.idx * 0.35f), c = std::cos(ph + off + p.idx * 0.35f);
    const float side = p.side ? (float)p.side : 1.f;
    const int si = d.find("sshin" + p.name.substr(4));
    // the feet on the ground (they had stood a third of a block up, the Broodmother's half a block: the shins slanted out
    // from knees raised too high to reach down): the knee kept at its rest height, the shin hanging down with a spider's
    // splay, and the body let down the little that's left (sink, below) (this model's own lengths: every spider and its variants)
    float legZ = p.rest.z, shinZ = si >= 0 ? d.parts[si].rest.z : 0.f;
    if (si >= 0) {
      const RigPart& sh = d.parts[si];
      float hipY = p.pivot.y; for (int q = p.parent; q >= 0; q = d.parts[q].parent) hipY += d.parts[q].pivot.y;
      const float thigh = std::fabs(sh.pivot.x), shin = -sh.min.y;
      if (thigh > 1e-3f && shin > 1e-3f) {
        const float SPLAY = 0.22f;
        float alpha = std::fabs(p.rest.z);
        const float reach = std::asin(clampv((shin * std::cos(SPLAY) - hipY) / thigh, -1.f, 1.f));   // the knee that just reaches
        alpha = std::min(alpha, std::max(reach, 0.f) + 0.6f);
        if (reach > alpha) alpha = reach;
        legZ = side * alpha; shinZ = -legZ + side * SPLAY;
        sink = std::max(sink, hipY + thigh * std::sin(alpha) - shin * std::cos(SPLAY));
      }
    }
    const float lift = std::max(0.f, c) * a;
    P.atI((int)i) = vec3(0, s * 0.38f * a * side, legZ - p.rest.z + lift * 0.35f * side);
    if (si >= 0) P.atI(si) = vec3(0, 0, shinZ - d.parts[si].rest.z - lift * 0.2f * side);
  }
  P.set("abdomen", {std::sin(t * 2.2f) * 0.04f, std::sin(ph) * 0.05f * a, 0});
  P.set("head", {m.headPitch * 0.6f, m.headYawRel * 0.5f, 0});
  {   // (never so far that the body, a tail or claws, go into the ground: the lowest of the other parts at rest)
    float clear = 1e9f;
    for (size_t i = 0; i < d.parts.size(); i++) {
      const RigPart& q = d.parts[i];
      if (q.role == "sleg" || q.role == "sshin" || q.glow) continue;
      bool leg = false; for (int u = q.parent; u >= 0; u = d.parts[u].parent) if (d.parts[u].role == "sleg" || d.parts[u].role == "sshin") { leg = true; break; }
      if (leg) continue;
      float y = q.pivot.y + q.min.y; for (int u = q.parent; u >= 0; u = d.parts[u].parent) y += d.parts[u].pivot.y;
      clear = std::min(clear, y);
    }
    if (clear < 1e8f) sink = std::min(sink, std::max(0.f, clear - 0.01f));
  }
  P.lift = std::fabs(std::sin(ph * 2)) * 0.02f * a - sink * d.scale;
  if (!m.onGround && !m.climbing && !m.ghost) for (size_t i = 0; i < d.parts.size(); i++) if (d.parts[i].role == "sleg") P.atI((int)i) = vec3(0, 0, -0.25f * d.parts[i].side);
}

static void animBird(Creature& m, const RigModel& d, Pose& P) {
  float a = m.walkAmt, ph = m.walk * 1.4f, t = age(m);
  bool air = inAir(m);
  P.set("legL", {std::sin(ph) * 0.9f * a, 0, 0}); P.set("legR", {-std::sin(ph) * 0.9f * a, 0, 0});
  if (air) { P.set("legL", {-1.1f, 0, 0}); P.set("legR", {-1.1f, 0, 0}); P.set("tailP", {-0.15f, 0, 0}); }   // tucked back; the tail out behind
  // in the air the wings are spread out level and beat about it (they hung at the sides and swung only part way out,
  // through the body on the upstroke); gliding down they're held out, barely moving. The body tips forward into the
  // flight and the legs tuck back under the tail (they dangled as if perched).
  float flap;
  if (air) {
    const bool glide = m.vel.y < -1.2f;
    const float beat = std::sin(t * (glide ? 6.f : 24.f) + m.id);
    flap = 1.45f + beat * (glide ? 0.12f : 0.62f);
    const float fwd = clampv(std::hypot(m.vel.x, m.vel.z) / 3.f, 0.f, 1.f);
    P.pitch = -(0.25f + 0.45f * fwd) + clampv(m.vel.y * 0.08f, -0.25f, 0.25f);
    P.lift = beat * 0.04f * (glide ? 0.2f : 1.f);   // (each downstroke lifts it a little)
  } else flap = 0.04f + (m.flutterT > 0 ? std::sin(t * 40) * 0.4f : 0);
  P.set("wingR", {0, 0, -flap}); P.set("wingL", {0, 0, flap});
  float peck = m.peckT > 0 ? std::sin(m.peckT / 0.35f * PI) : 0;
  P.set("head", {m.headPitch - peck * 0.9f, m.headYawRel, 0});
  P.headShift = std::sin(ph * 2) * 0.03f * a;
  // anim.js: a waddle, and the wings shuffled now and then
  P.roll += std::sin(ph) * 0.09f * a;
  if (m.onGround && P.any("wingR")) { float sh = std::max(0.f, std::sin(t * 0.9f + m.id) - 0.96f) * 8; P.at("wingR").z -= sh * 0.3f; P.at("wingL").z += sh * 0.3f; }
}

static void animPod(Creature& m, const RigModel& d, Pose& P) {
  float a = m.walkAmt, ph = m.walk, t = age(m);
  // a pace, each side's feet together: its block feet stand so close front to back that a trot (each foot against the
  // other on its side) swung them through each other mid-step
  for (size_t i = 0; i < d.parts.size(); i++) { const RigPart& p = d.parts[i]; if (p.role == "qleg") { float off = p.side > 0 ? 0 : PI; P.atI((int)i) = vec3(std::sin(ph + off) * 0.8f * a, 0, 0); } }
  P.set("body", {0, 0, std::sin(ph) * 0.06f * a});
  P.set("head", {m.headPitch * 0.6f + std::sin(t * 1.4f) * 0.03f, m.headYawRel * 0.8f, std::sin(t * 2) * 0.03f});
  P.set("crown", {0, t * 0.6f, 0});
  P.lift = std::fabs(std::sin(ph)) * 0.03f * a;
}

static void animFish(Creature& m, const RigModel& d, Pose& P) {
  float t = age(m) + m.id * 0.37f, sp = clampv(m.speedNow / 3, 0.f, 1.f); bool out = !m.inWater && !m.ghost && m.onGround;
  float f = out ? 16 : 5 + sp * 9;
  P.set("body", {0, std::sin(t * f) * (0.06f + sp * 0.1f), 0});
  P.set("tail", d.flukes ? vec3(std::sin(t * f * 0.6f + 1) * (0.35f + sp * 0.3f), 0, 0) : vec3(0, std::sin(t * f + 1) * (0.35f + sp * 0.35f), 0));
  P.set("finL", {0, 0, -0.35f - std::sin(t * 5) * 0.25f}); P.set("finR", {0, 0, 0.35f + std::sin(t * 5) * 0.25f});
  if (out && !d.flukes) { P.roll = PI / 2; P.at("body").y += std::sin(t * 22) * 0.35f; }
  P.pitch = m.swimPitch;
  // aquatic.js: on their side the whole time they're out
  if (m.inWater || m.ghost) return;
  float weak = clampv(1 - m.dryT / 14, 0.2f, 1.f), fl = m.flopT > 0 ? m.flopT / 0.35f : 0; float side = m.flopSide ? (float)m.flopSide : 1.f;
  if (!d.flukes) { P.roll = side * PI / 2; P.set("body", {0, std::sin(t * 22) * 0.35f * weak + fl * 0.4f * side, 0}); P.set("tail", {0, std::sin(t * 22 + 1) * 0.6f * weak, 0}); }
  else { P.pitch = -fl * 0.35f; P.set("tail", {std::sin(t * 10) * 0.5f * weak, 0, 0}); }
}

static void animSquid(Creature& m, const RigModel& d, Pose& P) {   // aquatic.js: point the way you swim
  // (a jelly that floats in the air, the hydrogen jellyfish and its kin, is never in water: it floats as one swims, not
  // stranded on its side; and a jelly keeps its bell up, leaning only a little into its drift, where a squid swims nose-first)
  const bool floater = m.T && (m.T->fly > 0 || m.T->ai == "flyer" || m.T->flyer || m.T->floaty);
  const bool jelly = m.T && (m.T->model == "hydrogen_jellyfish" || m.T->model == "cubozoa");
  float t = age(m) + m.id; bool wet = m.inWater || m.ghost || floater;
  float now = age(m), dt = m.life.sqAge < 0 ? 0 : clampv(now - m.life.sqAge, 0.f, 0.1f); m.life.sqAge = now;
  if (wet) {
    float hs = m.speedNow, vy = m.vel.y, s = std::hypot(hs, vy);
    float k = clampv((s - 0.2f) / 0.9f, 0.f, 1.f), rest = 0.18f + std::sin(t * 0.37f) * 0.12f;
    float want = rest + (std::atan2(hs, vy) - rest) * k;
    if (jelly) want = clampv(want, 0.f, 0.35f);   // (bell up: a lean of at most 20 degrees into the drift)
    if (m.life.tilt < 0) m.life.tilt = rest;
    m.life.tilt += (want - m.life.tilt) * std::min(1.f, dt * 2.2f);
    float dy = std::atan2(std::sin(m.yaw - m.life.sqYaw), std::cos(m.yaw - m.life.sqYaw)); m.life.sqYaw = m.yaw;
    float turn = dt > 0 ? clampv(dy / dt, -3.f, 3.f) : 0;
    m.life.sqRoll += ((-turn * 0.35f + std::sin(t * 0.23f) * 0.25f) - m.life.sqRoll) * std::min(1.f, dt * 1.5f);
    float pulse = (std::sin(t * 2.6f) + 1) / 2, open = (0.1f + pulse * 0.55f) * (1 - 0.45f * k);
    for (int i = 0; i < 8; i++) { float a = i / 8.f * TAU, wob = std::sin(t * 3.1f + i * 1.7f) * 0.06f; P.set("tent" + std::to_string(i), {-open * std::sin(a) + wob, 0, open * std::cos(a) + wob}); }
    P.pitch = -m.life.tilt; P.roll = m.life.sqRoll;
    if (jelly) { P.roll *= 0.3f; P.lift = (pulse - 0.5f) * 0.12f; }   // (a jelly rises a little on each beat of its bell)
    return;
  }
  m.life.tilt = 0; m.life.sqRoll = 0;
  float side = m.flopSide ? (float)m.flopSide : 1.f, weak = clampv(1 - m.dryT / 16, 0.15f, 1.f), fl = m.flopT > 0 ? m.flopT / 0.35f : 0;
  P.roll = side * (PI / 2 - fl * 0.5f); P.lift = -12 * RPX * d.scale + fl * 0.05f;
  for (int i = 0; i < 8; i++) { float a = i / 8.f * TAU, w = std::sin(t * (5 + i * 0.4f) + i * 1.3f) * 0.35f * weak; P.set("tent" + std::to_string(i), {-0.15f * std::sin(a) + w, std::cos(t * 3 + i) * 0.2f * weak, 0.15f * std::cos(a) + w * 0.6f}); }
}

static void animBat(Creature& m, const RigModel& d, Pose& P) {
  float t = age(m) + m.id;
  if (m.roosting) {
    P.pitch = PI; P.lift = (d.hipY * 2) * RPX * d.scale;
    P.set("wingR", {0, -1.35f, 0}); P.set("wingL", {0, 1.35f, 0}); P.set("wingR2", {0, -1.5f, 0}); P.set("wingL2", {0, 1.5f, 0});
    P.set("head", {std::sin(t * 0.7f) * 0.1f, 0, 0});
    return;
  }
  float flap = std::sin(t * 26);
  P.pitch = -1.1f + m.vel.y * 0.05f;
  P.set("wingR", {0, flap * 0.9f - 0.15f, 0}); P.set("wingL", {0, -flap * 0.9f + 0.15f, 0});
  P.set("wingR2", {0, flap * 0.55f, 0}); P.set("wingL2", {0, -flap * 0.55f, 0});
  P.set("head", {0.9f, 0, 0}); P.set("earL", {0, 0, -0.2f}); P.set("earR", {0, 0, 0.2f});
}
static void animBee(Creature& m, const RigModel& d, Pose& P) {
  float t = age(m) + m.id, buzz = std::fabs(std::sin(t * 70));
  P.set("wingR", {0, 0, -0.15f - buzz * 0.8f}); P.set("wingL", {0, 0, 0.15f + buzz * 0.8f});
  P.lift = m.onGround ? 0 : std::sin(t * 5) * 0.04f;
  P.pitch = -clampv(m.speedNow * 0.08f, 0.f, 0.3f) + (m.angryT > 0 ? -0.15f : 0);
  P.set("legs", {std::sin(t * 4) * 0.12f, 0, 0});
  P.set("antL", {std::sin(t * 3) * 0.1f, 0, 0}); P.set("antR", {std::sin(t * 3 + 1) * 0.1f, 0, 0});
}
static void animTurtle(Creature& m, const RigModel& d, Pose& P) {
  float a = m.walkAmt, ph = m.walk, t = age(m) + m.id;
  if (m.inWater) {
    float s = std::sin(t * 3.2f);
    P.set("flipFR", {0, 0.3f, s * 0.55f}); P.set("flipFL", {0, -0.3f, -s * 0.55f});
    P.set("flipBR", {0, std::sin(t * 3.2f + 1) * 0.35f, 0}); P.set("flipBL", {0, -std::sin(t * 3.2f + 1) * 0.35f, 0});
    P.pitch = m.swimPitch;
  } else {
    float s = std::sin(ph * 1.4f) * a;
    P.set("flipFR", {0, s * 0.55f, 0}); P.set("flipFL", {0, s * 0.55f, 0}); P.set("flipBR", {0, -s * 0.35f, 0}); P.set("flipBL", {0, -s * 0.35f, 0});
    P.roll = std::sin(ph * 1.4f) * 0.05f * a;
  }
  P.set("head", {m.headPitch * 0.6f + std::sin(t * 0.8f) * 0.04f, m.headYawRel * 0.7f, 0});
}
static void animFrog(Creature& m, const RigModel& d, Pose& P) {
  float t = age(m) + m.id; bool air = inAir(m);
  if (air) { P.set("legBL", {-1.25f, 0, 0}); P.set("legBR", {-1.25f, 0, 0}); P.set("legFL", {0.9f, 0, 0}); P.set("legFR", {0.9f, 0, 0}); P.pitch = clampv(m.vel.y * 0.07f, -0.45f, 0.45f); }
  else if (m.inWater) { float k = std::fabs(std::sin(t * 5)); P.set("legBL", {-k * 1.1f, 0, 0}); P.set("legBR", {-k * 1.1f, 0, 0}); P.set("legFL", {0.5f, 0, 0}); P.set("legFR", {0.5f, 0, 0}); }
  else { float a = m.walkAmt; P.set("legFL", {std::sin(m.walk) * 0.4f * a, 0, 0}); P.set("legFR", {-std::sin(m.walk) * 0.4f * a, 0, 0}); }
  float croak = m.croakT > 0 ? std::sin(m.croakT / 0.6f * PI) : 0;
  P.set("throat", {0, 0, 0}); P.headShift = 0;
  P.set("head", {m.headPitch * 0.3f + croak * 0.25f, m.headYawRel * 0.5f, 0});
  P.lift += std::sin(t * 3) * 0.003f;
}

// ------------------------------------------------------------------ RIG_POST
// nether2.js / aether.js RIG_ANIM: a ghast's tentacles, an aerwhale's tail and fins, a zephyr's puffs, an aechor plant's strike
static void animRealm(Creature& m, const RigModel& d, Pose& P) {
  const std::string& k = d.rig;
  float t = m.age;
  if (k == "ghast") {
    float shoot = m.data.value("chargeT", 0.f) > 0 ? 1.f : 0.f;
    for (int i = 0; i < 9; i++) P.set("tent" + std::to_string(i), {std::sin(t * 1.9f + i * 1.3f) * 0.28f - shoot * 0.2f, 0, std::cos(t * 1.4f + i * 0.9f) * 0.18f});
    P.lift = std::sin(t * 1.1f) * 0.06f;
  } else if (k == "shulker") {
    float open = m.data.value("openK", 0.f);
    P.set("lid", {-open * 0.55f, 0, 0});
    P.set("head", {0, m.headYawRel * 0.6f, 0});
  } else if (k == "aerwhale") {
    t += m.id * 1.3f;
    float sw = t * 1.1f * (m.hurtTime > 0 ? 2.2f : 1.f);
    P.set("tail1", {std::sin(sw) * 0.16f, 0, 0}); P.set("tail2", {std::sin(sw - 0.8f) * 0.28f, 0, 0}); P.set("fluke", {std::sin(sw - 1.6f) * 0.35f, 0, 0});
    P.set("finR", {0, 0.1f, 0.2f + std::sin(t * 0.8f) * 0.22f}); P.set("finL", {0, -0.1f, -0.2f - std::sin(t * 0.8f) * 0.22f});
    P.set("head", {std::sin(sw + 0.5f) * 0.03f, 0, 0});
  } else if (k == "zephyr") {
    t += m.id * 0.9f;
    float c = m.puffed ? 1.f : 0.f;
    P.set("pTop", {std::sin(t * 1.3f) * 0.08f, 0, std::sin(t * 1.1f) * 0.06f}); P.set("pTop2", {0, t * 0.4f, std::sin(t * 1.7f) * 0.1f});
    P.set("pR", {0, 0, std::sin(t * 1.5f) * 0.12f + c * 0.25f}); P.set("pL", {0, 0, -std::sin(t * 1.5f + 1) * 0.12f - c * 0.25f});
    P.set("pBack", {std::sin(t * 1.2f) * 0.1f, 0, 0}); P.set("pLow", {0, std::sin(t * 0.7f) * 0.2f, 0});
    P.set("core", {-m.headPitch * 0.3f - c * 0.12f, 0, 0});
    P.lift = std::sin(t * 1.6f) * 0.08f + c * 0.05f;
  } else if (k == "aechor") {
    t += m.id;
    for (int i = 0; i < 5; i++) P.set("leaf" + std::to_string(i), {0, 0, std::sin(t * 1.2f + i) * 0.05f});
    float strike = m.swingT > 0 ? std::sin(std::min(1.f, m.swingT / 0.3f) * PI) : 0;
    P.set("stem", {std::sin(t * 0.9f) * 0.05f - strike * 0.25f, 0, std::sin(t * 0.7f) * 0.04f});
    P.set("head", {-m.headPitch * 0.7f - strike * 0.3f, m.headYawRel, 0});
    for (int i = 0; i < 4; i++) P.set("pet" + std::to_string(i), {std::sin(t * 2 + i) * 0.08f, 0, 0});
  }
}

static void postSit(Creature& m, const RigModel& d, Pose& P) {
  if (m.sleeping) {
    P.lift -= d.legH * RPX * 0.85f;
    P.set("legFL", {1.45f, 0, 0}); P.set("legFR", {1.45f, 0, 0}); P.set("legBL", {-1.45f, 0, 0}); P.set("legBR", {-1.45f, 0, 0});
    P.set("head", {-0.15f, 0.5f, 0}); P.set("tail", {0, 1.2f, 0});
    return;
  }
  if (!m.sitting) return;
  float k = 0.5f;
  P.pitch += k; P.lift += d.bodyLen * 0.5f * RPX * std::sin(k) * 0.55f;
  P.set("legFL", {-k, 0, 0}); P.set("legFR", {-k, 0, 0}); P.set("legBL", {1.15f, 0, 0}); P.set("legBR", {1.15f, 0, 0});
  P.set("shinBL", {-1.2f, 0, 0}); P.set("shinBR", {-1.2f, 0, 0});
  if (P.any("head")) P.at("head").x -= k;
}
static void applyPost(Creature& m, const RigModel& d, Pose& P) {
  const std::string& post = d.post;
  float t = age(m);
  if (post == "sit") postSit(m, d, P);
  else if (post == "ram") { if (m.ramming) P.at("head").x -= 0.75f; postSit(m, d, P); }
  else if (post == "bear") {
    if (m.rearT <= 0) return;
    float k = std::min(1.f, m.rearT * 3) * 1.05f;
    P.pitch += k; P.lift += (d.bodyLen ? d.bodyLen : 20) * 0.5f * RPX * std::sin(k) * 0.9f;
    float paw = -k + 0.5f + std::sin(t * 9) * 0.25f;
    P.set("legFL", {paw, 0, 0}); P.set("legFR", {paw, 0, 0}); P.set("legBL", {-k, 0, 0}); P.set("legBR", {-k, 0, 0});
    if (P.any("head")) P.at("head").x -= k * 0.8f;
  } else if (post == "swimTuck") {
    if (m.playDead) { P.roll = PI; return; }
    if (!m.inWater) return;
    float tt = t + m.id;
    P.set("legFL", {-1.3f, 0, -0.4f}); P.set("legFR", {-1.3f, 0, 0.4f}); P.set("legBL", {-1.3f, 0, -0.3f}); P.set("legBR", {-1.3f, 0, 0.3f});
    P.set("tail", {0, std::sin(tt * 7) * 0.55f, 0}); P.set("body", {0, std::sin(tt * 7 - 1) * 0.08f, 0});
    P.pitch = m.swimPitch;
  } else if (post == "fan") {
    float k = m.displayT > 0 ? std::min(1.f, m.displayT * 3) : 0;
    P.set("fan", {-k * 1.25f, 0, 0});
    if (k) { P.set("wingR", {0, 0, -0.35f * k}); P.set("wingL", {0, 0, 0.35f * k}); }
  } else if (post == "perch") {
    if (m.dancing) { P.at("head").x += std::sin(t * 12) * 0.3f; P.roll = std::sin(t * 6) * 0.15f; }
  } else if (post == "slither") {
    float tt = t * (m.speedNow > 0.2f ? 9 : 2.5f) + m.id, a = m.coiled ? 0.9f : m.speedNow > 0.2f ? 0.45f : 0.18f;
    for (int i = 1; i <= 8; i++) P.set("seg" + std::to_string(i), {0, std::sin(tt - i * 0.9f) * a, 0});
    if (m.striking > 0) P.set("head", {-0.5f, 0, 0});
    if (m.rattling) P.set("rattle", {0, std::sin(t * 60) * 0.4f, 0});
  } else if (post == "sting") {
    float k = m.striking > 0 ? 1 : 0;
    for (int i = 1; i <= 5; i++) P.set("tail" + std::to_string(i), {-0.15f * k - std::sin(t * 2 + i) * 0.04f, 0, 0});
    P.set("sting", {k * -0.9f, 0, 0});
    P.set("clawR", {0, std::sin(t * 3) * 0.15f, 0}); P.set("clawL", {0, -std::sin(t * 3) * 0.15f, 0});
  } else if (post == "drift") {
    float tt = t + m.id;
    P.lift = std::sin(tt * 1.6f) * 0.12f;
    P.set("armR", {std::sin(tt * 1.3f) * 0.2f + (m.swingT > 0 ? -0.8f : 0), 0, 0}); P.set("armL", {std::sin(tt * 1.3f + 1) * 0.2f + (m.swingT > 0 ? -0.8f : 0), 0, 0});
    P.set("hem", {std::sin(tt * 2.2f) * 0.12f, 0, std::sin(tt * 1.7f) * 0.1f});
  } else if (post == "orbit") {
    float tt = t * 2 + m.id;
    P.lift = std::sin(tt * 0.8f) * 0.1f;
    for (int i = 0; i < 6; i++) P.set("rod" + std::to_string(i), {std::sin(tt + i) * 0.25f, tt * 0.6f, std::cos(tt + i) * 0.25f});
  } else if (post == "fuse") {
    float k = clampv(m.fuse / 1.5f, 0.f, 1.f), tt = t + m.id;
    P.set("jaw", {-(0.08f + k * 0.75f) - std::sin(tt * 2) * 0.03f, 0, 0});
    for (int i = 0; i < 5; i++) P.set("frond" + std::to_string(i), {std::sin(tt * 1.3f + i) * 0.08f + k * 0.4f * std::cos(i / 5.f * TAU + 0.3f), 0, k * std::sin(tt * 40 + i) * 0.15f});
  }
}

// ------------------------------------------------------------------ rigs2.js: more life in every creature
static bool isRester(const std::string& t) {
  static const std::set<std::string> S = {"cow", "sheep", "pig", "horse", "donkey", "llama", "camel", "goat", "deer", "boar", "wolf", "fox", "snow_fox", "cat", "ocelot",
    "lion", "lioness", "tiger", "panther", "snow_leopard", "brown_bear", "polar_bear", "panda", "mooshroom", "turkey", "armadillo"};
  if (S.count(t)) return true;
  const json& m = reg().mobs.contains(t) ? reg().mobs[t] : json();   // (data/mobs.json "rests": the new ones, tools/port/new_mobs.py)
  return m.is_object() && m.value("rests", false);
}
static bool isShaker(const std::string& t) {
  static const std::set<std::string> S = {"wolf", "fox", "snow_fox", "cat", "ocelot", "lion", "lioness", "tiger", "panther", "snow_leopard", "brown_bear", "polar_bear", "werewolf", "raccoon", "sheep", "goat"};
  return S.count(t) > 0;
}
static void rigLife(Creature& m, const RigModel& d, Pose& P) {
  RigLife& L = m.life;
  float t = m.age;
  if (!L.init) { L.init = true; L.lifeT = t; L.yaw = m.yaw; L.ear = 1 + frand() * 4; }
  float dt = clampv(t - L.lifeT, 0.f, 0.1f); L.lifeT = t;
  const std::string& kind = d.rig;
  float a = m.walkAmt, ph = m.walk;
  bool dead = m.deathTime > 0;
  float dyaw = wrapAngle(m.yaw - L.yaw); L.yaw = m.yaw;
  if (dt > 0) {
    L.turn += (clampv(dyaw / dt, -5.f, 5.f) - L.turn) * std::min(1.f, dt * 6);
    float sp = m.speedNow; L.acc += (clampv((sp - L.sp) / dt, -12.f, 12.f) - L.acc) * std::min(1.f, dt * 4); L.sp = sp;
  }
  bool ground = m.onGround || m.ghost;
  if (!dead && ground && (kind == "quad" || kind == "biped" || kind == "pod" || kind == "bird")) {
    float sp = clampv(m.speedNow / 4, 0.f, 1.f);
    P.roll += -L.turn * 0.05f * sp;
    if (kind == "quad") P.pitch += -clampv(L.acc, -6.f, 6.f) * 0.012f;
  }
  {   // tails: a spring that swings out against the turn; a wag for a pet near its owner
    float want = L.turn * 0.22f;
    L.tailV += ((want - L.tail) * 40 - L.tailV * 7) * dt; L.tail += L.tailV * dt;
    float wag = !m.owner.empty() && !dead && m.data.value("ownerNear", false) ? std::sin(t * 14) * 0.45f : 0;
    for (size_t i = 0; i < d.parts.size(); i++) if (d.parts[i].role == "tail" || d.parts[i].name == "tail") P.atI((int)i).y += clampv(L.tail, -0.9f, 0.9f) + wag;
  }
  L.ear -= dt;
  if (L.ear <= 0) { L.ear = 1.5f + frand() * 5; L.earK = 1; L.earSide = frand() < 0.5f ? 1 : -1; }
  L.earK = std::max(0.f, L.earK - dt * 6);
  {
    float tw = std::sin(L.earK * PI) * 0.6f, back = m.hurtTime > 0 || m.angryT > 0 ? -0.5f : 0;
    for (size_t i = 0; i < d.parts.size(); i++) if (d.parts[i].role == "ear") { int s = d.parts[i].name.back() == 'L' ? -1 : 1; P.atI((int)i) += vec3(back, 0, s * (L.earSide == s ? tw : tw * 0.2f)); }
  }
  bool resty = isRester(m.type) && kind == "quad" && !dead && !m.riddenBy && !m.baby;
  if (resty && a < 0.05f && ground && !m.inWater && m.hurtTime <= 0 && !(m.grazeT > 0)) L.idle += dt; else L.idle = 0;
  float wantRest = L.idle > 14 || (m.sitting && !m.owner.empty() && m.stay && isRester(m.type) && d.post.empty()) ? 1.f : 0.f;
  L.rest += (wantRest - L.rest) * std::min(1.f, dt * (wantRest ? 1.5f : 6));
  if (L.rest > 0.01f && kind == "quad") {
    float k = L.rest * L.rest * (3 - 2 * L.rest);
    // lying down: the belly on the ground (its whole leg's height, at the animal's size: the big ones, an elephant, sank
    // only half way and stood on splayed legs), each leg folded flat under it, the shin doubled back along the upper leg
    // (it had swung down again and stuck out through the ground), forelegs tucked back, hind legs forward
    P.lift += -d.legH * RPX * d.scale * 0.88f * k;
    for (size_t i = 0; i < d.parts.size(); i++) {
      const RigPart& p = d.parts[i];
      if (p.role == "qleg") P.atI((int)i) += vec3((p.front ? -1.5f : 1.5f) * k, 0, p.side * 0.12f * k);
      else if (p.role == "qshin") P.atI((int)i) += vec3((p.front ? 2.75f : -2.75f) * k, 0, 0);
    }
    P.add("head", 0.15f * k + std::sin(t * 0.5f) * 0.05f * k, 0, std::sin(t * 0.3f) * 0.08f * k);
  }
  {   // in the water: a land animal floats low (the surface height comes from the sim: data.surf)
    float want = 0;
    if (m.inWater && !m.T->swims && !dead && m.data.contains("surf")) {
      float surf = m.data["surf"].get<float>();
      float H = d.height * RPX * d.scale * (m.baby ? 0.55f : 1);
      float frac = kind == "quad" ? 0.6f : kind == "biped" ? 0.74f : kind == "bird" ? 0.32f : kind == "spider" ? 0.7f : 0.5f;
      want = std::min(0.f, surf - (m.pos.y + frac * H)) + std::sin(t * 3.1f + m.id) * 0.025f;
    }
    L.sink += (want - L.sink) * std::min(1.f, dt * 5);
    if (std::fabs(L.sink) > 0.002f) P.lift += L.sink;
  }
  if (m.inWater && !m.T->swims && !dead) {   // swimming: land animals paddle, heads up; people-shaped things tread water
    if (kind == "quad") {
      P.pitch += -0.22f;
      for (size_t i = 0; i < d.parts.size(); i++) { const RigPart& p = d.parts[i]; if (p.role == "qleg") { float off = (p.front == (p.side > 0)) ? 0 : PI; P.atI((int)i) = vec3(std::sin(t * 9 + off) * 0.7f, 0, 0); } }
      P.add("head", -0.35f, 0, 0);
    } else if (kind == "biped") {
      for (int s = 0; s < 2; s++) { float sg = s == 0 ? 1.f : -1.f; std::string S = s == 0 ? "L" : "R";
        P.set("leg" + S, {std::sin(t * 7 + (sg > 0 ? 0 : PI)) * 0.5f, 0, 0}); P.set("arm" + S, {0.4f + std::sin(t * 3.5f) * 0.25f, 0, sg * (1.1f + std::sin(t * 3.5f) * 0.4f)}); }
      P.add("head", -0.25f, 0, 0);
    } else if (kind == "bird") {
      for (size_t i = 0; i < d.parts.size(); i++) { const RigPart& p = d.parts[i]; if (p.name.find("leg") != std::string::npos || p.name.find("Leg") != std::string::npos) P.atI((int)i) = vec3(std::sin(t * 8 + (p.side > 0 ? 0 : PI)) * 0.6f, 0, 0); }
    } else if (kind == "spider") {
      for (size_t i = 0; i < d.parts.size(); i++) { const RigPart& p = d.parts[i]; if (p.role == "sleg") P.atI((int)i) += vec3(0, std::sin(t * 10 + p.idx) * 0.25f, -0.2f * (p.side ? p.side : 1)); }
    }
  }
  if (isShaker(m.type)) { if (m.inWater) L.wet = true; else if (L.wet && ground) { L.wet = false; L.shake = 1.1f; } }
  if (L.shake > 0) { L.shake -= dt; float k = std::min(1.f, L.shake * 2); P.roll += std::sin(t * 38) * 0.22f * k; P.add("head", 0, 0, std::sin(t * 38 + 1) * 0.35f * k); }
  if (m.hurtTime > 0 && !dead) {   // a flinch when hit
    // strongest at the moment of the blow, one rebound, gone by 0.35 s; each hit throws the head its own way
    const float u = 1 - clampv(m.hurtTime / 0.35f, 0.f, 1.f), k = (1 - u) * std::cos(1.6f * PI * u);
    const float side = seed01(m.id, (int)((m.age - (0.35f - m.hurtTime)) * 4)) > 0.5f ? 1.f : -1.f;   // (the same throughout one flinch)
    P.pitch += 0.12f * k * (kind == "quad" ? -1 : 1);
    P.add("head", -0.3f * k, 0.35f * side * k, 0.2f * side * k);
    if (kind == "biped") {
      P.add("armR", 0, 0, 0.4f * k); P.add("armL", 0, 0, -0.4f * k); P.add("body", 0.18f * k, 0.15f * side * k, 0);
      P.add("legR", -0.25f * std::max(0.f, k), 0, 0); P.add("legL", -0.25f * std::max(0.f, k), 0, 0);   // (the knees give)
    }
  }
  if (kind == "biped" && (m.T->family == "ghoul" || m.type == "ghoul") && !dead) {   // the shamble
    P.roll += std::sin(ph) * 0.07f * a;
    P.add("head", std::sin(t * 0.9f + m.id) * 0.06f, 0, std::sin(t * 0.6f + m.id) * 0.18f);
    if (P.any("shinR")) P.at("shinR").x *= 0.45f;
    P.add("body", 0.06f, 0, 0);
  }
  if (m.type == "skeleton" || m.type == "stray") {
    float r = std::max(0.f, std::sin(t * 0.8f + m.id) - 0.94f) * 12;
    if (r > 0) { P.add("head", 0, std::sin(t * 60) * 0.06f * r, std::sin(t * 47) * 0.05f * r); P.add("armL", 0, 0, std::sin(t * 53) * 0.05f * r); }
  }
  if (kind == "bird" && !dead && P.any("head")) {   // quick, jerky looks
    if (t > L.lookT) { L.lookT = t + 0.3f + frand() * 1.2f; L.look = (frand() - 0.5f) * 1.2f; L.cock = (frand() - 0.5f) * 0.5f; }
    if (!m.lookAt || a > 0.3f) { vec3& h = P.at("head"); h.y += L.look * (1 - a); h.z += L.cock * (1 - a); }
  }
  if (!dead && a < 0.2f && kind != "slime") P.lift += std::sin(t * 1.9f + m.id) * 0.006f;
  // weight: an attack carries the whole body into it (a lunge, then the follow-through settles), and a
  // biped standing about looks round now and then, each its own way
  if (!dead && m.swingT > 0 && (kind == "biped" || kind == "quad")) {
    const float u = clampv(1 - m.swingT / 0.3f, 0.f, 1.f), k = std::sin(u * PI), over = u > 0.6f ? std::sin((u - 0.6f) / 0.4f * PI) * 0.35f : 0;
    if (kind == "biped") { P.add("body", 0.22f * k - 0.06f * over, 0, 0); P.add("head", -0.12f * k, 0, 0); P.add("legL", -0.25f * k, 0, 0); P.add("legR", 0.2f * k, 0, 0); }
    else { P.pitch += 0.14f * k - 0.05f * over; P.add("head", 0.3f * k, 0, 0); P.lift -= 0.03f * k; }
  }
  if (!dead && kind == "biped" && a < 0.05f && ground && !m.lookAt && P.any("head")) {
    const float cyc = std::fmod(t * 0.11f + (m.id % 97) * 0.37f, 1.f);   // about every nine seconds, a slow look to one side and back
    const float e = cyc < 0.35f ? std::sin(cyc / 0.35f * PI) : 0;
    P.add("head", -0.05f * e, ((m.id >> 3) & 1 ? 1 : -1) * 0.7f * e * e, 0);
  }
  if (dead) {   // knees buckle, limbs go limp (the fall itself is in creatureBase)
    float k = clampv(m.deathTime / 0.3f, 0.f, 1.f);
    if (kind == "biped") {
      P.add("shinL", -1.2f * k, 0, 0); P.add("shinR", -1.0f * k, 0, 0); P.add("legL", 0.6f * k, 0, 0.1f * k); P.add("legR", 0.5f * k, 0, -0.1f * k);
      P.add("armR", -0.3f * k, 0, 0.7f * k); P.add("armL", -0.2f * k, 0, -0.6f * k); P.add("head", 0.45f * k, 0, 0.3f * k);
      P.lift -= 0.12f * k;
    } else if (kind == "quad") {
      for (size_t i = 0; i < d.parts.size(); i++) { const RigPart& p = d.parts[i]; if (p.role == "qleg") P.atI((int)i) += vec3((p.front ? 0.4f : -0.4f) * k, 0, p.side * 0.5f * k); }
      P.add("head", 0.5f * k, 0, 0.2f * k); P.add("tail", 0.6f * k, 0, 0);
    } else if (kind == "spider") {
      for (size_t i = 0; i < d.parts.size(); i++) { const RigPart& p = d.parts[i]; if (p.role == "sleg") P.atI((int)i).z += -p.side * 0.9f * k; if (p.role == "sshin") P.atI((int)i).z += -p.side * 1.1f * k; }
    } else if (kind == "bird") { P.add("wingR", 0, 0, -0.9f * k); P.add("wingL", 0, 0, 0.9f * k); P.add("head", 0.6f * k, 0, 0); }
  }
}

// ------------------------------------------------------------------ matrices
mat4 creatureBase(const Creature& m, bool full) {
  mat4 b(1);
  if (m.baby) b = glm::scale(b, vec3(0.55f));
  if (m.type == "wither_storm" || m.type == "wither") if (auto g = m.data.find("growS"); g != m.data.end() && g->is_number()) b = glm::scale(b, vec3(g->get<float>()));   // it grows (sim/wither.cpp stormScale)
  if (full) {
    if (m.type == "slime" || m.T->slimy) {
      float s = m.size == 1 ? 0.5f : 1, sq = m.onGround ? 1 : 1 + std::min(0.25f, std::fabs(m.vel.y) * 0.04f);
      b = glm::scale(b, vec3(s / std::sqrt(sq), s * sq, s / std::sqrt(sq)));
    }
    if (m.fuse > 0) { float s = 1 + m.fuse * 0.12f + std::sin(m.fuse * 40) * 0.015f; b = glm::scale(b, vec3(s, 1 + m.fuse * 0.05f, s)); }
  }
  b = glm::rotate(b, m.yaw, vec3(0, 1, 0));
  if (full && m.deathTime > 0 && m.state != "dying") {   // the ender dragon rises in its beam instead of toppling
    float k = clampv((m.deathTime - 0.12f) / 0.36f, 0.f, 1.f), fall = k * k;
    float bounce = m.deathTime > 0.48f ? std::sin(clampv((m.deathTime - 0.48f) / 0.16f, 0.f, 1.f) * PI) * 0.07f : 0;
    float px = -(m.w > 0 ? m.w : 0.3f);
    b = glm::translate(b, vec3(px, 0, 0)); b = glm::rotate(b, fall * PI / 2 - bounce, vec3(0, 0, 1)); b = glm::translate(b, vec3(-px, 0, 0));
  }
  if (m.hasTilt) {   // spiders on walls and ceilings
    float h = (m.h > 0 ? m.h : 1) * 0.5f;
    if (m.surfaceTilt.x) { b = glm::translate(b, vec3(0, h, 0)); b = glm::rotate(b, m.surfaceTilt.x, vec3(1, 0, 0)); b = glm::translate(b, vec3(0, -h, 0)); }
    if (m.surfaceTilt.y) { b = glm::translate(b, vec3(0, h, 0)); b = glm::rotate(b, m.surfaceTilt.y, vec3(0, 0, 1)); b = glm::translate(b, vec3(0, -h, 0)); }
  }
  return b;
}

// AnimatedPlayer-style blending for creatures: when the state changes, the part turns (and the root's lift, pitch,
// roll) ease from the pose last shown to the new one; settled in a state the pose is exactly as computed
static u32 rigStateKey(const Creature& m) {
  u32 k = 0;
  if (m.sitting) k |= 1; if (m.sleeping) k |= 2; if (m.inWater) k |= 4; if (inAir(m)) k |= 8; if (m.ramming) k |= 16; if (m.rearT > 0) k |= 32;
  if (m.striking > 0) k |= 64; if (m.coiled) k |= 128; if (m.playDead) k |= 256; if (m.curled) k |= 512; if (m.roosting) k |= 1024;
  if (m.perched) k |= 2048; if (m.dancing) k |= 4096; if (m.puffed) k |= 8192; if (m.grazeT > 0) k |= 16384;
  return k;
}
static void rigBlend(Creature& m, Pose& P) {
  RigLife& L = m.life;
  const size_t n = P.P.size();
  thread_local std::vector<vec3> cur; cur.assign(n, vec3(0));   // (no allocation per creature per frame)
  for (size_t i = 0; i < n; i++) cur[i] = P.has[i] ? P.P[i] : vec3(0);
  const vec3 cur3(P.lift, P.pitch, P.roll);
  const u32 key = rigStateKey(m);
  const bool first = L.bLast < 0 || L.bShown.size() != n || m.deathTime > 0;
  const float dt = first ? 0.f : clampv(m.age - L.bLast, 0.f, 0.1f);
  L.bLast = m.age;
  if (first) { L.bKey = key; L.bT = L.bDur = 0; L.bShown.assign(cur.begin(), cur.end()); L.bShown3 = cur3; return; }
  if (key != L.bKey) {
    const u32 ch = key ^ L.bKey;
    L.bDur = (ch & (1 | 2 | 4 | 256 | 512 | 1024)) ? 0.3f : (ch & 8) ? 0.12f : 0.18f;
    L.bKey = key; L.bT = 0; L.bFrom = L.bShown; L.bFrom3 = L.bShown3;
  } else L.bT += dt;
  if (L.bT >= L.bDur) { L.bShown.assign(cur.begin(), cur.end()); L.bShown3 = cur3; return; }
  const float u = L.bT / L.bDur, w = u * u * (3 - 2 * u);
  for (size_t i = 0; i < n; i++) {
    const vec3 v = L.bFrom[i] + (cur[i] - L.bFrom[i]) * w;
    if (v != vec3(0) || P.has[i]) { P.has[i] = 1; P.P[i] = v; }
    cur[i] = v;
  }
  const vec3 r3 = L.bFrom3 + (cur3 - L.bFrom3) * w;
  P.lift = r3.x; P.pitch = r3.y; P.roll = r3.z;
  L.bShown.assign(cur.begin(), cur.end()); L.bShown3 = r3;
}

static std::unordered_map<std::string, RigAnimFn>& rigAnims() { static std::unordered_map<std::string, RigAnimFn> m; return m; }
void registerRigAnim(const std::string& rig, RigAnimFn f) { rigAnims()[rig] = f; }
static std::unordered_map<std::string, RigAnimFn>& rigPosts() { static std::unordered_map<std::string, RigAnimFn> m; return m; }
void registerRigPost(const std::string& post, RigAnimFn f) { rigPosts()[post] = f; }

static void rigPoseImpl(Creature& m, const RigModel& M, const mat4& base);
void rigPose(Creature& m, const RigModel& M, const mat4& base) {
  if (!M.own) { rigPoseImpl(m, M, base); return; }
  std::swap(m.life, m.ownLife);   // (its own body's tail springs, blends and lying down are its own: they never fight the import's)
  rigPoseImpl(m, M, base);
  std::swap(m.life, m.ownLife);
}
static void rigPoseImpl(Creature& m, const RigModel& M, const mat4& base) {
  Pose P(M);
  const std::string& k = M.rig;
  auto custom = rigAnims().empty() ? rigAnims().end() : rigAnims().find(k);
  if (custom != rigAnims().end()) { RigAnimOut o{P.P, P.has, P.lift, P.pitch, P.roll, &P.T}; custom->second(m, M, o); }
  else if (k == "biped") animBiped(m, M, P);
  else if (k == "quad") animQuad(m, M, P);
  else if (k == "spider") animSpider(m, M, P);
  else if (k == "bird") animBird(m, M, P);
  else if (k == "pod") animPod(m, M, P);
  else if (k == "fish") animFish(m, M, P);
  else if (k == "squid") animSquid(m, M, P);
  else if (k == "bat") animBat(m, M, P);
  else if (k == "bee") animBee(m, M, P);
  else if (k == "turtle") animTurtle(m, M, P);
  else if (k == "frog") animFrog(m, M, P);
  else if (k == "ghast" || k == "aerwhale" || k == "zephyr" || k == "aechor" || k == "shulker") animRealm(m, M, P);
  if (M.pitch0) P.pitch += M.pitch0;
  if (!M.post.empty()) {
    applyPost(m, M, P);
    if (auto cp = rigPosts().find(M.post); cp != rigPosts().end()) { RigAnimOut o{P.P, P.has, P.lift, P.pitch, P.roll, &P.T}; cp->second(m, M, o); }
  }
  // the enderman: in anger the head lifts off its jaw and the mouth gapes; the jaw turns with the head
  if (int hi = M.find("head"), ji = M.find("jaw"); M.key == "enderman" && hi >= 0 && ji >= 0) {
    if (P.has[hi]) { P.has[ji] = 1; P.P[ji] = P.P[hi]; }
    if (m.angryT > 0) P.headLift = 6.f / 16;   // a pixel of dark mouth between the head and the jaw's teeth
  }
  // the enderman carrying a block (sim/world_life.h): both arms held out before it, bent a little at the elbow
  if (m.type == "enderman" && m.data.is_object() && m.data.contains("carry") && m.data["carry"].is_string())
    for (const char* a : {"armR", "armL", "foreR", "foreL"}) if (int i = M.find(a); i >= 0) {
      const bool upper = a[0] == 'a';
      P.has[i] = 1; P.P[i] = vec3(upper ? 0.7f : 0.3f, 0, 0) + (upper ? vec3(0, 0, (a[3] == 'R' ? -1.f : 1.f) * 0.06f) : vec3(0));
    }
  if (!k.empty()) rigLife(m, M, P);
  rigBlend(m, P);
  mat4 root = base;
  if (P.lift) root = glm::translate(root, vec3(0, P.lift, 0));
  if (M.scale != 1) root = glm::scale(root, vec3(M.scale));
  if (P.pitch) { float hy = M.hipY * RPX; root = glm::translate(root, vec3(0, hy, 0)); root = glm::rotate(root, P.pitch, vec3(1, 0, 0)); root = glm::translate(root, vec3(0, -hy, 0)); }
  if (P.roll) { float ry = (M.hasRollY ? M.rollY : M.hipY) * RPX; root = glm::translate(root, vec3(0, ry, 0)); root = glm::rotate(root, P.roll, vec3(0, 0, 1)); root = glm::translate(root, vec3(0, -ry, 0)); }
  m.mats.assign(M.parts.size(), mat4(0));
  // old-style models (no rig): legs swing, heads look (entities.js draws)
  float sw = std::sin(m.walk) * 0.7f * m.walkAmt;
  for (size_t i = 0; i < M.parts.size(); i++) {
    const RigPart& part = M.parts[i];
    if (m.lost.count(part.name)) continue;
    const mat4* parent = part.parent >= 0 ? &m.mats[part.parent] : &root;
    if ((*parent)[3][3] == 0) continue;
    mat4 mm = glm::translate(*parent, part.pivot + P.T[i] + (part.name == "head" ? vec3(0, P.headLift, -P.headShift) : vec3(0)));
    vec3 r = P.has[i] ? P.P[i] : vec3(0);
    float rx = part.rest.x + r.x, ry = part.rest.y + r.y, rz = part.rest.z + r.z;
    if (k.empty()) { rx += part.swing * sw + part.look * clampv(m.headPitch, -0.6f, 0.6f); }
    if (M.zyx) {   // (the imported models' order)
      if (rz) mm = glm::rotate(mm, rz, vec3(0, 0, 1));
      if (ry) mm = glm::rotate(mm, ry, vec3(0, 1, 0));
      if (rx) mm = glm::rotate(mm, rx, vec3(1, 0, 0));
    } else {
    if (ry) mm = glm::rotate(mm, ry, vec3(0, 1, 0));
    if (rx) mm = glm::rotate(mm, rx, vec3(1, 0, 0));
    if (rz) mm = glm::rotate(mm, rz, vec3(0, 0, 1));
    }
    m.mats[i] = mm;
  }
  // the cinder wisp (a blaze): twelve rods in three rings, each ring turning as one group and the next
  // ring the other way. A whirlwind keeps the old rod-by-rod spin so it stays a column, not a blaze.
  if (M.post == "orbit") {
    int rods = 0;
    for (const RigPart& p : M.parts) if (p.role == "rod") rods++;
    const bool rings = rods >= 12;
    float tt = m.age + m.id * 0.37f;
    for (size_t i = 0; i < M.parts.size(); i++) {
      const RigPart& part = M.parts[i];
      if (part.role != "rod" || m.lost.count(part.name)) continue;
      bool upper = rings ? ((part.idx / 4) % 2 != 0) : (part.idx % 2 != 0);
      float a0 = std::atan2(part.pivot.z, part.pivot.x), r = std::hypot(part.pivot.x, part.pivot.z) * 1.25f;
      float a = a0 + (upper ? -1.f : 1.f) * tt * 1.8f;
      float bob = std::sin(tt * 2.6f + part.idx * 1.3f) * 0.08f + (upper ? 0.05f : -0.1f);
      mat4 mm = glm::translate(root, vec3(std::cos(a) * r, part.pivot.y + bob, std::sin(a) * r));
      mm = glm::rotate(mm, -a, vec3(0, 1, 0));
      mm = glm::rotate(mm, upper ? -0.15f : 0.15f, vec3(0, 0, 1));   // leaning in a little, top and bottom
      m.mats[i] = mm;
    }
  }
}

bool rigPartShown(const Creature& m, const RigPart& p) {
  if (p.antler && !m.stag) return false;
  if (p.wool && m.sheared) return false;
  if (p.undercoat && !m.sheared) return false;   // the short undercoat shows once the wool is off
  auto state = [&](const std::string& f) {
    if (f.size() > 2 && f[0] == 'd' && f[1] == ':') return hwGet(m, f.c_str() + 2) > 0.5f;   // the October creatures' own flags (sim/hallow.h)
    if (f == "saddled") return m.saddled; if (f == "puffed") return m.puffed; if (f == "curled") return m.curled; if (f == "roosting") return m.roosting;
    if (f == "tongueOut") return m.tongueOut; if (f == "sleeping") return m.sleeping; if (f == "sitting") return m.sitting; if (f == "playDead") return m.playDead;
    if (f == "hasSting") return m.hasSting; if (f == "pollen") return m.pollen; if (f == "angry") return m.angryT > 0; if (f == "baby") return m.baby;
    if (f == "charging") return m.puffed;   // a zephyr's puffed cheeks
    if (f == "stag") return m.stag; if (f == "sheared") return m.sheared; if (f == "rattling") return m.rattling; if (f == "coiled") return m.coiled;
    // a fragment guardian's states (sim/guardian_fight.cpp): standing open to blows after its great move; roaring at a phase's change
    if (f == "exposed") return m.data.is_object() && m.data.contains("gExposed") && m.data["gExposed"].is_number() && m.data["gExposed"].get<float>() > 0;
    if (f == "roaring") return m.data.is_object() && m.data.contains("gPhaseT") && m.data["gPhaseT"].is_number() && m.data["gPhaseT"].get<float>() > 0;
    return false;
  };
  if (!p.only.empty() && !state(p.only)) return false;
  if (!p.notFlag.empty() && state(p.notFlag)) return false;
  return true;
}

static float rayAABB(vec3 o, vec3 d, vec3 lo, vec3 hi) {
  float t0 = -1e9f, t1 = 1e9f;
  for (int a = 0; a < 3; a++) {
    if (std::fabs(d[a]) < 1e-9f) { if (o[a] < lo[a] || o[a] > hi[a]) return -1; continue; }
    float ta = (lo[a] - o[a]) / d[a], tb = (hi[a] - o[a]) / d[a];
    if (ta > tb) std::swap(ta, tb);
    t0 = std::max(t0, ta); t1 = std::min(t1, tb);
    if (t0 > t1) return -1;
  }
  return t1 < 0 ? -1 : std::max(0.f, t0);
}
int rigHitPart(const Creature& m, const RigModel& M, vec3 o, vec3 d, float* outT) {
  int best = -1; float bt = 1e9f;
  for (size_t i = 0; i < M.parts.size() && i < m.mats.size(); i++) {
    if (!rigPartPosed(m, (int)i)) continue;
    mat4 inv = glm::inverse(m.mats[i]);
    vec3 lo = vec3(inv * vec4(o - m.pos, 1)), ld = vec3(inv * vec4(d, 0));
    const RigPart& p = M.parts[i];
    // each part where it is: a sliver of slack, and only a thin part (a wing membrane ~0.08 thick, which a ray glancing
    // along it missed) made up to 0.16 through (an even 0.12 all round had made a spider's leg three times its width)
    const vec3 ext = p.max - p.min, pad = glm::max(vec3(0.02f), (vec3(0.16f) - ext) * 0.5f);
    float t = rayAABB(lo, ld, p.min - pad, p.max + pad);
    if (t >= 0 && t < bt) { bt = t; best = (int)i; }
  }
  if (outT && best >= 0) *outT = bt;
  return best;
}
int rigSegHitPart(const Creature& m, const RigModel& M, vec3 a, vec3 b, float r) {
  int best = -1; float bestU = 2.f;
  const vec3 d = b - a;
  const float len2 = glm::dot(d, d);
  for (size_t i = 0; i < M.parts.size() && i < m.mats.size(); i++) {
    if (!rigPartPosed(m, (int)i)) continue;
    const mat4 inv = glm::inverse(m.mats[i]);
    const vec3 lo = vec3(inv * vec4(a - m.pos, 1)), hi = vec3(inv * vec4(b - m.pos, 1));
    const RigPart& p = M.parts[i];
    const vec3 ext = p.max - p.min, pad = glm::max(vec3(0.02f), (vec3(0.16f) - ext) * 0.5f) + vec3(r);
    vec3 boxLo = p.min - pad, boxHi = p.max + pad;
    const vec3 sd = hi - lo;
    float t0 = 0, t1 = 1;
    bool miss = false;
    for (int ax = 0; ax < 3; ax++) {
      if (std::fabs(sd[ax]) < 1e-8f) { if (lo[ax] < boxLo[ax] || lo[ax] > boxHi[ax]) { miss = true; break; } continue; }
      float ta = (boxLo[ax] - lo[ax]) / sd[ax], tb = (boxHi[ax] - lo[ax]) / sd[ax];
      if (ta > tb) std::swap(ta, tb);
      t0 = std::max(t0, ta); t1 = std::min(t1, tb);
      if (t0 > t1) { miss = true; break; }
    }
    if (miss) continue;
    const float u = clampv(t0, 0.f, 1.f);
    if (u < bestU) { bestU = u; best = (int)i; }
  }
  (void)len2;
  return best;
}
int rigLimbPart(const RigModel& M, int part) {
  int cur = part;
  for (int guard = 0; cur >= 0 && guard < 16; guard++) {
    if (cur >= (int)M.parts.size()) return -1;
    if (!M.parts[cur].limb.empty()) return cur;
    cur = M.parts[cur].parent;
  }
  return -1;
}

// ------------------------------------------------------------------ dismember.js
static float severChance(const std::string& k) {
  if (k == "axe") return 0.3f; if (k == "sword") return 0.2f; if (k == "greatsword") return 0.28f;
  if (k == "mace") return 0.22f; if (k == "spear") return 0.14f; if (k == "dagger") return 0.16f;
  if (k == "arrow") return 0.12f; if (k == "explosion") return 0.35f;
  if (k == "trident") return 0.16f; if (k == "hoe") return 0.08f; if (k == "pickaxe") return 0.06f; if (k == "shovel") return 0.04f;
  return 0;
}
static void sever(Level& lv, Creature& m, const RigModel& M, int pi, const DamageSrc& src) {
  std::vector<int> gone = {pi};
  for (size_t i = 0; i < M.parts.size(); i++) if (M.parts[i].parent >= 0 && std::find(gone.begin(), gone.end(), M.parts[i].parent) != gone.end()) gone.push_back((int)i);
  for (int i : gone) {
    if (rigPartPosed(m, i) && !M.parts[i].glow) spawnGib(lv, m, M.parts[i].name, m.mats[i]);   // (glowing eyes go with it: a gib would lie there glowing)
    m.lost.insert(M.parts[i].name);
  }
  static const std::unordered_map<std::string, std::string> GIB = {{"skeleton", "skel_bone"}, {"slime", "slime_skin"}, {"cinder_golem", "golem_rock"}, {"fuseling", "fuse_moss"}};
  auto g = GIB.find(m.type);
  mobBurst(lv, m.pos + vec3(0, m.h * 0.55f, 0), g == GIB.end() ? "blood_particle" : g->second, 10, 0.8f);
  if (m.type == "skeleton") lv.fx->voice("rattle", "say", m.pos); else lv.fx->sound("hit", m.pos);
  if (Entity* a = m.ent(lv, src.attacker)) if (a->isPlayer()) floatText(lv, a->id, m.pos + vec3(0, m.h + 0.5f, 0), "Severed!", "#ff9a7a");
  const std::string& L = M.parts[pi].limb;
  if (L == "head") { if (m.hp > 0) { m.hp = 0; m.die(lv, src); } return; }
  if ((L == "legL" || L == "legR") && M.rig == "biped") { m.crawling = true; m.h = std::min(m.h, 0.8f); }
  if (L.size() == 5 && L.rfind("leg", 0) == 0 && (L[3] == 'F' || L[3] == 'B')) m.limp++;
  if (L.rfind("wing", 0) == 0) m.noFloaty = true;
  if (L == "armR" && !m.heldItem.empty()) m.dropWeapon(lv, true);
  if (L == "armL" && !m.offItem.empty()) m.dropWeapon(lv, false);
}
void Creature::tryDismember(Level& lv, const DamageSrc& src, float dealt) {
  if (dealt <= 0 || ghost || T->noDismember) return;
  float ch = severChance(src.type == "explosion" ? "explosion" : src.tool);
  if (ch <= 0) return;
  const RigModel* M = rigModel(modelKey());
  if (!M || M->rig.empty()) return;
  rigPose(*this, *M, creatureBase(*this, false));   // the pose right now
  int pi = -1;
  if (src.hitPart >= 0 && src.hitPart < (int)M->parts.size() && rigPartPosed(*this, src.hitPart))
    pi = src.hitPart;
  else if (src.hasRay) pi = rigHitPart(*this, *M, src.rayO, src.rayD);
  if (pi >= 0) {
    int limb = rigLimbPart(*M, pi);
    if (limb < 0) return;   // the torso: a body hit does not tear off some other limb
    pi = limb;
  } else {
    if (src.hitPart >= 0) return;   // the blade named a part that is gone now: do not roll another limb
    std::vector<int> limbs; for (size_t i = 0; i < M->parts.size(); i++) if (!M->parts[i].limb.empty() && rigPartPosed(*this, (int)i)) limbs.push_back((int)i);
    if (limbs.empty()) return;
    pi = limbs[(size_t)(frand() * limbs.size()) % limbs.size()];
  }
  const RigPart& part = M->parts[pi];
  ch *= clampv(dealt / 4, 0.5f, 1.6f) * T->j.value("sever", 1.f);
  if (part.limb == "head") { if (hp > maxHp * 0.4f) return; ch *= 0.5f; }
  if (lost.size() >= 4) return;
  if (frand() > ch) {
    if ((part.limb == "wingR" || part.limb == "wingL") && lost.find(part.limb) == lost.end()) {
      data["wingHurt"] = part.limb;
      data["wingHurtUntil"] = age + 12.0;
    }
    return;
  }
  sever(lv, *this, *M, pi, src);
}

} // namespace dq

namespace dq {
// the import's part nearest a point (posed in m.mats)
static int nearestPart(const Creature& m, const RigModel& M, vec3 p) {
  int best = -1; float bd = 1e9f;
  for (size_t i = 0; i < M.parts.size() && i < m.mats.size(); i++) {
    if (!rigPartPosed(m, (int)i)) continue;
    const vec3 q = vec3(glm::inverse(m.mats[i]) * vec4(p, 1));
    const vec3 c = glm::clamp(q, M.parts[i].min, M.parts[i].max);
    const float d = glm::length(vec3(m.mats[i] * vec4(c, 1)) - p);
    if (d < bd) { bd = d; best = (int)i; }
  }
  return best;
}
float rigBackTop(const std::string& type, const RigModel& M) {
  static std::unordered_map<const RigModel*, float> cache;
  if (auto it = cache.find(&M); it != cache.end()) return it->second;
  float top = 0;
  if (creatureType(type)) {
    Creature c(type); c.pos = vec3(0); c.yaw = 0; c.age = 0; c.onGround = true; c.walkAmt = 0;
    rigPose(c, M, creatureBase(c, false));
    for (size_t i = 0; i < M.parts.size() && i < c.mats.size(); i++) {
      const std::string& n = M.parts[i].name;
      if (!rigPartPosed(c, (int)i) || !(n == "body" || n == "torso" || n == "upper_body" || n == "midbody" || n == "chest" || n == "back")) continue;
      const RigPart& p = M.parts[i];
      top = std::max(top, vec3(c.mats[i] * vec4((p.min.x + p.max.x) * 0.5f, p.max.y, (p.min.z + p.max.z) * 0.5f, 1)).y);
    }
  }
  return cache[&M] = top;
}
int rigHitPartAny(Creature& m, const RigModel& M, vec3 o, vec3 d, float* outT) {
  rigPose(m, M, creatureBase(m, false));
  float t = -1; int pi = rigHitPart(m, M, o, d, &t);
  if (const RigModel* O = ownRigModel(M.key)) {
    std::vector<mat4> keep = m.mats;
    rigPose(m, *O, creatureBase(m, false));
    float t2 = -1; const int oi = rigHitPart(m, *O, o, d, &t2);
    m.mats.swap(keep);
    if (oi >= 0 && (pi < 0 || t2 < t)) { const int ni = nearestPart(m, M, o + d * t2); if (ni >= 0) { pi = ni; t = t2; } }
  }
  if (outT) *outT = t;
  return pi;
}
int rigSegHitPartAny(Creature& m, const RigModel& M, vec3 a, vec3 b, float r) {
  rigPose(m, M, creatureBase(m, false));
  int pi = rigSegHitPart(m, M, a, b, r);
  if (pi >= 0) return pi;
  if (const RigModel* O = ownRigModel(M.key)) {
    std::vector<mat4> keep = m.mats;
    rigPose(m, *O, creatureBase(m, false));
    const int oi = rigSegHitPart(m, *O, a, b, r);
    vec3 at = (a + b) * 0.5f;
    if (oi >= 0) at = vec3(m.mats[oi] * vec4((O->parts[oi].min + O->parts[oi].max) * 0.5f, 1));
    m.mats.swap(keep);
    if (oi >= 0) pi = nearestPart(m, M, at);
  }
  return pi;
}
}
