# Survival fidelity overhaul — design

Date: 2026-11-24. Status: proposal. Nothing in this document is approved until Matt says so. No gameplay code until then.

Partner asked for one overhaul: keep the combat he already has, take the finer chisel, ground piles, ore handling, campfires, furniture, machines, and elevators from the Vintage Story study tree, take the smooth-but-still-a-world look from the TUG study and from the 3D Terraria videos on the Too Dumb To Code channel, and slow the skill tree so two nights of play does not finish it and leave magic with nowhere to go.

This document is the analysis and the build order. File-level implementation plans come after approval, one phase at a time, under `docs/superpowers/plans/`. A phase that cannot name its exit test does not start.

## Intent

The game should feel denser in the hands: a block you shape, a tool you set down, a fire you feed, a shaft you turn, a hill that reads as land. Combat stays the combat that is already tuned. The world stays a block world with caves, buildings, fluids, and stacked lands.

Success is a phase that a player can use tonight without a second system beside it. Failure is a new skeleton, a second world grid beside the one the game already simulates, or a new machine solver that strands the swings, the saves, or the windmill.

## Hard rules

- Do not copy shape JSON, textures, animation curves, or block JSON out of `/home/matt/Documents/vintagestory-decompiled` or `/home/matt/Documents/tug-decompiled` into this repo. Both trees are local study copies. Reimplement the behavior. Draw original meshes in the style this game already uses.
- Do not put those games' names in `src/`, `data/`, or any string a player can see.
- Do not replace the 10-part player rig, the move ids 0–21, or the baked blade table to "use their character."
- The cell gets smaller, once, and only for a new world. One sim unit stays one cell. Do not keep a second grid, do not store eight cells where one cell stood, and do not convert an old save onto the new cell. The `DQC1` chunk codec and the 8-bit carve channel stay.
- Do not add a second elevator, a second metallurgy, or a second skill-point system beside the ones that exist.
- Do not open all four path trees on one character. That decision is already shipped in `data/skilltree.json` and `tools/test_magic.cpp`.
- Work on the live `moving-structures` checkout. Do not commit unless asked. New land only after a gen change, via a `genVersion` bump. Old chunks keep their old mesh until regenerated.
- One phase is done only when its exit test passes. The next phase does not start on a red test.

## What already exists

These are in the game. Rebuilding them is how this overhaul goes half-finished.

| Asked for | Already here | Real gap |
|---|---|---|
| Combat body and swings | 10 mesh parts from a 6-box skin, poses in `char_anim.cpp`, timings in `MOVES[]` (`src/sim/attack_moves.cpp`), hits from `attack_blades_data.inc`. Saves store a skin string, not bones. | None for combat. Their body is a different hierarchy. |
| Chisel | 2×2×2 octants in the carve byte (`src/world/carve_faces.h`). Slabs and stairs are that mask. Light, water, torches, and seats already read it. | Not 16³. Not more than one material in a cell. |
| Set tools and items down | `item_pile` (4 quarters), `ingot_pile` (64, one metal), `log_pile` (16, one wood), item frames, `weapon_rack` (3), armor stand. Spec: `docs/superpowers/specs/2026-11-10-immersive-progression-design.md`. | No messy nugget pile. No tool stuck to a wall except the rack. Piles do not share one layout table. |
| Ore | Host-rock cube plus speck overlay. Piece → powder on the quern, or crushed on the mill/crusher, iron bloom in the bloomery. | No poor/medium/rich/bountiful. Nuggets do not heap on the ground. |
| Campfire | Block 680, 4 cook spots, 24 s, fuel and temperature in immersive worlds, rain puts it out. Brazier is light and heat only. | Brazier does not cook. Fuel is not a visible stack of wood. |
| Furniture | Chairs, stools, benches you sit on; tables; shelves (3 or 6); bookcases; cabinets; beds; coffins; rugs as a coat byte; paintings. | No thin decor stuck to a face. Tables have no display grid. |
| Machines | Axle, windmill, waterwheel, millstone, sawmill, crusher, harvester, quern, bellows, belts, gearbox that drops out when redstone is on (`src/sim/machines.cpp`). Speed is one float, 0–1.5. | No 90° gear that is not the full gearbox. No helve hammer. No brake. No ratio other than "joined means shared." |
| Elevator | Slider + `lift_rail` + `lift_stop`, up to 256 long, call, redstone, axle speed. While it moves, `carry` in `src/sim/moving.cpp` rides any entity whose feet are within 0.15 of the top. Glue builds a platform up to 512 blocks. The miller uses this. | The study elevator is a 2×2 cabin with named call levers and no rail. Ours is a rail and a glued piece. The cabin is glue, not a new entity. |
| Smooth land | Density field in `fillV14` (`src/gen/overworld.cpp`), then thrown away and stored as cubes. Greedy cube mesh. Shader relief on a face is at most a few micro-voxels deep (`assets/shaders/chunk.glsl`). Player is 1.8 cells tall, so two of today's blocks. A door is two cells, the other half found by meta bit 16 (`y ± 1`). Trees are already logs, branches, and leaf cells (`src/gen/trees.cpp`, `src/gen/dyntree_gen.cpp`). Mushrooms are already solid voxel blocks, including the huge stem and cap. | Hills are staircases, and the cube is too big. Shrink the cell so a person is three tall, and mesh the walkable grass and sand smooth. Trees and mushrooms stay the blocks they already are. |

