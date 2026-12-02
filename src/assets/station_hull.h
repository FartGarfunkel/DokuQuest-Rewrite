// assets/station_hull.h — a station's outside (sim/station_kind.h: its body, ring, features and colours), low-poly in the
// ships' style (docs/research/SHIPS_AND_STATIONS_NOTES.md 4.1, 6c; the owner's landed-ship example): a faceted body cut
// from planes (an octahedron, a block or a globe with chamfered edges, a drum), its faces panelled with raised plates over
// dark seams, rows of lit windows, vents and tanks, a livery band round its middle and lit strips down its chamfers; a flat
// front face holding the mouth (a thick frame lit round its opening, floodlights, the tube's walls going in), beacons
// lighting the approach; a ring round its long axis on spokes (or broken into arcs), a feature on top (a dome, a tower, a
// mast, pods) and one under it (a wheel, a spire, a keel tower, pods), nav lights. Painted with the hulls' pictures (the
// Base pack's metals: tools/port/ship_hull_paint.py), its glows unlit.
//
// Its space is the station realm's (band-local blocks: gen/station_realm.h): it wraps the rooms with a margin, the mouth's
// opening square with the tube's air. Quads of part P_SHELL are the tube's walls seen past the mouth from afar (in the
// station's own rooms the real tube is there instead). No GL: render/station_layer.cpp draws it.
#pragma once
#include "assets/ship_hull.h"
#include "sim/station_kind.h"

namespace dq::hull {

constexpr u8 P_SHELL = 250;   // (clear of assets/ship_parts.h's P_BODY, P_PLUME and the movers' P_MOVER + i)

struct StationShape {
  vec3 centre{0};                                  // the body's middle (the station's place in the system is here)
  std::vector<std::pair<vec3, float>> planes;      // its body: inside where dot(n, p - centre) <= d for every plane
  bool inside(vec3 p, float margin = 0) const;     // in the body, at least margin from its surface
  float radius = 0;                                // half its widest (the ring and features included)
};
StationShape stationShape(const StationKind& k);
const Model* stationHull(const StationKind& k);    // built once per station (and seed), kept

} // namespace dq::hull

namespace dq {
void registerStationLayer();          // render/station_layer.cpp
void registerShipSnapsLayer();        // render/ship_snaps_layer.cpp: the hands-on builder's lit places at the build pad
void setStationDrawSeed(i32 seed);    // draw every station as a world of this seed would have it (0: each its own; playtests)
}
