"""tools/port/ship_parts/cockpits_measured.py — the rest of the corvette cockpits, each measured from the open-space
reference's (our numbers in tools/port/ship_parts/measured/cockpits.json) and built as one mesh inside and out by
src/assets/ship_parts/cockpits.cpp cockpit_measured: its head lofted through seven-point half sections (the keel's corner,
two lower chamfers, the flank, two upper chamfers, the roof's corner: its bottom, its widest and its top exact at every
station), its glass where the reference's is, a bulkhead a block deep at its back with the round doorway; the pieces
beside the head (the canopies' sides, the dome bridge's turret dome) lofted through eight-sided sections. Its room the head
moved in by the wall's thickness, its floor flat at the deck.

  cockpit_a    the domed bridge: a boxy house with a long glazed nose, a gun dome on its roof
  cockpit_b    the bulb bridge: a rounded head, glass wrapped round its brow
  cockpit_c1   the slim canopy (the reference's first canopy head): its four sides pieces the cuts (c1, c2, c3 and the one
               the reference never placed with it)
  cockpit_c4   the raked canopy (its second head), cut the same way (c4, c5, c6, side2)
  cockpit_e    the observation deck: a wide low bridge three cells across, glass along its nose
(cockpit_c9 in cockpits.py is the third head, measured by hand; its other sides are its cuts here: FITS_CUTS)
Loaded by tools/port/ship_modules.py. z from the module's fore cell."""
import importlib.util, json, math, pathlib
_spec = importlib.util.spec_from_file_location('ship_measure', pathlib.Path(__file__).resolve().parent.parent / 'ship_measure.py')
SM = importlib.util.module_from_spec(_spec); _spec.loader.exec_module(SM)
M = SM.METRE
MEAS = json.loads((pathlib.Path(__file__).resolve().parent / 'measured' / 'cockpits.json').read_text())
FLOOR = 0.1   # (the reference's bridges' floors at their backs: 0.1 m over the keel's datum, give or take a few cm)

def _stations(key):
    return SM.measured([dict(s, **{'in': 'derive'}) for s in MEAS[key]['stations']], FLOOR, rise=True, clamp=True)

def _outline(st0):
    """the outline at the flange ([keel half width, flank x, foot, top, roof edge x, roof], blocks over the deck) and keel"""
    o = st0['out']; f = FLOOR
    return ([round(o[0][0] * M, 3), round(o[2][0] * M, 3), round((o[2][1] - f) * M, 3), round((o[4][1] - f) * M, 3),
             round(o[6][0] * M, 3), round((o[6][1] - f) * M, 3)], round((o[0][1] - f) * M, 3))

def _cells(m):
    return max(1, math.ceil(m * M - 0.05))

def _module(key, name, stats, cuts=None, extra=None):
    """a measured cockpit's module: its head's shape and silhouette, its pieces; cuts: [(cut id, measured key)] whose
    pieces and silhouette replace the first's"""
    first = cuts[0][1] if cuts else key
    st = _stations(first)
    outline, keel = _outline(st[0])
    m = MEAS[first]
    half = max(max(p[0] for p in s['out']) for s in st)
    for pc in m['pieces']:
        for r in pc['st']: half = max(half, r[1], r[2] * 0.7071)
    top = max(max(p[1] for p in s['out']) for s in st)
    for pc in m['pieces']:
        for r in pc['st']: top = max(top, r[3])
    params = {'outline': outline, 'keel': keel, 'shape': SM.shape(st, FLOOR, _cells(m['length_m']), bulkhead=1.0, door=[FLOOR + 1.23, 1.18]),
              'silhouette': m['silhouette'], 'pieces': m['pieces'], 'masts': m['masts']}
    if extra: params.update(extra)
    variants = [{'id': cuts[0][0]}] + [{'id': cid, 'pieces': MEAS[mk]['pieces'], 'silhouette': MEAS[mk]['silhouette']} for cid, mk in cuts[1:]] if cuts else [{'id': 'measured'}]
    return {'kind': 'cockpit', 'name': name, 'build': 'cockpit_measured', 'length': _cells(m['length_m']), 'halfWidth': max(3, math.ceil(half * M - 0.3)),
            'roof': max(3, math.ceil((top - FLOOR) * M - 0.2)),
            'snaps': {'aft': ['hab', 'corridor', 'cargo'], 'belly': ['legs'], 'top': ['scanner']},
            'params': params, 'variants': variants, 'stats': stats,
            # its cells (gen/ship_shell.h op "shape"): the room's air, the deck under it, the light-tight cells round it and
            # under its glass, the bulkhead across its flange round the doorway; its own mesh is all that's drawn
            'interior': {'ops': [{'op': 'shape'}]}}

