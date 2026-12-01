// sim/shipcomp_asm.cpp — see shipcomp_asm.h
#include "sim/shipcomp_asm.h"
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <map>

namespace dq {

namespace {

const std::map<std::string, int> BASIC = {{"SET", 0x01}, {"ADD", 0x02}, {"SUB", 0x03}, {"MUL", 0x04}, {"MLI", 0x05}, {"DIV", 0x06}, {"DVI", 0x07},
  {"MOD", 0x08}, {"MDI", 0x09}, {"AND", 0x0a}, {"BOR", 0x0b}, {"XOR", 0x0c}, {"SHR", 0x0d}, {"ASR", 0x0e}, {"SHL", 0x0f}, {"IFB", 0x10},
  {"IFC", 0x11}, {"IFE", 0x12}, {"IFN", 0x13}, {"IFG", 0x14}, {"IFA", 0x15}, {"IFL", 0x16}, {"IFU", 0x17}, {"ADX", 0x1a}, {"SBX", 0x1b},
  {"STI", 0x1e}, {"STD", 0x1f}};
const std::map<std::string, int> SPECIAL = {{"JSR", 0x01}, {"INT", 0x08}, {"IAG", 0x09}, {"IAS", 0x0a}, {"RFI", 0x0b}, {"IAQ", 0x0c},
  {"HWN", 0x10}, {"HWQ", 0x11}, {"HWI", 0x12}};
const char* REGS = "ABCXYZIJ";

std::string upper(std::string s) { for (char& c : s) c = (char)std::toupper((unsigned char)c); return s; }
std::string trim(const std::string& s) { size_t a = 0, b = s.size(); while (a < b && std::isspace((unsigned char)s[a])) a++; while (b > a && std::isspace((unsigned char)s[b - 1])) b--; return s.substr(a, b - a); }
int regOf(const std::string& u) { return u.size() == 1 && std::strchr(REGS, u[0]) ? (int)(std::strchr(REGS, u[0]) - REGS) : -1; }

// an operand: its code, and the word after the instruction when it takes one (or a label still to fill in)
struct Opnd { int code = 0; bool word = false; int value = 0; std::string label; bool bad = false; std::string why; };

struct Asm {
  ShipAsm out;
  std::map<std::string, int> labels;
  int line = 0;
  void err(const std::string& w) { out.errors.push_back({line, w}); }

  // a number or a label (with + or - a number): known now, or left for the second pass
  bool number(const std::string& t0, int& v, std::string& label) {
    std::string t = trim(t0);
    if (t.empty()) return false;
    if (t.size() >= 3 && t[0] == '\'' && t.back() == '\'') { v = (unsigned char)t[1]; return true; }
    // label + n / label - n / n + label
    for (size_t k = 1; k < t.size(); k++) if (t[k] == '+' || t[k] == '-') {
      int a = 0, b = 0; std::string la, lb;
      if (number(t.substr(0, k), a, la) && number(t.substr(k + 1), b, lb) && lb.empty()) { v = t[k] == '+' ? a + b : a - b; label = la; return true; }
    }
    char* end = nullptr;
    const long n = std::strtol(t.c_str(), &end, 0);
    if (end && *end == 0) { v = (int)n; return true; }
    if (std::isalpha((unsigned char)t[0]) || t[0] == '_' || t[0] == '.') { bool okc = true; for (char c : t) okc &= std::isalnum((unsigned char)c) || c == '_' || c == '.'; if (okc) { label = t; v = 0; return true; } }
    return false;
  }

  Opnd operand(const std::string& t0, bool isA) {
    Opnd o; const std::string t = trim(t0), u = upper(t);
    if (const int rg = regOf(u); rg >= 0) { o.code = rg; return o; }
    if (u == "SP") { o.code = 0x1b; return o; }
    if (u == "PC") { o.code = 0x1c; return o; }
    if (u == "EX") { o.code = 0x1d; return o; }
    if (u == "PUSH" || u == "POP" || u == "[--SP]" || u == "[SP++]") {
      if ((u == "PUSH" || u == "[--SP]") && isA) { o.bad = true; o.why = "PUSH only goes where a result goes"; }
      if ((u == "POP" || u == "[SP++]") && !isA) { o.bad = true; o.why = "POP only gives a value"; }
      o.code = 0x18; return o;
    }
    if (u == "PEEK" || u == "[SP]") { o.code = 0x19; return o; }
    if (u.rfind("PICK ", 0) == 0) { o.code = 0x1a; o.word = true; if (!number(t.substr(5), o.value, o.label)) { o.bad = true; o.why = "PICK wants a number"; } return o; }
    if (t.size() >= 2 && t.front() == '[' && t.back() == ']') {
      const std::string in = trim(t.substr(1, t.size() - 2)), ui = upper(in);
      if (const int rg = regOf(ui); rg >= 0) { o.code = 0x08 + rg; return o; }
      if (ui == "SP") { o.code = 0x19; return o; }
      // [reg + n] / [n + reg] / [SP + n]
      const size_t plus = in.find('+');
      if (plus != std::string::npos) {
        std::string l = trim(in.substr(0, plus)), rr = trim(in.substr(plus + 1));
        int rg = regOf(upper(l)); std::string num = rr;
        if (rg < 0 && upper(l) != "SP") { rg = regOf(upper(rr)); num = l; if (upper(rr) == "SP") { o.code = 0x1a; o.word = true; if (!number(num, o.value, o.label)) { o.bad = true; o.why = "[SP + n] wants a number"; } return o; } }
        if (upper(l) == "SP") { o.code = 0x1a; o.word = true; if (!number(num, o.value, o.label)) { o.bad = true; o.why = "[SP + n] wants a number"; } return o; }
        if (rg >= 0) { o.code = 0x10 + rg; o.word = true; if (!number(num, o.value, o.label)) { o.bad = true; o.why = "[register + n] wants a number"; } return o; }
      }
      o.code = 0x1e; o.word = true;
      if (!number(in, o.value, o.label)) { o.bad = true; o.why = "can't read the address " + in; }
      return o;
    }
    int v = 0; std::string lab;
    if (!number(t, v, lab)) { o.bad = true; o.why = "can't read " + t; return o; }
    if (isA && lab.empty() && v >= -1 && v <= 30) { o.code = 0x21 + v; return o; }   // (small numbers in the instruction)
    o.code = 0x1f; o.word = true; o.value = v; o.label = lab;
    return o;
  }

