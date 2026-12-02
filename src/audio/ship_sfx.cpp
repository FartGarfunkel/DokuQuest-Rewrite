// audio/ship_sfx.cpp — the ship's sounds, made on the fly like every other sound in the game: the original's live
// synthesis ops (audio/dsp.cpp "tone", "nh" noise hits, "voice", "swell") and the held ones made for the machines ("pad"
// a held tone with partials, "air" held noise, "crackle", "creak", "clank"). Each is built to the character of the
// reference games' ship sounds we measured (docs/research/SHIP_SOUNDS.md: what each answers, and how ours compare):
//   the drive: a cold start (a starter's whine and the hum swelling up under it), stalling, the cruise's surge, arriving
//     (the spool-down's fluttering rumble), the jump coil charging (a rising whine over a deep pulse and countdown pips),
//     the jump (a boom and a long tearing whoosh) and coming out of it; thrusters puffing; the hull creaking;
//   landing gear, ramp and lift (hydraulic whines and a locking clank), touchdown, lift-off, venting;
//   doors (a pneumatic slide and hiss), airlocks (the seal breaking), the floor hatch, the doorway's air curtain;
//   the teleporter (its charge fluttering up, a beam out and in, letting go);
//   power up (the contactor's clank, the generator spinning up, the lights' starters ticking, a boot chime) and down;
//   the breaker, a repair done, fuel poured, the fabricator printing; the computers' chatter and the screens' blips;
//   the warnings: a caution chime, a warning pulse, a critical klaxon, the all-clear, sparks, a fuel leak's hiss,
//     shields and hull hits (no system makes them yet), the tractor beam, proximity pings, and the ship's own voice:
//     short monotone formant phrases that mouth a warning's vowels (no words are spoken).
// Each is brought to its own level ("peak", audio/sfxlib.cpp); the warnings are marked "alert": the mixer ducks the rest
// under them (audio/audio.cpp). The ship's hum and engines are live (audio/ship_bed.cpp), not here.
#include "audio/sfxlib.h"
#include "audio/ship_sfx.h"
#include <array>
#include <cmath>
#include <cstring>
#include <initializer_list>

