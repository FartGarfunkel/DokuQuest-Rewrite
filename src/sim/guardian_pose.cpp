// sim/guardian_pose.cpp — the fragment guardians' poses laid over their walks (models.json "post": "guardian", from
// tools/port/guardian_bodies.py; sim/creature_rig.h registerRigPost). What the fight does (sim/guardian_fight.cpp,
// sim/boss_brains.cpp) shows on the body: a mouth that opens to bite and gapes while it stands open, arms raised over
// its head before a slam, a lean into a charge, a crouch before a leap, a roar at a phase's change, its heart laid bare
// (chest plates, a shell, petals) while blows count twice. Everything is read from the creature's own state (its data,
// synced to guests), so every game draws the same; the sim only ever reads the parts' boxes, which these turns move as
// the body moves.
#include "sim/creature_rig.h"
#include "sim/creature.h"
#include <cmath>
#include <algorithm>
#include "common/common.h"

namespace dq {

void registerGuardianPoses();

namespace {

float num(const json& j, const char* k, float d = 0) { return j.is_object() && j.contains(k) && j[k].is_number() ? j[k].get<float>() : d; }
std::string str(const json& j, const char* k) { return j.is_object() && j.contains(k) && j[k].is_string() ? j[k].get<std::string>() : std::string(); }
float ease(float x) { x = std::clamp(x, 0.f, 1.f); return x * x * (3 - 2 * x); }
float ramp(float t, float a, float b) { return ease((t - a) / std::max(1e-3f, b - a)); }

// what the fight is doing, read once a frame
struct GS {
  float t = 0;                  // its age (seconds)
  float open = 0, roar = 0;     // standing open to blows; roaring (eased 0..1)
  float maw = 0;                // its mouth (or what stands for one) open, eased 0..1
  std::string st; float stT = 0;   // the boss brain's state (swing, slam, charge, leap, throw, volley, nova, dazed) and how long in it
  std::string mv; float mvT = 0;   // a great move under way (erupt, pulse, pools) and how long
  float walk = 0, amt = 0;      // its stride and how much it walks
};

struct Out {
  const RigModel& M; RigAnimOut& o; vec3 scratch{0};
  vec3& r(const char* n) { const int i = M.find(n); if (i < 0) { scratch = vec3(0); return scratch; } if (!o.has[i]) { o.has[i] = 1; o.rot[i] = vec3(0); } return o.rot[i]; }
  void set(const char* n, vec3 v) { r(n) = v; }
  vec3& at(const char* n) { const int i = M.find(n); if (i < 0 || !o.pos) { scratch = vec3(0); return scratch; } return (*o.pos)[i]; }
  bool has(const char* n) const { return M.find(n) >= 0; }
};

GS stateOf(Creature& m) {
  GS g;
  RigLife& L = m.life;
  g.t = m.age + (float)(m.id % 97) * 0.37f;
  const float dt = L.gLast < 0 ? 1.f : std::clamp(m.age - L.gLast, 0.f, 0.1f);
  L.gLast = m.age;
  const json& d = m.data;
  g.st = str(d, "bfState"); g.stT = m.age - num(d, "bfT0", m.age);
  if (d.is_object() && d.contains("gMove") && d["gMove"].is_object()) { g.mv = d["gMove"].value("k", std::string()); g.mvT = d["gMove"].value("t", 0.f); }
  const bool open = num(d, "gExposed") > 0 || g.st == "dazed", roar = num(d, "gPhaseT") > 0;
  const bool bite = (g.st == "swing" && g.stT < 0.75f) || (g.st == "charge" && g.stT < 0.8f) || (g.st == "slam" && g.stT < 1.0f) || (g.st == "leap" && g.stT < 0.5f) ||
                    g.st == "volley" || g.st == "nova" || (g.st == "throw" && g.stT < 0.7f) || m.swingT > 0 || g.mv == "pulse" || g.mv == "pools";
  const float k = std::min(1.f, dt * 7);
  L.gOpen += ((open ? 1.f : 0.f) - L.gOpen) * k;
  L.gRoar += ((roar ? 1.f : 0.f) - L.gRoar) * k;
  L.gMaw += ((open || roar ? 1.f : bite ? 0.75f : 0.08f + 0.06f * std::sin(g.t * 1.3f)) - L.gMaw) * std::min(1.f, dt * 9);
  g.open = ease(L.gOpen); g.roar = ease(L.gRoar); g.maw = std::clamp(L.gMaw, 0.f, 1.f);
  g.walk = m.walk; g.amt = m.walkAmt;
  return g;
}

// ------------------------------------------------------------------ a two-legged colossus (the Forge Titan, the Pale
// Colossus, the Starheart Engine): its arms over its head before a slam and down on the ground with it, wound back for
// a blow, out wide in a roar, hanging slack when dazed, a lean into a charge
void colossus(Creature& m, const GS& g, Out& P) {
  vec3 &aR = P.r("armR"), &aL = P.r("armL"), &body = P.r("body"), &head = P.r("head");
  if (g.st == "slam") {   // both fists up over its head, then down to the ground
    const float up = g.stT < 0.8f ? ramp(g.stT, 0, 0.7f) : 1 - ramp(g.stT, 0.8f, 0.92f);
    const float down = g.stT >= 0.8f ? ramp(g.stT, 0.8f, 0.92f) * (1 - ramp(g.stT, 1.15f, 1.4f)) : 0;
    aR = vec3(2.8f * up + 0.9f * down, 0, 0.25f * up); aL = vec3(2.8f * up + 0.9f * down, 0, -0.25f * up);
    body.x += 0.18f * up - 0.4f * down; head.x += 0.3f * up - 0.2f * down;
    P.r("foreR").x = 0.3f * up; P.r("foreL").x = 0.3f * up;
  } else if (g.st == "swing") {   // wound up over the shoulder, then through
    const float wind = g.stT < 0.5f ? ramp(g.stT, 0, 0.45f) : 1 - ramp(g.stT, 0.5f, 0.62f);
    const float thru = g.stT >= 0.5f ? ramp(g.stT, 0.5f, 0.62f) * (1 - ramp(g.stT, 0.7f, 0.9f)) : 0;
    aR = vec3(2.5f * wind + 1.1f * thru, -0.3f * wind, 0.2f * wind - 0.5f * thru);
    body.y += -0.35f * wind + 0.45f * thru;
  } else if (g.st == "charge") {   // a roar, then head down into the run
    const float rr = g.stT < 0.75f ? ramp(g.stT, 0, 0.3f) : 0, run = g.stT >= 0.75f ? 1.f : 0.f;
    aR += vec3(0.2f * rr - 0.5f * run, 0, 0.9f * rr); aL += vec3(0.2f * rr - 0.5f * run, 0, -0.9f * rr);
    head.x += 0.45f * rr - 0.35f * run; body.x += 0.15f * rr - 0.35f * run;
  } else if (g.st == "leap") {   // a crouch, then flung up
    const float c = g.stT < 0.4f ? ramp(g.stT, 0, 0.3f) : 0;
    P.o.lift -= 0.12f * c; body.x -= 0.3f * c; aR.x += 0.8f * c; aL.x += 0.8f * c;
    P.r("legR").x += 0.6f * c; P.r("legL").x += 0.6f * c; P.r("shinR").x -= 1.0f * c; P.r("shinL").x -= 1.0f * c;
  } else if (g.st == "throw") {
    const float back = g.stT < 0.5f ? ramp(g.stT, 0, 0.45f) : 1 - ramp(g.stT, 0.5f, 0.6f);
    aR = vec3(2.6f * back, 0, 0.3f); body.y -= 0.3f * back;
  } else if (g.st == "dazed") {   // slumped, its arms hanging
    body.x -= 0.25f; head.x -= 0.45f; aR = vec3(-0.1f, 0, 0.15f); aL = vec3(-0.1f, 0, -0.15f);
  }
  if (g.mv == "pulse" || g.mv == "erupt") {   // gathering the rift's light: arms raised and wide
    const float k = ramp(g.mvT, 0, 0.6f);
    aR = aR * (1 - k) + vec3(1.6f, 0, 1.0f) * k; aL = aL * (1 - k) + vec3(1.6f, 0, -1.0f) * k; head.x += 0.35f * k;
  }
  if (g.roar > 0) {   // a phase's roar: head back, chest out, arms flung wide
    aR = aR * (1 - g.roar) + vec3(0.5f, 0, 1.2f) * g.roar; aL = aL * (1 - g.roar) + vec3(0.5f, 0, -1.2f) * g.roar;
    head.x += 0.5f * g.roar; body.x += 0.2f * g.roar;
  }
  if (g.open > 0) { body.x -= 0.1f * g.open; head.x += 0.15f * g.open; }   // (open: it rears back, its heart out)
}

// ------------------------------------------------------------------ 3: the Forge Titan
void forgeTitan(Creature& m, const GS& g, Out& P) {
  colossus(m, g, P);
  P.r("jaw").x -= 0.8f * g.maw;
  P.r("lidR").x -= 1.9f * g.open; P.r("lidL").x -= 1.9f * g.open;   // (its vents' lids lift)
  P.r("chestR").y -= 1.5f * g.open; P.r("chestL").y += 1.5f * g.open;   // (the plates over its heart swing open)
}

// ------------------------------------------------------------------ 1: the Dune Maw: its front reared up off the sand, the
// rest of it lying along the ground and swaying as it goes; four jaws opening round its ring of teeth
void duneMaw(Creature& m, const GS& g, Out& P) {
  const RigModel& M = P.M;
  // how far its front stands up: a cobra's S, the head looking down at you from over its neck
  float rear = 1.f + 0.06f * std::sin(g.t * 0.9f);
  if (g.st == "charge") rear = g.stT < 0.75f ? 1.f + 0.2f * ramp(g.stT, 0, 0.5f) : 0.25f;
  else if (g.st == "swing") { const float wind = g.stT < 0.5f ? ramp(g.stT, 0, 0.45f) : 1 - ramp(g.stT, 0.5f, 0.62f); rear = 1.f + 0.2f * wind - (g.stT >= 0.5f ? 0.5f * (1 - ramp(g.stT, 0.62f, 0.9f)) : 0); }
  else if (g.st == "slam" || g.st == "leap") rear = 1.f + 0.25f * (g.stT < 0.8f ? ramp(g.stT, 0, 0.6f) : 1 - ramp(g.stT, 0.8f, 0.95f)) - 0.6f * (g.stT >= 0.8f ? 1 - ramp(g.stT, 0.95f, 1.3f) : 0);
  if (g.mv == "erupt") rear = 1.25f;
  rear += (1.2f - rear) * g.roar;
  rear += (0.3f - rear) * g.open;   // (open: its head down on the sand, its mouth gaping)
  // the angles each piece of the front stands at (pitch, front up; the rest lie flat): the head over the neck
  const float ang[6] = {0.1f + 0.2f * g.roar - 0.1f * g.open, 1.3f * rear, 1.0f * rear, 0.55f * rear, 0.18f * rear, 0.f};
  const char* names[6] = {"head", "seg1", "seg2", "seg3", "seg4", "seg5"};
  float prev = 0, lift = 0;
  for (int i = 0; i < 6; i++) {
    P.r(names[i]).x += ang[i] - prev;
    prev = ang[i];
    // (the next one's pivot, in this one's frame turned by its angle: the lift that sets the flat part back at its rest height)
    if (i < 5) if (const int c = M.find(names[i + 1]); c >= 0) {
      const vec3 d = M.parts[c].pivot * M.scale;
      lift += d.y - (d.y * std::cos(ang[i]) - d.z * std::sin(ang[i]));
    }
  }
  P.o.lift += lift;
  // swaying side to side down its length, more as it goes
  for (int i = 1; i <= 16; i++) {
    const std::string n = "seg" + std::to_string(i);
    if (M.find(n) < 0) break;
    P.r(n.c_str()).y += std::sin(g.t * 1.7f - i * 0.75f) * (i < 4 ? 0.04f : 0.05f + 0.09f * g.amt);
  }
  P.r("head").y += std::sin(g.t * 1.7f + 0.75f) * 0.08f;
  const float w = 1.1f * g.maw;
  P.r("jawT").x += w; P.r("jawB").x -= w; P.r("jawR").y -= w; P.r("jawL").y += w;
}

// ------------------------------------------------------------------ 2: the Hollow Mother: fangs that part to bite, palps that
// feel the air; rearing on her hind legs while she stands open (her glowing belly sac bared), in a roar her forelegs raised
void hollowMother(Creature& m, const GS& g, Out& P) {
  const float f = 0.35f * g.maw + 0.06f * std::sin(g.t * 5.f);
  P.r("fangR").z += f; P.r("fangL").z -= f; P.r("fangR").x -= 0.4f * g.maw; P.r("fangL").x -= 0.4f * g.maw;
  P.r("palpR").x += 0.25f * std::sin(g.t * 2.1f); P.r("palpL").x += 0.25f * std::sin(g.t * 2.1f + 1.3f);
  P.r("abdomen").x += 0.04f * std::sin(g.t * 1.4f);
  const float rearUp = std::max(g.open, g.roar) * 0.42f + (g.st == "leap" && g.stT < 0.4f ? -0.1f * ramp(g.stT, 0, 0.3f) : 0.f);
  P.o.pitch += rearUp;
  const float raise = std::max(g.roar, g.open * 0.7f);
  P.r("slegR0").z += 0.6f * raise; P.r("slegL0").z -= 0.6f * raise; P.r("slegR1").z += 0.3f * raise; P.r("slegL1").z -= 0.3f * raise;
  P.r("sshinR0").z -= 0.8f * raise; P.r("sshinL0").z += 0.8f * raise;
}

// ------------------------------------------------------------------ 4: the Swarm Mother: hovering on a blur of wings, her legs
// trailing, her abdomen swaying; open, she sinks on drooping wings and her abdomen tips up off her glowing brood
void swarmMother(Creature& m, const GS& g, Out& P) {
  const float down = std::max(g.open, g.st == "dazed" ? 1.f : 0.f);
  const float buzz = std::fabs(std::sin(g.t * 38.f)) * (1 - 0.8f * down) * (1 - 0.7f * g.roar);
  const float spread = 0.25f + 0.65f * buzz + 0.6f * g.roar - 0.85f * down;
  const float hind = 0.15f + 0.6f * std::fabs(std::sin(g.t * 38.f + 1.2f)) * (1 - 0.8f * down) + 0.5f * g.roar - 0.75f * down;
  P.r("wingFR").z += spread; P.r("wingFL").z -= spread; P.r("wingBR").z += hind; P.r("wingBL").z -= hind;
  P.o.lift += 0.12f * std::sin(g.t * 2.2f) - 0.7f * down;
  float lunge = 0;
  if (g.st == "charge") lunge = g.stT < 0.75f ? -0.25f * ramp(g.stT, 0, 0.5f) : 0.35f;
  else if (g.st == "leap" || g.st == "swing") lunge = g.stT < 0.4f ? -0.2f * ramp(g.stT, 0, 0.3f) : 0.3f * (1 - ramp(g.stT, 0.5f, 0.9f));
  P.o.pitch -= lunge;
  P.r("abdomen").x += 0.08f * std::sin(g.t * 1.5f) + 0.75f * down + 0.2f * g.roar - 0.3f * (g.st == "throw" ? ramp(g.stT, 0, 0.4f) : 0.f);
  P.r("head").x += 0.3f * g.roar - 0.15f * down;
  for (int i = 0; i < 3; i++) {
    const std::string a = "leg" + std::to_string(i), b = "shin" + std::to_string(i);
    const float k = 0.12f * std::sin(g.t * 2.6f + i * 0.9f);
    P.r((a + "R").c_str()).x += k; P.r((a + "L").c_str()).x += k * 0.8f;
    P.r((b + "R").c_str()).z += 0.15f * std::sin(g.t * 2.0f + i); P.r((b + "L").c_str()).z -= 0.15f * std::sin(g.t * 2.0f + i + 0.5f);
  }
  P.r("antR").x += 0.15f * std::sin(g.t * 3.1f); P.r("antL").x += 0.15f * std::sin(g.t * 3.1f + 0.8f);
  P.r("mandR").y -= 0.5f * g.maw; P.r("mandL").y += 0.5f * g.maw;
}

// ------------------------------------------------------------------ 5: the Bloom Queen: swaying on her stem, her tendrils
// writhing and lashing out as she spits; her petals parting a little when she bites, flung wide while she stands open
void bloomQueen(Creature& m, const GS& g, Out& P) {
  P.r("stem").x += 0.05f * std::sin(g.t * 0.9f); P.r("stem").z += 0.04f * std::sin(g.t * 0.7f + 1);
  P.r("neck").x += 0.08f * std::sin(g.t * 1.1f + 0.5f) - 0.12f * g.maw + 0.2f * g.roar;
  const float petals = std::clamp(0.3f * g.maw + 1.15f * g.open + 0.7f * g.roar, 0.f, 1.25f) + 0.04f * std::sin(g.t * 2.f);
  for (int i = 0; i < 8; i++) { const std::string n = "pet" + std::to_string(i); if (P.M.find(n) < 0) break; P.r(n.c_str()).x += petals; }
  const bool lash = g.st == "volley" || g.st == "nova" || g.st == "throw";
  for (int i = 0; i < 4; i++) {
    const std::string a = "ten" + std::to_string(i);
    const float ph = g.t * 1.6f + i * 1.7f, droop = 0.5f * g.open;
    const float strike = lash ? 0.7f * std::sin(std::min(1.f, g.stT / 0.6f) * PI) * ((i + (int)(g.stT * 2)) % 2 ? 1.f : 0.4f) : 0;
    P.r((a + "a").c_str()) += vec3(0.12f * std::sin(ph) + droop * 0.4f + strike * 0.4f, 0, 0.1f * std::sin(ph * 0.7f));
    P.r((a + "b").c_str()) += vec3(0.25f * std::sin(ph + 0.8f) + droop + strike, 0, 0.15f * std::sin(ph * 0.9f + 1));
    P.r((a + "c").c_str()) += vec3(0.3f * std::sin(ph + 1.6f) + droop * 0.6f - strike * 0.5f, 0, 0);
  }
}

// ------------------------------------------------------------------ 6: the Geode Choir: its heart turning, its shards circling
// it, its two halves breathing apart; open, the halves split wide and the shards drift out; gathering a pulse, the shards
// draw in and spin
void geodeChoir(Creature& m, const GS& g, Out& P) {
  const RigModel& M = P.M;
  P.r("core").y += g.t * 0.6f;
  const float gather = g.mv == "pulse" ? ramp(g.mvT, 0, 1.6f) : 0.f;
  const float gap = (0.12f + 0.08f * std::sin(g.t * 1.8f) + 2.6f * g.open + 1.2f * g.roar + 0.6f * gather) / 16.f;   // (model units)
  P.at("shellT").y += gap; P.at("shellB").y -= gap;
  P.r("shellT").x += -0.25f * g.open; P.r("shellB").x += 0.25f * g.open;
  P.o.lift += 0.15f * std::sin(g.t * 1.3f);
  // the shards: round it on a ring (they hang off the heart's pivot, so the heart's own turn is taken off them)
  for (int i = 0; i < 8; i++) {
    const int k = M.find("shard" + std::to_string(i));
    if (k < 0) break;
    const vec3 piv = M.parts[k].pivot;
    const float r0 = std::hypot(piv.x, piv.z), a0 = std::atan2(piv.x, piv.z);
    const float a = a0 + g.t * (0.9f + 2.5f * gather) - g.t * 0.6f, r = r0 * (1 + 0.35f * g.open - 0.4f * gather);
    const float y = (0.08f * std::sin(g.t * 2.1f + i * 1.3f) - 0.12f * g.open) * 1.f;
    P.at(("shard" + std::to_string(i)).c_str()) += vec3(std::sin(a) * r - piv.x, y, std::cos(a) * r - piv.z);
    P.r(("shard" + std::to_string(i)).c_str()) += vec3(0.3f * std::sin(g.t + i), -(g.t * 0.6f) + g.t * 1.5f, 0.25f * std::cos(g.t * 0.8f + i));
  }
}

// ------------------------------------------------------------------ 7: the Pale Colossus: its ribs swing wide off its glowing
// heart while it stands open (it vents), its jaw hangs as it roars
void paleColossus(Creature& m, const GS& g, Out& P) {
  colossus(m, g, P);
  P.r("jaw").x -= 0.65f * g.maw;
  const float ribs = 1.35f * g.open + 0.25f * g.roar;
  P.r("ribR").y -= ribs; P.r("ribL").y += ribs;
}

// ------------------------------------------------------------------ 8: the Lantern Stalker: its lure swaying over its head,
// dimmed in a crouch before it pounces; while it stands open it lowers its head and its lure hangs out before it
void lanternStalker(Creature& m, const GS& g, Out& P) {
  P.r("lureA").x += 0.12f * std::sin(g.t * 1.1f) - 0.5f * g.open; P.r("lureA").z += 0.1f * std::sin(g.t * 0.8f + 1);
  P.r("lureB").x += 0.2f * std::sin(g.t * 1.1f + 0.7f) + 0.4f * g.open;
  P.r("jaw").x -= 0.7f * g.maw;
  float crouch = 0;
  if (g.st == "charge" || g.st == "leap") crouch = g.stT < 0.6f ? ramp(g.stT, 0, 0.5f) : 0;   // (the crouch before the pounce)
  P.o.lift -= 0.35f * crouch; P.o.pitch -= 0.12f * crouch;
  P.r("neck").x -= 0.35f * crouch + 0.3f * g.open - 0.25f * g.roar;
  P.r("head").x += 0.25f * crouch + 0.1f * g.open + 0.35f * g.roar;
  P.r("lureA").x -= 0.3f * crouch;
}

// ------------------------------------------------------------------ 9: the Starheart Engine: its disc grinding, its visor
// sweeping; while it stands open its shutters part off the star in its chest and its disc runs down
void starheartEngine(Creature& m, const GS& g, Out& P) {
  colossus(m, g, P);
  P.r("shutR").y -= 1.45f * g.open; P.r("shutL").y += 1.45f * g.open;
  P.r("saw").x += g.t * 9.f * (1 - 0.95f * g.open);
  P.r("head").y += 0.35f * std::sin(g.t * 0.7f);
  if (g.st == "volley" || g.st == "throw" || g.mv == "pulse") P.r("armR").x += 1.3f * ramp(g.st.empty() ? g.mvT : g.stT, 0, 0.4f);   // (the cannon raised)
}

// ------------------------------------------------------------------ 10: the Rift-Crowned: his cape and his skirts swinging as he
// goes, his arms flung wide while he stands open or roars
void riftCrowned(Creature& m, const GS& g, Out& P) {
  const float sw = std::sin(g.walk) * g.amt;
  P.r("cape").x += 0.12f + 0.08f * std::sin(g.t * 1.3f) + 0.35f * g.amt;
  P.r("skirtR").x += 0.45f * sw; P.r("skirtL").x -= 0.45f * sw;
  const float wide = std::max(g.open, g.roar);
  P.r("armR") += vec3(0.4f * wide, 0, 0.9f * wide); P.r("armL") += vec3(0.4f * wide, 0, -0.9f * wide);
  P.r("head").x += 0.3f * g.roar;
}

void guardianPost(Creature& m, const RigModel& M, RigAnimOut& o) {
  GS g = stateOf(m);
  Out P{M, o};
  const std::string& k = M.key;
  if (k == "dune_maw") duneMaw(m, g, P);
  else if (k == "hollow_mother") hollowMother(m, g, P);
  else if (k == "forge_titan") forgeTitan(m, g, P);
  else if (k == "swarm_mother") swarmMother(m, g, P);
  else if (k == "bloom_queen") bloomQueen(m, g, P);
  else if (k == "geode_choir") geodeChoir(m, g, P);
  else if (k == "pale_colossus") paleColossus(m, g, P);
  else if (k == "lantern_stalker") lanternStalker(m, g, P);
  else if (k == "starheart_engine") starheartEngine(m, g, P);
  else if (k == "rift_crowned") riftCrowned(m, g, P);
}

}  // namespace

void registerGuardianPoses() { registerRigPost("guardian", guardianPost); }

} // namespace dq
