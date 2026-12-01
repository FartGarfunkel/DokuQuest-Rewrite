// sim/shipcomp_cpu.cpp — see shipcomp_cpu.h
#include "sim/shipcomp_cpu.h"

namespace dq {

void ShipCpu::reset() {
  for (u16& x : r) x = 0;
  pc = sp = ex = ia = 0; queueing = false; onFire = false; irq.clear(); cycles = 0;
}

int ShipCpu::wordsOf(int code) { return (code >= 0x10 && code <= 0x17) || code == 0x1a || code == 0x1e || code == 0x1f ? 1 : 0; }

u16* ShipCpu::ref(int code, bool isA, u16& lit, int& cyc) {
  if (code < 0x08) return &r[code];
  if (code < 0x10) return &mem[r[code - 0x08]];
  if (code < 0x18) { cyc++; const u16 nw = mem[pc++]; return &mem[(u16)(r[code - 0x10] + nw)]; }
  switch (code) {
    case 0x18: return isA ? &mem[sp++] : &mem[--sp];   // POP / PUSH
    case 0x19: return &mem[sp];
    case 0x1a: { cyc++; const u16 nw = mem[pc++]; return &mem[(u16)(sp + nw)]; }
    case 0x1b: return &sp;
    case 0x1c: return &pc;
    case 0x1d: return &ex;
    case 0x1e: { cyc++; const u16 nw = mem[pc++]; return &mem[nw]; }
    case 0x1f: cyc++; lit = mem[pc++]; return &lit;
    default: lit = (u16)(code - 0x21); return &lit;   // 0x20..0x3f: -1..30
  }
}

void ShipCpu::skip() {
  // past one whole instruction: its operands' extra words too; a skipped IF chains to the next
  while (true) {
    const u16 w = mem[pc++];
    const int o = w & 0x1f, b = (w >> 5) & 0x1f, a = (w >> 10) & 0x3f;
    if (o == 0) pc += wordsOf(a);
    else pc += wordsOf(a) + wordsOf(b);
    if (!(o >= 0x10 && o <= 0x17)) break;
  }
}

void ShipCpu::interrupt(u16 msg) {
  if (onFire) return;
  if (ia == 0) return;   // (no handler: dropped)
  if (irq.size() >= 256) { onFire = true; return; }
  irq.push_back(msg);
}

int ShipCpu::step() {
  if (onFire) return 1;
  // an interrupt waiting and not queueing: take it
  if (!queueing && !irq.empty()) {
    const u16 msg = irq.front(); irq.pop_front();
    if (ia != 0) { queueing = true; mem[--sp] = pc; mem[--sp] = r[A]; pc = ia; r[A] = msg; }
    return 1;
  }
  const u16 w = mem[pc++];
  const int o = w & 0x1f, bc = (w >> 5) & 0x1f, ac = (w >> 10) & 0x3f;
  int cyc = 0;
  u16 litA = 0, litB = 0;
  if (o == 0) {   // a special operation
    u16* a = ref(ac, true, litA, cyc);
    const u16 av = *a;
    switch (bc) {
      case 0x01: mem[--sp] = pc; pc = av; cyc += 3; break;                                 // JSR
      case 0x08: interrupt(av); cyc += 4; break;                                           // INT
      case 0x09: *a = ia; cyc += 1; break;                                                 // IAG
      case 0x0a: ia = av; cyc += 1; break;                                                 // IAS
      case 0x0b: queueing = false; r[A] = mem[sp++]; pc = mem[sp++]; cyc += 3; break;      // RFI
      case 0x0c: queueing = av != 0; cyc += 2; break;                                      // IAQ
      case 0x10: *a = (u16)devices.size(); cyc += 2; break;                                // HWN
      case 0x11:                                                                           // HWQ
        if (av < devices.size()) { const ShipDevice& d = *devices[av]; r[A] = d.id & 0xffff; r[B] = d.id >> 16; r[C] = d.version; r[X] = d.maker & 0xffff; r[Y] = d.maker >> 16; }
        else r[A] = r[B] = r[C] = r[X] = r[Y] = 0;
        cyc += 4; break;
      case 0x12: cyc += 4; if (av < devices.size()) cyc += devices[av]->interrupt(*this); break;   // HWI
      default: cyc += 1; break;   // (unknown: nothing)
    }
    cycles += cyc;
    return cyc;
  }
  // a basic operation: a is read (and its words taken) before b
  u16* a = ref(ac, true, litA, cyc);
  const u16 av = *a;
  u16* b = ref(bc, false, litB, cyc);
  const bool lit = b == &litB;   // (a literal as the result: nothing is written)
  const u16 bv = *b;
  auto put = [&](u32 v) { if (!lit) *b = (u16)v; };
  const i16 sa = (i16)av, sb = (i16)bv;
  switch (o) {
    case 0x01: put(av); cyc += 1; break;                                                                   // SET
    case 0x02: { const u32 s = (u32)bv + av; put(s); ex = s > 0xffff ? 1 : 0; cyc += 2; break; }        // ADD
    case 0x03: { const i32 s = (i32)bv - av; put((u32)s); ex = s < 0 ? 0xffff : 0; cyc += 2; break; }    // SUB
    case 0x04: { const u32 p = (u32)bv * av; put(p); ex = (u16)(p >> 16); cyc += 2; break; }            // MUL
    case 0x05: { const i32 p = (i32)sb * sa; put((u32)p); ex = (u16)((u32)p >> 16); cyc += 2; break; }  // MLI
    case 0x06: if (av == 0) { put(0); ex = 0; } else { put(bv / av); ex = (u16)(((u32)bv << 16) / av); } cyc += 3; break;   // DIV
    case 0x07: if (av == 0) { put(0); ex = 0; } else { put((u32)(i32)(sb / sa)); ex = (u16)(((i32)sb << 16) / sa); } cyc += 3; break;   // DVI
    case 0x08: put(av == 0 ? 0 : bv % av); cyc += 3; break;                                                // MOD
    case 0x09: put(av == 0 ? 0 : (u32)(i32)(sb % sa)); cyc += 3; break;                                   // MDI
    case 0x0a: put(bv & av); cyc += 1; break;                                                              // AND
    case 0x0b: put(bv | av); cyc += 1; break;                                                              // BOR
    case 0x0c: put(bv ^ av); cyc += 1; break;                                                              // XOR
    case 0x0d: put(av >= 16 ? 0 : bv >> av); ex = (u16)((((u32)bv << 16) >> std::min<int>(av, 31)) & 0xffff); cyc += 1; break;   // SHR
    case 0x0e: put((u32)(i32)(sb >> std::min<int>(av, 15))); ex = (u16)((((u32)bv << 16) >> std::min<int>(av, 31)) & 0xffff); cyc += 1; break;   // ASR
    case 0x0f: put(av >= 16 ? 0 : (u32)bv << av); ex = (u16)(av >= 32 ? 0 : ((((u64)bv << av) >> 16) & 0xffff)); cyc += 1; break;   // SHL
    case 0x10: cyc += 2; if (!((bv & av) != 0)) { skip(); cyc++; } break;                                // IFB
    case 0x11: cyc += 2; if (!((bv & av) == 0)) { skip(); cyc++; } break;                                // IFC
    case 0x12: cyc += 2; if (!(bv == av)) { skip(); cyc++; } break;                                      // IFE
    case 0x13: cyc += 2; if (!(bv != av)) { skip(); cyc++; } break;                                      // IFN
    case 0x14: cyc += 2; if (!(bv > av)) { skip(); cyc++; } break;                                       // IFG
    case 0x15: cyc += 2; if (!(sb > sa)) { skip(); cyc++; } break;                                       // IFA
    case 0x16: cyc += 2; if (!(bv < av)) { skip(); cyc++; } break;                                       // IFL
    case 0x17: cyc += 2; if (!(sb < sa)) { skip(); cyc++; } break;                                       // IFU
    case 0x1a: { const u32 s = (u32)bv + av + ex; put(s); ex = s > 0xffff ? 1 : 0; cyc += 3; break; }                     // ADX
    case 0x1b: { const i32 s = (i32)bv - av + (i16)ex; put((u32)s); ex = s < 0 ? 0xffff : s > 0xffff ? 1 : 0; cyc += 3; break; }   // SBX
    case 0x1e: put(av); r[I]++; r[J]++; cyc += 2; break;                                                   // STI
    case 0x1f: put(av); r[I]--; r[J]--; cyc += 2; break;                                                   // STD
    default: cyc += 1; break;
  }
  cycles += cyc;
  return cyc;
}

void ShipCpu::run(int budget) {
  while (budget > 0 && !onFire) budget -= std::max(1, step());
}

} // namespace dq
