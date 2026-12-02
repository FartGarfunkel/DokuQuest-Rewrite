"""tools/port/ship_parts/habs_wide.py — the wide rooms: the 2x2 room core and the landing bay (src/assets/ship_parts/habs.cpp
hab_core builds them, as the other room cores). Loaded by tools/port/ship_modules.py, which gives it OUTLINES. z from the
module's fore cell.

  hab_2x2   the reference's 2x2 room: four room cells side by side and fore and aft with the walls between them gone, its
            frame across the ceiling's middle both ways; outside two room cores' width (the same section, its flanks 6.04 m
            out), 12 m long. Its ends close down to a room cell's section (a doorway the next room's size, through end walls
            0.4 m thick), so a cockpit, a walkway or the engine room joins it fore and aft.
  bay_b     the reference's heavy landing bay: a tall casing 9.54 m across and 6 m high, rounded at its ends in plan, 20 m
            long, round a room 6.6 m wide and 3.1 m high whose floor is a metre over the casing's foot (its rooms join it at
            their own deck: the casing hangs a metre under them and stands two over); the long ramp let down from a doorway in
            its port side; its ends close down to a room cell's section as the 2x2's.
Measured from the study's slices of the reference's parts (numbers only: tools in the study scratch)."""
import importlib.util, json, pathlib
_spec = importlib.util.spec_from_file_location('ship_measure', pathlib.Path(__file__).resolve().parent.parent / 'ship_measure.py')
SM = importlib.util.module_from_spec(_spec); _spec.loader.exec_module(SM)

M = SM.METRE
NECK = 0.4   # the end walls' thickness (metres): the room narrows to a room cell's section there
HAB_DOOR_T = 0.45

def _wide(sec, dx):   # a section widened by dx each side
    return [[round(x + dx, 3), y] for x, y in sec]

def _outline(out, floor):   # its outline in blocks: [keel half width, flank x, foot, top, roof edge x, roof], and the keel
    return ([round(out[0][0] * M, 3), round(out[1][0] * M, 3), round((out[1][1] - floor) * M, 3), round((out[3][1] - floor) * M, 3),
             round(out[4][0] * M, 3), round((out[4][1] - floor) * M, 3)], round((out[0][1] - floor) * M, 3))

def _necked(zs, out_at, inner, neck_in, length_m, gaps, door=None):
    """stations at zs (metres from the back) with the outer section out_at(z), the room's `inner`, narrowing to neck_in over
    the first and last NECK metres (the end walls); door: [z0, z1] on the port side, the room's wall left open there"""
    zs = sorted(set([0.0, NECK, NECK + 0.05, length_m - NECK - 0.05, length_m - NECK, length_m] + list(zs)))
    out = []
    for z in zs:
        end = z <= NECK + 1e-6 or z >= length_m - NECK - 1e-6
        st = {'z': round(z, 4), 'out': out_at(z), 'in': neck_in if end else inner, 'glass': [], 'gaps': gaps}
        if door and abs(z - door[0]) < 1e-6: st['igaps'] = [[-1, 1, 2, 3, 4]]
        out.append(st)
    return out

# ---------------------------------------------------------------- the 2x2 room core
W2 = 3.02   # (a room cell's width: the second cell's flank is this much further out)
OUT_2X2 = _wide(SM.ROOM_OUT, W2)
IN_2X2 = _wide(SM.ROOM_IN, W2)
def _sil_2x2():   # two 1x2 cores side by side: the same side view, the top and front views a cell wider
    s = SM.SIL_1X2
    return {'dz': s['dz'], 'dy': s['dy'], 'side': s['side'], 'top': [[z, round(x + W2, 2)] for z, x in s['top']],
            'front': [[y, round(x + W2, 2)] for y, x in s['front']]}