# the canopies: the reference's three heads on its four sides pieces (its placed cockpits: head 1 with sides 1, 3, 4 are
# c1, c2, c3; head 2 the same are c4, c5, c6; head 3 c7, c8, c9; sides 2 it never placed: our fourth cut of each)
MODULES = {
    # (its glazed nose's tip rounds off within the last quarter metre faster than our stations follow: within 0.35 block)
    'cockpit_a': _module('a', 'Domed Bridge', {'scan': 1, 'firepower': 1}, extra={'silTol': 0.35}),
    # (its brow steps out over its waist, and its chin rounds off at its tip, where our straight runs between stations
    # can't quite follow: within 0.4 block)
    'cockpit_b': _module('b', 'Bulb Bridge', {'scan': 1}, extra={'silTol': 0.4}),
    'cockpit_c1': _module('c_h1s1', 'Slim Canopy', {'scan': 1, 'agility': 0.2},
                          cuts=[('c1', 'c_h1s1'), ('c2', 'c_h1s3'), ('c3', 'c_h1s4'), ('side2', 'c_h1s2')]),
    'cockpit_c4': _module('c_h2s1', 'Raked Canopy', {'scan': 1, 'agility': 0.2},
                          cuts=[('c4', 'c_h2s1'), ('c5', 'c_h2s3'), ('c6', 'c_h2s4'), ('side2', 'c_h2s2')]),
    'cockpit_e': _module('e', 'Observation Deck', {'scan': 2, 'crew': 2}),
}

# the third head (cockpit_c9, measured by hand in cockpits.py with its own sides 4) on the other sides pieces: its cuts c7
# (sides 1), c8 (sides 3) and side2, each the sides measured here, its own sides' details left off (the ridge's mast kept)
FITS_CUTS = {'cockpit_c9': [{'id': cid, 'pieces': MEAS[mk]['pieces'], 'silhouette': MEAS[mk]['silhouette'],
                             'details': {'masts': [[0.27, 2.12, 3.49]], 'lamps': [0.42, 1.55, 6.55]}}
                            for cid, mk in (('c7', 'c_h3s1'), ('c8', 'c_h3s3'), ('side2', 'c_h3s2'))]}

# each on the scout's body on the test pad (the rule shipAssembly picks one: tools/playtests/ship_module_shots.json): the
# cockpit's flange against the short ring hab (its fore cell at z -3, the pad at its middle; the deep observation deck's
# a few cells aft so the whole ship stays in the four chunks round the origin), the engine room behind under its cowl
def _showcase(cockpit):
    L = MODULES[cockpit]['length'] if cockpit in MODULES else 8
    hz = -3 if L <= 13 else -1
    spine = [{'module': cockpit, 'z': hz - L}, {'module': 'hab_core_1x1', 'z': hz}, {'module': 'engine_room', 'z': hz + 7}]
    mounts = [{'module': 'cowl_raked', 'on': 2, 'face': 'top'}]
    mounts += [{'module': 'thrusters_stack3', 'on': 2, 'face': f, 'params': {'x': 4.32, 'y0': -0.33, 'pitch': 1.3, 'r': 0.64, 'z0': 3.0, 'z1': 7.9}} for f in ('port', 'starboard')]
    mounts += [{'module': 'legs_squat', 'on': i, 'face': 'belly', 'params': {'at': [[2.2, a]], 'ground': -1.1}} for i, a in ((0, L * 0.45), (1, 1.0), (2, 3.5))]
    return {'spine': spine, 'mounts': mounts}
SHOWCASES = {'showcase_' + k: _showcase(k) for k in MODULES}
