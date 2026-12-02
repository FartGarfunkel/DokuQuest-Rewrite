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

def measured(stations, floor, plate=PLATE_T, roof=ROOF_T):
    """each station's room section: measured where given, else ('derive') the outer moved in by the wall's thickness
    (thin round its glass, the floor flat at the deck)"""
    out = []
    for i, s in enumerate(stations):
        s = dict(s)
        if s.get('in') == 'derive':
            n = len(s['out']); prev = stations[i - 1]['glass'] if i > 0 else []
            t = [GLASS_T if (f in s['glass'] or f in prev) else plate for f in range(n + 1)]
            t[0] = floor - s['out'][0][1]; t[n] = roof if n not in s['glass'] + prev else GLASS_T
            s['in'] = inset(s['out'], t, floor)
            s['in'][0][1] = floor
        out.append(s)
    return out

def shape(stations, floor, flange, bulkhead=0.0, door=None, dir=-1):
    """a module's "shape" param (src/gen/module_shape.h) from its stations"""
    s = {'metre': METRE, 'floor': floor, 'flange': flange, 'dir': dir, 'bulkhead': bulkhead,
         'stations': [{k: v for k, v in st.items() if k in ('z', 'out', 'in', 'glass')} for st in stations]}
    if door: s['door'] = door
    return s
