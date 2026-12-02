// common/part_tree.h — part trees: one way to describe anything built from swappable parts (a plant, a rock, a creature,
// a ship's modules, a multitool, a building's pieces), and one picker (docs/superpowers/specs/2026-12-01-procgen-design.md,
// step 1). A tree is slots; a slot lists variants; a variant may open child slots of its own, or nest another tree (ref).
// One seeded pick per slot gives one object. Each slot picks from hash(seed, the slot's own path), so changing one slot
// (adding a variant, a child) never reshuffles the others. The picker returns the chosen variants' ids by path: that is
// what a save keeps (by name, never by list position), and handing them back as fixed picks rebuilds the same thing.
//
// Data: data/parts/<family>.json, {"_doc": ..., "trees": {"<name>": TREE}}; a tree's key is "<family>/<name>" (the file's
// name is the family unless it says "family"). The same shape can be read from any JSON (partTreeFromJson) for data that
// lives elsewhere (a ship module's variants).
//
//   TREE    = {"kit": "strider", "rig": "quad", "version": 1,
//              "slots": [SLOT...],
//              "ranges": {"scale": [0.8, 1.2], ...},          (numbers picked once for the whole thing; RANGE below)
//              ...anything else the family's builder reads ("sliders", "paint", "lod"...): kept as `extra`}
//   SLOT    = {"slot": "head", "count": [1, 3] (optional: how many of it, each picked on its own; default 1),
//              "variants": [VARIANT...]}
//   VARIANT = {"id": "snout",                                (unique in its slot; "none" is the usual empty choice)
//              "mesh": "head_snout",                         (the piece the builder draws; LODs belong to the mesh)
//              "weight": 1,                                  (default 1)
//              "rare": true,                                 (weight 0.1 unless "weight" is given: 1 in 10)
//              "when": {"diet": ["grazer", "hunter"]},       (only where the context's tag is one of these; a context
//                                                             without the tag doesn't filter)
//              "params": {...},                              (free data for the builder: a module's measures)
//              "ranges": {"length": [2, 5]},                 (numbers picked for this part when it's chosen)
//              "slots": [SLOT...],                           (child slots, opened when this variant is chosen)
//              "ref": "plant/fern"}                          (or: another tree, picked whole under this part)
//   RANGE   = [lo, hi]  |  {"min": lo, "max": hi, "int": true, "curve": "even" | "max_uncommon" | "max_rare" |
//              "max_super_rare" | "min_uncommon" | "min_rare" | "min_super_rare"}   (how often the top or bottom comes up)
//
// Paths: a top slot's path is its name ("head"); a chosen variant's path is "<slot path>=<id>" ("head=snout"); a child
// slot's is "<variant path>/<name>" ("head=snout/crest"); a counted slot's copies are "<path>#<i>" ("branch#0"); a ref's
// slots go under its variant's path and "ref" ("trunk=oak/ref/leaf"). Ranges are picked from "<path>:<name>"
// ("head=snout:length", ":scale" for the tree's own; a ref's own as "trunk=oak/ref:scale", kept in the pick's values).
// Ids hold no '=' or '/'.
#pragma once
#include "common/common.h"
#include "common/fs.h"
#include <map>
#include <string>
#include <vector>

namespace dq {

struct PartRange {
  float lo = 0, hi = 0;
  bool integer = false;
  int curve = 0;   // 0 even; 2, 3, 5: the top is uncommon, rare, super-rare; -2, -3, -5: the bottom is
};

struct PartSlot;
struct PartVariant {
  std::string id, mesh, ref;
  float weight = 1;
  bool rare = false;
  std::map<std::string, std::vector<std::string>> when;
  json params;
  std::map<std::string, PartRange> ranges;
  std::vector<PartSlot> slots;
};

struct PartSlot {
  std::string name;
  int countMin = 1, countMax = 1;
  std::vector<PartVariant> variants;
};

struct PartTree {
  std::string key, kit, rig;
  int version = 1;
  std::vector<PartSlot> slots;
  std::map<std::string, PartRange> ranges;
  json extra = json::object();   // the family's own fields (sliders, paint, lod...)
};

// what the picker is told: the context's tags (diet: grazer; domain: air) and picks fixed by hand ({path: id}: a bought
// part, a hand-made species, a save's stored picks)
struct PickContext {
  std::map<std::string, std::string> tags;
  json fixed = json::object();
};

struct PartChoice {
  std::string path;              // the chosen variant's path ("head=snout")
  std::string slot, id, mesh;    // its slot's name, its id, its mesh
  int depth = 0;                 // 0: a top slot's
  const PartVariant* variant = nullptr;   // (points into the tree: valid while the tree is)
  std::map<std::string, float> values;    // its ranges, picked
};

struct PartPick {
  std::string tree;
  u64 seed = 0;
  std::vector<PartChoice> parts;            // in the tree's order, parents before their children
  std::map<std::string, float> values;      // the tree's own ranges, picked (a ref's as "<its path>/ref:<name>")
  std::map<std::string, int> counts;        // a counted slot's copies, by its path
  json ids() const;                         // {path of each slot: id chosen; "<counted slot>#": its count}: what a save keeps
  const PartChoice* find(const std::string& slotPath) const;   // the choice made in that slot ("head", "head=snout/crest")
  const PartChoice* bySlot(const std::string& slotName) const; // the first choice in a slot of that name, anywhere
  std::string signature() const;            // the ids in order, one string (to tell picks apart)
};

// the trees in data/parts/ (loaded once; thread-safe after)
const PartTree* partTree(const std::string& key);
std::vector<std::string> partTreeKeys(const std::string& family = "");
// a tree from JSON (TREE above); false and why, when it doesn't hold together
bool partTreeFromJson(const std::string& key, const json& j, PartTree& out, std::string* why = nullptr);
// a tree added by code (a mod's kit, a test): call while loading, before any generator runs (the library isn't locked)
void addPartTree(PartTree t);
// what's wrong with a tree ("" none): ids unique in each slot, weights not negative, refs that exist, ranges in order
std::string partTreeProblem(const PartTree& t);

// one object: every slot picked from hash(seed, its path)
PartPick pickParts(const PartTree& t, u64 seed, const PickContext& ctx = {});
// a range's value from a seed (the picker's own rule; for numbers picked outside a tree)
float pickRange(const PartRange& r, u64 seed);
bool partRangeFromJson(const json& j, PartRange& out);
// how many different objects the tree makes (a counted slot's copies each count; refs multiply); for tests and sheets
double partCombinations(const PartTree& t, const PickContext& ctx = {});

}  // namespace dq
