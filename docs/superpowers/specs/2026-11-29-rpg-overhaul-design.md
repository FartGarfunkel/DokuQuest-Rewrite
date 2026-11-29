# The long road, re-paced — RPG overhaul design

Date: 2026-11-29. Written overnight for the owner, who was asleep: every decision made on their behalf is marked
**CALL** and listed again at the end. Request, in their words: "in a hour or half hour a player has all skills. we need to
expand it and make it well balanced and more rewarding ... a true working rpg and magic system that makes more sense
than what i have, so my tools weapons and armor magic and all makes sense."

## What was wrong (measured)

`tools/test_pace.cpp` plays a scripted hour of ordinary mixed play (300 stone and the ores of your depth, 180 spade
blocks, 90 logs, 40 crops, 6 fish, 30 melee kills, 8 bow kills, 50 casts, 80 points of harm taken, 30 ingots, 16 meals, 5
metal pieces, a little taming, exploring, brewing from hour four) through the game's own experience hooks, hour after
hour. Before this work (`build/scratch/pace_before.txt`):

| played | talent points | of one tree (17 takeable) | skill perks held (of 42) |
|---|---|---|---|
| 0 min | 4 | 24% | 0 |
| 30 min | 16 | 94% | 0 |
| 1 h | 24 | 141% | 0 |
| 5 h | 70 | 412% | 1 |
| 20 h | 131 | every tree twice | 5 |
| 300 h | 200 (capped) | — | 19 |

Three faults, pulling opposite ways:

1. **The tree was free.** A point came every 3 total skill levels, and the first levels of fourteen skills cost almost
   nothing (level 2 at 83 experience). A new character had four points before touching anything, and the whole of its
   tree inside the first half hour. That is the owner's "all skills in half an hour", exactly.
2. **The trees were tiny.** Nineteen nodes, one capstone, one tree at a time: seventeen things to buy, ever.
3. **The skills' own rewards were out of reach.** Perks only at 30 / 60 / 90 on the original's curve (99 at 13 million):
   no perk in the first three hours, a third of them never in 300.

And the pieces did not talk to each other: tools, weapons, armour and staffs each had a tier, but only one rule tied
skill to gear (heavy iron weapons want Melee 15); plate cost a caster nothing; a school's level did almost nothing.

## The pace we want

- First minutes: skills tick up fast (they still do: that part felt right).
- Hour 1–2: the first talent points and the first perks.
- About five hours: a first specialisation: one arm of a tree to its capstone.
- Tens of hours: one tree mastered.
- A hundred hours: still well short of everything. Everything is for a long, dedicated game.

After (`build/test_pace`, the same script):

| played | talent points | of one tree (40) | of all (160) | perks (of 70) | best skill |
|---|---|---|---|---|---|
| 0 | 0 | 0% | 0% | 0 | 1 |
| 30 min | 1 | 3% | 1% | 0 | 10 |
| 1 h | 2 | 5% | 1% | 0 | 13 |
| 2 h | 4 | 10% | 3% | 2 | 18 |
| 5 h | 12 | 30% | 8% | 5 | 25 |
| 10 h | 20 | 50% | 13% | 12 | 34 |
| 20 h | 28 | 70% | 18% | 18 | 45 |
| 40 h | 39 | 98% | 24% | 24 | 60 |
| 100 h | 54 | 135% | 34% | 33 | 85 |
| 300 h | 80 | 200% | 50% | 47 | 99 |

An hour given to a single skill takes it to about 21–26 (it was 25–32). A Path (combat level 20, unchanged) opens at
about five hours of ordinary play: the class and the first arm arrive together.

## 1. The curve (sim/progression.h)

`xp(L) = 100 (L-1) + 22000 ((L-1)/29)^3.32`: level 2 at 100, 10 at 1,352, 30 at 24,900, 60 at 238,000, 99 at 1,263,000.
Against the original's: a little slower through the first fifty (so the early game lasts), far kinder past sixty (so 60,
90 and 99 are a long game's work instead of unreachable). **CALL**: the original's curve is the source of truth for the
port, and this replaces it; its table stays in `data/magic.json` and is used to convert older saves.

## 2. Talent points

