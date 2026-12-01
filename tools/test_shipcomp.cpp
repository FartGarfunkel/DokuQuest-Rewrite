// tools/test_shipcomp.cpp — the ship computer's processor and assembler (sim/shipcomp_cpu.h, sim/shipcomp_asm.h): programs
// assembled and run, their registers and memory checked. No GL, no world.
#include "sim/shipcomp_cpu.h"
#include "sim/shipcomp_asm.h"
#include <cstdio>
#include <string>

using namespace dq;
static int passes = 0, fails = 0;
static void check(bool ok, const std::string& what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str()); (ok ? passes : fails)++; }

// assemble, load at 0 and run until it reaches the label "end" (a SUB PC, 1 there holds it) or the budget runs out
static ShipCpu runProg(const std::string& src, int budget = 200000, ShipDevice* dev = nullptr) {
  ShipCpu c;
  const ShipAsm a = shipAssemble(src);
  for (auto& e : a.errors) printf("     (line %d: %s)\n", e.line, e.what.c_str());
  for (size_t i = 0; i < a.words.size(); i++) c.mem[i] = a.words[i];
  if (dev) c.devices.emplace_back(dev);
  int endAt = -1; for (auto& [n, at] : a.labels) if (n == "end") endAt = at;
  while (budget > 0 && c.pc != endAt && !c.onFire) budget -= c.step();
  return c;
}

struct Probe : ShipDevice {
  int hits = 0;
  Probe() { id = 0x5ca1ab1e; version = 3; maker = 0x00d0c0de; }
  int interrupt(ShipCpu& c) override { hits++; c.r[ShipCpu::C] = (u16)(c.r[ShipCpu::A] * 2); return 2; }
};