Counts that bound the work: 2018 block kinds, `MAX_BLOCKS` 4096. A grade × ore × host-rock block id, the way the study tree does veins, does not fit.

## Their systems, only as behavior

Study notes. Not a file list to import.

**Body.** The played mesh is about 31 named cubes. Clips are per-cube translate and rotate inside the shape file, including a parallel first-person clip. Combat is not a separate moveset: the held item names a clip, and a frame number in that clip applies the hit. Parent chain is torso, upper arm, lower arm, item anchor, and the same on the legs. That is not our 10 `CharPart` slots, not our fist point `(0,-6,-1)`, and not our baked blade table. Hits in our game do not read the live mesh. They read `bladeAt` and a fixed shoulder. A new rest pose desyncs the sword you see from the sword that hits, and `test_anim` only catches it if the blade table is dumped again.

**Chisel.** 16³ voxels, stored as merged boxes, not 4096 bytes. One uint holds the box and a material index. Many materials per cell, paid for by spending real blocks. Fluids treat a face as sealed or not. Light is still per cell. Brushes are 1, 2, 4, or 8 voxels, plus rotate and flip. Survival wants a hammer in the off hand.

**Ground storage.** One invisible block, 4 inventory slots. Layout comes from the item: one in the middle, halves, wall halves, quadrants, a tall stack, or a messy heap of 12 for nuggets. Shift-place. Perish ticks. A fuel pile can burn.

**Ore.** The vein block is the grade. Breaking it gives a chunk. A hammer turns metal units into nuggets. Nuggets use the messy heap. Crushing and the quern are different machines. Iron goes through a bloomery; other metals through a crucible on the fire.

**Fire.** A firepit is built in stages, then has fuel, one vessel, an output, and up to four cook slots while a pot is on it. A forge is a different block: it heats a workpiece and takes bellows air. It does not cook dinner.

**Furniture.** Sitting there is a hotkey on the ground, not a chair interaction. Shelves are a generic display grid driven by shape-element names. Clutter is one block with over a thousand type codes. Rugs and wallpaper are a thin layer on a parent face, not a cell.

**Machines.** One network has one signed speed. Nodes report torque, resistance, and inertia. Gears scale them. The solve is every few ticks. Unsupported axles break. Overspeed smokes. The quern is not on this network. The elevator is not on it either.

**Elevator.** An entity with no gravity, a moving collision box, `carryEntities`, and a string id shared with call levers. Stops are Y values. It does not check for a shaft.

## Approaches

### Body

1. Swap in their skeleton and retarget our swings onto it. Rejected. Move ids, IK lengths, first person, villagers, skin mobs, ragdolls, and the blade table all assume the 10 parts. Their clips are not our clips. This is the change most likely to leave combat looking new and hitting wrong.
2. **Recommended.** Keep the rig, the move table, and the blade table. Non-combat work poses (set down, chisel, shoulder) are new keys on these same joints. A prettier body, later and alone, means more voxels on these same pivots, then one dump of `attack_blades_data.inc` and a green `test_anim`. Not this overhaul's first phase, and not their mesh.

