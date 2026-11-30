# Handoff for the next session (30 November 2026, updated after the merge-and-queue session)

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

## Done since the first handoff (all on smooth-world, tested, in the test build; nothing pushed)
- The six branches merged (quads-2, small-2, dragons-2, armour-2, tools, armour-items); the scratch sheets of each in its
  agent worktree's build/scratch. Conflicts resolved as the old notes said; the icon cache key has the tile pictures again.
- Things set down at an angle (world/placement.h placeRecMatrix/placeLocal/placeWorld; sim/hands.h handsLocal/handsWorld/
  handsFrame; worldBoxes SHAPE_UNPLACED): lids, grids, slots, outlines, cracks and aim follow the turn. test_placement.
- The crafting table a plain desk (tools/models/desk_shape.py); the enchanting book shows over the hands-on table; the
  jukebox record round and centred.
- Furnaces cook on a grid (sim/furnace_grid.h): one piece a cell, heating and becoming its ingot in place; slot 0 from
  hoppers deals into the grid and out to slot 2; old saves' four spots fold in.
- Box models turn twice ("rotation": {..., "then"}: assets/pack_models.h packBoxTurn); shape boxes turn too ("rot":
  world/shapes.h shapeBoxTurn, drawn only; a shape gives its own box for collision and aim).
- Campfire: a teepee of logs and sticks with a cook rack; food hangs on the spit (tools/models/fireplace.py,
  station_work campfireSpit).
- Fire is particles (render/fire_fx.h): campfires, grill, braziers, fire blocks, lit furnaces, torches within 24 blocks,
  flaming arrows, burning creatures and players; out to 64 blocks; flame pictures gone.
- Our own station models for everything (tools/models/kiln.py furnace/blast/smoker as round panel shells, chest.py,
  barrel.py, stations.py anvil/grindstone/jukebox/enchanting/smithing/cartography/still + recipe book); the imported
  geometry and its 41 pictures are gone. Station pictures by marker "dq:tex_top|side|bottom|front".
- Large chests off (sim/chest_work.h DOUBLE_CHESTS); older doubles open as two halves.
- Low-poly items: hand cannon, rocket launcher, ember crown, ice skates, loose tool heads (their tool's shape without the
  haft, HAFT_GROUP); helmet items domed. A shader pack without the low-poly planes: those meshes use the game's own shader.
- Caves fade into dark fog; townsfolk walk up Smooth land's slopes (hops 1442 -> 591 in the smooth audit); Smooth land's
  running water makes for the nearest drop (a stream, not a fan). Changelog has all of it.
- Checked: dragons under the legacy GL 3.3 renderer; frame-time bench with four dragons (+0.4 ms avg, p99 same).

## Still open (in rough order of value)
1. **The black carried animal**: not reproduced (pig, chicken, sheep, cow, duck, rabbit; both looks; flat floor and Smooth
   land). Ask the owner which animal and where. A real fault on the path was fixed (the carried pose per look).
2. Fallen remains: the drawn low-poly bodies (a traveller's cloak) reach past their outline boxes (sim/fallen.cpp
   remainsBoxes uses the rig's parts; the drawn shape is client-side: needs a hook).
3. Gold leggings item: a ragged hem of stray bits (several rows of its picture), iron a dark sliver under it.
4. Water on Smooth land's slopes still looks stepped (the sim now runs it down; the surface could hug the land).
5. quads-2 left: a part knocked off shows only on the import; seats ~0.25 over the brown bear's lower back.
6. Network players' held armour without its dye; icons rebuild on a look change (one stall); with Hands-on Stations
   off an open station chest/barrel is drawn as the old cube; fires past 64 blocks show only their light.
7. Older: invisible bumps in dungeons (not reproduced), audio dropouts (no cause found).
8. **Later (D)**: structures, villages and dungeons decorated (taverns, crypts, alchemy and mage rooms, storage), the
   owner's forgecdn reference shots (look only).

## Changelog
docs/CHANGELOG.md "Unreleased" has everything merged so far; keep "Removed Herobrine." last.
