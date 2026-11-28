# Trees have a purpose — implementation plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Creatures stop matching the player one-for-one with skill total, so a spent talent tree pulls you ahead of the land, and spending a node or earning a talent point is named out loud.

**Architecture:** Slow `playerCombatLevel` from `totalLevel / 8` to `totalLevel / 12 + progressMobLevels(progressTier(p))`. Trees, stats, and gear still do not raise that number. Visibility is a talent-point toast, a learn toast, and the land level on the tree page. `combatLevel` (paths, sheet "Combat N") stays as it is.

**Tech Stack:** C++20, headless `test_magic` and `test_balance`.

**Spec:** `docs/superpowers/specs/2026-11-21-trees-purpose-design.md`

## Global Constraints

- Do not push, tag, or release. Branch stays `moving-structures`. Commit prefix `[claude] `.
- Do not rewrite `data/local_models/skilltree.json` or reimport the trees.
- Do not add a bleed weapon meter. Existing `bleed_chance` on-hit stays.
- Do not retune `BOSS_CAP_FRAC` (0.08), `PARRY_WINDOW` (0.18), shield keep 0.35, or the 1.75 stagger multiplier.
- Do not change `combatLevel` in `src/sim/villager_quests.cpp` or the path-at-20 gate.
- No names of other games in game files, comments, or notes that ship.
- Do not commit `src/sim/player.cpp`, dragon files, `src/render/char_anim.cpp`, `src/render/char_layer.cpp`, mace physics, or `third_party`.
- `src/sim/combat_rpg.cpp` already has unrelated uncommitted hunks (parry mash, barbed, school weakness, hurt limbs). Stage only the `playerCombatLevel` body and the `mobLevelUpdate` progress comment. Recipe: write the formula into the working file; copy the file aside; replace the file with `git show HEAD:src/sim/combat_rpg.cpp`; apply the same two formula/comment edits to that HEAD text; `git add src/sim/combat_rpg.cpp`; copy the aside file back so the unrelated hunks remain unstaged in the working tree.
- Work on the live `/home/matt/Documents/DokuQuest-Rewrite-main` checkout. Do not create a git worktree.

## Review Focus

- A player with no deeds and all fourteen skills at 1 stays land level 1 (`14/12 == 1`, `progressMobLevels(0) == 0`).
- `combatLevel` for paths is unchanged; `test_villagers` still expects 23 from melee, defence and archery.
- Creatures with `lvlSet` already true keep the level they rolled. Only new meetings use the slower formula.
- `test_balance` fight bands still pass: that table dresses a player and fights a ghoul of `playerCombatLevel`, so both sides move together.
- Staging `combat_rpg.cpp` must not include parry mash, barbed, `weakSchool`, or `hurtLimbT`.

---

### Task 1: Creatures match slower than the trees grow

**Files:**
- Modify: `src/sim/combat_rpg.cpp` (`playerCombatLevel`, the unused-progress comment in `mobLevelUpdate`)
- Modify: `src/sim/combat_rpg.h` (the comment on `playerCombatLevel`)
- Modify: `tools/test_magic.cpp` (the `/ 8` pin around the creature-levels block)
- Modify: `tools/test_balance.cpp` (a spent-tree fight pin after the fight table)

**Interfaces:**
- Consumes: `int totalLevel(const Player&)`, `int progressTier(const Player&)`, `int progressMobLevels(int tier)` already in `sim/skills.h` and `sim/balance.h`
- Produces: `int playerCombatLevel(const Player& p)` returns `std::max(1, totalLevel(p) / 12 + progressMobLevels(progressTier(p)))`

- [ ] **Step 1: Write the failing tests**

In `tools/test_magic.cpp`, in the creature-levels block that currently checks `L == 14 * 20 / 8`, replace that assertion with:

```
const int want = 14 * 20 / 12 + progressMobLevels(progressTier(p));
check(L == want, "all fourteen skills at 20: combat level " + std::to_string(L));
check(L < 14 * 20 / 8, "the land trails a matching-every-eight-levels formula (" + std::to_string(L) + ")");
```

