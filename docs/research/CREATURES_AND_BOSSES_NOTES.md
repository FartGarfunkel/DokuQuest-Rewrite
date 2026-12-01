# Creatures, bosses, hostile plants and the fragment trail

Research notes asked for on 2026-12-01 for stages 7 and 8 of `docs/PLAN_EXPANSION_ROADMAP.md`. The owner wants many
bosses and mobs for the new planets (the references have lots), alien life and hostile plant life, all in our low-poly
style, and a story that carries the player across the universe: the rift's fragments, each guarded by a boss on a world
somewhere among the stars, the last shard at the centre of the universe. Progress stays a loop: travel to planets and
systems for resources, upgrade the gear and the ship, travel further.

These notes describe what the references contain, in our own words and with their numbers, and propose **our own**
versions. Nothing was copied: no code, data, text or art. Every name proposed is a working name the owner may change.

They build on, and do not repeat:
- `docs/research/GAP_REPORT.md` part 5 (the first alien creature kit, signature creatures per world kind; several of
  those names are kept here and fleshed out) and 2.3 (the planet kinds).
- `docs/research/SPACE_IDEAS_2.md` c.4 and c.5 (hostility tiers H0 to H5, the metal ladder), d.7 and d.8 (jumps, space
  hazards and modest combat).
- `docs/research/SHIP_KIT_NOTES.md` 5 (ores, plants, liquids and creatures by planet kind; the electronics ladder).
- `docs/research/OPEN_SPACE_NOTES.md` 3.12 and 3.13 (the path to the centre, the star-colour ladder) and 5.1 to 5.7
  (weather and storm numbers, hazard events, flora with the first list of hostile plants, creature body plans, size
  classes, health, temperaments).

**Reference games, by description only** (letters A to E as in the earlier notes, F to J new here):

| Letter | Called in these notes | What it gave these notes |
|---|---|---|
| A | the side-on space sandbox | creatures built from parts (body plans, about 50 heads, palettes, a skill per head), the level curves, hand-made monsters in elemental variants, 15 boss fights read from their behaviour trees, the story chain (fragments, a repair crystal, six relics, a final gate), the star-colour danger ladder, thorns and traps |
| B | the planet-crafting game with a backpack | hostile flora by what it does (about a dozen kinds), warning animations, seeds of hazards you can plant, storms |
| C | the voxel space game | a body generator built from bone chains (five skeletons, spikes, horns, skins), size variants, health from size, special behaviours (splitting, rolling, exploding, mimic, electrocuting plant), the darkness story (dust into shards, purify planets, a barrier round a system) |
| D | the side-on dig-and-build game | about 22 bosses with their numbers, summoning, enrage rules, the gates between bosses, invasions and events, new ore seeded after a boss |
| E | the open-space reference | creature archetype tables per biome, odd worlds, nest swarms, the guardian machines with five alert levels and their health, the giant burrower |
| F | the block-world adventure | a war machine in three phases, a boss with an invulnerable feeding phase, crystal outbreaks, harder variants, a creature journal unlocked by kills |
| G | the slow voxel survival game | a chained stone giant, a storm bird, attack tiers against armour tiers, a creature that rings an alarm |
| H | the top-down settlement game | 25 bosses with health at five difficulties, corrupted remixes of earlier bosses for the endgame, tiered portal missions |
| I | the single-player online-style RPG | enrage timers, leashing, damage checks |
| J | the farming game | one body re-coloured per depth band with big stat jumps; mimics that pass for rocks and mushrooms |

Glanced at, little for these subjects: the open-world building game, the voxel farming game, the early voxel survival
prototype, the old space-station alpha (both builds), the animal farming game.

**Folders that look newly complete** (changed on 2026-12-01): A's tree gained its second code project (the server and the
map tool) and its repack tools (13:03 to 13:33); D's content is now unpacked to pictures and sounds (13:22); H's packed
resources are unpacked (12:49); I's game assets are extracted (13:06); J's content is unpacked (13:21); E had a second
unpack round (12:30, notes updated 13:40). B, C, F and G are as they were on 30 November or earlier.

**Units and our numbers.** DokuQuest's player has 20 health (10 hearts) and each heart crystal adds a heart that stays,
up to ten more (40 health). Our bosses today have 100 to 600 health and hit for 5 to 9 (the Lunar Warden: 280 and 7).
Our space creatures today have 1 to 14 health. A's player has 100 health and D's 100 rising to 400 to 500, so **their
health and damage numbers divide by about 5 (A) or 10 to 20 (D) to read as ours**; proposals below are in our numbers.
A's tiles are half our blocks (SHIP_KIT_NOTES); C's and E's units are about our blocks.

---------------------------------------------------------------------------------------------------------------------

## Contents

0. What DokuQuest has: creatures as data, rigs, low-poly shapers, boss brains, worlds, the rift story
1. How the references build creatures: parts, bone chains, archetypes, behaviours, stats by danger, drops
2. Bosses: 42 archetypes by mechanics, their numbers, summoning and arenas, their place in progression
3. Hostile plants, planet hazards, guardian machines and alert levels
4. Progression across the universe: how each reference spreads its goals over worlds and systems
5. Ours: the alien kit, 28 species, 18 hostile plants, hazards, the Custodians, 16 bosses, the fragment trail
6. Twenty steps to build it, tied to the roadmap stages

---------------------------------------------------------------------------------------------------------------------

# 0. What DokuQuest has

## 0.1 A creature is a line of data and a rig

- **`data/mobs.json`** (191 kinds) gives each creature: `model` (a rig in `data/models.json`), `hp`, `w`/`h` (hit box),
  `speed`, `xp`, `damage`, `hostile`, `ai` (`passive`, `predator`, `flyer`, `swimmer`, `neutral`, `amphibian`; most
  have none and are steered by flags), about 90 behaviour flags (`grazer`, `herd`, `pack`, `skittish`, `stalker`,
  `nocturnal`, `climber`, `hopper`, `rams`, `spit`, `ranged`, `curls`, `stings`, `floaty`, `fly`, `school`,
  `fleesSun`, `dayNeutral`, `retaliates`, `protective`, `angersWhenHurt`...), `drops` as `[item, min, max, chance]`,
  `onHit` effects (slow, chill, poison, fire, decay), `element`, `tint` (a colour wash `[r, g, b, strength]`),
  `variantDefs` (looks of their own with weights, labels, habitats and extra drops), `tame`, `mount`, `carry`,
  `boss`/`mini`, `minion`, `kit` (an attack table), `rift` and `spaceLife` (where it belongs).
- **`data/mob_traits.json`** adds the same fields to the imported creatures.
- **`data/models.json`** holds 467 rigs: quad 140, biped 105, pod 59 (the fuselings), bird 30, dragon 24, slime 17, fish
  17, spider 14, segmented 9, squid 6, wisp 6, bat 4, bee 4, frog 4, turtle 3 and a few one-offs. A rig is a tree of
  boxes: each part has a name, a parent, a pivot, a box (`min`/`max` in blocks), pictures per face, a `role` (body,
  head, leg, tail...), a `limb` tag (what can be cut off), a `side` and an `idx`. `sim/creature_rig.cpp` animates every
  rig kind (walks, the life layer, the death crumple) and `registerRigAnim` adds new kinds.
- **The low-poly look** (`assets/creature_lowpoly*.cpp`): a species shaper turns the same boxes into bevelled, tapered
  lofts, tubes and plates painted texel for texel from the part's pictures (`creature_lowpoly_build.h`). Shared helpers
  (`creature_lowpoly_kit.h`): `body`, `head`, `thigh`/`lowerLeg` with hooves, paws or pads, `ear`, `flap`, `coat`, a
  `generic` piece shaped from its box, and **`shapeRest`, which shapes any part not shaped yet by what it is**. So a new
  creature made of standard part roles already comes out in the house style, and a species shaper only adds character.
- **Brains**: `setCreatureHooks(type, hooks)` puts any brain on any kind; `sim/mobai.cpp`, `creature_monsters.cpp`,
  `creature_beasts.cpp` hold the families.
- **Compendium**: `data/compendium.json` has one line per kind; the codex screen shows it.

## 0.2 Bosses today

- **`sim/boss_brains.cpp`**: three fighting styles for our own bosses. *Caster* (keeps its distance, casts arcane,
  frost, flask or arrow shots, blinks away when you close in, blasts you off when you stand on it, calls a few
  servants); *brute* (closes in, swings, charges, leaps or slams, may leave fire); *brood* (pounces, bites, spits webs
  that slow, calls its brood). All: a second phase at half health (faster, harder), a shot at you when you climb out of
  reach, servants capped, no healing by being left.
- **`sim/boss_kit.cpp`**: a data-driven attack table for imported bodies: each move has a clip, a length, the phases
  and ranges (close under 4.5, mid under 11, far) it is used in, a weight, hit windows (start, end, damage, radius,
  all-round or in front), a cooldown, and may leap, teleport, call lightning or summon. Phase two below half health
  with a pause to change.
- **`sim/keepers.cpp`**: a dungeon's or a great place's boss wakes when someone walks into its box, goes back to its
  post if left while nobody watches, and marks the place cleared when killed. The HUD has a boss bar.
- **Space**: `sim/space_life.cpp` wakes **the Lunar Warden** once, when someone comes within 7.5 blocks of the Silent
  Observatory on the Moon (`warden_<body>` flag). It is a brute (charge, leap) that calls three regolith mites, has 280
  health, hits for 7 and drops the **star chart** the jump coil (ship repair 8) needs, moonsilver, emeralds, a heart
  crystal at 50% and an old book.

## 0.3 The worlds creatures live on

- **Home system** (`data/space/bodies.json`): the Moon (realm 5, tier 1, airless rock), Rust (realm 6, tier 2, cold red
  dust world, thin air), Brimstone (realm 7, tier 3, volcanic moon). Life lists: the Moon has regolith mites (caves,
  groups of 2 to 4) and crystal wisps; Rust salt hoppers and dust devils by day, rust crawlers by night and in caves;
  Brimstone magma and sulphur slimes, cinder wisps, ember fuselings at night, a cinder golem in caves.
- **Far systems** (`gen/space_systems.cpp`): six stars in three rings (two per ring), each with two to four worlds made
  from six archetypes (`data/space/archetypes.json`): barren, dust and frost (rings 1 to 3), ember and spore (rings 2
  and 3), garden (ring 3). A world's tier is 2 + ring (3, 4, 5); ring-3 worlds get +1 radiation; nebulite is in every
  ring-3 world and 30% of ring-2 worlds. About three stars in five keep a station. Star kinds: yellow, orange dwarf, red
  dwarf, white, and blue giant (ring 3 only). Realms: far worlds from 32 (`REALM_FAR0 + star × 8 + world`), far stations
  24 to 29; **realm ids 9 to 23 are free** (more home-system bodies will want the low ones).
- **Spawning** (`space_life.cpp`): about one try in three a second per player; a kind picked by weight among those for
  the time of day; placed 20 to 44 blocks away on the surface or in a dark cave hollow; at most 10 round a player;
  taken away past 96 blocks. The far archetypes borrow home creatures (frost fuselings, polar bears, slimes, spiders).
- **Weather** (`bodyStorm`): dust storms on dry thin-air worlds, blizzards on frozen ones; a 600-second cycle, a storm in
  one cycle in three, 200 to 400 seconds long, 60-second ramps.
- **Suits**: Mk 1 patchwork, Mk 2 voidwalker, Mk 3 pathfinder, Mk 4 deepfarer, Mk 5 starborn; modules: air reserve,
  heater, cooler, radiation baffle, shock pads, signal booster, med-gel, spore filter. **Keels**: Mk 1 to Mk 3 (kits from
  the fabricator).

## 0.4 The rift story so far

`sim/rift.cpp`: a rift tears open in the first village square; the keepers of the home world's dungeons drop **Realm
Fragments**; the rift drinks them one at a time and grows bolder; at ten it steadies into a gateway into his realm
(hall after hall, corrupted creatures, him at the end). Beaten, **he tears a way out of his own realm and is through
before you can strike again; the rift seals behind him**. Rift-touched variants already exist (`rift_ghoul`,
`rift_skeleton`, `rift_spider`: a violet tint and `"rift": true`). **The space story starts from that escape.**

## 0.5 What is missing for stages 7 and 8

| Need | State |
|---|---|
| Alien life with its own bodies | 6 space kinds, all re-used home models with a tint; far worlds borrow home animals |
| A way to make many creatures | none: every kind is hand-written in two data files and (for low-poly) a shaper |
| Hostile plants | one stationary plant mob on the old sky islands; nothing on planets |
| Guardian machines | none |
| Bosses on planets | the Lunar Warden only |
| Weak points, armoured parts, vulnerability windows | parts are hit-tested for cutting limbs (`rigHitPart`) but every part takes the same damage |
| Multi-part bosses, worms, rooted bosses | none |
| Story across the stars | none after the home rift seals |
| Gating by drive or suit Mk | the jump coil reaches every far star |

---------------------------------------------------------------------------------------------------------------------

# 1. How the references build creatures

## 1.1 A: parts, palettes and a skill per head

**Body plans and parts.** Every planet gets its own creatures, made from six body plans, each in a small and a large
size: four-legged (48 heads, 19 chests, 18 leg sets, 22 tails), two-legged (34 heads, bodies, arms, 16 tails), flying
(20 heads, bodies, wings), plus small and large swimmers and a bony bird. Four-legged alone gives 48 × 19 × 18 × 22 ≈
360,000 bodies. A part is a picture with parameters:

- **The head decides the special attack.** Each of the 48 heads carries one of about **50 ranged skills**: acid spit,
  fireball, ice shot, a beam burst, a gas belch, a cloud of flies, bone rain, a gravity ball, a rolling rock, a seed
  spit, a sonic wave, a tentacle shot, ink spray, a shard spray and so on. The head also sets the bite and where shots
  leave the mouth.
- **The other parts multiply movement**: weight, walk, run and jump multipliers merged from chest, legs and tail.
- **Base skills by plan**: four-legged ones all charge and pounce; some carry a bubble shield.

**Base numbers** (large four-legged, before level): 75 health, touch damage 15 with knockback 20, walk 6, run 14 tiles a
second, it notices you at 30 tiles, keeps chasing to 50, gives up 2.5 s after losing sight.

