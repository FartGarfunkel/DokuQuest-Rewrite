# Carry clearance and wayvaults — implementation plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Keep a sprinting blade out of the face without changing the run or the dual-wield swings, and add one buried vault of three different room sizes whose lever opens an iron door.

**Architecture:** The face nudge is a mesh move in `heldInHand`, only when a face point is passed, which the draw already skips during a swing or a block. The vault is a pure layout function plus a structure registered next to the existing dungeons. Arrow retrieval (`arrow_return` in `controller.cpp`, pinned by `test_progression`) and granted spells (`knownSpells` via `treeGrants`, pinned by `test_balance`) are already live. This plan does not touch them.

**Tech Stack:** C++20, existing headless binaries `test_anim` and `test_deep`.

**Spec:** This plan is the spec.

## Global Constraints

- Do not push, tag, or release.
- Commit prefix is `[claude] `. Local commits only. Branch stays `moving-structures`.
- Do not edit run-arm keys or any attack clip in `src/render/char_anim.cpp` or `src/render/attack_poses.cpp`.
- Do not edit dual-wield, block, or swing start in `src/sim/combat.cpp`.
- Do not rewrite `data/local_models/skilltree.json`.
- Do not retune `BOSS_CAP_FRAC` (0.08), `PARRY_WINDOW` (0.18), shield keep 0.35, or the 1.75 stagger multiplier.
- No names of other games in game files, comments, or notes that ship.
- Do not commit `src/sim/player.cpp` or dragon files.
- A face pointer is passed into `heldInHand` only when there is no attack, no block, and no swing (`src/render/char_layer.cpp` around the `faceC` call). A null face means do not nudge.

## Review Focus

- A sprint must not change which attack move plays. The nudge is draw-only.
- A swing passes a null face, so the blade is not shoved mid-cut.
- The vault's lever shares a face with the iron door, or the door never opens.
- The three rooms have three different footprints, or it is one room with a label.
- The mace chain in `drawSwingingMace` is not part of this plan. Leave it.

---

### Task 1: Blade clear of the face while running

**Files:**
- Modify: `src/render/char_layer.cpp` (`heldInHand`)
- Modify: `src/render/char_layer.h` (declare the nudge)
- Test: `tools/test/anim_test.cpp`

**Interfaces:**
- Consumes: the `face` argument already passed to `heldInHand`
- Produces: `vec3 carryClear(const vec3* face, vec3 fist)`. Null face returns `vec3(0)`. Otherwise returns `normalize(fist - *face) * 0.18f`. If the two points are under `1e-4` apart, return `vec3(0)`.

- [ ] **Step 1: Test** `carryClear(nullptr, fist)` is zero. With face at the origin and fist at `(0, 1.6, 0.4)`, the result points from the face toward the fist and its length is `0.18`. Adding it to the fist increases the distance from the face.

- [ ] **Step 2: Fail.**

- [ ] **Step 3: Implement `carryClear` and, in `heldInHand`, after `hm` is placed and only when the stack is a blade (sword, dagger, greatsword, spear, axe, or mace, including a part-tool whose `pt.t` is one of those), add `carryClear(face, vec3(hm[3]))` as a translation of `hm`.** Do not change arm angles. Do not nudge when `face` is null.

- [ ] **Step 4: Pass** `ninja -C build test_anim && ./build/test_anim`.

- [ ] **Step 5: Commit locally** with prefix `[claude] `.

### Task 2: A wayvault of three room sizes and a lever door

**Files:**
- Create: `src/gen/structures_vault.h`
- Create: `src/gen/structures_vault.cpp`
- Modify: `src/gen/structures_dungeons.cpp` (`registerStructureDungeons` calls the new register)
- Modify: `CMakeLists.txt` only if `structures_vault.cpp` is not already picked up by the gen sources glob
- Test: `tools/test_deep.cpp`

**Interfaces:**
- Consumes: `registerStructure` in `src/gen/structures.cpp`
- Produces:
  - `struct Wayvault { struct Room { int x, z, rx, rz; std::string role; }; std::vector<Room> rooms; int lever[3]; int door[3]; int chest[3]; int spawner[3]; };`
  - `bool planWayvault(uint32_t seed, Wayvault& out);`
  - `void registerStructureVaults();` called from `registerStructureDungeons`.

- [ ] **Step 1: Test** `planWayvault` for seeds 1, 2, and 3. Each plan has exactly three rooms whose `(rx, rz)` pairs are all different. Roles are `ante`, `hall`, and `vault`. The lever cell is inside the ante room and shares a side with the door cell (exactly one of x or z differs by 1, y matches). The chest cell is inside the vault. The spawner cell is inside the hall. The door is not inside the chest cell.

- [ ] **Step 2: Fail.**

- [ ] **Step 3: Implement the layout and the structure.** Footprints, in blocks of half-extent: ante `2,2`, hall `6,2`, vault `4,4`. The door is an `iron_door` on the shared face between hall and vault. The lever is on the hall side of that door, one block beside it, so redstone power reaches the door (`src/sim/redstone.cpp` case `DOOR`). The chest is in the vault. The spawner is in the hall, mob `skeleton`. Shell is cobblestone, floor mossy cobblestone, inside air. Bury it: `place` succeeds on land above sea, about one try in five in a region of 192, and stays 48 blocks clear of a village. `build` writes those blocks. Register key `wayvault`, name `a wayvault`, overworld only.

- [ ] **Step 4: Pass** `ninja -C build test_deep && ./build/test_deep`.

- [ ] **Step 5: Commit locally** with prefix `[claude] `.

## Self-review

- Arrow retrieval and granted spells are already tested. No task rebuilds them.
- Face nudge and the vault do not share types.
- The lever-door adjacency is the test that makes the puzzle open.
