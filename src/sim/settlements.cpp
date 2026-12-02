// sim/settlements.cpp — see settlements.h.
#include "sim/settlements.h"
#include "sim/villagers_internal.h"
#include "sim/beds.h"
#include "sim/content.h"
#include "sim/crafting.h"
#include "sim/creature.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/wallet.h"
#include "sim/commands.h"
#include "core/tech_modules.h"
#include "core/registry.h"
#include "gen/far_sites.h"
#include "gen/far_life.h"
#include "gen/generator.h"
#include "gen/planet_record.h"
#include "gen/space_bodies.h"
#include "common/seeds.h"
#include "world/world.h"
#include "world/dims.h"
#include "world/dirs.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <set>

namespace dq {

void openScreen(Level& lv, const Player& p, const std::string& kind, const json& opts);   // sim/gameplay.cpp
Player* playerNamed(Level& lv, const std::string& name);                                    // sim/redstone.h

namespace {
const json& T() { return settleTable(); }
const json& J(const json& j, const char* k) { static const json none = json::object(); auto it = j.find(k); return it != j.end() ? *it : none; }
const json& Jarr(const json& j, const char* k) { static const json none = json::array(); auto it = j.find(k); return it != j.end() && it->is_array() ? *it : none; }
float hdg(vec3 from, vec3 to) { return std::atan2(-(to.x - from.x), -(to.z - from.z)); }
float yawOf(int dir) { return std::atan2((float)-DIRX[dir & 3], (float)-DIRZ[dir & 3]); }
const char* compassWord(float dx, float dz) {
  static const char* W[8] = {"north", "north-east", "east", "south-east", "south", "south-west", "west", "north-west"};
  const int k = (int)std::lround(std::atan2(dx, -dz) / 0.785398f);
  return W[((k % 8) + 8) % 8];
}
std::string nameOf(const std::string& k) { const ItemDef* d = reg().item(k); return d ? d->name : k; }
std::string sub(std::string s, const std::map<std::string, std::string>& M) {
  for (auto& [a, b] : M) { size_t at; while ((at = s.find(a)) != std::string::npos) s.replace(at, a.size(), b); }
  return s;
}
const DimGenerator* landGenOf(Level& lv, int realm) {
  if (realm < REALM_FAR0) return nullptr;
  World& w = lv.world(realm);
  return w.gen ? w.gen->forDim(DIM_OVERWORLD) : nullptr;
}
std::string worldKeyOf(int realm) { const BodyCard* b = bodyOfRealm(realm); return b ? b->key : std::string(); }
int BASE() { return dimBase(DIM_OVERWORLD); }
vec3 spotPos(const SettleSpot& s) { return vec3(s.at.x + 0.5f, (float)(s.at.y + BASE()), s.at.z + 0.5f); }
json& mine(Player& p) {
  if (!p.data.is_object()) p.data = json::object();
  json& S = p.data["settle"];
  if (!S.is_object()) S = json::object();
  for (const char* k : {"rep", "q"}) if (!S.contains(k) || !S[k].is_object()) S[k] = json::object();
  return S;
}
const json& mineC(const Player& p) {
  static const json none = json::object();
  if (!p.data.is_object() || !p.data.contains("settle") || !p.data["settle"].is_object()) return none;
  return p.data["settle"];
}
const json& cultureOf(const std::string& people) { return J(J(T(), "cultures"), people.c_str()); }
std::string peopleName(const std::string& people) { return cultureOf(people).value("name", people); }
int dayLen() { return 1200; }
}  // namespace

// ---------------------------------------------------------------------------------------------------------------- where
json settleSiteJson(const SettleSite& s) { return json::array({s.x, s.z, s.F, s.size, s.people, s.h, s.order}); }
bool settleSiteFrom(const json& j, SettleSite& s) {
  if (!j.is_array() || j.size() < 6) return false;
  s.x = j[0].get<int>(); s.z = j[1].get<int>(); s.F = j[2].get<int>(); s.size = j[3].get<std::string>(); s.people = j[4].get<std::string>(); s.h = j[5].get<u32>();
  s.order = j.size() > 6 ? j[6].get<int>() : 2;
  return true;
}
std::vector<SettleRef> settlementsNear(Level& lv, int realm, vec3 at, float pad) {
  std::vector<SettleRef> out;
  const DimGenerator* g = landGenOf(lv, realm);
  if (!g) return out;
  std::vector<SettleSite> v;
  const int x = (int)std::floor(at.x), z = (int)std::floor(at.z), r = (int)pad;
  g->settlesIn(x - r, z - r, x + r, z + r, v);
  for (const SettleSite& s : v) if (auto p = settlePlan(s)) out.push_back({p, s, realm});
  return out;
}
SettleRef settlementAtPos(Level& lv, int realm, vec3 at) {
  for (const SettleRef& r : settlementsNear(lv, realm, at, SETTLE_REACH))
    if (std::hypot(at.x - r.plan->cx, at.z - r.plan->cz) <= r.plan->reach + 1) return r;
  return {};
}
const json* settlerOf(const Entity& e) {
  if (!e.data.is_object()) return nullptr;
  auto it = e.data.find("folk");
  return it != e.data.end() && it->is_object() && it->contains("v") ? &*it : nullptr;
}
SettleRef settlementOf(const Entity& e) {
  const json* F = settlerOf(e);
  SettleRef r;
  if (!F || !settleSiteFrom(F->value("site", json()), r.site)) return r;
  r.plan = settlePlan(r.site); r.realm = e.realm;
  return r;
}

// ---------------------------------------------------------------------------------------------------------------- the day
std::string settleActivity(const std::string& role, float sun, bool rising, u32 seed) {
  const bool night = sun < -0.06f, dusk = !night && !rising && sun < 0.22f, dawn = !night && rising && sun < 0.1f;
  if (role == "guard") return night ? "watch" : (seed & 1) ? "patrol" : (sun > 0.5f ? "watch" : "patrol");
  if (night) return "sleep";
  if (role == "innkeeper") return "work";
  if (dusk) return (seed % 5 == 0) ? "wander" : "tavern";
  if (dawn) return role == "folk" ? "wander" : "work";
  if (role == "folk") return ((seed >> 3) % 3 == 0 && sun < 0.45f) ? "tavern" : "wander";
  if (role == "leader" && !rising && sun < 0.45f) return "wander";
  return "work";
}
std::string settleRoleTitle(const std::string& role) { return J(J(T(), "roles"), role.c_str()).value("title", std::string()); }

std::string settleLine(Level& lv, const Entity& npc, int k) {
  const json* F = settlerOf(npc);
  if (!F) return std::string();
  const SettleRef R = settlementOf(npc);
  const json& TK = J(T(), "talk");
  const u32 h = hash32((i32)F->value("s", 0u), k, (int)lv.info.day, 0x7A1C);
  const std::string role = F->value("k", std::string("settle_folk")).substr(7);
  std::string biome = "wild";
  if (const PlanetRecord* P = planetRecord(worldKeyOf(npc.realm), lv.info.seed)) biome = P->biome;
  const std::map<std::string, std::string> M = {{"{place}", R.plan ? R.plan->name : std::string("here")}, {"{people}", peopleName(F->value("pk", std::string("human")))},
                                                {"{biome}", biome}, {"{age}", std::to_string(40 + (int)(h % 260))}, {"{name}", F->value("n", std::string())}};
  auto pick = [&](const json& L, u32 hh) -> std::string { return L.is_array() && !L.empty() ? sub(L[(size_t)(hh % L.size())].get<std::string>(), M) : std::string(); };
  if (F->value("p", 0) & NP_SLEEP) return pick(J(TK, "night"), h);
  if (k % 3 == 0) return pick(J(TK, "greet"), h);
  if (k % 3 == 1) { const std::string s = pick(J(J(TK, "role"), role.c_str()), h >> 3); if (!s.empty()) return s; }
  return pick(J(TK, "world"), h >> 5);
}

// ---------------------------------------------------------------------------------------------------------------- standing
double settleRep(const Player& p, const std::string& people) { return J(mineC(p), "rep").value(people, 0.0); }
int settleStep(double rep) {
  const json& at = Jarr(J(T(), "standing"), "at");
  int s = 0;
  for (size_t i = 0; i < at.size(); i++) if (rep >= at[i].get<double>()) s = (int)i;
  return s;
}
const char* settleStepName(int step) {
  static const char* N[] = {"Stranger", "Visitor", "Friend", "Trusted", "Honoured", "Hero"};
  return N[std::clamp(step, 0, 5)];
}
void settleRepAdd(Level& lv, Player& p, const std::string& people, double n) {
  json& R = mine(p)["rep"];
  const double was = R.value(people, 0.0), now = std::max(-50.0, was + n);
  R[people] = std::round(now * 100) / 100;
  if (settleStep(now) > settleStep(was) && lv.fx) lv.fx->message(p.id, "The " + peopleName(people) + " now count you their " + settleStepName(settleStep(now)) + ".", "rare");
}

// ---------------------------------------------------------------------------------------------------------------- trade
std::vector<SettleLine> settleLines(Level& lv, const Player& p, const SettlePlan& s, int folk) {
  std::vector<SettleLine> out;
  if (folk < 0 || folk >= (int)s.folk.size()) return out;
  const std::string& role = s.folk[(size_t)folk].role;
  const int step = settleStep(settleRep(p, s.people));
  const double k = J(T(), "standing").value("discount", 0.05);
  const json& L = Jarr(J(J(T(), "roles"), role.c_str()), "lines");
  int i = 0;
  for (const json& l : L) {
    SettleLine x; x.item = l.value("item", std::string()); x.n = l.value("n", 1); x.sells = l.value("sells", true); x.standing = l.value("standing", 0);
    const int base = l.value("price", 1);
    x.price = std::max(1, (int)std::lround(x.sells ? base * (1 - k * step) : base * (1 + k * step)));
    x.locked = x.standing > step;
    if (x.item.rfind("tech:", 0) == 0) {
      x.roll = x.item.substr(5);
      x.rollSeed = seeds::mix64(((u64)s.seed << 24) ^ ((u64)folk << 12) ^ (u64)i ^ ((u64)lv.info.day << 40));
      const std::string id = rollTechModuleId(x.rollSeed, x.roll, 1);
      x.shown = id.empty() ? std::string("Upgrade Module") : techModuleName(rollTechModule(id));
    } else if (x.item == "room") x.shown = "A bed for the night";
    else x.shown = nameOf(x.item);
    out.push_back(x);
    i++;
  }
  return out;
}
int settlePurse(Player& p) { return coinsCarried(p) + (int)std::min<i64>(walletBalance(p), 1000000000); }
namespace {
bool pay(Level& lv, Player& p, int price, const std::string& what) {
  if (settlePurse(p) < price) return false;
  Bags b{&p.inv, nullptr};
  const int carried = coinsCarried(p), fromBag = std::min(carried, price);
  if (fromBag > 0) b.remove(WALLET_COIN, fromBag);
  if (price - fromBag > 0) walletPay(lv, p, price - fromBag, what);
  return true;
}
void giveCoins(Level& lv, Player& p, int n) { while (n > 0) { const int k = std::min(n, 64); giveOrDrop(lv, p, ItemStack(WALLET_COIN, k)); n -= k; } }
void grantXp(Level& lv, Player& p, int xp) { if (contentHooks().grantXp) contentHooks().grantXp(lv, p, xp, p.pos); else p.xp += xp; }
}  // namespace

bool settleDeal(Level& lv, Player& p, const SettlePlan& s, int folk, int line, std::string& said) {
  const auto L = settleLines(lv, p, s, folk);
  if (line < 0 || line >= (int)L.size()) return false;
  const SettleLine& t = L[(size_t)line];
  if (t.locked) { said = "I keep that for friends of the " + peopleName(s.people) + ". You're a " + settleStepName(settleStep(settleRep(p, s.people))) + " to us yet."; return false; }
  if (t.item == "room") return settleRentRoom(lv, p, s, said);
  Bags bags{&p.inv, nullptr};
  if (t.sells) {
    if (!pay(lv, p, t.price, t.shown)) { said = "That's " + coinText(t.price) + ", and you've " + coinText(settlePurse(p)) + "."; return false; }
    if (!t.roll.empty()) { const std::string id = rollTechModuleId(t.rollSeed, t.roll, 1); if (!id.empty()) giveOrDrop(lv, p, techModuleStack(id)); }
    else giveOrDrop(lv, p, ItemStack(t.item, t.n));
    said = "Bought " + std::to_string(t.n) + " " + t.shown + " for " + coinText(t.price) + ".";
  } else {
    if (bags.count(t.item) < t.n) { said = "I'd want " + std::to_string(t.n) + " " + t.shown + ". You've " + std::to_string(bags.count(t.item)) + "."; return false; }
    bags.remove(t.item, t.n);
    giveCoins(lv, p, t.price);
    said = "Sold " + std::to_string(t.n) + " " + t.shown + " for " + coinText(t.price) + ".";
  }
  settleRepAdd(lv, p, s.people, 0.2);
  return true;
}

// ---------------------------------------------------------------------------------------------------------------- quests
namespace {
std::string qidOf(const SettlePlan& s, int folk, i64 day) { return s.id + "|" + std::to_string(folk) + "|" + std::to_string(day); }
const json& QT(const std::string& kind) { return J(J(T(), "quests"), kind.c_str()); }
int rangeOf(const json& a, u64 h, int lo, int hi) {
  if (a.is_array() && a.size() == 2) { lo = a[0].get<int>(); hi = a[1].get<int>(); }
  return hi <= lo ? lo : lo + (int)(h % (u64)(hi - lo + 1));
}
// a world's beast to hunt: one of its own that hunts (else its biggest kind), else a marauder chief
std::string huntBeast(Level& lv, int realm, u64 h, std::string& label) {
  label = "marauder chief";
  if (const PlanetRecord* P = planetRecord(worldKeyOf(realm), lv.info.seed)) {
    const json far = P->card.value("farLife", json::object());
    std::vector<std::string> hunters, big;
    for (const json& sp : far.value("species", json::array())) {
      const std::string role = sp.value("role", std::string()), key = sp.value("key", std::string());
      if (key.empty()) continue;
      if (role == "hunter") hunters.push_back(key);
      else if (role == "giant" || role == "grazer") big.push_back(key);
    }
    const auto& L = !hunters.empty() ? hunters : big;
    if (!L.empty()) {
      const std::string k = L[(size_t)(h % L.size())];
      if (ensureFarSpecies(k)) { const CreatureType* d = creatureType(k); label = d && !d->label.empty() ? d->label.substr(d->label.find(' ') + 1) : "beast"; return k; }
    }
  }
  return "raider";
}
// the nearest far site out on the land between lo and hi blocks from a place
bool findSite(Level& lv, int realm, int x, int z, int lo, int hi, FarSite& out) {
  const DimGenerator* g = landGenOf(lv, realm);
  if (!g) return false;
  std::vector<FarSite> v; g->sitesIn(x - hi, z - hi, x + hi, z + hi, v);
  float best = 1e9f; bool got = false;
  for (const FarSite& s : v) {
    const float d = std::hypot((float)(s.x - x), (float)(s.z - z));
    if (d < lo || d > hi || d >= best) continue;
    best = d; out = s; got = true;
  }
  return got;
}
}  // namespace

json settleOffer(Level& lv, const Player& p, const SettlePlan& s, int folk, int realm) {
  if (folk < 0 || folk >= (int)s.folk.size()) return nullptr;
  const SettleFolk& fk = s.folk[(size_t)folk];
  const json& R = J(J(T(), "roles"), fk.role.c_str());
  const i64 day = lv.info.day;
  const u64 h = seeds::mix64(((u64)s.seed << 20) ^ ((u64)folk << 8) ^ (u64)day * 0x9E3779B97F4A7C15ull);
  const std::string qid = qidOf(s, folk, day);
  const json& done = J(mineC(p), "done");
  if (done.is_object() && done.contains(qid)) return nullptr;   // (done today already)
  if (seeds::unit(h) >= R.value("questChance", 0.5)) return nullptr;
  const json& kinds = Jarr(R, "quests");
  if (kinds.empty()) return nullptr;
  std::string kind = kinds[(size_t)((h >> 8) % kinds.size())].get<std::string>();
  const json& Q = QT(kind);
  const u64 h2 = seeds::mix64(h ^ 0x51), h3 = seeds::mix64(h ^ 0x52);
  const std::string giverName = npcName(fk.seed);
  json q = {{"id", qid}, {"kind", kind}, {"v", s.id}, {"site", settleSiteJson(SettleSite{s.cx, s.cz, s.F, s.size, s.people, 0, s.seed})}, {"giver", folk},
            {"gn", giverName}, {"gp", fk.people}, {"place", s.name}, {"realm", realm}, {"world", worldKeyOf(realm)}, {"day", day}};
  const int step = settleStep(settleRep(p, s.people));
  q["pay"] = rangeOf(J(Q, "pay"), h2, 6, 14) + step * 2;
  q["rep"] = Q.value("rep", 3); q["xp"] = Q.value("xp", 6);
  const json& texts = Jarr(Q, "text");
  std::string text = texts.empty() ? std::string() : texts[(size_t)(h3 % texts.size())].get<std::string>();
  std::map<std::string, std::string> M = {{"{place}", s.name}};
  if (kind == "hunt") {
    std::string label; const std::string beast = huntBeast(lv, realm, h2, label);
    const float a = (float)((h3 >> 16) % 6283) / 1000.f; const int d = rangeOf(J(Q, "dist"), h3 >> 4, 70, 140);
    const int tx = s.cx + (int)std::lround(std::cos(a) * d), tz = s.cz + (int)std::lround(std::sin(a) * d);
    q["beast"] = beast; q["label"] = label; q["tx"] = tx; q["tz"] = tz; q["need"] = 1;
    M["{beast}"] = label; M["{dir}"] = compassWord((float)(tx - s.cx), (float)(tz - s.cz)); M["{d}"] = std::to_string(d);
  } else if (kind == "find") {
    FarSite fs;
    const json& dr = J(Q, "dist");
    if (findSite(lv, realm, s.cx, s.cz, dr.is_array() ? dr[0].get<int>() : 80, dr.is_array() ? dr[1].get<int>() : 700, fs)) {
      const std::string nm = farSiteInfo(fs.kind).value("name", std::string("a place"));
      q["tx"] = fs.x; q["tz"] = fs.z; q["siteKind"] = fs.kind; q["need"] = 1;
      std::string an = nm; if (!an.empty()) an[0] = (char)std::tolower((unsigned char)an[0]);
      M["{site}"] = (an.rfind("a", 0) == 0 || an.rfind("e", 0) == 0 || an.rfind("o", 0) == 0 ? "an " : "a ") + an;
      M["{dir}"] = compassWord((float)(fs.x - s.cx), (float)(fs.z - s.cz)); M["{d}"] = std::to_string((int)std::lround(std::hypot((double)(fs.x - s.cx), (double)(fs.z - s.cz))));
    } else kind = "fetch";   // (no site out there: a fetch instead)
  }
  if (kind == "deliver") {
    // to another settlement's folk on this world when one is within reach, else to someone across town
    int toFolk = -1; std::string toId = s.id, toPlace = s.name; json toSite = q["site"]; int tx = s.cx, tz = s.cz;
    for (const SettleRef& o : settlementsNear(lv, realm, vec3(s.cx, 0, s.cz), 1500)) {
      if (!o.plan || o.plan->id == s.id || o.plan->folk.empty()) continue;
      toId = o.plan->id; toPlace = o.plan->name; toSite = settleSiteJson(o.site); tx = o.plan->cx; tz = o.plan->cz;
      for (size_t i = 0; i < o.plan->folk.size(); i++) if (o.plan->folk[i].role == "leader") toFolk = (int)i;
      if (toFolk < 0) toFolk = (int)(h2 % o.plan->folk.size());
      break;
    }
    if (toId == s.id) {
      for (size_t i = 0; i < s.folk.size(); i++) { const size_t j = (i + (size_t)(h2 % s.folk.size())) % s.folk.size(); if ((int)j != folk && s.folk[j].role != "guard") { toFolk = (int)j; break; } }
      if (toFolk < 0) kind = "fetch";
    }
    if (kind == "deliver") {
      SettleSite ts; settleSiteFrom(toSite, ts);
      auto tp = settlePlan(ts);
      const std::string toName = tp && toFolk < (int)tp->folk.size() ? npcName(tp->folk[(size_t)toFolk].seed) : std::string("someone");
      q["to"] = toId; q["toFolk"] = toFolk; q["toName"] = toName; q["toPlace"] = toPlace; q["toSite"] = toSite; q["tx"] = tx; q["tz"] = tz; q["need"] = 1;
      M["{to}"] = toName; M["{place}"] = toId == s.id ? s.name + " (across town)" : toPlace;
    }
  }
  if (kind == "defend") {
    q["raiders"] = rangeOf(J(Q, "raiders"), h2 >> 6, 3, 6) + (s.size == "town" ? 1 : 0); q["delay"] = rangeOf(J(Q, "delay"), h3 >> 7, 25, 50); q["need"] = 1;
  }
  if (kind == "fetch") {
    const json& Qf = QT("fetch");
    const json& items = Jarr(Qf, "items");
    // (only the four basics every world gives: never a fetch that can't be done)
    static const char* BASICS[] = {"biomass", "aerium", "salt_crystal", "iron_dust"};
    std::string item = BASICS[(h2 >> 3) % 4];
    (void)items;
    q["kind"] = "fetch"; q["item"] = item; q["need"] = rangeOf(J(Qf, "need"), h3 >> 9, 6, 16);
    q["pay"] = rangeOf(J(Qf, "pay"), h2, 6, 14) + step * 2; q["rep"] = Qf.value("rep", 3); q["xp"] = Qf.value("xp", 6);
    const json& tf = Jarr(Qf, "text");
    text = tf.empty() ? text : tf[(size_t)(h3 % tf.size())].get<std::string>();
    M["{item}"] = nameOf(item); M["{n}"] = std::to_string(q["need"].get<int>());
  }
  q["kind"] = kind;
  q["text"] = sub(text, M);
  // what it pays beside its coins: by your standing, a rolled tech module or a piece of gear
  const json& PY = J(T(), "pay");
  const json& tc = Jarr(PY, "techChance");
  const double techP = tc.size() > (size_t)step ? tc[(size_t)step].get<double>() : 0;
  const u64 h4 = seeds::mix64(h ^ 0x54);
  if (seeds::unit(h4) < techP) { static const char* TG[] = {"tool", "suit", "ship"}; q["tech"] = rollTechModuleId(seeds::mix64(h4 ^ 0x77), TG[(h4 >> 8) % 3], 1 + step / 2); }
  else if (seeds::unit(seeds::mix64(h4 ^ 0x55)) < PY.value("gearChance", 0.3)) { const json& g = Jarr(PY, "gear"); if (!g.empty()) q["gear"] = g[(size_t)((h4 >> 12) % g.size())]; }
  return q;
}

json* settleQuest(Player& p, const std::string& qid) {
  json& Q = mine(p)["q"];
  auto it = Q.find(qid);
  return it != Q.end() && it->is_object() ? &*it : nullptr;
}
std::vector<std::string> settleQuestsFrom(const Player& p, const std::string& sid, int folk) {
  std::vector<std::string> out;
  const json& Q = J(mineC(p), "q");
  for (auto& [k, q] : Q.items()) if (q.is_object() && q.value("v", std::string()) == sid && (folk < 0 || q.value("giver", -1) == folk)) out.push_back(k);
  return out;
}
bool settleQuestReady(Level& lv, const Player& p, const json& q) {
  (void)lv;
  const std::string kind = q.value("kind", std::string());
  if (kind == "fetch") { Bags b{const_cast<std::vector<ItemStack>*>(&p.inv), nullptr}; return b.count(q.value("item", std::string())) >= q.value("need", 1); }
  if (kind == "deliver") return false;   // (it's done in the hands of the one it's for)
  return q.value("have", 0) >= q.value("need", 1);
}
std::string settleQuestStatus(Level& lv, const Player& p, const json& q) {
  const std::string kind = q.value("kind", std::string());
  if (settleQuestReady(lv, p, q)) return "Done: back to " + q.value("gn", std::string("them")) + " in " + q.value("place", std::string("town"));
  auto dirTo = [&]() -> std::string {
    const float dx = q.value("tx", 0) + 0.5f - p.pos.x, dz = q.value("tz", 0) + 0.5f - p.pos.z;
    return std::to_string((int)std::lround(std::hypot(dx, dz))) + " blocks " + compassWord(dx, dz);
  };
  if (kind == "fetch") { Bags b{const_cast<std::vector<ItemStack>*>(&p.inv), nullptr}; return "Bring " + std::to_string(q.value("need", 1)) + " " + nameOf(q.value("item", std::string())) + " (" + std::to_string(b.count(q.value("item", std::string()))) + " so far)"; }
  if (kind == "hunt") return "Hunt the " + q.value("label", std::string("beast")) + ": " + dirTo();
  if (kind == "find") return "Find the " + farSiteInfo(q.value("siteKind", std::string())).value("name", std::string("place")) + ": " + dirTo();
  if (kind == "deliver") return "Take the parcel to " + q.value("toName", std::string("them")) + " in " + q.value("toPlace", std::string("town")) + (q.value("to", std::string()) == q.value("v", std::string()) ? "" : ": " + dirTo());
  if (kind == "defend") return q.value("state", std::string()) == "raid" ? "Hold the town: the raiders are here" : "Wait in " + q.value("place", std::string("town")) + " for the raid";
  return "";
}

bool settleTake(Level& lv, Player& p, const SettlePlan& s, int folk, int realm, std::string& said) {
  json q = settleOffer(lv, p, s, folk, realm);
  if (q.is_null()) { said = J(J(T(), "talk"), "busy")[0].get<std::string>(); return false; }
  const std::string qid = q["id"].get<std::string>();
  json& Q = mine(p)["q"];
  if (Q.contains(qid)) { said = "You've already said you'd do it."; return false; }
  if (Q.size() >= 8) { said = "You've enough on your hands. Finish something first."; return false; }
  q["have"] = 0;
  if (q["kind"] == "defend") q["state"] = "wait";
  if (q["kind"] == "deliver") {
    ItemStack parcel("settle_parcel", 1);
    parcel.tag = json{{"q", qid}, {"to", q["to"]}, {"toFolk", q["toFolk"]}, {"name", "Parcel for " + q.value("toName", std::string("someone"))}};
    giveOrDrop(lv, p, parcel);
  }
  Q[qid] = q;
  said = q.value("text", std::string());
  if (lv.fx) lv.fx->sound("click", p.pos, 8, 0.6f, 1.3f);
  return true;
}

namespace {
void payOut(Level& lv, Player& p, const json& q, std::string& said) {
  const int coins = q.value("pay", 0);
  giveCoins(lv, p, coins);
  settleRepAdd(lv, p, q.value("gp", std::string("human")), q.value("rep", 3));
  grantXp(lv, p, q.value("xp", 5));
  std::string extra;
  if (q.contains("tech") && q["tech"].is_string() && !q["tech"].get<std::string>().empty()) { giveOrDrop(lv, p, techModuleStack(q["tech"].get<std::string>())); extra = " and " + techModuleName(rollTechModule(q["tech"].get<std::string>())); }
  else if (q.contains("gear") && q["gear"].is_string() && reg().item(q["gear"].get<std::string>())) { giveOrDrop(lv, p, ItemStack(q["gear"].get<std::string>(), 1)); extra = " and a " + nameOf(q["gear"].get<std::string>()); }
  const json& th = Jarr(J(T(), "talk"), "thanks");
  said = (th.empty() ? std::string("Thank you.") : sub(th[(size_t)(hash32((int)q.value("day", 0), q.value("giver", 0), 3, 9) % th.size())].get<std::string>(),
                                                     {{"{place}", q.value("place", std::string())}, {"{people}", peopleName(q.value("gp", std::string()))}}))
         + " (" + coinText(coins) + extra + ")";
  json& S = mine(p);
  if (!S.contains("done") || !S["done"].is_object()) S["done"] = json::object();
  S["done"][q.value("id", std::string())] = lv.info.day;
  S["n"] = S.value("n", 0) + 1;
  if (S["done"].size() > 64) { auto it = S["done"].begin(); S["done"].erase(it); }   // (only the latest kept)
  if (lv.fx) lv.fx->sound("levelup", p.pos, 10, 0.5f, 1.4f);
}
}  // namespace

bool settleTurnIn(Level& lv, Player& p, const SettlePlan& s, int folk, const std::string& qid, std::string& said) {
  json* q = settleQuest(p, qid);
  if (!q || q->value("v", std::string()) != s.id || q->value("giver", -1) != folk) return false;
  if (!settleQuestReady(lv, p, *q)) { const json& ny = Jarr(J(T(), "talk"), "notYet"); said = ny.empty() ? "Not yet." : ny[0].get<std::string>(); return false; }
  if ((*q)["kind"] == "fetch") { Bags b{&p.inv, nullptr}; b.remove((*q)["item"].get<std::string>(), (*q)["need"].get<int>()); }
  const json copy = *q;
  mine(p)["q"].erase(qid);
  payOut(lv, p, copy, said);
  return true;
}

bool settleHandOver(Level& lv, Player& p, const SettlePlan& s, int folk, std::string& said) {
  for (ItemStack& st : p.inv) {
    if (st.empty() || st.id != "settle_parcel" || !st.tag.is_object()) continue;
    if (st.tag.value("to", std::string()) != s.id || st.tag.value("toFolk", -1) != folk) continue;
    const std::string qid = st.tag.value("q", std::string());
    st.clear();
    json* q = settleQuest(p, qid);
    if (!q) { said = "A parcel? For me? Thank you, stranger."; return true; }
    const json copy = *q;
    mine(p)["q"].erase(qid);
    payOut(lv, p, copy, said);
    const json& pc = Jarr(J(T(), "talk"), "parcel");
    if (!pc.empty()) said = sub(pc[0].get<std::string>(), {{"{from}", copy.value("gn", std::string())}}) + " " + said.substr(said.find('('));
    return true;
  }
  return false;
}

bool settleHasRoom(Level& lv, const Player& p, const std::string& sid) {
  const json& r = J(mineC(p), "room");
  if (!r.is_object() || r.value("v", std::string()) != sid) return false;
  const i64 d = r.value("day", (i64)-9);
  return lv.info.day >= d && lv.info.day <= d + 1;
}
bool settleRentRoom(Level& lv, Player& p, const SettlePlan& s, std::string& said) {
  if (settleHasRoom(lv, p, s.id)) { said = "Your bed's made already. The corner, by the stairs."; return true; }
  int price = 3;
  for (const json& l : Jarr(J(J(T(), "roles"), "innkeeper"), "lines")) if (l.value("item", std::string()) == "room") price = l.value("price", 3);
  if (!pay(lv, p, price, "a bed at " + s.name)) { said = "A bed's " + coinText(price) + ". Come back when you've the coin."; return false; }
  mine(p)["room"] = json{{"v", s.id}, {"day", lv.info.day}};
  const json& rm = Jarr(J(T(), "talk"), "room");
  said = (rm.empty() ? std::string("The beds are yours tonight.") : rm[(size_t)(lv.info.day % (i64)rm.size())].get<std::string>()) + " (" + coinText(price) + ")";
  return true;
}

// ---------------------------------------------------------------------------------------------------------------- acts
bool settleAct(Level& lv, Player& p, const json& a, std::string* saidOut) {
  std::string said;
  SettleSite site;
  if (!a.is_object() || !settleSiteFrom(a.value("site", json()), site)) return false;
  auto plan = settlePlan(site);
  if (!plan) return false;
  const std::string op = a.value("op", std::string());
  const int folk = a.value("i", -1), realm = a.value("realm", p.realm);
  bool ok = false;
  if (op == "deal") ok = settleDeal(lv, p, *plan, folk, a.value("line", -1), said);
  else if (op == "take") ok = settleTake(lv, p, *plan, folk, realm, said);
  else if (op == "turnin") ok = settleTurnIn(lv, p, *plan, folk, a.value("q", std::string()), said);
  else if (op == "parcel") ok = settleHandOver(lv, p, *plan, folk, said);
  else if (op == "room") ok = settleRentRoom(lv, p, *plan, said);
  if (!said.empty() && lv.fx) lv.fx->message(p.id, said, ok ? "good" : "");
  if (saidOut) *saidOut = said;
  return ok;
}
void settleActOrSend(Level& lv, Player& p, const json& act) {
  if (lv.isRemote()) { if (lv.net) lv.net->action(p, "settle", act); return; }
  settleAct(lv, p, act);
}

// ---------------------------------------------------------------------------------------------------------------- the folk
namespace {

struct Brain {
  std::string act; int target = -1; double decideAt = 0;
  std::vector<NpcStep> path; size_t pi = 0; float stuck = 0, lastD = 1e9f; int replans = 0;
  bool pinned = false; double restUntil = 0;
};
std::map<u32, Brain> g_brains;
std::map<std::string, u32> g_seatTaken;   // "sid#spot" -> who sits there
double g_clock = 0;

void unpin(Creature& c, Brain& B) { if (B.pinned) { c.noGravity = false; c.lockMove = false; c.seatedPin = false; B.pinned = false; } }
void pin(Creature& c, Brain& B) { c.vel = vec3(0); c.noGravity = true; c.lockMove = true; c.seatedPin = true; B.pinned = true; }
void setPose(Creature& c, int pose, const char* work = nullptr) {
  json& F = c.data["folk"];
  if (F.value("p", 0) != pose) F["p"] = pose;
  const std::string w = work ? work : "";
  if (w.empty()) { if (F.contains("wk")) F.erase("wk"); }
  else if (F.value("wk", std::string()) != w) F["wk"] = w;
}
const char* workOf(const std::string& role) {
  if (role == "smith") return "hammer";
  if (role == "alchemist") return "brew";
  if (role == "keeper") return "sort";
  if (role == "innkeeper") return "work";
  return nullptr;
}

// where they go now: a spot of the plan (-1: nowhere in particular)
int chooseTarget(Level& lv, Creature& c, const SettlePlan& P, const SettleFolk& fk, const std::string& act, u32 seed) {
  if (act == "sleep") return fk.bed >= 0 ? fk.bed : fk.work;
  if (act == "work" || act == "watch") return fk.work;
  const u32 h = hash32((i32)seed, (int)(g_clock / 20), (int)c.id, 0x5EA7);
  if (act == "tavern") {
    std::vector<int> seats;
    for (size_t i = 0; i < P.spots.size(); i++) if (P.spots[i].kind == "seat" && P.spots[i].bld >= 0 && P.blds[(size_t)P.spots[i].bld].kind.rfind("tavern", 0) == 0) seats.push_back((int)i);
    for (size_t k = 0; k < seats.size(); k++) {
      const int s = seats[(k + h) % seats.size()];
      auto it = g_seatTaken.find(P.id + "#" + std::to_string(s));
      if (it == g_seatTaken.end() || it->second == c.id || !lv.entity(it->second)) return s;
    }
    return -1;
  }
  if (act == "patrol") {
    std::vector<int> posts;
    for (size_t i = 0; i < P.spots.size(); i++) if (P.spots[i].kind == "guard" || P.spots[i].kind == "plaza") posts.push_back((int)i);
    return posts.empty() ? -1 : posts[h % posts.size()];
  }
  // wander: about the plaza, a seat on it, now and then their own door
  std::vector<int> places;
  for (size_t i = 0; i < P.spots.size(); i++) if (P.spots[i].kind == "plaza" || (P.spots[i].kind == "seat" && P.spots[i].bld < 0)) places.push_back((int)i);
  if (places.empty()) return fk.work;
  return places[h % places.size()];
}

OptMove settleBrain(Level& lv, Creature& c, Entity* near, float dist, float, float, float dt) {
  if (!c.data.contains("folk")) return Move{0, c.yaw};
  json& F = c.data["folk"];
  const SettleRef R = settlementOf(c);
  if (!R.plan) return Move{0, c.yaw};
  const SettlePlan& P = *R.plan;
  const int fi = F.value("i", -1);
  if (fi < 0 || fi >= (int)P.folk.size()) return Move{0, c.yaw};
  const SettleFolk& fk = P.folk[(size_t)fi];
  Brain& B = g_brains[c.id];
  const u32 seed = F.value("s", 0u);
  // a player come up to them: they stop and turn to you (not asleep: they're woken only by a use)
  const bool asleep = B.act == "sleep" && B.pinned;
  if (near && near->isPlayer() && dist < 3.2f && near->realm == c.realm && !asleep && !(B.pinned && B.act == "tavern")) {
    unpin(c, B);
    setPose(c, NP_TALK);
    return Move{0, hdg(c.pos, near->pos)};
  }
  // what now
  if (g_clock >= B.decideAt) {
    const float sun = bedSunHeight(lv, c.realm), ahead = bedSunHeight(lv, c.realm, 60);
    const std::string act = settleActivity(fk.role, sun, ahead > sun, seed + (u32)fi);
    const bool wander = act == "wander" || act == "patrol";
    if (act != B.act || (wander && g_clock >= B.restUntil && B.path.empty())) {
      const int t = chooseTarget(lv, c, P, fk, act, seed);
      if (t != B.target || act != B.act) {
        if (B.target >= 0) { auto it = g_seatTaken.find(P.id + "#" + std::to_string(B.target)); if (it != g_seatTaken.end() && it->second == c.id) g_seatTaken.erase(it); }
        B.target = t; B.path.clear(); B.pi = 0; B.replans = 0; B.stuck = 0; B.lastD = 1e9f;
        unpin(c, B);
        setPose(c, 0);
        if (t >= 0 && P.spots[(size_t)t].kind == "seat") g_seatTaken[P.id + "#" + std::to_string(t)] = c.id;
      }
      B.act = act;
    }
    B.decideAt = g_clock + 3 + (seed % 3);
  }
  if (B.target < 0 || B.target >= (int)P.spots.size()) { setPose(c, 0); return Move{0, c.yaw}; }
  const SettleSpot& S = P.spots[(size_t)B.target];
  const vec3 goal = spotPos(S);
  const float d = std::hypot(goal.x - c.pos.x, goal.z - c.pos.z);
  const float speed = c.T->speed * (B.act == "sleep" ? 0.62f : 0.55f);   // (an unhurried walk; home to bed a little quicker)
  // there: sit, lie, work, stand about
  if (d < 0.55f && std::fabs(goal.y - c.pos.y) < 1.6f) {
    B.path.clear();
    if (B.act == "sleep" && S.kind != "work" && S.kind != "guard") {
      const int f = S.face & 3;
      c.pos = vec3(goal.x + DIRX[f] * 0.5f, goal.y + 0.5625f, goal.z + DIRZ[f] * 0.5f);
      c.yaw = yawOf(f); pin(c, B); setPose(c, NP_SLEEP);
      return Move{0, c.yaw};
    }
    if (S.kind == "seat") {
      c.pos = vec3(goal.x, goal.y + 0.25f, goal.z); c.yaw = yawOf(S.face); pin(c, B); setPose(c, NP_SIT);
      return Move{0, c.yaw};
    }
    if (B.act == "work" || B.act == "watch") {
      const char* w = B.act == "work" ? workOf(fk.role) : nullptr;
      setPose(c, fk.role == "priest" && B.act == "work" ? (int)NP_BOW : (fk.role == "mage" || fk.role == "leader") && B.act == "work" ? (int)NP_READ : 0, w);
      return Move{0, yawOf(S.face)};
    }
    if (B.restUntil < g_clock) B.restUntil = g_clock + 6 + (seed % 9);
    setPose(c, 0);
    return Move{0, c.yaw};
  }
  unpin(c, B);
  setPose(c, 0);
  // the way there
  World& w = lv.world(c.realm);
  if (B.path.empty() || B.pi >= B.path.size()) {
    if (B.replans > 4) {   // (stuck for good: they know their way home)
      c.pos = goal + vec3(0, 0.05f, 0); B.replans = 0; return Move{0, c.yaw};
    }
    bool partial = false;
    B.path = npcPath(w, c.pos, goal, 0.3f, 1.8f, &partial, 2000);
    B.pi = 0; B.replans++;
    if (B.path.empty()) return Move{d > 0.3f ? speed * 0.6f : 0, hdg(c.pos, goal)};
  }
  while (B.pi < B.path.size()) {
    const NpcStep& s = B.path[B.pi];
    if (std::hypot(s.c.x - c.pos.x, s.c.y - c.pos.z) < 0.4f && std::fabs(s.floor - c.pos.y) < 1.0f) { B.pi++; continue; }
    break;
  }
  if (B.pi >= B.path.size()) return Move{speed * 0.5f, hdg(c.pos, goal)};
  const NpcStep& s = B.path[B.pi];
  const vec3 nc(s.c.x, s.floor, s.c.y);
  const float dn = std::hypot(nc.x - c.pos.x, nc.z - c.pos.z);
  B.stuck = dn < B.lastD - 0.02f ? 0.f : B.stuck + dt;
  B.lastD = dn;
  if (B.stuck > 2.5f) { B.path.clear(); B.stuck = 0; B.lastD = 1e9f; return Move{0, c.yaw}; }
  if (s.floor - c.pos.y > 0.6f && c.onGround) c.wantJump = true;
  return Move{speed, hdg(c.pos, nc)};
}

// the folk of a settlement as they are now: where each would be at this hour
vec3 startPos(Level& lv, const SettlePlan& P, const SettleFolk& fk, int fi, int realm) {
  const float sun = bedSunHeight(lv, realm), ahead = bedSunHeight(lv, realm, 60);
  const std::string act = settleActivity(fk.role, sun, ahead > sun, fk.seed + (u32)fi);
  int t = act == "sleep" ? fk.bed : act == "work" || act == "watch" ? fk.work : -1;
  if (t < 0) { for (size_t i = 0; i < P.spots.size(); i++) if (P.spots[i].kind == "plaza") { t = (int)((i + fk.seed) % P.spots.size()); if (P.spots[(size_t)t].kind == "plaza") break; t = (int)i; break; } }
  if (t < 0) t = fk.work >= 0 ? fk.work : fk.bed;
  if (t < 0) return vec3(P.cx + 0.5f, (float)(P.F + 1 + BASE()), P.cz + 0.5f);
  return spotPos(P.spots[(size_t)t]) + vec3(0, 0.05f, 0);
}

struct SettleSystem : LevelSystem {
  Level& lv; int hDeath = -1, hUse = -1, hAct = -1;
  double acc = 0; bool cleaned = false;
  std::map<std::string, std::vector<u32>> spawned;   // "<realm>:<sid>" -> its folk
  std::map<std::string, double> emptySince;
  std::map<std::string, double> raidAt;              // qid -> the clock the raid comes at
  explicit SettleSystem(Level& l) : lv(l) {
    if (!lv.events) return;
    hDeath = lv.events->on("mobDeath", [this](const json& a) {
      if (lv.isRemote() || !a.is_array() || a.empty() || !a[0].is_object()) return true;
      Entity* e = lv.entity(a[0].value("id", 0u));
      if (!e || !e->data.is_object() || !e->data.contains("settleQ")) return true;
      const std::string qid = e->data.value("settleQ", std::string());
      for (auto& up : lv.entities()) {   // (whoever took it: done when its beast falls, or the last of the raiders)
        if (!up || up->removed || !up->isPlayer()) continue;
        Player& p = *static_cast<Player*>(up.get());
        json* q = settleQuest(p, qid);
        if (!q) continue;
        if ((*q)["kind"] == "hunt") { (*q)["have"] = 1; if (lv.fx) lv.fx->message(p.id, "The " + q->value("label", std::string("beast")) + " is down. Go back to " + q->value("gn", std::string("them")) + ".", "good"); }
        if ((*q)["kind"] == "defend") {
          int left = 0;
          for (auto& o : lv.entities()) if (o && !o->removed && o.get() != e && o->data.is_object() && o->data.value("settleQ", std::string()) == qid) { const Creature* oc = dynamic_cast<const Creature*>(o.get()); if (oc && oc->alive()) left++; }
          if (left == 0) { (*q)["have"] = 1; (*q)["state"] = "won"; if (lv.fx) lv.fx->message(p.id, "The raid is beaten! " + q->value("place", std::string("The town")) + " is safe. Go back to " + q->value("gn", std::string("them")) + ".", "rare"); }
        }
      }
      return true;
    });
    // a bed in a settlement: the inn's for a guest who's paid; anyone else's is theirs
    hUse = lv.events->on("itemUse", [this](const json& a) {
      if (lv.isRemote() || !a.is_array() || a.size() < 6 || !a[5].is_number() || a[5].get<int>() < 0) return true;
      Player* p = playerNamed(lv, a[0].is_string() ? a[0].get<std::string>() : std::string());
      if (!p || p->realm < REALM_FAR0) return true;
      const ivec3 at(a[2].get<int>(), a[3].get<int>(), a[4].get<int>());
      static const BlockId BED = reg().blockId("sv_bed");
      if (!BED || lv.world(p->realm).getBlock(at.x, at.y, at.z) != BED) return true;
      const SettleRef R = settlementAtPos(lv, p->realm, vec3(at));
      if (!R.plan) return true;
      for (const SettleBld& b : R.plan->blds) {
        if (at.x < b.x0 || at.x > b.x1 || at.z < b.z0 || at.z > b.z1) continue;
        if (b.kind.rfind("tavern", 0) == 0) {
          if (settleHasRoom(lv, *p, R.plan->id)) return true;   // (yours tonight: the bed's own use, as any bed's)
          lv.fx->message(p->id, "The innkeeper calls over: \"A bed's three coins a night, friend. Ask me first.\"");
          return false;
        }
        lv.fx->message(p->id, "That's someone's own bed. The tavern has beds for travellers.");
        return false;
      }
      return true;
    }, 6);
    // a guest's act at a settler, done here (sim/settlements.h)
    hAct = lv.events->on("netAction", [this](const json& a) {
      if (lv.isRemote() || !a.is_array() || a.size() < 3 || a[1] != "settle") return true;
      Player* p = playerNamed(lv, a[0].is_string() ? a[0].get<std::string>() : std::string());
      if (p) settleAct(lv, *p, a[2]);
      return false;
    });
  }
  ~SettleSystem() override { if (lv.events) { if (hDeath >= 0) lv.events->off(hDeath); if (hUse >= 0) lv.events->off(hUse); if (hAct >= 0) lv.events->off(hAct); } }
  const char* name() const override { return "settlements"; }

