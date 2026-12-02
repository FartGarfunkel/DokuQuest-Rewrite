"""tools/port/ship_parts/legs.py — the landing gear family's modules (src/assets/ship_parts/legs.cpp builds them).
Loaded by tools/port/ship_modules.py. z from the host's fore cell; each [x, z] a pair, mirrored to both sides; ground: where
the gear stands the ship (hull space y). Every kind draws up under the belly in flight."""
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
}