### Terrain

The frames are examples of a world whose cube is already small: smooth grass and sand, a person and a door about three of those cubes tall, and furniture that is a model on that grid. They are not a request to rebuild trees. Our trees are already logs, branches, and leaf cells. Our mushrooms are already solid voxels. Both stay those blocks. A cliff cut and a cave in the frames show the cube once the ground is cut, which is the mine. Matt's call, after the half-metre crust was written up: shrink our cube too, and scale the objects we already have so they still make sense. Leaving the cell at 1 m keeps the door and the house on a cube that is too big beside that skin.

The cell becomes a third of the person's height. The person stays about 1.8 m, so the cell is 0.6 m. Three cells is the door. 0.6 does not divide 1, so an old chunk cannot be rescaled in place. This is a new world, with a `genVersion` bump. The launcher's existing "new land generates the new way" upgrade must not apply it: a 1 m chunk beside a 0.6 m chunk is a seam, not a transition. An old save keeps the old cell and the old mesh.

The sim keeps one unit as one cell. Physics does not grow a 0.6 factor. `PLAYER_H` becomes 3, the eye about 2.7, and the drawn 10-part rig grows by 3/1.8 so the body fills that door. The baked blade lengths take the same multiplier, once, so the sword still meets the swing. Move ids 0–21 stay. Villagers and skin mobs share the rig, so they grow with it. Walk, sprint, sneak, swim, gravity, and jump take the same 5/3 so a jump still covers the same real distance. Reach goes from 5 cells to 8. Crawl height stays under one cell, so a one-cell gap is still a gap. The step-up test stays one cell: a step is now the smaller cube.

Chunks stay 16×256×16. Nothing is stored eight times. The cost is the horizon. Eight chunks today is 128 m. The same horizon is about 13 chunks of the smaller cell. The default view distance moves toward 13. The cap stays 32. World height stays 256 cells, so the sky is lower in metres. Horizontal distances and hill heights in the generator scale by 5/3 and round to a cell. A column that would pass 255 is clamped, and the builder records the factor actually used if 5/3 does not fit.

Mining and placing stay on that same grid. The stored cell decides what is there. The mesh and the feet read one contact surface off those cells, so a guest and the host stand on the same ground. There is no second grid.

- The walkable top of dirt, grass, sand, and gravel is drawn from `final_density` at mesh time, where the stored cell still agrees with that function. Surface nets. No density array is stored in the section. Feet use that surface.
- A cliff face, a cave wall, and any stone that is not the walkable skin stay greedy cubes. The frames show layered cube cliffs and cube cave walls. Smoothing those would not match them.
- Where the stored cell and `final_density` disagree, the cell wins and that spot is a cube. Structure leveling, a cut spike, an iceberg, removed floating land, and water are blocks the density function does not describe.
- A grown tree, a cactus, a mushroom, and a bush stay the blocks the generator already writes. The ground smoother does not run on them and does not replace a crown. A placed log stays a log. Chopping a tree still empties those cells. Tree sizes scale by 5/3 with the rest of the generator, so a tree keeps its size in metres and is built from more of the smaller cubes.
- A mined cell is empty, and the exposed neighborhood is cubes. A placed cell, a chisel, a door, a fluid, and a machine are greedy cubes. The furniture model keeps its own shape inside the scaled footprint. A table stays a top and legs. It does not become a solid box.
- With the flag on, the player, a mob, and a villager collide with that contact surface. The capsule does not stay on cell tops while only the drawn feet slide. With the flag off, collision is the greedy cubes. The step-up test stays one cell either way.
- Far chunks may stay greedy cubes. The smooth draw and the smooth contact are the near band. Past that band the capsule is on the cubes, and the join is the same transition ring as a dug edge so the feet do not snag.

What stays one cell is the cube you stack, and the small fittings on it. Stone, dirt, planks, logs, glass, slabs, stairs, walls, fences, panes, rails, wire, pistons, repeaters, levers, buttons, torches, ladders, crops, and flowers keep today's cell count. An axle, a gear, and a belt do too. A piston that became two cells would rewrite every circuit. That is the line Matt drew: scale what we have so it still makes sense, and do not replace our objects with another game's footprints.