  void spawnFolk(const SettleRef& R, int realm, const std::string& key) {
    const SettlePlan& P = *R.plan;
    std::vector<u32>& ids = spawned[key];
    const json& C = J(J(T(), "cultures"), P.people.c_str());
    for (size_t i = 0; i < P.folk.size(); i++) {
      const SettleFolk& fk = P.folk[i];
      Creature* c = spawnCreature(lv, realm, "settler", startPos(lv, P, fk, (int)i, realm));
      if (!c) continue;
      c->persistent = false; c->yaw = c->prevYaw = (float)(fk.seed % 628) / 100.f;
      const json& cl = J(J(J(T(), "cultures"), fk.people.c_str()), "cloth");
      json F = {{"k", "settle_" + fk.role}, {"s", fk.seed}, {"pk", fk.people}, {"n", npcName(fk.seed)}, {"v", P.id}, {"site", settleSiteJson(R.site)}, {"i", (int)i},
                {"cl", cl.is_array() ? cl : C.value("cloth", json::array())}, {"p", 0}};
      c->data["folk"] = F;
      if (fk.role == "guard") {
        c->heldItem = "iron_sword";
        c->data["npcArmor"] = json::array({"iron_helmet", "iron_chestplate", nullptr, nullptr});
        c->maxHp = c->hp = 40;
      }
      ids.push_back(c->id);
    }
  }

