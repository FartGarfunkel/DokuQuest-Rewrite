// common/part_tree.cpp — see part_tree.h.
#include "common/part_tree.h"
#include "common/seeds.h"
#include <algorithm>
#include <cmath>
#include <mutex>
#include <set>

namespace dq {
namespace {

constexpr int MAX_DEPTH = 12;   // (refs nesting refs: a loop stops here)
constexpr float RARE_WEIGHT = 0.1f;

bool readSlots(const json& arr, std::vector<PartSlot>& out, const std::string& where, std::string& why);

bool readVariant(const json& v, PartVariant& out, const std::string& where, std::string& why) {
  if (!v.is_object()) { why = where + ": a variant isn't an object"; return false; }
  out.id = v.value("id", std::string());
  if (out.id.empty()) { why = where + ": a variant has no id"; return false; }
  if (out.id.find_first_of("=/#:") != std::string::npos) { why = where + "=" + out.id + ": an id holds = / # or :"; return false; }
  out.mesh = v.value("mesh", std::string());
  out.ref = v.value("ref", std::string());
  out.rare = v.value("rare", false);
  out.weight = v.contains("weight") ? v["weight"].get<float>() : out.rare ? RARE_WEIGHT : 1.f;
  if (!(out.weight >= 0)) { why = where + "=" + out.id + ": a negative weight"; return false; }
  if (v.contains("when") && v["when"].is_object())
    for (auto& [k, vals] : v["when"].items()) {
      auto& list = out.when[k];
      if (vals.is_array()) for (auto& x : vals) list.push_back(x.get<std::string>());
      else if (vals.is_string()) list.push_back(vals.get<std::string>());
    }
  out.params = v.value("params", json::object());
  if (v.contains("ranges") && v["ranges"].is_object())
    for (auto& [k, r] : v["ranges"].items()) {
      PartRange pr;
      if (!partRangeFromJson(r, pr)) { why = where + "=" + out.id + ": range " + k + " isn't [lo, hi] or {min, max}"; return false; }
      out.ranges[k] = pr;
    }
  if (v.contains("slots") && !readSlots(v["slots"], out.slots, where + "=" + out.id, why)) return false;
  return true;
}

bool readSlots(const json& arr, std::vector<PartSlot>& out, const std::string& where, std::string& why) {
  if (!arr.is_array()) { why = where + ": slots isn't a list"; return false; }
  std::set<std::string> names;
  for (const json& s : arr) {
    PartSlot S;
    S.name = s.value("slot", std::string());
    const std::string path = where.empty() ? S.name : where + "/" + S.name;
    if (S.name.empty()) { why = (where.empty() ? std::string("a top slot") : where) + ": a slot has no name"; return false; }
    if (!names.insert(S.name).second) { why = path + ": two slots of one name"; return false; }
    if (s.contains("count")) {
      const json& c = s["count"];
      if (c.is_array() && c.size() == 2) { S.countMin = c[0].get<int>(); S.countMax = c[1].get<int>(); }
      else if (c.is_number_integer()) S.countMin = S.countMax = c.get<int>();
      if (S.countMin < 0 || S.countMax < S.countMin) { why = path + ": count isn't [min, max] with 0 <= min <= max"; return false; }
    }
    std::set<std::string> ids;
    for (const json& v : s.value("variants", json::array())) {
      PartVariant V;
      if (!readVariant(v, V, path, why)) return false;
      if (!ids.insert(V.id).second) { why = path + ": two variants called " + V.id; return false; }
      S.variants.push_back(std::move(V));
    }
    if (S.variants.empty()) { why = path + ": a slot with no variants"; return false; }
    out.push_back(std::move(S));
  }
  return true;
}

struct Library {
  std::map<std::string, PartTree> trees;
};
Library& libraryMut() {
  static Library L;
  static std::once_flag once;
  std::call_once(once, [] {
    for (const fs::path& f : listDataFiles(dataDir() / "parts")) {
      if (f.extension() != ".json") continue;
      auto j = readJson(f);
      if (!j || !j->is_object()) { DQ_WARN("parts: %s doesn't read", f.string().c_str()); continue; }
      const std::string family = j->value("family", f.stem().string());
      const json trees = j->value("trees", json::object());   // (held: items() over the temporary value() returns ran off its end)
      for (auto& [name, t] : trees.items()) {
        PartTree T; std::string why;
        const std::string key = family + "/" + name;
        if (!partTreeFromJson(key, t, T, &why)) { DQ_WARN("parts: %s: %s", key.c_str(), why.c_str()); continue; }
        L.trees[key] = std::move(T);
      }
    }
  });
  return L;
}
const Library& library() { return libraryMut(); }

// does a variant fit the context's tags (a tag the context doesn't name doesn't filter)
bool fits(const PartVariant& v, const PickContext& ctx) {
  for (auto& [k, allowed] : v.when) {
    auto it = ctx.tags.find(k);
    if (it == ctx.tags.end()) continue;
    if (std::find(allowed.begin(), allowed.end(), it->second) == allowed.end()) return false;
  }
  return true;
}

struct Picker {
  const PickContext& ctx;
  u64 seed;
  PartPick& out;

