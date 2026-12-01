// sim/shipcomp.h — ship computers in the world (space: programmable ships). A computer block holds a program (its block
// entity: "src", and "run" while it runs); switched on, its machine (sim/shipcomp_cpu.h) runs at 100,000 cycles a second
// on the host, with these devices on its bus, in this order:
//   0 the monitor  (the nearest monitor block within 8): 32 x 12 cells of a letter and two colours (the word: ffffbbbbBccccccc,
//                  f the letter's colour, b the cell's, B blinks, c the letter), 128 x 96 dots. Interrupts, by A:
//                  0 show the screen from B (0: off), 1 the font from B (0: its own), 2 the palette from B (0: its own),
//                  3 the border colour B, 4 copy its own font to B (256 words), 5 copy its own palette to B (16 words)
//   1 the keyboard (any keyboard block within 8): 0 forget the keys waiting, 1 C = the next key (0: none), 2 C = 1 if the
//                  key B is held, 3 interrupts with message B on each key (0: none). Keys: letters as they are, 0x10
//                  backspace, 0x11 return, 0x12 insert, 0x13 delete, 0x80-0x83 up down left right, 0x90 shift, 0x91 control
//   2 the clock:   0 tick 60/B times a second (0: stopped), 1 C = the ticks since, 2 interrupts with message B on each tick
//   3 the ship bus (aboard the ship): 0 C = the channels; 1 C = channel B's value; 2 channel B = C. Channels: 0 power,
//                  1 repairs done, 2 air here (1 sealed), 3 fuel cells, 4 the orbit (0 home, then the worlds in order),
//                  5 under way, 6 the hour (0-23), 7 crew aboard; 16 + 2k the airlock k's inner door open (read, write),
//                  17 + 2k its outer door; 32 the lamps on; 33 the alarm (write 1: it sounds)
#pragma once
#include "common/common.h"
#include "common/fs.h"
#include "sim/shipcomp_asm.h"
#include <string>
#include <vector>

namespace dq {

class Level;

// the program a new computer comes with: a greeting and the ship's fuel on its monitor
extern const char* SHIPCOMP_HELLO;

struct CompState { bool found = false, running = false, burnt = false; std::string src; std::vector<ShipAsmError> errors; u16 regs[8]{}; u16 pc = 0, sp = 0, ex = 0; u64 cycles = 0; };
CompState compState(Level& lv, int realm, ivec3 pos);
// assemble the source, keep it in the block, and start it from the beginning (false: mistakes, the old program kept)
bool compRun(Level& lv, int realm, ivec3 pos, const std::string& src, std::vector<ShipAsmError>& errors);
void compStop(Level& lv, int realm, ivec3 pos);
void compSave(Level& lv, int realm, ivec3 pos, const std::string& src);   // the source kept, nothing run
// a key at a keyboard (down or up), to the computer it's wired to
void compKey(Level& lv, int realm, ivec3 pos, u16 key, bool down);
// the computer a keyboard (or monitor) block at pos is wired to: the nearest within 8 (false: none)
// a player's hand on a computer ({op: save|run|stop|key, x, y, z, src?, key?}): done on the host, a guest's sent to it
void compAct(Level& lv, class Player& p, const json& a);
void compActOrSend(Level& lv, class Player& p, const json& a);
bool compNear(Level& lv, int realm, ivec3 pos, ivec3& computer);

void registerShipComputers();

} // namespace dq