In `tools/test_balance.cpp`, after the fight-table `check(bandsOk, ...)` and before the "never immune" block, add a pin that uses the existing `fight` helper. `dress` does not clear `attrBonus`, so the bonus survives both TTK and TTD trials:

```
dress(p, 1, 25);
const int land = playerCombatLevel(p);
p.stats.erase("attrBonus");
Fight empty = fight(*lv, p, 1, 25, land, false, 6);
p.stats["attrBonus"] = json{{"damage", {2.5f, 0.15f}}, {"health", {5.f, 0.f}}};
Fight spent = fight(*lv, p, 1, 25, land, false, 6);
p.stats.erase("attrBonus");
check(spent.ttk < empty.ttk * 0.85, "a spent tree kills a same-level ghoul faster (" + std::to_string(empty.ttk) + " -> " + std::to_string(spent.ttk) + ")");
check(spent.ttd > empty.ttd, "...and lasts longer (" + std::to_string(empty.ttd) + " -> " + std::to_string(spent.ttd) + ")");
```

- [ ] **Step 2: Run the tests and confirm they fail**

Run: `ninja -C /home/matt/Documents/DokuQuest-Rewrite-main/build test_magic test_balance && /home/matt/Documents/DokuQuest-Rewrite-main/build/test_magic && /home/matt/Documents/DokuQuest-Rewrite-main/build/test_balance`

Expected: FAIL on `L == 14 * 20 / 12 + progressMobLevels(...)` (still 35, want 26) and/or `L < 14 * 20 / 8`. The spent-tree pin may already pass because trees already add damage; if it passes on the old formula, keep it — it still pins the purpose. The land-level pin must fail first.

- [ ] **Step 3: Implement the formula**

In `src/sim/combat_rpg.cpp`, change `playerCombatLevel` to:

```
int playerCombatLevel(const Player& p) { return std::max(1, totalLevel(p) / 12 + progressMobLevels(progressTier(p))); }
```

Replace the `mobLevelUpdate` comment `(no extra for progress here: the party's combat level already grows with the skills; progressTier only scales loot)` with `(progress adds at most MOB_TIER_MAX on top of skills/12, so a spent tree still pulls ahead of the land)`.

In `src/sim/combat_rpg.h`, change the `playerCombatLevel` comment from `all your skills' levels / 8` to `all your skills' levels / 12, plus progressMobLevels`.

Do not touch `combatRpgOutgoing`, `BOSS_CAP_FRAC`, parry, or `combatLevel`.

- [ ] **Step 4: Run the tests and confirm they pass**

Run: `ninja -C /home/matt/Documents/DokuQuest-Rewrite-main/build test_magic test_balance && /home/matt/Documents/DokuQuest-Rewrite-main/build/test_magic && /home/matt/Documents/DokuQuest-Rewrite-main/build/test_balance`

Expected: both binaries exit 0. The creature-levels block reports land level 26 for fourteen skills at 20. Fight bands still pass.

- [ ] **Step 5: Commit**

Stage only: `src/sim/combat_rpg.h`, `tools/test_magic.cpp`, `tools/test_balance.cpp`, and the two formula/comment hunks of `src/sim/combat_rpg.cpp` using the Global Constraints recipe so parry mash stays unstaged.

```
git commit -m "[claude] Creatures take their level from skills more slowly"
```

---

### Task 2: Spending a node is named out loud

**Files:**
- Modify: `src/sim/skilltree.h` (declare `treeNodeGainLine`)
- Modify: `src/sim/skilltree.cpp` (define it)
- Modify: `src/ui/skilltree_screen.cpp` (`learn`, and the right page under tree points)
- Modify: `src/sim/skills.cpp` (`skillGain`, next to the existing stat-point toast)
- Modify: `src/ui/help_book.cpp` (the "The skill tree" paragraph)
- Modify: `tools/test_magic.cpp` (gain-line pin in the existing tree block)
- Modify: `tools/test_balance.cpp` (talent-point toast next to the existing stat-point toast)