What grows is an object that already fills a cell, or already spans two. The person goes from 1.8 cells to 3, so each old cell is 5/3 of a new one. Round to the nearest cell. One old cell becomes two new cells. Two old cells become three. The shape stays the shape it is now. A chest, a crafting table, a furnace, a barrel, a bookshelf, and a stonecutter are all one full cell today, so they all become 2×2×2. None of them becomes a tall case. A double chest is two cells wide today, so it becomes three wide and two in the other two axes. An anvil's model sits low inside the cell (`data/shapes.json`, the body starts at a quarter of the cell), so it becomes 2 wide and stays 1 tall.

| Now, in cells | After, in cells |
|---|---|
| Door, 1 wide × 2 tall | 1 wide × 3 tall. One mesh, one hinge. The frames show a single door leaf, about three small cubes tall. The person fits because the collision radius stays under half a cell. |
| Bed, coffin, sleeping bag, 2 long × 1 tall | 3 long × 2 wide × 1 tall. The model stays low. It does not grow a second storey. |
| Banner, and any plant that is already two cells tall | 2 wide × 3 tall |
| Chair, 1 cell, back to the top of it | 2 wide × 2 deep × 2 tall |
| Table, 1 cell, top at the top of it | 2 × 2 × 2 |
| Chest, crafting table, furnace, smoker, blast furnace, barrel, bookshelf, stonecutter, campfire, enchanting table, and the other one-cell stations | 2 × 2 × 2 |
| Anvil, grindstone | 2 wide × 1 tall × 2 deep |

Break, use, and redstone take every cell of the object. Only the anchor drops the item. A generated house that currently parks a crafting table in one cell has to open that gap to the new footprint. Meta bit 16 only knows a pair. A third cell, on a door or on a shelf, needs its own mark. Villager open and shut, pistons, and a moving piece take the whole run. A rift or home door stores the foot, and the foot stays the anchor.

1. Replace the volume with a heightfield. Rejected. Caves and an island lip need the grid.
2. Marching cubes on today's on/off 1 m cells. Rejected. The hills stay lumpy, and a dug hole rounds the same way a hill does.
3. A smooth sheet on the 1 m cell, with half-metre cubes only in the spot you just dug, and doors left at 1 m. Rejected by Matt. The house and the door stay too big.
4. Restyling trees or mushrooms, or running the ground smoother through a crown. Rejected. Matt did not ask for that. Mushrooms are already solid voxels. Trees stay the grown trees they are.
5. **Chosen.** One smaller cell for a new world. A person is three cells tall and a door is one wide by three tall. The walkable natural surface draws smooth from `final_density`. A cut face and a cave stay the cubes that were dug. Trees and mushrooms keep the blocks they already are, on the smaller grid. Placeables scale from the footprints we have now: one old cell becomes two, two old cells become three, and the model keeps its shape. The smooth draw stays behind a flag, default off, until the exit test and a walk. The cell size itself is not behind that flag.

### Machines and the lift

1. Replace `machines.cpp` with their torque solver and replace the slider lift with their platform entity. Rejected for the same change. The miller, the harvester, the gearbox, and every placed axle speak the current network.
2. **Recommended.** Keep the float speed and the slider lift. Add a 90° gear as a new node on that network. The lift already carries riders (`carry` in `src/sim/moving.cpp`). A cabin is blocks glued to the slider, which already allows a piece of up to 512 blocks. No second elevator type. A helve hammer and a torque solver are later projects. The hammer's strike today needs a player at the anvil.

### Skill tree

The tree is full because points arrive faster than a 19-node tree can spend them, and because magic nodes live only on the mage tree.

Facts, from `data/magic.json`, `src/sim/skills.cpp`, and `src/sim/skilltree.cpp`:

