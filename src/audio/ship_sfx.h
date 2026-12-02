// audio/ship_sfx.h — the ship's sounds (audio/ship_sfx.cpp): every name, for the sound test and for whoever plays them.
// The gameplay plays them by name like any other sound (lv.fx->sound("ship_breaker", ...)); the warnings' cadence and the
// hum and engines are audio/ship_director.h's and audio/ship_bed.h's.
#pragma once
#include <string>
#include <vector>

namespace dq::snd {

const std::vector<std::string>& shipSoundNames();

} // namespace dq::snd
