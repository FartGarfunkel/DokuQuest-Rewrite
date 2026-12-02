"""tools/port/ship_parts/legs.py — the landing gear family's modules (src/assets/ship_parts/legs.cpp builds them).
Loaded by tools/port/ship_modules.py. z from the host's fore cell; each [x, z] a pair, mirrored to both sides; ground: where
the gear stands the ship (hull space y). Every kind draws up under the belly in flight."""
import json, pathlib
_M = pathlib.Path(__file__).resolve().parent / 'measured' / 'legs.json'
LEGS = json.loads(_M.read_text()) if _M.exists() else {}

MODULES = {
    'legs_squat': {   # short struts on wide pads (the scout's)
        'kind': 'legs', 'name': 'Squat Landing Legs',
        'params': {'at': [[3.1, 3.7]], 'ground': -1.95},
        'variants': [{'id': 'stock'}],
        'stats': {},
    },
    'legs_crawler': {   # a column on splayed hydraulics onto a wide ribbed crawler foot, in a railed mount plate
        'kind': 'legs', 'name': 'Crawler Gear',
        'params': {'at': [[2.9, 3.7]], 'ground': -1.95},
        'variants': [{'id': 'stock'}, {'id': 'forward', 'at': [[3.1, 3.5]]}],
        'stats': {'agility': -0.1},
    },
    'legs_pods': {   # a wedge plate carrying two round ribbed pod feet
        'kind': 'legs', 'name': 'Pod Gear',
        'params': {'at': [[2.6, 3.7]], 'ground': -1.95},
        'variants': [{'id': 'stock'}, {'id': 'narrow', 'at': [[2.9, 3.7]]}],
        'stats': {},
    },
    'legs_wheels': {   # angled struts on round tyred pads with guard bars, folding in under the belly
        'kind': 'legs', 'name': 'Wheel Pad Gear',
        'params': {'at': [[3.2, 3.7]], 'ground': -1.95},
        'variants': [{'id': 'stock'}, {'id': 'wide', 'at': [[3.4, 3.7]]}],
        'stats': {'agility': 0.1},
    },
    # the reference's own gear units measured (src/assets/ship_parts/legs.cpp legs_measured): one centred under the room at
    # each z in "at", scaled to the height the hull stands at (never over its own size)
    'legs_strut': {'kind': 'legs', 'name': 'Strut Gear', 'build': 'legs_measured',
                   'params': {'at': [[0.0, 3.5]], 'ground': -1.95, 'measured': {k: LEGS['a'][k] for k in ('pieces', 'bounds')} if 'a' in LEGS else {}},
                   'variants': [{'id': 'measured'}], 'stats': {}},
    'legs_pad': {'kind': 'legs', 'name': 'Pad Gear', 'build': 'legs_measured',
                 'params': {'at': [[0.0, 3.5]], 'ground': -1.95, 'hover': True, 'measured': {k: LEGS['b'][k] for k in ('pieces', 'bounds')} if 'b' in LEGS else {}},
                 'variants': [{'id': 'measured'}], 'stats': {'agility': 0.05}},
}

# on the test pad (the rule shipAssembly picks one: tools/playtests/ship_mount_shots.json): the measured gear units under the
# scout, its pad gear's hover pads lit
SHOWCASES = {'showcase_gear_measured': {
    'spine': [{'module': 'cockpit_d', 'z': -11}, {'module': 'hab_core_1x1', 'z': -3}, {'module': 'engine_room', 'z': 4}],
    'mounts': [{'module': 'cowl_raked', 'on': 2, 'face': 'top'}, {'module': 'legs_pad', 'on': 0, 'face': 'belly', 'params': {'at': [[0.0, 3.5]], 'ground': -1.6}},
               {'module': 'legs_strut', 'on': 1, 'face': 'belly', 'params': {'at': [[0.0, 3.0]], 'ground': -1.6}},
               {'module': 'legs_pad', 'on': 2, 'face': 'belly', 'params': {'at': [[0.0, 3.5]], 'ground': -1.6}}]}}