def _hab_2x2():
    L = 14   # (12 m: two cells, 7 blocks each)
    cuts = []
    for k in 'abcd':
        st = _necked([6.0], lambda z: OUT_2X2, _wide(SM.ROOM_STYLES[k], W2), SM.ROOM_IN, 12.0, SM.FLANKS)
        cuts.append({'id': 'style_' + k, 'shape': SM.shape(st, SM.ROOM_FLOOR, L, open=[True, True])})
    outline, keel = _outline(OUT_2X2, SM.ROOM_FLOOR)
    return {
        'kind': 'hab', 'name': 'Wide Room', 'length': L, 'halfWidth': 7, 'roof': 3, 'build': 'hab_core',
        'snaps': {'fore': ['cockpit', 'hab', 'corridor'], 'aft': ['engine', 'hab', 'cargo', 'corridor'], 'port': ['wing', 'thrusters'],
                  'starboard': ['wing', 'thrusters'], 'top': ['scanner', 'shield', 'turret', 'hab'], 'belly': ['legs', 'turret', 'lift']},
        'params': {'outline': outline, 'keel': keel, 'silhouette': _sil_2x2(), 'silTol': 0.3, 'flankSeed': 41,
                   'shape': SM.shape(_necked([6.0], lambda z: OUT_2X2, IN_2X2, SM.ROOM_IN, 12.0, SM.FLANKS), SM.ROOM_FLOOR, L, open=[True, True]),
                   # (the four cells' frames: rings at the ends and the middle, grooves every 1.5 m; the two cores' rails)
                   'frames': [0.0, 6.0, 12.0], 'grooves': [1.5, 3.0, 4.5, 7.5, 9.0, 10.5], 'hatches': [3.0, 9.0],
                   'rails': [round(1.95 + W2, 3), 0.22, -0.2], 'centreBeams': True},
        'variants': [dict(c, flankSeed=41 + 10 * i) for i, c in enumerate(cuts)],
        'stats': {'cargo': 16, 'crew': 4},
        # its cells from its shape; lamps over each of its four cells
        'interior': {'ops': [{'op': 'shape'}, {'op': 'cells', 'block': 'sk_lamp_cell', 'at': [[x, 3, z] for x in (-3, 3) for z in (3, 10)]}]},
    }

# ---------------------------------------------------------------- the landing bay
BAY_FLOOR = 1.0   # (its room's floor over the casing's foot)
BAY_LEN = 20.0
_MEAS = json.loads((pathlib.Path(__file__).resolve().parent / 'measured' / 'habs_wide.json').read_text())['bay_b']
def _bay_end(e):   # the casing at e metres from an end: [half width, foot, top] (its plan rounded over the last 2.5 m)
    P = _MEAS['plan']
    if e >= P[-1][0]: return [4.77, 0.0, 6.0]
    for a, b in zip(P, P[1:]):
        if a[0] <= e <= b[0]:
            t = (e - a[0]) / (b[0] - a[0]); return [a[k] + (b[k] - a[k]) * t for k in (1, 2, 3)]
    return P[0][1:]
def _bay_w(z): return _bay_end(min(z, BAY_LEN - z))[0]
def _bay_out(z):
    w, lo, hi = _bay_end(min(z, BAY_LEN - z)); s = w / 4.77; c = 0.35 * s
    if 8.5 <= z <= 11.5: lo, hi = -0.1, 6.1   # (the plates over its middle, keel and roof)
    return [[round(w - 0.32 * s, 3), round(lo, 3)], [round(w, 3), round(lo + c, 3)], [round(w, 3), 3.0], [round(w, 3), round(hi - c, 3)], [round(w - 0.32 * s, 3), round(hi, 3)]]
