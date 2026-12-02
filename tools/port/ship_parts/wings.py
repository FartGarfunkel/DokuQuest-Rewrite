"""tools/port/ship_parts/wings.py — the wing family's modules (src/assets/ship_parts/wings.cpp builds them).
Loaded by tools/port/ship_modules.py. z from the host's fore cell; x mirrored to the mount's side."""
MODULES = {
    'wing_swept': {   # a chunky swept wing low on the side strip, a tip pod with its fin and nav lights
        'kind': 'wing', 'name': 'Swept Wing',
        'params': {'x': 5.1, 'y': -1.2, 'z0': -2.6, 'z1': 5.0, 'span': 4.0, 'tz0': 2.3, 'tz1': 4.9, 'droop': 0.18, 'thick': 0.64, 'tipThick': 0.3},
        'variants': [{'id': 'swept'}, {'id': 'short', 'span': 3.6, 'tz0': 1.6, 'tz1': 4.6}, {'id': 'drooped', 'span': 4.3, 'tz0': 2.8, 'tz1': 5.0, 'droop': 0.3}],
        'stats': {'agility': 0.5},
    },
}