One at every tenth level of every skill (10 … 90) and one at 99: ten a skill, 140 in all, plus the deeds' (chapters,
hard achievements) as before. No points for existing: a new character has none. Every skill matters to your tree, and
each "…0" is an event with its own toast. The old cap of 200 goes: 140 + deeds is under the 160 nodes, so the skills
alone never buy everything. **CALL**: this formula over a slower "every N total levels" — it rewards breadth without
letting the cheap first levels pay for a tree.

Stat points: still one per 5 skill levels, but only for levels *gained* (a new character had 2 for free). 274 at the top.

## 3. The trees (data/skilltree.json, written by tools/write_path_trees.py)

Still the four Path trees, still the Y, still fat nodes with plain words, every old node kept with its id. Each arm grows:

- a **sprig** of three off its fourth node: a technique rather than a number (finish the weakened, a surer guard, a kill
  that feeds you; the long shot, a soft landing, the angler; the knife in the dark, a cheap roll; the wild surge, the
  mana skin, the green word);
- a **mastery road** of four past its capstone, ending in a Mastery node, several of which teach a spell (Haste, the
  spirit wolf, Invisibility, Chain Lightning, Ward, Regrowth).

Forty nodes a tree, 160 in all. Rules:

- **Capstones**: one at first (as before); the second opens once 20 of that tree's nodes are learnt, the third at 32.
  **CALL**: the 21 November design said one capstone per character; with trees meant to last tens of hours a single
  capstone would leave most of a tree dead. The first choice is still a real one for a long while.
- **A second tree** may be begun once 24 nodes of every tree you have begun are learnt. **CALL**: that design also said
  "no second class". It stays true for the first tens of hours; after that a long game needs somewhere for its points
  to go, and "everything only for a dedicated long game" needs everything to be reachable.
- New attributes, each a rule in `sim/balance.h` with a cap: `execute`, `first_strike`, `backstab`, `far_shot`, `guard`,
  `parry`, `roll_cost`, `fall_soft`, `regen`, `kill_heal`, `kill_stamina`, `kill_mana`, `spell_crit`, `spell_cost`,
  `mana_shield`, `burden`. **CALL**: `regen` shortens the 4-second wait between health points for those who buy it; the
  rule itself (1 HP / 4 s, no hunger, food heals) is untouched for everyone else.

## 4. Perks

The original's fourteen skills keep their three perks at 30 / 60 / 90. Ours are added at **15** (the first hour or two)
and **45** (the long middle between 30 and 60): seventy in all. Mostly things you notice rather than percentages:
Meditation (crouch and be still: mana returns twice as fast), Sure Step (short falls don't hurt), Follow Through (a kill
gives breath back), Riposte (a parry costs no stamina), Sifter, Seed Saver, Kindling, Clean Line, Warm Belly (eating clears poison), Second Sight (a
discovery fills your stamina), Worn In, Sound Work... The full list with numbers: `sim/progression.cpp`,
`sim/balance.h`.

**Two skills that lagged.** Defence stood at 9 after five ordinary hours and Taming at 27 after three hundred. Defence now
earns 6 experience per point of harm taken (was 3) — it governs what armour asks, so it has to keep up — and Taming's
work (taming, breeding, riding, care) is worth double. **CALL**.

## 5. One model for tools, weapons, armour and magic (sim/gear_model.h)

**The ladder.** Everything sits on the rungs the pickaxes already climb: wood and gold 1; stone, flint, copper 2; bronze,
iron, silver 3; steel, diamond and the gems 4; mithril, cinderite 5; adamantite 6. Rungs 1–2 ask nothing; rung 3 asks
level 10, rung 4 level 25, rung 5 level 40, rung 6 level 55 — of the skill that governs the piece:

| piece | skill |
|---|---|
| pickaxe | Mining |
| axe at work | Woodcutting |
| shovel | Excavation |
| hoe | Farming |
| anything swung at a foe | Melee |
| armour | Defence |
| staff | Magic (apprentice: none; gem staffs 15; mithril 40; the rift staff 55) |

**Handling.** Nothing is locked. Under the level a piece is *Unfamiliar*: a tool works 15% slower, a weapon strikes 10%
softer, a staff gives 10% less, armour sits a little heavier. At the level it is *Practised*: its own numbers. Twenty
levels past (or level 20 for the pieces that ask nothing) it is *Mastered*: +10% work, +5% blow or power. The tooltip
says what a piece asks. **CALL**: soft handling instead of hard gates — the existing gate (heavy iron weapons want
Melee 15) is left as it was.

