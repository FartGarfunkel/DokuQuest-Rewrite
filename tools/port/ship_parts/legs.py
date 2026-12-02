"""tools/port/ship_parts/legs.py — the landing gear family's modules (src/assets/ship_parts/legs.cpp builds them).
Loaded by tools/port/ship_modules.py. z from the host's fore cell; each [x, z] mirrored to both sides."""
MODULES = {
    'legs_squat': {   # short struts on wide pads; drawn up under the belly in flight
        'kind': 'legs', 'name': 'Squat Landing Legs',
        'params': {'at': [[3.1, 3.7]], 'ground': -1.95},
        'variants': [{}],
        'stats': {},
    },
}