  void tick(Level&, double dt) override {
    if (lv.isRemote()) return;
    g_clock += dt;
    if (!cleaned) { cleaned = true; for (auto& e : lv.entities()) if (e && e->type == "settler") e->removed = true; }
    guards(dt);
    if ((acc += dt) < 1.0) return;
    acc = 0;
    // who's near which settlement
    std::map<std::string, SettleRef> wanted;
    std::vector<Player*> players;
    for (auto& e : lv.entities()) {
      if (!e || e->removed || !e->isPlayer() || e->realm < REALM_FAR0) continue;
      Player* p = static_cast<Player*>(e.get());
      if (p->dead) continue;
      players.push_back(p);
      for (const SettleRef& R : settlementsNear(lv, p->realm, p->pos, 200)) {
        const float d = std::hypot(p->pos.x - R.plan->cx, p->pos.z - R.plan->cz);
        if (d < R.plan->reach + 96) wanted[std::to_string(p->realm) + ":" + R.plan->id] = R;
      }
    }
    for (auto& [key, R] : wanted) {
      emptySince.erase(key);
      auto it = spawned.find(key);
      bool alive = false;
      if (it != spawned.end()) for (u32 id : it->second) if (Entity* e = lv.entity(id); e && !e->removed) { alive = true; break; }
      if (!alive) { spawned.erase(key); spawnFolk(R, R.realm, key); }
    }
    for (auto it = spawned.begin(); it != spawned.end();) {
      if (wanted.count(it->first)) { ++it; continue; }
      double& since = emptySince.try_emplace(it->first, g_clock).first->second;
      if (g_clock - since < 20) { ++it; continue; }
      for (u32 id : it->second) { if (Entity* e = lv.entity(id)) e->removed = true; g_brains.erase(id); }
      emptySince.erase(it->first);
      it = spawned.erase(it);
    }
    for (auto it = g_brains.begin(); it != g_brains.end();) { if (!lv.entity(it->first)) it = g_brains.erase(it); else ++it; }
    for (Player* p : players) quests(*p);
  }

