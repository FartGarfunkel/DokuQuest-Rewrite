// assets/ship_parts/families.cpp — see families.h: the builders' registry and the list of families.
#include "assets/ship_parts/families.h"
#include "assets/ship_hull.h"
#include <map>
#include <mutex>

namespace dq::hull {
namespace {
std::map<std::string, PartBuilder>& builders() { static std::map<std::string, PartBuilder> m; return m; }
}

void registerPartBuilder(const std::string& name, PartBuilder fn) { builders()[name] = std::move(fn); }
const PartBuilder* partBuilder(const std::string& name) { auto it = builders().find(name); return it == builders().end() ? nullptr : &it->second; }

void registerPartFamilies() {
  static std::once_flag once;
  std::call_once(once, [] {
    registerAddonParts();
    registerCockpitParts();
    registerHabParts();
    registerEngineParts();
    registerThrusterParts();
    registerDriveParts();
    registerWingSetParts();
    registerWingParts();
    registerLegParts();
    registerLiftParts();
    registerMeasuredMounts();
  });
}

float PartCtx::num(const char* k, float d) const { return p.contains(k) && p[k].is_number() ? p[k].get<float>() : d; }
std::vector<float> PartCtx::nums(const char* k) const {
  std::vector<float> v;
  if (p.contains(k) && p[k].is_array()) for (auto& x : p[k]) if (x.is_number()) v.push_back(x.get<float>());
  return v;
}
std::vector<std::vector<float>> PartCtx::rows(const char* k) const {
  std::vector<std::vector<float>> v;
  if (p.contains(k) && p[k].is_array()) for (auto& r : p[k]) { std::vector<float> row; if (r.is_array()) for (auto& x : r) if (x.is_number()) row.push_back(x.get<float>()); v.push_back(row); }
  return v;
}
u8 PartCtx::mover(const Mover& m) { M.movers.push_back(m); return (u8)(P_MOVER + M.movers.size() - 1); }

Outline outlineOf(const json& p) {
  Outline o{4.45f, -1.35f, 5.0f, -0.6f, 3.6f, 4.0f, 4.6f};
  if (p.contains("outline") && p["outline"].is_array() && p["outline"].size() >= 6) {
    const auto& a = p["outline"];
    o.xb = a[0].get<float>(); o.x = a[1].get<float>(); o.yFoot = a[2].get<float>(); o.yTop = a[3].get<float>(); o.xr = a[4].get<float>(); o.yRoof = a[5].get<float>();
  }
  if (p.contains("keel") && p["keel"].is_number()) o.yKeel = p["keel"].get<float>();
  return o;
}

} // namespace dq::hull