namespace dq::snd {

namespace {

using Pts = std::initializer_list<std::pair<double, double>>;
json pts(Pts p, double k = 1) { json a = json::array(); for (auto& q : p) a.push_back(json::array({q.first, q.second * k})); return a; }
json tone(double t, double f, double dur, const char* type, double gain, double slide = 0) { return json::array({"tone", t, f, dur, type, gain, slide}); }
json nh(double t, double dur, double f, double q, double gain, const char* type) { return json::array({"nh", t, dur, f, q, gain, type}); }
json op(const char* kind, json o) { return json::array({kind, std::move(o)}); }
// a held tone: its pitch curve, partials, wave, level, rise and fall
json pad(double t, double dur, json f, double gain, double att, double rel, json extra = json::object()) {
  json o = {{"delay", t}, {"dur", dur}, {"f", std::move(f)}, {"gain", gain}, {"att", att}, {"rel", rel}};
  for (auto& [k, v] : extra.items()) o[k] = v;
  return op("pad", std::move(o));
}
// held noise through a moving filter
json air(double t, double dur, const char* type, json fr, double q, double gain, double att, double rel, json extra = json::object()) {
  json o = {{"delay", t}, {"dur", dur}, {"type", type}, {"fr", std::move(fr)}, {"q", q}, {"gain", gain}, {"att", att}, {"rel", rel}};
  for (auto& [k, v] : extra.items()) o[k] = v;
  return op("air", std::move(o));
}
json crackle(double t, double dur, double rate, double f, double q, double gain) { return op("crackle", {{"delay", t}, {"dur", dur}, {"rate", rate}, {"f", f}, {"q", q}, {"gain", gain}}); }
json creak(double t, double dur, double f, double gain) { return op("creak", {{"delay", t}, {"dur", dur}, {"f", f}, {"gain", gain}}); }
json clank(double t, double dur, json modes, double gain, double knock = 90, double weight = 1.2, double click = 2500) {
  return op("clank", {{"delay", t}, {"dur", dur}, {"modes", std::move(modes)}, {"gain", gain}, {"knock", knock}, {"weight", weight}, {"click", click}});
}
json modes(std::initializer_list<std::array<double, 3>> m, double k = 1) { json a = json::array(); for (auto& x : m) a.push_back(json::array({x[0] * k, x[1], x[2]})); return a; }
// a bell's strike: its note and the bell's own overtones, ringing away
void bell(json& t, double at, double f, double dur, double gain) {
  t.push_back(tone(at, f, dur, "sine", gain)); t.push_back(tone(at, f * 2.76, dur * 0.45, "sine", gain * 0.18)); t.push_back(tone(at, f * 5.4, dur * 0.2, "sine", gain * 0.06));
}

// The ship's voice: a phrase mouthed in vowels — each syllable a formant voice ("voice", audio/dsp.cpp) on one held pitch,
// a buzz through the syllable's vowel shapes ("ao" glides from a to o), a little gravel (a fast tremble) as a speaker
// gives it, the last syllable falling. The phrase's rhythm is the warning's words'; no word is said.
json phrase(std::initializer_list<const char*> syl, double pitch, double gain, double at = 0) {
  json t = json::array();
  double x = at; size_t i = 0, n = syl.size();
  for (const char* s : syl) {
    const double len = 0.11 + 0.035 * std::strlen(s);
    const bool last = ++i == n;
    const double f0 = pitch * (i == 1 ? 1.04 : 1.0), f1 = last ? pitch * 0.86 : pitch;
    t.push_back(op("voice", {{"f", json::array({json::array({0, f0}), json::array({1, f1})})}, {"dur", len}, {"v", s}, {"k", 1.18}, {"gain", gain},
                             {"wave", "square"}, {"noise", 0.04}, {"lp", 3400}, {"att", 0.012}, {"hold", 0.72}, {"delay", x}, {"am", json::array({88, 0.45})}}));
    x += len + 0.035;
  }
  return t;
}

}  // namespace

const std::vector<std::string>& shipSoundNames() {
  static const std::vector<std::string> N = {
    // the drive
    "ship_engine_start", "ship_engine_stall", "ship_cruise_start", "ship_arrive", "ship_jump_charge", "ship_jump", "ship_jump_out",
    "ship_thruster_puff", "ship_hull_creak",
    // landing (the ship-parts kit's gear, ramp and lift)
    "ship_gear_down", "ship_gear_up", "ship_touchdown", "ship_liftoff", "ship_ramp_down", "ship_ramp_up", "ship_lift_up", "ship_lift_down", "ship_vent",
    // doors
    "ship_door_open", "ship_door_close", "ship_airlock_open", "ship_airlock_close", "ship_hatch_open", "ship_hatch_close", "ship_air_curtain",
    // the teleporter
    "ship_beam_charge", "ship_beam_out", "ship_beam_in", "ship_beam_cancel",
    // inside: power, machines, the computers
    "ship_power_up", "ship_power_down", "ship_breaker", "ship_valve", "ship_repair_done", "ship_fuel_pour", "ship_fabricator", "ship_computer_chatter",
    "ship_ui_blip", "ship_ui_select", "ship_ui_confirm", "ship_ui_deny", "ship_ui_open", "ship_ui_close", "ship_ui_switch", "ship_ui_type", "ship_no_fuel",
    // warnings
    "ship_caution", "ship_warning", "ship_klaxon", "ship_all_clear", "ship_sparks", "ship_leak_hiss", "ship_shield_hit", "ship_shield_down", "ship_hull_hit",
    "ship_tractor", "ship_proximity",
    "ship_voice_power", "ship_voice_drive", "ship_voice_leak", "ship_voice_fuel", "ship_voice_breach", "ship_voice_air", "ship_voice_range",
    "ship_voice_emergency", "ship_voice_clear", "ship_voice_shields", "ship_voice_hull",
    // the suit's own (its tank, its visor)
    "suit_chime", "suit_empty", "visor_close", "visor_open",
    // the air line (sim/air_lines.h)
    "tether_clip", "tether_unclip", "tether_snap",
    // the places off world
    "station_announce", "space_radio", "world_vent", "world_creak", "world_gust", "world_ice",
  };
  return N;
}

void addShipSounds(json& table) {
  if (!table.is_object() || table.contains("ship_engine_start")) return;
  const double P3[3] = {1.0, 0.96, 1.04};
  auto add = [&](const char* name, json takes, double peak, double gap, bool alert = false) {
    json e = {{"live", std::move(takes)}, {"gap", gap}, {"peak", peak}};
    if (alert) e["alert"] = 1;
    table[name] = std::move(e);
  };
  auto one = [](json ops) { return json::array({std::move(ops)}); };

  // ---- the drive ------------------------------------------------------------------------------------------------
  { // a cold start: the contactor, a starter's whine climbing, two ignition thumps, the drive's hum swelling up under it
    // with the rough 20 Hz grain of a big engine, the roar opening out (3.2 s)
    json t = json::array();
    t.push_back(clank(0, 0.35, modes({{220, 0.1, 1}, {560, 0.06, 0.5}, {1400, 0.03, 0.2}}), 0.25, 80, 1.2));
    t.push_back(pad(0.1, 3.1, pts({{0, 160}, {0.7, 820}, {1, 900}}), 0.10, 0.5, 0.8, {{"wave", "triangle"}, {"harm", json::array({json::array({1, 1}), json::array({2, 0.3})})}, {"lp", 3000}}));
    t.push_back(pad(0, 3.2, pts({{0, 40}, {0.5, 62}, {1, 68}}), 0.5, 1.6, 0.6, {{"harm", json::array({json::array({1, 1}), json::array({2, 0.6}), json::array({3, 0.3})})}, {"am", json::array({20, 0.35})}}));
    t.push_back(air(0.2, 3.0, "lowpass", pts({{0, 120}, {1, 420}}), 0, 0.35, 1.8, 0.6, {{"brown", true}}));
    t.push_back(nh(0.35, 0.3, 110, 1, 0.5, "lowpass")); t.push_back(nh(0.9, 0.35, 90, 1, 0.6, "lowpass"));
    add("ship_engine_start", one(t), 0.75, 1.5);
  }
  { // the drive stalls: its whine falls away, it coughs twice, a last clunk (1.8 s)
    json t = json::array();
    t.push_back(pad(0, 1.6, pts({{0, 700}, {0.6, 220}, {1, 90}}), 0.12, 0.01, 0.9, {{"wave", "triangle"}, {"lp", 2500}}));
    t.push_back(pad(0, 1.7, pts({{0, 68}, {1, 34}}), 0.45, 0.01, 1.2, {{"harm", json::array({json::array({1, 1}), json::array({2, 0.5})})}, {"am", json::array({14, 0.5})}}));
    t.push_back(nh(0.3, 0.2, 140, 1, 0.5, "lowpass")); t.push_back(nh(0.55, 0.25, 110, 1, 0.45, "lowpass"));
    t.push_back(clank(1.35, 0.4, modes({{150, 0.15, 1}, {390, 0.08, 0.5}}), 0.25, 70, 1.4));
    add("ship_engine_stall", one(t), 0.7, 1.0);
  }
  { // under way: the drive surges, the roar opens out, a whoosh past the hull (2.2 s)
    json t = json::array();
    t.push_back(air(0, 2.2, "lowpass", pts({{0, 150}, {0.5, 520}, {1, 300}}), 0, 0.5, 0.5, 1.2, {{"brown", true}}));
    t.push_back(pad(0, 2.2, pts({{0, 60}, {0.4, 84}, {1, 82}}), 0.4, 0.4, 1.0, {{"harm", json::array({json::array({1, 1}), json::array({2, 0.5}), json::array({3, 0.25})})}, {"am", json::array({20, 0.4})}}));
    t.push_back(air(0.15, 1.8, "bandpass", pts({{0, 400}, {0.4, 2000}, {1, 700}}), 0.8, 0.22, 0.4, 1.0));
    add("ship_cruise_start", one(t), 0.7, 1.5);
  }
  { // arriving: the drive spools down, its rumble fluttering at 14 Hz as it dies, and a soft two-note "arrived"
    json t = json::array();
    t.push_back(pad(0, 1.8, pts({{0, 620}, {1, 110}}), 0.10, 0.05, 1.0, {{"wave", "triangle"}, {"lp", 2400}}));
    t.push_back(air(0, 1.9, "lowpass", pts({{0, 300}, {1, 120}}), 0, 0.5, 0.2, 1.4, {{"brown", true}, {"am", json::array({14, 0.6})}}));
    t.push_back(pad(0, 1.9, pts({{0, 82}, {1, 41}}), 0.35, 0.1, 1.4, {{"harm", json::array({json::array({1, 1}), json::array({2, 0.7}), json::array({3.4, 0.3})})}}));
    bell(t, 1.35, 880, 0.9, 0.05); bell(t, 1.55, 1320, 0.9, 0.04);
    add("ship_arrive", one(t), 0.6, 1.5);
  }
  { // the jump coil charging: a whine climbing over a deep pulse, a countdown of rising pips, a shimmer gathering (3 s)
    json t = json::array();
    t.push_back(pad(0, 3.0, pts({{0, 200}, {1, 900}}), 0.07, 0.3, 0.15, {{"wave", "sawtooth"}, {"lp", 2500}}));
    t.push_back(pad(0, 3.0, pts({{0, 45}, {1, 60}}), 0.5, 2.4, 0.2, {{"harm", json::array({json::array({1, 1}), json::array({2, 0.4})})}, {"am", json::array({20, 0.5})}}));
    const double pip[4] = {0.5, 1.2, 1.9, 2.5};
    for (int k = 0; k < 4; k++) t.push_back(pad(pip[k], 0.09, pts({{0, 1200 * std::pow(1.0595, 2 * k)}, {1, 1200 * std::pow(1.0595, 2 * k)}}), 0.12, 0.004, 0.03));
    t.push_back(air(0.4, 2.6, "highpass", pts({{0, 3000}, {1, 9000}}), 0.7, 0.05, 2.2, 0.15));
    add("ship_jump_charge", one(t), 0.75, 2.0);
  }
  { // the jump: a boom under everything, a long whoosh tearing up and away, the space round the ship crackling (3.6 s)
    json t = json::array();
    t.push_back(nh(0, 1.6, 90, 0.8, 1.2, "lowpass")); t.push_back(tone(0, 62, 2.6, "sine", 1.2, 28));
    t.push_back(pad(0.2, 3.2, pts({{0, 47}, {1, 40}}), 0.5, 0.3, 1.8, {{"am", json::array({20, 0.5})}}));   // (the jump's rough deep body, as the references')
    t.push_back(air(0, 3.4, "bandpass", pts({{0, 300}, {0.35, 4000}, {1, 600}}), 0.8, 0.2, 0.4, 2.0));
    t.push_back(crackle(0.1, 1.2, 120, 6000, 1, 0.15));
    t.push_back(pad(0, 0.8, pts({{0, 900}, {1, 2400}}), 0.06, 0.05, 0.6, {{"wave", "sawtooth"}, {"lp", 5000}}));
    add("ship_jump", one(t), 0.9, 2.0);
  }
  { // out of the jump: the whoosh drawn back in, the whine falling, a boom as the ship drops out (2.6 s)
    json t = json::array();
    t.push_back(air(0, 1.8, "bandpass", pts({{0, 5000}, {0.7, 300}, {1, 250}}), 0.8, 0.45, 0.2, 1.0));
    t.push_back(pad(0, 1.8, pts({{0, 1800}, {1, 160}}), 0.07, 0.05, 0.6, {{"wave", "sawtooth"}, {"lp", 4000}}));
    t.push_back(nh(1.6, 1.0, 80, 0.8, 0.8, "lowpass")); t.push_back(tone(1.6, 55, 1.0, "sine", 0.5, 30));
    add("ship_jump_out", one(t), 0.85, 2.0);
  }
  { // a thruster's puff: a short breath of gas through a nozzle and its knock in the frame (three takes)
    json T = json::array();
    for (double p : P3) T.push_back(json::array({air(0, 0.45, "bandpass", pts({{0, 900}, {1, 500}}, p), 0.7, 0.4, 0.01, 0.35), nh(0, 0.2, 140 * p, 1, 0.3, "lowpass")}));
    add("ship_thruster_puff", T, 0.35, 0.3);
  }
  { // the hull working: plates creaking against each other, low and slow (three takes)
    json T = json::array();
    for (double p : P3) T.push_back(json::array({creak(0, 1.2, 180 * p, 0.3), creak(0.3, 0.6, 420 * p, 0.15)}));
    add("ship_hull_creak", T, 0.25, 2.0);
  }

  // ---- landing gear, ramp, lift (the ship-parts kit's moving parts) --------------------------------------------------
  auto hydraulic = [&](double f0, double f1, double dur, double lock, json& t, double lockW) {
    t.push_back(pad(0, dur, pts({{0, f0}, {1, f1}}), 0.12, 0.15, 0.3, {{"wave", "sawtooth"}, {"lp", 1800}, {"harm", json::array({json::array({1, 1}), json::array({2, 0.4}), json::array({3, 0.2})})}, {"am", json::array({9, 0.2})}}));
    t.push_back(air(0, dur + 0.1, "highpass", pts({{0, 4000}, {1, 3500}}), 0.7, 0.06, 0.1, 0.3));
    t.push_back(clank(lock, 0.5, modes({{150, 0.18, 1}, {340, 0.12, 0.6}, {900, 0.06, 0.3}}), 0.3, 70, lockW));
  };
  { json t = json::array(); hydraulic(320, 520, 1.7, 1.75, t, 1.6); add("ship_gear_down", one(t), 0.6, 1.0); }
  { json t = json::array(); hydraulic(520, 320, 1.7, 1.75, t, 1.0); add("ship_gear_up", one(t), 0.55, 1.0); }
  { // touchdown: the weight coming down on the gear, a deep thump, the struts' ring, the vents sighing as it settles
    json t = json::array();
    t.push_back(tone(0, 55, 0.9, "sine", 0.7, 32)); t.push_back(nh(0, 0.5, 120, 0.8, 0.8, "lowpass"));
    t.push_back(clank(0, 0.8, modes({{110, 0.3, 1}, {260, 0.2, 0.6}, {700, 0.1, 0.3}}), 0.3, 60, 1.6));
    t.push_back(air(0.4, 1.1, "highpass", pts({{0, 3000}, {1, 2200}}), 0.7, 0.12, 0.05, 0.8));
    add("ship_touchdown", one(t), 0.85, 1.0);
  }
  { // lift-off: the roar building over seconds, the hull's rumble pulsing, the gear coming up as it climbs (4 s)
    json t = json::array();
    t.push_back(air(0, 4.0, "lowpass", pts({{0, 120}, {1, 700}}), 0, 0.6, 2.5, 0.8, {{"brown", true}}));
    t.push_back(pad(0, 4.0, pts({{0, 50}, {1, 90}}), 0.4, 2.0, 0.8, {{"harm", json::array({json::array({1, 1}), json::array({2, 0.5})})}, {"am", json::array({16, 0.5})}}));
    t.push_back(air(0.5, 3.4, "bandpass", pts({{0, 500}, {1, 1500}}), 0.6, 0.2, 2.0, 0.6));
    t.push_back(clank(2.8, 0.4, modes({{160, 0.12, 1}, {380, 0.08, 0.5}}), 0.15, 70, 1.0));
    add("ship_liftoff", one(t), 0.85, 2.0);
  }
  { json t = json::array(); hydraulic(180, 240, 2.0, 2.05, t, 1.5); add("ship_ramp_down", one(t), 0.6, 1.0); }
  { json t = json::array(); hydraulic(200, 280, 2.0, 2.05, t, 1.5); t.push_back(air(2.1, 0.3, "highpass", pts({{0, 5000}, {1, 3000}}), 0.7, 0.1, 0.01, 0.25)); add("ship_ramp_up", one(t), 0.6, 1.0); }
  auto lift = [&](double w0, double w1, json& t) {
    t.push_back(clank(0, 0.3, modes({{200, 0.08, 1}, {600, 0.05, 0.4}}), 0.15, 80, 1.0));
    t.push_back(pad(0.1, 1.7, pts({{0, 110}, {1, 110}}), 0.25, 0.2, 0.25, {{"harm", json::array({json::array({1, 1}), json::array({2, 0.5}), json::array({3, 0.3})})}, {"am", json::array({6, 0.2})}}));
    t.push_back(pad(0.1, 1.7, pts({{0, w0}, {1, w1}}), 0.05, 0.3, 0.3, {{"wave", "triangle"}}));
    t.push_back(clank(1.8, 0.4, modes({{140, 0.15, 1}, {420, 0.08, 0.5}}), 0.25, 70, 1.3));
  };
  { json t = json::array(); lift(700, 900, t); add("ship_lift_up", one(t), 0.55, 1.0); }
  { json t = json::array(); lift(900, 700, t); add("ship_lift_down", one(t), 0.55, 1.0); }
  add("ship_vent", one(json::array({air(0, 1.2, "highpass", pts({{0, 2500}, {1, 1800}}), 0.7, 0.3, 0.02, 0.9)})), 0.4, 0.5);

  // ---- doors --------------------------------------------------------------------------------------------------------
  { // a ship's door: a pneumatic hiss, the leaf sliding, its stop (open) or its seal (shut); two takes
    json O = json::array(), C = json::array();
    for (double p : {1.0, 0.95}) {
      O.push_back(json::array({air(0, 0.45, "highpass", pts({{0, 5000}, {1, 3000}}, p), 0.7, 0.25, 0.01, 0.35),
                               pad(0, 0.4, pts({{0, 190}, {1, 150}}, p), 0.12, 0.03, 0.15, {{"wave", "sawtooth"}, {"lp", 700}}),
                               clank(0.4, 0.2, modes({{182, 0.06, 1}, {773, 0.04, 0.4}}, p), 0.15, 120, 0.6, 3000)}));
      C.push_back(json::array({air(0, 0.35, "highpass", pts({{0, 4500}, {1, 3500}}, p), 0.7, 0.2, 0.01, 0.25),
                               pad(0, 0.42, pts({{0, 150}, {1, 200}}, p), 0.12, 0.03, 0.1, {{"wave", "sawtooth"}, {"lp", 700}}),
                               clank(0.42, 0.25, modes({{330, 0.08, 1}, {117, 0.1, 0.8}, {1013, 0.04, 0.3}}, p), 0.22, 100, 1.0, 3500)}));
    }
    add("ship_door_open", O, 0.45, 0.2); add("ship_door_close", C, 0.5, 0.2);
  }
  { // an airlock: the seal breaking (the air rushing to even), the heavy leaf, its indicator chirp; shut: the leaf, a
    // deep clank home and the seal biting
    json t = json::array();
    t.push_back(tone(0, 1440, 0.08, "square", 0.04));
    t.push_back(air(0, 0.55, "bandpass", pts({{0, 1400}, {1, 900}}), 2, 0.3, 0.005, 0.5));
    t.push_back(clank(0, 0.3, modes({{300, 0.12, 1}, {1440, 0.06, 0.5}}), 0.25, 110, 0.8));
    t.push_back(pad(0.1, 0.7, pts({{0, 120}, {1, 100}}), 0.18, 0.05, 0.2, {{"wave", "sawtooth"}, {"lp", 500}}));
    add("ship_airlock_open", one(t), 0.55, 0.3);
    json c = json::array();
    c.push_back(pad(0, 0.55, pts({{0, 100}, {1, 125}}), 0.18, 0.05, 0.1, {{"wave", "sawtooth"}, {"lp", 500}}));
    c.push_back(clank(0.55, 0.45, modes({{263, 0.14, 1}, {123, 0.18, 0.8}, {463, 0.06, 0.3}}), 0.35, 47, 2.0));
    c.push_back(air(0.6, 0.4, "highpass", pts({{0, 3000}, {1, 2000}}), 0.7, 0.1, 0.01, 0.3));
    add("ship_airlock_close", one(c), 0.6, 0.3);
  }
  add("ship_hatch_open", one(json::array({clank(0, 0.3, modes({{240, 0.08, 1}, {650, 0.05, 0.5}}), 0.2, 110, 0.6), air(0, 0.25, "highpass", pts({{0, 4500}, {1, 3500}}), 0.7, 0.12, 0.01, 0.2)})), 0.4, 0.2);
  add("ship_hatch_close", one(json::array({clank(0, 0.35, modes({{200, 0.1, 1}, {560, 0.06, 0.5}}), 0.3, 90, 1.0)})), 0.45, 0.2);
  add("ship_air_curtain", one(json::array({air(0, 0.8, "bandpass", pts({{0, 1500}, {0.5, 3000}, {1, 1800}}), 0.8, 0.2, 0.15, 0.5)})), 0.2, 0.6);

  // ---- the teleporter -----------------------------------------------------------------------------------------------
  { // charging: a tone climbing with a 14 Hz flutter over the pad's deep hum, sparkles, a shimmer gathering (3.1 s)
    json t = json::array();
    t.push_back(pad(0, 3.0, pts({{0, 180}, {1, 460}}), 0.25, 0.6, 0.3, {{"harm", json::array({json::array({1, 1}), json::array({2, 0.5}), json::array({3, 0.25})})}, {"am", json::array({14, 0.6})}}));
    t.push_back(pad(0, 3.0, pts({{0, 64}, {1, 64}}), 0.3, 1.0, 0.3, {{"harm", json::array({json::array({1, 1}), json::array({5.1, 0.2})})}, {"am", json::array({16.7, 0.4})}}));
    t.push_back(air(0.3, 2.8, "highpass", pts({{0, 4000}, {1, 9000}}), 0.7, 0.05, 2.5, 0.3));
    for (int k = 0; k < 4; k++) t.push_back(tone(0.5 + 0.6 * k, 2000 + 400 * k, 0.15, "sine", 0.04));
    add("ship_beam_charge", one(t), 0.5, 2.0);
  }
  { // beamed out: a low thud, a tone and a band of noise sweeping up and away, a bright zap as you go (1.6 s)
    json t = json::array();
    t.push_back(tone(0, 94, 1.2, "sine", 0.5, 60));
    t.push_back(pad(0, 1.4, pts({{0, 300}, {1, 2400}}), 0.15, 0.3, 0.6, {{"harm", json::array({json::array({1, 1}), json::array({1.5, 0.4})})}}));
    t.push_back(air(0, 1.5, "bandpass", pts({{0, 800}, {1, 6000}}), 1.2, 0.25, 0.4, 0.7));
    t.push_back(nh(0.45, 0.3, 5400, 2, 0.2, "bandpass"));
    add("ship_beam_out", one(t), 0.6, 0.5);
  }
  { // beamed in: a bright zap, a tone rising as you take shape, a low thud underfoot, the sparkle settling (1.5 s)
    json t = json::array();
    t.push_back(nh(0, 0.25, 5400, 2, 0.8, "bandpass")); t.push_back(nh(0, 0.15, 8600, 2, 0.4, "bandpass"));
    t.push_back(pad(0.06, 1.2, pts({{0, 120}, {1, 940}}), 0.2, 0.08, 0.8, {{"wave", "triangle"}}));
    t.push_back(tone(0.1, 123, 0.8, "sine", 0.4, 82));
    t.push_back(air(0, 1.4, "highpass", pts({{0, 6000}, {1, 5000}}), 0.7, 0.08, 0.02, 1.0));
    add("ship_beam_in", one(t), 0.6, 0.5);
  }
  add("ship_beam_cancel", one(json::array({pad(0, 0.6, pts({{0, 460}, {1, 150}}), 0.2, 0.01, 0.4, {{"am", json::array({14, 0.6})}}), tone(0, 300, 0.3, "square", 0.03, 120)})), 0.4, 0.5);

  // ---- power, machines, the computers -------------------------------------------------------------------------------
  { // power up: the contactor clanks in, the generator spins up (its partials 76, 111, 246 Hz with a 20 Hz grain), the
    // lights' starters tick and buzz in turn, the screens wake with a rising three-note chime (4.2 s)
    json t = json::array();
    t.push_back(clank(0, 0.5, modes({{160, 0.15, 1}, {420, 0.1, 0.6}, {1100, 0.05, 0.3}}), 0.35, 80, 1.6));
    t.push_back(pad(0.1, 4.0, pts({{0, 30}, {0.4, 60}, {1, 76}}), 0.45, 1.0, 0.8, {{"harm", json::array({json::array({1, 1}), json::array({1.46, 0.5}), json::array({3.24, 0.3})})}, {"am", json::array({20, 0.3})}}));
    t.push_back(pad(0.2, 3.6, pts({{0, 120}, {1, 720}}), 0.06, 1.2, 0.8, {{"wave", "triangle"}}));
    for (double at : {1.2, 1.5, 1.9, 2.3}) {
      t.push_back(tone(at, 3000, 0.03, "square", 0.04));
      t.push_back(pad(at + 0.02, 0.3, pts({{0, 120}, {1, 120}}), 0.06, 0.02, 0.2, {{"harm", json::array({json::array({1, 1}), json::array({2, 0.6})})}, {"am", json::array({10, 0.8})}}));
    }
    bell(t, 3.0, 660, 0.6, 0.06); bell(t, 3.14, 880, 0.6, 0.06); bell(t, 3.28, 1320, 0.8, 0.06);
    add("ship_power_up", one(t), 0.75, 2.0);
  }
  { // power down: a bang and a spit of sparks, the generator spinning down (234 Hz falling to 40), the lights clicking out
    json t = json::array();
    t.push_back(crackle(0, 0.25, 300, 3000, 1, 0.4)); t.push_back(nh(0, 0.2, 2000, 1, 0.5, "bandpass"));
    t.push_back(clank(0, 0.4, modes({{180, 0.12, 1}, {470, 0.07, 0.5}}), 0.3, 90, 1.4));
    t.push_back(pad(0, 2.2, pts({{0, 234}, {0.3, 110}, {1, 40}}), 0.4, 0.01, 1.5, {{"harm", json::array({json::array({1, 1}), json::array({2, 0.4})})}}));
    for (double at : {0.5, 0.8, 1.1}) t.push_back(tone(at, 2600, 0.03, "square", 0.05));
    add("ship_power_down", one(t), 0.8, 1.0);
  }
  add("ship_breaker", one(json::array({clank(0, 0.4, modes({{140, 0.15, 1}, {360, 0.1, 0.6}, {980, 0.05, 0.4}}), 0.35, 70, 1.5),
                                       clank(0.12, 0.3, modes({{240, 0.08, 1}, {1500, 0.04, 0.3}}), 0.2, 120, 0.6)})), 0.7, 0.2);
  add("ship_valve", one(json::array({clank(0, 0.3, modes({{420, 0.08, 1}, {1150, 0.05, 0.4}}), 0.25, 140, 0.5),
                                     air(0.05, 0.4, "highpass", pts({{0, 4000}, {1, 2500}}), 0.7, 0.12, 0.01, 0.35)})), 0.45, 0.2);
  { // a repair done: the welder spitting, a ratchet, the system humming back up, and a chime: online
    json t = json::array();
    t.push_back(crackle(0, 0.9, 200, 4500, 1, 0.25));
    for (int k = 0; k < 5; k++) t.push_back(tone(0.95 + 0.08 * k, 3500, 0.02, "square", 0.05));
    t.push_back(pad(0.6, 1.8, pts({{0, 60}, {1, 110}}), 0.25, 0.6, 0.6, {{"harm", json::array({json::array({1, 1}), json::array({2, 0.5})})}}));
    bell(t, 1.5, 784, 0.7, 0.06); bell(t, 1.65, 1047, 0.7, 0.06); bell(t, 1.8, 1568, 0.9, 0.05);
    add("ship_repair_done", one(t), 0.65, 1.0);
  }
  { // fuel poured in: the filler valve, the fuel glugging down, the gauge ticking up (two takes)
    json T = json::array();
    for (double p : {1.0, 0.94}) {
      json t = json::array();
      t.push_back(clank(0, 0.25, modes({{380, 0.07, 1}, {900, 0.04, 0.4}}, p), 0.2, 130, 0.5));
      for (int k = 0; k < 4; k++) t.push_back(tone(0.15 + 0.16 * k, (180 + 20 * k) * p, 0.09, "sine", 0.25, (420 + 30 * k) * p));
      t.push_back(nh(0.15, 0.7, 600 * p, 0.7, 0.06, "lowpass"));
      t.push_back(tone(0.9, 1500, 0.05, "sine", 0.06)); t.push_back(tone(1.05, 1800, 0.06, "sine", 0.06));
      T.push_back(t);
    }
    add("ship_fuel_pour", T, 0.45, 0.3);
  }
  { // the fabricator printing: a stepper buzzing through its steps, a servo whirring, the fuser fizzing, a blip: done
    json t = json::array();
    t.push_back(pad(0, 1.9, pts({{0, 180}, {0.2, 180}, {0.21, 260}, {0.4, 260}, {0.41, 220}, {0.6, 220}, {0.61, 300}, {0.8, 300}, {0.81, 240}, {1, 240}}), 0.08, 0.05, 0.1,
                    {{"wave", "square"}, {"lp", 1200}, {"am", json::array({30, 0.5})}}));
    t.push_back(pad(0.1, 1.7, pts({{0, 400}, {0.5, 900}, {1, 600}}), 0.05, 0.1, 0.2, {{"wave", "triangle"}}));
    t.push_back(crackle(0.4, 1.2, 60, 6000, 1.2, 0.1));
    t.push_back(tone(2.0, 1500, 0.12, "sine", 0.12));
    add("ship_fabricator", one(t), 0.4, 1.0);
  }
  { // the computers chattering among themselves: a run of short square blips, each its own pitch (four takes)
    json T = json::array();
    Rng r(0xC0FFEE);
    for (int k = 0; k < 4; k++) {
      json t = json::array();
      const int n = 5 + (int)(r() * 4);
      double at = 0;
      for (int i = 0; i < n; i++) { const double f = 900 + r() * 1500, d = 0.04 + r() * 0.025; t.push_back(pad(at, d, pts({{0, f}, {1, f * (0.97 + r() * 0.06)}}), 0.05, 0.003, 0.01, {{"wave", "square"}, {"lp", 5000}})); at += d + 0.015 + r() * 0.05; }
      T.push_back(t);
    }
    add("ship_computer_chatter", T, 0.15, 1.0);
  }
  // the screens: a touch's blip (2 kHz), a choice's two blips, confirm (two clean beeps, 1 kHz then 1.33 kHz), deny (two
  // buzzy bursts), the screen waking and going dark (a quick sweep), switching pages, a key, and "no fuel" (two buzzes
  // falling)
  add("ship_ui_blip", one(json::array({tone(0, 2040, 0.08, "sine", 0.3)})), 0.3, 0.03);
  add("ship_ui_select", one(json::array({tone(0, 1600, 0.05, "sine", 0.25), tone(0.05, 2400, 0.07, "sine", 0.25)})), 0.3, 0.05);
  add("ship_ui_confirm", one(json::array({pad(0, 0.14, pts({{0, 1000}, {1, 1000}}), 0.3, 0.004, 0.03), pad(0.18, 0.2, pts({{0, 1330}, {1, 1330}}), 0.3, 0.004, 0.05)})), 0.35, 0.1);
  add("ship_ui_deny", one(json::array({pad(0, 0.13, pts({{0, 2900}, {1, 2900}}), 0.2, 0.004, 0.02, {{"wave", "square"}, {"am", json::array({70, 0.9})}, {"lp", 6000}}),
                                       pad(0.18, 0.13, pts({{0, 2700}, {1, 2700}}), 0.2, 0.004, 0.02, {{"wave", "square"}, {"am", json::array({70, 0.9})}, {"lp", 6000}})})), 0.3, 0.1);
  add("ship_ui_open", one(json::array({pad(0, 0.12, pts({{0, 600}, {1, 1800}}), 0.25, 0.005, 0.05), air(0, 0.15, "highpass", pts({{0, 8000}, {1, 8000}}), 0.7, 0.04, 0.005, 0.1), tone(0.1, 2400, 0.1, "sine", 0.1)})), 0.3, 0.1);
  add("ship_ui_close", one(json::array({pad(0, 0.12, pts({{0, 1800}, {1, 600}}), 0.25, 0.005, 0.05), air(0, 0.12, "highpass", pts({{0, 8000}, {1, 8000}}), 0.7, 0.03, 0.005, 0.1)})), 0.28, 0.1);
  add("ship_ui_switch", one(json::array({air(0, 0.12, "bandpass", pts({{0, 1500}, {1, 5000}}), 1, 0.15, 0.01, 0.08), tone(0.08, 1800, 0.08, "sine", 0.15)})), 0.25, 0.08);
  { json T = json::array(); for (double p : P3) T.push_back(json::array({tone(0, 4500 * p, 0.04, "sine", 0.2), nh(0, 0.01, 6000, 1, 0.1, "bandpass")})); add("ship_ui_type", T, 0.2, 0.03); }
  add("ship_no_fuel", one(json::array({pad(0, 0.2, pts({{0, 1750}, {1, 1560}}), 0.2, 0.01, 0.03, {{"wave", "sawtooth"}, {"am", json::array({40, 0.5})}, {"lp", 4000}}),
                                       pad(0.27, 0.22, pts({{0, 1560}, {1, 1380}}), 0.2, 0.01, 0.05, {{"wave", "sawtooth"}, {"am", json::array({40, 0.5})}, {"lp", 4000}})})), 0.35, 0.5);

  // ---- warnings --------------------------------------------------------------------------------------------------------
  { // caution: a soft two-note chime falling, a bell struck twice
    json t = json::array(); bell(t, 0, 880, 1.0, 0.3); bell(t, 0.32, 660, 1.1, 0.3);
    add("ship_caution", one(t), 0.45, 1.0, true);
  }
  { // warning: three fast two-tone chirps, low then high ("bi-bip, bi-bip, bi-bip")
    json t = json::array();
    for (int k = 0; k < 3; k++) {
      t.push_back(pad(k * 0.2, 0.05, pts({{0, 1040}, {1, 1040}}), 0.15, 0.003, 0.01, {{"wave", "square"}, {"lp", 6000}}));
      t.push_back(pad(k * 0.2 + 0.06, 0.06, pts({{0, 3120}, {1, 3120}}), 0.15, 0.003, 0.015, {{"wave", "triangle"}}));
    }
    add("ship_warning", one(t), 0.5, 1.0, true);
  }
  { // critical: the klaxon — a brassy horn whooping up from 170 Hz to 350 and hanging there, two voices a touch apart
    json t = json::array();
    for (double dt : {1.0, 1.012}) t.push_back(pad(0, 1.3, pts({{0, 170 * dt}, {0.45, 350 * dt}, {1, 330 * dt}}), 0.3, 0.05, 0.5, {{"wave", "sawtooth"}, {"drive", 1.0}, {"lp", 2200}}));
    t.push_back(pad(0, 1.3, pts({{0, 170}, {0.45, 350}, {1, 330}}), 0.35, 0.05, 0.5));   // (the horn's body: its fundamental the strongest, as the reference's)
    add("ship_klaxon", one(t), 0.6, 1.0, true);
  }
  { json t = json::array(); bell(t, 0, 660, 0.8, 0.25); bell(t, 0.18, 990, 1.0, 0.25); add("ship_all_clear", one(t), 0.4, 1.0, true); }
  { // sparks spitting from a shorted coil (three takes)
    json T = json::array();
    for (double p : P3) T.push_back(json::array({crackle(0, 0.5, 160, 3500 * p, 0.9, 0.5), nh(0, 0.08, 2500 * p, 1, 0.3, "bandpass"), nh(0.25, 0.06, 3200 * p, 1, 0.2, "bandpass")}));
    add("ship_sparks", T, 0.45, 0.3);
  }
  { // a fuel line leaking: a sputtering hiss of gas (two takes)
    json T = json::array();
    for (double p : {1.0, 0.92}) T.push_back(json::array({air(0, 1.0, "highpass", pts({{0, 3500}, {1, 3200}}, p), 0.7, 0.3, 0.05, 0.3, {{"am", json::array({7, 0.3})}})}));
    add("ship_leak_hiss", T, 0.3, 0.5);
  }
  add("ship_shield_hit", one(json::array({tone(0, 70, 0.4, "sine", 0.5, 35), pad(0, 0.35, pts({{0, 240}, {1, 180}}), 0.2, 0.01, 0.25, {{"harm", json::array({json::array({1, 1}), json::array({1.5, 0.5}), json::array({2.2, 0.3})})}, {"am", json::array({30, 0.5})}}),
                                          air(0, 0.3, "bandpass", pts({{0, 1200}, {1, 800}}), 1, 0.2, 0.005, 0.2)})), 0.75, 0.15);
  add("ship_shield_down", one(json::array({pad(0, 1.0, pts({{0, 900}, {1, 120}}), 0.2, 0.01, 0.6, {{"wave", "triangle"}}), crackle(0, 0.4, 200, 4000, 1, 0.3), tone(0, 60, 0.8, "sine", 0.4, 35)})), 0.7, 1.0, true);
  add("ship_hull_hit", one(json::array({clank(0, 0.8, modes({{95, 0.3, 1}, {230, 0.2, 0.7}, {610, 0.1, 0.4}, {1500, 0.05, 0.2}}), 0.4, 55, 2.0), nh(0, 0.4, 150, 0.8, 0.6, "lowpass"), creak(0.2, 0.6, 260, 0.15)})), 0.85, 0.2);
  add("ship_tractor", one(json::array({pad(0, 1.6, pts({{0, 90}, {1, 90}}), 0.3, 0.3, 0.5, {{"harm", json::array({json::array({1, 1}), json::array({2, 0.5}), json::array({3, 0.3})})}, {"am", json::array({6, 0.5})}}),
                                       pad(0, 1.6, pts({{0, 400}, {1, 520}}), 0.06, 0.3, 0.5, {{"wave", "triangle"}}), air(0, 1.6, "bandpass", pts({{0, 1500}, {1, 2200}}), 1, 0.05, 0.4, 0.5)})), 0.45, 1.5);
  add("ship_proximity", one(json::array({pad(0, 0.08, pts({{0, 1760}, {1, 1760}}), 0.3, 0.003, 0.04), tone(0, 3520, 0.06, "sine", 0.04)})), 0.4, 0.05, true);
  // the ship's voice (each phrase the vowels of its words, in their rhythm)
  add("ship_voice_power", one(phrase({"ao", "r", "ei", "yr"}, 205, 0.25)), 0.4, 2.0, true);         // power failure
  add("ship_voice_drive", one(phrase({"rai", "o"}, 205, 0.25)), 0.4, 2.0, true);                    // drive fault
  add("ship_voice_leak", one(phrase({"yu", "m", "i"}, 205, 0.25)), 0.4, 2.0, true);                 // fuel leak
  add("ship_voice_fuel", one(phrase({"yu", "m", "ou"}, 205, 0.25)), 0.4, 2.0, true);                // fuel low
  add("ship_voice_breach", one(phrase({"a", "m", "ri"}, 205, 0.25)), 0.4, 2.0, true);               // hull breach
  add("ship_voice_air", one(phrase({"e", "r", "ou"}, 205, 0.25)), 0.4, 2.0, true);                  // air low
  add("ship_voice_range", one(phrase({"ao", "o", "ei", "ei"}, 205, 0.25)), 0.4, 2.0, true);         // out of range
  add("ship_voice_emergency", one(phrase({"i", "mr", "e", "i", "ao", "r"}, 205, 0.25)), 0.4, 2.0, true);   // emergency power
  add("ship_voice_clear", one(phrase({"i", "e", "o", "ai"}, 215, 0.25)), 0.4, 2.0, true);           // systems online
  add("ship_voice_shields", one(phrase({"i", "m", "ao"}, 205, 0.25)), 0.4, 2.0, true);              // shields down
  add("ship_voice_hull", one(phrase({"a", "a", "e"}, 205, 0.25)), 0.4, 2.0, true);                  // hull damage

  // ---- the places off world (audio/ship_director.cpp plays them now and then) ---------------------------------------
  { // a station's announcement: the three-tone chime and a voice on the speakers, its words lost in the hall's ring
    json t = json::array(); bell(t, 0, 784, 0.7, 0.2); bell(t, 0.22, 988, 0.7, 0.2); bell(t, 0.44, 1175, 0.9, 0.2);
    for (auto& o : phrase({"a", "e", "i", "o", "a", "ei", "u", "i", "o"}, 190, 0.12, 1.1)) { o[1]["lp"] = 2200; t.push_back(o); }
    add("station_announce", one(t), 0.35, 20);
  }
  { // the radio in your helmet: a burst of static and a far voice's mumble in it, a squelch at the end
    json T = json::array();
    for (double p : {1.0, 0.92, 1.08}) {
      json t = json::array();
      t.push_back(air(0, 1.4, "bandpass", pts({{0, 1800}, {1, 1600}}, p), 1.2, 0.1, 0.02, 0.1, {{"am", json::array({11, 0.6})}}));
      t.push_back(crackle(0, 1.4, 30, 3000, 1.2, 0.15));
      for (auto& o : phrase({"a", "o", "i", "e", "a"}, 180 * p, 0.08, 0.2)) { o[1]["lp"] = 2600; t.push_back(o); }
      t.push_back(tone(1.35, 1800 * p, 0.05, "square", 0.04));
      T.push_back(t);
    }
    add("space_radio", T, 0.2, 10);
  }
  { // a gas vent: the ground breathing out, a long rough hiss with a low push under it (two takes)
    json T = json::array();
    for (double p : {1.0, 0.85}) T.push_back(json::array({air(0, 2.6, "bandpass", pts({{0, 900}, {0.5, 1400}, {1, 700}}, p), 0.6, 0.35, 0.3, 1.4, {{"am", json::array({5, 0.25})}}),
                                                          air(0, 2.6, "lowpass", pts({{0, 160}, {1, 120}}, p), 0, 0.4, 0.4, 1.4, {{"brown", true}})}));
    add("world_vent", T, 0.45, 3);
  }
  { // rock islands groaning against their tethers in the wind: a slow deep creak and a grinding (two takes)
    json T = json::array();
    for (double p : {1.0, 0.8}) T.push_back(json::array({creak(0, 2.0, 120 * p, 0.35), creak(0.6, 1.2, 260 * p, 0.2), air(0.2, 1.6, "lowpass", pts({{0, 300}, {1, 200}}, p), 0, 0.1, 0.3, 0.8, {{"brown", true}})}));
    add("world_creak", T, 0.4, 3);
  }
  { // a gust lifting the dust: a rising, falling whistle of sand
    json T = json::array();
    for (double p : {1.0, 1.15}) T.push_back(json::array({air(0, 3.0, "bandpass", pts({{0, 600}, {0.5, 1600}, {1, 700}}, p), 1.5, 0.25, 1.2, 1.4), air(0, 3.0, "highpass", pts({{0, 5000}, {1, 6000}}, p), 0.7, 0.06, 1.0, 1.4)}));
    add("world_gust", T, 0.35, 3);
  }
  { // ice cracking somewhere out on the glacier: a sharp report and its ringing
    json T = json::array();
    for (double p : {1.0, 0.9}) T.push_back(json::array({nh(0, 0.08, 3000 * p, 1, 0.5, "bandpass"), clank(0, 1.0, modes({{420, 0.4, 1}, {1180, 0.25, 0.5}, {2600, 0.12, 0.3}}, p), 0.25, 200, 0.3, 4000)}));
    add("world_ice", T, 0.45, 3);
  }

  // ---- the suit's own: its tank's chime (half, and every few seconds under a quarter), empty, the visor ------------------
  { json t = json::array(); bell(t, 0, 1320, 0.6, 0.25); add("suit_chime", one(t), 0.35, 0.5, true); }
  { json t = json::array(); for (int k = 0; k < 2; k++) t.push_back(pad(k * 0.3, 0.22, pts({{0, 445 - 50 * k}, {1, 375 - 40 * k}}), 0.3, 0.01, 0.08)); add("suit_empty", one(t), 0.5, 1.0, true); }
  add("visor_close", one(json::array({air(0, 0.3, "highpass", pts({{0, 4000}, {1, 2500}}), 0.7, 0.2, 0.01, 0.2), clank(0.22, 0.2, modes({{520, 0.05, 1}, {1400, 0.03, 0.4}}), 0.15, 200, 0.4)})), 0.35, 0.3);
  add("visor_open", one(json::array({clank(0, 0.2, modes({{480, 0.05, 1}, {1300, 0.03, 0.4}}), 0.12, 200, 0.4), air(0.05, 0.35, "highpass", pts({{0, 2500}, {1, 4500}}), 0.7, 0.15, 0.05, 0.25)})), 0.3, 0.3);

  // ---- the air line (sim/air_lines.h): clipping on (a carabiner's snap, the air hissing into the tank and two rising
  // pips), coming off it (the clip let go, a short falling hiss), and a line cut (the cord snapping: a sharp crack and a
  // twanging string that wobbles away, a long falling whip through the air)
  add("tether_clip", one(json::array({clank(0, 0.12, modes({{1900, 0.03, 1}, {3100, 0.02, 0.5}}), 0.16, 400, 0.2, 5000),
                                      air(0.05, 0.4, "bandpass", pts({{0, 1800}, {1, 3200}}), 1.2, 0.12, 0.05, 0.25),
                                      tone(0.08, 880, 0.08, "sine", 0.08), tone(0.18, 1175, 0.1, "sine", 0.08)})), 0.32, 0.4);
  add("tether_unclip", one(json::array({clank(0, 0.12, modes({{1700, 0.03, 1}, {2800, 0.02, 0.5}}), 0.14, 400, 0.2, 5000),
                                        air(0.03, 0.3, "bandpass", pts({{0, 3000}, {1, 1400}}), 1.2, 0.1, 0.02, 0.2),
                                        tone(0.1, 1175, 0.08, "sine", 0.07), tone(0.2, 880, 0.1, "sine", 0.07)})), 0.3, 0.4);
  {
    json t = json::array();
    t.push_back(nh(0, 0.05, 2600, 1, 0.6, "highpass"));                                                          // the crack
    t.push_back(pad(0.01, 0.9, pts({{0, 196}, {0.15, 180}, {1, 150}}), 0.35, 0.003, 0.7,
                    {{"wave", "triangle"}, {"harm", json::array({json::array({1, 1}), json::array({2, 0.5}), json::array({3, 0.25})})}, {"am", json::array({11, 0.6})}}));   // the twang
    t.push_back(air(0.04, 0.6, "bandpass", pts({{0, 2400}, {1, 500}}), 1.5, 0.18, 0.01, 0.4));                 // the cord whipping away
    add("tether_snap", one(t), 0.55, 0.5);
  }
}

} // namespace dq::snd
