"""tools/port/ship_parts/habs.py — the hab family's modules (src/assets/ship_parts/habs.cpp builds them).
Loaded by tools/port/ship_modules.py, which gives it OUTLINES. z from the module's fore cell."""
import importlib.util, pathlib
_spec = importlib.util.spec_from_file_location('ship_measure', pathlib.Path(__file__).resolve().parent.parent / 'ship_measure.py')
SM = importlib.util.module_from_spec(_spec); _spec.loader.exec_module(SM)   # (the measured modules' helpers)

M = SM.METRE
def hull_z(fore, length, zm):   # a point zm metres from a module's back (its flange at fore + length, its nose toward the bow)
    return fore + length - zm * M

# the 1x2 core with the big doorway: its outside the reference's ring (frames at 0, 6 and 12 m, V grooves every 1.5 m, hatch
# plates on the roof at 3 and 9 m, rails under the keel); the doorway in its port flank near its back (the owner's shots: the
# portal just before the engines), its frame 0.45 blocks wide round an aperture 4 blocks long (z 9..13 from its fore cell)
# and 2.85 high (its top corners cut), the frame's top riding up over the roof's chamfer
HAB_LEN = 14   # (12 m: two 6 m cells, 7 blocks each)
HAB_DOOR = [9.0, 13.0]   # the aperture, blocks from its fore cell
HAB_DOOR_T = 0.45
_dz0, _dz1 = (HAB_LEN - (HAB_DOOR[1] + HAB_DOOR_T)) / M, (HAB_LEN - (HAB_DOOR[0] - HAB_DOOR_T)) / M   # (the doorway's span, metres from the back)
HAB_STATIONS = SM.room_stations([0.0, round(_dz0, 4), round(_dz1, 4), 6.0, 12.0], door=[round(_dz0, 4), round(_dz1, 4)])

def ring_params(length, sil, seed):
    """a room core's params: its outline at its ends (blocks: [keel half width, flank x, foot, top, roof edge x, roof]; the
    keel; mounts and rings read them), its shape (open both ends: the next module's bulkhead meets its room), its
    silhouettes, its outside's rhythm (frames, grooves and hatch plates in metres from its back; the rails under its keel
    [x, half width, foot]), the seed of its flanks' columns"""
    o = SM.ROOM_OUT; f = SM.ROOM_FLOOR
    return {'outline': [round(o[0][0] * M, 3), round(o[1][0] * M, 3), round((o[1][1] - f) * M, 3), round((o[3][1] - f) * M, 3),
                        round(o[4][0] * M, 3), round((o[4][1] - f) * M, 3)],
            'keel': round((o[0][1] - f) * M, 3), 'silhouette': sil, 'flankSeed': seed,
            'frames': [0.0, 6.0, 12.0][:2 + (length > 7)], 'grooves': [1.5, 3.0, 4.5, 7.5, 9.0, 10.5] if length > 7 else [1.5, 3.0, 4.5],
            'hatches': [3.0, 9.0] if length > 7 else [3.0], 'rails': [1.95, 0.22, -0.2]}
MODULES = {
    'hab_core': {   # the reference's 1x2 room core measured (the scout's body): its ring outside, the big doorway and its ramp
        'kind': 'hab', 'name': 'Ring Hab', 'length': HAB_LEN, 'halfWidth': 3, 'roof': 3,
        'snaps': {'fore': ['cockpit', 'hab', 'corridor'], 'aft': ['engine', 'hab', 'cargo', 'corridor'], 'port': ['wing', 'thrusters'],
                  'starboard': ['wing', 'thrusters'], 'top': ['scanner', 'shield', 'turret'], 'belly': ['legs', 'turret', 'lift']},
        # params: the room core's (above); the doorway [side, z0, z1, aperture height] (blocks from its fore cell), its frame's
        # width, its foot's and how proud it stands; the ramp's length
        'params': dict(ring_params(HAB_LEN, SM.SIL_1X2, 7), shape=SM.shape(HAB_STATIONS, SM.ROOM_FLOOR, HAB_LEN, open=[True, True]),
                       door=[-1, HAB_DOOR[0], HAB_DOOR[1], 2.85], doorThick=HAB_DOOR_T, doorFoot=0.13, doorProud=0.09, rampLen=2.8),
        'variants': [{'id': 'ringed'}, {'id': 'plated', 'flankSeed': 17}, {'id': 'vented', 'flankSeed': 27}],
        'stats': {'cargo': 9, 'crew': 2},
        # its cells (gen/ship_shell.h): from its shape, the room's air, the deck under it, the light-tight cells round it; the
        # doorway's air curtains in its port wall (rows 9..12, three high, the top corners cut) with the deck under them
        'interior': {'ops': [{'op': 'shape'},
                             {'op': 'door', 'side': -1, 'z0': int(HAB_DOOR[0]), 'z1': int(HAB_DOOR[1]) - 1, 'h': 3, 'cut': 1},
                             {'op': 'cells', 'block': 'sk_hull_cell', 'at': [[-3, -1, z] for z in range(int(HAB_DOOR[0]), int(HAB_DOOR[1]))]}]},
    },
    'hab_portal': {   # the owner's example's body: the big octagonal doorway and its ramp, a window strip, stepped roof
        'kind': 'hab', 'name': 'Portal Hab', 'length': 9, 'halfWidth': 4, 'roof': 3,
        'snaps': {'fore': ['cockpit', 'hab', 'corridor'], 'aft': ['engine', 'hab', 'cargo', 'corridor'], 'port': ['wing', 'thrusters'],
                  'starboard': ['wing', 'thrusters'], 'top': ['scanner', 'shield', 'turret'], 'belly': ['legs', 'turret', 'lift']},
        'params': {'outline': OUTLINES['body'], 'door': [-1, 1, 5, 3], 'doorThick': 1.0, 'windows': [[1, 2, 5, 2, 3]],
                   'roofSteps': [0.45, 0.75, 0.55, 0.9], 'roofW': 6.4, 'roofEnd': 8.0, 'flankSeed': 7, 'mast': [3.7, 6.4]},
        'variants': [{'id': 'stepped'}, {'id': 'level', 'roofSteps': [0.6, 0.6, 0.85], 'flankSeed': 17},
                     {'id': 'humped', 'roofSteps': [0.4, 0.8, 0.65, 0.5], 'roofW': 5.8, 'flankSeed': 27, 'mast': [-3.7, 5.4]}],
        'stats': {'cargo': 9, 'crew': 2},
        # its cells (gen/ship_shell.h): the main room and the bunk room behind a partition (row 5, a doorway 3 wide and 2
        # high), the big doorway in the port wall (rows 1..4, three high, its top corners cut), a window strip high in
        # the starboard wall (rows 2..4)
        'interior': {
            'shell': [0, 8], 'wall': 'sk_frame_wood', 'roofBlock': 'sk_frame_wood',
            'ops': [{'op': 'wall', 'z': 5, 'block': 'sk_frame_wood', 'open': [1, 2]},
                    {'op': 'door', 'side': -1, 'z0': 1, 'z1': 4, 'h': 3, 'cut': 1},
                    {'op': 'cells', 'block': 'sk_frame_glass', 'at': [[4, 2, z] for z in (2, 3, 4)]}],
        },
    },
}
