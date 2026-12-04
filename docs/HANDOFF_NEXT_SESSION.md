# Handoff for the next session (1 December 2026, updated overnight during the space expansion)

One Opus 5.5 session takes over everything from here. The owner moved off parallel agents because eight at once used
30% of his 5-hour allowance in minutes: **work alone, or with at most one agent at a time, and only when a piece is
clearly separate.** Read CLAUDE.md first, then this file, then `docs/HANDOFF_SMOOTH_WORLD.md` (older smooth-land notes).

## Where things are
- **Worktree:** `/home/matt/Documents/DokuQuest-Rewrite-main/.claude/worktrees/smooth-world`, branch `smooth-world`.
  Everything below "merged" is on it. Released as 1.0.0-alpha.43 "Beyond the Sky" (2026-12-04, the owner asked) and pushed
  to the default branch `rewrite-2026-11-15` and `android`. From here: **never push or release until the owner has played it.**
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

## The space expansion (2026-12-01, overnight: the owner asked for all of it, working through docs/research/SPACE_IDEAS_2.md)
Research notes: docs/research/SUIT_AIR_PACK_NOTES.md, PLANETS_FUEL_TRAVEL_NOTES.md (from the owner's decompiles; no names).
Built and committed (each with tests or a playtest in tools/playtests/space_*.json, ship_*.json, suit_air.json):
- Ship designs (gen/ship_designs.cpp; 5 hulls, layouts, airlocks, fabricators; test_ship). Space models (assets/item_lowpoly_space.cpp).
- Suits (sim/suit.*, assets/suit_armour.cpp: painted armour materials per Mk; Grp::Suit; net "su"), air and sealed rooms
  (sim/rooms.*), zero gravity and packs (sim/space_move.cpp), exposure and radiation (sim/suit.cpp placeClimate/suitHazards).
- Fabricator, beam targets and pads, beacon limits, the manual (data/space/lore.json).
- The other worlds (gen/planet_gen.cpp from data/space/bodies.json; realms 5-7; skies in render/sky.cpp + sky.glsl globe),
  their blocks and pictures (tools/port/space_planets.py, space_tiles.py), refinery (furnace kind), creatures (sim/space_life.cpp).
- Travel (sim/ship.h/.cpp: orbit, fuel, nav destinations, trips; ui/nav_screen.cpp).
- Ship computer: processor and assembler (sim/shipcomp_cpu.*, shipcomp_asm.*; test_shipcomp), its font (sim/shipcomp_font.h).
- Ship computers in the world (sim/shipcomp.*: devices, the ShipComputers level system; render/monitor_layer.cpp;
  ui/computer_screen.cpp with the on-screen keyboard; every bridge has one).
- The waystation (gen/station_realm.*, REALM_STATION 8; sim/station.cpp stalls in gold coins from data/space/station.json,
  the med bay; ui/trade_screen.cpp; the shipyard console; sim/station_jobs.cpp + ui/jobs_screen.cpp, data/space/jobs.json).
  Guests' deals and jobs go to the host as "content" actions (sim/content.cpp), their jobs come back in SELF "jb".
- Places on the worlds (gen/planet_gen.cpp places(): landers, camps, rigs, the Moon's observatory; tools/port/space_places.py;
  the Lunar Warden wakes in sim/space_life.cpp, drops the Star Chart, which the jump coil repair now needs).
- No Skylands in new worlds: layout 3 (world/dims.cpp); portals, /tp, far view guarded with dimInWorld; the story chapter
  "Beyond the Sky" and six dragons (sim/rpg.cpp); the hollow crystal grows only in layout-3 worlds (gen/decorate.cpp) so
  older worlds' land stays block for block (test_structures' golden hashes). The worlds you've set foot on: stats "worlds".
- Keels (sim/ship_keel.cpp, data/space/keels.json): the build zone aboard, keel kits growing a lower deck (Mk 2) and wings
  (Mk 3) into empty space only; the record keeps "hatch" and "lowerDeck". Playtest ship_keel passes on all five designs.
