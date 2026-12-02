// core/tech_modules.h — the rolled tech upgrades and the multitool (data/space/tech_modules.json and data/parts/multitool.json,
// written by tools/port/multitools.py). Gear is how you grow stronger: no skill trees, only better tools, suits and ships.
//
// An upgrade module is a template and a seed, stored as one id "<template>#<seed>" ("beam_b#04821"). The template (a
// family and a class C/B/A/S: "beam_b" is a B-class beam upgrade) says which stats it may roll, each stat's range and how
// often its good end comes up, and how many stats a module rolls; the seed rolls them. So the id alone is the module: it
// rolls the same every time, on every machine, and a save keeps only the id. Three kinds, for three things: the multitool
// (beam, lens, bolt, shaper, cell), the suit (jet, life, breather, thermal, insulation, hazard, shield, stride) and the ship
// (pulse, launch, hold). As an item a module is a tool_upgrade, suit_upgrade or ship_upgrade carrying its id (tag "tm").
// Multipliers multiply together (two +10% mining modules: x1.21); additions add.
//
// A multitool is a seed, a class and a mark, and the modules fitted to it (its stack's tag "mt": {s, c, mk, mods, ch, md}):
//   the seed picks its shape (data/parts/multitool.json: frame, barrel, stock, screen, clip, side kit, grip; the finer
//   frames and barrels only on the better classes) and its class bonus within the class's range (damage, mining, scanning);
//   the class (C, B, A, S) sets that range and the module slots (2 to 5); the mark (Mk1-5) the beam's dig tier and speed, its
//   reach, how long it runs before it overheats and how long it takes to cool, its store of charge, the bolt's damage, the
//   scanner's reach and the terrain tool's radius. "ch" is the charge left in it (missing: full), "md" the mode it's in.
// Its numbers are the mark's times the class bonus times its modules, every one listed with where it came from.
#pragma once
#include "core/itemstack.h"
#include "common/part_tree.h"
#include <map>
#include <string>
#include <vector>

namespace dq {

enum TechClass : int { CLS_C, CLS_B, CLS_A, CLS_S };
char techClassLetter(int cls);         // 'C' ..
int techClassOf(char letter);          // -1: not a class

struct TechStatDef { std::string key, name, op, better, unit; };   // op "mul" | "add"; better "high" | "low"
const TechStatDef* techStat(const std::string& key);

struct TechTemplate {
  std::string key, family, target, name, does;   // "beam_b", "beam", "tool", "Beam Upgrade"
  int cls = 0;
  PartRange n;                                   // how many stats a module rolls
  struct Stat { std::string stat; PartRange r; bool always = false; };
  std::vector<Stat> stats;
};
const TechTemplate* techTemplate(const std::string& key);
// the templates for a target ("tool", "suit", "ship"; "" all), of one family ("" any)
std::vector<const TechTemplate*> techTemplates(const std::string& target = "", const std::string& family = "");

struct TechRoll {
  std::string id, tmpl, family, target, name;
  int cls = 0; u32 seed = 0;
  std::vector<std::pair<std::string, float>> stats;   // in the template's order
  bool ok() const { return !tmpl.empty(); }
  float get(const std::string& stat, float def) const { for (auto& [k, v] : stats) if (k == stat) return v; return def; }
};
std::string techModuleId(const std::string& tmpl, u32 seed);          // "beam_b#04821" (the seed's last five digits)
bool parseTechModuleId(const std::string& id, std::string& tmpl, u32& seed);
TechRoll rollTechModule(const std::string& id);                       // !ok(): not a module
std::string techModuleName(const TechRoll& r);                         // "Beam Upgrade (B)"
std::string techModuleLine(const TechRoll& r);                         // "Mining speed +8%, Heat capacity +12%"
std::string techStatText(const std::string& stat, float v);            // one stat's part: "+8%", "-12 C", "+2"
ItemStack techModuleStack(const std::string& id);                     // the item that carries it
std::string techModuleOf(const ItemStack& s);                          // its id ("": not a module)

// the class of a find or a shop's line by how rich the system is (0 poor, 1 average, 2 rich; data "wealthOdds")
int rollTechClass(u64 seed, int wealth);
// a module for that target: a family picked from the seed, its class by the wealth
std::string rollTechModuleId(u64 seed, const std::string& target, int wealth);
// what modules add up to for one target (the others' skipped): multipliers multiplied, additions added
std::map<std::string, float> techSums(const std::vector<std::string>& ids, const std::string& target);

// ---- the multitool ------------------------------------------------------------------------------------------------------
struct MtMode { std::string key, name, does; };
const std::vector<MtMode>& multitoolModes();      // laser, scan, terrain, bolt, weld
float batteryCharge();                            // what a battery puts in
int multitoolSlots(int cls);
int shipTechSlots();

struct MultitoolSpec {
  u32 seed = 0; int cls = CLS_C; int mk = 1;
  std::vector<std::string> mods;
  float charge = -1;   // -1: full
  int mode = 0;
};
bool isMultitool(const ItemStack& s);
MultitoolSpec multitoolSpec(const ItemStack& s);   // an untagged one: seed 0, C, Mk1
void setMultitoolSpec(ItemStack& s, const MultitoolSpec& m);
ItemStack makeMultitool(u32 seed, int cls, int mk);
ItemStack rollMultitool(u64 seed, int wealth, int mk);   // its class by the wealth
std::string multitoolName(const ItemStack& s);           // "Multitool (A-class, Mk2)"

struct MtSource { std::string from; float v = 0; char op = '*'; };   // a part of a stat: the mark's, the class's, a module's
struct MultitoolStats {
  int tier = 3, mk = 1, cls = CLS_C, slots = 2;
  float speed = 6, reach = 6, heatTime = 6, coolTime = 3, chargeMax = 100, drain = 2.5f;
  float boltDmg = 4, boltRate = 3, clip = 10, scan = 24, shape = 1.6f;
  float bonusDmg = 0, bonusMine = 0, bonusScan = 0;   // the class's bonuses (fractions)
  std::map<std::string, std::vector<MtSource>> src;   // by stat: mine, heat, drain, cool, scan, dmg, rate, clip, shape, charge
};
MultitoolStats multitoolStats(const MultitoolSpec& m);
float multitoolCharge(const ItemStack& s);              // the charge in it now
void setMultitoolCharge(ItemStack& s, float charge);   // (clamped to its store)
std::string multitoolModelKey(const ItemStack& s);      // "mt:<seed>:<class letter>:<mk>"
bool parseMultitoolModelKey(const std::string& key, u32& seed, int& cls, int& mk);
PartPick multitoolParts(u32 seed, int cls);             // its shape (the part tree "multitool/multitool", tag cls)

// fitting at the bench: "" when it fits (a multitool's module, a free slot, not one of the same id), else why not
std::string fitModuleProblem(const ItemStack& tool, const std::string& moduleId);
bool fitModule(ItemStack& tool, const std::string& moduleId);
std::string takeModule(ItemStack& tool, int index);    // the id taken out ("" none)

} // namespace dq
