"""tools/port/ship_measure.py — helpers for the ship modules measured from the open-space reference and built as one mesh
inside and out (src/gen/module_shape.h): the one scale every module shares, and a station's room section moved in from its
outer one by the wall's thickness where it wasn't measured. Used by the families' files (tools/port/ship_parts/*.py), which
load it with load()."""
import importlib.util, pathlib

# One factor for every module measured from the open-space reference: 7/6 blocks a metre (its 6 m room cell 7 blocks, so
# modules join on whole blocks; its 2.8 m clear room 3.3 blocks over our one-block deck).
METRE = 7.0 / 6.0
GLASS_T, PLATE_T, ROOF_T = 0.04, 0.10, 0.08   # the wall's thickness (metres) where it's glass, plate, roof

def load():   # this file as a module (the families are loaded by path, not as a package)
    spec = importlib.util.spec_from_file_location('ship_measure', pathlib.Path(__file__))
    m = importlib.util.module_from_spec(spec); spec.loader.exec_module(m); return m

def _full(h):   # the whole section from the half (left from the top's corner down, then right from the keel's corner up)
    return [(-x, y) for x, y in reversed(h)] + list(h)

def _facet_of(k, n):   # the full outline's edge k: its facet (gen/module_shape.cpp nearestFacet)
    return n - 1 - k if k < n - 1 else 0 if k == n - 1 else k - n + 1 if k < 2 * n - 1 else n

def inset(half, t, floor):
    """the section moved in by the wall's thickness: each corner along the bisector of its two facets' inward normals, by
    the thicker of them (mitred, at most twice it), nothing below the floor"""
    P = _full(half); n = len(half); m = len(P)
    def edge(k):   # the edge from P[k] to the next point that isn't P[k] (its inward normal, its facet)
        j = (k + 1) % m
        while (P[j][0] - P[k][0]) ** 2 + (P[j][1] - P[k][1]) ** 2 < 1e-10: j = (j + 1) % m
        dx, dy = P[j][0] - P[k][0], P[j][1] - P[k][1]; L = (dx * dx + dy * dy) ** 0.5
        return (-dy / L, dx / L), t[_facet_of(k, n)]   # (in: the outline runs counter-clockwise)
    def back(k):   # the edge arriving at P[k] from the last point before it that isn't P[k]
        i = (k - 1) % m
        while (P[i][0] - P[k][0]) ** 2 + (P[i][1] - P[k][1]) ** 2 < 1e-10: i = (i - 1) % m
        dx, dy = P[k][0] - P[i][0], P[k][1] - P[i][1]; L = (dx * dx + dy * dy) ** 0.5
        return (-dy / L, dx / L), t[_facet_of((k - 1) % m, n)]
    out = []
    for k in range(n, m):
        (n1, t1), (n2, t2) = back(k), edge(k)
        bx, by = n1[0] + n2[0], n1[1] + n2[1]; bl = (bx * bx + by * by) ** 0.5
        bx, by = (bx / bl, by / bl) if bl > 1e-6 else n2
        d = max(t1, t2) / max(0.5, bx * n1[0] + by * n1[1])
        x, y = P[k][0] + bx * d, max(floor, P[k][1] + by * d)
        out.append([round(x, 3), round(y, 3)])
    return out

def measured(stations, floor, plate=PLATE_T, roof=ROOF_T, rise=False, clamp=False):
    """each station's room section: measured where given, else ('derive') the outer moved in by the wall's thickness
    (thin round its glass, the floor flat at the deck; rise: where the keel comes up over the deck, as under a glass nose,
    the floor up with it a plate's thickness over it; clamp: each room point held inside its outer one)"""
    out = []
    for i, s in enumerate(stations):
        s = dict(s)
        if s.get('in') == 'derive':
            n = len(s['out']); prev = stations[i - 1]['glass'] if i > 0 else []
            t = [GLASS_T if (f in s['glass'] or f in prev) else plate for f in range(n + 1)]
            up = rise and s['out'][0][1] + plate > floor
            t[0] = plate if up else floor - s['out'][0][1]; t[n] = roof if n not in s['glass'] + prev else GLASS_T
            s['in'] = inset(s['out'], t, floor)
            s['in'][0][1] = round(s['out'][0][1] + plate, 3) if up else floor
            if clamp:   # (a section too small for its walls, at a nose's tip: the room held inside it, never out through it)
                ylo, yhi = min(q[1] for q in s['out']), max(q[1] for q in s['out'])
                s['in'] = [[round(min(q[0], o[0] - 0.02), 3), round(min(max(q[1], ylo + 0.02), yhi - 0.02), 3)] for q, o in zip(s['in'], s['out'])]
                for k in range(1, len(s['in'])): s['in'][k][1] = max(s['in'][k][1], s['in'][k - 1][1])
        out.append(s)
    return out

