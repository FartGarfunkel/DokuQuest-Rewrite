// sim/ship_mind.cpp — the ship's mind (sim/ship_mind.h). Its pacing is the reference's ship computer's: a list of lines,
// each said when the timer runs out (the timer then set to the list's interval), the last said with the timer at once run
// out, a use while lines wait saying the next at once; woken, its status when used with nothing waiting.
#include "sim/ship_mind.h"
#include "sim/ship.h"
#include "sim/first_hour.h"
#include "sim/level.h"
#include "sim/player.h"
#include "common/fs.h"
#include "world/dims.h"
#include <algorithm>

namespace dq {

namespace {

struct Line { std::string text, anim = "talk"; float speed = 1; };

const json& cfg() {
  static const json J = [] { auto j = readJson(dataDir() / "space" / "ship_mind.json"); return j ? *j : json::object(); }();
  return J;
}
Line lineOf(const json& v) {
  Line l;
  if (v.is_string()) l.text = v.get<std::string>();
  else if (v.is_object()) { l.text = v.value("text", std::string()); l.anim = v.value("anim", std::string("talk")); l.speed = v.value("speed", 1.f); }
  return l;
}
std::vector<Line> linesOf(const char* list) {
  std::vector<Line> L;
  for (const json& v : cfg().value(list, json::object()).value("lines", json::array())) L.push_back(lineOf(v));
  return L;
}
double intervalOf(const char* list) { return cfg().value(list, json::object()).value("interval", 5.0); }
std::string mindName() { return cfg().value("name", std::string("MIRA")); }

// what's said and waiting (the host's; a world's mind starts asleep each time it's loaded, its nagging with it)
struct Mind {
  const Level* lv = nullptr;
  std::vector<Line> q;
  double timer = -1, interval = 0, aboardFor = 0;
  bool nagged = false;
  Line say; int id = 0;
};
Mind& mind(Level& lv) {
  static Mind M;
  if (M.lv != &lv) M = Mind{}, M.lv = &lv;
  return M;
}

json& rec(Level& lv) { json& d = lv.info.data["ship"]; if (!d.is_object()) d = json::object(); return d; }

bool anyAboard(Level& lv) {
  for (auto& e : lv.entities()) if (e && !e->removed && e->isPlayer() && e->realm == REALM_SHIP && !static_cast<Player*>(e.get())->sleeping) return true;   // (up off the pad)
  return false;
}

void say(Level& lv, const Line& l) {
  Mind& M = mind(lv);
  M.say = l; M.id++;
  // (as a message: one line, its "$ command" left off, the status's lines run together)
  std::string flat;
  size_t a = 0;
  while (a <= l.text.size()) {
    const size_t b = l.text.find('\n', a);
    std::string part = l.text.substr(a, b == std::string::npos ? std::string::npos : b - a);
    if (part.rfind("> ", 0) == 0) part = part.substr(2);
    if (part.rfind("$ ", 0) != 0 && !part.empty()) flat += (flat.empty() ? "" : "  ") + part;
    if (b == std::string::npos) break;
    a = b + 1;
  }
  DQ_LOG("ship mind: %s", flat.c_str());
  if (!lv.fx) return;
  for (auto& e : lv.entities()) {
    if (!e || e->removed || !e->isPlayer() || e->realm != REALM_SHIP) continue;
    lv.fx->message(e->id, mindName() + ": " + flat, "rare");
    FxRealmScope fr(lv, REALM_SHIP);
    lv.fx->sound(l.anim == "unique" ? "ship_computer_chatter" : "ship_ui_blip", e->pos + vec3(0, 1.5f, 0), 12, 0.7f);
  }
}

// the next line waiting (the timer set again; the last one said with it run out); false: none left
bool sayNext(Level& lv) {
  Mind& M = mind(lv);
  if (M.q.empty()) return false;
  const Line l = M.q.front();
  M.q.erase(M.q.begin());
  M.timer = M.q.empty() ? 0.0 : M.interval;
  say(lv, l);
  return true;
}

void start(Level& lv, std::vector<Line> L, double interval) {
  Mind& M = mind(lv);
  M.q = std::move(L); M.interval = interval; M.timer = 0;   // (the first said on the next tick)
}

void wake(Level& lv) {
  rec(lv)["mind"] = true;
  if (!lv.fx) return;
  FxRealmScope fr(lv, REALM_SHIP);
  for (auto& e : lv.entities()) if (e && !e->removed && e->isPlayer() && e->realm == REALM_SHIP) lv.fx->sound("ship_power_up", e->pos, 24, 0.6f);
}

// how far the ship is: 0 asleep, 1 no main power, 2 the world below only, 3 this system's worlds, 4 the galaxy
int stage(Level& lv) {
  if (!shipMindAwake(lv)) return 0;
  if (!shipPowered(lv)) return 1;
  const int done = shipRepairsDone(lv);
  return done >= shipRepairNo("jump") ? 4 : done >= shipRepairNo("cargo") ? 3 : 2;
}

}  // namespace

bool shipMindAwake(Level& lv) {
  const json& r = rec(lv);
  // (a ship from before it had a mind, or already powered or mended: awake)
  return r.value("mind", false) || r.value("power", false) || r.value("level", 0) > 0;
}

void shipMindTick(Level& lv, double dt) {
  if (lv.isRemote()) return;
  Mind& M = mind(lv);
  // asleep: two seconds after someone's aboard, it asks to be rebooted (once a load)
  if (!shipMindAwake(lv) && !M.nagged) {
    if (anyAboard(lv)) M.aboardFor += dt; else M.aboardFor = 0;
    if (M.aboardFor >= 2.0) { M.nagged = true; start(lv, linesOf("nag"), intervalOf("nag")); }
  }
  if (M.timer >= 0) {
    M.timer = std::max(M.timer - dt, 0.0);
    if (M.timer == 0 && !sayNext(lv)) M.timer = -1;
  }
}

void shipMindUse(Level& lv, Player& p) {
  Mind& M = mind(lv);
  if (!shipMindAwake(lv) || !shipPowered(lv)) {   // rebooted: its introduction, and it brings the main power back (no breaker
    // to find: the owner, 2026-12-03), then what follows (the power's lines, queued by shipMindPowered)
    const bool asleep = !shipMindAwake(lv);
    if (asleep) wake(lv);
    if (!shipPowered(lv)) shipPowerUp(lv, p);
    std::vector<Line> L = asleep ? linesOf("wake") : std::vector<Line>{};
    for (const Line& l : M.q) L.push_back(l);
    start(lv, L, intervalOf("wake"));
    return;
  }
  if (M.timer >= 0 && !M.q.empty()) { sayNext(lv); return; }   // (lines waiting: the next one now)
  const json& S = cfg().value("status", json::array());
  const int k = stage(lv);
  if (k < (int)S.size()) say(lv, lineOf(S[(size_t)k]));
  const Objective o = shipObjective(lv, p);
  if (o.on && !o.head.empty() && lv.fx) lv.fx->message(p.id, mindName() + ": Next: " + o.head + (o.line.empty() ? "" : " - " + o.line), "rare");
}

void shipMindPowered(Level& lv, Player&) {
  std::vector<Line> L;
  if (!shipMindAwake(lv) || !rec(lv).value("mind", false)) {   // (the breaker found first: it wakes with the power)
    wake(lv);
    std::vector<Line> W = linesOf("wake");
    if (W.size() > 3) W.resize(3);   // (its name and what it's for; the rest the power lines tell)
    L = W;
  }
  for (const Line& l : linesOf("power")) L.push_back(l);
  start(lv, L, intervalOf("power"));
}

MindView shipMindView(Level& lv) {
  MindView v;
  Mind& M = mind(lv);
  v.awake = shipMindAwake(lv);
  v.name = mindName();
  v.cps = cfg().value("charactersPerSecond", 45.f);
  v.id = M.id; v.text = M.say.text; v.anim = M.say.anim; v.cps *= M.say.speed;
  v.more = !M.q.empty();
  v.talking = M.id > 0;
  if (!v.awake && M.id == 0) v.anim = "sleep";
  return v;
}

} // namespace dq
