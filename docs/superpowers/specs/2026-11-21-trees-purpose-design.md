# Trees have a purpose — design

Date: 2026-11-21. Status: chosen from the session (plan and start working). Bleed meter out.

## Intent

The fourteen skills, six stats, and four talent trees already apply. They feel cancelled because a new creature takes its level from the party's skills at the same rate those skills make you stronger. Spending a tree then does not pull you ahead of the land.

Success: the same skills, with a spent tree, kill a same-level ghoul faster and last longer than an empty tree. A new creature is weaker relative to you than it is today. Learning a node and earning a talent point are named out loud.

## Why it feels useless today

`playerCombatLevel` is `totalLevel / 8`. Eight skill levels is one creature level (+8% health). Tree points come one every three skill levels, so the land eats the tree as you earn it. `progressMobLevels` exists and is unused; the comment in `mobLevelUpdate` says progress only scales loot.

The 30/60/90 skill perks, `talentOnHit`, arrow return, granted spells, and the TALENTS table are already wired. `data/local_models/skilltree.json` is not rewritten. Bleed-on-hit from `bleed_chance` stays; a stacking bleed meter does not land.

Two different "combat levels" already exist and stay distinct:

- `combatLevel` in `sim/villager_quests.cpp`: melee + defence + the better of archery or magic. Paths open at 20. The character sheet's "Combat N" is this.
- `playerCombatLevel` in `sim/combat_rpg.cpp`: what a creature measures you by. This is the one that changes.

## Approaches

1. **Slow the match** (chosen). `playerCombatLevel = max(1, totalLevel / 12 + progressMobLevels(progressTier))`. Trees, stats, and gear do not raise the land. Existing `lvlSet` creatures keep the level they already rolled.
2. Combat-skills-only land level. Gathering would stop raising ghouls. Bigger meaning change; not this pass.
3. Rewrite node values in `skilltree.json`. Forbidden.
4. HUD only. The numbers would still cancel.

Rejected elsewhere: distance-scaled health, a bleed weapon meter, other-game names, retuning boss cap 0.08 / parry 0.18 / shield keep 0.35 / 1.75 stagger.

## What changes

- New creatures match more slowly. Progress adds at most `MOB_TIER_MAX` (4) on top.
- A spent tree (via `attrBonus` in tests, real nodes in play) beats a ghoul of that new land level.
- Skill-up toasts a talent point when `totalLevel / 3` ticks, the same way it already toasts a stat point.
- Learning a node (not a tree start, which already speaks) toasts the node's title.
- The tree book's right page shows "Creatures measure you at Lv N" from `playerCombatLevel`.
- Help book: one sentence that the tree is how you pull ahead of the land.

## Non-goals

No bleed meter. No `skilltree.json` rewrite. No change to `combatLevel` or path-at-20. No parry, mace, or animation in these commits. Unrelated dirty files stay unstaged.