  struct Fix { size_t at; std::string label; int add; int line; };
  std::vector<Fix> fixes;
  void emitWord(const Opnd& o) {
    if (!o.word) return;
    if (!o.label.empty()) fixes.push_back({out.words.size(), o.label, o.value, line});
    out.words.push_back((u16)o.value);
  }

  // split on commas outside quotes
  static std::vector<std::string> args(const std::string& s) {
    std::vector<std::string> v; std::string cur; bool q = false; char qc = 0;
    for (char c : s) {
      if (q) { cur += c; if (c == qc) q = false; continue; }
      if (c == '"' || c == '\'') { q = true; qc = c; cur += c; continue; }
      if (c == ',') { v.push_back(trim(cur)); cur.clear(); continue; }
      cur += c;
    }
    if (!trim(cur).empty() || !v.empty()) v.push_back(trim(cur));
    return v;
  }

  void lineOf(std::string s) {
    // the comment off (not inside a quote)
    { bool q = false; for (size_t i = 0; i < s.size(); i++) { if (s[i] == '"') q = !q; if (s[i] == ';' && !q) { s.resize(i); break; } } }
    s = trim(s);
    // labels: ":name" or "name:" at the start
    while (!s.empty()) {
      if (s[0] == ':') { size_t e = 1; while (e < s.size() && !std::isspace((unsigned char)s[e])) e++; addLabel(s.substr(1, e - 1)); s = trim(s.substr(e)); continue; }
      const size_t c = s.find(':');
      if (c != std::string::npos && c > 0 && s.find(' ') > c && s.find('"') > c && s.find('\'') > c) { addLabel(s.substr(0, c)); s = trim(s.substr(c + 1)); continue; }
      break;
    }
    if (s.empty()) return;
    size_t sp = 0; while (sp < s.size() && !std::isspace((unsigned char)s[sp])) sp++;
    const std::string op = upper(s.substr(0, sp)), rest = trim(s.substr(sp));
    if (op == "DAT" || op == ".DAT" || op == "DW") {
      for (const std::string& a : args(rest)) {
        if (a.size() >= 2 && a.front() == '"' && a.back() == '"') { for (size_t i = 1; i + 1 < a.size(); i++) out.words.push_back((u16)(unsigned char)a[i]); continue; }
        int v = 0; std::string lab;
        if (!number(a, v, lab)) { err("DAT can't read " + a); continue; }
        if (!lab.empty()) fixes.push_back({out.words.size(), lab, v, line});
        out.words.push_back((u16)v);
      }
      return;
    }
    if (op == "RESERVE" || op == ".RESERVE") { int v = 0; std::string lab; if (!number(rest, v, lab) || !lab.empty() || v < 0) { err("RESERVE wants a number"); return; } out.words.insert(out.words.end(), (size_t)v, 0); return; }
    const std::vector<std::string> as = args(rest);
    if (auto it = BASIC.find(op); it != BASIC.end()) {
      if (as.size() != 2) { err(op + " wants two operands: " + op + " b, a"); return; }
      const Opnd a = operand(as[1], true), b = operand(as[0], false);
      if (a.bad) { err(a.why); return; }
      if (b.bad) { err(b.why); return; }
      out.words.push_back((u16)(it->second | (b.code << 5) | (a.code << 10)));
      emitWord(a); emitWord(b);   // (a's word comes first)
      return;
    }
    if (auto it = SPECIAL.find(op); it != SPECIAL.end()) {
      if (as.size() != 1) { err(op + " wants one operand"); return; }
      const Opnd a = operand(as[0], true);
      if (a.bad) { err(a.why); return; }
      out.words.push_back((u16)((it->second << 5) | (a.code << 10)));
      emitWord(a);
      return;
    }
    err("no such instruction: " + op);
  }
  void addLabel(const std::string& n) {
    if (n.empty()) return;
    if (labels.count(upper(n))) { err("the label " + n + " is there twice"); return; }
    labels[upper(n)] = (int)out.words.size();
    out.labels.push_back({n, (u16)out.words.size()});
  }
};

}  // namespace

ShipAsm shipAssemble(const std::string& source) {
  Asm A;
  size_t at = 0;
  while (at <= source.size()) {
    size_t n = source.find('\n', at);
    if (n == std::string::npos) n = source.size();
    A.line++;
    A.lineOf(source.substr(at, n - at));
    at = n + 1;
    if (A.out.words.size() > 0x10000) { A.err("the program is bigger than the memory"); break; }
  }
  for (const auto& f : A.fixes) {
    auto it = A.labels.find(upper(f.label));
    if (it == A.labels.end()) { A.out.errors.push_back({f.line, "no label called " + f.label}); continue; }
    A.out.words[f.at] = (u16)(it->second + f.add);
  }
  return A.out;
}

} // namespace dq
