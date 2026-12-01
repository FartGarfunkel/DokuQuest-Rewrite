// sim/villager_plans.cpp — a villager's day as data (docs/RESEARCH_IDEAS.md A1.1). data/villager_days.json holds
// activities: who does them (trades, "*" every grown villager, "child"), when (the hour as a share of the day, the
// weekday, the weather, the season, a chance a day, only once the day's work is done), how much they matter (priority)
// and the steps: go somewhere, sit, stay a while in a pose holding something and now and then saying a line, look, say,
// stand up, repeat. The highest-priority activity whose conditions hold has the villager, over the built-in day
// (sim/villager_ai.cpp brainInner); when it's done, or its time is past, the built-in day goes on. A meal at home that's
// due comes first (they shelter from the rain at their table anyway).
#include "sim/villagers_internal.h"
#include "sim/weather.h"
#include "sim/creature.h"
#include "core/registry.h"
#include "world/world.h"
#include "common/fs.h"
#include "common/noise.h"
#include <unordered_set>

namespace dq {

namespace {

struct PlanAct {
  std::string name; int prio = 0; bool loop = false;
  std::unordered_set<std::string> who; bool anyAdult = false, kids = false;
  json when = json::object();
  std::vector<json> steps;
  u32 nameHash = 0;
};
struct PlanData { std::vector<PlanAct> acts; json lines = json::object(); };

const PlanData& planData() {
  static const PlanData D = [] {
    PlanData d;
    auto r = readJson(dataDir() / "villager_days.json");
    if (!r || !r->is_object()) { DQ_WARN("villagers: data/villager_days.json missing"); return d; }
    if ((*r).contains("lines") && (*r)["lines"].is_object()) d.lines = (*r)["lines"];
    if ((*r).contains("activities") && (*r)["activities"].is_array())
      for (const json& a : (*r)["activities"]) {
        if (!a.is_object() || !a.contains("steps") || !a["steps"].is_array()) continue;
        PlanAct p; p.name = a.value("name", std::string("?")); p.prio = a.value("priority", 10); p.loop = a.value("loop", false);
        if (a.contains("who") && a["who"].is_array()) for (const json& w : a["who"]) if (w.is_string()) {
          const std::string s = w.get<std::string>();
          if (s == "*") p.anyAdult = true; else if (s == "child") p.kids = true; else p.who.insert(s);
        }
        if (a.contains("when") && a["when"].is_object()) p.when = a["when"];
        for (const json& st : a["steps"]) if (st.is_object()) p.steps.push_back(st);
        p.nameHash = (u32)std::hash<std::string>()(p.name);
        d.acts.push_back(std::move(p));
      }
    std::stable_sort(d.acts.begin(), d.acts.end(), [](const PlanAct& a, const PlanAct& b) { return a.prio > b.prio; });
    DQ_LOG("villagers: %zu day-plan activities", d.acts.size());
    return d;
  }();
  return D;
}

// a number or a [min, max] range, rolled for this villager, this step
float rollRange(const json& j, u32 h, float dflt) {
  if (j.is_number()) return j.get<float>();
  if (j.is_array() && j.size() == 2 && j[0].is_number() && j[1].is_number()) { const float a = j[0].get<float>(), b = j[1].get<float>(); return a + (b - a) * (float)((h >> 8) % 1000) / 999.f; }
  return dflt;
}

int poseFlag(const std::string& p) {
  static const std::unordered_map<std::string, int> P = {{"read", NP_READ}, {"fold", NP_FOLD}, {"work", NP_WORK}, {"hoe", NP_HOE}, {"bow", NP_BOW}, {"talk", NP_TALK}, {"wave", NP_WAVE}, {"eat", NP_EAT}};
  auto it = P.find(p); return it == P.end() ? 0 : it->second;
}

// the weather over the village now: 0 clear, 1 rain, 2 snow; thunder with it
struct Sky { int precip = 0; bool thunder = false; };
Sky skyAt(Level& lv, const Village& v) {
  Sky s; WeatherSystem* W = weatherOf(lv); if (!W) return s;
  World& w = lv.world(REALM_MAIN);
  // (a real spell of weather over the village, not a passing shower out of a clear sky: nobody runs in for that)
  if (W->stormKind() == "clear" || W->stormAt((float)v.x, (float)v.z) < 0.3f) return s;
  s.precip = W->precipAt(w, (float)v.x, (float)(W->topAt(w, v.x, v.z) + 1), (float)v.z);
  s.thunder = s.precip > 0 && W->stormKind() == "thunder" && W->stormAt((float)v.x, (float)v.z) > 0.3f;
  return s;
}

bool whoOk(const PlanAct& a, const std::string& job, bool child) {
  if (child) return a.kids;
  if (job == "guard") return a.who.count(job) > 0;   // (on duty: only what's written for guards)
  return a.anyAdult || a.who.count(job) > 0;
}

bool whenOk(Level& lv, const PlanAct& a, const Village& v, int idx, double ph, bool night, double freeFrom, const Sky& sky) {
  const json& W = a.when;
  if (W.contains("phase") && W["phase"].is_array() && W["phase"].size() == 2) {
    const double p0 = W["phase"][0].get<double>(), p1 = W["phase"][1].get<double>();
    if (p0 <= p1 ? (ph < p0 || ph >= p1) : (ph < p0 && ph >= p1)) return false;   // (a window may run past midnight)
  }
  if (W.contains("night") && W["night"].is_boolean() && W["night"].get<bool>() != night) return false;
  if (W.value("free", false) && ph < freeFrom) return false;   // (once the day's work is done)
  if (W.contains("weather") && W["weather"].is_array()) {
    bool any = false;
    for (const json& k : W["weather"]) if (k.is_string()) {
      const std::string s = k.get<std::string>();
      if ((s == "clear" && sky.precip == 0) || (s == "rain" && sky.precip == 1) || (s == "snow" && sky.precip == 2) || (s == "thunder" && sky.thunder) || (s == "wet" && sky.precip > 0)) any = true;
    }
    if (!any) return false;
  }
  if (W.contains("weekday") && W["weekday"].is_array()) {
    const int wd = (int)(((npcDay(lv) % 7) + 7) % 7); bool any = false;   // (day 0 of the seven: the rest day, the chapel's; day 3: market day)
    for (const json& k : W["weekday"]) { if ((k.is_string() && ((k == "rest" && wd == 0) || (k == "market" && wd == 3) || (k == "work" && wd != 0))) || (k.is_number() && k.get<int>() == wd)) any = true; }
    if (!any) return false;
  }
  if (W.contains("season") && W["season"].is_array()) {
    const int se = seasonOf(lv); bool any = false;
    static const char* SN[4] = {"spring", "summer", "autumn", "winter"};
    for (const json& k : W["season"]) if (se >= 0 && ((k.is_string() && k == SN[se]) || (k.is_number() && k.get<int>() == se))) any = true;
    if (se >= 0 && !any) return false;   // (seasons off: any season's will do)
  }
  if (W.contains("chance")) {
    const double c = W.value("chance", 1.0);
    if ((hash32((i32)v.seed, idx, (i32)npcDay(lv), (i32)a.nameHash) % 1000) >= (u32)(c * 1000)) return false;
  }
  return true;
}

// a named place: home, work, square, hall, inn, chapel (else a building of that type, or with that trade)
bool placeOf(Level& lv, const Village& v, int idx, const std::string& name, bool hasHome, ivec3 homeAt, vec3& out) {
  const VFolk* folk = idx >= 0 && idx < (int)v.folk.size() ? &v.folk[idx] : nullptr;
  if (name == "home") { if (!hasHome) return false; out = vec3(homeAt); return true; }
  if (name == "work") { if (!folk || !folk->hasWork) return false; out = vec3(folk->work); return true; }
  if (name == "square") { out = vec3((float)v.x, (float)v.y + 1, (float)v.z); return true; }
  if (name == "inn") { if (const VBld* b = innOf(v)) { out = vec3(b->door); return true; } return false; }
  for (const VBld& b : v.blds) if (b.type == name || b.job == name) { out = b.hasMid ? vec3(b.mid) : vec3(b.door); return true; }
  return false;
}

// the seat this activity wants: at the home table, the inn's tables, or the nearest free bench of the village's
struct SeatPick { bool ok = false; ivec3 at{0}; int f = 0; };
SeatPick seatFor(Level& lv, Creature& e, const Village& v, int idx, const std::string& kind, bool hasHome, ivec3 homeAt, const std::vector<VSeatSpot>& seats, double now) {
  SeatPick sp;
  if (kind == "home_table" || kind == "inn_table") {
    const VBld* inn = kind == "inn_table" ? innOf(v) : nullptr;
    if (kind == "home_table" && !hasHome) return sp;
    if (kind == "inn_table" && !inn) return sp;
    const VMealSeat* m = mealSeatFor(lv, kind == "home_table" ? homeTableSeats(lv, v, homeAt) : innTableSeats(lv, *inn), e, idx, now);
    if (m) { sp.ok = true; sp.at = m->at; sp.f = m->f; }
    return sp;
  }
  // a bench: the nearest free one (held for it a few seconds at a time, like a table's seat)
  auto& held = mealHeld();
  float best = 1e9f;
  for (const VSeatSpot& s : seats) {
    if (!reg().block(lv.world(REALM_MAIN).getBlock(s.at.x, s.at.y, s.at.z)).has("seat") || seatTakenByPlayer(lv, s.at)) continue;
    auto it = held.find(seatKey(s.at));
    if (it != held.end() && it->second.first != e.id && it->second.second > now) continue;
    const float d = std::hypot(s.at.x + 0.5f - e.pos.x, s.at.z + 0.5f - e.pos.z);
    if (d < best) { best = d; sp.ok = true; sp.at = s.at; sp.f = s.f; }
  }
  if (sp.ok) held[seatKey(sp.at)] = {e.id, now + 4};
  return sp;
}

std::string lineOf(const std::string& cat, u32 h) {
  const json& L = planData().lines;
  if (!L.contains(cat) || !L[cat].is_array() || L[cat].empty()) return std::string();
  const json& a = L[cat]; const json& one = a[(h >> 4) % a.size()];
  return one.is_string() ? one.get<std::string>() : std::string();
}

void sayLine(Level& lv, Creature& e, const std::string& text) {
  if (text.empty()) return;
  static int serial = 1 << 22;
  e.data["npc"]["say"] = json{{"t", text}, {"k", ++serial}, {"d", 3.0f}};
  npcSay(lv, e, text, 0.45f);
}

// the item a step puts in their hand: one item, or by trade ({"farmer": "wheat", "*": "stick"})
std::string heldFor(const json& h, const std::string& job) {
  if (h.is_string()) return h.get<std::string>();
  if (h.is_object()) { if (h.contains(job) && h[job].is_string()) return h[job].get<std::string>(); if (h.contains("*") && h["*"].is_string()) return h["*"].get<std::string>(); }
  return std::string();
}

void endPlan(Creature& e, NpcMind& M) {
  M.planAct = -1; M.planStep = 0; M.planLoops = -1; M.planT = 0; M.planGoalSet = false; M.planSeated = false; M.planStarted = false;
  (void)e;   // (the hand's item goes back with the built-in day's own: villager_ai.cpp taskHeld)
}

} // namespace

OptMove npcPlan(Level& lv, Creature& e, NpcMind& M, json& N, const Village& v, int idx, double ph, bool night, double freeFrom, bool mealNow,
                bool hasHome, ivec3 homeAt, const std::vector<VSeatSpot>& seats, float dt) {
  const PlanData& D = planData();
  if (D.acts.empty()) return std::nullopt;
  VillagerSystem* S = vsys(lv); if (!S) return std::nullopt;
  const std::string job = N.value("j", std::string("none"));
  const bool child = npcIsChild(lv, v.id, idx);
  const i64 day = npcDay(lv);
  // ---- which activity (every half second): the highest priority whose conditions hold; one finished today is done
  if ((M.planCheckT -= dt) <= 0 || M.planAct >= (int)D.acts.size()) {
    M.planCheckT = 0.5f;
    const Sky sky = skyAt(lv, v);
    int pick = -1;
    if (!mealNow) for (int i = 0; i < (int)D.acts.size(); i++) {
      const PlanAct& a = D.acts[i];
      if (!whoOk(a, job, child)) continue;
      if (!a.loop) { auto it = M.planDone.find(i); if (it != M.planDone.end() && it->second == day) continue; }
      if (!whenOk(lv, a, v, idx, ph, night, freeFrom, sky)) continue;
      pick = i; break;
    }
    if (pick != M.planAct) { endPlan(e, M); if (pick >= 0) { M.planAct = pick; M.planStep = 0; } }
  }
  if (M.planAct < 0) { if (N.contains("pa")) N.erase("pa"); return std::nullopt; }
  const PlanAct& A = D.acts[M.planAct];
  N["pa"] = A.name;   // (what has them: tests, the debug overlay)
  if (M.planStep >= (int)A.steps.size()) {   // done: once a day (a loop starts over while it holds)
    if (A.loop) M.planStep = 0;
    else { M.planDone[M.planAct] = day; endPlan(e, M); N.erase("pa"); return std::nullopt; }
  }
  const json& st = A.steps[M.planStep];
  const u32 h = hash32((i32)e.id, M.planStep, (i32)day, (i32)A.nameHash);
  auto next = [&]() { M.planStep++; M.planStarted = false; M.planGoalSet = false; M.planT = 0; };
  // sat (by a sit step earlier): held there, facing the way the seat faces, till a stand step or the activity's end
  auto holdSeat = [&]() {
    e.pos = vec3(M.planSeat.x + 0.5f, M.planSeat.y + 0.25f, M.planSeat.z + 0.5f);
    e.yaw = std::atan2((float)-DXL[M.planSeatF], (float)-DZL[M.planSeatF]);
    e.vel = vec3(0); e.noGravity = true; e.lockMove = true; e.seatedPin = true; M.pinned = true; M.hasPath = false;
    M.pose |= NP_SIT; mealHeld()[seatKey(M.planSeat)] = {e.id, S->now + 4};
  };
  if (M.planSeated && seatTakenByPlayer(lv, M.planSeat)) M.planSeated = false;   // (you sat down in it: up they get)
  if (M.planSeated && !reg().block(lv.world(REALM_MAIN).getBlock(M.planSeat.x, M.planSeat.y, M.planSeat.z)).has("seat")) M.planSeated = false;
  // ---- the step
  if (st.contains("go") && st["go"].is_string()) {
    if (!M.planGoalSet) {
      vec3 at;
      if (!placeOf(lv, v, idx, st["go"].get<std::string>(), hasHome, homeAt, at)) { next(); return Move{0, e.yaw}; }
      const float r = st.value("r", 0.f);
      if (r > 0) { const float ang = (float)(h % 6283) / 1000.f, d = r * (float)((h >> 12) % 1000) / 1000.f; at += vec3(std::cos(ang) * d, 0, std::sin(ang) * d); }
      M.planGoal = at; M.planGoalSet = true; M.stuckGo = 0; M.planSeated = false;
    }
    if (OptMove m = npcGo(lv, e, M, M.planGoal + vec3(0.5f, 0, 0.5f), dt, e.T->speed * 0.42f)) {
      if (M.stuckGo > 8) { M.stuckGo = 0; next(); }   // (no way there: on with the rest)
      return *m;
    }
    next(); return Move{0, e.yaw};
  }
  if (st.contains("sit") && st["sit"].is_string()) {
    if (!M.planStarted) {
      const SeatPick sp = seatFor(lv, e, v, idx, st["sit"].get<std::string>(), hasHome, homeAt, seats, S->now);
      if (!sp.ok) { if (st.value("optional", false)) { next(); return Move{0, e.yaw}; } M.planDone[M.planAct] = day; endPlan(e, M); N.erase("pa"); return std::nullopt; }
      M.planSeat = sp.at; M.planSeatF = sp.f; M.planStarted = true; M.stuckGo = 0; M.planT = 0;
    }
    mealHeld()[seatKey(M.planSeat)] = {e.id, S->now + 4};
    const bool there = std::hypot(M.planSeat.x + 0.5f - e.pos.x, M.planSeat.z + 0.5f - e.pos.z) < 1.3f && std::fabs(e.pos.y - M.planSeat.y) < 1.2f;
    if (!there) {
      M.planT += dt;
      if (M.stuckGo > 6 || M.planT > 60) { M.stuckGo = 0; if (st.value("optional", false)) { next(); return Move{0, e.yaw}; } M.planDone[M.planAct] = day; endPlan(e, M); N.erase("pa"); return std::nullopt; }
      if (OptMove m = npcGo(lv, e, M, vec3(M.planSeat.x + 0.5f, M.planSeat.y, M.planSeat.z + 0.5f), dt, e.T->speed * 0.42f)) return *m;
    }
    M.planSeated = true; holdSeat(); next(); return Move{0, e.yaw};
  }
  if (st.contains("stand")) { M.planSeated = false; next(); return Move{0, e.yaw}; }
  if (st.contains("say")) {
    if (st["say"].is_string() && !st.contains("stay")) { sayLine(lv, e, lineOf(st["say"].get<std::string>(), h)); if (M.planSeated) holdSeat(); next(); return Move{0, e.yaw}; }
  }
  if (st.contains("repeat")) {   // back k steps, so many times
    if (M.planLoops < 0) M.planLoops = (int)rollRange(st.value("times", json(2)), h, 2);
    if (M.planLoops-- > 0) { M.planStep = std::max(0, M.planStep - std::max(1, st.value("repeat", 1))); M.planStarted = false; M.planGoalSet = false; M.planT = 0; }
    else { M.planLoops = -1; next(); }
    if (M.planSeated) holdSeat();
    return Move{0, e.yaw};
  }
  if (st.contains("stay") || st.contains("look")) {
    if (!M.planStarted) { M.planStarted = true; M.planT = st.contains("stay") ? rollRange(st["stay"], h, 20) : 0.5f; M.planSayT = rollRange(st.value("every", json::array({8, 16})), h ^ 0x9E37u, 10) * 0.5f; }
    M.planT -= dt;
    if (M.planSeated) holdSeat();
    else {   // standing: face the place it names, else whoever's speaking (a talk), else as they were
      if (st.contains("face") && st["face"].is_string()) { vec3 at; if (placeOf(lv, v, idx, st["face"].get<std::string>(), hasHome, homeAt, at)) e.yaw = turnTo(e.yaw, std::atan2(-(at.x + 0.5f - e.pos.x), -(at.z + 0.5f - e.pos.z)), dt * 4); }
      if (st.contains("look") && st["look"].is_string()) { vec3 at; if (placeOf(lv, v, idx, st["look"].get<std::string>(), hasHome, homeAt, at)) e.yaw = std::atan2(-(at.x + 0.5f - e.pos.x), -(at.z + 0.5f - e.pos.z)); }
      e.vel.x = e.vel.z = 0;
    }
    if (st.contains("pose") && st["pose"].is_string()) M.pose |= poseFlag(st["pose"].get<std::string>());
    if (st.contains("hold")) {
      const std::string it = heldFor(st["hold"], job);
      if (!it.empty() && reg().item(it)) { if (M.planSeated) M.sitHeld = it; else if (e.heldItem != it) { e.heldItem = it; M.taskHeld = true; } }
    }
    if (st.contains("say") && st["say"].is_string() && (M.planSayT -= dt) <= 0) {
      M.planSayT = rollRange(st.value("every", json::array({8, 16})), hash32((i32)e.id, (i32)(S->now * 10), 3, 4), 10);
      if (!(M.pose & NP_TALK)) sayLine(lv, e, lineOf(st["say"].get<std::string>(), hash32((i32)e.id, (i32)(S->now * 7), 1, 2)));
    }
    if (st.value("social", false)) if (OptMove m = npcSocial(lv, e, M, v, idx, dt, M.planSeated)) { if (M.planSeated) holdSeat(); return *m; }
    if (M.planT <= 0) next();
    return Move{0, e.yaw};
  }
  next();   // (a step we don't know: skipped)
  return Move{0, e.yaw};
}

} // namespace dq
