# Handoff for the next session (30 November 2026)

One Opus 5.5 session takes over everything from here. The owner moved off parallel agents because eight at once used
30% of his 5-hour allowance in minutes: **work alone, or with at most one agent at a time, and only when a piece is
clearly separate.** Read CLAUDE.md first, then this file, then `docs/HANDOFF_SMOOTH_WORLD.md` (older smooth-land notes).

## Where things are
- **Worktree:** `/home/matt/Documents/DokuQuest-Rewrite-main/.claude/worktrees/smooth-world`, branch `smooth-world`.
  Everything below "merged" is on it. Nothing is pushed: **never push or release until the owner has played it.**
- **Owner's test build:** `~/Documents/DokuQuest-Smooth/test-build` (`./play.sh`; `./play.sh launcher`). Refresh it with
  `tools/dev/refresh_testbuild.sh` from the worktree after a build (keeps `user/`, his copy of worlds/settings).
  Picture sheets for him go in `~/Documents/DokuQuest-Smooth/` (several are there: animals-*, armour-, dragons-,
  skeletons-, player-model-renders-3). **Keep all files under ~/Documents**; never make folders elsewhere.
- **His real game folder** `~/.local/share/DokuQuest` (worlds, settings): never write to it; copy a world to scratch to test.
- **Tests:** `tools/dev/run_suites.sh TAG test_a test_b ...` runs them 4 at a time with their own userdirs (set JOBS=2 if
  anything else is running). Known failure: `test_mesher` has 6 white_bed carve failures (old, not ours).
- **Headless runs:** `SDL_VIDEODRIVER=offscreen ./build/dokuquest --userdir X --create W --seed S --smoke-script s.json`
  (no Xvfb on this PC). Smoke actions: `src/client/test_script.cpp` (cmd, tp, look, view, give, setBlock, fill, key,
  mouse, shot, screen, setting, anchor, creatureSheet, itemSheet (armour-items branch), dropItem, mobData...).
  Settings in the scratch userdir's settings.json, e.g. `{"charLook":1}` for the low-poly look. The game's locale reads
  "0.5" as 0 in `atof`: don't pass decimals through environment variables. Hands-on animations take ~90 frames to come up.
- **Build:** `cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DSDL_PIPEWIRE=OFF && ninja -C build` (12 threads).
  A new worktree may need `third_party/miniupnpc` symlinked from the main checkout.

## The owner's rules (also in CLAUDE.md and memory)
- Commits local, message prefixed `[claude] `, last line `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`.
  The worktree guard rejects compound shell commands mixing git with other commands and heredocs: run git commands
  alone, write scripts with the file tools.
- Patch notes (docs/CHANGELOG.md, "Unreleased" draft) never mention Herobrine and end with "Removed Herobrine."
- Every release also merges into `android` (only when he says release).
- No hunger, no phantoms, full controller support in every menu.
- Never name other games, mods or their authors in code, comments, data or docs. References he sends (Rising World,
  decompiled models, screenshots) are for looking only: **never copy third-party geometry, data or assets**.
- Opus 5.5 only; Fable only if he names it for a piece of work.
- **Don't stop at "what still falls short"**: keep working through the shortfalls. If a usage limit stops work, resume
  as soon as you can without asking.
- Direction: everything moves from cubes to the game's own **low-poly style** (Options → Player → Character Look =
  Low-Poly, `charLook()==1`; the voxel look stays as it was).

## Merged on smooth-world this round (all tested, in the test build)
Smooth land default; round cactus/pumpkin/melon; worn-ground village paths; stone kilns, cloth desk (now to be changed,
see below), fireplace ring + cooking grill (to be changed); torches where aimed on walls; book held by its sides; the
skins guide (How to Play → Players & skins); blink finds each skin's eyes (`findSkinEyes`, `skinTone` in assets/skin.cpp);
Kait's skin (face read from the hands; slim arms kept); player model third pass; skeletons and fallen adventurers as
bones on the shared body; worn armour fitted to body and bones; every four-legged animal, the small animals (birds,
fish, squid, snakes, insects, bats, turtle, frog, spiders, aerwhale) and the dragons/drakes in the low-poly style;
cow double horns fixed; smoker/blast furnace no longer ask to "open the hatch".
Low-poly creature code: `src/assets/creature_lowpoly*.{h,cpp}` (builder, kit, farm, quads, dragons, small/sea/crawl),
species registered in `creature_lowpoly.cpp` (farm, quad, dragon, small); tests `test_lowpoly`, `test_lowpoly_animals`,
`test_lowpoly_dragons`, `test_lowpoly_small`; sheets via the `creatureSheet` smoke step.