The strongest must not get stronger: the fight table in `test_balance` already has adamantite-at-99 against an elite at
the edge of its band. So the Melee skill's own share of a blow is 14% at 99 (it was 20%) with mastery's 5% on top: the
same blow at the top as before, a little less on the way there for a weapon you are not yet up to. For the same
reason the Melee 45 perk is Riposte (a parry costs no stamina), not more damage: a first draft that added damage
(a harder first blow) pushed that fight out of its band about one run in five and was dropped.

**Burden.** Armour that turns more aside weighs more: burden = (armour points worn − 7) / 18, from 0 to 1. Leather and
robes weigh nothing; iron 0.44; steel 0.67; adamantite 1.0; mithril counts half (0.22: better than iron and lighter).
At burden 1: spells cost 50% more mana, mana returns 30% slower, stamina returns 20% slower, a roll costs 30% more.
Defence carries up to half of it (at 99), Worn In (Defence 45) a fifth more, the trees' `burden` talents the rest
(the Knight's guard road; the Mage's War Caster). So: robes for a caster, leather for a rogue, plate for the one who
trained to wear it — and a battle-mage in plate is a build you pay for, not a free lunch.

**Magic, three layers that now each mean something.**
- *Magic* (the skill): the size of the well (20 + level/2 mana), which tomes you can learn, overall power.
- *Attunement* (each school's own level, grown by casting in it): its spells hit harder as before, and now cost up to a
  quarter less mana. The spellbook says so under each school.
- *Rank* (each spell's own I–X): unchanged.
- Mana price of a cast = spell × the hand's share × rank × armour's burden × attunement × the trees' thrift.

## Older saves and multiplayer

- A save without `stats.rpgv` is moved once on load: each skill's and school's experience to the same level and the same
  share of the way to the next on the new curve. Learnt nodes stay learnt; what they cost past what the skills give now
  is kept as that save's own "legacy" points, so nobody loses anything and new points still arrive at the new pace.
  **CALL**: grandfather rather than refund-and-relearn.
- Nothing new travels over the network (a player's `stats` already do), but the same numbers now mean different levels,
  so `PROTO` is 5: an older game and this one are told to update rather than disagree.
- Known gap: the trees' kill rewards (`kill_heal`, `kill_stamina`, `kill_mana`) are given where the creature dies (the
  host), like the Knight's Warlord before them; for a guest the health follows the existing path, the stamina and mana
  were not verified in a joined world.

## Tests

`tools/test_pace.cpp` (the hours, against the table above), `tools/test_rpg.cpp` (curve, older saves, points, tree
rules, each of our 28 perks, each of the 16 new attributes and its cap, the ladder, burden, attunement, save / load).
Pinned numbers changed on purpose: `test_magic` (the curve's three sample points; the Knight tree's size; taming chance
now has Kind Hand), `test_balance` (277 → 274 stat points; the talent-point toast), `test_progression` (the deeds test's
base counts).

## Every call made for the owner

1. Replace the original's skill curve (kinder top, slightly slower start).
2. Talent points from every tenth level of each skill; none for a new character; no 200 cap.
3. Stat points only for levels gained (2 fewer at the very start).
4. Trees grown from 19 to 40 nodes with sprigs and mastery roads; sixteen new attributes.
5. A second and third capstone as a tree fills (was: one, ever).
6. A second tree after 24 nodes of the first (was: never).
7. Twenty-eight new perks at 15 and 45.
8. `regen` talents may shorten the 4-second health tick for those who buy them.
9. Soft handling (unfamiliar / practised / mastered) on one ladder, not hard gates.
10. Armour burden on spells, mana, stamina and rolls; mithril weighs half.
11. Attunement lowers a school's mana cost.
12. Older saves grandfathered with legacy points.
13. `PROTO` raised to 5.
14. Defence experience doubled (6 per point of harm), Taming's work doubled.
15. Outside the brief: a crash fix in the melee hit loop (the level's entity list grew under it when a blow spawned
    drops; the gameplay test crashed about one run in three on the base branch too), and a limp left over from the
    melee test that failed the walking-speed check now and then.

## Left for later

- Perks at 75 (the gap between 60 and 90), and a fifth, craft-and-gather tree.
- A character sheet line that shows handling for what you hold (the tooltip shows what a piece asks, not yet how *you*
  handle it; the tree page shows your burden).
- Kill rewards for guests (above); a played pass by the owner on the numbers.
