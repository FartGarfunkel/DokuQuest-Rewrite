// sim/skilltree.h — the four path trees in data/skilltree.json (Knight, Ranger, Rogue, Mage): a start, three arms of six
// ending in a capstone, a sprig of three off each arm and a mastery road of four past each capstone (forty nodes a tree).
// Points come from your skills (one at every tenth level of each: sim/progression.h) and your deeds (sim/deeds.h); the
// start of your Path's tree is free. You learn a tree's starting node first, then any node joined to one you have. A
// tree's limits (its tags) cap how many of a kind: one capstone at first, a second and third as the tree fills. One tree
// at a time, until TREE_SECOND_PATH_AT of its nodes are learnt: then another may be begun. What you've learnt adds to your attributes:
// treeAttr(p, "health") the flat bonus, treeAttrPct(p, "damage") the percentage (0.1 = +10%).
// Saved in the player's stats "tree": {"nodes": [ids]}.
#pragma once
#include "common/common.h"
#include "common/fs.h"
#include <string>
#include <vector>

namespace dq {
class Player;

struct TreeNode {
  std::string id, title, desc, col;
  float x = 0, y = 0; int size = 0; bool start = false;
  std::vector<std::string> links, oneWay, tags;
  struct Bonus { std::string attr; float v = 0; bool pct = false; };
  std::vector<Bonus> bonus;
};
struct SkillTree { std::string key, name; std::vector<TreeNode> nodes; json limits; int find(const std::string& id) const; };

const std::vector<SkillTree>& skillTrees();          // empty without data/skilltree.json
int treePointsEarned(const Player& p);
int treePointsSpent(const Player& p);
bool treeHas(const Player& p, const std::string& id);
constexpr int TREE_SECOND_PATH_AT = 24;                // another tree's start opens once this many nodes of each tree you began are learnt
int treeLearntIn(const Player& p, const SkillTree& t); // how many of this tree's nodes you have
// can it be learnt now (a point free, joined to one you have or a start, within its tree's limits): "" if so, else why not
std::string treeWhyNot(const Player& p, const SkillTree& t, const TreeNode& n);
bool treeLearn(Player& p, const std::string& tree, const std::string& id);
void treeReset(Player& p);
int treeSanitise(Player& p);   // drop learnt ids the current trees do not have; how many dropped
std::string treeNodeGainLine(const TreeNode& n);   // toast when learnt: title, or "Learnt"
float treeAttr(const Player& p, const std::string& attr);      // flat
float treeAttrPct(const Player& p, const std::string& attr);   // fraction
// the keys of what you've learnt (and stats "attrBonus") that start with `prefix`, the prefix cut off: "grant_spell." -> the
// spells the trees grant (sim/magic.cpp knownSpells)
std::vector<std::string> treeGrants(const Player& p, const std::string& prefix);
} // namespace dq
