// render/felled_mesh.h — a felled tree's blocks (sim/felled.h: the "falling_tree" entity's records) put back as they stood
// into empty, air-filled mesh inputs, a 16-block section of where it stood at a time, for the ordinary block mesher: its
// round wood with its joins, its leafy cards, its tints, the light where it stood. No land (a Smooth world's is left
// out), nothing else of the world. No GL: render/felled_layer.cpp builds and draws them; tools/test/land_test.cpp.
#pragma once
#include "render/mesher.h"
#include <functional>

namespace dq {

struct FelledCell { ivec3 p; BlockId id; u8 meta; };   // where it stood (world), what it was
// the entity's records [x, y, z, key, radius?, meta?] (relative to the stump) as cells
std::vector<FelledCell> felledCells(const json& blocks, ivec3 stump);
// each section the tree stood in: its world corner and its input. `w` (may be null: full sun): the light and climate
// there, and what its lowest wood stood on (so its foot is drawn as it was, with end grain where it was cut).
void felledMeshInputs(const std::vector<FelledCell>& cells, const World* w, const std::function<void(ivec3, const MeshInput&)>& fn);

} // namespace dq
