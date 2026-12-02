# DokuQuest — handoff for a fresh session (written 2026-12-02, ~00:30)

> **UPDATE 2026-12-02 (session 2 ended):** read `~/Documents/DokuQuest-Smooth/handoff-2026-12-02/HANDOFF_SESSION2_FINAL.md`
> FIRST. It supersedes §3–§5 below (≈55 merges since, the in-flight branches, the owner's new rules and the port plan).


Read this whole file first. It replaces the long chat that built everything below. You are the lead: you plan, brief
agents, merge, test, refresh the owner's test build and report to the owner in plain words. The owner pays per use and
the last session burned usage too fast — see "Working efficiently" before doing anything.

---------------------------------------------------------------------------------------------------------------------

## 1. Where everything is

| What | Where |
|---|---|
| Repo | `/home/matt/Documents/DokuQuest-Rewrite-main` (read its `CLAUDE.md`) |
| Main line | branch **`smooth-world`**, worktree `.claude/worktrees/smooth-world`, HEAD **4bdd7b57** (all merges below are in it) |
| Owner's test build | `~/Documents/DokuQuest-Smooth/test-build` (`./play.sh`; uses `./user` as its game folder). Last refreshed at **1ac0a435** — everything merged after that is NOT in it yet |
| Owner's real game folder | `~/.local/share/DokuQuest` — **read only, never write** (copy its `settings.json` into scratch userdirs for shots: Base pack, modern renderer, shader 4, 3440×1380) |
| Durable copies of this session's notes | `~/Documents/DokuQuest-Smooth/handoff-2026-12-02/`: `owner_vision.md` (the owner's own words), `agent_rules.md`, `agent-notes/*.md` (each paused agent's own status), `briefs/*.md` (the briefs used), `tools/` (the reference mesh decoder/renderer `render.py`/`decode.py`, `measure.py`/`loft.py`, `c7_measured.json`, `apply_debug.py` for ship-debug, `proctech.txt` = 254 upgrade templates, `impl.patch` for suit-fixes, `tablet_ref_small.jpg`) |
| Earlier, shorter handoff | `docs/HANDOFF_2026-12-02.md` (same facts, written during the pause) |
| Roadmap | `docs/PLAN_EXPANSION_ROADMAP.md` (status section kept current) |
| Designs | `docs/superpowers/specs/2026-12-01-*.md` (ship kit, low-poly ships, universe, first milestone, tablet, procgen) |
| Research | `docs/research/` — `PROCGEN_OPEN_SPACE_NOTES.md`, `PROCGEN_VOXEL_SPACE_NOTES.md`, `PROCGEN_SIDE_ON_NOTES.md`, `PROCGEN_DIG_BUILD_NOTES.md`, `CORVETTE_PARTS_NOTES.md`, `SHIPS_AND_STATIONS_NOTES.md`, `OPEN_SPACE_NOTES.md`, `SUIT_AIR_PACK_NOTES.md`, `CREATURES_AND_BOSSES_NOTES.md`, `CHARACTER_CREATOR_NOTES.md`, `DIRECTION_NOTES.md`, `SHIP_SOUNDS.md` |
| Reference decompiles | `/home/matt/Documents/Decompiled/` — `no-mans-sky-decompiled` (the main model; corvette builder parts in `assets/models/common/spacecraft/biggs/`, tables in `assets/metadata/reality/tables/`), `starbound-unstable-decompiled`, `cubic-odyssey-decompiled`, `terraria-decompiled`, plus others |
| Owner's target pictures | `/home/matt/Pictures/Screenshots/`: the ship — `image_c5683052.jpg` (landed, port front quarter), `image_613bd.jpg` (landed, glass cockpit, legs), `image_43e106b3.jpg` (space, front quarter), `image_94b68f2b.jpg` (space, side, door + ramp); inside — `image_94b1835b.jpeg` (cockpit), `image_c40c99b9.jpeg` (bridge); main menu — `maxresdefault.jpg`; plus their many playtest screenshots `Screenshot_20261201_*.png` |
| Memory | `~/.claude/projects/-home-matt/memory/` (`MEMORY.md` index; DokuQuest entries hold the owner's standing rules) |

Every paused agent's work is a branch with its own worktree at `.claude/worktrees/agent-<id>` (`git worktree list`).
Those agents belonged to the old chat — you cannot message them. Start **new** agents and point each at its branch,
its worktree (or a new one from the branch) and its note in `agent-notes/`.

---------------------------------------------------------------------------------------------------------------------

## 2. What the owner is making (the end goal)

DokuQuest is the owner's own voxel game (a C++ rewrite of their HTML/JS original) being turned into a blend of **No Man's
Sky** (the main model), **Starbound**, **Cubic Odyssey** and **Terraria**, in the game's **own low-poly look**:

- **The loop:** start aboard a broken-down ship in orbit over Home; beam down; gather resources split across the
  starting system's worlds; repair the ship step by step; travel to the Moon, Rust, the gas giant Thane and its moon
  Brimstone; reach the jump; then an **endless galaxy** of procedurally generated systems and planets.
- **Everything real:** every planet or moon seen in the sky is a real place you can fly to and land on; atmospheric
  skies; no faked backdrops. Every player can be anywhere in the universe at once (multiplayer); waystones/portals with
  live windows work across planets.
- **Ships like the reference's corvettes:** modular; built and upgraded at a **space station's ship workshop** when docked
  or landed; blueprints bought (= exact part) or salvaged from wrecks (= random variant roll); the reference's own build
  limits. Modules are **low-poly meshes inside and out**, measured from the decompile's corvette parts; blocks only as the
  placeable deck and an invisible collision/air volume, so a ship is a **mobile base** you build inside. The starting ship
  is the **scout**, matching the owner's example pictures; cockpit_d (or c9 — owner to pick from a sheet) as its nose.
  Landing gear, ramps, a lift, thrusters with real flames, wings, add-ons; hyperdrive range upgrades to jump systems.
- **Stations like the reference's:** low-poly, variants per system, fly in through the mouth to a hangar; traders, folk,
  the galaxy trade terminal, a bank (gold coins stay physical and are cashed in/out at terminals), the ship workshop, AI
  ships arriving and leaving. Later: derelict freighters to board, asteroid fields and mining.
- **Procedural everything, the references' way:** seeds; part trees for plants, creatures, rocks, structures, ships,
  multitools, upgrades; planet records with palettes from the owner's **DokuQuest Base** resource pack; terrain kinds;
  placement rules. Studies done for all four references.
- **Progression by gear only** (no skill trees): gear levelling, gems, **tech upgrade modules** (rolled "template#seed",
  classes C/B/A/S) for the multitool, suit and ship; **multitools** (modes: mining laser with heat/overheat, scanner,
  terrain tool, weapon, build/weld/salvage/paint where they fit) powered by a **craftable battery/energy charge**.
- **Survival in space:** oxygen like Astroneer — the home world breathes; other worlds drain the suit tank; tethered near
  your ship; tether posts and an oxygenator make air trails; tank upgrades. Jetpack like No Man's Sky: **infinite in
  zero-g, a short recharging boost on planets**, tech upgrades, **real flame plumes**; zero-g movement with **automatic
  braking (dampening) on by default** (a basic control, not a tech chip) and a drift toggle.
- **Immersion first:** real body in first person; **no menus in the world** — screens are touched where they stand,
  crafting happens at hands-on stations (the fabricator too), crates/lockers open like chests and barrels; the inventory is
  a held **glass tablet** in both hands; a **visor HUD** when the helmet is on, O2 on the HUD, and in third person a **light
  bar on the back of the helmet showing O2**. Beds work anywhere (ship, any planet, station) and set spawn there.
- **Look:** low-poly everywhere (never Minecraft-style) — creatures, plants, trees, items, tools, props, ships, stations;
  blocks only for player building and villages; **all art painted in the Base pack's hand** so it belongs. The home world
  too: every plant, tree and creature low-poly.
- **Menus:** a main menu like Starbound's (logo top, slanted tabs bottom-left) over a live view of wherever the player last
  was; every menu in the tablet's glass theme; **everything fully controller-driven** (the character creator included).
- **Sound:** ship sounds and warnings true to the references, ambience and music per place (done; keep extending).

The owner's full words, in order: `handoff-2026-12-02/owner_vision.md`. When they give example pictures or say "like
reference X" and the decompile has it: **decide from that and build; don't ask**. Ask only what nothing settles.

---------------------------------------------------------------------------------------------------------------------

## 3. Done and merged on smooth-world (as of 4bdd7b57)

- Ship kit blocks, low-poly props, the room skin; the scout reshaped long and low with a big doorway into a warm interior
  (timber, lantern pools, cool light bars, holo displays), cube machines as props, floating strips fixed.
- The ship as **modules**: framework (`src/assets/ship_parts.h`, `src/assets/ship_parts/*`, `tools/port/ship_parts/*.py`,
  `tools/port/ship_modules.py`, `data/space/ship_modules.json`, `src/sim/ship_modules.h`, `src/gen/ship_shell.h`), families:
  cockpits (c7-style glass tube WIP look), habs, engines, thrusters, wings, legs (3 gear kinds), lift, engine/wing families
  (twin/ring/pod/caged drives, side + RCS thrusters, pod/delta/blade/nacelle wings), add-ons (scanners, shields, turrets,
  generators, hoppers, cargo pods, lights, decoration); variants on the part-tree picker (bought fixed, salvaged rolled,
  saved ships keep cuts); landed/flight states; the **lift ride**; the **station ship builder** (`sim/ship_builder.h`,
  `ui/ship_builder_screen.cpp`) on the stations' hook; keel growth retired; every new world starts aboard the scout.
- **Stations** (variants by seed, hangar/concourse/decks, folk, bank + wallet, trade terminal, workshop pad, traffic).
- **Universe:** real system model and sky kit, 32-bit realm ids, many places live in multiplayer; the **starting system**
  (Sun, Home + Moon, Rust, Thane, Brimstone) with resources from the references and the repair path.
- **Generation core:** `src/common/seeds.h`, `src/common/part_tree.h`, `src/gen/planet_record.h`, `terrain_layers.h`,
  `scatter.h`, `data/space/palettes.json` (from the Base pack), `planet_kinds.json`, `terrain_kinds.json`; the five named
  worlds as overrides; old saves' visited far worlds keep their old land.
- **Planet life** on the four starting worlds: rock/decor kit, plant kit, creature kit as part trees (`data/parts/*.json`),
  hostile plants, guardians, mining tiers, gadgets; contour bands fixed.
- **Creature bodies fixed** (frogs, turtles, fuselings, joins; `test_creature_integrity` over all 468 models).
- **Every item low-poly** (goods + consumables, ~860 models; coverage tests).
- **Tablet** inventory (glass, held in both hands, Stats/Tech/Pets tabs, creative fitted, carabiner hip hang); gear-only
  progression; active tech chips; clothes over the network.
- **Character creator** (chosen parts only, 13 peoples, rounded head, bare feet, belts) and the starting suit.
- **Screens used where they stand** and crates opening (first version).
- **Sounds** (ship set, warnings, ambience, music by place).
- **Oxygen and tethers** (posts, oxygenator, tanks, air tech, warnings).
- Shrine of Renewal removed; the content system's destructor restored (fixed a test_smooth crash).

---------------------------------------------------------------------------------------------------------------------

## 4. Paused work — exactly where each stream stopped (all on their own branches, NOT merged)

Each line: branch @ head — state — next. Details in `handoff-2026-12-02/agent-notes/<name>.md`.

1. **home-life** @ ab5ee0b5 (stage 2 = 2f3cee08 done/tested; stage 3 WIP, not built). Stage 2: 141 home small plants on the
   plant kit (`data/parts/home_plant.json`, `render/mesh_home_flora.cpp`, `tools/port/home_flora.py`). Stage 3: home trees
   drawn low-poly over unchanged blocks, 110 more plants (251 total: cave, Nether, End, corals, crystals, chorus, cattail,
   succulents), a "no creature left voxel" check. **Next:** build, run `test_home_flora` and `test_creature_integrity`, then
   give **every creature the check lists a real low-poly body** — the owner still sees blocky emu, platypus, horse, guster,
   enderman on the home world (their top complaint). Still uncovered plants: cobweb, fire, carpets, cocoa.
2. **suit-fixes** @ f2bf2a7a (WIP, not compiled). Helmet inner lining (no see-through); gloves via one look (`playerSpec`
   in `render/char_layer.cpp`) for every hand view; the suit's sleeve in first person; `checkSuitFixes` in
   `tools/test/look_test.cpp`; `tools/impl.patch` lets you show the test failing first. **Next:** build, prove, shots.
   **Then add:** the visor HUD in first person with the helmet on, O2 on the HUD, and the O2 light bar on the helmet's back.
3. **world-screens-2** @ 68bd1ea4 (WIP, building, tests not run). Text fits every in-world screen (shrink/wrap/cut at a
   word, `screenFit` step); the fabricator as an in-world station (holo recipes vs your bag, PRINT, the part grows on the
   bed, take by hand). **Next:** run `tools/playtests/world_screens_fab.json` and suites; then **crates/lockers/cabinets open
   like chests and barrels** with the same hands-on scene (not started).
4. **tablet-scale** @ b1b980df. Built: GUI Scale/Text Size drive the tablet (`ui::tabletZoom`), the layout checker
   (`ui/layout_check.cpp`, `tools/playtests/tablet_layout.json`), Game Menu / Players & Skins / Options fixes. Written, not
   built: tooltips on the glass under tabs/bookmarks, pages filling the glass, the hip clip raised to belt height. **Next:**
   build, run the layout playtest at 1280×720, 1920×1080, 2560×1440, 3440×1440, fix what it flags.
5. **space-move** @ c9c0598c (WIP, never compiled; lacks the oxygen merge — merge smooth-world first). Flight model with
   dampening (`sim/flight_model`, `data/space/flight.json` via `tools/port/space_flight.py`), drift toggle (double-tap
   sneak / Dampers key I / tablet), HUD; `sim/jetpack`: infinite in zero-g, 2.75 s recharging boost on planets, pack tech
   sockets, Leap Jets chip. **Next:** the jetpack data + pack tech items (Jet Tuning Mk1–4 from the reference's ranges, a
   reserve pump, an updraft recycler; values in its note), **real flame plumes** (reuse the ship thrusters' plume look,
   scaled by thrust, flicker, light, synced), tests/playtest `space_float.json`/shots.
6. **ship-look** @ 39f4c2a6 (WIP, not built since the merge). cockpit_d built as one measured mesh module inside and out
   (13 measured stations, silhouettes within ¼ block, `src/gen/module_shape.*`, `src/assets/ship_parts/module_mesh.*`, the
   `{"op":"shape"}` cell template, invisible `sk_hull_cell`/`sk_glass_cell`, glass pass in `hull_layer.cpp`); scale **7/6
   blocks per metre** for every module; plates lifted to gunmetal mid-grey (#64625C). **Next:** build/test; the **body at
   7/6** — hab ring sections (from hab_1x2/1x1_core_exterior: ±3.02 m, chamfered roof, grooves at joints; room an octagon),
   the doorway section with its ramp, the engine section + cowl with three stacked drums — as mesh modules keeping the warm
   interior; re-lay `ship_designs.cpp` rooms/lamps/faults; then **cockpit_c9**; then one sheet of the scout with d and with
   c9 from the owner's four angles so they pick the default. The owner also wants the reference's detail density (the trim
   sheets studied, colour/detail only, never copied).
7. **menus** @ ae6d78a6 (built, not merged). Main menu done: live scene from the last save (world from orbit / station /
   ship; `render/menu_scene.*`, new `sky.cpp`/`sky_bodies.cpp` entry points), logo, slanted glass tabs, caption;
   `DQ_MENU_PLACE=moon|station|ship` for shots. Open: a ringed planet behind the logo in the station view; Moon/ship views
   and pad untested. **Next:** the glass theme on every other menu (shared UI style code: `theme.cpp`, `paged.cpp`,
   `book_ui.cpp glassOnTablet`, `osk.cpp`, `drawPadHints` — coordinate with tablet-scale), the character creator fully on
   the controller, the layout checks at three scales.
8. **multitools** @ aeb999d0 (empty; design done). 21 upgrade families (multitool 7, suit 9, ship 7), classes C/B/A/S,
   "template#seed"; a multitool = seed + class + mark + modules; hooks all mapped in its note; `tools/proctech.txt` holds
   the reference's 254 templates. **Owner decided:** multitools have an **energy charge from a craftable battery** (plus
   heat/overheat). **Next:** `tools/port/multitools.py` → core logic + test → low-poly model → modes → hands-on upgrade bench
   → stats/HUD → suit & ship tech → vendors/loot/starting multitool → playtest. Jetpack tech overlaps space-move
   (`controller.cpp` ~line 224).
9. **systems / ship-debug** (branch to create from smooth-world). `tools/apply_debug.py` holds the prepared edits (written
   against b4ccc05e — re-check anchors): `/ship repair [n]`, `/ship fuel <n>`, `/ship goto <place|nextstar>`,
   `/ship land <place>`, `/ship list|status`; a creative DEBUG page on the ship computer's screen; playtest
   `ship_debug_tour.json`; keel kits dropped from recipes and the shipyard. **The owner can't test flying without this —
   do it early.** Then: **beds and spawn anywhere** (ship, any planet, station); wreck loot giving ship parts; the ship's
   assembly synced to guests; summed module stats driving fuel/speed/cargo; the station builder's lit snap-point view.
10. **planet-life** (merged). **Next:** stage 6 — the planet kinds for the endless galaxy on the planet record; spawn
   tables by domain/role; then small places and settlements (block-built settlements, low-poly small places).

---------------------------------------------------------------------------------------------------------------------

## 5. Order of work for the new session

1. **Build, test, merge the WIP that's nearly done** (one agent can do several of these in turn): home-life stage 2+3 and
   the creature list → suit-fixes → world-screens-2 → tablet-scale → menus (main menu only) → space-move. Merge each into
   smooth-world when its tests pass (procedure in §6).
2. **ship-debug** (§4.9) so the owner can repair instantly and test travel/jump.
3. **Refresh the owner's test build** (§6) after a passing playtest set, and tell them what's new.
4. **ship-look**: body at 7/6, then c9, then the d/c9 sheet for the owner.
5. **multitools + tech upgrades** (with the battery).
6. Visor HUD + O2 helmet light bar; beds/spawn anywhere; crates like chests/barrels; menus theme + creator on the pad.
7. Planet life stage 6 + spawn tables; settlements and small places; upgrades and gear by seed.
8. Then the big space stage: **free flight and landing** in a system (the flight model and the parts' landed states plug
   in), the **galaxy map** and **hyperdrive range upgrades** to jump systems, asteroid fields and mining, **derelict
   freighters**, AI ships across systems, waystones/portals across planets, the story's fragment trail.

What's NOT in yet (owner asked "what's in and not yet"): free flight/landing, galaxy map, hyperdrive upgrades,
asteroids, derelicts, AI ships beyond the station, procedural planet kinds feeding new systems' life, multitools, rolled
tech upgrades, the measured ship body and the other cockpits, the visor HUD, beds anywhere, menus theme.

---------------------------------------------------------------------------------------------------------------------

## 6. How to work in this repo

**Build:** `cd .claude/worktrees/<wt> && mkdir -p build/tmp && TMPDIR=$PWD/build/tmp ninja -C build -l 16 <targets>`
(configure: `cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DSDL_PIPEWIRE=OFF`; if it needs
`third_party/miniupnpc`, symlink it from the main checkout, don't commit). 12 threads / 46 GB shared; /tmp is a 24 GB RAM
disk that fills (an unrelated 7.6 GB `/tmp/aiws-release` lives there).

**Run the game (always):** `SDL_HINT_EGL_DEVICE=1 DQ_AUDIO_OFFLINE=1 SDL_VIDEODRIVER=offscreen timeout -k 20 N
./build/dokuquest --userdir <scratch> --create W --seed hello --rule _v=1 --rule smoothTerrain=true --rule commands=true
--smoke-script tools/playtests/<name>.json` — EGL device 1 is the RX 6950 XT (device 0 is the slow built-in GPU, for perf
tests only); DQ_AUDIO_OFFLINE keeps sound off the owner's speakers; never windowed. Copy the owner's `settings.json` into
the scratch userdir for shots. Delete spent scratch userdirs.

**Tests:** many `build/test_*` suites. Key ones: test_ship, test_ship_parts, test_ship_hull, test_ship_kit, test_skin,
test_lowpoly_props, test_content, test_look, test_sky_kit, test_procgen, test_planet_life, test_creature_integrity,
test_mobs, test_station, test_wallet, test_world_screens (prints `passes=`), test_oxygen, test_gear_stats,
test_lowpoly_goods, test_lowpoly_consumables, test_ship_sounds, test_smooth, test_starting_system. test_net /
test_net_realms flake under load — rerun alone. **Known open failure:** test_lowpoly_goods "the goods are their voxel
models in the voxel look (1 not)" after the oxygen merge — find the item from the test's detail line.
Playtests to pass before a test-build refresh: ship_start, world_screens, station_dock, planet_tools, ship_builder.

**Data:** generated JSON (`data/*.json`) comes from idempotent patch scripts under `tools/port/`. **Never run
`tools/port/data_patches.py`** (it rewrites hundreds of files). On a merge conflict in data JSON: `git checkout --ours`
the files, re-run the other branch's own script(s) alone on `data/`, then verify both sides' keys are present (compare
against the merge base). Scripts in use: ship_kit.py, space_faces.py, ship_modules.py, starting_system.py,
planet_life.py, life_kit.py (then **creature_joins.py**), home_flora.py, items_lowpoly_goods.py,
items_lowpoly_consumables.py (re-run both after any items change), oxygen_tethers.py, station_kit.py, tech_chips.py,
clothes_items.py, village_life.py, procgen_palettes.py, space_keels.py, space_flight.py, fragments.py (after
planet_life.py; then the two low-poly item scripts and creature_joins.py), items_space.py (after station_kit.py,
ship_salvage.py, space_places_kit.py, multitools.py and fragments.py; then the two low-poly item scripts), ship_fittings.py
(after station_kit.py and items_space.py: the ship's interior fittings and the build pad's holo shelf), starships.py
(data/parts/starship.json), ship_paint.py (data/space/ship_paint.json); after ship_salvage.py, items_space.py's
market_and_stalls step puts its loot lines back. The reference's money is turned into coins at one scale everywhere: tools/port/money.py (2,500
units or 10 nanites a coin).

**Merge:** `git merge --no-ff <branch>` into smooth-world in its worktree; resolve; build; run the key suites; commit.
Code conflicts so far were always "both sides added lines" — keep both.

**Refresh the test build:** after a passing build + playtests, from the smooth-world worktree:
`rsync -a --delete build/data/ T/data/; rsync -a --delete build/assets/ T/assets/; cp build/dokuquest
build/dokuquest-launcher build/dokuquest-server T/` with `T=~/Documents/DokuQuest-Smooth/test-build`; update the two
comment lines in `T/play.sh`; never touch `T/user`.

**Commits:** messages start `[claude] ` and end with `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`.
**Never push or release** until the owner has played it.

**Agents:** brief each one fully (the owner's words, the target pictures, the decompile paths, the rules above, its
branch, its note) — the brief is all it knows. Opus by default; Fable only when the owner asks. Agents never spawn
sub-agents. Ask for short reports (≤20 lines).

---------------------------------------------------------------------------------------------------------------------

## 7. The owner's standing rules (never break)

- Never name other games, studios or authors in code, comments, data or docs (chat is fine). Nothing decoded from the
  references goes in the repo; their files are studied for shapes, numbers and colour language only.
- No hunger; no phantoms; full controller support everywhere; immersive real body in first person (no floating arms).
- Patch notes never mention Herobrine and always end "Removed Herobrine.".
- Blocks only for player building and villages; everything else low-poly in the Base pack's hand.
- Keep files under `~/Documents`; never write to `~/.local/share/DokuQuest`; don't delete the parked stash
  `171cad8a` ("stray-full-patch-run-2026-12-01") — the owner decides.
- Don't share the owner's email anywhere.
- Build only what the owner is certain of; but when their pictures or a named reference + its decompile settle it,
  decide and build rather than asking.

---------------------------------------------------------------------------------------------------------------------

## 8. Working efficiently (the owner's usage)

The last session used most of its budget on the lead's own context: dozens of long agent reports, repeated full test
runs, re-reading screenshots, relaying every detail. Do this instead:
- Run **4–6 agents at most**, each with a long, self-contained task, and ask each to **merge its own branch into
  smooth-world and run the key suites itself** when done (one merge at a time — tell them to coordinate through you), so
  the lead isn't doing every merge.
- Ask for **short reports** (what's merged, test counts, one shot path, decisions for the owner). Don't open images unless
  you need to judge a look against the owner's targets.
- Don't re-run whole suites after every small merge — run the ones the merge touches, then a full set before a test-build
  refresh.
- Keep the owner's updates short and plain: what they can try now, what's next, any question for them.