- Skill XP is the long curve: level 10 is 1,154, level 20 is 4,470, level 30 is 13,363, level 99 is 13,034,431. `tools/test_magic.cpp` pins 83, 101,333, and 13,034,431.
- A new character is total level 14 (fourteen skills at level 1). `totalLevel / 3` is already 4 talent points before any play.
- Each tree has 19 nodes, one free start, and one keystone allowed. A legal tree holds 16 paid nodes. Total level 48 finishes it.
- One evening of 200 iron ore, 100 logs, 50 kills of a 20 HP foe, a short walk, and 8 meals is about total level 67, which is 22 points. The tree is finished and 6 points have nowhere to go.
- Those points cannot buy mage nodes. `treeWhyNot` refuses a second start. Warrior and rogue have no magic nodes. Ranger has one spell, and it is a keystone. Magic skill itself only moves when you cast or when a spell gets the kill. The tree does not read Magic level.
- Stats are not the problem. That evening is 13 stat points. The cap of 50 needs total level 250.

1. Multiply every skill award by 0.2. Slows the tree and also makes mining and cooking feel stingy. Touches a lot of pinned XP asserts.
2. Multiply the whole XP table by 8. Level 99 becomes about 104 million. The sheet has a second copy of the formula (`src/ui/sheet.cpp`). Harsh, and it does not let a knight buy magic.
3. **Recommended.** Change only the point rule. Points come from levels above 1, eight levels per point: `min(200, (totalLevel - 14) / 8)` plus deed points. The evening above yields 6 points, not 22. Filling 16 nodes wants on the order of 128 levels above 1, which is several of those evenings, not one. Perk levels 30/60/90 stay on the same curve, so a skill still means what it means. The toast in `skills.cpp`, the skill-tree screen line, `tools/test_balance.cpp` (the Mining 1→5 talent toast), and `tools/test_progression.cpp` (`totalLevel/3`) have to move with it.
4. Also open every path's tree, or give magic its own point budget. Rejected unless Matt asks. It throws away the trainer. A shrine already wipes the tree.

Magic skill staying at 1 is not a bug if you have not been casting. The bug is leftover points and a finished tree on night two.

## Phases

Each phase leaves the game playable. Later phases do not start inside an earlier phase's files unless the exit test of the earlier one is green.

### Phase 1 — Tree points

**Change.** `treePointsEarned` becomes `min(200, (totalLevel - 14) / 8) + deedTalentPoints`. The level-up toast and the skill-tree help line say the new rule in plain words. No XP award changes. No node edits. No second tree.

**Tests.** Update the two asserts that pin `/3`. Add one assert: total level 14 earns 0 from levels; total level 22 earns 1; total level 142 earns 16. Deed points still add on top. `test_magic` tree shape (18–22 nodes, four trees, one keystone, one class) stays.

**Exit.** A new survival character has no talent point. The evening in the table above cannot buy every node. A mage still cannot spend knight nodes. `test_magic` and `test_balance` pass.

**Do not.** Retune melee XP, spell XP, or `xpForLevel` in `player.h`. That last one is player level, and this complaint is not that number.

### Phase 2 — Fine chisel, one material

**Change.** A chiseled cell that needs finer than an octant gets a block entity, not a wider carve byte. Store merged boxes in the study tree's packing (4 bits per edge, material index unused and always 0 in this phase). Resolution 16 along each edge. Brushes: 1, 2, and 4. Rotate. The old carve byte remains the slab, the stair, the seat, and the attachment octant. The fine tool refuses crafting tables, the same way the coarse chisel already does.

Collision is the merged boxes, capped. A face is support for a torch when that face is still mostly there, using the same idea as a solid side, not a new placement ruleset. Light stays per cell: a hole lets light into the cell, and does not become a per-voxel light solver. Empty volume removes the entity and leaves air, or the untouched base block if nothing was removed. Save and load round-trips the box list. Old worlds with only a carve byte load unchanged.

**Tests.** Place, knock a corner, save, load, the corner is still gone. A slab is still a carve mask and has no entity. A torch sits on a remaining face and falls off a face that is gone. A full knock removes the block. Chunk section size does not grow.

**Exit.** Those tests pass. `test_world` and a mesher test for one chiseled cell pass. No new block id past the one chisel-volume block if a distinct id is required. Prefer the base block id plus the entity, so the palette does not grow.

