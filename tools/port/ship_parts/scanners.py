"""tools/port/ship_parts/scanners.py — the scanner family's modules (src/assets/ship_parts/scanners.cpp builds them).
Loaded by tools/port/ship_modules.py. A mount's measures from its host's fore cell; "at" is its place on the face
(src/assets/ship_parts/mounts.h). stats: scan (how far the ship sees)."""
MODULES = {
    'scanner_dish': {   # a dish on a yoke atop a short mast, a feed horn glowing at its tip
        'kind': 'scanner', 'name': 'Scanner Dish',
        'params': {'at': [2.7, 3.0], 'mast': 0.8, 'dish': 0.85, 'tilt': 35, 'yaw': 0, 'feed': 0.45},
        'variants': [{'id': 'v0'}, {'id': 'v1', 'dish': 0.72, 'mast': 1.1, 'tilt': 50, 'yaw': 30}, {'id': 'v2', 'dish': 0.95, 'mast': 0.6, 'tilt': 22, 'yaw': -90, 'feed': 0.55}],
        'stats': {'scan': 2},
    },
    'scanner_array': {   # flat sensor panels fanned round a mast, their faces tiled with lit cells, whip antennas
        'kind': 'scanner', 'name': 'Sensor Array',
        'params': {'at': [2.7, 3.0], 'height': 1.3, 'panels': 2, 'spread': 70, 'tilt': 15, 'cells': 3},
        'variants': [{'id': 'v0'}, {'id': 'v1', 'panels': 3, 'spread': 60, 'height': 1.2}, {'id': 'v2', 'panels': 2, 'spread': 180, 'tilt': 25, 'cells': 4, 'height': 1.45}],
        'stats': {'scan': 3},
    },
    'scanner_radome': {   # a faceted sensor dome on a stepped foot, a glowing band round its waist
        'kind': 'scanner', 'name': 'Sensor Dome',
        'params': {'at': [2.7, 3.0], 'radius': 0.55, 'neck': 0.12},
        'variants': [{'id': 'v0'}, {'id': 'v1', 'radius': 0.45, 'neck': 0.55}, {'id': 'v2', 'radius': 0.62, 'neck': 0.05}],
        'stats': {'scan': 1.5},
    },
}
