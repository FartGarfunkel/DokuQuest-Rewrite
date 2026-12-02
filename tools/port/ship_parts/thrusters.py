"""tools/port/ship_parts/thrusters.py — the thruster family's modules (src/assets/ship_parts/thrusters.cpp builds them).
Loaded by tools/port/ship_modules.py. z from the host's fore cell; x mirrored to the mount's side."""
MODULES = {
    'thrusters_stack3': {   # the owner's example's engines: three glowing drums stacked up the side
        'kind': 'thrusters', 'name': 'Triple Thruster Stack',
        'params': {'x': 5.2, 'y0': -0.1, 'pitch': 1.5, 'r': 0.74, 'z0': 2.5, 'z1': 6.9, 'n': 3, 'plume': 3.8},
        'variants': [{'id': 'stock'}, {'id': 'slim', 'r': 0.72, 'z0': 2.7}, {'id': 'long', 'pitch': 1.48, 'z1': 7.1}],
        'stats': {'speed': 0.5},
    },
}