  // each range picked from "<path>:<name>"; kept as "<prefix><name>" (a part's own: its name; a ref's: under its path)
  void ranges(const std::map<std::string, PartRange>& R, const std::string& path, std::map<std::string, float>& into, const std::string& prefix = "") const {
    for (auto& [name, r] : R) into[prefix + name] = pickRange(r, seeds::child(seed, path + ":" + name, Purpose::Parts));
  }

  void slots(const std::vector<PartSlot>& S, const std::string& base, int depth) {
    if (depth > MAX_DEPTH) return;
    for (const PartSlot& s : S) {
      const std::string path = base.empty() ? s.name : base + "/" + s.name;
      int n = s.countMin;
      if (s.countMax > s.countMin) n = s.countMin + (int)(seeds::child(seed, path + "#n", Purpose::Parts) % (u64)(s.countMax - s.countMin + 1));
      const bool counted = s.countMin != 1 || s.countMax != 1;
      if (counted && ctx.fixed.is_object() && ctx.fixed.contains(path + "#") && ctx.fixed[path + "#"].is_string())   // (a save's count)
        n = std::clamp(std::atoi(ctx.fixed[path + "#"].get<std::string>().c_str()), s.countMin, s.countMax);
      if (counted) out.counts[path] = n;
      for (int i = 0; i < n; i++) one(s, counted ? path + "#" + std::to_string(i) : path, depth);
    }
  }

