"""tools/port/ship_parts/generators.py — the generator family's modules (src/assets/ship_parts/generators.cpp builds
them). Loaded by tools/port/ship_modules.py. "at": its place on the roof or a flank (src/assets/ship_parts/mounts.h).
stats: power."""
MODULES = {
    'generator_reactor': {   # a reactor drum in a barred cage, two tanks piped to it
        'kind': 'generator', 'name': 'Caged Reactor',
        'params': {'at': [2.6, 3.0], 'size': 0.85, 'tanks': 1},
        'variants': [{}, {'size': 0.7}, {'size': 0.95, 'tanks': 0}],
        'stats': {'power': 20},
    },
    'generator_coils': {   # a hot core column, coil drums round it on struts, pylons between
        'kind': 'generator', 'name': 'Coil Generator',
        'params': {'at': [2.6, 3.0], 'height': 1.0, 'coils': 4},
        'variants': [{}, {'coils': 3, 'height': 1.15}, {'coils': 5, 'height': 0.9}],
        'stats': {'power': 15},
    },
    'generator_cells': {   # a battery bank: cells with glowing charge bands on a plated housing
        'kind': 'generator', 'name': 'Battery Bank',
        'params': {'at': [2.6, 3.0], 'cells': 3, 'height': 0.6},
        'variants': [{}, {'cells': 4, 'height': 0.5}, {'cells': 2, 'height': 0.75}],
        'stats': {'power': 8},
    },
}
FITS = {'hab_portal': {'top': ['generator'], 'port': ['generator'], 'starboard': ['generator']},   # where a generator fits on the other families' modules
        'engine_cowled': {'port': ['generator'], 'starboard': ['generator']}}