**Do not.** Multi-material inlays. Creative-only modes. Replacing octant slabs with the 16³ volume. Spending a second block into the cell. That is a later phase, and only if this one has been in the played game.

### Phase 3 — Heaps and wall tools

**Change.** Extend ground storage. Do not add a parallel pile block for each item.

- Nuggets, ore pieces, and stones opt into a messy heap: one stack, up to 12 shown, drawn with the item's existing mesh, scattered inside the cell. Pickup is use, one at a time, not a chest screen.
- A tool, a weapon, or a bow sneak-places into the empty cell against a solid wall, as a pile with a thin box, not as an attachment on the wall cell. The wall going away drops it. The weapon rack stays the three-across display. Attachments stay for torches, frames, and the cloth in phase 5, so a tool and a cloth do not fight over the four attachment slots.
- Ingot piles and log piles stay as they are, including the charcoal pit's use of log piles.
- Food on a pile uses the perish rules that food already has, if a pile does not already tick them. A fuel pile can be lit by the same firestarter as the campfire, and burns away.

**Tests.** Twelve copper pieces occupy one cell and return twelve pieces. A thirteenth starts a heap above or is refused, and the test says which. An iron ingot still uses `ingot_pile`. A sword on a wall survives save and load. Death drops stay item entities.

**Exit.** Those tests, plus the existing pile tests, pass.

**Do not.** A display grid on every furniture block in this phase. That is phase 5.

### Phase 4 — Ore grades without new block kinds

**Change.** A generated ore cell keeps its current block id and its speck overlay. Meta 0 stays today's drop. It is not poor. Grades are written only when a new chunk is generated, and only into bits that ore does not already use. Poor, medium, and rich are three values above 0. An ore whose meta is already spoken for, including a redstone ore that clears itself back to 0, does not get grades. Old cells are not rewritten, so a vein already in the world drops what it drops today.

The drop is the same piece or chunk. The count follows the grade. The quern, crusher, and bloomery do not gain a parallel item per grade. Extra pieces sit in the heap from phase 3.

**Tests.** Meta 0 copper drops today's count. A new-chunk cell of each stored grade drops the pinned counts. Lighting and un-lighting redstone does not invent a grade. The overlay still draws. Smelting a piece does not care which grade it came from. `MAX_BLOCKS` is unchanged.

**Exit.** `test_metal` and the new grade test pass. No `poor_copper_ore` block.

**Do not.** Host-rock variants. A crucible and a new metal path. Hammer-to-nugget as a second currency beside pieces, unless pieces already are that nugget. Use the piece we have.

### Phase 5 — Fire, tables, and face decor

**Change.** Small, and only where the census found a hole.

- Campfire fuel renders as a wood stack whose height follows the fuel store. Cook spots stay four. Times stay. The brazier, if it gains cooking, uses the campfire entity logic rather than a new one, and stays a bowl flame.
- A table accepts a few displayed items on its top, sneak-place and use-to-take, drawn on the top face. Not a 27-slot chest.
- One decor layer: a thin rug or cloth on a face of a solid block, stored like the existing rug coat where that coat is free, and as an attachment where the coat byte is already snow. Do not import a wallpaper catalog. One cloth and the rugs we have are enough to prove the path.

**Tests.** A campfire with two logs shows a shorter stack than one with four, and still cooks. A bowl on a table survives a reload and does not block the chair. A rug and a snow coat cannot occupy the same coat bits; the test pins which store wins.

**Exit.** Campfire tests and a new table test pass. Existing bed, coffin, shelf, and cabinet behavior is untouched.

**Do not.** A clutter block with a thousand types. Chair sitting already works; do not replace it with a floor-sit hotkey.

### Phase 6 — A 90° gear, and the lift we have

**Change.** On the current network:

- An angled gear block turns the axis 90° and passes the same speed float. It is not the gearbox. The gearbox still joins every side and still disengages under redstone.
- Do not add a helve hammer in this phase. The in-world anvil strike wants a player, spends levels, and can break the anvil. A hammer that only animates is the half-finished part this document is trying to avoid. A hammer waits for its own spec with a player-free strike that does not spend levels and does not damage the anvil as a side effect.
- Do not write a new elevator. `carry` already moves an entity whose feet are within 0.15 of the moving top. A platform or a cabin is ordinary blocks glued to the slider. Phase 6 only adds a test that a capsule standing on a glued platform is at the upper stop after `liftCall`. If that test fails, fix the existing foot test. Do not add a second mover.

