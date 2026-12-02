// gen/scatter.cpp — see scatter.h.
#include "gen/scatter.h"
#include "gen/generator.h"
#include "common/noise.h"
#include "common/seeds.h"
#include "core/registry.h"
#include <algorithm>
#include <cmath>
#include <map>

namespace dq {
namespace {

constexpr double DEG = 3.14159265358979 / 180.0;

void rng(const json& j, const char* k, double& lo, double& hi) {
  if (!j.contains(k)) return;
  const json& v = j[k];
  if (v.is_number()) lo = hi = v.get<double>();
  else if (v.is_array() && v.size() == 2) { lo = v[0].get<double>(); hi = v[1].get<double>(); }
}

struct Probe {   // the ground at a column: its height, its slope (degrees), its normal
  double h = 0, slope = 0; vec3 n{0, 1, 0};
};
Probe probe(const ScatterGround& g, int x, int z) {
  Probe p; p.h = g.height(x, z);
  const double hx = g.height(x + 1, z) - g.height(x - 1, z), hz = g.height(x, z + 1) - g.height(x, z - 1);
  p.slope = std::atan(std::hypot(hx, hz) * 0.5) / DEG;
  p.n = glm::normalize(vec3((float)(-hx * 0.5), 1.f, (float)(-hz * 0.5)));
  return p;
}

bool fits(const ScatterEntry& e, const ScatterGround& g, int x, int z, const Probe& p) {
  if (p.slope > e.maxSlope) return false;
  if (g.seaLevel >= 0) { const double rel = p.h - g.seaLevel; if (rel < e.minHeight || rel > e.maxHeight) return false; }
  if (!e.on.empty() && g.top) { const std::string t = g.top(x, z); if (std::find(e.on.begin(), e.on.end(), t) == e.on.end()) return false; }
  return true;
}

// a thing's look: its size, turn and tilt from its own seed
ScatterThing dress(const ScatterEntry& e, int entry, u64 id, double px, double pz, const Probe& p, int variant) {
  ScatterThing t; t.entry = entry; t.variant = variant; t.id = id;
  t.pos = vec3((float)px, (float)(p.h + 1), (float)pz);
  auto u = [&](u64 k) { return seeds::unit(seeds::mix64(id ^ (k * 0x9E3779B97F4A7C15ull))); };
  t.scale = (float)(e.scaleMin + (e.scaleMax - e.scaleMin) * u(1));
  t.heightScale = (float)(e.hScaleMin + (e.hScaleMax - e.hScaleMin) * u(2));
  t.yaw = (float)((u(3) * 2 - 1) * e.turn * DEG);
  if (e.align) t.up = p.n;
  else {
    const double a = u(4) * 6.283185307, tl = u(5) * e.tilt * DEG;
    t.up = glm::normalize(vec3((float)(std::sin(tl) * std::cos(a)), (float)std::cos(tl), (float)(std::sin(tl) * std::sin(a))));
  }
  return t;
}

}  // namespace

bool scatterListFromJson(const json& j, ScatterList& out, std::string* why) {
  out = ScatterList{};
  if (!j.is_object()) { if (why) *why = "not an object"; return false; }
  out.key = j.value("key", std::string());
  for (const json& x : j.value("entries", json::array())) {
    ScatterEntry e;
    e.key = x.value("key", std::string());
    if (e.key.empty()) { if (why) *why = "an entry with no key"; return false; }
    e.category = x.value("category", e.category);
    const std::string st = x.value("style", std::string("everywhere"));
    if (st == "everywhere") e.style = ScatterEntry::EVERYWHERE; else if (st == "patches") e.style = ScatterEntry::PATCHES; else if (st == "grid") e.style = ScatterEntry::GRID;
    else { if (why) *why = e.key + ": no style " + st; return false; }
    e.density = x.value("density", e.density); e.slopeDensity = x.value("slopeDensity", e.slopeDensity);
    e.coverage = std::clamp(x.value("coverage", e.coverage), 0.0, 1.0); e.patch = std::max(2.0, x.value("patch", e.patch)); e.typeSize = std::max(2.0, x.value("typeSize", e.typeSize));
    e.variants = std::max(1, x.value("variants", 1));
    e.cell = std::max(4, x.value("cell", e.cell)); e.cellChance = x.value("cellChance", e.cellChance); e.spread = x.value("spread", e.spread);
    if (x.contains("cluster") && x["cluster"].is_array() && x["cluster"].size() == 2) { e.clusterMin = x["cluster"][0].get<int>(); e.clusterMax = x["cluster"][1].get<int>(); }
    e.maxSlope = x.value("maxSlope", e.maxSlope);
    e.minHeight = 0;
    rng(x, "height", e.minHeight, e.maxHeight);
    rng(x, "scale", e.scaleMin, e.scaleMax); rng(x, "heightScale", e.hScaleMin, e.hScaleMax);
    e.tilt = x.value("tilt", e.tilt); e.turn = x.value("turn", e.turn); e.align = x.value("align", false);
    if (x.contains("lod") && x["lod"].is_array()) for (size_t i = 0; i < 5 && i < x["lod"].size(); i++) e.lod[i] = x["lod"][i].get<float>();
    e.radius = x.value("radius", e.radius);
    for (auto& b : x.value("on", json::array())) e.on.push_back(b.get<std::string>());
    if (e.density < 0 || e.clusterMin < 0 || e.clusterMax < e.clusterMin || e.scaleMax < e.scaleMin) { if (why) *why = e.key + ": a range out of order"; return false; }
    out.entries.push_back(std::move(e));
  }
  return true;
}

void scatterArea(const ScatterList& L, u64 seed, int x0, int z0, int w, int d, const ScatterGround& g, std::vector<ScatterThing>& out, double mul) {
  std::map<std::string, int> seen;
  for (size_t ei = 0; ei < L.entries.size(); ei++) {
    const ScatterEntry& e = L.entries[ei];
    // its own seed, by its key (a list reordered or grown keeps every entry's things where they were)
    const int dup = seen[e.key]++;
    const u64 es = seeds::child(seeds::child(seed, e.key, Purpose::Placement), (u64)dup, Purpose::Placement);
    if (e.style == ScatterEntry::GRID) {
      const double reach = e.spread + 1;
      const int i0 = (int)std::floor((x0 - reach) / e.cell), i1 = (int)std::floor((x0 + w + reach) / e.cell);
      const int k0 = (int)std::floor((z0 - reach) / e.cell), k1 = (int)std::floor((z0 + d + reach) / e.cell);
      for (int k = k0; k <= k1; k++) for (int i = i0; i <= i1; i++) {
        if (seeds::atF(es, i, 1, k, 0x6C1) >= e.cellChance) continue;
        const double cx = (i + 0.15 + 0.7 * seeds::atF(es, i, 2, k, 0x6C1)) * e.cell, cz = (k + 0.15 + 0.7 * seeds::atF(es, i, 3, k, 0x6C1)) * e.cell;
        const int n = e.clusterMin + (int)(seeds::at(es, i, 4, k, 0x6C1) % (u64)(e.clusterMax - e.clusterMin + 1));
        const int variant = (int)(seeds::at(es, i, 5, k, 0x6C1) % (u64)e.variants);   // (a cluster is all one kind)
        for (int j = 0; j < n; j++) {
          const double a = seeds::atF(es, i, 10 + j, k, 0x6C2) * 6.283185307, r = std::sqrt(seeds::atF(es, i, 10 + j, k, 0x6C3)) * e.spread;
          const double px = cx + std::cos(a) * r, pz = cz + std::sin(a) * r;
          const int x = (int)std::floor(px), z = (int)std::floor(pz);
          if (x < x0 || x >= x0 + w || z < z0 || z >= z0 + d) continue;   // (another chunk's)
          const Probe p = probe(g, x, z);
          if (!fits(e, g, x, z, p)) continue;
          out.push_back(dress(e, (int)ei, seeds::at(es, i, 100 + j, k, 0x6C4), px, pz, p, variant));
        }
      }
      continue;
    }
    // everywhere and patches: a jittered grid in world cells, one candidate a cell, kept by the local density
    const double dmax = std::max(e.density, e.slopeDensity) * mul;
    if (dmax <= 0) continue;
    const double s = std::max(1.0, 1.0 / std::sqrt(dmax));
    const int i0 = (int)std::floor(x0 / s) - 1, i1 = (int)std::floor((x0 + w) / s) + 1, k0 = (int)std::floor(z0 / s) - 1, k1 = (int)std::floor((z0 + d) / s) + 1;
    const SimplexNoise patchN((u32)(es >> 32)), typeN((u32)es);
    const double thr = 0.75 - 1.5 * e.coverage;
    for (int k = k0; k <= k1; k++) for (int i = i0; i <= i1; i++) {
      const double px = (i + seeds::atF(es, i, 0, k, 0x5C1)) * s, pz = (k + seeds::atF(es, i, 1, k, 0x5C1)) * s;
      const int x = (int)std::floor(px), z = (int)std::floor(pz);
      if (x < x0 || x >= x0 + w || z < z0 || z >= z0 + d) continue;
      double keep = 1;
      if (e.style == ScatterEntry::PATCHES) {
        const double pn = patchN.noise2(px / e.patch, pz / e.patch);
        const double t = std::clamp((pn - (thr - 0.1)) / 0.2, 0.0, 1.0);
        keep = t * t * (3 - 2 * t);
        if (keep <= 0) continue;
      }
      const double roll = seeds::atF(es, i, 2, k, 0x5C1);
      if (roll >= keep * std::min(1.0, dmax * s * s)) continue;   // (cheap first: most candidates go here)
      const Probe p = probe(g, x, z);
      if (!fits(e, g, x, z, p)) continue;
      const double local = (p.slope > 20 && e.slopeDensity >= 0 ? e.slopeDensity : e.density) * mul;
      if (roll >= keep * std::min(1.0, local * s * s)) continue;
      int variant = 0;
      if (e.variants > 1) {
        if (e.style == ScatterEntry::PATCHES) {   // (the variant whose own type noise is highest here: variants in groves)
          double best = -9;
          for (int v = 0; v < e.variants; v++) { const double t = typeN.noise2(px / e.typeSize + v * 31.7, pz / e.typeSize - v * 17.3); if (t > best) { best = t; variant = v; } }
        } else variant = (int)(seeds::at(es, i, 3, k, 0x5C1) % (u64)e.variants);
      }
      out.push_back(dress(e, (int)ei, seeds::at(es, i, 4, k, 0x5C1), px, pz, p, variant));
    }
  }
}

ScatterGround scatterGroundOf(const DimGenerator& gen, double seaLevel) {
  ScatterGround g;
  const DimGenerator* G = &gen;
  g.height = [G](int x, int z) { ColumnSample s; G->sample(x, z, s); return (double)s.height; };
  g.top = [G](int x, int z) { ColumnSample s; G->sample(x, z, s); return reg().block(s.top).key; };
  g.seaLevel = seaLevel;
  return g;
}

}  // namespace dq
