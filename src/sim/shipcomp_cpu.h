// sim/shipcomp_cpu.h — the ship computer's processor (space: programmable ships; docs/PLAN_TOWNS_DUNGEONS_SPACE.md "ship
// computers you can program"). A small 16-bit machine: 65,536 words of memory, eight registers A B C X Y Z I J, the
// program counter PC, the stack pointer SP, the overflow register EX and the interrupt address IA; devices on its bus
// (the monitor, the keyboard, the clock, the ship bus, the redstone port: sim/shipcomp.h).
//
// An instruction is one word, aaaaaabbbbbooooo (o the operation, b where the result goes, a the value), and up to two
// more words for its operands. Operands: 0-7 a register; 8-15 [register]; 16-23 [register + next word]; 24 PUSH (as b)
// or POP (as a); 25 [SP] (PEEK); 26 [SP + next word] (PICK); 27 SP; 28 PC; 29 EX; 30 [next word]; 31 next word; as a only,
// 32-63 the numbers -1 to 30 written into the instruction itself. o = 0 is a special operation in bits 5-9 with one operand.
//
//   SET ADD SUB MUL MLI DIV DVI MOD MDI AND BOR XOR SHR ASR SHL IFB IFC IFE IFN IFG IFA IFL IFU ADX SBX STI STD
//   JSR INT IAG IAS RFI IAQ HWN HWQ HWI
//
// A failed IF skips the next instruction (and the IFs chained after it). Interrupts: with IA 0 they're dropped; else
// queued (256 at most: past that the machine burns out) or taken at once: PC and A pushed, PC = IA, A = the message.
#pragma once
#include "common/common.h"
#include <array>
#include <deque>
#include <memory>
#include <vector>

namespace dq {

class ShipCpu;
// a device on the bus: what it says it is (HWQ), and what it does when the processor sends it an interrupt (HWI)
struct ShipDevice {
  virtual ~ShipDevice() = default;
  u32 id = 0; u16 version = 1; u32 maker = 0;
  virtual int interrupt(ShipCpu& c) = 0;   // the cycles it takes
  virtual void tick(ShipCpu&, double) {}   // every step of the machine's time (the clock's ticks, a key's interrupt)
};

class ShipCpu {
public:
  static constexpr int MEM = 0x10000;
  std::vector<u16> mem = std::vector<u16>(MEM, 0);
  u16 r[8]{};                     // A B C X Y Z I J
  u16 pc = 0, sp = 0, ex = 0, ia = 0;
  bool queueing = false, onFire = false;
  std::deque<u16> irq;            // interrupts waiting
  std::vector<std::unique_ptr<ShipDevice>> devices;
  u64 cycles = 0;

  void reset();                   // registers, the queue and the fire out (memory kept)
  int step();                     // one instruction (or a taken interrupt): its cycles
  void run(int cycles);           // that many cycles' worth
  void interrupt(u16 msg);        // from a device or INT
  // A=0 B=1 C=2 X=3 Y=4 Z=5 I=6 J=7
  enum { A = 0, B = 1, C = 2, X = 3, Y = 4, Z = 5, I = 6, J = 7 };
private:
  u16* ref(int code, bool isA, u16& lit, int& cyc);   // where an operand is (lit: a literal's value)
  void skip();                    // past the next instruction (an IF that failed)
  static int wordsOf(int code);   // the extra words an operand takes
};

} // namespace dq