**Tests.** A windmill, an axle, a 90° gear, and a millstone still grind. Redstone on the gearbox still stops the far side. A capsule on a glued lift platform arrives with the platform. The miller still boards only when the lift is a real lift (`villager_chores.cpp`).

**Exit.** That layout works in a headless test.

**Do not.** A hammer, torque, inertia, sail items, overspeed smoke, or a 2×2 entity. Ratio gears wait until someone is actually blocked by a 1:1 shaft.

### Phase 7 — Smaller cell, smooth until mined

**Change.** New worlds only. `genVersion` bumps, and an already-created world cannot take the bump even through the terrain-upgrade prompt. Chunks stay 16×256×16 of the new cell. One unit is one cell.

- The person is 3 cells tall (`PLAYER_H` 3, eye about 2.7). The existing rig scales by 3/1.8 in every axis, so the shoulders stay in proportion and nearly fill a 1-cell doorway. Collision radius becomes 0.4 cells, under half a cell, so the open door (a thin panel, the passage is the cell) still lets them through. The baked blade lengths take that same 3/1.8. Move ids stay. Entity boxes that share the world with that person (mobs, the villager) scale by 5/3. Walk, sprint, sneak, swim, gravity, and jump scale by 5/3. Reach becomes 8. Crawl stays strictly under 1 cell. The lift's foot test (0.15 today) scales by 5/3.
- A door occupies 1×3, one mesh, one hinge. A bed, a coffin, and a sleeping bag occupy 3 long × 2 wide × 1 tall. A one-cell station occupies a 2×2×2 footprint and keeps its model, so a furnace reads as a furnace and a table keeps a top and legs. Every caller that today steps one cell for "the other half" takes the whole rectangle. Only the anchor drops an item.
- Generator distances, hill heights, tree sizes, vein sizes, streets, and structure footprints scale by 5/3 and round. A doorway in a generated building is 3 high and 1 wide. A generated bed is 3 long, 2 wide, and 1 tall. A generated one-cell station occupies 2×2×2 and keeps its model. A column that would pass y 255 is clamped. Building cubes, redstone, and shaft blocks keep today's cell count. Chests, benches, furnaces, chairs, tables, shelves, barrels, and campfires use the scale in the terrain section. One old cell becomes two. Two old cells become three. A structure slot that held a one-cell station opens up to that footprint.
- With the smooth flag on, the walkable top of ground that still agrees with `final_density` meshes from that function. A cliff and a cave stay the cubes that were dug. A grown tree stays its logs, branches, and leaves, and a mushroom stays the voxel block it already is. The smoother does not rewrite them. Player, mob, and villager feet use the smooth contact on that top and the cells everywhere else. With the flag off, mesh and collision are the cells of the new size. Far chunks may stay unsmoothed, and the capsule meets them through the transition ring.
- No sample array is written into the section. An edited cell is already in the chunk (empty, or a placed id). Reloading cannot grow a mine back into a hill.

**Tests.** A new-world player collision height is 3 and fits through a 1×3 door, and does not fit through a 2-cell-tall opening. Breaking any cell of that door removes the whole door and drops one item. A bed is 3×2×1 and a chest occupies 2×2×2, and breaking a side cell does not drop a second item. A known seed's untouched hill has no hole at a chunk border. With the flag on, the capsule, not a cosmetic foot offset, follows the slope, and a mob on that hill uses the same height. A dig removes one cell and that neighborhood is cubes while the rest of the hill stays smooth. A patch the generator flattened (a structure pad, a removed float) stays cubes even where `final_density` is still a slope. A grown tree on that hill is still its log, branch, and leaf cells, and a cave wall is the dug cubes. `test_world` cases that forbid floating land stay green on the new generator. One near-section rebuild is timed against today's greedy mesh. An old save's `genVersion` does not move, and loading it still draws 1.8-tall people and 2-cell doors.