def shape(stations, floor, flange, bulkhead=0.0, door=None, dir=-1, open=None):
    """a module's "shape" param (src/gen/module_shape.h) from its stations (each its z, outer and room sections, glass
    facets, and the facets left open for a part to fill: gaps outside, igaps in the room); open: [back, front] ends joined
    by the next module"""
    s = {'metre': METRE, 'floor': floor, 'flange': flange, 'dir': dir, 'bulkhead': bulkhead,
         'stations': [{k: v for k, v in st.items() if k in ('z', 'out', 'in', 'glass', 'gaps', 'igaps')} for st in stations]}
    if door: s['door'] = door
    if open: s['open'] = list(open)
    return s

# ---------------------------------------------------------------- the room cores (the habs, the engine room)
# The reference's room core seen from outside (its 1x2 and 1x1 cores with the side walls' outer faces; the same section
# for both): a box 6.04 m across with rounded-off chamfers, a deep one along the roof's edges and a small one along the
# keel's. Each section 5 points a side: the keel's corner, the flank's foot, its waist, its top, the roof's corner (its
# outer faces: the keel at -0.1 m with two rails under it to -0.2 m, the flank straight at 3.02 m from 0.12 m to 2.78 m,
# the roof chamfered in to 2.42 m at 3.04 m). The room inside an octagon over a floor at 0.13 m: 1.9 m out at the floor,
# chamfered out to 2.5 m at 0.9 m, its walls at 2.62 m from 1.45 m to 2.15 m, the ceiling's chamfer in to 1.76 m at 2.9 m.
# Measured from the study's section slices (z every 0.5 m along the core) and its silhouettes binned a quarter metre.
ROOM_OUT = [[2.45, -0.10], [3.02, 0.12], [3.02, 1.45], [3.02, 2.78], [2.42, 3.04]]
ROOM_IN = [[1.90, 0.13], [2.50, 0.90], [2.62, 1.45], [2.62, 2.15], [1.76, 2.90]]
ROOM_FLOOR = 0.13
FLANKS = [[-1, 2, 3, 4], [1, 2, 3, 4]]   # (the flanks and the roof's chamfers on both sides: the kit's plate columns and shoulders fill them)

# the reference's four room styles inside the same core (its walls, floor and ceiling in each style, sliced across a 1x1
# room; the width of the plain walls' inner faces at each height, the median along it, read as the room's five points):
# a an octagon flaring to its waist, b near boxy, c widening upward to a high shoulder, d a deep octagon
# (each held within our ring's 2.62 m, the depth its timber ribs and frames take; the reference's walls are thinner)
ROOM_STYLES = {k: [[min(x, ROOM_IN[2][0]), y] for x, y in v] for k, v in {
               'a': [[1.78, 0.13], [2.16, 0.76], [2.70, 1.20], [2.50, 1.68], [1.86, 2.40]],
               'b': [[2.13, 0.15], [2.55, 0.50], [2.70, 0.90], [2.60, 1.70], [2.30, 2.45]],
               'c': [[2.13, 0.13], [2.25, 0.60], [2.46, 1.06], [2.88, 1.75], [2.60, 2.60]],
               'd': [[1.71, 0.13], [2.18, 0.44], [2.60, 1.06], [2.62, 1.69], [2.04, 2.62]]}.items()}

def room_stations(zs, door=None, inner=None):
    """the core's stations at zs (metres from its back), its flanks and chamfers left for the kit's columns; door: [z0, z1]
    on the port side, the room's wall there left open for the doorway's bay; inner: the room's section (default ours, the
    scout's cabin)"""
    out = []
    for z in zs:
        st = {'z': z, 'out': ROOM_OUT, 'in': inner or ROOM_IN, 'glass': [], 'gaps': FLANKS}
        if door and abs(z - door[0]) < 1e-6: st['igaps'] = [[-1, 1, 2, 3, 4]]
        out.append(st)
    return out

