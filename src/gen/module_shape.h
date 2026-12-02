// gen/module_shape.h — a ship or station module built as one low-poly mesh inside and out, its shape measured from the
// open-space reference's module (docs/research/CORVETTE_PARTS_NOTES.md: our measurements as numbers, never its meshes).
// One geometry for everything that needs it: the module's builder lofts its mesh through it (assets/ship_parts/
// module_mesh.h: the outer skin, the glass panes in their frames, the room's inner walls, floor and ceiling, the bulkhead
// and its doorway), its cells' template lays what the game needs underneath from it (gen/ship_shell.h op "shape": the
// deck you stand and build on, an invisible light-tight volume round the room for collision and air, the cells under its
// glass letting the daylight in), and the tests measure its silhouettes against the reference's.
//
// The shape: stations along the module's length, each a section measured across it: its outer outline and the room's
// inner one, each the right half (x >= 0) from the keel's corner up to the roof's corner, the same number of points at
// every station (mirrored for the left). Its facets: 0 the bottom (across, between the mirror of point 0 and point 0),
// i the one between points i - 1 and i (each side), n the top (across, between point n - 1 and its mirror); each
// interval between two stations says which facets are glass. Between stations every point runs straight.
//
// Its "shape" param, in the reference's metres and frame (x across, y up, z along it toward its nose):
//   metre      blocks a metre (one factor for every module: 7/6, the reference's 6 m cell 7 blocks, its 2.8 m room 3.3)
//   floor      the room's floor height (our deck's top, hull y 0)
//   flange     where its back face (z 0) is, in blocks from its fore cell; dir: -1, its nose toward the bow (hull -z)
//   bulkhead   the back wall's thickness in blocks (the room starts that far in front of the flange; 0: open)
//   door       [y, r]: a round doorway through the bulkhead, its middle that high, that wide (metres)
//   open       [back, front]: an end joined by the next module, left open (no faces across it, no cells past it: the
//              next module's bulkhead or room meets it)
//   stations   [{z, out: [[x, y]...], in: [[x, y]...] (optional: the room's section runs straight between the stations
//              that have one), glass: [facets...], gaps: [[side, facets...]...] (on that side, to the next station, those
//              facets left open outside and in, for a part to fill: a doorway's frame)}...], back to nose
// Hull space: x from the middle line (a cell's middle at its x), y from the deck you stand on, z along (a cell's low edge
// at its z; the bow -z).
#pragma once
#include "common/common.h"
#include "common/fs.h"
#include <vector>

namespace dq::mshape {

struct Station {   // in hull space; glass, gaps: per facet, to the next station (gaps: bit 1 port, bit 2 starboard; gap the
  // outside's, igap the room's: "igaps", as "gaps")
  float z = 0; std::vector<vec2> out, in; std::vector<u8> glass, gap, igap;
};

struct Shape {
  std::vector<Station> st;          // from the back (the flange) to the nose
  float metre = 7.f / 6.f, floorY = 0, zFlange = 0, dir = -1, bulkhead = 0;
  bool door = false; float doorY = 0, doorR = 0;   // (hull: its middle's height, its radius)
  bool openBack = false, openFront = false;        // (ends left open for the next module)
  bool sealBack = false;                           // (its cells closed past its flange too: a room standing alone, no next module there)
  bool gapAt(int interval, int facet, int side, bool inner = false) const {
    return interval >= 0 && interval + 1 < (int)st.size() && ((inner ? st[(size_t)interval].igap : st[(size_t)interval].gap)[(size_t)facet] & (side < 0 ? 1 : 2)) != 0;
  }
  int points() const { return st.empty() ? 0 : (int)st[0].out.size(); }
  int facets() const { return points() + 1; }
  float zBack() const { return st.empty() ? 0 : st.front().z; }
  float zNose() const { return st.empty() ? 0 : st.back().z; }
  float zRoom() const { return zFlange + dir * bulkhead; }   // the room's back wall (the bulkhead's face toward the nose)
  // a reference point (metres, its frame) in hull space, and back
  vec3 hull(vec3 r) const { return vec3(r.x * metre, (r.y - floorY) * metre, zFlange + dir * r.z * metre); }
  vec3 ref(vec3 h) const { return vec3(h.x / metre, h.y / metre + floorY, (h.z - zFlange) / (dir * metre)); }
};

// the module's "shape" param read (z0: its fore cell's z in hull space); false: none, or not sound
bool shapeFrom(const json& p, float z0, Shape& out);

// the section at hull z (its right half, outer or inner), each point straight between the stations either side; false:
// beyond the loft (or, inner, where there's no room). interval: the station it runs from (its glass flags)
bool sectionAt(const Shape& s, float z, bool inner, std::vector<vec2>& half, int* interval = nullptr);
// a span of a side's facets opened (a passage to a room beside it): stations put in at za and zb (hull z) where there are
// none, the facets on that side (side -1 port, +1 starboard) left open between them outside (outer) and in the room (inner)
void openSpan(Shape& s, int side, float za, float zb, const std::vector<int>& facets, bool outer, bool inner);
// the whole section, mirrored: left from the top's corner down, then right from the keel's corner up (counter-clockwise
// seen from the bow when dir -1)
std::vector<vec2> fullSection(const std::vector<vec2>& half);
bool insidePoly(const std::vector<vec2>& P, vec2 q);
bool insideOuter(const Shape& s, vec3 p);
bool insideRoom(const Shape& s, vec3 p);          // in the room (the inner loft between the bulkhead and the nose)
bool insideDoor(const Shape& s, vec3 p);          // in the doorway through the bulkhead
// the outer facet nearest p in its section (0..n), and whether it's glass there
int nearestFacet(const Shape& s, vec3 p, bool* glass = nullptr);

// what the game needs underneath (each cell by its coordinates in hull cells: x its middle, y from the deck, z its low
// edge): the room's air (a cell whose box, less a fifth of a block round its sides, is inside the room or the doorway),
// and round it the solid cells: under glass, glass cells (light let in), else hull cells (light-tight); the bulkhead's
// cells across the flange's outline but the doorway's; the deck under the room
struct Cells { std::vector<ivec3> air, hull, glass; };
Cells cellsOf(const Shape& s);

} // namespace dq::mshape
