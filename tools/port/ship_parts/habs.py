"""tools/port/ship_parts/habs.py — the hab family's modules (src/assets/ship_parts/habs.cpp builds them).
Loaded by tools/port/ship_modules.py, which gives it OUTLINES. z from the module's fore cell."""
MODULES = {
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
