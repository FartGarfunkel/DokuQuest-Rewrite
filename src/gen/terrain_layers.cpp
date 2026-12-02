// gen/terrain_layers.cpp — see terrain_layers.h.
#include "gen/terrain_layers.h"
#include "common/seeds.h"
#include <atomic>
#include <cmath>

namespace dq {

struct TerrainLayers::Layer {
  enum Type { NOISE, CANYONS, CRATERS, SHAPES, ARCHES, BLOBS, RISE } type = NOISE;
  double riseR = 48, riseTop = 130;   // rise: the ground at least riseTop within 0.55 riseR of the landing ground, easing out by riseR
  int index = 0;
  // noise
  double height = 0, width = 100, gain = 0.5; int octaves = 1;
  int mode = 0;     // 0 signed, 1 lift, 2 cut
  int shape = 0;    // 0 smooth, 1 ridged, 2 billow
  double patchRatio = 1, patchSize = 600; int terraceSteps = 0; double terraceSharp = 0.5, erode = 0, warpAmp = 0, warpWidth = 200;
  int src = 0;      // 1..3: an old card's noises; 0: its own
  std::unique_ptr<SimplexNoise> own, mask, warpN;
  double ox = 0, oz = 0;
  // canyons
  double kScale = 500, kWidth = 0.07, kDepth = 40; bool legacyCanyon = false;
  // craters
  int cCell = 112, cCount = 2, cSalt = 0; double cRMin = 6, cRMax = 30, cDepth = 0.45, cRim = 0.2;
  // the 3D layers
  int form = 0;     // shapes: 0 sphere, 1 hemisphere, 2 cone, 3 cube, 4 superformula
  int cell = 256, reach = 1; double chance = 0.5;
  double aLo = 8, aHi = 12, bLo = 8, bHi = 12, sLo = 0, sHi = 0, rough = 0, m = 5;
  bool subtract = false;
  u64 seed64 = 0;
};

namespace {

std::atomic<u32> g_builds{1};

double num(const json& j, const char* k, double d) { return j.contains(k) && j[k].is_number() ? j[k].get<double>() : d; }
void range(const json& j, const char* k, double& lo, double& hi, double dlo, double dhi) {
  lo = dlo; hi = dhi;
  if (!j.contains(k)) return;
  const json& v = j[k];
  if (v.is_number()) lo = hi = v.get<double>();
  else if (v.is_array() && v.size() == 2) { lo = v[0].get<double>(); hi = v[1].get<double>(); }
}

// the ground under a shape's middle, kept per thread for the chunk's columns that ask again
struct CentreCache {
  struct E { u32 owner = 0; int layer = 0, cx = 0, cz = 0; double v = 0; bool ok = false; };
  E slot[2048];
};
thread_local CentreCache g_centres;

}  // namespace

TerrainLayers::TerrainLayers() = default;
TerrainLayers::~TerrainLayers() = default;

void TerrainLayers::build(const json& L, i32 s) {
  seed = s;
  layers.clear(); any3D = false;
  n1 = SimplexNoise((u32)s * 2654435761u + 11); n2 = SimplexNoise((u32)s * 40503u + 977); n3 = SimplexNoise((u32)s * 97u + 31337);
  const u64 root = seeds::child(seeds::root(s), seeds::hashStr("land"), Purpose::Land);
  build_ = g_builds.fetch_add(1);
  auto add = [&](std::unique_ptr<Layer> l) { l->index = (int)layers.size(); layers.push_back(std::move(l)); };
  if (!L.contains("layers")) {
    // a hand-made card's old fields, as layers in their old order: the land comes out block for block as it was
    base = num(L, "base", 150.0);
    { auto l = std::make_unique<Layer>(); l->type = Layer::NOISE; l->src = 1; l->height = num(L, "amp", 10.0); l->width = num(L, "scale", 250.0); l->octaves = 4; add(std::move(l)); }
    if (L.contains("detail") && L["detail"].is_array() && L["detail"].size() == 2) {
      auto l = std::make_unique<Layer>(); l->type = Layer::NOISE; l->src = 2; l->height = L["detail"][0].get<double>(); l->width = L["detail"][1].get<double>(); l->octaves = 1; add(std::move(l));
    }
    if (L.contains("canyons")) {
      const json& c = L["canyons"]; auto l = std::make_unique<Layer>(); l->type = Layer::CANYONS; l->legacyCanyon = true;
      l->kScale = num(c, "scale", 500.0); l->kWidth = num(c, "width", 0.07); l->kDepth = num(c, "depth", 40.0); add(std::move(l));
    }
    if (L.contains("craters")) {
      const json& c = L["craters"]; auto l = std::make_unique<Layer>(); l->type = Layer::CRATERS;
      l->cCell = (int)num(c, "cell", 112); l->cCount = (int)num(c, "count", 2); l->cRMin = num(c, "rMin", 6.0); l->cRMax = num(c, "rMax", 30.0); l->cDepth = num(c, "depth", 0.45); l->cRim = num(c, "rim", 0.2);
      add(std::move(l));
    }
    return;
  }
  base = num(L, "datum", num(L, "base", 120.0));
  int i = 0;
  for (const json& j : L["layers"]) {
    const std::string t = j.value("type", std::string("noise"));
    auto l = std::make_unique<Layer>();
    l->seed64 = seeds::child(root, (u64)i, Purpose::TerrainLayer);
    const u32 ns = (u32)(l->seed64 >> 32);
    if (t == "noise") {
      l->type = Layer::NOISE;
      l->height = num(j, "height", 10); l->width = std::max(1.0, num(j, "width", 100)); l->octaves = std::clamp((int)num(j, "octaves", 3), 1, 10); l->gain = num(j, "gain", 0.5);
      const std::string mode = j.value("mode", std::string("signed")), shape = j.value("shape", std::string("smooth"));
      l->mode = mode == "lift" ? 1 : mode == "cut" ? 2 : 0;
      l->shape = shape == "ridged" ? 1 : shape == "billow" ? 2 : 0;
      l->src = (int)num(j, "legacy", 0);
      if (j.contains("patches")) { l->patchRatio = std::clamp(num(j["patches"], "ratio", 1.0), 0.0, 1.0); l->patchSize = std::max(16.0, num(j["patches"], "size", 600)); l->mask = std::make_unique<SimplexNoise>(ns ^ 0xA5A5u); }
      if (j.contains("terraces")) { l->terraceSteps = (int)num(j["terraces"], "steps", 0); l->terraceSharp = std::clamp(num(j["terraces"], "sharp", 0.5), 0.02, 1.0); }
      l->erode = std::clamp(num(j, "erode", 0.0), 0.0, 1.0);
      if (j.contains("warp")) { l->warpAmp = num(j["warp"], "amp", 0); l->warpWidth = std::max(4.0, num(j["warp"], "width", 200)); l->warpN = std::make_unique<SimplexNoise>(ns ^ 0x5A5Au); }
      l->own = std::make_unique<SimplexNoise>(ns);
      l->ox = seeds::unit(seeds::child(l->seed64, 1, Purpose::TerrainLayer)) * 1000.0; l->oz = seeds::unit(seeds::child(l->seed64, 2, Purpose::TerrainLayer)) * 1000.0;
    } else if (t == "canyons") {
      l->type = Layer::CANYONS; l->kScale = num(j, "scale", 500); l->kWidth = num(j, "width", 0.07); l->kDepth = num(j, "depth", 40);
      l->legacyCanyon = num(j, "legacy", 0) == 3; if (!l->legacyCanyon) l->own = std::make_unique<SimplexNoise>(ns);
    } else if (t == "craters") {
      l->type = Layer::CRATERS; l->cCell = std::max(16, (int)num(j, "cell", 112)); l->cCount = (int)num(j, "count", 2); l->cRMin = num(j, "rMin", 6); l->cRMax = num(j, "rMax", 30);
      l->cDepth = num(j, "depth", 0.45); l->cRim = num(j, "rim", 0.2); l->cSalt = num(j, "legacy", 0) ? 0 : 100 * (i + 1);
    } else if (t == "rise") {
      l->type = Layer::RISE; l->riseR = std::max(8.0, num(j, "r", 48)); l->riseTop = num(j, "top", base + 10);
      l->own = std::make_unique<SimplexNoise>(ns);
    } else if (t == "shapes" || t == "arches" || t == "blobs") {
      l->type = t == "shapes" ? Layer::SHAPES : t == "arches" ? Layer::ARCHES : Layer::BLOBS;
      l->cell = std::max(16, (int)num(j, "cell", 256)); l->chance = num(j, "chance", 0.5); l->rough = num(j, "rough", 0); l->subtract = j.value("subtract", false); l->m = num(j, "m", 5);
      const std::string f = j.value("shape", std::string("sphere"));
      l->form = f == "hemisphere" ? 1 : f == "cone" ? 2 : f == "cube" ? 3 : f == "superformula" ? 4 : 0;
      if (l->type == Layer::ARCHES) { range(j, "span", l->aLo, l->aHi, 16, 24); range(j, "thick", l->bLo, l->bHi, 3, 5); }
      else if (l->type == Layer::BLOBS) { range(j, "r", l->aLo, l->aHi, 8, 14); range(j, "h", l->bLo, l->bHi, 5, 8); }
      else { range(j, "w", l->aLo, l->aHi, 6, 10); range(j, "h", l->bLo, l->bHi, 8, 14); }
      range(j, l->type == Layer::BLOBS ? "lift" : "sink", l->sLo, l->sHi, 0, 0);
      const double extent = l->type == Layer::ARCHES ? l->aHi + l->bHi : l->aHi * (1.0 + l->rough) * (l->form == 3 ? 1.42 : 1.0) * (l->form == 4 ? 1.6 : 1.0);
      l->reach = std::max(1, (int)std::ceil(extent / l->cell));
      l->own = std::make_unique<SimplexNoise>(ns);
      any3D = true;
    } else { i++; continue; }
    add(std::move(l));
    i++;
  }
}

double TerrainLayers::height2D(int x, int z, double* inCrater) const {
  double h = base;
  double into = -1;
  for (const auto& lp : layers) {
    const Layer& l = *lp;
    switch (l.type) {
      case Layer::NOISE: {
        const SimplexNoise& N = l.src == 1 ? n1 : l.src == 2 ? n2 : l.src == 3 ? n3 : *l.own;
        double sx = x / l.width + l.ox, sz = z / l.width + l.oz;
        if (l.warpAmp > 0) { sx += l.warpAmp / l.width * l.warpN->noise2(x / l.warpWidth, z / l.warpWidth); sz += l.warpAmp / l.width * l.warpN->noise2(x / l.warpWidth + 17.3, z / l.warpWidth - 9.1); }
        double v = l.octaves <= 1 ? N.noise2(sx, sz) : N.fbm2(sx, sz, l.octaves, 2, l.gain);
        if (l.shape == 1) v = 1 - 2 * std::fabs(v); else if (l.shape == 2) v = 2 * std::fabs(v) - 1;
        if (l.mode == 0 && l.terraceSteps <= 0 && l.erode <= 0 && l.patchRatio >= 1) { h += l.height * v; break; }   // (the plain case, as the old cards had it)
        double u = std::clamp(0.5 * (v + 1), 0.0, 1.0);
        if (l.erode > 0) u = u * (1 - 0.5 * l.erode * u);
        if (l.terraceSteps > 0) {
          const double t = u * l.terraceSteps, f = std::floor(t), r = t - f;
          const double s = l.terraceSharp, k = std::clamp((r - (1 - s)) / s, 0.0, 1.0);
          u = (f + k * k * (3 - 2 * k) * (1 - 0.15 * (1 - s)) + 0.15 * (1 - s) * r) / l.terraceSteps;
        }
        double c = l.mode == 0 ? l.height * (2 * u - 1) : l.mode == 1 ? l.height * u : -l.height * u;
        if (l.patchRatio < 1) {
          const double pn = l.mask->noise2(x / l.patchSize + 3.1, z / l.patchSize - 7.7);
          const double thr = 0.75 - 1.5 * l.patchRatio;
          const double t = std::clamp((pn - (thr - 0.15)) / 0.3, 0.0, 1.0);
          c *= t * t * (3 - 2 * t);
        }
        h += c;
        break;
      }
      case Layer::CANYONS: {
        const SimplexNoise& N = l.legacyCanyon ? n3 : *l.own;
        const double r = std::fabs(N.fbm2(x / l.kScale + 31.7, z / l.kScale - 12.2, 3));
        if (r < l.kWidth) { const double t = 1 - r / l.kWidth; h -= l.kDepth * t * t * (3 - 2 * t); }   // (a smooth-walled cut, deepest down its middle)
        break;
      }
      case Layer::CRATERS: {
        const int gx = (int)std::floor((double)x / l.cCell), gz = (int)std::floor((double)z / l.cCell);
        for (int cz = gz - 1; cz <= gz + 1; cz++) for (int cx = gx - 1; cx <= gx + 1; cx++) for (int k = 0; k < l.cCount; k++) {
          const u32 hsh = hash32(seed, cx, cz, 7919 + k + l.cSalt);
          if ((hsh & 255) < 70) continue;   // (not every cell has its craters)
          const double ox = cx * l.cCell + ((hsh >> 8) & 1023) / 1023.0 * l.cCell, oz = cz * l.cCell + ((hsh >> 18) & 1023) / 1023.0 * l.cCell;
          const double r = l.cRMin + (hashFloat(seed, cx, cz, 41 + k + l.cSalt)) * (l.cRMax - l.cRMin);
          const double d = std::hypot(x + 0.5 - ox, z + 0.5 - oz) / r;
          if (d < 1) { h -= l.cDepth * r * (1 - d * d); into = std::max(into, 1 - d); }
          else if (d < 1.5) h += l.cRim * r * (1 - (d - 1) / 0.5) * (1 - (d - 1) / 0.5);
        }
        break;
      }
      case Layer::RISE: {   // (dry land where the ship sets you down: a rounded rise, its rim ragged)
        const double d = std::hypot(x + 0.5, z + 0.5) / (l.riseR * (0.85 + 0.15 * l.own->noise2(x / 23.0, z / 23.0)));
        if (d < 1) {
          const double t = std::clamp((d - 0.55) / 0.45, 0.0, 1.0), k = t * t * (3 - 2 * t);
          const double top = l.riseTop + 2.5 * l.own->noise2(x / 9.0 + 4.4, z / 9.0 - 1.7) * (1 - k);
          h = std::max(h, top * (1 - k) + h * k);
        }
        break;
      }
      default: break;
    }
  }
  if (inCrater) *inCrater = into;
  return h;
}

double TerrainLayers::height(int x, int z, double* inCrater) const { return std::clamp(height2D(x, z, inCrater), 12.0, 240.0); }

double TerrainLayers::groundAt(double x, double z) const { return std::clamp(height2D((int)std::floor(x), (int)std::floor(z), nullptr), 12.0, 240.0); }

bool TerrainLayers::spans(int x, int z, int g, ColumnSpans& out) const {
  out.clear();
  if (!any3D) return false;
  for (const auto& lp : layers) {
    const Layer& l = *lp;
    if (l.type != Layer::SHAPES && l.type != Layer::ARCHES && l.type != Layer::BLOBS) continue;
    const int gx = (int)std::floor((double)x / l.cell), gz = (int)std::floor((double)z / l.cell);
    for (int cz = gz - l.reach; cz <= gz + l.reach; cz++) for (int cx = gx - l.reach; cx <= gx + l.reach; cx++) {
      const u64 h0 = seeds::at(l.seed64, cx, 0, cz, 0x5A1);
      if (seeds::unit(h0) >= l.chance) continue;
      auto u = [&](u32 k) { return seeds::atF(l.seed64, cx, (i32)k, cz, 0x5A2); };
      const double px = (cx + 0.15 + 0.7 * u(1)) * l.cell, pz = (cz + 0.15 + 0.7 * u(2)) * l.cell;
      const double a = l.aLo + (l.aHi - l.aLo) * u(3), b = l.bLo + (l.bHi - l.bLo) * u(4), sink = l.sLo + (l.sHi - l.sLo) * u(5), yaw = u(6) * 6.283185307;
      const double dx = x + 0.5 - px, dz = z + 0.5 - pz;
      const double lx = dx * std::cos(yaw) + dz * std::sin(yaw), lz = -dx * std::sin(yaw) + dz * std::cos(yaw);
      // a quick miss: past the shape's whole reach
      const double far = (l.type == Layer::ARCHES ? a + b : a * (1 + l.rough) * 1.6) + 1;
      if (std::fabs(dx) > far || std::fabs(dz) > far) continue;
      // the ground under its middle (cached: the chunk's other columns ask for the same)
      double gc;
      {
        const u32 key = (u32)(build_ * 2654435761u) ^ (u32)(l.index * 40503) ^ (u32)(cx * 73856093) ^ (u32)(cz * 19349663);
        CentreCache::E& e = g_centres.slot[key & 2047];
        if (e.ok && e.owner == build_ && e.layer == l.index && e.cx == cx && e.cz == cz) gc = e.v;
        else { gc = groundAt(px, pz); e = {build_, l.index, cx, cz, gc, true}; }
      }
      if (l.type == Layer::ARCHES) {
        // a tube bent over the ground: its line a half circle of radius a across its axis (lx), b thick
        if (std::fabs(lz) >= b) continue;
        const double t = std::sqrt(b * b - lz * lz), outer = a + t, inner = a - t, uu = std::fabs(lx);
        if (uu >= outer) continue;
        const double base = gc + sink, top = base + std::sqrt(outer * outer - uu * uu);
        if (top <= g) continue;   // (buried in a hill)
        if (uu < inner) { const double bot = base + std::sqrt(inner * inner - uu * uu); out.add.push_back({(int)std::floor(bot), (int)std::floor(top), bot > g + 1}); }
        else out.add.push_back({g - 2, (int)std::floor(top), false});
        continue;
      }
      // the edge's distance this way: round, or ragged, or a star-shaped lump
      const double th = std::atan2(lz, lx);
      double edge = 1;
      if (l.rough > 0) edge += l.rough * l.own->noise2(std::cos(th) * 1.7 + cx * 3.1, std::sin(th) * 1.7 + cz * 3.1);
      if (l.type == Layer::SHAPES && l.form == 4) {
        const double q = l.m * th / 4, f = std::pow(std::pow(std::fabs(std::cos(q)), 2.0) + std::pow(std::fabs(std::sin(q)), 2.0), -1.0 / 1.4);
        edge *= std::clamp(f, 0.3, 1.6) / 1.2;
      }
      const double rho = (l.type == Layer::SHAPES && l.form == 3) ? std::max(std::fabs(lx), std::fabs(lz)) / (a * std::max(0.3, edge)) : std::hypot(lx, lz) / (a * std::max(0.3, edge));
      if (rho >= 1) continue;
      const double cy = gc + sink;
      double y0, y1;
      if (l.type == Layer::BLOBS) { y1 = cy + b * std::sqrt(1 - rho * rho); y0 = cy - 1.4 * b * std::pow(1 - rho, 0.75); }   // (domed on top, tapering beneath)
      else switch (l.form) {
        case 0: { const double half = b * std::sqrt(1 - rho * rho); y0 = cy - half; y1 = cy + half; break; }
        case 1: case 4: y0 = std::min<double>(g, cy) - 2; y1 = cy + b * std::sqrt(1 - rho * rho); break;
        case 2: y0 = std::min<double>(g, cy) - 2; y1 = cy + b * (1 - rho); break;
        default: y0 = std::min<double>(g, cy) - 2; y1 = cy + b; break;
      }
      if (y1 < y0 + 0.5) continue;
      LandSpan s{(int)std::floor(y0), (int)std::floor(y1), y0 > g + 1};
      (l.subtract ? out.cut : out.add).push_back(s);
    }
  }
  return !out.add.empty() || !out.cut.empty();
}

}  // namespace dq
