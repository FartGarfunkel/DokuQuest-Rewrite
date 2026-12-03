// sim/scanner.h — the scanner, the open-space reference's way, writing into the game's own Compendium (sim/rpg.h dexNote):
//   the scan wave   the scanner's button tapped (C or Y; a pad's d-pad right): a wave out from you that marks, for 20 s,
//                   the nearest ore of each kind in reach and every creature near (its name, NEW when the Compendium hasn't
//                   got it yet); a wave every 10 s at most. The Scanner head tech widens it (sim/tech.h).
//   the visor       the same button held: the analysis visor, the view drawn in; held on a creature within 80 m (the
//                   reference's InteractionScanRange) it is identified after its 0.5 s lock and 1.9 s scan
//                   (BinocTimeBeforeScan, BinocCreatureScanTime): into the Compendium, a first find worth some experience.
// The marks and the visor's state are the player's own, for its HUD (ui/hud.cpp); nothing is saved but the Compendium.
#pragma once
#include "common/common.h"
#include <string>
#include <vector>

namespace dq {
class Level; class Player;

namespace scan {
constexpr float WAVE_EVERY = 10.f;      // seconds between waves
constexpr float MARK_TIME = 20.f;       // how long a wave's marks stay
constexpr float WAVE_TIME = 1.2f;       // the wave's ring sweeping out (the reference's ScanLabelTime)
constexpr int ORE_REACH = 24, ORE_REACH_TECH = 40;            // blocks: a cube's half (the Scanner tech's further)
constexpr float CREATURE_REACH = 48.f, CREATURE_REACH_TECH = 80.f;
constexpr float VISOR_REACH = 93.f;     // 80 m at 7/6 blocks a metre
constexpr float VISOR_LOCK = 0.5f, VISOR_CREATURE = 1.9f;    // BinocTimeBeforeScan, BinocCreatureScanTime
constexpr float VISOR_CONE = 0.105f;    // ~6 degrees round the reticle: the creature nearest it is the one looked at
constexpr int FIRST_FIND_XP = 10;
}

struct ScanMark { vec3 at{0}; std::string label, kind; bool fresh = false; int entity = 0; };   // kind: "ore", "creature"
struct ScanState {
  std::vector<ScanMark> marks;
  double clock = 0;   // its own seconds (advanced every tick by scanVisor): the HUD reads it against these
  double waveAt = -1e9, marksUntil = -1e9, nextWave = -1e9;
  // the visor: on while held; its target (an entity id), how far through, what it found
  bool visor = false; int target = 0; float t = 0; std::string label, status; bool known = false; double foundAt = -1e9;
};
ScanState& scanStateOf(const Player& p);

// the wave (true: it went out; false: still recharging, said so)
bool scanWave(Level& lv, Player& p);
// every tick: the scanner's clock, and the visor while its button is held (false: put away)
void scanVisor(Level& lv, Player& p, bool held, float dt);

} // namespace dq