BAY_IN = [[3.0, BAY_FLOOR], [3.3, BAY_FLOOR + 0.3], [3.3, 2.5], [3.3, 3.8], [3.0, 4.1]]
BAY_NECK = [[x, round(y - SM.ROOM_FLOOR + BAY_FLOOR, 3)] for x, y in SM.ROOM_IN]   # (a room cell's section at its floor)
BAY_GAPS = []   # (its flanks and shoulders its own loft's plates, following its rounded ends: no kit columns)
def _bay_b():
    L = 23   # (20 m)
    door = [9.0, 14.0]   # the aperture in its port side, blocks from its fore cell (its middle)
    dz0, dz1 = (L - (door[1] + HAB_DOOR_T)) / M, (L - (door[0] - HAB_DOOR_T)) / M
    zs = [round(dz0, 4), round(dz1, 4), 6.0, 8.5, 11.5, 14.0] + [e for p in _MEAS['plan'] for e in (p[0], BAY_LEN - p[0])] + [8.45, 11.55]
    st = _necked(zs, _bay_out, BAY_IN, BAY_NECK, BAY_LEN, BAY_GAPS, door=[round(dz0, 4), round(dz1, 4)])
    outline, keel = _outline(_bay_out(10.0), BAY_FLOOR)
    xin = int(BAY_IN[2][0] * M + 0.5)   # (the first cell past the room's wall)
    return {
        'kind': 'hab', 'name': 'Landing Bay', 'length': L, 'halfWidth': 6, 'roof': 5, 'build': 'hab_core',
        'snaps': {'fore': ['cockpit', 'hab', 'corridor'], 'aft': ['engine', 'hab', 'cargo', 'corridor'], 'port': ['thrusters'],
                  'starboard': ['wing', 'thrusters'], 'top': ['scanner', 'shield', 'turret'], 'belly': ['legs', 'turret', 'lift']},
        'params': {'outline': outline, 'keel': keel, 'silhouette': _MEAS['silhouette'], 'silTol': 0.3, 'flankSeed': 53, 'kitFlanks': False, 'frameProud': 0.08,
                   'shape': SM.shape(st, BAY_FLOOR, L, open=[True, True]),
                   'frames': [0.0, 2.5, 10.0, 17.5, 20.0], 'grooves': [5.0, 7.5, 12.5, 15.0], 'hatches': [5.0, 15.0],
                   'rails': [3.2, 0.3, -0.12],
                   'door': [-1, door[0], door[1], 2.85], 'doorThick': HAB_DOOR_T, 'doorFoot': 0.13, 'doorProud': 0.09, 'rampLen': 5.2},
        'variants': [{'id': 'ramped'}, {'id': 'plated', 'flankSeed': 63}],
        'stats': {'cargo': 12, 'crew': 2},
        # its cells from its shape; the doorway's air through the casing's thickness, its curtains at the casing's face, the
        # deck under them; lamps down its room
        'interior': {'ops': [{'op': 'shape'},
                             {'op': 'cells', 'kind': 'air', 'at': [[-x, y, z] for x in range(xin, 6) for y in (0, 1, 2) for z in range(int(door[0]), int(door[1]))
                                                                  if not (y == 2 and z in (int(door[0]), int(door[1]) - 1))]},
                             {'op': 'door', 'side': -1, 'z0': int(door[0]), 'z1': int(door[1]) - 1, 'h': 3, 'cut': 1},
                             {'op': 'cells', 'block': 'sk_hull_cell', 'at': [[-x, -1, z] for x in range(xin, 7) for z in range(int(door[0]), int(door[1]))]},
                             # (the tunnel through the casing sealed round: its ends, its roof, its cut top corners)
                             {'op': 'cells', 'block': 'sk_hull_cell', 'at': [[-x, y, z] for x in range(xin, 6) for y in (0, 1, 2, 3) for z in (int(door[0]) - 1, int(door[1]))]
                                                                         + [[-x, 3, z] for x in range(xin, 6) for z in range(int(door[0]), int(door[1]))]
                                                                         + [[-x, 2, z] for x in range(xin, 6) for z in (int(door[0]), int(door[1]) - 1)]},
                             {'op': 'cells', 'block': 'sk_lamp_cell', 'at': [[0, 3, z] for z in (4, 11, 18)]}]},
    }

MODULES = {'hab_2x2': _hab_2x2(), 'bay_b': _bay_b()}

# what fits on them: the outside parts the room cores take (tools/port/ship_parts/mounts_measured.py, p3_measured.py)
FITS = {'hab_2x2': {'port': ['wing', 'booster', 'fin_thruster', 'airlock'], 'starboard': ['wing', 'booster', 'fin_thruster', 'airlock'],
                    'top': ['fin_thruster', 'connector', 'decoration', 'generator', 'turret', 'shield', 'tractor'], 'belly': ['fin_thruster']},
        'bay_b': {'starboard': ['wing', 'booster', 'fin_thruster'], 'top': ['fin_thruster', 'connector', 'decoration', 'generator', 'turret', 'shield', 'tractor'],
                  'belly': ['fin_thruster']}}

# on the test pad (the rule shipAssembly picks one: tools/playtests/ship_wide_rooms.json): the scout's nose and engines with
# the wide room, and with the landing bay
_G = -1.1
SHOWCASES = {
    'showcase_wide_room': {'spine': [{'module': 'cockpit_d', 'z': -19}, {'module': 'hab_core_1x1', 'z': -11}, {'module': 'hab_2x2', 'z': -4}, {'module': 'engine_room', 'z': 10}],
                           'mounts': [{'module': 'cowl_raked', 'on': 3, 'face': 'top'}]
                                     + [{'module': 'legs_squat', 'on': i, 'face': 'belly', 'params': {'at': [[x, a]], 'ground': _G}} for i, x, a in ((0, 1.45, 3.5), (2, 4.0, 7.0), (3, 2.2, 3.5))]},
    'showcase_landing_bay': {'spine': [{'module': 'cockpit_d', 'z': -19}, {'module': 'bay_b', 'z': -11}, {'module': 'engine_room', 'z': 12}],
                             'mounts': [{'module': 'cowl_raked', 'on': 2, 'face': 'top'}]
                                       + [{'module': 'legs_squat', 'on': i, 'face': 'belly', 'params': {'at': [[x, a]], 'ground': -2.3 if i == 1 else _G}} for i, x, a in ((0, 1.45, 3.5), (1, 3.5, 5.0), (2, 2.2, 3.5))]},
}