## Unmerged branches (local, in this repo; each was cut from smooth-world)
Merge each into smooth-world in the order below, rebuild, run the suites named, look at it in game, refresh the test
build. Expected conflict spots: species registration lines in `creature_lowpoly.cpp`/`creature_lowpoly_build.h` (keep
every family's line), `render/creature_sheet.cpp` (cell options: keep all), `item_models.cpp` `itemModel()` and
`ui/icons.cpp` (tools vs armour items both rewrite item keys), `tools/test/lowpoly_animals_test.cpp` (it counts only farm +
four-legged species), and `data/models.json` (one line: take theirs, then rerun `python3 -I tools/port/bird_coats.py data`,
idempotent). The agents' scratch scripts and sheets are in each worktree's `build/scratch`
(`.claude/worktrees/agent-<id>/build/scratch`; the worktree names are in `git worktree list`).

1. **`lowpoly-quads-2`** (last 05b4e6b4). Done and tested at 3648f887: the 20 creatures that `data/local_models` imports
   replace (bison, brown bear, crocodile, elephant, gazelle, kangaroo, moose, raccoon, snow leopard, tiger, crow, toucan,
   hummingbird, roadrunner, bald eagle, seagull, orca, lobster, rattlesnake, green snake) draw our own low-poly bodies in
   the low-poly look (the sim keeps the import's rig; hits on our body count as the import's nearest part; riders sit on
   the higher back); knee/hock bends, lion ruff, horse mane/tail volume, feathery axolotl gills, leg bands, baby ragdolls.
   WIP 05b4e6b4 (fuller lion mane, stronger hocks) builds, test_lowpoly_animals 87/0; rerun the other suites
   (test_lowpoly_small, test_lowpoly_dragons, test_lowpoly, test_anim, test_mobs, dq-test-gameplay, test_life).
   Gotchas: a part knocked off shows only on the import; seats can float ~0.25 over the lower back (brown bear).
2. **`lowpoly-small-2`** (last 4e9fdf10 WIP on aff9e83c). Builds; test_lowpoly_small 225/225. Trappings (moss,
   barnacles, crystals, ferns, cobwebs, egg sac, lily pad, crest, harpoon) shaped on the body; see-through insect wings;
   baby proportions; frog mouth/brows; squid fins; bat finger bones; seagull/roadrunner/eagle/crow painted coats
   (`tools/port/bird_coats.py`, run from data_patches.py). Not yet seen rendered: render the sheet, check by eye, run the
   other suites, take an in-game spider wall/ceiling shot.
3. **`lowpoly-dragons-2`** (last 1425929f WIP). Bent digitigrade legs, wings folded against the flank (new `foldWing()`
   in sim/dragons.cpp, also changes the voxel look's folded pose), one smooth torso, a new head with the jaw shut at rest,
   upright tail tips, calmer scales, frill colours, hatchling proportions (`Species::baby` hook). test_lowpoly_dragons
   149/149 before the last tweak (arm membrane taper): rebuild, rerun it and the seven other suites (test_anim and
   test_endstory may check the dragon pose), check by eye, run the legacy GL 3.3 renderer and the frame-time bench with
   dragons (tools/bench/run.sh with /summon steps added to a route copy).
4. **`lowpoly-armour-2`** (last 8b3a3e2c WIP). Done: the "mauve" was cloth hoods mixed with the metal's tint (now fixed,
   also in the voxel look), chestplate shaped for a rib cage on bones, pauldron caps, closed vertical hems
   (`PartBuild::edges`), the 3D sets' crowns/horns/wings/crests/capes back as low-poly pieces (slot budget 1,600).
   test_lowpoly 175/0. WIP: a limp body at its living size; leggings hide leg rags (not checked in game). To do: fallen
   hit boxes (plan: `sim/fallen.cpp remainsBoxes` = union of rig box and drawn box, test first); **shader packs** (a pack
   overriding voxel.glsl/creature.glsl loses the low-poly planes: detect and fall back for low-poly meshes); sheet; suites.
5. **`lowpoly-tools`** (last 0f0792dd WIP). Done at 7dab20a0: every tool/weapon kind low-poly in look 1, painted from its
   picture; mixed tools keep section order, haft colour, gems, charged glow; flail chain swings; voxel look unchanged.
   test_lowpoly_tools 140/0 (392 items, 36 kinds). WIP shape fixes (hoe, knife guard, paintbrush, grapple rope) not
   retested. To do: rerun the seven suites, dropped-items shot, sheet. Left: hand cannon and rocket launcher still voxel;
   loose/forged heads voxel; icons rebuild on look change (one stall).
6. **`lowpoly-armour-items`** (last 8e191ff6, all built and tested). Armour items as hollow shells from the worn shells
   (dye/trim/mixed as worn), shields in planes with rim/boss/straps, horse and wolf armour; icons follow the look.
   test_lowpoly_armour_items 44/44, test_lowpoly 169, test_attachments 125, test_immersive 116, dq-test-gameplay 181,
   test_metal 166. Left: ember crown and ice skates voxel; stray bits under gold/diamond leggings; network players' held
   armour without dye; helmets read as bucket helms. Smoke ops `itemSheet`, `dropItem` come with it.
7. **`lowpoly-stations`** and **`fire-and-fixes`**: no code yet (just set up). Their findings are in the queue below.

## Work queue after merging (the owner's latest test, 30 Nov; in his words where it matters)
**A. Workstations (his priority).**
- Furnace and blast furnace: "fuel should stack in how it used, still sure, but then have the grid of slots like Rising
  World where you load up your ore for smelting into ingots where you see it heat up and melt into ingots". Smoker the
  same with food. Keep slots 0/1/2 as the classic input/fuel/output so hoppers and the screen still work. (sim/hands.cpp,
  sim/worldsys.cpp tickFurnace, render/hands_furnaces.cpp; models from tools/models/kiln.py.)
- Crafting table: "does not need the bulky white cloth, I meant the white cloth from my texture" (the table-top picture);
  the cloth boxes bury items on it. Make it a plain desk with the table_top picture on top (tools/models/desk_shape.py).
- "The chest lid breaks on the angles. All benches and stuff their grids and hitboxes don't align on angles."
  Cause found: PlaceRec (offset/yaw/tilt) is applied only by the mesher and collision boxes; `handsBlockPose`,
  `handsNorthLocal`, `handsFromNorth` ignore it (used by hands*.cpp, pile_layer.cpp, station_work_layer.cpp,
  magic_fx.cpp, hands_carto.cpp, build.cpp), and `placeRecApply` takes the box round each turned box (too big). Fix: a
  placement matrix + inverse in world/placement (tilt, yaw about the cell middle, offset), `handsLocal/handsWorld`
  combining it with the facing turn, switch every caller; in raycastBlocks test unturned boxes by turning the ray.
- Campfire: "should have more like small logs or sticks in a triangle shape in a 3D way like one expects a campfire to
  look like"; "cooking is done on the campfire like in Rising World over the cook rack". (tools/models/fireplace.py,
  sim/camping.cpp, station_work.cpp campfireSpot.) References: https://rising-world.fandom.com/wiki/Category:Crafting_Station ,
  .../Primitive_furnace , .../Cooking_Grill (look only; never name it in code).
