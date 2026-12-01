// sim/shipcomp_asm.h — the ship computer's assembler (sim/shipcomp_cpu.h): the text you type at its keyboard, turned into
// words for its memory from address 0.
//
//   ; a comment                 :loop or loop:   a label          SET A, 0x30    an instruction (OP b, a; OP a)
//   registers A B C X Y Z I J, SP PC EX, PUSH POP PEEK, PICK n
//   [A] [A + 4] [4 + A] [0x8000] [label]        memory           42 0x2a 'c' -1 label label+3   numbers
//   DAT 1, 2, "text", 0         words as they are                RESERVE 16                     that many zeros
//
// Numbers from -1 to 30 as a value (the a operand) go into the instruction itself; labels always take a word of their
// own, so every address is known after one pass and the second only fills them in.
#pragma once
#include "common/common.h"
#include <string>
#include <vector>

namespace dq {

struct ShipAsmError { int line = 0; std::string what; };
struct ShipAsm {
  std::vector<u16> words;
  std::vector<ShipAsmError> errors;
  std::vector<std::pair<std::string, u16>> labels;
  bool ok() const { return errors.empty(); }
};
ShipAsm shipAssemble(const std::string& source);

} // namespace dq
