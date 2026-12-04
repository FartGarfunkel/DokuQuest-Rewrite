// client/tool_audio.cpp — the held tool's running sounds, heard by its holder: the multitool's mining beam spins up as it
// lights, hums round and round while it burns (AudioEngine::playLoop) and winds down when it lets go. The tool's one-shots
// (a bolt, a scan, a battery, the overheat) are played by the game where they happen (sim/multitool.cpp).
#include "audio/audio.h"
#include "sim/player.h"

namespace dq {

void toolAudio(AudioEngine& a, const Player& p) {
  static bool on = false; static int loop = 0;
  const bool beam = p.mtBeam && !p.dead;
  if (beam && !on) { a.play("mt_beam_start", 0.6f); loop = a.playLoop("mt_beam_loop", 0.4f); }
  else if (!beam && on) { if (loop) a.stop(loop); loop = 0; a.play("mt_beam_stop", 0.5f); }
  on = beam;
}

} // namespace dq
