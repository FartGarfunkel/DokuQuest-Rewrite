"""tools/port/ship_parts/lifts.py — the lift family's modules (src/assets/ship_parts/lifts.cpp builds them).
Loaded by tools/port/ship_modules.py. at: the platform's middle [x, z] from the host's fore cell. A real way in needs a floor
hatch in the cells over it (the interior's part)."""
MODULES = {
    'lift_platform': {   # a railed platform flush in a framed belly well, lowering on telescoping rams when landed
        'kind': 'lift', 'name': 'Belly Lift',
        'params': {'at': [0.0, 6.5], 'size': 2.4},
        'variants': [{}, {'size': 2.0}],
        'stats': {'cargo': 1},
    },
}