**Palettes.** 18 palette files, one per biome kind (garden, forest, desert, savannah, snow, arctic, ice, jungle, ocean,
toxic, alien, magma, volcanic, the ruined city...), each holding about ten **swap sets**. A set maps the 12 source
colours every part is painted in (four body tones, four belly tones, four accent tones) to new ones. So one picture
gives a hundred looks, and a toxic world's beasts are always in toxic colours.

**Hand-made monsters next to the generated ones.** About 60 kinds, most in a plain and an **elemental** version (fire,
ice, poison or electric: a palette, a status on hit, more health: e.g. 48 rising to 70). Their behaviours are a small
vocabulary of actions: charge, leap, hop, swoop, breath, a projectile, explode on contact, **turn invulnerable** (pull
into a shell, close the eyes), **spawn more** (a two-ended beast that splits into a head and a rear half when killed; a
shelled stack that sheds small ones), **split when hit** (a space rock in three sizes), **emerge from the ground**
(ghostly kinds), swarm, and orbit (in space).

**A planet's roster is fixed by its seed.** Each biome has a spawn profile that **selects N from pools**: one of about
eight hand-made kinds for that biome, one critter group, one generated day hunter, three night horrors, two generated
ground kinds, fliers, fish. The same world always has the same handful.

**Levels.** A creature's level is the planet's danger level (1 to 6, set by planet kind; see 4.1). Health and damage
multiply by the level:

| Level | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 8 | 10 |
|---|---|---|---|---|---|---|---|---|---|
| Health × | 0.15 | 0.45 | 0.9 | 1.5 | 2.25 | 3.15 | 4.2 | 6.75 | 9.9 |
| Damage × | 0.5 | 1 | 2.25 | 4 | 6.25 | 9 | 12.25 | 20.25 | 30.25 |

Damage grows as ((level + 1) / 2)², health more gently, because the player's armour and weapons grow too.

**Drops.** A generated beast drops nothing one time in five; otherwise one roll: 80% the basic pool (89% money, 10%
alien meat, 1% a treasure roll), 20% leather. Killed with a bow it drops hunting goods (meat, leather) instead. Creatures can be **captured** below a share
of their health and kept as pets.

## 1.2 C: a body generator of bone chains

C has 499 creature entries drawn from 391 body files, all made by one procedural body builder. A body is:

- **A skeleton** of one of five structures (four-legged animal 212, insect 66, bird 58, two-legged 35, fish 20), made of
  **bone chains**: a spine (segments, length, bend, an S-curve), a second spine, a tail (several chains: count, fan,
  width, S-curve), a neck, a head with a jaw (length, offset), a trunk, back and front legs (three joint layouts:
  two segments, three with a Z bend, three with a C bend; segment ratios, foot and toe length), arms, two pairs of
  wings, fins.
- **Flesh per chain**: a size curve along it (start, middle, end, across and up), **spikes** in rows (long spikes 1,248
  uses, plates 204, short spikes 112), tail fins, a head (eyes: place, size; horns: place, size, bend, number of
  segments; ears).
- **A skin**: eleven base colours, two pattern layers, a texture layer, an eye pattern and colour.

**Size variants.** Most creatures have a base and three smaller copies with the name shortened to match: scale 3 → 2.5 →
2 → 1.5, health 65 → 57.5 → 50 → 42.5.

**Health from size.** Read off the table: a fleeing creature has **20 + 15 × scale** health, a fighting one **20 + 30 ×
scale** (scale 4.5 → 155), experience about a tenth of that. Big fixed creatures: dragons 2,000 at scale 12 to 25 (a
rideable one 1,000); the darkness creatures 125 to 350; the darkness mini-bosses 600; the final darkness boss 3,600.

**Where they live** is four axes, each low, middle, high or a mix: temperature, relief, forest and **alien-ness**. The
same plains can be home to earth-like animals at low alien-ness and to its many-legged aliens at high.

**Brains** (templates, by count): fleeing 164, melee 122, fleeing birds 32, *uncaring* (ignores you until hurt) 19,
bears, horned chargers, swarming insects, an area-spitter, a sniper, a dragon (flies about 30 above the ground, attacks
from 60, flees at 10% health), **night creatures (hunt by noise; a 180° view, 100 sight)**, rock mobs, plants (notice at
5, forget at 10). **Special behaviours**: bat flight, attack by jumping, **splitting** (into two of the next size
down: 400 → 200 → 100 → 50), rolling, exploding, **spreading darkness into blocks**, tentacle, mining, **mimic**,
**electrocute** (the plant).

**Blocks that hurt on touch**: cactus 5, radioactive ores 10, lava 30, darkness 34 (per touch, their player has 100).

## 1.3 E: archetypes per biome, odd worlds, nests

OPEN_SPACE_NOTES 5.5 has E's body plans, scales and health. What it adds here:

- **Archetype tables per biome and domain**: separate weighted lists for ground (82 entries), air (60), water (59) and
  caves (55), and a **density** per biome: dead, sparse, normal, dense, very dense.
- **Odd worlds** draw only odd archetypes: floaters, rollers, crystals, butterflies, and predator versions of the rollers
  and crystals. Nothing else lives there.
- **Nests and swarms**: a nest of eggs is guarded by a swarm. Each egg damaged or broken raises the swarm's anger; they
  spawn 0.25 to 3 s apart, 70 away, at most 6 (10 when frenzied), notice at 60, stay angry 45 s, **at most 6 engaged and
  only 2 attacking at once** (the rest circle). A swarm creature has 700 to 1,000 health (×2 per level), its queen ×1.5
  per level.
- **The giant burrower**: every 300 s a 1% to 20% chance (certain on infested worlds); it jumps up to 5 times, 120 high,
  submerges 100 deep, gone past 1,500. Small worms come in threes within 40, 10 apart, for 180 s.

## 1.4 D, F, G, H, I, J: hand-made rosters

- **D** writes every enemy by hand, grouped by biome and by the world's half: each biome's enemies come back **stronger
  and re-coloured in the second half of the world** (after its wall boss). Their behaviours are about 100 AI styles
  shared by many kinds (fighter, slime hop, flier, worm, caster, ghost through walls, plant on a tether).
- **J** uses one body per family and re-colours it per depth band of its mine with big jumps: the same bat at 24, 36,
  80 and 300 health (damage 6, 7, 15, 30); a crab at 30, 120, 240. **Mimics**: crabs that look like rocks, a mushroom
  that bites.
- **G**: attack **tiers** against armour tiers (a tier-3 slash gets through lower-tier armour), lore creatures that
  spawn only in poor light, and **an alarm creature**: a bell-like thing that, when it sees you, rings and calls others
  within 12.
- **F**: role templates (passive critter, livestock, predator, aggressive flier, swimmer, boss) with variants that
  change one or two numbers; a **creature journal** that fills when you kill one; elemental and "void" families.
- **H**: every creature's health is five numbers, one per difficulty (e.g. a hatchling 15, 20, 25, 30, 35).
- **I**: classic online-game rules: an aggro list, a leash range (pulled too far, it walks home and forgets everyone),
  and enrage (below).

## 1.5 The behaviour vocabulary, merged

| Behaviour | What it does | Seen in | Numbers worth keeping |
|---|---|---|---|
| Grazer, herd | wanders in groups, flees when hurt or approached | all | flee at 5 (small) to 15 (large) (E); groups 1 to 4 |
| Skittish prey | flees before you are close | A, C, E | C: most creatures (164 of 499) |
| Territorial | warns, then charges if you stay | A, C, E | a display first; horned chargers (C) |
| Pack hunter | several close in, circle, take turns | E, D | E: at most 2 attacking at once |
| Ambusher | hidden in sand, ground, water, rises when you are close | E, D, J | E's burrowers; J's rock crabs |
| Stalker | follows at a distance, strikes from behind | E, A | E's hunters notice at 40 (60 under water) |
| Flier, swooper | circles above, dives | all | A: swoop actions; C: fly 30 above |
| Floater | drifts, stings on touch | A, C, E | A's space jellies; E's floaters |
| Ranged spitter | keeps its distance, shoots after a tell | A, B, C | A: one of 50 skills per head |
| Burrower | travels through the ground, surfaces to strike | D, E | E: up to 5 jumps, 120 high |
| Swarm | many tiny ones, short-lived | A, C, E | E: 6 (10 frenzied), 2 attacking |
| Splitter | splits into smaller ones when killed or hit | A, C, D | C: 400 → 2 × 200 → 4 × 100 → 8 × 50 |
| Shell, curler | invulnerable while curled or eyes closed | A | A: several kinds, a few seconds at a time |
| Exploder | rushes in and bursts | A, C | A: flying bombs; C: rolling bombs that also darken blocks |
| Mimic | looks like a block, an item or a plant | C, J, ours | C: a mimic plant; J: rocks and mushrooms; ours: the chest mimic |
| Light hunter | finds you by your light | (GAP_REPORT) | none of the references is this clean; ours |
| Sound hunter | finds you by your noise | C | C: night creatures, any noise above 1 |
| Alarm | calls others when it sees you | G | G: within 12 |
| Emerger | rises from the ground or a wall | A, D | A: ghost kinds |
| Nest guardian | angrier the more eggs you break | E | E: +1 anger per egg, 45 s |

## 1.6 Stats by danger

| Reference | How danger raises numbers |
|---|---|
| A | one level per planet (1 to 6); health ×0.45 → ×4.2, damage ×1 → ×12.25 across levels 1 to 6 (1.1) |
| C | bigger is stronger (health from scale); the darkness kinds are a separate, stronger family |
| D | second half of the world: re-coloured kinds with 2 to 4 times the health; its harder setting doubles health |
| E | size classes (small 200, medium 1,400, large 2,800, huge 3,600; predators ×1.3 when they hunt you); guardian machines add health per alert level |
| H | five difficulty columns; in its endgame portal missions each tier adds 25% to 42% health and 10% to 15% damage, cumulatively, and +15% loot |
| J | per depth band, one body ×3 to ×12 health |

## 1.7 Drops

- **A**: money most of the time, meat and leather from hunting kills, rare treasure rolls; bosses drop fixed rewards
  and a bag.
- **C**: a loot list per kind with a count range (1 to 1 for most animals).
- **D**: per-kind tables with rare drops (1 in 50 to 1 in 1,000 trophies, banners every 50 kills); bosses drop a bag per
  player in its hard mode.
- **E**: a creature gives its biome's meat or a product (milk, dung, eggs) when fed; predators drop meat.
- **Lesson**: drops that say something about the body. A creature with plates should drop plates, one with a gland a
  gland. That makes a generator's drops free (5.1).

---------------------------------------------------------------------------------------------------------------------

# 2. Bosses

## 2.1 A catalogue of 42 boss archetypes, by mechanics

Each line is a kind of fight, described in our words; where a reference has it, its letter.

