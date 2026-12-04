// core/tech_modules.cpp — see tech_modules.h
#include "core/tech_modules.h"
#include "core/multitool_hold.h"
#include "common/fs.h"
#include "common/seeds.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <mutex>

namespace dq {

namespace {

struct MtMark { int mk = 1, tier = 3; float speed = 6, reach = 6, heatTime = 6, coolTime = 3, charge = 100, drain = 2.5f, boltDmg = 4, boltRate = 3, clip = 10, scan = 24, shape = 1.6f; };
struct MtClass { float lo = 0, hi = 0.05f; int slots = 2; };

struct Lib {
  std::map<std::string, TechStatDef> stats;
  std::map<std::string, TechTemplate> tmpls;
  std::vector<std::string> order;                 // the templates in the file's order
  std::map<std::string, std::string> famTarget;   // family -> target
  std::vector<std::string> famOrder;
  MtClass classes[4];
  std::vector<MtMark> marks;
  std::vector<MtMode> modes;
  float battery = 100;
  int wealth[3][4] = {{60, 30, 10, 0}, {40, 35, 20, 5}, {20, 35, 30, 15}};
  int shipSlots = 4;
};

const Lib& lib() {
  static Lib L;
  static std::once_flag once;
  std::call_once(once, [] {
    auto j = readJson(dataDir() / "space" / "tech_modules.json");
    if (!j || !j->is_object()) return;
    // (each list held while it's walked: a temporary's items() would outlive it)
    const json stats = j->value("stats", json::object()), fams = j->value("families", json::object()), tmpls = j->value("templates", json::object());
    for (auto& [k, v] : stats.items())
      L.stats[k] = TechStatDef{k, v.value("name", k), v.value("op", std::string("mul")), v.value("better", std::string("high")), v.value("unit", std::string())};
    for (auto& [k, v] : fams.items()) { L.famTarget[k] = v.value("target", std::string()); L.famOrder.push_back(k); }
    for (auto& [k, v] : tmpls.items()) {
      TechTemplate T; T.key = k; T.family = v.value("family", std::string()); T.target = v.value("target", std::string());
      T.name = v.value("name", k); T.cls = std::max(0, techClassOf(v.value("class", std::string("C"))[0]));
      const json fam = fams.value(T.family, json::object());
      T.does = fam.value("does", std::string());
      if (v.contains("n")) partRangeFromJson(v["n"], T.n);
      const json vs = v.value("stats", json::object());
      for (auto& [sk, sv] : vs.items()) {
        TechTemplate::Stat S; S.stat = sk; partRangeFromJson(sv, S.r); S.always = sv.is_object() && sv.value("always", false);
        T.stats.push_back(std::move(S));
      }
      // (a template's stats come back in key order: fixed, so a seed rolls the same on every machine)
      L.order.push_back(k);
      L.tmpls[k] = std::move(T);
    }
    const json mt = j->value("multitool", json::object());
    const json classes = mt.value("classes", json::object()), marks = mt.value("marks", json::array()), modes = mt.value("modes", json::array());
    for (auto& [k, v] : classes.items()) {
      const int c = techClassOf(k.empty() ? '?' : k[0]);
      if (c < 0) continue;
      const json b = v.value("bonus", json::array({0, 0}));
      L.classes[c] = MtClass{b.size() > 0 ? b[0].get<float>() : 0.f, b.size() > 1 ? b[1].get<float>() : 0.f, v.value("slots", 2)};
    }
    for (const json& m : marks) {
      MtMark M; M.mk = m.value("mk", 1); M.tier = m.value("tier", 3);
      M.speed = m.value("speed", M.speed); M.reach = m.value("reach", M.reach); M.heatTime = m.value("heatTime", M.heatTime); M.coolTime = m.value("coolTime", M.coolTime);
      M.charge = m.value("charge", M.charge); M.drain = m.value("drain", M.drain); M.boltDmg = m.value("boltDmg", M.boltDmg); M.boltRate = m.value("boltRate", M.boltRate);
      M.clip = m.value("clip", M.clip); M.scan = m.value("scan", M.scan); M.shape = m.value("shape", M.shape);
      L.marks.push_back(M);
    }
    for (const json& m : modes) L.modes.push_back(MtMode{m.value("key", std::string()), m.value("name", std::string()), m.value("does", std::string())});
    L.battery = mt.value("battery", 100.f);
    const json w = j->value("wealthOdds", json::array());
    for (size_t i = 0; i < 3 && i < w.size(); i++) for (size_t c = 0; c < 4 && c < w[i].size(); c++) L.wealth[i][c] = w[i][c].get<int>();
    L.shipSlots = j->value("shipSlots", 4);
  });
  return L;
}

u64 rollSeed(const std::string& tmpl, u32 seed) { return seeds::mix64(seeds::hashStr(tmpl) ^ ((u64)seed * 0x9E3779B97F4A7C15ull)); }
u64 sub(u64 s, const char* what) { return seeds::mix64(s ^ seeds::hashStr(what)); }

const MtMark& markOf(int mk) {
  static const MtMark none;
  const Lib& L = lib();
  if (L.marks.empty()) return none;
  for (const MtMark& m : L.marks) if (m.mk == mk) return m;
  return mk < L.marks.front().mk ? L.marks.front() : L.marks.back();
}

std::string fmtNum(float v) {
  char b[32];
  if (std::fabs(v - std::round(v)) < 0.05f) snprintf(b, sizeof b, "%d", (int)std::lround(v));
  else snprintf(b, sizeof b, "%.1f", v);
  return b;
}

} // namespace

char techClassLetter(int cls) { static const char L[4] = {'C', 'B', 'A', 'S'}; return L[std::clamp(cls, 0, 3)]; }
int techClassOf(char c) { switch (c) { case 'C': case 'c': return CLS_C; case 'B': case 'b': return CLS_B; case 'A': case 'a': return CLS_A; case 'S': case 's': return CLS_S; default: return -1; } }

const TechStatDef* techStat(const std::string& key) { auto it = lib().stats.find(key); return it == lib().stats.end() ? nullptr : &it->second; }
const TechTemplate* techTemplate(const std::string& key) { auto it = lib().tmpls.find(key); return it == lib().tmpls.end() ? nullptr : &it->second; }

std::vector<const TechTemplate*> techTemplates(const std::string& target, const std::string& family) {
  std::vector<const TechTemplate*> v;
  for (const std::string& k : lib().order) {
    const TechTemplate& T = lib().tmpls.at(k);
    if ((target.empty() || T.target == target) && (family.empty() || T.family == family)) v.push_back(&T);
  }
  return v;
}

std::string techModuleId(const std::string& tmpl, u32 seed) {
  char b[16]; snprintf(b, sizeof b, "#%05u", seed % 100000u);
  return tmpl + b;
}

bool parseTechModuleId(const std::string& id, std::string& tmpl, u32& seed) {
  const size_t h = id.find('#');
  if (h == std::string::npos || h + 1 >= id.size() || id.size() - h - 1 > 5) return false;
  for (size_t i = h + 1; i < id.size(); i++) if (id[i] < '0' || id[i] > '9') return false;
  if (!techTemplate(id.substr(0, h))) return false;
  tmpl = id.substr(0, h); seed = (u32)std::stoul(id.substr(h + 1));
  return true;
}

TechRoll rollTechModule(const std::string& id) {
  TechRoll r;
  std::string t; u32 s = 0;
  if (!parseTechModuleId(id, t, s)) return r;
  const TechTemplate& T = *techTemplate(t);
  r.id = techModuleId(t, s); r.tmpl = t; r.family = T.family; r.target = T.target; r.name = T.name; r.cls = T.cls; r.seed = s;
  const u64 seed = rollSeed(t, s);
  int always = 0; for (auto& S : T.stats) always += S.always;
  int n = (int)std::lround(pickRange(T.n, sub(seed, "n")));
  n = std::clamp(n, std::max(1, always), (int)T.stats.size());
  // the stats it always rolls, then the rest in an order fixed by the seed
  std::vector<std::pair<u64, size_t>> rest;
  for (size_t i = 0; i < T.stats.size(); i++) if (!T.stats[i].always) rest.push_back({seeds::mix64(seed ^ seeds::hashStr(T.stats[i].stat)), i});
  std::sort(rest.begin(), rest.end());
  std::vector<bool> take(T.stats.size(), false);
  for (size_t i = 0; i < T.stats.size(); i++) take[i] = T.stats[i].always;
  for (int k = 0; k < n - always && k < (int)rest.size(); k++) take[rest[(size_t)k].second] = true;
  for (size_t i = 0; i < T.stats.size(); i++) if (take[i]) r.stats.push_back({T.stats[i].stat, pickRange(T.stats[i].r, sub(seed, T.stats[i].stat.c_str()))});
  return r;
}

std::string techStatText(const std::string& stat, float v) {
  const TechStatDef* d = techStat(stat);
  const std::string op = d ? d->op : "mul", unit = d ? d->unit : "";
  if (op == "mul") { const float pct = (v - 1) * 100; return (pct >= 0 ? "+" : "") + fmtNum(pct) + "%"; }
  if (unit == "%") return (v >= 0 ? "+" : "") + fmtNum(v * 100) + "%";
  if (unit == "C") return (v >= 0 ? "+" : "") + fmtNum(v) + " C";
  return (v >= 0 ? "+" : "") + fmtNum(v) + unit;
}

std::string techModuleName(const TechRoll& r) { return r.ok() ? r.name + " (" + std::string(1, techClassLetter(r.cls)) + ")" : std::string(); }

std::string techModuleLine(const TechRoll& r) {
  std::string s;
  for (auto& [k, v] : r.stats) { const TechStatDef* d = techStat(k); s += (s.empty() ? "" : ", ") + (d ? d->name : k) + " " + techStatText(k, v); }
  return s;
}

ItemStack techModuleStack(const std::string& id) {
  const TechRoll r = rollTechModule(id);
  if (!r.ok()) return ItemStack();
  ItemStack s(r.target + "_upgrade", 1);
  s.tag = json{{"tm", r.id}};
  return s;
}

std::string techModuleOf(const ItemStack& s) {
  if (s.empty() || !s.tag.is_object() || !s.tag.contains("tm") || !s.tag["tm"].is_string()) return std::string();
  return s.tag["tm"].get<std::string>();
}

int rollTechClass(u64 seed, int wealth) {
  const int* o = lib().wealth[std::clamp(wealth, 0, 2)];
  const int tot = o[0] + o[1] + o[2] + o[3];
  if (tot <= 0) return CLS_C;
  int u = (int)(seeds::unit(seeds::mix64(seed ^ 0xC1A55C1A55ull)) * tot);
  for (int c = 0; c < 4; c++) { if (u < o[c]) return c; u -= o[c]; }
  return CLS_S;
}

std::string rollTechModuleId(u64 seed, const std::string& target, int wealth) {
  const int cls = rollTechClass(seed, wealth);
  std::vector<const TechTemplate*> pool;
  for (int c = cls; c >= 0 && pool.empty(); c--)   // (a family without that class: the next class down)
    for (const TechTemplate* T : techTemplates(target)) if (T->cls == c) pool.push_back(T);
  if (pool.empty()) return std::string();
  const u64 h = seeds::mix64(seed ^ 0x7EC4F00Dull);
  const TechTemplate* T = pool[(size_t)(h % pool.size())];
  return techModuleId(T->key, (u32)(seeds::mix64(h) % 100000u));
}

std::map<std::string, float> techSums(const std::vector<std::string>& ids, const std::string& target) {
  std::map<std::string, float> out;
  for (const std::string& id : ids) {
    const TechRoll r = rollTechModule(id);
    if (!r.ok() || r.target != target) continue;
    for (auto& [k, v] : r.stats) {
      const TechStatDef* d = techStat(k);
      const bool mul = !d || d->op == "mul";
      auto it = out.find(k);
      if (it == out.end()) out[k] = v;
      else it->second = mul ? it->second * v : it->second + v;
    }
  }
  return out;
}

// ---- the multitool ------------------------------------------------------------------------------------------------------
const std::vector<MtMode>& multitoolModes() { return lib().modes; }
float batteryCharge() { return lib().battery; }
int multitoolSlots(int cls) { return lib().classes[std::clamp(cls, 0, 3)].slots; }
int shipTechSlots() { return lib().shipSlots; }

bool isMultitool(const ItemStack& s) {
  if (s.empty()) return false;
  const ItemDef* d = s.def();
  return d && d->has("multitool");
}

MultitoolSpec multitoolSpec(const ItemStack& s) {
  MultitoolSpec m;
  if (!s.tag.is_object() || !s.tag.contains("mt") || !s.tag["mt"].is_object()) return m;
  const json& t = s.tag["mt"];
  m.seed = t.value("s", 0u);
  const std::string c = t.value("c", std::string("C"));
  m.cls = std::max(0, techClassOf(c.empty() ? 'C' : c[0]));
  m.mk = std::clamp(t.value("mk", 1), 1, 5);
  if (t.contains("mods") && t["mods"].is_array()) for (const json& x : t["mods"]) if (x.is_string()) m.mods.push_back(x.get<std::string>());
  m.charge = t.contains("ch") && t["ch"].is_number() ? t["ch"].get<float>() : -1.f;
  m.mode = t.value("md", 0);
  return m;
}

void setMultitoolSpec(ItemStack& s, const MultitoolSpec& m) {
  if (!s.tag.is_object()) s.tag = json::object();
  json t = {{"s", m.seed}, {"c", std::string(1, techClassLetter(m.cls))}, {"mk", m.mk}, {"mods", m.mods}};
  if (m.charge >= 0) t["ch"] = std::round(m.charge * 100) / 100;
  if (m.mode) t["md"] = m.mode;
  s.tag["mt"] = std::move(t);
}

ItemStack makeMultitool(u32 seed, int cls, int mk) {
  ItemStack s("multitool", 1);
  MultitoolSpec m; m.seed = seed % 100000u; m.cls = std::clamp(cls, 0, 3); m.mk = std::clamp(mk, 1, 5);
  setMultitoolSpec(s, m);
  return s;
}

ItemStack rollMultitool(u64 seed, int wealth, int mk) {
  return makeMultitool((u32)(seeds::mix64(seed ^ 0x3171ull) % 100000u), rollTechClass(seed, wealth), mk);
}

std::string multitoolName(const ItemStack& s) {
  const MultitoolSpec m = multitoolSpec(s);
  return std::string("Multitool (") + techClassLetter(m.cls) + "-class, Mk" + std::to_string(m.mk) + ")";
}

MultitoolStats multitoolStats(const MultitoolSpec& m) {
  MultitoolStats S;
  const MtMark& M = markOf(m.mk);
  const MtClass& C = lib().classes[std::clamp(m.cls, 0, 3)];
  S.mk = M.mk; S.cls = m.cls; S.tier = M.tier; S.slots = C.slots;
  const u64 seed = seeds::mix64(0x5EEDC1A5ull ^ m.seed);
  auto bonus = [&](const char* what) { return C.lo + (C.hi - C.lo) * (float)seeds::unit(sub(seed, what)); };
  S.bonusDmg = bonus("dmg"); S.bonusMine = bonus("mine"); S.bonusScan = bonus("scan");
  const std::string mk = "Mk" + std::to_string(M.mk), cl = std::string(1, techClassLetter(m.cls)) + "-class";
  S.speed = M.speed; S.reach = M.reach; S.heatTime = M.heatTime; S.coolTime = M.coolTime; S.chargeMax = M.charge; S.drain = M.drain;
  S.boltDmg = M.boltDmg; S.boltRate = M.boltRate; S.clip = M.clip; S.scan = M.scan; S.shape = M.shape;
  auto base = [&](const char* k, float v) { S.src[k].push_back({mk, v, '='}); };
  base("mine", M.speed); base("heat", M.heatTime); base("cool", M.coolTime); base("charge", M.charge); base("drain", M.drain);
  base("dmg", M.boltDmg); base("rate", M.boltRate); base("clip", M.clip); base("scan", M.scan); base("shape", M.shape);
  S.speed *= 1 + S.bonusMine; S.src["mine"].push_back({cl, 1 + S.bonusMine, '*'});
  S.boltDmg *= 1 + S.bonusDmg; S.src["dmg"].push_back({cl, 1 + S.bonusDmg, '*'});
  S.scan *= 1 + S.bonusScan; S.src["scan"].push_back({cl, 1 + S.bonusScan, '*'});
  for (const std::string& id : m.mods) {
    const TechRoll r = rollTechModule(id);
    if (!r.ok() || r.target != "tool") continue;
    const std::string nm = techModuleName(r);
    for (auto& [k, v] : r.stats) {
      float* f = k == "mine" ? &S.speed : k == "heat" ? &S.heatTime : k == "drain" ? &S.drain : k == "cool" ? &S.coolTime : k == "scan" ? &S.scan
               : k == "dmg" ? &S.boltDmg : k == "rate" ? &S.boltRate : k == "clip" ? &S.clip : k == "shape" ? &S.shape : k == "charge" ? &S.chargeMax : nullptr;
      if (!f) continue;
      const TechStatDef* d = techStat(k);
      const bool mul = !d || d->op == "mul";
      if (mul) *f *= v; else *f += v;
      S.src[k].push_back({nm, v, mul ? '*' : '+'});
    }
  }
  return S;
}

float multitoolCharge(const ItemStack& s) {
  const MultitoolSpec m = multitoolSpec(s);
  const float cap = multitoolStats(m).chargeMax;
  return m.charge < 0 ? cap : std::min(m.charge, cap);
}

void setMultitoolCharge(ItemStack& s, float charge) {
  MultitoolSpec m = multitoolSpec(s);
  m.charge = std::clamp(charge, 0.f, multitoolStats(m).chargeMax);
  setMultitoolSpec(s, m);
}

std::string multitoolModelKey(const ItemStack& s) {
  if (!isMultitool(s)) return std::string();
  const MultitoolSpec m = multitoolSpec(s);
  return "mt:" + std::to_string(m.seed) + ":" + std::string(1, techClassLetter(m.cls)) + ":" + std::to_string(m.mk);
}

bool parseMultitoolModelKey(const std::string& key, u32& seed, int& cls, int& mk) {
  if (key.rfind("mt:", 0) != 0) return false;
  const size_t a = key.find(':', 3); if (a == std::string::npos) return false;
  const size_t b = key.find(':', a + 1); if (b == std::string::npos || b != a + 2) return false;
  try { seed = (u32)std::stoul(key.substr(3, a - 3)); mk = std::stoi(key.substr(b + 1)); } catch (...) { return false; }
  cls = techClassOf(key[a + 1]);
  return cls >= 0 && mk >= 1 && mk <= 5;
}

PartPick multitoolParts(u32 seed, int cls) {
  const PartTree* T = partTree("multitool/multitool");
  if (!T) return PartPick{};
  PickContext ctx; ctx.tags["cls"] = std::string(1, techClassLetter(cls));
  return pickParts(*T, seeds::mix64(0x31717001ull ^ seed), ctx);
}

std::string fitModuleProblem(const ItemStack& tool, const std::string& moduleId) {
  if (!isMultitool(tool)) return "Only a multitool takes these";
  const TechRoll r = rollTechModule(moduleId);
  if (!r.ok()) return "That isn't an upgrade module";
  if (r.target != "tool") return r.target == "suit" ? "That's a suit upgrade: lay your suit on the bench for it" : "That's a ship upgrade: fit it at a bench aboard your ship";
  const MultitoolSpec m = multitoolSpec(tool);
  if ((int)m.mods.size() >= multitoolSlots(m.cls)) return "Every slot is taken (" + std::to_string(multitoolSlots(m.cls)) + ")";
  int same = 0;
  for (const std::string& id : m.mods) { if (id == r.id) return "That very module is fitted already"; std::string t; u32 s; if (parseTechModuleId(id, t, s) && techTemplate(t)->family == r.family) same++; }
  if (same >= 3) return "Three of that kind are fitted already";
  return std::string();
}

bool fitModule(ItemStack& tool, const std::string& moduleId) {
  if (!fitModuleProblem(tool, moduleId).empty()) return false;
  MultitoolSpec m = multitoolSpec(tool);
  const float had = multitoolCharge(tool);
  m.mods.push_back(rollTechModule(moduleId).id);
  m.charge = std::min(had, multitoolStats(m).chargeMax);
  setMultitoolSpec(tool, m);
  return true;
}

std::string takeModule(ItemStack& tool, int index) {
  if (!isMultitool(tool)) return std::string();
  MultitoolSpec m = multitoolSpec(tool);
  if (index < 0 || index >= (int)m.mods.size()) return std::string();
  const float had = multitoolCharge(tool);
  const std::string id = m.mods[(size_t)index];
  m.mods.erase(m.mods.begin() + index);
  m.charge = std::min(had, multitoolStats(m).chargeMax);
  setMultitoolSpec(tool, m);
  return id;
}

// ---- the hold (core/multitool_hold.h) -----------------------------------------------------------------------------------
MtLayout multitoolLayout(u32 seed, int cls) {
  MtLayout L;
  const PartPick pick = multitoolParts(seed, cls);
  auto id = [&](const char* slot) { const PartChoice* c = pick.bySlot(slot); return c ? c->id : std::string(); };
  auto it = pick.values.find("barrel");
  const float bl = it == pick.values.end() ? 1.f : it->second;
  const std::string frame = id("frame"), barrel = id("barrel");
  const bool heavy = frame == "frame_heavy", sleek = frame == "frame_sleek" || frame == "frame_royal";
  L.frontF = heavy ? 0.71f : sleek ? 0.7f : 0.68f;
  L.topU = heavy ? 0.22f : sleek ? 0.17f : 0.2f;
  L.barrelK = bl; L.f0 = L.frontF - 0.02f; L.f1 = L.f0 + 0.34f * bl;
  if (barrel == "barrel_rail") L.muzzle = vec2(L.f1 + 0.08f, 0.065f);
  else if (barrel == "barrel_block") L.muzzle = vec2(L.f0 + 0.3f * bl + 0.04f, 0.075f);
  else if (barrel == "barrel_tube") L.muzzle = vec2(L.f1 + 0.13f, 0.075f);
  else if (barrel == "barrel_prongs") L.muzzle = vec2(L.f1 + 0.04f, 0.07f);
  else L.muzzle = vec2(L.f1 + 0.01f, 0.07f);
  return L;
}

vec3 multitoolModelPoint(float f, float u, float z) {
  const float r2 = 0.70710678f;
  return vec3(-0.44f + r2 * f - r2 * u, -0.44f + r2 * f + r2 * u, z);
}
vec3 multitoolGripModel() { return multitoolModelPoint(0.225f, -0.17f); }
vec3 multitoolMuzzleModel(u32 seed, int cls) { const MtLayout L = multitoolLayout(seed, cls); return multitoolModelPoint(L.muzzle.x, L.muzzle.y); }
vec3 multitoolBarrelAxisModel() { return glm::normalize(vec3(1, 1, 0)); }

mat4 multitoolHoldMatrix(vec3 fist, float yaw, float pitch, float scale) { return aimHoldMatrix(fist, yaw, pitch, scale, multitoolGripModel()); }
mat4 aimHoldMatrix(vec3 fist, float yaw, float pitch, float scale, vec3 gripModel) {
  const float cp = std::cos(pitch);
  const vec3 f(-std::sin(yaw) * cp, std::sin(pitch), -std::cos(yaw) * cp);   // (the look, as lookVector)
  vec3 r = glm::cross(f, vec3(0, 1, 0));
  r = glm::length(r) < 1e-4f ? vec3(std::cos(yaw), 0, -std::sin(yaw)) : glm::normalize(r);
  const vec3 u = glm::cross(r, f);
  const vec3 fw = glm::normalize(f - r * std::tan(MT_TOE_IN) + u * std::tan(MT_TOE_UP));   // (in toward the middle, a little up)
  const vec3 up = glm::normalize(u - fw * glm::dot(u, fw)), side = glm::cross(fw, up);
  const float r2 = 0.70710678f;
  const mat3 src(vec3(r2, r2, 0), vec3(-r2, r2, 0), vec3(0, 0, 1));   // (the picture's barrel, top, side)
  const mat3 dst(fw, up, side);
  mat4 g = glm::translate(mat4(1), fist) * mat4(dst * glm::transpose(src));
  g = glm::scale(g, vec3(scale));
  return glm::translate(g, -gripModel);
}

} // namespace dq

