# Low-Poly Props and the Interior Skin Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Ship fittings drawn as low-poly models where their blocks stand (the first six), and a low-poly skin that
panels the insides of rooms walled with frame blocks.

**Architecture:** Props are built with the existing low-poly kit (`assets/item_lowpoly_kit.h`) as item models keyed
`prop:<name>` (built on the item workers like the space items), and drawn by a new render layer at every block whose
definition names one (`"lowpoly": "<name>"`); the mesher stops drawing those blocks' box models (their boxes stay for
collision and picking). The skin is a render layer that, for frame blocks near the camera, builds a cached low-poly mesh
of panels on every face that borders open air inside, rebuilt when the world changes.

**Tech Stack:** C++20 (dqcore/dqclient), the low-poly kit, Python data patches (tools/port/ship_kit.py), smoke-script
playtests.

**Spec:** docs/superpowers/specs/2026-12-01-lowpoly-ships-design.md. The hulls, the rebuilt starter ships and the
station come in a second plan after the ships-and-stations study (the spec's step 0).

## Global Constraints

- The game's low-poly look: faceted, flat-shaded planes, painted in flat colours from the kit palette
  (docs/research/SHIP_KIT_NOTES.md 6.2); glowing parts unlit (`glowP`).
- Budgets: a fitting at most 600 triangles, a machine at most 1,200.
- A prop fills its cell: model space -0.5..0.5 on x and z, its foot at y = -0.5, within 0.02 of the cell.
- Turned like the box models: back toward -z at meta 0, +x at 1, +z at 2, -x at 3 (tools/port/ship_kit_models.py).
- Existing block keys keep working; the blocks keep their box shapes for collision and picking.
- No other game named. Commits local only, "[claude] " prefix, ending "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>".
- Data changes are made by running only tools/port/ship_kit.py and space_faces.py on data/, and are staged from a clean
  export of HEAD's data (the scratchpad kit_stage.sh), never the whole patch chain.

## Review Focus

- A prop block whose model isn't built yet (the first frames): nothing is drawn rather than a crash, and its box model is
  not drawn either. Accepted: a moment's gap.
- A player in the voxel look (charLook 0): props are still drawn low-poly (they're kit things, like the space items).
- A prop block broken or replaced: it stops being drawn by the next scan (Task 1: the layer re-checks the block each draw).
- The item in a slot or a hand shows the low-poly model, not the boxes (Task 1 test: the block item's model is the prop).
- A frame-block room edited (a wall knocked out): the skin there is rebuilt, not left floating (Task 3 test: the skin
  builder's output for a changed room).

---

### Task 1: The prop pipeline and the captain's seat

**Files:**
- Create: `src/assets/prop_lowpoly.h`, `src/assets/prop_lowpoly.cpp`, `src/render/prop_layer.cpp`, `tools/test_lowpoly_props.cpp`
- Modify: `src/assets/item_models.cpp` (build `prop:` keys; a block item whose block has `lowpoly` takes that prop's model),
  `src/world/shapes.cpp` (a block with `lowpoly` draws no boxes; its boxes stay for collision and picking),
  `src/render/item_layers.cpp` (register the layer), `tools/port/ship_kit.py` (`lowpoly` on the pieces that have a prop),
  `CMakeLists.txt`

**Interfaces:**
- Produces: `bool propKey(const std::string& key)` (true for `prop:<name>` with a builder); `bool buildProp(const std::string& name, const TileSet& ts, VoxelModel& out)`;
  `const std::vector<std::string>& propNames()`; `size_t propBudget(const std::string& name)` (600 or 1,200);
  `void registerPropLayer()`.

- [ ] **Step 1: Write `tools/test_lowpoly_props.cpp`**: for every name in `propNames()`: builds, has triangles, at most
  `propBudget(name)`, its bounds within the cell (±0.02); for every block with `lowpoly`: its name is in `propNames()`;
  `sk_captain_seat` has `lowpoly` = `"captain_seat"`.
- [ ] **Step 2: Run it** — FAIL (no props).
- [ ] **Step 3: Implement** the pipeline and the captain's seat (pedestal, a padded seat and a high back with a headrest
  as chamfered boxes, armrests, a flight stick and a throttle with lit tips, azure trim lines; about 300 triangles).
- [ ] **Step 4: Run the test, test_ship_kit, test_content** — PASS; screenshot the seat in the kit room.
- [ ] **Step 5: Commit.**

### Task 2: Five more fittings

**Files:** Modify `src/assets/prop_lowpoly.cpp`, `tools/port/ship_kit.py`, `tools/test_lowpoly_props.cpp`.

**Interfaces:** props `crew_seat`, `helm_console` (raked desk, three screens lit with the animated screen pictures' colours
as glow planes, a button row), `cargo_crate` (chamfered box, orange corner guards, a stencil plate), `bunk` (frame on
posts, mattress, pillow, reading lamp), `kit_locker` (two doors with vents and handles, a lamp); blocks `sk_crew_seat`,
`sk_helm_console`, `sk_cargo_crate`, `sk_bunk`, `sk_kit_locker` name them.

- [ ] **Step 1: Add to the test** the five names and their blocks. **Step 2: Run** — FAIL.
- [ ] **Step 3: Implement.** **Step 4: Run** — PASS; screenshot a cabin and a bridge corner; compare with the owner's shots.
- [ ] **Step 5: Commit.**

### Task 3: Frame blocks and the interior skin

**Files:** Create `src/render/skin_mesh.h`, `src/render/skin_mesh.cpp` (the builder, no GL), `src/render/skin_layer.cpp`,
`tools/test_skin.cpp`; modify `tools/port/ship_kit.py` (the frame blocks), `CMakeLists.txt`.

**Interfaces:**
- Blocks: `sk_frame` (wall/ceiling/floor frame: invisible, solid, seals air; `"skin": "wall"`), `sk_frame_floor`
  (`"skin": "floor"`), `sk_frame_glass` (seals, see-through; `"skin": "window"`, framed by the skin).
- `struct SkinQuad { vec3 p[4]; u32 rgba; bool glow; };`
  `void buildSkin(const std::function<int(ivec3)>& skinAt, ivec3 lo, ivec3 hi, std::vector<SkinQuad>& out)` —
  `skinAt` gives 0 (open air), 1 wall, 2 floor, 3 window, -1 other solid. For every face of a skin cell toward open air:
  a bevelled inset panel (wall), a carbon plate with a runner every row along the room's long axis (floor), a frame round
  the glass (window); a rib every third wall cell along a run; an accent strip at waist height (one block up from the
  floor) and at the ceiling edge; a chamfer fillet along every edge where a wall meets the floor or the ceiling. The accent
  is azure toward -z of the room's middle, amber toward +z.
- The layer meshes per 16³ section with skin cells near the camera, caches by the world's edit serial, draws with block
  light, glow parts unlit.

- [ ] **Step 1: Write `tools/test_skin.cpp`**: a 5 × 4 × 7 room of `1`s round air: every inside face gets panels, no
  quad faces solid; the floor's runner; fillets along all 4 floor and 4 ceiling edges; strips present; a wall knocked out
  (that cell 0): no panel left on its inside face and the hole's sides get panels.
- [ ] **Step 2: Run** — FAIL. **Step 3: Implement** the builder, the blocks and the layer. **Step 4: Run** — PASS;
  screenshot the kit room rebuilt from frame blocks, day and night; compare with the owner's shots.
- [ ] **Step 5: Commit.**