  void one(const PartSlot& s, const std::string& path, int depth) {
    const PartVariant* chosen = nullptr;
    // a fixed pick (a save's stored id, a bought part) wins when the slot still has it
    if (ctx.fixed.is_object() && ctx.fixed.contains(path) && ctx.fixed[path].is_string()) {
      const std::string id = ctx.fixed[path].get<std::string>();
      for (const PartVariant& v : s.variants) if (v.id == id) { chosen = &v; break; }
    }
    if (!chosen) {
      double total = 0;
      for (const PartVariant& v : s.variants) if (fits(v, ctx)) total += v.weight;
      if (total <= 0) return;   // (nothing fits here: the slot stays empty)
      double r = seeds::unit(seeds::child(seed, path, Purpose::Parts)) * total;
      for (const PartVariant& v : s.variants) {
        if (!fits(v, ctx) || v.weight <= 0) continue;
        chosen = &v;
        if (r < v.weight) break;
        r -= v.weight;
      }
    }
    if (!chosen) return;
    PartChoice c;
    c.path = path + "=" + chosen->id; c.slot = s.name; c.id = chosen->id; c.mesh = chosen->mesh; c.depth = depth; c.variant = chosen;
    ranges(chosen->ranges, c.path, c.values);
    out.parts.push_back(std::move(c));
    const std::string vpath = path + "=" + chosen->id;
    slots(chosen->slots, vpath, depth + 1);
    if (!chosen->ref.empty())
      if (const PartTree* t = partTree(chosen->ref)) {
        ranges(t->ranges, vpath + "/ref", out.values, vpath + "/ref:");   // (a nested tree's own numbers, under its part's path)
        slots(t->slots, vpath + "/ref", depth + 1);
      }
  }
};

double combos(const std::vector<PartSlot>& S, const PickContext& ctx, int depth);
double variantCombos(const PartVariant& v, const PickContext& ctx, int depth) {
  double c = combos(v.slots, ctx, depth + 1);
  if (!v.ref.empty()) if (const PartTree* t = partTree(v.ref)) c *= combos(t->slots, ctx, depth + 1);
  return c;
}
double combos(const std::vector<PartSlot>& S, const PickContext& ctx, int depth) {
  if (depth > MAX_DEPTH) return 1;
  double total = 1;
  for (const PartSlot& s : S) {
    double one = 0;
    for (const PartVariant& v : s.variants) if (fits(v, ctx) && v.weight > 0) one += variantCombos(v, ctx, depth);
    if (one <= 0) continue;
    double n = 0;
    for (int k = s.countMin; k <= s.countMax; k++) n += std::pow(one, k);
    total *= std::max(1.0, n);
  }
  return total;
}

void problems(const std::vector<PartSlot>& S, const std::string& base, std::string& out, int depth) {
  if (depth > MAX_DEPTH) { out += base + ": nested too deep; "; return; }
  for (const PartSlot& s : S) {
    const std::string path = base.empty() ? s.name : base + "/" + s.name;
    std::set<std::string> ids; double total = 0;
    if (s.countMin < 0 || s.countMax < s.countMin) out += path + ": count out of order; ";
    for (const PartVariant& v : s.variants) {
      if (!ids.insert(v.id).second) out += path + ": two variants called " + v.id + "; ";
      if (!(v.weight >= 0)) out += path + "=" + v.id + ": negative weight; ";
      total += v.weight;
      for (auto& [k, r] : v.ranges) if (r.hi < r.lo) out += path + "=" + v.id + ":" + k + ": range upside down; ";
      if (!v.ref.empty() && !partTree(v.ref)) out += path + "=" + v.id + ": no tree " + v.ref + "; ";
      problems(v.slots, path + "=" + v.id, out, depth + 1);
    }
    if (s.variants.empty() || total <= 0) out += path + ": nothing to pick; ";
  }
}

}  // namespace

json PartPick::ids() const {
  json o = json::object();
  for (auto& [path, n] : counts) o[path + "#"] = std::to_string(n);   // (how many copies a counted slot made)
  for (const PartChoice& c : parts) { const size_t eq = c.path.rfind('='); o[c.path.substr(0, eq)] = c.id; }
  return o;
}
const PartChoice* PartPick::find(const std::string& slotPath) const {
  for (const PartChoice& c : parts) if (c.path.size() == slotPath.size() + 1 + c.id.size() && c.path.compare(0, slotPath.size(), slotPath) == 0 && c.path[slotPath.size()] == '=') return &c;
  return nullptr;
}
const PartChoice* PartPick::bySlot(const std::string& slotName) const { for (const PartChoice& c : parts) if (c.slot == slotName) return &c; return nullptr; }
std::string PartPick::signature() const {
  std::string s;
  for (const PartChoice& c : parts) { s += c.path; s += ';'; }
  return s;
}

bool partRangeFromJson(const json& j, PartRange& out) {
  out = PartRange{};
  if (j.is_array() && j.size() == 2 && j[0].is_number() && j[1].is_number()) { out.lo = j[0].get<float>(); out.hi = j[1].get<float>(); return out.hi >= out.lo; }
  if (j.is_number()) { out.lo = out.hi = j.get<float>(); return true; }
  if (!j.is_object() || !j.contains("min") || !j.contains("max")) return false;
  out.lo = j["min"].get<float>(); out.hi = j["max"].get<float>(); out.integer = j.value("int", false);
  static const std::map<std::string, int> CURVES = {{"even", 0}, {"max_uncommon", 2}, {"max_rare", 3}, {"max_super_rare", 5},
                                                    {"min_uncommon", -2}, {"min_rare", -3}, {"min_super_rare", -5}};
  if (j.contains("curve")) { auto it = CURVES.find(j["curve"].get<std::string>()); if (it == CURVES.end()) return false; out.curve = it->second; }
  return out.hi >= out.lo;
}

float pickRange(const PartRange& r, u64 seed) {
  double u = seeds::unit(seeds::mix64(seed));
  if (r.curve > 0) u = std::pow(u, (double)r.curve);                 // (the top is uncommon: values bunch low)
  else if (r.curve < 0) u = 1.0 - std::pow(1.0 - u, (double)-r.curve);   // (the bottom is uncommon: they bunch high)
  if (r.integer) {
    const int lo = (int)std::lround(r.lo), hi = (int)std::lround(r.hi);
    return (float)std::min(hi, lo + (int)std::floor(u * (hi - lo + 1)));
  }
  return (float)(r.lo + (r.hi - r.lo) * u);
}

bool partTreeFromJson(const std::string& key, const json& j, PartTree& out, std::string* why) {
  std::string w;
  out = PartTree{}; out.key = key;
  if (!j.is_object()) { if (why) *why = "not an object"; return false; }
  out.kit = j.value("kit", std::string()); out.rig = j.value("rig", std::string()); out.version = j.value("version", 1);
  if (!readSlots(j.value("slots", json::array()), out.slots, "", w)) { if (why) *why = w; return false; }
  if (j.contains("ranges") && j["ranges"].is_object())
    for (auto& [k, r] : j["ranges"].items()) {
      PartRange pr;
      if (!partRangeFromJson(r, pr)) { if (why) *why = "range " + k + " isn't [lo, hi] or {min, max}"; return false; }
      out.ranges[k] = pr;
    }
  for (auto& [k, v] : j.items()) if (k != "kit" && k != "rig" && k != "version" && k != "slots" && k != "ranges") out.extra[k] = v;
  return true;
}

std::string partTreeProblem(const PartTree& t) {
  std::string out;
  problems(t.slots, "", out, 0);
  for (auto& [k, r] : t.ranges) if (r.hi < r.lo) out += ":" + k + ": range upside down; ";
  return out;
}

const PartTree* partTree(const std::string& key) {
  const Library& L = library();
  auto it = L.trees.find(key);
  return it == L.trees.end() ? nullptr : &it->second;
}
std::vector<std::string> partTreeKeys(const std::string& family) {
  std::vector<std::string> v;
  for (auto& [k, t] : library().trees) if (family.empty() || k.compare(0, family.size() + 1, family + "/") == 0) v.push_back(k);
  return v;
}

PartPick pickParts(const PartTree& t, u64 seed, const PickContext& ctx) {
  PartPick out; out.tree = t.key; out.seed = seed;
  Picker P{ctx, seed, out};
  P.ranges(t.ranges, "", out.values);
  P.slots(t.slots, "", 0);
  return out;
}

double partCombinations(const PartTree& t, const PickContext& ctx) { return combos(t.slots, ctx, 0); }

void addPartTree(PartTree t) { Library& L = libraryMut(); const std::string k = t.key; L.trees[k] = std::move(t); }

}  // namespace dq