  // the quests that live on the land: the hunted beast, the raid, the site found
  void quests(Player& p) {
    if (!p.data.is_object() || !p.data.contains("settle")) return;
    json& Q = mine(p)["q"];
    for (auto& [qid, q] : Q.items()) {
      if (!q.is_object() || q.value("realm", -1) != p.realm || q.value("have", 0) >= q.value("need", 1)) continue;
      const std::string kind = q.value("kind", std::string());
      const vec3 tgt(q.value("tx", 0) + 0.5f, 0, q.value("tz", 0) + 0.5f);
      const float dT = std::hypot(p.pos.x - tgt.x, p.pos.z - tgt.z);
      if (kind == "find" && dT < 14) { q["have"] = 1; if (lv.fx) lv.fx->message(p.id, "You've found it. Go back to " + q.value("gn", std::string("them")) + " with word.", "good"); }
      if (kind == "hunt" && dT < 110 && !alive(qid)) {
        World& w = lv.world(p.realm);
        int y = 0;
        for (int yy = BASE() + 250; yy > BASE() + 3; yy--) { const BlockId b = w.getBlock((int)tgt.x, yy, (int)tgt.z); if (b && reg().tSolid[b] && !reg().tOrganic[b]) { y = yy + 1; break; } }
        if (y > 0) if (Creature* c = spawnCreature(lv, p.realm, q.value("beast", std::string("raider")), vec3(tgt.x, (float)y + 0.1f, tgt.z))) {
          c->maxHp *= 1.6f; c->hp = c->maxHp; c->persistent = false;
          c->data["settleQ"] = qid;
          if (lv.fx) { lv.fx->message(p.id, "Something big stirs " + std::to_string((int)dT) + " blocks " + compassWord(tgt.x - p.pos.x, tgt.z - p.pos.z) + ": the " + q.value("label", std::string("beast")) + ".", "warn"); lv.fx->particles("end_mote", c->pos + vec3(0, 2, 0), 12); }
        }
      }
      if (kind == "defend") {
        SettleSite s; if (!settleSiteFrom(q.value("site", json()), s)) continue;
        const float dS = std::hypot(p.pos.x - s.x, p.pos.z - s.z);
        const std::string st = q.value("state", std::string("wait"));
        if (st == "wait" && dS < 60) {
          auto it = raidAt.find(qid);
          if (it == raidAt.end()) { raidAt[qid] = g_clock + q.value("delay", 30); if (lv.fx) lv.fx->message(p.id, "A horn sounds from the edge of " + q.value("place", std::string("town")) + ". Raiders are coming!", "warn"); }
          else if (g_clock >= it->second) { raid(p, q, s, qid); raidAt.erase(it); }
        } else if (st == "raid" && dS > 200) {   // (you left them to it: the raiders melt away, to come again)
          for (auto& e : lv.entities()) if (e && !e->removed && e->data.is_object() && e->data.value("settleQ", std::string()) == qid) e->removed = true;
          q["state"] = "wait";
        } else if (st == "raid" && !alive(qid)) q["state"] = "wait";
      }
    }
  }
  bool alive(const std::string& qid) {
    for (auto& e : lv.entities()) if (e && !e->removed && e->data.is_object() && e->data.value("settleQ", std::string()) == qid) { const Creature* c = dynamic_cast<const Creature*>(e.get()); if (c && c->alive()) return true; }
    return false;
  }
  void raid(Player& p, json& q, const SettleSite& s, const std::string& qid) {
    auto plan = settlePlan(s);
    if (!plan) return;
    World& w = lv.world(p.realm);
    const int n = q.value("raiders", 4);
    const float a0 = std::atan2(p.pos.z - s.z, p.pos.x - s.x) + 3.14159f;
    for (int i = 0; i < n; i++) {
      const float a = a0 + (i - n / 2) * 0.22f, r = (float)plan->reach + 6;
      const int x = s.x + (int)std::lround(std::cos(a) * r), z = s.z + (int)std::lround(std::sin(a) * r);
      int y = 0;
      for (int yy = BASE() + 250; yy > BASE() + 3; yy--) { const BlockId b = w.getBlock(x, yy, z); if (b && reg().tSolid[b] && !reg().tOrganic[b]) { y = yy + 1; break; } }
      if (!y) y = s.F + 1 + BASE();
      if (Creature* c = spawnCreature(lv, p.realm, "raider", vec3(x + 0.5f, (float)y + 0.1f, z + 0.5f))) { c->persistent = false; c->data["settleQ"] = qid; }
    }
    q["state"] = "raid";
    if (lv.fx) { lv.fx->message(p.id, "The raiders are at the edge of " + q.value("place", std::string("town")) + "!", "warn"); lv.fx->sound("bell", vec3(s.x + 0.5f, (float)(s.F + 2 + BASE()), s.z + 0.5f), 64, 1.f, 0.8f); }
  }
  // the guards: at a raider within reach they go for it, a blow a second
  double guardAcc = 0;
  std::map<u32, double> lastHit;
  void guards(double dt) {
    if ((guardAcc += dt) < 0.25) return;
    guardAcc = 0;
    for (auto& e : lv.entities()) {
      if (!e || e->removed || e->type != "settler") continue;
      const json* F = settlerOf(*e);
      if (!F || F->value("k", std::string()) != "settle_guard") continue;
      Creature& g = *static_cast<Creature*>(e.get());
      Entity* best = nullptr; float bd = 14;
      for (auto& o : lv.entities()) if (o && !o->removed && o->realm == g.realm && o->data.is_object() && o->data.contains("settleQ") && o->type == "raider") {
        const float d = glm::distance(o->pos, g.pos); if (d < bd) { bd = d; best = o.get(); }
      }
      if (!best) continue;
      Brain& B = g_brains[g.id];
      unpin(g, B);
      B.decideAt = g_clock + 2;   // (the fight first)
      if (bd > 1.8f) { g.vel.x = std::sin(hdg(g.pos, best->pos)) * -3.2f; g.vel.z = std::cos(hdg(g.pos, best->pos)) * -3.2f; g.yaw = hdg(g.pos, best->pos); }
      else if (Creature* foe = dynamic_cast<Creature*>(best); foe && g_clock >= lastHit[g.id] + 1.0) {   // (a blow a second)
        lastHit[g.id] = g_clock; g.swingT = 0.3f; g.yaw = hdg(g.pos, best->pos);
        DamageSrc ds; ds.type = "mob"; ds.attacker = g.id; ds.weapon = true; ds.tool = "sword";
        foe->hurt(lv, 5.f, ds);
      }
    }
  }
};

}  // namespace

bool settleAirAt(Level& lv, const Player& p) {
  if (p.realm < REALM_FAR0) return false;
  struct Town { int realm, x, z, y, r; };
  static std::vector<Town> towns; static double at = -1; static const Level* of = nullptr;
  const double now = lv.info.day * DAY_LEN + lv.info.time;
  if (of != &lv || std::fabs(now - at) > 1.0) {   // (the folk about, a second at a time)
    of = &lv; at = now; towns.clear();
    std::set<std::string> seen;
    for (auto& e : lv.entities()) {
      if (!e || e->removed || e->type != "settler") continue;
      const json* F = settlerOf(*e);
      if (!F || !seen.insert(std::to_string(e->realm) + ":" + F->value("v", std::string())).second) continue;
      const SettleRef R = settlementOf(*e);
      if (R.plan) towns.push_back({e->realm, R.plan->cx, R.plan->cz, R.plan->F + BASE(), R.plan->reach + 6});
    }
  }
  for (const Town& t : towns) if (t.realm == p.realm && std::hypot(p.pos.x - t.x, p.pos.z - t.z) <= t.r && std::fabs(p.pos.y - t.y) < 40) return true;
  return false;
}

int settlersIn(Level& lv, int realm) {
  int n = 0;
  for (auto& e : lv.entities()) if (e && !e->removed && e->realm == realm && e->type == "settler") n++;
  return n;
}

namespace {
// /settle: the settlements about you, for playtests and the curious (creative or commands on)
std::string settleCommand(CommandSource& src, const std::vector<std::string>& a) {
  if (!src.level || !src.player) return "";
  Level& lv = *src.level; Player& p = *src.player;
  const bool commands = lv.info.rules.is_object() ? lv.info.rules.value("commands", true) : true;
  if (!commands && !p.creative()) return "Commands are off in this world";
  const std::string op = a.empty() ? "list" : a[0];
  auto near = settlementsNear(lv, p.realm, p.pos, 1500);
  std::sort(near.begin(), near.end(), [&](const SettleRef& x, const SettleRef& y) { return std::hypot(x.plan->cx - p.pos.x, x.plan->cz - p.pos.z) < std::hypot(y.plan->cx - p.pos.x, y.plan->cz - p.pos.z); });
  if (op == "list") {
    if (near.empty()) return "No settlement within 1500 blocks";
    std::string out;
    for (const SettleRef& r : near) out += r.plan->name + " (" + r.plan->size + " of the " + peopleName(r.plan->people) + ", " + std::to_string((int)std::hypot(r.plan->cx - p.pos.x, r.plan->cz - p.pos.z)) + " blocks " + compassWord(r.plan->cx - p.pos.x, r.plan->cz - p.pos.z) + ") ";
    return out;
  }
  auto face = [&](vec3 from, vec3 to) { p.yaw = hdg(from, to); const vec3 d = to - from; p.pitch = std::atan2(d.y, std::hypot(d.x, d.z)); };
  auto put = [&](vec3 at, vec3 look) { p.pos = p.prevPos = at; p.vel = vec3(0); p.fallDist = 0; face(at + vec3(0, p.eye, 0), look); };
  const int base = BASE();
  if (op == "night" || op == "noon") {   // the clock on to this world's own night (or the sun high over it)
    LevelInfo& I = lv.info;
    for (int k = 0; k < 4000; k++) {
      const float sun = bedSunHeight(lv, p.realm);
      if (op == "night" ? (sun < -0.25f && bedNightAt(lv, p.realm)) : (sun > 0.75f || (sun > 0.4f && bedSunHeight(lv, p.realm, 30) < sun))) return op == "night" ? "Night over " + worldKeyOf(p.realm) : "The sun high over " + worldKeyOf(p.realm);
      I.time += 15;
      if (I.time >= DAY_LEN) { I.time -= DAY_LEN; I.day++; }
    }
    return "The clock went round and round";
  }
  if (op == "go") {
    const size_t n = a.size() > 1 ? (size_t)std::max(0, std::atoi(a[1].c_str())) : 0;
    if (n >= near.size()) return "No such settlement";
    const SettlePlan& P = *near[n].plan;
    put(vec3(P.cx + 3.5f, (float)(P.F + 1 + base), P.cz + 3.5f), vec3(P.cx + 0.5f, (float)(P.F + 2 + base), P.cz + 0.5f));
    return "At " + P.name + "'s plaza";
  }
  if (near.empty()) return "No settlement near";
  const SettlePlan& P = *near[0].plan;
  if (op == "at" && a.size() >= 2) {   // at <kind|plaza> [door|corner|back|out|aerial|street|bed]
    const std::string kind = a[1], how = a.size() > 2 ? a[2] : "corner";
    const vec3 mid(P.cx + 0.5f, (float)(P.F + 1 + base), P.cz + 0.5f);
    if (kind == "plaza") {
      if (how == "aerial") { put(mid + vec3(-34, 36, -34), mid); p.flying = true; return "Over " + P.name; }
      const int a0 = (int)(P.seed % 4);
      const vec3 st = mid + vec3((float)DIRX[a0] * (P.plaza + 12), 0, (float)DIRZ[a0] * (P.plaza + 12));
      put(st, mid + vec3(0, 1.2f, 0));
      return "On a street of " + P.name;
    }
    const SettleBld* b = nullptr;
    for (const SettleBld& x : P.blds) if (x.kind == kind || x.kind == kind + "_small") { b = &x; break; }
    if (!b) return "No " + kind + " in " + P.name;
    const int fin = (b->door + 2) & 3, lft = (fin + 3) & 3;
    const vec3 door(b->doorAt.x + 0.5f, (float)(b->doorAt.y + base), b->doorAt.z + 0.5f);
    const vec3 in(DIRX[fin], 0, DIRZ[fin]), left(DIRX[lft], 0, DIRZ[lft]);
    const float depth = (float)((b->door == 0 || b->door == 2) ? b->z1 - b->z0 : b->x1 - b->x0) - 1, wide = (float)((b->door == 0 || b->door == 2) ? b->x1 - b->x0 : b->z1 - b->z0) - 1;
    if (how == "out") { put(door - in * 4.5f + left * 1.5f, door + vec3(0, 1.8f, 0)); return "Before " + kind; }
    if (how == "door") { put(door + in * 1.0f, door + in * depth + vec3(0, 0.4f, 0)); return "In " + kind + "'s door"; }
    if (how == "back") { put(door + in * (depth - 1.2f) + left * 0.0f, door + vec3(0, 0.6f, 0)); return "At the back of " + kind; }
    if (how == "gallery" || how == "stair") {   // a gallery (gen/settlements.cpp): on its deck looking down over the hall; at its stair's foot
      if (b->h < 6) return "No gallery in " + kind;
      if (how == "gallery") { put(door + in * (depth - 1.0f) + left * 1.0f + vec3(0, 3.05f, 0), door + in * 1.0f - left * 1.5f + vec3(0, 0.2f, 0)); return "On the gallery of " + kind; }
      World& w = lv.world(p.realm);
      for (int x = b->x0 + 1; x < b->x1; x++) for (int z = b->z0 + 1; z < b->z1; z++) {
        const BlockId q = w.getBlock(x, b->doorAt.y + base, z);
        if (q && (reg().tShape[q] == ShapeKind::Stairs || w.getCarve(x, b->doorAt.y + base, z))) {   // (a stair may be its planks chiselled)
          const vec3 foot(x + 0.5f, (float)(b->doorAt.y + base), z + 0.5f);
          put(foot - in * 2.6f + left * (glm::dot(foot - door, left) > 0 ? -1.2f : 1.2f) + vec3(0, 0.05f, 0), foot + in * 2.0f + vec3(0, 2.4f, 0));
          return "At the foot of the gallery's stair in " + kind;
        }
      }
      return "No stair in " + kind;
    }
    if (how == "bed") {
      for (const SettleSpot& sp : P.spots) if ((sp.kind == "inn" || sp.kind == "bed") && sp.bld == (int)(b - P.blds.data())) {
        const vec3 bed = spotPos(sp);
        const vec3 side(DIRX[(sp.face + 1) & 3], 0, DIRZ[(sp.face + 1) & 3]);
        for (float k : {1.f, -1.f}) {
          const vec3 at = bed + side * (1.2f * k) + vec3(0, 0.05f, 0);
          if (lv.world(p.realm).getBlock((int)std::floor(at.x), (int)std::floor(at.y), (int)std::floor(at.z)) == AIR) { put(at, bed + vec3(0, 0.4f, 0)); return "By a bed in " + kind; }
        }
        put(bed + vec3(0, 0.6f, 0), bed + vec3(DIRX[sp.face], 0.4f, DIRZ[sp.face]));
        return "On a bed in " + kind;
      }
      return "No bed in " + kind;
    }
    // corner: in from the door a step and to one side, looking across at the far corner
    const vec3 at = door + in * 1.2f + left * std::max(0.f, wide * 0.5f - 1.2f) + vec3(0, 0.05f, 0);
    put(at, door + in * depth - left * (wide * 0.5f - 0.8f) + vec3(0, 0.2f, 0));
    p.pitch -= 0.12f;
    return "In a corner of " + kind;
  }
  if (op == "meet" && a.size() >= 2) {   // before the nearest settler of that role, facing them
    Entity* best = nullptr; float bd = 1e9f;
    for (auto& e : lv.entities()) if (e && !e->removed && e->type == "settler" && e->realm == p.realm) if (const json* F = settlerOf(*e)) {
      if (F->value("k", std::string()) != "settle_" + a[1]) continue;
      const float d = glm::distance(e->pos, p.pos); if (d < bd) { bd = d; best = e.get(); }
    }
    if (!best) return "No " + a[1] + " about";
    const vec3 fwd(-std::sin(best->yaw), 0, -std::cos(best->yaw));
    vec3 at = best->pos + fwd * 2.2f;
    if (lv.world(p.realm).getBlock((int)std::floor(at.x), (int)std::floor(at.y + 0.5f), (int)std::floor(at.z)) != AIR) at = best->pos + vec3(1.6f, 0, 0);
    put(at, best->pos + vec3(0, 1.5f, 0));
    return "Before " + settlerOf(*best)->value("n", std::string("them"));
  }
  if (op == "status") {
    int asleep = 0, sat = 0, working = 0, folk = 0;
    for (auto& e : lv.entities()) if (e && !e->removed && e->type == "settler" && e->realm == p.realm) if (const json* F = settlerOf(*e)) {
      folk++; const int pose = F->value("p", 0);
      if (pose & NP_SLEEP) asleep++; else if (pose & NP_SIT) sat++; else if (F->contains("wk") || (pose & (NP_READ | NP_BOW))) working++;
    }
    std::string out = "Folk " + std::to_string(folk) + " (" + std::to_string(asleep) + " asleep, " + std::to_string(sat) + " sat, " + std::to_string(working) + " at work); coins " +
                      std::to_string(coinsCarried(p)) + ", standing " + std::to_string(settleRep(p, P.people)) + " with the " + peopleName(P.people) + "; jobs:";
    for (auto& [k, q] : mine(p)["q"].items()) out += " [" + q.value("kind", std::string()) + ": " + settleQuestStatus(lv, p, q) + "]";
    return out;
  }
  if (op == "debug") {   // each settler: their role, what they're about, where to, how far, their way
    std::string out;
    for (auto& e : lv.entities()) if (e && !e->removed && e->type == "settler" && e->realm == p.realm) if (const json* F = settlerOf(*e)) {
      auto it = g_brains.find(e->id);
      const SettleRef R = settlementOf(*e);
      std::string tgt = "-"; float d = -1;
      if (it != g_brains.end() && R.plan && it->second.target >= 0 && it->second.target < (int)R.plan->spots.size()) {
        const SettleSpot& S = R.plan->spots[(size_t)it->second.target]; tgt = S.kind; d = glm::distance(spotPos(S), e->pos);
      }
      char b[200]; snprintf(b, sizeof b, " [%s %s->%s d%.1f path %zu/%zu rp%d p%d]", F->value("k", std::string()).substr(7).c_str(), it == g_brains.end() ? "?" : it->second.act.c_str(), tgt.c_str(), d,
                             it == g_brains.end() ? (size_t)0 : it->second.pi, it == g_brains.end() ? (size_t)0 : it->second.path.size(), it == g_brains.end() ? 0 : it->second.replans, F->value("p", 0));
      out += b;
    }
    return out;
  }
  if (op == "finish") {   // what each of your jobs wants done, done (the playtests' shortcut: the beast down, the raid beaten, the site seen)
    int n = 0;
    for (auto& [qid, q] : mine(p)["q"].items()) {
      const std::string kind = q.value("kind", std::string());
      if (kind == "fetch") { giveOrDrop(lv, p, ItemStack(q.value("item", std::string()), q.value("need", 1))); n++; }
      else if (kind != "deliver") { q["have"] = q.value("need", 1); if (kind == "defend") q["state"] = "won"; n++; }
    }
    for (auto& e : lv.entities()) if (e && !e->removed && e->data.is_object() && e->data.contains("settleQ")) e->removed = true;
    return std::to_string(n) + " jobs ready to turn in";
  }
  return "Use: /settle list | go [n] | at <kind|plaza> [corner|door|back|out|aerial|street|bed] | meet <role> | status | finish | night | noon";
}
}  // namespace

void registerSettlements() {
  registerChatCommand("settle", "The settlements: list, go [n], at <building> [view], meet <role>, status, finish", settleCommand, true);
  CreatureHooks H;
  H.brain = settleBrain;
  H.beforeHurt = [](Level& lv, Creature&, float&, const DamageSrc& s) { const Entity* a = s.attacker ? lv.entity(s.attacker) : nullptr; return a && !a->isPlayer(); };   // (a raider's blow lands; yours and the land's don't)
  H.onUse = [](Level& lv, Player& p, Creature& c, bool) {
    // a word: they turn to you, and their sheet comes up beside them (ui/settle_talk.cpp)
    openScreen(lv, p, "settleTalk", json{{"id", c.id}});
    return true;
  };
  setCreatureHooks("settler", H);
  registerLevelSystem([](Level& lv) -> std::shared_ptr<LevelSystem> { return std::make_shared<SettleSystem>(lv); });
}

}  // namespace dq
