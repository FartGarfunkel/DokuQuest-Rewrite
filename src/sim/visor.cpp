// sim/visor.cpp — see visor.h
#include "sim/visor.h"
#include "sim/suit.h"
#include "sim/air_lines.h"
#include "sim/jetpack.h"
#include "sim/player.h"
#include "sim/level.h"
#include <algorithm>
#include <cmath>

namespace dq {

O2Band o2Band(float frac, bool onLine) {
  if (onLine) return O2_GOOD;   // (on a line it's filling: never low)
  return frac < O2_LOW ? O2_RED : frac < O2_CAUTION ? O2_AMBER : O2_GOOD;
}

O2Bar o2Bar(int airPct, u8 airFlags, double now) {
  O2Bar b;
  const float f = std::clamp(airPct, 0, 100) / 100.f;
  b.cells = std::clamp((int)std::ceil(f * O2_CELLS - 1e-3f), 0, O2_CELLS);
  b.band = (airFlags & (AIR_HELD | AIR_CHOKE)) ? O2_RED : o2Band(f, airFlags & AIR_LINE);
  if (airFlags & (AIR_HELD | AIR_CHOKE)) b.cells = 0;
  b.lit = b.band != O2_RED || std::fmod(now, (double)O2_BLINK) < O2_BLINK * 0.5;
  return b;
}

VisorReadout visorReadout(Level* lv, const Player& p, double now) {
  VisorReadout r;
  const SuitStats S = suitOf(p);
  if (S.airMax <= 0) return r;
  r.on = true;
  r.airSecs = p.suitTank < 0 ? S.airMax : p.suitTank;
  r.air = std::clamp(r.airSecs / S.airMax, 0.f, 1.f);
  r.reserve = S.reserveMax > 0 ? (p.suitReserve < 0 ? S.reserveMax : p.suitReserve) : 0;
  r.line = p.airFlags & AIR_LINE;
  r.band = o2Band(r.air, r.line);
  r.lit = r.band != O2_RED || std::fmod(now, (double)O2_BLINK) < O2_BLINK * 0.5;
  r.sealed = p.visorDown;
  if (lv) {
    const PlaceAir a = placeAir(*lv, p);
    r.place = a == PlaceAir::Breathable ? "BREATHABLE" : a == PlaceAir::Thin ? "THIN" : a == PlaceAir::Poison ? "TOXIC" : "NONE";
    if (r.line) { const Tether T = tetherOf(*lv, p); r.lineName = !T.on() ? "" : T.kind == AirKind::Ship ? "SHIP" : T.kind == AirKind::Oxygenator ? "OXYGENATOR" : "POST"; }
  }
  if (const PackStats pk = packStats(p); pk.worn() && pk.tank > 0) {
    r.pack = true; r.packFrac = std::clamp(p.packFuel / pk.tank, 0.f, 1.f);
    r.packLow = p.packFuel < jetModel().minLight; r.packFiring = p.packFiring; r.adrift = p.adrift;
  }
  if (p.airFlags & (AIR_HELD | AIR_CHOKE)) r.warn = "NO AIR";
  else if (r.band == O2_RED) r.warn = "AIR LOW";
  else if (r.place == "TOXIC" && !r.sealed) r.warn = "TOXIC AIR";
  r.warnGlow = 0.8f + 0.2f * (float)std::cos(now / O2_WARN_PULSE * 6.2831853);
  return r;
}

} // namespace dq