**Exit.** A new world can be created at the new cell, the tests pass, and the flag can be turned on. The flag is not the default until Matt has walked a hill, mined it, and the mine reads as the same cubes the door is made of, on smooth ground, with the tree on that hill still the tree the generator grew. The default new-world generator does not flip until the door and the player tests are green.

**Do not.** A 0.6 multiplier inside physics. Storing a float or a half-cell brick per cell. Marching cubes on binary full/empty cells. A heightfield in place of the volume. Smoothing a placed block, a chisel, a door, a machine, a tree, or a mushroom. Restyling a tree or a mushroom. Converting an old world. Changing move ids or the 10-part rig to do the scale. Raising the 256-cell world height in this phase.

### Not in this overhaul

- Their player mesh, their clips, their face compositing.
- A torque network, a helve hammer, pulverizer-as-a-new-metallurgy, Archimedes screw, mechanical bellows beyond the bellows block we have. The hammer is out until a strike exists that is not tied to a player and cannot break the anvil by accident.
- Multi-material chisel inlays, until phase 2 has been played.
- Opening all four trees, a fifth class, or a second stat row.
- Hunger, thirst, limb health, or a hurt-leg limp.
- Copying clutter, paintings, or decor catalogs.

## Save and compatibility

- Phase 1 changes points earned, not nodes already bought. A character who already spent 16 keeps them. A character who has more spent than the new earn allows is not stripped. New points simply stop arriving until the new rule catches up. Say this in the test.
- Phase 2 adds an entity beside the carve byte. Old chunks load.
- Phase 4 uses spare meta or skips that ore. It does not renumber block ids.
- Phase 7 is a new world. An old save keeps its cell size, its 2-cell doors, and its 1.8-tall people. The terrain-upgrade prompt must not cross that line. The smooth flag only changes how a new world's natural cells are drawn. Turning it off draws small hard cubes. It does not bring the 1 m cell back.

## Calls made here

- These phases apply in classic and immersive worlds. The immersive toggle stays what the 2026-11-10 spec made it: early-game gates and the campfire fuel store. A classic campfire does not grow a fuel pile it does not simulate. The cook spots it already has stay.
- The lift is not replaced. A cabin is glued blocks. Carry already exists.
- Phase 7 shrinks the cell on a new world only. A person is 3 cells tall and a door is 1×3. The walkable grass and sand draw from `final_density` at mesh time. A cut face and a cave stay the cubes that were dug. Trees and mushrooms keep the blocks they already are. Placeables scale from today's footprints: one old cell becomes two, two old cells become three, and the model keeps its shape. Building cubes and circuit pieces stay one cell. The smooth draw is flagged, default off. The cell size is not.
- Ore meta 0 keeps today's drop. Grades exist only on newly generated cells, and only where meta has room. Old veins do not get poorer.
- A wall tool occupies the empty cell against the wall. It is not an attachment.
- No helve hammer in this overhaul.

## Left to the builder

- Exact brush sizes inside phase 2, as long as 1 and the full cell are both possible and the carve byte is untouched.
- Whether the thirteenth nugget stacks upward or is refused, chosen in the phase 3 test and then implemented.
- The numeric drop counts per grade, small integers, poor less than rich, and richer than meta 0's current count only if that still feels like a bonus. Meta 0 stays the current count either way.
- How the smooth mesh is batched, and how far the near band reaches, as long as a chunk border does not crack, a mined face stays flat, and a placed cube stays a cube.
- How the third door cell and the third bed cell are marked, as long as every existing "other half" caller takes the whole run and only the anchor drops an item.

## Review focus

A builder should pin these, because the spec's silence is not permission to break them:

- A slab or stair in an old world is still a carve mask after phase 2.
- An iron ingot pile is still an ingot pile after phase 3.
- Tree shape tests still see one class and one keystone after phase 1.
- A windmill that only has axles and a millstone still grinds after phase 6.
- With the smooth flag off, a new world's natural section is greedy cubes of the new cell, and a 3-cell door still fits a 3-cell person. An old world is unchanged.

## Open point

Magic nodes stay on the mage tree. A knight who wants them uses the shrine and a librarian. If every path should also grow a short branch of two or three spells, say so before phase 1, because that is a different tree and it changes the point budget.