- Suit modules (tools/port/space_modules.py, sim/suit_modules.cpp; suitOf counts them; the suit piece's tag "mods"), the
  suit bench. The boots' fall damping is now applied (sim/controller.cpp).
- Impossible-size allocations log a backtrace (src/common/common.cpp stands in for the library's __throw_bad_alloc).
- Jumps (gen/space_systems.cpp: six stars from the seed, worlds from data/space/archetypes.json; far realms 32 + star*8 +
  world; setGalaxySeed in Level; ship.cpp navDestinations with jumps; nebulite and the Starborn suit, tools/port/space_far.py).
- Faults in flight (ship.cpp startFault/faultTick/clearFault; the world rule shipFaults; the ship's wrench). The Clipper's
  tank and jump panels moved inside (test_ship's walk no longer goes through doors; repairs match a panel a step away).
- Life support and air canisters (sim/rooms.cpp inLifeSupportedRoom; sim/suit.cpp; sim/suit_modules.cpp).
- Building blocks (tools/port/space_hull.py paints and adds them; space_faces.py registers them).
- The ore scanner and the hull welder (sim/space_tools.cpp). The redstone port (sim/shipcomp.cpp device 4).
- Space sounds (audio/ambience.cpp: AudioScene vacuum/offWorld/aboard, set in client/client_fx.cpp).
- The system map (ui/nav_screen.cpp systemMap). Guests: the ship's record goes out with ENV "st"; deals, jobs, courses and
  computers go to the host as "content" actions (sim/content.cpp); their jobs come back in SELF "jb".
Playtests for all of it: tools/playtests/space_station.json, space_observatory.json, space_jobs.json, ship_keel.json,
suit_modules.json, space_jump.json, ship_faults.json, space_base.json, space_tools.json, computer_redstone.json (run them
with `timeout -k 20`; see below). After a data patch, run ninja before a playtest: the build copies data/ next to the game.
- Commissioning (sim/ship_commission.cpp: survey from the Ship Keel, rec "commission" carried out by ShipSystem's tick once
  the ship realm's chunks are there, i.e. when someone boards; design "custom" with rec "custom" = the layout,
  gen/ship_designs.cpp setCustomShipLayout/customLayoutFromJson; ShipLayout::standOff).
- Weather on other worlds (gen/space_systems.cpp bodyStorm; render/sky.cpp; client/client_fx.cpp blowing grains and sound;
  sim/suit.cpp blizzard cold). Greenhouses (sim/worldsys.cpp greenhouseOk; breathleaf in sim/rooms.cpp's fill).
More playtests: space_storms.json, space_greenhouse.json, ship_commission.json. In playtests on Smooth worlds, an air fill
doesn't remove the land's own density: build up in clear air. Two uses of a block need a few hundred frames between them.
test_catchup's "no tick over 4 ms" fails on this PC at the commit before tonight too (6 to 11 ms): a limit, not a regression.
- Drift jellies round the ship (sim/space_life.cpp jellies; tools/port/space_creatures.py), electronics
  (tools/port/space_electronics.py, which also changes the machines' recipes, so it runs after them), standing at the
  waystation (sim/station.cpp stationStanding/stationPrice; Player::data "standing", to guests inside SELF "jb").
- Far stations (world/dims.h isStationRealm, REALM_FAR_STATION0 24 + star; StarSystem::station/stationKey "s3st";
  sim/ship.cpp orbitRealm/placeName/navDestinations; render/sky.cpp), each with its own jobs (sim/station_jobs.cpp
  stationJobs(lv, realm)). Stall lines with a world "flag" (the Star Chart after warden_moon); guests' deals by item.
More playtests: space_jellies.json, space_far_station.json.
Next: a second ship (each ship its own realm), factions, alien creatures from body plans, a rover; the Android sync when
the owner asks.
Known:
- The Android alpha.42 sync is open (memory: dokuquest-ship-android-too).
- The rare "worker job failed: std::bad_alloc" is FIXED (1c0ac7e6): assets/pack_armor.cpp packArmorPieces was filled
  lazily with no lock from the worker threads; render/creature_models.cpp packMobs the same. Both now build once.
- Two smoke runs hung for hours after SIGTERM, each spinning a core (one after that bad_alloc at load, one at shutdown
  after its test finished). Use `timeout -k 20` on runs. If one hangs again, attach gdb for every thread before killing it.
- dq-test-gameplay's "flint and steel lights a fire" and test_net's "a friend picks up their dog" can fail when 5 suites run
  at once; each passes alone.

## Still open (in rough order of value)
1. **The black carried animal**: still not reproduced (deer, cow, pig, chicken, sheep, duck, rabbit; both looks; flat and
   Smooth land; the owner's renderer, pack and GPU). The owner says it happens picking up and setting down animals. Ask:
   which animal, carried or after setting it down, day or night, indoors or out, a screenshot. (The carried animal is
   drawn from a fresh one of its kind, render/carry_draw.cpp restCreature: not its own coat or variant.)
2. The rope item still hangs as rope blocks (climbable); only the grappling hook's rope hangs free (sim/rope_swing.h).
   The owner also asked for chains with real physics: not started. The table/bench "glitchy when walking near or against
   them" is not reproduced (ask what it looks like).
2b. test_mesher has 6 failures (carve cc, white_bed at face 2) from before 2026-11-30's mesher work (checked against the
   mesher of the commit before it).
3. quads-2 left: a part knocked off shows only on the import; seats ~0.25 over the brown bear's lower back.
4. Older: invisible bumps in dungeons (not reproduced), audio dropouts (no cause found).
4b. Test robustness: on a busy machine (four suites at once while other work runs) test_content, test_life and test_net
   crashed and test_death failed because their test chunks hadn't loaded within their wait (the crashes are in the tests'
   own code past that wait: wayGo, main). Each passes on its own. test_ragdoll now stops in that case; the others could too.
5. **Later (D)**: structures, villages and dungeons decorated (taverns, crypts, alchemy and mage rooms, storage), the
   owner's forgecdn reference shots (look only). Only tavern_4 is known so far: ask for the others.

Done in the session of 2026-11-30 (afternoon): the furnace and blast furnace with ingot moulds (tools/models/kiln.py,
sim/furnace_grid, render/hands_furnaces), station items drawn from their models (assets/item_models.cpp
buildStationItem; the icon cache keyed on the shape and model files), chunks counting their edits (render/env_layers.cpp
rescans at once), chests and barrels lifting their own lids with Hands-on off, dye and trim tags over the network,
the look switch redrawing icons in the background (assets/icons.cpp update), the leggings item's hem (trimHem), fallen
remains' drawn boxes (sim/fallen.h setFallenDrawnBoxes), fires to 128 blocks, things on Smooth land aimable over the land
in their cell (sim/physics.cpp pendingLand), pickup by body distance, the kangaroo's own rig (tools/port/kangaroo_rig.py)
and hoppers' hop.

Done in the session of 2026-11-30 (evening): chests on slabs and barrels' buttons where they're drawn (sim/hands.h
BARREL_HINGE_*, barrelButtonAt; restAt), the smith's hammer recipe (tools/port/smith_hammer.py), bodies on Smooth land
(sim/ragdoll.cpp counts the land), a gap too low for you is a wall (sim/land_physics.cpp landResolve; test_smooth_move
--jumps surveys a saved world's caves), hearts tinted by the effects where they are kept (ui/hud.cpp), things seated by the
land as drawn under their corners and the land banked under other blocks (render/mesher.cpp drawnTop, seat), flowing
liquid on Smooth land a layer over it (render/mesher.cpp liquidLayer; pools' edges pour down: landDropBeyond), ghouls'
eyes not glowing (mobs.json "eyeGlow", sim/creature.h), bridging on Smooth land (sim/player.cpp sneaking corners and the
lip; sim/controller.cpp the lip's side, liftBodiesOnto), vines and lichen on the drawn surface and flat, sculk sensors'
tendrils (Sway::Tendril, the shader's 96..127; glow and light while their signal is up), the grappling hook's free rope
(sim/rope_swing.h, Player::ropeHold/ropeStep, render/content_layers.cpp drawRopes).

## Changelog
docs/CHANGELOG.md "Unreleased" has everything merged so far; keep "Removed Herobrine." last.
