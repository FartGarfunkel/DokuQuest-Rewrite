"""tools/port/ship_parts/cockpits.py — the cockpit family's modules (src/assets/ship_parts/cockpits.cpp builds them).
Loaded by tools/port/ship_modules.py, which gives it OUTLINES. z from the module's fore cell."""
SIDE_GLASS = [[x, y, z] for z in (2, 3, 4, 5, 6) for y in (0, 1, 2, 3) for x in (-4, 4) if not (y == 2 and z == 5)]
ROOF_GLASS = [[x, 3, z] for z in (4, 5, 6) for x in (-3, -2, -1, 0, 1, 2, 3)]

# ---------------------------------------------------------------- the measured modules (src/gen/module_shape.h)
# One factor for every module measured from the open-space reference: 7/6 blocks a metre (its 6 m room cell 7 blocks, so
# modules join on whole blocks; its 2.8 m clear room 3.3 blocks over our one-block deck).
METRE = 7.0 / 6.0
GLASS_T, PLATE_T, ROOF_T = 0.04, 0.10, 0.08   # the wall's thickness (metres) where it's glass, plate, roof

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

def measured(stations, floor):
    """each station's room section: measured where given, else the outer moved in by the wall's thickness (thin round its
    glass, the floor flat at the deck)"""
    out = []
    for i, s in enumerate(stations):
        s = dict(s)
        if s.get('in') == 'derive':
            n = len(s['out']); prev = stations[i - 1]['glass'] if i > 0 else []
            t = [GLASS_T if (f in s['glass'] or f in prev) else PLATE_T for f in range(n + 1)]
            t[0] = floor - s['out'][0][1]; t[n] = ROOF_T if n not in s['glass'] + prev else GLASS_T
            s['in'] = inset(s['out'], t, floor)
            s['in'][0][1] = floor
        out.append(s)
    return out