int main() {
  printf("[arithmetic]\n");
  {
    ShipCpu c = runProg("SET A, 5\nADD A, 7\nSET B, A\nSUB B, 20\nSET C, EX\nSET X, 300\nMUL X, 300\nSET Y, EX\n:end SUB PC, 1\n");
    check(c.r[0] == 12, "SET then ADD: 5 + 7 = 12");
    check(c.r[1] == 0xfff8 && c.r[2] == 0xffff, "SUB under zero wraps (12 - 20 = 0xfff8) and EX says so");
    check(c.r[3] == (u16)(90000 & 0xffff) && c.r[4] == (90000 >> 16), "MUL 300 * 300 = 90000: the low word, the high in EX");
  }
  {
    ShipCpu c = runProg("SET A, 100\nDIV A, 7\nSET B, 100\nMOD B, 7\nSET C, -7\nDVI C, 2\nSET X, -7\nMDI X, 2\nSET Y, 0x8001\nSHL Y, 1\nSET Z, EX\nSET I, 0x8000\nASR I, 4\nSET J, 9\nDIV J, 0\n:end SUB PC, 1\n");
    check(c.r[0] == 14 && c.r[1] == 2, "DIV and MOD: 100 / 7 = 14, 100 % 7 = 2");
    check(c.r[2] == (u16)-3 && c.r[3] == (u16)-1, "DVI and MDI signed: -7 / 2 = -3, -7 % 2 = -1");
    check(c.r[4] == 2 && c.r[5] == 1, "SHL: 0x8001 << 1 = 2, the bit out in EX");
    check(c.r[6] == 0xf800, "ASR keeps the sign: 0x8000 >> 4 = 0xf800");
    check(c.r[7] == 0, "DIV by zero gives 0");
  }
  printf("[loops, IFs and the stack]\n");
  {
    ShipCpu c = runProg("; the sum of 1 to 10\n  SET A, 0\n  SET I, 1\n:loop ADD A, I\n  ADD I, 1\n  IFG 11, I\n  SET PC, loop\n:end SUB PC, 1\n");
    check(c.r[0] == 55, "a loop: 1 + 2 + ... + 10 = 55");
  }
  {
    ShipCpu c = runProg("SET A, 3\nIFE A, 4\nIFE A, 3\nSET B, 1\nSET C, 2\n:end SUB PC, 1\n");
    check(c.r[1] == 0 && c.r[2] == 2, "a failed IF skips the IFs chained after it and what they guard");
  }
  {
    ShipCpu c = runProg("SET SP, 0\nSET A, 21\nJSR double\nSET B, A\nSET PC, end\n:double SHL A, 1\nSET PC, POP\n:end SUB PC, 1\n");
    check(c.r[1] == 42 && c.sp == 0, "JSR to a subroutine and back (SET PC, POP): 21 doubled, the stack as it was");
  }
  {
    ShipCpu c = runProg("SET PUSH, 1\nSET PUSH, 2\nSET PUSH, 3\nSET A, PICK 2\nSET B, PEEK\nSET C, POP\nSET X, [SP]\n:end SUB PC, 1\n");
    check(c.r[0] == 1 && c.r[1] == 3 && c.r[2] == 3 && c.r[3] == 2, "PUSH, PICK, PEEK and POP");
  }
  printf("[memory, labels and words]\n");
  {
    ShipCpu c = runProg("  SET I, text\n  SET J, 0x1000\n:copy IFE [I], 0\n  SET PC, end\n  STI [J], [I]\n  SET PC, copy\n:text DAT \"Hi!\", 0\n:end SUB PC, 1\n");
    check(c.mem[0x1000] == 'H' && c.mem[0x1001] == 'i' && c.mem[0x1002] == '!' && c.mem[0x1003] == 0, "a string copied word by word with STI");
  }
  {
    ShipCpu c = runProg("SET A, table\nSET B, [A + 2]\nSET C, [table + 1]\nSET PC, end\n:table DAT 10, 20, 30\n:end SUB PC, 1\n");
    check(c.r[1] == 30 && c.r[2] == 20, "[register + n] and [label + n]");
  }
  printf("[interrupts and devices]\n");
  {
    ShipCpu c = runProg("SET SP, 0\nIAS handler\nINT 7\nSET B, 1\nSET PC, end\n:handler SET X, A\nRFI 0\n:end SUB PC, 1\n");
    check(c.r[3] == 7 && c.r[1] == 1 && !c.queueing, "INT: the handler gets the message in A, RFI comes back");
  }
  {
    ShipCpu c = runProg("INT 7\nSET B, 2\n:end SUB PC, 1\n");
    check(c.r[1] == 2 && c.irq.empty(), "with no handler (IA 0) an interrupt is dropped");
  }
  {
    Probe* p = new Probe;
    ShipCpu c = runProg("HWN Z\nHWQ 0\nSET I, A\nSET J, B\nSET X, C\nSET A, 21\nHWI 0\n:end SUB PC, 1\n", 200000, p);
    check(c.r[5] == 1, "HWN counts the devices on the bus");
    check(c.r[6] == 0xab1e && c.r[7] == 0x5ca1 && c.r[3] == 3, "HWQ says what one is (its id, its version)");
    check(p->hits == 1 && c.r[2] == 42, "HWI hands the device the interrupt (it doubled A into C)");
  }
  printf("[the assembler]\n");
  {
    const ShipAsm a = shipAssemble("SET A, 0x30\nSET [0x1000], 0x20\nSUB PC, 1\n");
    check(a.ok() && a.words.size() == 6, "SET A, 0x30 takes two words, SET [n], n three, SUB PC, 1 one");
    check(a.words[0] == (0x01 | (0x00 << 5) | (0x1f << 10)) && a.words[1] == 0x30, "the first instruction's word, and its literal after it");
    check(a.words[5] == (0x03 | (0x1c << 5) | ((0x21 + 1) << 10)), "a small number inside the instruction (SUB PC, 1)");
  }
  {
    const ShipAsm a = shipAssemble("SET A, 1\nFLY A, 2\nSET PC, nowhere\nSET PUSH, POP\nSET POP, 1\n");
    check(a.errors.size() == 3, "three mistakes reported (" + std::to_string(a.errors.size()) + "): no such instruction, no such label, POP where a result goes");
    bool lines = false; for (auto& e : a.errors) lines |= e.line == 2;
    check(lines, "... each with its line");
  }
  printf("%d passed, %d failed\n", passes, fails);
  return fails ? 1 : 0;
}