# the reference's silhouettes (the cores with their walls' outsides, the end walls left out), binned a quarter metre
# from the back: side [z, lowest y, highest y], top [z, widest |x|], front [y, widest |x|] (tools/test_ship_parts.cpp
# holds ours within a quarter block of them)
SIL_1X2 = {'dz': 0.25, 'dy': 0.25,
 'side': [[0.125, -0.2, 3.01], [0.375, -0.2, 3.01], [0.625, -0.2, 3.01], [0.875, -0.2, 3.08], [1.125, -0.2, 3.08],
    [1.375, -0.2, 3.08], [1.625, -0.2, 3.08], [1.875, -0.2, 3.08], [2.125, -0.2, 3.07], [2.375, -0.2, 3.01],
    [2.625, -0.2, 3.01], [2.875, -0.2, 3.01], [3.125, -0.2, 3.01], [3.375, -0.2, 3.01], [3.625, -0.2, 3.01],
    [3.875, -0.2, 3.07], [4.125, -0.2, 3.08], [4.375, -0.2, 3.08], [4.625, -0.2, 3.08], [4.875, -0.2, 3.08],
    [5.125, -0.2, 3.08], [5.375, -0.2, 3.01], [5.625, -0.2, 3.01], [5.875, -0.2, 3.01], [6.125, -0.2, 3.01],
    [6.375, -0.2, 3.01], [6.625, -0.2, 3.01], [6.875, -0.2, 3.08], [7.125, -0.2, 3.08], [7.375, -0.2, 3.08],
    [7.625, -0.2, 3.08], [7.875, -0.2, 3.08], [8.125, -0.2, 3.07], [8.375, -0.2, 3.01], [8.625, -0.2, 3.01],
    [8.875, -0.2, 3.01], [9.125, -0.2, 3.01], [9.375, -0.2, 3.01], [9.625, -0.2, 3.01], [9.875, -0.2, 3.07],
    [10.125, -0.2, 3.08], [10.375, -0.2, 3.08], [10.625, -0.2, 3.08], [10.875, -0.2, 3.08],
    [11.125, -0.2, 3.08], [11.375, -0.2, 3.01], [11.625, -0.2, 3.01], [11.875, -0.2, 3.01]],
 'top': [[0.125, 3.0], [0.375, 3.01], [0.625, 3.01], [0.875, 3.01], [1.125, 3.01], [1.375, 3.01], [1.625, 3.0],
    [1.875, 3.0], [2.125, 3.0], [2.375, 3.0], [2.625, 3.0], [2.875, 3.0], [3.125, 3.0], [3.375, 3.0],
    [3.625, 3.0], [3.875, 3.0], [4.125, 3.0], [4.375, 3.0], [4.625, 3.01], [4.875, 3.01], [5.125, 3.08],
    [5.375, 3.01], [5.625, 3.01], [5.875, 3.0], [6.125, 3.0], [6.375, 3.01], [6.625, 3.01], [6.875, 3.08],
    [7.125, 3.01], [7.375, 3.01], [7.625, 3.0], [7.875, 3.0], [8.125, 3.0], [8.375, 3.0], [8.625, 3.0],
    [8.875, 3.0], [9.125, 3.0], [9.375, 3.0], [9.625, 3.0], [9.875, 3.0], [10.125, 3.0], [10.375, 3.0],
    [10.625, 3.01], [10.875, 3.01], [11.125, 3.01], [11.375, 3.01], [11.625, 3.01], [11.875, 3.0]],
 'front': [[-0.125, 2.8], [0.125, 3.01], [0.375, 3.01], [0.625, 3.01], [0.875, 3.01], [1.125, 3.0], [1.375, 3.0],
    [1.625, 3.01], [1.875, 3.08], [2.125, 3.01], [2.375, 3.01], [2.625, 3.01], [2.875, 2.95]]}
SIL_1X1 = {'dz': 0.25, 'dy': 0.25,
 'side': [[0.125, -0.2, 3.01], [0.375, -0.2, 3.01], [0.625, -0.2, 3.01], [0.875, -0.2, 3.06], [1.125, -0.2, 3.08],
    [1.375, -0.2, 3.08], [1.625, -0.2, 3.08], [1.875, -0.2, 3.08], [2.125, -0.2, 3.07], [2.375, -0.2, 3.01],
    [2.625, -0.2, 3.01], [2.875, -0.2, 3.01], [3.125, -0.2, 3.01], [3.375, -0.2, 3.01], [3.625, -0.2, 3.01],
    [3.875, -0.2, 3.07], [4.125, -0.2, 3.08], [4.375, -0.2, 3.08], [4.625, -0.2, 3.08], [4.875, -0.2, 3.08],
    [5.125, -0.2, 3.08], [5.375, -0.2, 3.02], [5.625, -0.2, 3.01], [5.875, -0.2, 3.01]],
 'top': [[0.125, 3.0], [0.375, 3.01], [0.625, 3.01], [0.875, 3.01], [1.125, 3.01], [1.375, 3.01], [1.625, 3.0],
    [1.875, 3.0], [2.125, 3.0], [2.375, 3.0], [2.625, 3.0], [2.875, 3.0], [3.125, 3.0], [3.375, 3.0],
    [3.625, 3.0], [3.875, 3.0], [4.125, 3.0], [4.375, 3.0], [4.625, 3.01], [4.875, 3.01], [5.125, 3.08],
    [5.375, 3.01], [5.625, 3.01], [5.875, 3.0]],
 'front': [[-0.125, 2.57], [0.125, 3.01], [0.375, 3.01], [0.625, 3.01], [0.875, 3.01], [1.125, 2.94], [1.375, 2.94],
    [1.625, 3.01], [1.875, 3.08], [2.125, 3.01], [2.375, 3.01], [2.625, 3.01], [2.875, 2.95]]}

