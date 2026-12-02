"""tools/port/ship_parts/habs.py — the hab family's modules (src/assets/ship_parts/habs.cpp builds them).
Loaded by tools/port/ship_modules.py, which gives it OUTLINES. z from the module's fore cell."""
MODULES = {
    'hab_portal': {   # the owner's example's body: the big octagonal doorway and its ramp, a window strip, stepped roof
        'kind': 'hab', 'name': 'Portal Hab', 'length': 9, 'halfWidth': 4, 'roof': 3,
        'snaps': {'fore': ['cockpit', 'hab', 'corridor'], 'aft': ['engine', 'hab', 'cargo', 'corridor'], 'port': ['wing', 'thrusters'],
                  'starboard': ['wing', 'thrusters'], 'top': ['scanner', 'shield', 'turret'], 'belly': ['legs', 'turret', 'lift']},
        'params': {'outline': OUTLINES['body'], 'door': [-1, 1, 5, 3], 'doorThick': 1.0, 'windows': [[1, 2, 5, 2, 3]],
                   'roofSteps': [0.25, 0.45, 0.65], 'roofEnd': 8.0, 'flankSeed': 7, 'mast': [2.6, 6.4]},
        'variants': [{}, {'roofSteps': [0.35, 0.35, 0.6], 'flankSeed': 17}, {'roofSteps': [0.2, 0.55, 0.45], 'flankSeed': 27, 'mast': [-2.6, 5.4]}],
        'stats': {'cargo': 9, 'crew': 2},
    },
}