**Interfaces:**
- Consumes: `treeLearn`, `treePointsEarned` (`totalLevel / 3`), `playerCombatLevel`, `App::toast`, `pathTreeOnStart`
- Produces: `std::string treeNodeGainLine(const TreeNode& n)` returns `n.title` if it is not empty, else `"Learnt"`

- [ ] **Step 1: Write the failing tests**

In `tools/test_magic.cpp`, inside the existing `if (!skillTrees().empty())` tree block, after a successful `treeLearn` of the warrior start is already checked, add a pin that does not need a Level:

```
TreeNode sample; sample.title = "Keen";
check(treeNodeGainLine(sample) == "Keen", "a node's toast is its title");
sample.title.clear();
check(treeNodeGainLine(sample) == "Learnt", "a nameless node still has a line");
```

`treeNodeGainLine` will not exist yet.

In `tools/test_balance.cpp`, in the `[two kinds of level, told apart]` block, after `skillGain(*lv, p, "mining", skillXpFor(5))` and its mining-level check, add:

```
check(fx.heard("a talent point to spend"), "crossing a multiple of 3 total skill levels names a talent point");
```

All skills were zeroed then mining went 1→5 (total 14→18), so `totalLevel / 3` ticks.

- [ ] **Step 2: Run the tests and confirm they fail**

Run: `ninja -C /home/matt/Documents/DokuQuest-Rewrite-main/build test_magic test_balance && /home/matt/Documents/DokuQuest-Rewrite-main/build/test_magic && /home/matt/Documents/DokuQuest-Rewrite-main/build/test_balance`

Expected: FAIL compile on `treeNodeGainLine`, or FAIL the talent-point `heard` check.

- [ ] **Step 3: Implement**

`std::string treeNodeGainLine(const TreeNode& n)` in `src/sim/skilltree.cpp`: `return n.title.empty() ? "Learnt" : n.title;`

In `SkillTreeScreen::learn`, after a successful `treeLearn`: if the node is a start and `a.session && a.session->level`, keep calling `pathTreeOnStart` only (that toast already names the tree). Otherwise call `a.toast(treeNodeGainLine(T.nodes[i]), "good")`. Include nothing new if `App` is already in this file.

On the right page, immediately under the existing `Tree points: %d of %d` line, add:

```
ImGui::TextDisabled("Creatures measure you at Lv %d", playerCombatLevel(*p));
```

`skilltree_screen.cpp` already includes `sim/balance.h`; add `#include "sim/combat_rpg.h"` if `playerCombatLevel` is not visible.

In `skillGain` in `src/sim/skills.cpp`, next to the existing stat-point toast (`totalAfter / bal::STAT_EVERY > totalBefore / bal::STAT_EVERY`), add:

```
if (totalAfter / 3 > totalBefore / 3) lv.fx->message(p.id, "Skill total " + std::to_string(totalAfter) + ": a talent point to spend (Your Path)", "good");
```

Use `/ 3` to match `treePointsEarned`. Do not introduce a new named constant.

In `src/ui/help_book.cpp`, in the paragraph that begins "Every three skill levels is a talent point", append this sentence to that same `{P, ...}` string: ` Creatures take their level from your skills slowly, so the tree is how you pull ahead of the land.`

- [ ] **Step 4: Run the tests and confirm they pass**

Run: `ninja -C /home/matt/Documents/DokuQuest-Rewrite-main/build test_magic test_balance && /home/matt/Documents/DokuQuest-Rewrite-main/build/test_magic && /home/matt/Documents/DokuQuest-Rewrite-main/build/test_balance`

Expected: both exit 0. Talent-point toast heard. `treeNodeGainLine` pins pass.

Then: `ninja -C /home/matt/Documents/DokuQuest-Rewrite-main/build dokuquest`

Expected: `dokuquest` links.

- [ ] **Step 5: Commit**

Stage only this task's files. Do not add `src/sim/player.cpp` or render files.

```
git commit -m "[claude] Talent points and learnt nodes say what they gave you"
```