# cockpit_d (the reference's _BIGGS_COK_D, the owner's pick): a low wedge of a bridge. Its back a rounded box 6.1 m wide and
# 3.0 tall round a round doorway; a section six-sided forward of it (flat keel, the widest at the waist, raked sides in to
# a flat roof), tapering in plan to a blunt nose 3.9 m across; the roof falling gently and then, from 3.4 m, the windscreen
# raked at about 38 degrees down to the nose's lip; a big triangle of glass each side from 1.85 m to the nose (from its
# sill 0.2 m over the keel up to the roof's corner), the windscreen in three panes; a spine on the roof, two skid rails
# converging under the belly with teeth on their outer sides and two pairs of pods between them, a half ball each side
# by its back, a bumper bar ahead of the nose. Measured at 13 stations (tools: the study's section slices), each section
# 5 points a side: the keel's corner, the glass's sill, the waist (widest), the glass's head, the roof's corner; the
# room's sections measured at 0.6-1.85 m (its walls thick there), the outer moved in by the wall's thickness elsewhere.
COK_D_STATIONS = measured([
    {'z': 0.00, 'out': [[2.55, -0.04], [3.06, 0.65], [3.06, 1.35], [3.06, 2.10], [2.50, 2.97]], 'glass': []},
    {'z': 0.60, 'out': [[2.45, -0.04], [3.07, 0.65], [3.07, 1.10], [3.06, 1.50], [2.58, 2.88]], 'glass': [],
     'in': [[2.45, 0.05], [2.60, 0.70], [2.72, 1.10], [2.67, 1.50], [2.32, 2.72]]},
    {'z': 1.20, 'out': [[2.40, -0.05], [2.97, 0.35], [2.97, 0.85], [2.96, 1.30], [2.25, 2.85]], 'glass': [],
     'in': [[2.34, 0.05], [2.57, 0.70], [2.70, 1.05], [2.60, 1.50], [2.19, 2.66]]},
    {'z': 1.85, 'out': [[2.30, -0.05], [2.76, 0.92], [2.79, 1.00], [2.77, 1.12], [2.00, 2.75]], 'glass': [2, 3],
     'in': [[2.35, 0.05], [2.62, 0.92], [2.66, 1.00], [2.64, 1.12], [1.93, 2.62]]},
    {'z': 2.40, 'out': [[2.30, -0.03], [2.40, 0.40], [2.66, 0.95], [2.21, 1.90], [1.55, 2.70]], 'glass': [2, 3], 'in': 'derive'},
    {'z': 2.90, 'out': [[2.20, -0.04], [2.23, 0.20], [2.55, 0.85], [1.67, 2.38], [1.42, 2.62]], 'glass': [2, 3], 'in': 'derive'},
    {'z': 3.40, 'out': [[2.05, -0.02], [2.12, 0.20], [2.42, 0.75], [1.70, 2.10], [1.35, 2.50]], 'glass': [2, 3, 5], 'in': 'derive'},
    {'z': 3.90, 'out': [[1.95, -0.01], [2.02, 0.20], [2.29, 0.65], [1.68, 1.98], [1.60, 2.08]], 'glass': [2, 3, 5], 'in': 'derive'},
    {'z': 4.40, 'out': [[1.80, -0.03], [1.95, 0.20], [2.17, 0.50], [1.80, 1.60], [1.72, 1.72]], 'glass': [2, 3, 5], 'in': 'derive'},
    {'z': 4.90, 'out': [[1.65, 0.00], [1.86, 0.20], [2.04, 0.45], [1.85, 1.22], [1.78, 1.32]], 'glass': [2, 3, 5], 'in': 'derive'},
    {'z': 5.30, 'out': [[1.55, 0.00], [1.85, 0.20], [2.05, 0.65], [1.90, 0.93], [1.80, 1.02]], 'glass': [2, 3, 5], 'in': 'derive'},
    {'z': 5.60, 'out': [[1.55, 0.05], [1.82, 0.20], [2.06, 0.50], [1.99, 0.65], [1.90, 0.77]], 'glass': [], 'in': 'derive'},
    {'z': 5.85, 'out': [[1.40, 0.12], [1.60, 0.25], [1.95, 0.47], [1.92, 0.55], [1.85, 0.62]], 'glass': []},
], 0.05)
# the reference's silhouettes (its whole outside, details and all), binned a quarter metre: side [z, lowest y, highest y],
# top [z, widest |x|], front [y, widest |x|]; tools/test_ship_parts.cpp holds ours within a quarter block of them
COK_D_SILHOUETTE = {
    'dz': 0.25, 'dy': 0.25,
    'side': [[0.0, -0.21, 3.04], [0.25, -0.21, 3.04], [0.5, -0.21, 3.04], [0.75, -0.33, 3.04], [1.0, -0.33, 3.04], [1.25, -0.21, 3.04],
             [1.5, -0.34, 3.04], [1.75, -0.34, 3.04], [2.0, -0.34, 3.04], [2.25, -0.34, 3.04], [2.5, -0.34, 3.04], [2.75, -0.33, 3.04],
             [3.0, -0.36, 3.04], [3.25, -0.36, 2.6], [3.5, -0.35, 2.5], [3.75, -0.35, 2.32], [4.0, -0.35, 2.12], [4.25, -0.35, 1.91],
             [4.5, -0.35, 1.72], [4.75, -0.34, 1.52], [5.0, -0.31, 1.33], [5.25, -0.31, 1.14], [5.5, -0.31, 0.95], [5.75, -0.29, 0.78],
             [6.0, -0.06, 0.62], [6.25, 0.37, 0.62]],
    'top': [[0.0, 3.07], [0.25, 3.08], [0.5, 3.11], [0.75, 3.26], [1.0, 3.28], [1.25, 3.26], [1.5, 3.09], [1.75, 2.93], [2.0, 2.78],
            [2.25, 2.73], [2.5, 2.68], [2.75, 2.61], [3.0, 2.55], [3.25, 2.49], [3.5, 2.43], [3.75, 2.36], [4.0, 2.3], [4.25, 2.24],
            [4.5, 2.17], [4.75, 2.11], [5.0, 2.05], [5.25, 2.07], [5.5, 2.08], [5.75, 2.07], [6.0, 1.28], [6.25, 0.85]],
    'front': [[-0.25, 2.2], [0.0, 2.75], [0.25, 3.1], [0.5, 3.26], [0.75, 3.28], [1.0, 3.26], [1.25, 3.11], [1.5, 3.07], [1.75, 3.07],
              [2.0, 3.07], [2.25, 3.04], [2.5, 2.98], [2.75, 2.79], [3.0, 2.56]],
}
# its details (metres, its frame): the roof's spine [z0, z1, the ridge's half width, the cap's half width back and front,
# the cap's foot and top]; the skid rails [their middles' x back (z 0) and front (z 5.3), their half width, their foot],
# their teeth (z), their prongs on to the nose [x0, x1, y0, y1, z0, z1]; the pods [x, z0, z1, half width]; the balls,
# shallow caps on the flanks [x, y, z, radius, how proud]; the bumper bar [half width, its height, z], its struts from
# under the nose's lip [y, z]; the nose lip's two lamps [x, y, z]
COK_D_DETAILS = {'spine': [0.0, 2.92, 0.37, 0.58, 0.20, 2.96, 3.04], 'skids': [1.80, 1.00, 0.28, -0.33], 'teeth': [0.75, 1.65, 2.55, 3.45, 4.35],
                 'prongs': [0.90, 1.17, -0.31, -0.04, 4.30, 5.84], 'pods': [[0.43, 1.40, 2.67, 0.22], [0.30, 3.69, 4.95, 0.22]],
                 'balls': [3.03, 0.75, 0.98, 0.42, 0.25], 'bumper': [0.99, 0.50, 6.12], 'struts': [-0.12, 5.78], 'lamps': [1.21, 0.46, 5.86]}