| # | Archetype | How it fights | Seen in |
|---|---|---|---|
| 1 | **Shell-cracking brood queen** | wakes from a cocoon (cracks three times, 0.67 s apart, then bursts); an armoured shell stops 97% of damage except in short windows: at 95%, 65% and 25% health a piece breaks off, she slides to the floor and is **fully vulnerable for 5 s**; slams, acid sprays, sweeps; hatches 5, 8, then 10 young every 30 then 25 s; if everyone leaves she heals to full and wraps up again; on death her legs fly off and trapdoors open the way out | A |
| 2 | **Hologram with orbiting projectors** | a giant projected beast; flying projector drones circle and fire; four stages, each faster: projector speed 10 → 15 → 20 → 30, fists 2 → 5, pellet waves 3 → 7, sweeps 1 → 3, missile cycle 5 s → 2.1 s | A |
| 3 | **Element cycler** | rotates four elements (plasma, ice, wind, fire) and changes colour to match; first fought as a statue form (half health), then the living form; statues in the arena fire in its current element | A |
| 4 | **Block-breaking dragon** | fireballs that break terrain; breath; phases at 66% and 33%; its body falls apart into bones on death | A |
| 5 | **Crystal heart in a mine** | floats; three beam patterns (single, double, a sine sweep); releases mutated miners from inside; its shell shatters into shards at 80% and 40% | A |
| 6 | **Duellist on marked lanes** | an intro shielded for 10 s while it talks; dashes along fixed upper and lower lanes, flying slashes (8 blades in a fan), a sphere attack, a beam from a fixed perch, then **tires** (a vulnerable pause) | A |
| 7 | **Eye behind its champion** | cannot be hurt while its champion (the duellist of #6, back for the finale) lives; when the champion falls the eye wakes and the arena's lights come on; a sweeping beam (25 damage plus burning); spawners and tentacles on both sides of the arena; **summons one pack per biome kind**, so the final fight brings every world's creatures | A |
| 8 | **Saucer commander** | move-and-fire, swoop, slam, teleport, a pulse cannon; calls troopers at 80% and 40% | A |
| 9 | **War robot** | missile barrage, punches, an electric burst at 80%, 50% and 25%, flamethrower, dash | A |
| 10 | **Elemental vault guardian** | one of four elements; minions (melee, ranged in its element, rams); hand beam, ground beams, a spinning beam, **bumpers that knock you off platforms**, a debuff, slams, rings of shots; vaults open now and then | A |
| 11 | **Moving wall** | spans the arena from floor to ceiling and creeps to the world's edge, faster as it is hurt; eyes fire lasers, mouths spit leeches; a tongue drags you back if you fall far behind; its death turns on the world's second half | D |
| 12 | **Segmented worm** | dozens of segments; breaking a middle segment splits it into two worms (one kind), or every segment drops a probe drone (another); burrows through the ground | D |
| 13 | **Hidden brain with guards** | cannot be hurt until its ring of 20 guards is killed; then teleports, charges, sends illusions and reverses controls | D |
| 14 | **Eye that grows a mouth** | at half health turns its pupil into teeth and charges more often; summons small eyes | D |
| 15 | **Head with two hands** | spins; the hands can be killed first; **fought by day it turns into a one-hit killer** | D |
| 16 | **Paired eyes** | two bosses at once (a laser eye and a fire eye), each with its own second phase; both must die | D |
| 17 | **Four-armed machine** | a saw, a vice, a cannon and a laser on separate arms, each killable | D |
| 18 | **Rooted plant that uproots** | summoned by breaking a bulb deep in its biome; hooks three vines into walls and pulls itself about; seeds and thorn balls; at half health its petals open, it bites and sprouts tethered biters; **enrages outside its biome** | D |
| 19 | **Stone idol in a temple** | woken at an altar with a power cell; fists punch at range; in phase two the head flies free and fires while the body jumps; the arena is lined with traps | D |
| 20 | **Bait-summoned sea dragon** | only comes to special bait in the ocean; dashes, bubbles, water tornadoes; phases at 50% and 15%; one-hit kills away from the ocean | D |
| 21 | **Radiant winged queen** | woken by killing a rare insect at night; radial bolts, lance rain, dashes, a "dance" of beams; fought by day it kills in one hit (better loot) | D |
| 22 | **Robed caster with clones** | fireballs, ice mist, a lightning orb, summons a serpent; makes clones and you must hit the real one; its death starts the pillar event | D |
| 23 | **Shielded pillars** | four towers, each shielded until 100 enemies are killed near it (half that once the last boss has fallen), each with its own themed enemies | D |
| 24 | **Many-part sky giant** | two hands with eyes, a head eye and a core; the eyes must die before the core opens; beams, bolts, a tongue that pulls and heals; the last boss | D |
| 25 | **Invasion waves** | an army with a progress bar (80 + 40 per ready player); night events of 15 waves with wave bosses; a saucer with turrets and a death ray | D |
| 26 | **Giant slime** | jumps, teleports when far; sheds small slimes as it shrinks | D |
| 27 | **Giant bee mother** | dash charges, stinger volleys, calls bees; woken by breaking a larva | D |
| 28 | **One-eyed snow beast** | ice spikes, thrown debris, shadow hands; a sanity drain | D |
| 29 | **War machine in three bodies** | three phases, each its own body and bar (5,000 each; 9,000 in hard mode); a saw transition cuts it in half and the last phase is only the legs, with its pilot; explosive barrels in the arena | F |
| 30 | **Boss with a feeding phase** | alternates combat with an **invulnerable** phase in which it walks to the room's centre and eats what its helpers bring; kill the carriers to cut it short; vomit at three speeds; throws its own helpers | F |
| 31 | **Crystal outbreak** | a keystone crystal (25 health) among small, medium and large crystals (up to 150) that keep releasing creatures (eyes that call more, tentacles, larvae, crawlers; surge versions); break the keystone and it ends | F |
| 32 | **Chained stone giant** | cannot move; throws boulders (8), slashes (12, tier 3), pushes you away; you fight round it | G |
| 33 | **Storm bird** | flies; diving piercing strikes, big moves every 25 to 30 s; 200 health | G |
| 34 | **Day and night pair** | two bosses, one fought by day, one by night | H |
| 35 | **Portal keeper** | woken at a portal; portals spawn minions (10 to 30 health); close them | H |
| 36 | **Warband leader** | waves from spawner portals before the leader steps in | H |
| 37 | **Egg-laying flier** | lays eggs (30 to 110 health) that hatch if not broken | H |
| 38 | **Clone wizard** | clones itself; find the real one | A (#6), D, H |
| 39 | **Corrupted remix** | an earlier boss in a darker, stronger form for the endgame (one: 8,000 → 24,000) | H |
| 40 | **Duo with one purpose** | two heads of one fight, each with a bar | H |
| 41 | **Soft enrage** | after a set time enraged, +10% damage every 10 s; or an area attack that grows by a step every 6 s, up to 10 steps | I |
| 42 | **Splitting blob** | 400 → 200 → 100 → 50 health, doubling each time | C |

Others seen but not separate archetypes: a winged darkness boss in a castle (C, 3,600) with four mini-bosses who carry
the four keys to its prison (600 each); dragons in the sky (C, 2,000); a spirit tornado (H); a giant late machine (A,
6,000).

## 2.2 Their numbers

**A** (their player: 100 health; boss health is multiplied by the level as in 1.1): spider queen 1,000 (armour 97 out
of 100 outside its windows), hologram 1,000, statue 500 then the element cycler 1,000, dragon 500 (armour 75), the
duellist 500 (250 in the finale), the crystal heart 6,000, saucer 750, war robot 1,000, vault guardians 2,250, the
final eye 5,000. Minions 60 to 150.

**D** (their player: 100 to 500 health): giant slime 2,000; giant eye 2,800 (damage 15, defence 12); hidden brain
1,250 plus guards; giant bee mother 3,400; head with hands 4,400; one-eyed snow beast 7,000; the moving wall 8,000; a
winged crystal slime 18,000; paired eyes 20,000 and 23,000; four-armed machine 28,000; rooted plant 30,000; stone idol
15,000 body (head and fists separate); robed caster 32,000; sea dragon 60,000; radiant winged queen 70,000; mechanical
worm 80,000; the many-part giant 45,000 head, 25,000 per hand, 50,000 core.

**H** (five difficulties): early bosses 1,500 to 6,000 on the easiest setting; mid 8,000 to 24,000; late 20,000 to
35,000; corrupted remixes 24,000 to 56,000; at the hardest setting each about 2 to 3 times the easiest.

**What it means for us.** A boss fight lasts about 2 to 4 minutes for a ready player. Our weapons hit for roughly 5 to
15; so a solo boss wants **about 300 to 1,500 health** across the tiers, and the last one about 2,500 in three phases
(5.6).

## 2.3 Summoning and arenas

| Way in | How it works | Seen in |
|---|---|---|
| Walk into the arena | the boss wakes when someone crosses a line or enters a box; a cocoon breaks, music starts | A, ours (keepers) |
| A mission or dungeon of its own | coordinates arrive by message; a hand-built arena with marked spots for the boss's moves (lanes, perches, beam spots); music; the way out opens on its death | A |
| An item used in the right place | consumed; often only at night, in a biome or underground | D, H |
| An altar or a growth to break | a bulb, a larva, a power cell put on an altar | D |
| Bait | fished up with special bait in the right water | D |
| A rare creature | killing a rare insect wakes the radiant queen | D |
| A kill count | shields drop after 100 kills near a pillar | D |
| Naturally, once ready | at night with a 1 in 3 chance, but only once a player has 200 of the 400 to 500 maximum health and more than 10 defence | D |
| The world's events | invasions after a boss, scaled by how many players are ready | D |
| A vault that opens now and then | a sealed place; its guardian inside | A |
| A portal key of a chosen tier | a portal to an endgame mission whose difficulty the player picks and raises | H |

**Arena rules worth keeping**: the boss resets to full if everyone leaves (A's cocoon); it cannot be pulled out (a leash
range, I; enrage outside its biome, D); its arena carries the mechanics (spawners to watch, marked lanes and perches, traps,
platforms to knock you off, statues that fire); its death opens the way out (A's trapdoors).

## 2.4 Where bosses sit in progression

- **D: each boss is a gate.** The first two open the dungeon and better ores (the evil biome's boss drops the metal of
  the next tier); the dungeon's guardian opens its loot; **the wall turns on the second half of the world: its death
  makes every altar smashable, and each altar smashed seeds one of three new ores in turn** (the amount falling each
  round) and blights start spreading; any of the three mechanical bosses unlocks better gear, all three make the jungle
  bulbs appear; the plant boss drops the temple key; the stone idol opens the robed caster's fight; the caster starts
  the pillars; the pillars wake the last boss. Optional bosses (the sea dragon, the radiant queen, the winged crystal
  slime) drop side upgrades.
- **A: bosses are story beats.** A mining-moon boss drops the crystal that repairs the ship's drive; each of six relics
  is the reward of a mission dungeon with a boss; the final boss is behind a gate the six relics open. The missions are
  gated by where their clues are found: planets of a given kind around a given star colour, so by danger tier.
- **C: mini-bosses carry keys.** Four mini-bosses each carry one of four keys to the final boss's prison.
- **H: bosses open biomes** (a boss's drop makes the next biome's tools), and the endgame re-runs them as remixes inside
  tiered portal missions.

## 2.5 Rules every reference keeps

- **Phases at fixed shares of health**: 50% is the common one (ours already); A uses 80/50/25, 95/65/25, 66/33; D uses
  50/15 for its hardest.
- **Every big hit is told first**: A's spawn windup 1.5 s; dash and slash tells of 0.4 to 0.8 s; D's eyes glow before a
  laser; F's leap crouch; B's plants have a warning pose before they fire.
- **Vulnerability windows**: A's shell windows (5 s), its duellist's tired pause, its eye once its champion falls; D's open petals;
  F's stunned feeder after its carriers die.
- **Enrage**: by time (I: +10% damage every 10 s after the timer), by place (D: outside its biome; A: leaving resets),
  by day (D's head with hands and its radiant queen).
- **Scaling to players**: D's invasions count ready players; its bosses gain health per extra player in its hard modes;
  H's by difficulty.
- **Loot per player**: D's hard mode gives each player their own bag.

---------------------------------------------------------------------------------------------------------------------

# 3. Hostile plants, planet hazards and guardian machines

## 3.1 Hostile plants in the references

| Kind | What it does | Numbers | Seen in |
|---|---|---|---|
| Thorns and spikes | hurt on touch, throw you back; floor and ceiling spikes in every climate | 15 damage (of 100), knockback 20; can be smashed | A |
| Timed vents | a gas or fire vent that fires on a timer, with a little random spread | its fire time and spread per vent | A |
| Living barrier | a wall of tentacle that blocks a passage and does not attack; a spawner that sends biting gnats | barrier 40 health, gnats 5 | A |
| Plant beasts | a root that sleeps underground and charges up out of it, a leek-like bulb that hops at you, spore beasts with a breath | 35 to 120 health | A |
| Bouncers | a lily pad, and a tongue, that throw you into the air | | B |
| Knocker | swats you back | | B |
| Lobber | lobs explosive pods in an arc | | B |
| Shooter | a flower with a **warning pose**, then an explosive shot | a tamed harmless form exists | B |
| Spewer | a tube that spews a toxic gas; its seed is a source of that gas | | B |
| Spiker | spikes out when you come near | | B |
| Poppers, tumblers | pods that pop when touched; plants that roll in the wind | | B |
| Gas bags | drifting bladders tapped for gas | | B, E |
| **Hazard seeds** | every hazard plant drops a seed; plant it at your base as a defence or a decoration; a setting makes hazards not react | | B |
| Electrocuting plant | stands still, shocks what comes close | 120 health; notices at 5, forgets at 10 | C |
| Mimic plant | passes for an ordinary plant until you are close | 120 health | C |
| Tentacles | rooted tentacles; cave tentacles | 120; cave 60 | C |
| Snapping trap, lashing tentacle, spiky plant, a bulb that bursts a toxic cloud, spore vents, egg clusters that hatch biting worms, gas bags, rolling plants | (OPEN_SPACE_NOTES 5.4) | | E |
| Tethered biters | a plant head on a vine tied to a block; lunges as far as its tether | | D |
| Rooted void tentacles | | 75 health | F |
| Mimics | a biting mushroom; crabs that look like rocks | 30 to 290 health | J |

## 3.2 Environmental hazards

E's weather table, storm timings and hazard events are in OPEN_SPACE_NOTES 5.2 (meteor showers with 3.5 s warnings and
marked ground, lightning, tornadoes, firestorms, dust devils, gravity and electric anomalies, radiation pockets, toxic
clouds, vents). Added here:

- **A's weather pools per world kind** (weights): the moon: clear 0.7, glowing rain 0.07, meteor shower 0.03; toxic:
  **acid rain 0.6**; arctic: snow 0.5, snowstorm 0.3; the dark cold world: always a dust storm; volcanic: embers 0.12,
  light ash 0.03, meteor shower 0.015, a single large meteor 0.005; the ruined city: junk storms 0.98; asteroid fields:
  space dust 0.2, meteor shower 0.05, large meteor 0.05. Each world kind also carries one **status**: radiation (toxic),
  heat (magma), cold (the dark cold world), and you need the matching protection upgrade to stay.
- **B**: storms that tear loose and carry debris; on its data world, storms you can only enter after earning protection
  from the storms' own data.
- **C**: blocks that hurt to touch (above); darkness crashing in on meteors and **spreading into the blocks round it**,
  cleaned with a light weapon.
- **D**: biomes that spread (two blights and a holy land); meteor crash zones; nights of more and stronger enemies;
  eclipses; slime rain; sandstorms that bring wind-borne enemies; wind that blows items about.
- **G**: storms of time: now and then the world turns hostile for a while and its lore creatures swarm.

## 3.3 Guardian machines and their alert levels (E)

E's worlds are watched by machines that punish crimes: mining protected resources, killing creatures, attacking them.

**Presence per planet**: 55% of planets have **low** presence (no patrols at all; patrols every 900 s at most),
13% **aggressive** (they attack on sight), the rest **normal** (up to 2 patrols, a patrol every 180 to 320 s).

**Being noticed**: a patrol must witness the crime within 22 (2.5 if it cannot see you) for up to 10 s; scanning a
suspect takes 12 s; after an investigation it waits 20 s; attacking a machine weighs as a crime of 3; no fresh waves
start within 120 of another encounter. Fighting brings **a wave every 10 s**.

**The five alert levels** (each has a harder version on extreme worlds and a twisted version for rogue machines):

| Level | What comes |
|---|---|
| 0 | a lone patrol drone that scans |
| 1 | a small drone set: combat drones, a healer, a caller |
| 2 | a medium drone set, then combat and healer drones |
| 3 | drones, then **four-legged hounds** (hard version: harder hounds) |
| 4 | drones, then **a two-legged mech** (hard version: hounds, drones, a harder mech) |
| 5 | drones, then a mech and hounds, then **a giant walker** (hard version: two large drone sets, a harder mech, a harder walker) |

**The machines** (health at level 0, then added per level; and how many at once):

| Machine | Health | + per level | At once |
|---|---|---|---|
| Patrol drone (scans) | 800 | 1,400 | 5 |
| Combat drone (armoured) | 1,450 | 2,100 | 8 |
| Healer drone | 1,000 | 1,400 | 3 |
| Caller drone (brings more) | 1,250 | 2,100 | 5 |
| Twisted drone | 2,800 | 6,800 | 5 |
| Four-legged hound | 4,200 | 8,500 | 3 |
| Spider-legged machine / its small ones | 6,000 / 1,050 | 20,000 / 3,700 | 3 / 6 |
| Two-legged mech | 7,500 | 12,000 | 2 |
| Giant walker | 16,000 | 25,000 | 2 |
| Old stone mech / stone floater | 9,000 / 4,800 | 15,000 / 8,800 | 2 / 5 |

A's equivalents are smaller: guard drones and turrets in space (a heavy drone 350, a turret 125) and robot guards in
its facilities. None of the others has a planet-wide alarm like this.

---------------------------------------------------------------------------------------------------------------------

# 4. Progression across the universe

## 4.1 A: danger by star colour, a chain of story beats

**Danger by star.** Each star colour sets the danger of the worlds round it: in the inner orbits about 70% of worlds are
at the star's own tier and the rest one or two below; middle orbits are 90% gas giants; everywhere 5% barren rocks and
5% asteroid fields; moons round the inner worlds.

| Star | Main tier of its worlds | Space danger |
|---|---|---|
| White | 2 (20% tier 1) | 3 |
| Orange | 3 (20% tier 2) | 3 |
| Yellow | 4 (15% tier 3, 5% tier 2) | 4 |
| Blue | 5 | 5 |
| Red | 6 | 6 |

**World kinds by tier**: 1 garden, moon, barren; 2 forest, desert; 3 ocean, savannah, snow; 4 jungle, toxic, alien; 5
arctic, tundra, the dark cold world; 6 volcanic, magma, the ruined city, the tentacle world. Each kind has its status
hazard and its tier's ore (SHIP_KIT_NOTES 5.1). **Creature level = world tier**, so the same body is weak on a garden and
deadly on a magma world.

**The story chain** (only the order and the kind of goal):
1. You wake on a broken ship over an unknown world; it cannot leave orbit.
2. Beam down; find an ancient gate; gather **20 core fragments** from the planet's deepest layer to wake it.
3. The gate leads to a hub of traders and a mechanic.
4. The mechanic wants **20 crystals** from a mining base on a moon, guarded by the crystal heart (#5): the ship's drive
   is mended and the ship grows a level.
5. A guide asks for **six relics**. For each: scan cultural objects on planets of a given kind (**50 clue points**:
   ordinary objects worth 1 to 5, key objects 20) round the right colour of star, which reveals the coordinates of a
   mission dungeon; fight through it and its boss for the relic. The six go up the danger ladder.
6. With six relics the gate opens on the final boss (#7). Each mission pays a reward bag and 50 money, the last 500.
7. After the story: vaults that open now and then, each with an elemental guardian (#10) and an anvil that raises your
   best weapons.

## 4.2 D: the world's state is the progression

One world, no stars, but the clearest ladder of the lot: each boss changes the world and opens the next (2.4). Ores come
in pairs (each world gets one of each pair); the second half of the world is seeded by smashing altars (each smash adds
one of three new ores in turn, less each round) and starts the blights spreading; events turn on once the players are
ready; the last boss waits behind kill-count pillars. After it, a harder setting replays the whole ladder.

## 4.3 C: a darkness to clean, system by system

- After a long chain of small tasks (open the bag, place a bench, smelt, scan, find a village, use a trade terminal,
  repair the portal, buy and repair a ship, go to space), **darkness** falls on meteors.
- **Dust into light**: collect 90 dark dust from darkness creatures; 30 dust make a dark shard; 3 dark shards make a
  **shard of light**; a light weapon cleans a planet's core.
- **Temples** on many worlds, each with a hologram guardian who gives the next goal.
- **Warp cells** to leave the system; each new system has quests on its worlds (named by the system and a number).
- **A barrier round a system** that only falls once you have purified three of its planets; a shield breaker to get in.
- **The final castle**: a prison opened by four dark keys carried by mini-bosses; then wake all the temples.
- The goals are typed (reach a place, talk, craft, loot, purify a planet, reach a system, clear a raider base, unlock a
  temple, break a barrier): a small vocabulary that makes a long story.

## 4.4 E: the road to the centre

OPEN_SPACE_NOTES 3.12: signals and guide stations, black holes that jump you about 15 galaxy cells toward the centre,
a direct jump for 1,000 fuel, journeys of 5 to 75 jumps. **Reaching the centre moves you on to a new galaxy** (the save's
reality counter), where the planets' odds change. Planet danger is per world (its weather and its guardian presence),
not per star.

## 4.5 H: bosses open biomes; tiers for the endgame

Its bosses come in a fixed order of biomes, each boss's drops making the tools for the next biome. Its endgame is
**portal missions**: portals opened with keys of tier 1 to 10. Each tier adds 25% to 42% health and 10% to 15% damage
(cumulative) and 15% loot; one modifier from tier 1, two from tier 4, three from tier 8; each run drops 10 to 25 upgrade
shards and 30 to 45 altar dust to raise gear and the next key's tier. Its last bosses come back as corrupted remixes.

## 4.6 What we take

1. **Two keys per step: one to travel, one to survive.** A gates by protection upgrades and ore tier, E by hazard
   modules and drive class, C by barriers. For us: the **drive Mk** opens the next ring of stars and the **suit Mk**
   lets you live on its worlds.
2. **A boss gives the know-how, the ring gives the stuff.** A blueprint (or a key) from a boss, the material from worlds
   you can already reach. **Never a deadlock**: what you need to reach ring N + 1 is found in ring N or before.
3. **Bosses are beats**, each with a clear reward and a clear arrow to the next (A's coordinates; D's world messages).
4. **A boss's death changes the world** (D's seeded ores and blights, C's cleaned planets): progress you can see.
5. **Optional bosses for side upgrades** (D's sea dragon), and ways to fight bosses again for materials (D's summons,
   H's portal keys).
6. **Readiness**: nothing big comes for you before you can take it (D's checks).
7. **An endgame that turns the dial** (H's tiers and remixes, E's next galaxy, D's harder setting).

---------------------------------------------------------------------------------------------------------------------

# 5. Ours

## 5.0 The shape of it

- **An alien kit** builds a dozen creatures per world from body plans and parts on our own box rigs, painted from
  palettes per world kind, shaped by one low-poly shaper, stats by size and tier, drops by parts (5.1).
- **28 hand-made signature species** on the same kit give each world kind its face (5.2).
- **18 hostile plants** as blocks with a sensor, each with a tell and a clean answer, each dropping a part and a seed you
  can plant at home (5.3); **hazard events** per world kind (5.4).
- **The Custodians**: the old builders' machines with five alert levels, and the source of the electronics ladder (5.5).
- **16 bosses** under shared rules (5.6, 5.7): the Lunar Warden (exists), seven shard bosses, seven optional ones, and
  him at the centre.
- **The fragment trail** (5.8): seven Rift Shards, one per far star plus one at home, each far ring giving one shard that
  drives you on and one that keeps you alive; the Heart Shard at the centre; then the next turning.

## 5.1 The alien kit

**Body plans** (each on a rig kind we already animate):

| Plan | Rig | Limbs | Height (blocks) | Suits | Notes |
|---|---|---|---|---|---|
| Strider | quad | 4 legs | 0.5 to 3.5 | grazers, hunters, chargers, mounts | quad walk and gallop exist |
| Stilt | quad | 4 long legs | 1.5 to 4 | grazers, mounts | the leg segments stretched |
| Sixer | spider | 6 legs | 0.3 to 2 | beetles, crawlers, swarms | the spider rig with legs 0 to 2 per side |
| Eighter | spider | 8 legs | 0.3 to 3 | spiders, crabs, broods | as the spiders |
| Runner | biped, no arms | 2 | 0.6 to 3 | raptors, waders, skittish prey | the bird-legged biped |
| Brute | biped with arms | 2 + 2 | 1.5 to 4 | territorial giants, golems | |
| Serpent | segmented | none | 0.3 to 1.5 thick, 3 to 20 long | ambushers, burrowers, eels, worms | the snake and mite rig, more segments |
| Floater | wisp or squid | tendrils | 0.4 to 3 | drifters, jellies, gas sacs | |
| Flier | bird or bat | 2 wings | 0.3 to 2.5 | swoopers, gliders | |
| Blob | slime | none | 0.3 to 2 | gel creatures, splitters | |
| Swimmer | fish | fins | 0.3 to 6 (24 for a boss) | fish, rays, leviathans | |
| Shell | turtle | 4 stubby | 0.4 to 3 | curlers, grazers you can stand on | |
| Hopper | frog | 2 big hind | 0.3 to 1.2 | low-gravity leapers | |

**Slots and parts** (a plan allows some slots: a serpent has no feet or wings, a blob only gland, crystals and glow):

| Slot | Choices | What it changes | What it drops |
|---|---|---|---|
| Head | blunt, snouted, beaked, big-jawed, eyeless dome, many-eyed, hammer, trunk, crested | big jaw: bite ×1.3; beak: quick pecks; hammer: ram, knockback ×2; trunk: drains 1 health a hit; many-eyed: notices at ×1.5; eyeless: blind to light, hears at ×1.5 | fang, beak, skull plate |
| Gland (in the head) | none, acid, fire, frost, spores, shock, ink | a spit: a 1 s glow at the mouth, range 10 to 16, 2 to 3 plus its effect (acid wears armour, fire burns, frost slows, spores poison, shock stuns 0.5 s, ink darkens the screen 2 s) | the gland of its element |
| Eyes | 1, 2, 4, 6, a band; dull or glowing | glowing eyes are a light of 6 at night | |
| Crest | none, two horns, one horn, antler fan, crest fin, frill, antennae | horns: charge +50%; frill: a threat display (territorial); antennae: senses you through 6 blocks of rock | horn, antler, frill membrane |
| Back | plain, plates, spines, shell, sail, crystals, fungus, bladder | plates: −40% from above and behind; spines: 1 back to who hits it in melee; shell: curls (2 s safe after a hit, 4 s between); sail: fire-proof, a warm aura; crystals: light 8, arrows ×0.5; fungus: a spore cloud when it dies; bladder: half gravity, floats over gaps | plate scale, quill, shell plate, crystal shard, spores, bladder |
| Tail | none, club, whip, stinger, fan, long, finned | club: a sweep behind it, knockback 8; whip: a lash every 0.5 s; stinger: poison 4 s; fan: display; finned: swims ×1.5 | club bone, stinger, fan |
| Feet | hoof, pad, claw, pincer, paddle, sucker | claw: climbs; pincer: grabs (holds 1 s); paddle: swims; sucker: walks on walls and ceilings | claw, pincer |
| Wings | none, membrane, feathered, insect | flight; membrane: glides on storm winds | membrane |
| Glow | none, belly, lure on a stalk, spots, stripes | lure: a light of 10 that draws creatures, and you; spots: light 4 | glow organ, lure |

**Size classes** (the rig's scale on its plan):

| Class | Height | Health at H1 | Hit at H1 | Speed | XP |
|---|---|---|---|---|---|
| Tiny | 0.2 to 0.5 | 4 | 1 | 3.5 | 1 |
| Small | 0.5 to 1.0 | 10 | 2 | 3.0 | 3 |
| Medium | 1.0 to 1.8 | 22 | 3 | 2.6 | 6 |
| Large | 1.8 to 3.0 | 45 | 5 | 2.3 | 12 |
| Huge | 3.0 to 6.0 | 90 | 7 | 2.0 | 25 |

Hunters get ×1.2 health. (C's 15 against 30 per size step is too steep for our short fights.) Today's space creatures
fit: the rust crawler (small, H2) has 14 against the kit's 15; the regolith mite 8 against 7 to 10.

**Tier multipliers** (the world's tier: home H1 to H3, far ring r is H(2 + r), the Centre H6):

| Tier | H1 | H2 | H3 | H4 | H5 | H6 |
|---|---|---|---|---|---|---|
| Health × | 1 | 1.5 | 2.2 | 3.2 | 4.5 | 6 |
| Damage × | 1 | 1.25 | 1.5 | 1.8 | 2.1 | 2.5 |
| Extra drop roll | — | 10% | 20% | 30% | 40% | 50% |

Gentler than A's curve (health ×9 and damage ×12 from its level 1 to 6) because our armour and suits climb less. A
large hunter on an H4 world: 45 × 1.2 × 3.2 ≈ 170 health, a bite of 9; a tiny swarm biter on an H5 world: 18 and 2.

**Palettes** per world kind: four sets each in the data file (main / belly / accent / glow); two shown, our own picks:

| World kind | Set one | Set two |
|---|---|---|
| Airless rock | `#7d7a76` / `#b8b2a8` / `#4a4744` / `#9fd0ff` | `#a39b8b` / `#d8d0bf` / `#55524e` / `#7fffd4` |
| Cold dust | `#a8492b` / `#e3c79b` / `#3f2a22` / `#59d6c2` | `#c48a3c` / `#f1e6cf` / `#7a3020` / `#ffd36b` |
| Frost, ice | `#e8eef4` / `#9fc3dc` / `#2c3e57` / `#7ff3ff` | `#6f8ca3` / `#f7fbff` / `#1f2d44` / `#b3fff2` |
| Volcanic | `#2b2522` / `#8a7a70` / `#ff7a1a` / `#ffd34d` | `#3a3633` / `#7d4a2f` / `#e6d23a` / `#ff9b3a` |
| Crystal | `#b9a6e6` / `#f4f1ff` / `#6a4fb3` / `#ff66d9` | `#a8e0ea` / `#ffffff` / `#3b4fa8` / `#9dfcff` |
| Toxic spore | `#6b3f86` / `#d9a3c9` / `#2f4a1f` / `#b6ff3b` | `#556b2f` / `#e8dcae` / `#4a2350` / `#ff7be8` |
| Ocean | `#2e7f86` / `#e9dcb7` / `#ff7f6a` / `#63ffe0` | `#1f4e79` / `#cdeff0` / `#3d5a2a` / `#ffe066` |
| Radiation | `#9aa63a` / `#d8dca5` / `#2d2f24` / `#c6ff2e` | `#6c6f5a` / `#e3e3cf` / `#151510` / `#e8ff5a` |
| Dark rogue | `#1c1f2e` / `#3b3f5c` / `#0f1018` / `#49e6ff` | `#2a2140` / `#4b4466` / `#141018` / `#ffb347` |
| Shattered | `#5d5a6e` / `#9c98ad` / `#1a1726` / `#c08cff` | `#7a6448` / `#c9bda6` / `#2e241a` / `#ffd27a` |
| Living (garden) | the home world's animal colours turned round the colour wheel by the world's own hue shift (40° to 140°), so a garden world's grazers come out teal, violet or crimson | |

**Patterns**, painted onto each part's six 32 × 32 face pictures when the model is made (never stored): plain with a
paler belly, stripes (3 to 7), spots, a saddle, bands round the legs, mottle (value noise), plate seams (plates and
shells), veins or rings on glow parts; two-tone dithering as the block tiles have; eyes painted on the head's front.

**Behaviours** (brains), on our flags (new ones marked *new*):

| Role | Flags | Rules |
|---|---|---|
| Grazer | `grazer`, `herd`, `skittish` | groups of 2 to 6; flee at 8 (small) to 14 (large); kinds with horns or a club tail turn and defend the herd |
| Territorial | *new* `territorial` | a 2 s display (rears, frill up, a call) when you come within 8; charges if you stay within 6; stops past 16 |
| Pack hunter | `ai: predator`, `pack`, *new* `maxAttackers` | 3 to 5; notice at 24; circle at 6 to 8; **at most 2 attack at once** (E) |
| Ambusher | *new* `ambush` | hidden as a mound or a shimmer; rises within 3 (1.5 sneaking) after a 0.8 s tell (the ground cracks, sand sinks); first bite ×1.5 |
| Stalker | `stalker` | follows at 16 to 24, strikes from behind, backs off when you face it for 3 s |
| Flier | `ai: flyer` | circles 8 to 14 up; dives after a 0.6 s screech |
| Floater | `floaty` | drifts; stings on touch with its gland's effect |
| Spitter | `ranged`, `spit` | keeps 8 to 14 away; a 1 s glow at the mouth before each shot |
| Burrower | *new* `burrows` | moves under soft blocks (dust, sand, snow, soil) as a ridge of particles; surfaces to bite; never breaks blocks |
| Swarm | *new* `swarm` | tiny; 6 to 12 from a nest block; lives 60 s; at most 3 bite at once |
| Splitter | *new* `splits` | when killed, n of the next size down (C) |
| Curler | `curls` | safe for 2 s after a hit |
| Light hunter | *new* `lightHunter` | notices at 32 if you hold or wear a light, 6 in the dark; loses you 4 s after your light goes out |
| Sound hunter | *new* `soundHunter` | sprinting, mining and fighting carry 24; walking 8; sneaking 3 |
| Nest guardian | *new* `nest` | anger +1 per egg broken nearby; at 3 the nest wakes (E) |
| Alarm | *new* `alarm` | on seeing you it calls the world's hostile kinds within 16 (G) |
| Mimic | *new* `disguise` | stands as a block (a fruit bush, an ore cluster, a rock) until used or struck (C, J, our chest mimic) |
| Rider | `mount` | large and huge grazers can be tamed with their food and ridden |

**Drops by parts.** Every alien drops alien meat (it cooks like meat) and hide (0 to 1 small, 1 to 2 medium, 2 to 4 large
and up); then one roll per part that has a drop (plates → plate scale, gland → its gland, horns → horn, crystals →
crystal shards, fungus → spores, glow → glow organ, membrane → membrane, stinger → stinger), plus the tier's extra roll.
About twenty drop items serve every alien, so recipes ask for "a fire gland", never "a gland of kind 17": plate scales →
armour and hull lining; glands → elemental ammo and spit-bombs; glow organs → lamps; membranes → the glider; crystal
shards → lenses; spores → medicine and the spore filter; horn → tool handles. A rare perfect specimen (2%) fills the
creature's compendium page with its picture.

**A world's roster**, made once from the world's seed (every visit and every player sees the same):
- 3 to 5 peaceful kinds (grazers and prey; one rider on living worlds); 2 to 4 hostile (at least one of pack, ambusher,
  spitter, stalker); 1 big territorial kind; 1 swarm with its nests; 1 or 2 in the caves; 1 flier; 1 or 2 in liquid if
  the world has a sea.
- The world kind's **signature species** (5.2), one or two.
- Density by kind (E): airless worlds sparse, living worlds dense, rogue and radiation worlds sparse.
- **Odd worlds** (1 far world in 10, never in ring 1): only floaters, blobs and crystal-backed kinds (E).
- **Rift-touched** variants near unclaimed shard arenas (5.8).

**In code.**
- `data/space/alien_parts.json` (new, open to data packs): body plans (a base box tree per plan with named sockets),
  parts per slot (a box or a few boxes, offsets, the skill and drop each adds), palettes, patterns, name syllables.
- `src/gen/alien_kit.cpp` (new, in `dqcore`, no GL): `makeAlien(seed, card, role)` returns a rig in the
  `data/models.json` form (standard `role`, `limb`, `side`, `idx` so `sim/creature_rig.cpp` animates it and limbs can be
  cut) and an entry in the `data/mobs.json` form. Keys like `alien_s2p1_3` (star 2, world 1, kind 3); a compendium line
  from the syllables and the parts ("a six-legged plated crawler that spits fire").
- `registerGeneratedMob(key, mob, model)` adds to `reg().mobs` and the model table, then `reloadCreatureTypes()`.
  **Make them all on the main thread when the galaxy seed is set** (about 300; cheap), not from the generator threads
  that make the far cards, then fill each far card's `life` list in `space_systems.cpp`.
- Same seed, same creatures on host and guests: nothing to send. Saves keep the key, which is stable per seed.
- Pictures: `render/creature_models.cpp` gains an `@alien:` painter for each part's faces from palette and pattern.
  Low-poly: `assets/creature_lowpoly_alien.cpp`, one shaper for every `alien_` model, shaping by part role with the kit's
  helpers (`body`, `head`, `lowerLeg`, tubes for horns and stingers, plates for back plates, `sheer = 2` membranes for
  wings), so generated creatures sit beside the hand-made ones.
- Brains: the new flags in `CreatureType` (`sim/creature.h`) and their rules in `mobai.cpp` and the families.
- Spawning: `space_life.cpp` already reads `life`; add nest blocks that release swarms, buried ambushers, and the
  rift-touched swap.

## 5.2 Twenty-eight hand-made species

Built by hand on the same kit (they share parts and the shaper) with a touch of their own. (G) marks a name from
GAP_REPORT 5.3, now specified. Health and hit are at the world's usual tier.

| # | Name | World (tier) | Plan and parts | Palette | Behaviour | Health / hit | Drops |
|---|---|---|---|---|---|---|---|
| 1 | Regolith Hopper (G) | airless rock (H1) | hopper; eyeless dome, plated back, long hind feet | airless grey | skittish grazer in threes to fives; leaps 6 in low gravity | 10 / 0 | shell plate 1 to 2, meat |
| 2 | Dust Crawler (G) | airless rock (H1 to H2) | sixer; flat body, many-eyed head, mandibles | grey, ice-blue glowing eyes | ambusher in the regolith | 12 / 2 | crawler chitin, moonsilver dust 10% |
| 3 | Crater Tick | airless rock (H1 to H3) | tiny eighter, round body | charcoal, glow | swarm from crack nests in crater walls; sound hunter | 4 / 1 | tick silk (a string) |
| 4 | Dune Skimmer (G) | cold dust (H2) | flier; broad membrane wings, long finned tail | ochre, cream, teal glow | peaceful; glides on storm winds; tame and ride it | 30 / 0 | skimmer membrane (glider) |
| 5 | Rust Beetle (G) | cold dust (H2) | sixer; plated back, one horn | rust, metallic sheen | neutral; picks up dropped iron and eats it; curls | 20 / 2 | oxide (red pigment), iron nugget 50% |
| 6 | Sand Lurker (G) | cold dust (H2) | serpent; big-jawed head | ochre | ambusher in red dust: the dust sinks in a ring 0.8 s before | 40 / 5 | lurker fang, hide |
| 7 | Brine Wader | cold dust salt flats (H2) | runner; long neck, sieve beak, frill | salt and brick | herds of 3 to 6 at brine seeps; one per herd displays | 26 / 2 | meat, wader plume (dye) |
| 8 | Sulphur Crab (G) | volcanic (H3) | eighter; shell back with sulphur crystals, pincers | basalt and sulphur | neutral; eats sulphur crust; pincers hold 1 s | 40 / 4 | sulphur crystal, shell plate |
| 9 | Magma Slug (G) | volcanic (H3) | blob drawn long; cracked crust | charcoal, ember glow in the cracks | slow; leaves the ground burning 3 s; hurts on touch | 30 / 3 + fire | slag glass, ember oil |
| 10 | Vent Spitter (G) | volcanic (H3) | strider; fire gland, sail back | charcoal and ember | spitter hidden in gas vents, only its head out | 40 / 4 + burn | fire gland |
| 11 | Ash Hound | volcanic, far (H4) | strider; frill, whip tail | ash grey, ember accent | pack of 3 to 4, two attack at once | 85 / 6 | ash pelt, cinder |
| 12 | Shell Grazer (G) | ice (H3) | large shell; plates | snow and ice blue | grazer on and under the ice; curls | 80 / 3 | shell plate 2 to 3, blubber (lamp oil) |
| 13 | Frost Weevil (G) | ice (H3) | small sixer; trunk head | slate, ice glow | out of crevasses at night in 3 to 6; sound hunter; its bite chills | 18 / 3 + chill | frost chitin, frost fuel dust |
| 14 | Geyser Sprite (G) | ice (H3) | tiny floater | white, cyan glow | harmless; rides the geyser plumes; fed frost berries it follows you and keeps you warm (+20 °C within 4) | 4 / 0 | (a boon, no drop) |
| 15 | Prism Moth (G) | crystal (H3) | small flier, insect wings | lilac, pink glow | drawn to your light; harmless | 6 / 0 | prism dust (dye, lens polish) |
| 16 | Chime Snail (G) | crystal (H3) | small shell, crystal back | pearl and cobalt | befriended with chime flowers it glows (light 10) and follows | 18 / 0 | a crystal shard each day while tame |
| 17 | Shard Golem (G) | crystal (H3) | large brute; crystal back and fists | ice-teal and cobalt | territorial; arrows ×0.25, hammers and maces ×2 | 100 / 7 | prism crystal 2 to 4, ring crystal 5% |
| 18 | Puffball Grazer (G) | toxic spore (H4) | large strider; fungus back | violet and olive | herd grazer; a spore cloud when hit hard or killed | 145 / 3 | spores, sporesilk 10%, meat |
| 19 | Stalk Cat (G) | toxic spore (H4) | strider; crest fin, whip tail | takes the ground's colour, faint until 8 away | stalker; a pounce | 85 / 7 | stalker pelt |
| 20 | Swarm Fly (G) | toxic spore (H4) | tiny flier, insect wings | olive, acid glow | swarm of 6 to 10 from a hive nest; 60 s; spore poison | 12 / 1 + poison | none (the nest drops wax and resin) |
| 21 | Raft Turtle (G) | ocean (H3 to H4) | huge shell swimmer | teal and sand | peaceful; stand on its back as it swims; hurt one and the herd dives | 300 / 4 | turtle oil; shell plates only if killed |
| 22 | Lantern Angler (G) | ocean deeps (H4) | swimmer; big jaw, lure | deep blue, gold lure | ambusher under its lure in dark water | 70 / 9 | lure organ (a light that works under water) |
| 23 | Glow Hound (G) | radiation (H4) | strider; glowing spots | sickly green, lime glow | pack of 3; radiation 1 within 3 of it | 85 / 6 | glow organ, rad crystal 20% |
| 24 | Glass Leech | radiation (H4) | small serpent; sucker head | grey-green | ambusher in glass sand; its bite drains the suit's air 10 s | 30 / 3 | voidglass splinter 15% |
| 25 | Glowmoss Grazer (G) | dark rogue (H5) | huge strider; glowing moss back | ink, cyan glow | peaceful herd; its moss is the world's light: follow it | 400 / 4 | glowmoss (a light block), meat |
| 26 | Blind Crawler (G) | dark rogue (H5) | eighter; eyeless dome | violet-black | sound hunter: sneak to pass | 120 / 9 | dark chitin, umbral dust |
| 27 | Void Ray (G) | space bubbles, shattered (H5) | huge swimmer that flies; wide finned body | stone, violet glow | peaceful; nudges ships; struck, it rams (2 to 4 hull blocks) | 400 / 10 | ray hide (hull lining) |
| 28 | Hull Leech (G, "rock mites") | space round the ship (any) | small blob, sucker feet | dull grey | latches onto the hull and chews a block every 20 s; knock it off on a spacewalk | 10 / 1 | leech gel (a sealant) |

Living (garden) worlds use the home world's animals re-coloured (5.1) plus generated kinds; a **stilt strider** mount
(GAP_REPORT) is the kit's stilt plan with a saddle socket.

## 5.3 Eighteen hostile plants

**How they work.** Each is a block placed by world generation (a flora list on the card, like ores: `{block, perChunk,
on: surface | cave | ceiling | water, cluster}`), drawn as a small box model (`data/shapes.json`) whose state (closed,
open, firing, regrowing) lives in the block's meta. A sensor (`sim/hostile_flora.cpp`, new) checks players and creatures
within 24 of known plant blocks four times a second; a chunk's plant positions are listed once when it loads. Plants
with moving parts (a snapping head, a lashing vine) spawn a short-lived anchored creature while someone is within 16
(speed 0, no push, like the old sky-island plant), removed when they leave. **Every plant tells** (a pose, a synth
sound, particles, at least 0.4 s) and has a clean answer (burn, cut, sneak, shoot from range). Each drops its part and,
5% to 10%, a **seed**: planted, it guards your base and ignores its planter, their party and tamed creatures (an owner
in the block entity) (B). Damage below is at H3 and scales with the tier's damage multiplier.

| # | Name | Worlds (tiers) | Looks like | Tell → what it does | Numbers | Answer | Drops |
|---|---|---|---|---|---|---|---|
| 1 | Snapjaw | dust, spore, living (H2 to H5) | a pair of toothed leaves on a knee-high stalk | a click as the leaves part (0.4 s) → bites 4 and holds you 1 s | within 2; 20 health; regrows 30 s | strike first from 3; fire | jaw fibre, seed |
| 2 | Lashvine | spore, living (H3 to H5) | a faint raised vine pattern round a maw flower | the soil ripples (0.5 s) → grabs within 3 (1.5 sneaking), drags 1 block a second to the maw, slows 70%; the maw bites 2 a second | vine 12 health | hit the vine; sneak | vine cord (rope) |
| 3 | Burst Bulb | spore, radiation (H3 to H5) | a swollen veined bulb | swells and hisses (1 s) → a poison cloud, radius 3, 6 s, 2 a second (the spore filter stops it) | within 2.5; regrows 60 s | shoot it from range | spore sac (a gas canister input) |
| 4 | Spitter Bloom | spore (acid), volcanic (fire) (H3 to H5) | a turret flower on a block-high stem | its throat glows (1 s) → a glob every 3 s, 3 plus acid (wears armour) or burning | range 14; 24 health | cover; shoot it | acid or fire gland |
| 5 | Thornwall | dust, living (H2 to H4) | bramble hedges 2 to 3 high | none (it is a wall) → 2 and knockback 4 on touch; grows a block a game day into the air beside it (inside its patch) | burns in 5 s | fire; shears | thorns (arrow tips) |
| 6 | Seed Mortar | living, spore (H3 to H5) | a squat pod plant with a tall nozzle | the nozzle swings to you → lobs a pod 8 to 18 away that ticks and glows 1.5 s, then bursts (radius 2, 5, no block damage) | 30 health; a pod every 4 s | keep moving; get close (it cannot hit within 6) | blast seed (a throwable) |
| 7 | Drift Bladder | spore, hot cloud, radiation (H3 to H5) | a clear gas bag 1 to 2 across, drifting | popped → a gas cloud; near fire, lava or a lit torch → explodes (radius 3, 6, breaks soft blocks) | 8 health; drifts 0.5 a second | tap it with a gas tap | gas cell (hydrogen) |
| 8 | False Fruit | living (H3 to H5) | a fruit bush or an ore cluster that pulses slightly out of rhythm | used or mined → bites 5 and runs off on root legs | the runner: 25 × tier | watch for the pulse; the scanner marks it | false fruit (heals 4, nausea) |
| 9 | Egg Clutch | spore, dust (H2 to H5) | 3 to 6 leathery eggs in a hollow | walk within 2 or break one → 3 larvae hatch (4 health, bite 1); the nearest nest grows angrier | eggs 6 health | sneak past; break from range | egg white (food), larva gel |
| 10 | Pitcher Pit | living, spore (H3 to H5) | a wide flower mouth flush with the ground (1 × 1 or 2 × 2), a slick rim | step on the rim → slide in → acid nectar 1 a second; climb out (2 high) | | look down; cover it with a block | nectar (heals 3, slows 5 s), seed |
| 11 | Shock Reed | ocean, radiation (H2 to H4) | tall reeds in shallow liquid | touch it, or stand in its water within 3 → a shock of 3 and a 0.5 s stun; in rain, within 5 | 10 health | cut it from dry ground | conductor fibre (a copper wire stand-in) |
| 12 | Frost Lily | ice (H3) | a pale blue flower with frosted leaves | (an aura) slow 30% and −20 °C within 4 | 12 health; breaking it: a cold mist 3 s | the heater module | frost petal (cooler module input) |
| 13 | Ember Thistle | volcanic (H3 to H4) | a spiky orange thistle | brush past → on fire 3 s; lights gas | 6 health | walk round; water | ember seed (a fire starter) |
| 14 | Lure Bloom | dark rogue (H5) | a glowing blossom (light 12) on a mound | its light flickers (0.5 s) → a jaw snaps up from under it, 8 | 40 health | throw something at it; creatures set it off too | lure light (a lamp with no fuel) |
| 15 | Tumble Burr | dust, in storms (H2 to H3) | rolling thorn balls | none: blown by the storm at its speed → 3 on a hit; breaks on blocks | 4 health | shelter; a shield | burr fibre |
| 16 | Glasscap | crystal (H3) | a crystal mushroom up to 2 high | struck or walked into → shatters: shards in radius 2, 3 and bleeding 3 s | 10 health | mine it with a pick for a clean break | glass splinters (lens input) |
| 17 | Bounce Lily | living, spore, crystal | a broad pad | step on → thrown 8 up (the fall still hurts) | | use it to climb: a friendly hazard | the pad (place it at home) |
| 18 | Strangler Canopy | spore, living forests (H4 to H5) | hanging vines in giant fungi and trees | a vine drops 0.6 s after you pass under → lifts you 3 and holds, 2 a second, until cut | vine 15 health | cut upward; a blade in hand frees you | strangler rope |

## 5.4 Planet hazards by kind

OPEN_SPACE_NOTES 5.7 settled meteor showers (3.5 s marked ground, 5% leave star iron), storm warnings (25 s) and
lightning on gas worlds. Per kind, on top of today's dust storms and blizzards:

| World kind | Weather and events (tell → effect) | Answer |
|---|---|---|
| Airless rock | micrometeor showers (the ground sparkles 3 s → 1 a hit, chips exposed blocks); day/night swings of +110 and −150 | a roof; the shock-pad and heater modules |
| Cold dust | dust storms (exist: sight 16, a push), dust devils (exist), tumble burrs in storms | Sand Seals module (5.7) |
| Ice | blizzards (exist); geysers on a 20 to 40 s timer (rumble and steam 2 s → thrown 12 up); snow bridges over crevasses that give way unless you sneak; slush (slow) | sneak on snow; the scanner shows hollows |
| Volcanic | ash fall (sight 24); lava bombs (a whistle and a marked circle 2 s → radius 2, 6, fire); poison gas from vents; eruptions every 15 to 25 minutes (the sky reddens 60 s first) | a roof; the cooler module |
| Crystal | crystal hail (the sky glints 20 s → 1 every 3 s under open sky; leaves crystal dust); singing storms that make glasscaps burst | a roof; Prism Ward |
| Toxic spore | spore fog (sight 12, poison without a filter); acid rain (1 every 2 s unsealed, wears armour) | the spore filter; a sealed suit |
| Ocean | long storms, waterspouts; pressure below 60 deep | pressure braces |
| Radiation | flares (a 60 s HUD warning → radiation +2 outside cover for 90 s); rad pools | radiation baffles; cover |
| Hot cloud | acid rain always; lightning in storms (a strike every 4 to 8 s within 64; the weather code's `strike` exists); pressure 2 | a sealed suit, a lightning rod |
| Dark rogue | no sun: light is life; light hunters; −200 | lamps (and knowing when to put them out) |
| Shattered | gravity patches (a shimmer 2 s → ×0.2 or ×3 for 20 s); falling fragments; drifting rocks | Void Tether module |

In code: the card gains `hazards: [{kind, every, tell, radius, damage}]` read by an events system next to `bodyStorm`;
lava bombs and hail as projectiles; flares through the suit's radiation number.

## 5.5 The Custodians: guardian machines with alert levels

**Story.** The old builders who raised the Silent Observatory left machines on the worlds that hold their relics. They do
not care about the rift; they keep their worlds. They take E's idea of a planet-wide alarm with five levels and A's
facility guards, and they are **the source of the electronics ladder** (SHIP_KIT_NOTES 5.2), so a hard fight with them
pays.

**The machines**: box robots fit our box rigs exactly; their low-poly shaper (`assets/creature_lowpoly_machines.cpp`)
gives panel seams and lit strips in the ship kit's art (dark metal panels, orange and blue light strips).

| Machine | Rig | Health (× tier) | Attack (tell) | Role | At once | Drops |
|---|---|---|---|---|---|---|
| Mote | wisp: a floating sphere with a lens | 16 | none; scans 2 s with a cone of light | patrol and witness | 2 per pylon | scrap, copper wire |
| Lancer | wisp with fins | 24 | a beam, 2 every 0.5 s while it sees you (1 s charge) | combat drone | 6 | scrap, focus lens |
| Mender | wisp with arms | 20 | none; heals other machines 4 a second within 8 | healer: kill it first | 2 | servo |
| Caller | wisp with an antenna | 22 | none; after calling 6 s the next wave comes at once | caller: kill it first | 2 | logic core 20% |
| Hound | quad | 50 | pounce 6 (0.6 s crouch), a short flame | four-legged | 3 | servo, power cell |
| Bulwark | biped | 120 | cannon 8 (1.2 s glow); a front shield that stops 80% | mech | 2 | power cell, lattice chip |
| Colossus | a three-legged walker | 600 at H3 | stomp 10, beam 4 every 0.25 s, launches lancers | optional boss (5.7) | 1 | heart core |

**Presence per world** (on the card): **none** (living worlds and most others), **low** (barren and dust: a pylon here
and there), **normal** (crystal, shattered, radiation), **high** (worlds with old builder ruins), **frenzied** (5% of
ring-3 worlds: level 1 the moment you land, heat counts double).

**Pylons**: slim towers of old builder metal with a glowing ring, placed near relics (ruins, ring-crystal veins,
starheart). Each keeps two motes. Breaking one (80 × tier) is a crime but ends its motes.

**Heat and crimes** (0 to 100 per player per world; at 100 the level goes up and heat starts again):
- mining a custodian-marked block within 32 of a pylon (ring crystal, starheart, old alloy, relic blocks): +40;
- killing peaceful creatures near a pylon: +25 each after the second in 60 s;
- hitting a machine: level 2 at once (if lower); breaking a pylon: level 3;
- wiping out a whole wave: +1 level (fighting brings more, as in E).

| Level | Name | What comes | How to lose them |
|---|---|---|---|
| 0 | Calm | motes patrol; a mote that sees a crime within 22 scans you | — |
| 1 | Noticed | 2 lancers and a mender in 6 s | out of sight 20 s |
| 2 | Pursuit | every 15 s: 3 lancers, a mender, a caller | out of sight 20 s |
| 3 | Hunt | as 2, and 2 hounds | out of sight 40 s, or 12 blocks underground, or a sealed room with its door shut |
| 4 | Siege | as 3, and a bulwark; waves every 12 s | as level 3 |
| 5 | Purge | as 4, and the Colossus (once per world per game day); waves every 10 s | leave the world (beam up or take off), or destroy every machine within 64 (back to 4) |

**Fair play**: marked blocks show a faint glyph when looked at (the Survey lens shows them from afar); nothing above
level 2 for a crime you could not have known; every machine has its tell. **HUD**: five pips at the top right that fill
and pulse, a heat bar beneath, a synth sting at each level.

**In code**: `sim/custodians.cpp` (new `LevelSystem`: heat per player per realm, the level rules, waves through
`spawnCreature`), EventBus hooks for block breaks, deaths and hits, pylons and marked blocks stamped by `planet_gen`, the
pips in `ui/hud.cpp`, the machines in `mobs.json`, `models.json` and their shaper.

## 5.6 Shared boss rules

- **Arena and wake**: each boss has an arena place on its world's card (`places: [{kind: "arena", boss, x, z, r}]`)
  stamped by `gen/arenas.cpp` (new) when those chunks are made; it wakes when someone enters the circle (the keepers
  rule, generalised to body realms; the Lunar Warden's wake code becomes the first user).
- **Reset**: if every player is outside r + 16 for 30 s, the boss goes back to its post at full health and sleeps; its
  minions go (A's cocoon).
- **Leash**: it never follows past r + 8. Bosses with home ground do worse than turn back: taken out of their arena they
  heal 1% a second and hit ×1.5 (D).
- **Tells**: every hit of 6 or more has a tell of at least 0.6 s (a pose, a glow, a sound, marks on the ground);
  arena-wide attacks 1.5 to 2.5 s, always with a safe spot.
- **Vulnerability windows**: after its biggest move each boss stands open 2 to 5 s and takes ×1.5.
- **Weak points and armour**: per-part damage in `mobs.json` (`"parts": {"throat": 2, "plates": 0.25}`) applied where
  the blow lands (`rigHitPartAny` already says which part); `"weak": {"blunt": 2}`, `"resist": {"fire": 0.5}`.
- **Phases** at listed health shares, each with a 1 to 2 s change (the boss kit does this at 50% today; generalise to a
  list).
- **Enrage**: after 6 minutes in a fight, +10% damage every 20 s (I's rule, slower).
- **Players**: +60% health per extra player in the arena (fixed when it wakes); every player in the arena rolls its loot
  (D's bags); a shard drops once per world.
- **Bar**: the boss bar shows its phase marks; many-part bosses show small bars for their parts.
- **Rewards**: a heart crystal is certain on each boss's first kill (our bosses drop them at 30% to 60% today).
- **Fighting again**: optional bosses have a summoning item made from their own drops (D); shard bosses can be fought
  again at their arena with a rift sliver (5.8) for their materials, not the shard.

## 5.7 Sixteen bosses

Health is solo (5.6 adds for more players); hits are typical blows. "Shard" marks the seven that guard the Rift Shards.

**1. The Lunar Warden** (exists; the prologue) — the Moon (H1), the Silent Observatory.
- Today: 280 health, hits 7, a brute that charges and leaps and calls three regolith mites.
- Proposed second phase at 50% (and 320 health): the dome's four great lenses swing round and each focuses a sunbeam
  spot that follows you at 2 blocks a second (3 every 0.5 s; break a lens, 12 health, to stop it); it leaps to the dome's
  rim and calls dust crawlers.
- Weak: the elbow of its lance arm (×2) when it stumbles after a missed charge (2 s).
- Drops: the star chart (exists; for the jump coil), moonsilver, the warden's lens (Survey lens II), a heart crystal, and
  an old builder's log that says where the shards fell (5.8).

**2. The Dune Maw** (Shard I) — Rust (H2).
- Arena: the Dry Sea, a salt lake 64 across at the bottom of the great canyon, with six salt pillars.
- Body: a serpent of 12 segments, 1.6 thick, its head 3 across and ringed with teeth. Health 450 (shared); hits 7 to 8.
- Phase 1 (to 60%): a ridge of dust shows where it swims. Every 8 to 10 s it breaches under you: a 1.2 s tell (a ring of
  rising dust, a rumble), a bite of 8 in radius 2.5 that throws you 6; it arcs and dives, its segments open to blows for
  2.5 s. Breaching into a salt pillar stuns it 4 s, mouth open.
- Phase 2 (to 25%): a dust storm fills the canyon (sight 16); it hunts by your footsteps (sprinting and digging draw it,
  sneaking slows it to a crawl); three sand bursts (4 each, range 16, a 0.8 s rear-back); 3 rust crawlers every 30 s (at
  most 4).
- Phase 3: it rides the surface 8 s at sprint speed, then dives; the shard glows between its middle segments.
- Weak: the throat ×2 while stunned; the middle segments ×1.5 in phase 3; head and tail plates ×0.25.
- Drops: **Rift Shard I**, maw plates 6 to 10 (armour, hull lining), maw teeth 3 (spear heads), heliotite 12, the Sand
  Seals module blueprint (dust storms no longer blind you), a heart crystal.
- Unlocks: the Rift Compass wakes; the **suit Mk 3 (pathfinder) blueprint**.

**3. The Forge Titan** (optional) — Brimstone (H3).
- Arena: the caldera, a basalt ring 48 across round a lava lake, four coolant springs at the rim.
- Body: a brute 6 tall of cinder rock, lava in its seams, two vents on its back. Health 520; hits 8.
- Phase 1: a ground slam (1 s fist raise) sends a ring 6 out (7; jump it); a fist sweep (8, 0.7 s wind-up); after three
  slams its back vents open for 4 s (×2).
- Phase 2 (50%): its seams glow white and touching it burns; it hurls three lava bombs in an arc (2 s whistle, circles on
  the ground, radius 2, fire). Lure it through a coolant spring: it hardens and cracks (×1.5 for 6 s, stunned 2 s).
- Weak: the back vents ×2, the cooled body ×1.5; its front ×0.5.
- Drops: the titan heartstone (the core part of the Keel Kit Mk 3; a reactor upgrade), cinderite 10, fire opal 4 to 8,
  the Forge Lining module blueprint (heater and cooler in one), a heart crystal. Again: a forge horn from its shell.

**4. The Hollow Mother** (Shard II) — a frost world of ring 1 (H3).
- Arena: an ice cavern 40 under the surface, a dome of blue ice with six egg sacs on the walls and a meltwater pool.
- Body: an eighter 4 across, a clear ice shell over glowing organs. Health 650 (and six sacs of 25); hits 8 to 9.
- Each living sac gives her 10% resistance; a sac hatches three frost weevils when broken and every 40 s (at most 8).
- Phase 1: frost spit (three globs, chill); an ice patch (the floor slick for 10 s); a leap (1 s crouch, 9).
- Phase 2 (50%): she climbs the dome and drops icicles (their shadows 1 s first, 5 each); she breaks the pool's ice and
  dives, rising under a player (rings of bubbles 1 s first).
- Weak: the belly sac ×2 while she rears to leap (0.8 s).
- Drops: **Rift Shard II**, the mother's shell (cold-proof plating), frost glands 4, nebulite 6, the Thermal Lining
  module blueprint (heater II), a heart crystal.
- Unlocks: the **jump drive Mk 2 blueprint** (its nebulite from ring 1's ice worlds).

**5. The Geode Choir** (Shard III) — a crystal world of ring 1 (H3).
- Arena: a great geode, a hollow ball of crystal 36 across with three resonance pillars.
- Body: a floating crystal heart with five orbiting shards; it sings in chords. Health 700; hits 6.
- At 66% it splits into three choristers of 150, smaller and faster (C's and D's splitting). Below 10% each rushes to
  merge with another: a merge heals the whole by 100, so catch them apart.
- Attacks: a shard volley (an orbiting shard glints 0.5 s, then flies: 3); a resonance pulse (2 s charge, a ring of 6
  that passes through crystal: hide behind a resonance pillar); a beam that bounces once off the geode wall (4 every
  0.5 s).
- Weak: blunt weapons ×2, arrows ×0.25 (they bounce); strike a resonance pillar with a hammer and it rings, stunning the
  choir 3 s (once per pillar per phase).
- Drops: **Rift Shard III**, choir crystal (prism weapons, lenses), ring crystal 6, the Prism Ward module blueprint (−20%
  ranged damage), a heart crystal.
- Unlocks: the **suit Mk 4 (deepfarer) blueprint**.

**6. The Swarm Mother** (optional) — dust or living worlds, rings 1 and 2 (H2 to H4, scaled).
- Arena: a resin nest mound 30 across with 12 egg clutches.
- Body: a winged eighter queen. Health 500 at H3; hits 6 to 7.
- She waits in her chamber until four eggs are broken (E's nest rule), then calls swarm flies (6 every 15 s, at most 12,
  only 3 biting at once), lobs spitballs (an arc, a 2.8 burst, 5) and charges (a 1 s wing buzz).
- Phase 2 (40%): she seals herself in resin for 8 s and heals 10% unless you break the resin (60).
- Weak: the wings ×1.5 (break both and she lands).
- Drops: royal wax, queen wings (a glider upgrade), the swarm caller (fight her again), a heart crystal.

**7. The Bloom Queen** (Shard IV) — a spore world of ring 2 (H4).
- Arena: the hive heart, a cavern of fungus and wax combs; she is rooted in a 9 × 9 bed in the middle.
- Body: a bulb flower 3 high with four tendrils (segmented arms of 40 each). Health 900 and the tendrils; hits 9 to 10.
- Phase 1, rooted: tendril lashes (a 0.7 s coil, 9); spore bursts (a cloud, radius 4, 8 s: poison 2 a second without a
  spore filter); seed mortar volleys (three pods). Cut all four tendrils and she reels 6 s, petals open.
- Phase 2 (50%): she uproots and hooks three vines into the walls, hauling herself about (D); bites (10); births swarm
  flies (6 every 20 s, at most 12). Drawn more than 32 from her bed she heals 1% a second and hits ×1.5.
- Weak: the core ×2 while her petals are open; fire ×1.5.
- Drops: **Rift Shard IV**, queen's heartwood (an alien wood), sporesilk 8, royal jelly (heals 10, cures poison), the
  Spore Filter II module blueprint, a heart crystal.
- Unlocks: the **jump drive Mk 3 blueprint** (its voidglass from ring 2's radiation worlds).

**8. The Pale Colossus** (Shard V) — a radiation world of ring 2 (H4).
- Arena: a crater of fused glass 56 across with three rad pools and glass spires.
- Body: a brute 8 tall with glass skin, its core visible in its chest. Health 1,000; hits 10 to 12; radiation 1 within 8
  (2 in phase 2).
- Phase 1: a stomp (1 s lift, a ring of 6, 10); a fan of five glass shards (0.8 s); a grab (1.2 s reach; holds 1.5 s,
  6, drops you from 4 high). Every 25 s it vents: its chest opens 4 s.
- Phase 2 (40%): it kneels in a rad pool and heals 1.5% a second; break the pool's three rim blocks (30 each) to drain
  it. Flares: it brightens 2 s, then everyone in its sight takes radiation +2 for 10 s (hide behind the spires).
- Weak: the core ×2.5 while venting; the knees ×1.5 (break both, 120 each, and it kneels 5 s).
- Drops: **Rift Shard V**, colossus glass (voidglass 10), the lead heart (the Lead Weave module blueprint: radiation
  baffle II), a heart crystal.
- Unlocks: the **suit Mk 5 (starborn) blueprint**.

**9. The Deep Leviathan** (optional) — an ocean world of rings 2 and 3 (H4).
- Arena: a trench with air pockets in kelp caverns and a lit shelf to stand on.
- Body: a huge swimmer 24 long with a lure on its brow. Health 1,100; hits 11.
- Attacks: circling bites (a pressure wave 1 s first); a tail slam on the shelf (1.2 s rise); a whirlpool that pulls you
  off the shelf (fight the pull 4 s); its lure (look at it and you drift toward it).
- Every 30 s it surfaces at the shelf to breathe: its gill slits take ×2 for 5 s.
- Drops: abyssal pearls 4, leviathan bone (pressure braces), the brow lure (a sea lamp), a heart crystal.

**10. The Magma Wyrm** (optional) — volcanic worlds of rings 2 and 3 (H4 to H5).
- Arena: a lava sea with basalt islands and a coolant spring on two of them.
- Body: a flying serpent of 16 segments of lava rock. Health 1,000; hits 11.
- Attacks: it dives into the lava and bursts out under an island (the lava glows 1.5 s first, lava spray); fire breath
  across an island (a 1 s inhale); struck segments shed burning rocks.
- Weak: segments it has just dragged through a coolant spring, or hit with frost ammo, turn dark and take ×2 for 6 s.
- Drops: wyrm scales (heat armour), fire opal 8, a heart crystal.

**11. The Mimic Grove** (optional) — a living world of ring 3 (H5).
- Arena: a grove of twelve great trees; four are mimics, each holding a heart (150).
- The grove is one creature: roots burst up under you (the ground cracks 1 s, 8); fruit bombs fall (a shake 1 s first);
  strangler vines. When a heart dies the others move to new trees (the bark ripples as they go).
- Drops: heartwood saplings (a living wood that heals those in its shade), false fruit seeds, a heart crystal.

**12. The Lantern Stalker** (Shard VI) — a dark rogue world of ring 3 (H5).
- Arena: a clearing in the lightless forest ringed by lantern trees and lure blooms.
- Body: a long-limbed strider, black and indigo, with a cyan lure on a stalk over its head. Health 1,150; hits 12 to 13.
- It hunts by your light: with a light in hand or on your suit it always knows where you are; in the dark it loses you
  after 4 s and hunts by sound.
- Phase 1: a pounce (a 0.6 s crouch as its lure dims, 13), then back into the dark (unseen beyond 10 unless lit); a lure
  flash (a 0.5 s brightening: look away or your screen darkens 3 s).
- Phase 2 (50%): it snuffs every light within 24 (torches pop off as items, your suit lamp goes out for 10 s) and four
  bodiless lures appear round the clearing; the true one's light wavers.
- Weak: the lure ×2.5. Break it (60) and it is blind: it hunts only by sound, takes ×1.25 and hits ×1.3 (a choice).
- Drops: **Rift Shard VI**, the lure heart (a lamp that needs no fuel and shows hidden creatures), the Night Eye module
  blueprint (see in the dark), umbral pearls 4, a heart crystal.
- Unlocks: the **Heart Drive blueprint** (it also needs the Rift Key and starheart).

**13. The Drift Matriarch** (optional) — space: an asteroid bubble in a ring-2 or ring-3 system.
- Arena: the bubble round the ship, rocks to hide behind.
- Body: a void ray 20 across. Health 800; hits 10; its rams break 2 to 4 hull blocks.
- Fought on a spacewalk (jetpack, tethers) or from a ship turret (SPACE_IDEAS_2 d.8): it rams the ship (a long arc and a
  call 2 s first), calls drift jellies, sings an ion storm (screens fill with noise 20 s, breakers trip).
- Weak: four gill-lights along its wings ×2; break all four and it drifts stunned 8 s.
- Drops: ray hide 10 (hull lining), the matriarch pearl (a jump cell with +50% range), a heart crystal.

**14. The Custodian Colossus** (optional, again and again) — any custodian world at level 5.
- Body: a three-legged walker 9 tall. Health 600 at H3, scaled by tier above (about 1,200 at H5); hits 10 to 12.
- Attacks: a stomp (1 s lift, a ring of 6); a sweeping beam (2 s charge, 4 every 0.25 s); three lancers every 20 s.
- Weak: its three knees (150 each): break two and it falls, its core open ×2 for 6 s.
- Drops: a heart core (electronics, the top step), colossus plating.

**15. The Starheart Engine** (Shard VII) — a shattered world of ring 3 (H5).
- Arena: floating fragments round a broken core; custodian pylons on four fragments.
- Body: the custodians' greatest machine, a brute 7 tall anchored to the core fragment, with a beam arm and a grinder arm
  (150 each). Health 1,400 and the arms; hits 12 to 14.
- The custodians stand at level 4 through the fight (lancers and menders from the pylons; break the pylons, 80 each).
- Phase 1: a sweeping beam (2 s charge, half a circle at chest height: crouch or hide behind a fragment; 4 every 0.25 s);
  a grinder slam on your fragment (1.2 s lift; after two, that fragment breaks away and falls). Breaking an arm ends its
  attacks.
- Phase 2 (50%): gravity pulses: the world's gravity drops to 0.2 for 6 s, then ×2 for 4 s (a hum and a shimmer 2 s
  first); three homing orbs (5 each; they can be shot).
- Phase 3 (20%): its core plate opens (×2); a bulwark every 20 s.
- Drops: **Rift Shard VII**, starheart 12, heart cores 2, engine plating, the Void Tether module blueprint (no drifting
  in zero gravity), a heart crystal.
- Unlocks: **the Rift Key** (the seven shards together in the compass).

**16. The Rift-Crowned** (the heart) — the Centre (H6).
- Arena: the Rift Heart, broken platforms of rift stone (his realm's own blocks) round a well of violet light, and seven
  plinths where the shards' echoes stand. Hits 14 to 16. Three phases, each with its own bar:
- **Him** (600): his own fight from his realm (blinks, his blade, time standing still for 2 s), and in turn one echo of
  each shard boss's signature move, each with its own tell: the Maw's breach, the Mother's icicles, the Choir's pulse,
  the Queen's tendril, the Colossus's grab, the Stalker's lure flash, the Engine's sweep.
- **The Echo Host** (800): he rises into the well, out of reach, and opens four rifts; each sends a pack of creatures
  from one world kind you have visited (A's final summoning, made personal). Close a rift by striking its rim three times
  (50); with four closed he falls, stunned 6 s.
- **The Heart** (1,000): the well becomes a beating heart with four veins to the plinths; he draws on it (heals 2% a
  second while a vein lives; veins 80 each); lightning on you as the boss kit already calls it (a mark 1 s first);
  arena-wide pulses (2.5 s; hide behind a plinth). With the veins cut, the heart lies open ×2. After 10 minutes in this
  phase it pulses every 10 s.
- Drops: **the Heart Shard**, his crown (to wear), the recipe of the rift-forged set. The rift seals for good; then the
  next turning (5.8).

**Their shapes in code** (beyond 5.6's shared rules), in `sim/boss_brains.cpp` styles or a new `sim/boss_styles.cpp`:
- a **worm** style (the Maw, the Wyrm, the Leviathan): a head steering, segments as hit parts following its path, moving
  through soft blocks or liquid without breaking them, breach marks;
- a **rooted** style (the Queen, the Grove): stays put, its parts (tendrils, hearts) as separate small creatures linked
  to it;
- a **floater-splitter** style (the Choir): splits into n creatures and merges again;
- a **machine** style (the Engine, the Colossus): parts that can be broken off, the custodian alarm held at a level;
- **arena devices** as blocks with their own state: egg sacs, resonance pillars, coolant springs, rad pool rims, lenses,
  pylons, plinths;
- the boss kit's attack tables for our own models: a "kit" made of named poses instead of imported clips, so a new
  boss can be mostly data.

## 5.8 The fragment trail

**The story.** When he tore his way out of his own realm the rift did not close clean behind him: it cracked like ice.
Seven shards flew out among the stars, each landing on a world and twisting the life round it into a guardian. The
eighth, the heart of the rift, went with him to the centre of the universe, where every rift meets. The old builders
raised the Silent Observatory to watch for exactly this; its warden guards their charts, and their logs say where the
shards fell. Every shard set in the ship's **Rift Compass** makes it point truer, until the seven together are the key to
the centre.

**The trail.** In each far ring **one shard drives you on and one keeps you alive**:

| Step | Where | Tier | Boss | Unlocks | Its material, found in |
|---|---|---|---|---|---|
| Prologue | the Moon (home) | H1 | the Lunar Warden (exists) | the jump coil (ship repair 8): ring 1 | moonsilver (Moon), sunbrass (Rust) |
| Shard I | Rust (home) | H2 | the Dune Maw | the Rift Compass; **suit Mk 3** | sunbrass, fire opal (home) |
| (optional) | Brimstone (home) | H3 | the Forge Titan | Keel Kit Mk 3's core; Forge Lining | — |
| Shard II | ring 1, one star (frost world) | H3 | the Hollow Mother | **jump drive Mk 2** (ring 2) | nebulite (ring 1's ice worlds) |
| Shard III | ring 1, the other star (crystal world) | H3 | the Geode Choir | **suit Mk 4** (H4) | nebulite, cold quartz (ring 1) |
| Shard IV | ring 2, one star (spore world) | H4 | the Bloom Queen | **jump drive Mk 3** (ring 3) | voidglass (ring 2's radiation worlds) |
| Shard V | ring 2, the other star (radiation world) | H4 | the Pale Colossus | **suit Mk 5** (H5) | voidglass, colossus glass (ring 2) |
| Shard VI | ring 3, one star (dark rogue world) | H5 | the Lantern Stalker | **the Heart Drive** | starheart (ring 3's shattered worlds) |
| Shard VII | ring 3, the other star (shattered world) | H5 | the Starheart Engine | **the Rift Key** | — |
| The heart | the Centre | H6 | the Rift-Crowned | the rift sealed; the next turning | — |

No deadlock: every blueprint's material is found in the ring you are already in, and every suit Mk is in hand before
you can reach worlds that need it.

**The Rift Compass**: an item (and, from stage 6, a panel on the ship's star map). With shard I it marks in violet the
stars within your drive's reach that hold a shard; on a world it points to the arena as the prospector's pick names ore
(within 2,000 blocks). Each shard set in it brightens it. With all seven it is the Rift Key and the navigation table
offers **the Centre**.

**Drive gating**, fitting the code's rings: the jump coil (Mk 1) reaches ring 1, Mk 2 ring 2, Mk 3 ring 3; the Heart
Drive (a ship part from its blueprint, starheart 16, heart cores 2 and the Rift Key) jumps to the Centre (a 90 s tunnel,
30 jump cells). The navigation table lists a far star only when the fitted drive's Mk is at least its ring;
`jumpCost` stays 10 + 2 × ring.

**Shard worlds** (`gen/space_systems.cpp`): the two stars of each ring hold its two shards (which gets which by seed).
That star's first world is forced to the shard's world kind and given an `arena` place. New archetypes in
`data/space/archetypes.json`: **crystal** (rings 1 and 2), **radiation** (rings 2 and 3), **rogue** (ring 3),
**shattered** (ring 3; the floating-island generator), **ocean** (rings 2 and 3, for the Leviathan). Nebulite is added
under the ice of ring 1's frost worlds (60% of them), as well as ring 3's.

**The Centre**: a realm of its own (`REALM_CENTRE` = 23, the top free id, leaving 9 to 22 for more home-system bodies),
small and fixed: the Rift Heart floating in a violet void with a ring of broken rift-stone islands (the floating-island
generator again), its sky the Sky Kit (stage 4) at full colour. H5 hazards and a pull toward the well (gravity 0.6). No
station; no life but his.

**What a fallen shard boss changes** (D's and C's lesson). Until it falls, creatures within 256 blocks of its arena are
**rift-touched** (the existing violet tint, ×1.3 health) and drop **rift dust**. When it falls they fade, and every
world of its system gains **shardglass veins** (a new ore: violet glassy seams, the material of the shard-tier marks for
tools and weapons at the Tool Cradle). 30 rift dust make a **rift sliver**: a sliver marks a world's arena on the map at
once, or wakes a fallen shard boss again for its materials.

**Suits and modules.** Suits Mk 3, 4 and 5 come from shards I, III and V. Bosses give module blueprints: Sand Seals
(Maw), Forge Lining (Titan), Thermal Lining (Mother), Prism Ward (Choir), Spore Filter II (Queen), Lead Weave (Colossus),
Night Eye (Stalker), Void Tether (Engine), beside today's eight modules.

**The keel.** The Forge Titan's heartstone is the core part of the Keel Kit Mk 3: the optional boss that grows the ship.
A later Keel Mk 4 (a hangar wing) could take the Drift Matriarch's pearl.

**The next turning** (the endgame). With the rift sealed the stars move on: a new galaxy seed for the far systems (the
home system and every base stay); every far world one tier higher (×1.4 across); custodian presence one step higher;
the shard bosses back as rift-touched remixes with one more phase (H's remixes), dropping shardglass of a higher mark.
The count of turnings is kept in the save (`lv.info.data["turning"]`), like E's reality counter.

**Multiplayer and portable characters.** The story belongs to the world (`lv.info.data["shards"]`: which are taken, by
whom). Each player in the arena gets the shard's echo in their own record (`p->stats["shards"]`), so the Traveller file
(stage 9) carries what you did into a friend's world while their world's shards stay theirs.

## 5.9 What code changes

| Area | Files | What |
|---|---|---|
| Creature data | `data/space/alien_parts.json` (new), `data/mobs.json`, `data/models.json`, `data/compendium.json`, `data/items.json` | plans, parts, palettes; 28 species; plant heads; custodians; bosses; drops, shards, compass, blueprints |
| Generator | `src/gen/alien_kit.cpp` (new), `gen/space_systems.cpp` | aliens from seed; rosters into cards; shard worlds; new archetypes |
| Registry | `core` registry, `sim/creature.h` | `registerGeneratedMob`; new behaviour flags; part damage, weak and resist maps |
| Brains | `sim/mobai.cpp` and the families | ambush, territorial, burrow, swarm, split, light and sound hunting, nests, alarm, disguise, max attackers |
| Combat | `sim/mob_combat.cpp`, combat | per-part multipliers, vulnerability windows, multi-player boss health, per-player loot |
| Bosses | `sim/boss_brains.cpp` or a new `sim/boss_styles.cpp`, `sim/boss_kit.cpp`, `sim/keepers.cpp` | worm, rooted, splitter, machine styles; pose-based kits for our models; arenas on body realms; reset and leash |
| Arenas | `src/gen/arenas.cpp` (new), `gen/planet_gen.cpp` | arena stamps and devices; flora placement; pylons; geodes, glass plains, darkness, floating fragments |
| Plants | `sim/hostile_flora.cpp` (new), `data/blocks.json`, `data/shapes.json` | plant blocks, states, sensor, seeds with owners |
| Hazards | next to `bodyStorm` in `gen/space_systems.cpp`, `sim/weather.cpp` | events per world kind with tells |
| Custodians | `sim/custodians.cpp` (new), `ui/hud.cpp` | heat, levels, waves, pips |
| Story | `sim/shards.cpp` (new), `sim/ship.cpp` (drive Mk), the navigation table | the trail, the compass, unlocks, the Centre's realm, the next turning |
| Space life | `sim/space_life.cpp` | generated rosters, nests, buried ambushers, rift-touched swap; the Warden's wake moves to the arena rule |
| Look | `render/creature_models.cpp`, `assets/creature_lowpoly_alien.cpp` (new), `assets/creature_lowpoly_machines.cpp` (new) | painted parts; one shaper for aliens; machines in the ship kit's art |
| Sound | the synth | an "alien" voice profile per world kind; boss chords; the custodian stings |

---------------------------------------------------------------------------------------------------------------------

# 6. Twenty steps, in order

Each step names its roadmap stage (7: planet content; 8: progression and the story) and a rough size. Earlier steps are
the ones everything after leans on.

| # | Stage | Step | Size | Why here |
|---|---|---|---|---|
| 1 | 7 | **Weak points and armour**: per-part damage maps, `weak` and `resist`, vulnerability windows, applied where the blow lands (`rigHitPartAny`) | small | every boss and many creatures need it; cheap with the hit test we have |
| 2 | 7 | **Shared boss rules**: arena places on body realms, wake, reset after 30 s, leash, enrage timer, health per extra player, loot per player, phase lists. Move the Lunar Warden onto them and give it its lens phase | medium | proves the rules on the boss we already have |
| 3 | 7 | **The alien kit's data and generator**: `alien_parts.json`, `gen/alien_kit.cpp`, `registerGeneratedMob`, made on the main thread when the galaxy seed is set; a test that one seed makes the same kinds twice | large | the base of all alien life |
| 4 | 7 | **Painted parts and the alien shaper**: the `@alien:` painter, `creature_lowpoly_alien.cpp`, triangle budgets, both looks checked | medium | without it the generated kinds look unfinished |
| 5 | 7 | **New behaviour flags**: ambush, territorial, burrows, swarm, splits, light and sound hunters, nest, alarm, disguise, max attackers | medium | most species and several bosses use them |
| 6 | 7 | **Rosters per world**: fill each far card's `life`; tier multipliers; drops by parts; odd worlds; compendium lines | medium | far worlds stop borrowing home animals |
| 7 | 7 | **The home system's species** (hopper, dust crawler, crater tick, dune skimmer, rust beetle, sand lurker, brine wader, sulphur crab, magma slug, vent spitter) on the Moon, Rust and Brimstone | medium | the first worlds everyone visits get their own life |
| 8 | 7 | **Hostile flora**: the sensor system, owner-aware seeds, flora lists on cards, the first six plants (snapjaw, lashvine, burst bulb, spitter bloom, thornwall, seed mortar) | medium | the owner's "hostile plant life", on the worlds that exist |
| 9 | 7 | **Hazard events per world kind** with tells: micrometeors, geysers, snow bridges, lava bombs, ash, hail, acid rain, flares, gravity patches | medium | worlds feel different and the suit modules matter |
| 10 | 7 | **The Custodians**: the machines and their shaper, heat and levels, pylons and marked blocks, HUD pips, their drops into the electronics ladder | large | a world-level threat and the source of high electronics |
| 11 | 8 | **New world kinds**: crystal, radiation, rogue, shattered, ocean archetypes; nebulite under ring 1's ice; their 18 species and the other 12 plants | large | the shard worlds need them |
| 12 | 8 | **The story frame**: shard state, the Rift Compass, the observatory log after the Warden, violet marks on the star map (with stage 6), rift-touched creatures, rift dust and slivers | medium | the trail becomes visible |
| 13 | 8 | **Gates**: drive Mk checked at the navigation table; blueprint unlocks; suits Mk 3 to 5 behind shards I, III and V | small | turns the loop into "upgrade to go further" |
| 14 | 8 | **Boss styles**: worm first, then splitter, rooted and machine; pose-based kits for our own models; arena devices as blocks with state | large | the shard bosses are built from these |
| 15 | 8 | **Shard I**: the Dune Maw in the Dry Sea on Rust; the Forge Titan on Brimstone (optional) | medium | the first shard is in the home system |
| 16 | 8 | **Shards II and III**: the Hollow Mother and the Geode Choir in ring 1; drive Mk 2 and suit Mk 4 | medium | |
| 17 | 8 | **Shards IV and V**: the Bloom Queen and the Pale Colossus in ring 2; drive Mk 3 and suit Mk 5 | large | |
| 18 | 8 | **Shards VI and VII**: the Lantern Stalker and the Starheart Engine in ring 3; the Heart Drive and the Rift Key | large | |
| 19 | 8 | **The Centre**: realm 23, the rift jump, the Rift-Crowned's three phases, the ending; then the next turning | large | the owner's "last shard at the centre" |
| 20 | 7, 8 | **Optional bosses** (Swarm Mother, Deep Leviathan, Magma Wyrm, Mimic Grove, Drift Matriarch, Custodian Colossus) with summon items; shardglass veins; bounties on aliens at the stations' job boards; hazard seeds as base defences | large | many bosses, as the owner asked, and reasons to go back |

---------------------------------------------------------------------------------------------------------------------

## Sources (local study copies, read only)

- **The side-on space sandbox**: `monsters/generated/` (body plans, part files and part parameters, palettes, ranged
  skills), the hand-made monster folders (walkers, crawlers, fliers, ghosts, space), `monsters/boss/` (boss types,
  health, phases), `behaviors/monsters/boss/` (behaviour trees, read for order, thresholds and timings),
  `leveling/levelingmultipliers.functions`, `terrestrial_worlds.config`, `celestial.config`, `biomes/surface/` (spawn
  profiles, status hazards, weather pools), `weather.config`, `spawntypes/`, `treasure/monster.treasurepools`,
  `objects/obstacles/`, `objects/traps/`, `objects/biome/` (hazard objects), `quests/story/` (order and kinds of goal
  only), `dungeons/missions/` (what each mission holds).
- **The voxel space game**: `configs/animals/`, `configs/critters/` (the body builder's parameters),
  `configs/aitemplates/`, `configs/voxels/` (touch damage), `configs/progression/` (task kinds and their order),
  `configs/worlds/`, the quest file list.
- **The open-space reference**: the robot globals (guardian machines, health, limits), the experience spawn table
  (alert-level waves), the gameplay globals (presence odds and timers), the creature globals (nests, burrowers), the
  creature generation archetype tables.
- **The planet-crafting game with a backpack**: the file list (hazard folders) and the English text table.
- **The side-on dig-and-build game**: `NPC.cs` (boss numbers and flags), `Main.cs` (invasion sizes, readiness checks),
  `WorldGen.cs` (ore seeded by smashing altars).
- **The block-world adventure**: `Server/NPC/Roles/` (boss phases, outbreak roles, templates).
- **The slow voxel survival game**: `entities/lore/` (the two bosses, the alarm creature).
- **The top-down settlement game**: `entity/mobs/hostile/bosses/` (health by difficulty), its endgame mission data (tier
  scaling).
- **The single-player online-style RPG**: `NPC.cs` (enrage, leash) and its damage-check event.
- **The farming game**: its monster data table.
- **DokuQuest**: `data/mobs.json`, `data/mob_traits.json`, `data/models.json`, `data/space/*.json`,
  `data/compendium.json`, `data/items.json` (suits, modules, keels, story items), `src/sim/boss_brains.cpp`,
  `boss_kit.cpp`, `keepers.cpp`, `space_life.cpp`, `rift.cpp`, `creature.h`, `creature_rig.h`, `suit.h`,
  `src/gen/space_systems.cpp`, `planet_gen.cpp`, `space_bodies.h`, `src/world/dims.h`,
  `src/assets/creature_lowpoly*.h`, `src/render/creature_models.cpp`.
- No pictures were opened for this pass.