- Chests: overhaul to a low-poly wooden chest with bands and a hinged lid, our wood textures; "maybe we don't need double
  chests for now" (keep saved doubles working as two singles). Barrels "more barrel like". Furnace, blast furnace, smoker
  "and all the work stations" less blocky. The tracked hands models in data/local_models/hands include imported
  third-party geometry: replace with our own models, don't edit them.
**B. Fire and three bugs.**
- "Fire should be less a texture card and more real particle fire, this goes for anything on fire" (campfires, fire
  blocks, lit furnaces, torches, burning mobs/players, fire arrows): rising, flickering, fading flames, embers, smoke,
  keep the light; cheap (budgets, distance). Fire planes today: render/mesh_shapes.cpp (campfire/brazier), fire blocks;
  torch flame particle in render/env_layers.cpp. Tests needing particles/meshes must link dqclient (test_fire etc. are
  dqcore only).
- Enchanting table "shows no book but I hear one": render/magic_fx.cpp MagicLayer::drawBooks skips the book when
  settings.handsStations is on (default) while the update still plays "book_page". Draw it above the hands-on model's top.
- Jukebox "records are more oval and don't sit in the centre": render/station_work_layer.cpp ~465 scales the disc
  (0.55, 0.864, 0.055): use one scale and centre on the disc model (item_parts.cpp "disc", built centred).
- "Picking up an animal and putting it back down makes it go completely black": not found yet. Suspects: a low-poly part
  texture left 0 (shader samples an unbound unit); setDownCarriedCreature (sim/mob_carry.cpp) reloading with another
  model/variant key; restCreature (render/carry_draw.cpp). Reproduce headless with charLook 1, test first.
**C. Then:** the rest of each branch's "left" list above; the older open items: water flowing down Smooth land's slopes
like a fluid (it spreads by cells; owner: "water should simulate actual fluid to a certain degree"), invisible bumps in
dungeons (not reproduced), deep caves showing sky (check in game), townsfolk hopping on slopes (a land-step jump rule
made it worse; see test_npc_paths --smooth), audio dropouts (investigated: no code cause found; music gaps are by design).
**D. Later (he said "after we get the ground work done"):** overhaul structures, villages and dungeons to be decorated,
immersive and fun to explore, like his reference shots of taverns, crypts, alchemy/mage rooms and storage
(https://media.forgecdn.net/attachments/1517/257/tavern_4-png.png and the other forgecdn links in the 30 Nov message:
storage_example1/2, crypt_area, alchemy_area, mage_area, tavern_1..9_6).

## Changelog
docs/CHANGELOG.md "Unreleased" has everything merged so far; add each merged branch's lines (plain words, no other game
names) and keep "Removed Herobrine." last.