MODULES = {
    'cockpit_d': {   # the reference's cockpit d, measured (above): the scout's nose
        'kind': 'cockpit', 'name': 'Wedge Cockpit', 'length': 8, 'halfWidth': 3, 'roof': 3,
        'snaps': {'aft': ['hab', 'corridor', 'cargo'], 'belly': ['legs'], 'top': ['scanner']},
        # params: its outline at the flange (where the next section's step ring meets it; [keel half width, flank x, foot, top,
        # roof edge x, roof] in blocks over the deck) and keel (its bottom there: the gear hangs from it, up inside the skid
        # rails), its shape (the stations, the doorway, the bulkhead a block deep), its silhouettes and details (metres)
        'params': {'outline': [2.97, 3.57, 0.70, 2.39, 2.92, 3.41], 'keel': -0.1,
                   'shape': {'metre': METRE, 'floor': 0.05, 'flange': 8, 'dir': -1, 'bulkhead': 1.0, 'door': [1.28, 1.18],
                             'stations': [{k: v for k, v in s.items() if k in ('z', 'out', 'in', 'glass')} for s in COK_D_STATIONS]},
                   'silhouette': COK_D_SILHOUETTE, 'details': COK_D_DETAILS},
        'variants': [{'id': 'wedge'}],
        'stats': {'scan': 1},
        # its cells (gen/ship_shell.h op "shape"): from its shape, the room's air, the deck under it, the light-tight cells
        # round it and the cells under its glass, the bulkhead across its flange round the doorway; its own mesh is all
        # that's drawn
        'interior': {'ops': [{'op': 'shape'}]},
    },
    'cockpit_glazed': {   # the owner's example: a glass box running out ahead of the body, round the faceted bay
        'kind': 'cockpit', 'name': 'Glazed Cockpit', 'length': 7, 'halfWidth': 4, 'roof': 3,
        'snaps': {'aft': ['hab', 'corridor', 'cargo'], 'belly': ['legs'], 'top': ['scanner']},
        # params: the side glass (rows z0..z1 from the deck to y1, its top row the roof's edge; the cells left solid in it,
        # [z, y]: the wall lamps'), the roof's glass (half width, rows z0..z1), the frames' spacing (the posts up the sides and
        # the ribs across the roof, in blocks) and the roof's spine bars, the underside's light
        'params': {'outline': OUTLINES['cockpit'], 'keel': -1.1, 'bayZ': 0.5, 'front': 2.0,
                   'sideGlass': [2, 7, 4], 'solid': [[5, 2]], 'roofPanes': [3.5, 4, 7], 'ribs': 2.0, 'spines': 1.5, 'chinLight': 'amber'},
        'variants': [{}, {'ribs': 1.0, 'spines': 0.0}, {'chinLight': 'azure', 'spines': 2.5}],
        'stats': {'scan': 1},
        # its cells (gen/ship_shell.h): the bay at its nose, the bridge behind (rows 2..6), its aft bulkhead open 5 wide (the
        # bridge seen from the cabin); one glass box with the bay: the side walls glass from the deck up through the roof's
        # edge (rows 2..6, the wall lamps' cells at +2 row 5 keep their wall) and the roof in panes over the bridge (x -3..3,
        # rows 4..6)
        'interior': {
            'shell': [2, 6], 'wall': 'sk_frame_wood', 'roofBlock': 'sk_frame_wood', 'closeFore': False,
            'ops': [{'op': 'bay', 'z': 0},
                    {'op': 'wall', 'z': 6, 'block': 'sk_frame_wood', 'open': [2, 3]},
                    {'op': 'cells', 'block': 'sk_frame_glass', 'at': SIDE_GLASS},
                    {'op': 'cells', 'block': 'sk_frame_glass', 'at': ROOF_GLASS}],
        },
    },
}
