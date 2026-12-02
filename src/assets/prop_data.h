// assets/prop_data.h — low-poly props described as data (data/space/props_space.json, written by
// tools/port/items_space.py): the space furniture themes and the refiners, each a list of the low-poly kit's shapes (boxes,
// whole-picture boxes, shafts, balls, rings, faces) painted from the game's own pictures (a tile, a patch of one) — only
// lights glow a colour and glass is glass — in the props' model space (assets/prop_lowpoly.h: one block across, the foot at
// y -0.5, the back toward -z). They join the coded props in every table there (names, budgets, bounds, openings), so a
// block names one with "lowpoly" as it names any prop. A shape:
//   {"box": [c], "h": [half x, y, z], "ch": chamfer, "p": paint, "e": its ends' (top and bottom) paint, "yaw"/"tilt"/"roll": degrees}
//   {"pbox": [c], "h": [...], "p": sides, "t": top, "f": front, "yaw": degrees}     each face the whole picture
//   {"shaft": [a], "to": [b], "r": [r0, r1], "p": paint, "n": sides}
//   {"ball": [c], "r": [x, y, z], "p": paint, "rings": n, "segs": n}
//   {"ring": [c], "axis": [n], "R": radius, "r": its section's, "p": paint, "n": stations, "sides": n}
//   {"quad": [[a], [b], [c], [d]], "p": paint}                                       a face, the whole picture on it
// A paint: {"tile": name, "rect": [x, y, w, h] (sixteenths), "k": brightness} | {"glow": [r, g, b]} | {"glass": [r, g, b]}.
#pragma once
#include "common/common.h"
#include "common/fs.h"
#include "assets/prop_lowpoly.h"
#include <string>
#include <vector>

namespace dq {
namespace lpi { struct Kit; }

struct DataProp {
  std::string name;
  size_t budget = 600;
  vec3 lo{-0.5f}, hi{0.5f};
  bool wall = false;
  bool opens = false; PropOpening opening;          // a lid or two doors (a store that opens where it stands)
  std::vector<vec3> spotsIn; vec3 spotOut{0}; bool spots = false;   // a refiner's hoppers and its tray (model space)
  json paints, ops;
};
const std::vector<std::string>& dataPropNames();
const DataProp* dataProp(const std::string& name);
void buildDataProp(const DataProp& p, lpi::Kit& K);

} // namespace dq
