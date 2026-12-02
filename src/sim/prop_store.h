// sim/prop_store.h — the low-poly stores that open where they stand (crates, cargo containers, the kit locker: the owner,
// 2026-12-01: "all the new crates ... need in world immersion"): worked by hand as a chest is (sim/chest_work.h: use opens
// the lid or the doors, use at a spot puts in, a strike takes out), their things lying in the prop itself. Here is where
// they lie, in the prop's own model space (assets/prop_lowpoly.h: one block across, x and z -0.5..0.5, its foot at y -0.5,
// its front toward +z), so the slots and the aim (sim/chest_work.cpp) and the models' insides (assets/prop_lowpoly.cpp: the
// tray under a lid, a locker's shelves) agree.
#pragma once
#include "common/common.h"
#include <string>

namespace dq {
class World;

struct PropStore {
  bool shelves = false;   // a locker: rows of nine on its shelves behind its doors, the top shelf first; else a crate: rows
                          // of nine on the tray under its lid, the back row first. Columns left to right as you face it
  float x0 = -0.4f, x1 = 0.4f, z0 = -0.4f, z1 = 0.4f;   // the tray's extent; a locker's shelves' (z1 its open front)
  float floorY = 0, rimY = 0;                         // a crate: the tray the things lie on, the lid's seam over it
  float shelfY[3] = {0, 0, 0};                        // a locker: its shelves' tops, the top one first (the last its floor)
  float topY = 0;                                     // ... and the underside of its top, over the top shelf
  int rows = 3, cols = 9;
};
const PropStore* propStore(const std::string& lowpoly);   // a prop's (its "lowpoly" name); null if it isn't a store that opens
const PropStore* propStoreAt(World& w, ivec3 at);         // the store standing there (a block with a container and such a prop)
// the prop's model space -> block units, the cell's low corner at 0: turned by its meta, sunk onto a slab, placed as it was
// set down (as assets/prop_lowpoly.h propCellMatrix draws it)
mat4 propStoreMatrix(World& w, ivec3 at);
// slot i's middle in model space (where its thing lies), and a point to look at to reach it (a shelf's front edge: from above,
// the shelf over it hides the back of a lower one)
vec3 propStoreSlot(const PropStore& s, int i);
vec3 propStoreSlotAim(const PropStore& s, int i);
// the slot a ray (model space: from o along d) reaches into, -1 none: onto a crate's tray (or under where it comes in over
// the rim), into a locker by its open front (the shelf by the height it comes in at, the column where it meets that shelf)
int propStoreSlotAtRay(const PropStore& s, vec3 o, vec3 d);

} // namespace dq
