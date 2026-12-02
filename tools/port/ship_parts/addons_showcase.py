"""tools/port/ship_parts/addons_showcase.py — the add-on families fitted to the scout, to see them on the test pad (the rule
shipAssembly picks one): showcase_addons (one or more of each family where a ship would carry it) and a bench a family
(bench_scanners, bench_shields, ...: its modules and their cuts along the hab's roof, on its stepped spine either side of the
middle line, and down its starboard flank). The spine is the scout's (the hab's mast left off on the benches so the roof is
clear), with its wings, drums and legs. Loaded by tools/port/ship_modules.py; no modules of its own. A mount's measures
from its host's fore cell; a roof mount stands on what the roof carries under its foot (the spine's segments, the cowl), so
only its [x, z] is given: on the hab, x -2.2 the port strip and 2.2 the starboard one, the segments over z 0.2..2.0,
2.1..4.0, 4.1..5.9, 6.0..7.9; its starboard flank [z, y] with the window strip at z 2..5, y 2..3."""
SCOUT_MOUNTS = [{'module': 'wing_swept', 'on': 2, 'face': 'port'}, {'module': 'wing_swept', 'on': 2, 'face': 'starboard'},
                {'module': 'thrusters_stack3', 'on': 2, 'face': 'port'}, {'module': 'thrusters_stack3', 'on': 2, 'face': 'starboard'},
                {'module': 'legs_squat', 'on': 0, 'face': 'belly', 'params': {'at': [[1.5, 3.2]], 'keel': -1.1}}, {'module': 'legs_squat', 'on': 1, 'face': 'belly', 'params': {'at': [[3.1, 7.6]]}},
                {'module': 'legs_squat', 'on': 2, 'face': 'belly', 'params': {'at': [[2.6, 3.8]]}}]

def spine(mast=True):
    hab = {'module': 'hab_portal', 'z': -3, 'variant': 0}
    if not mast: hab['params'] = {'mast': []}
    return [{'module': 'cockpit_glazed', 'z': -10, 'variant': 0}, hab, {'module': 'engine_cowled', 'z': 6, 'variant': 0}]

def m(module, on, face, at, variant=0, **params):
    return {'module': module, 'on': on, 'face': face, 'variant': variant, 'params': dict(params, at=at)}

def roof(module, x, z, variant=0, **params): return m(module, 1, 'top', [x, z], variant, **params)
def flank(module, z, y, variant=0, **params): return m(module, 1, 'starboard', [z, y], variant, **params)
def bench(mounts): return {'spine': spine(False), 'mounts': SCOUT_MOUNTS + mounts}

P, S = -2.2, 2.2     # (the hab roof's two strips)
Z3 = [1.1, 4.1, 6.9]   # (three slots along them, each on a segment)

SHOWCASES = {
    'showcase_addons': {   # the scout carrying the add-ons where a ship would
        'spine': spine(),
        'mounts': SCOUT_MOUNTS + [
            m('scanner_dish', 0, 'top', [2.6, 2.9]),
            m('light_nav', 0, 'port', [3.0, -0.45]), m('light_nav', 0, 'starboard', [3.0, -0.45]),
            m('light_flood', 0, 'belly', [0.0, 2.7]),
            roof('turret_twin', 0.0, 3.0),
            roof('hopper_trough', P, 6.3, variant=1),
            roof('shield_pylon', S, 1.1),
            roof('generator_cells', S, 4.4),
            flank('cargo_pod_box', 6.6, 0.5), m('cargo_pod_tank', 1, 'port', [7.6, 0.5], variant=1),
            flank('light_strip', 2.2, -0.25),
            flank('deco_pipes', 4.6, 3.35, len=2.3),
            m('deco_antennae', 2, 'top', [-2.4, 3.2]),
            m('deco_vents', 2, 'top', [2.4, 3.6]),
        ],
    },
    'bench_scanners': bench([roof('scanner_dish', P, Z3[0]), roof('scanner_array', P, Z3[1]), roof('scanner_radome', P, Z3[2]),
                             roof('scanner_dish', S, Z3[0], 1), roof('scanner_array', S, Z3[1], 1), roof('scanner_radome', S, Z3[2], 1),
                             m('scanner_dish', 0, 'top', [2.6, 2.9], variant=2), m('scanner_array', 0, 'top', [-2.6, 2.9], variant=2)]),
    'bench_shields': bench([roof('shield_pylon', P, Z3[0]), roof('shield_dome', P, Z3[1]), roof('shield_ring', P, Z3[2]),
                            roof('shield_pylon', S, Z3[0], 1), roof('shield_dome', S, Z3[1], 1), roof('shield_ring', S, Z3[2], 1)]),
    'bench_turrets': bench([roof('turret_twin', P, 1.1), roof('turret_cannon', P, 5.0), roof('turret_rotary', S, 1.1), roof('turret_twin', S, 5.0, 1)]),
    'bench_generators': bench([roof('generator_reactor', P, Z3[0]), roof('generator_coils', P, Z3[1]), roof('generator_cells', P, Z3[2]),
                               roof('generator_reactor', S, Z3[0], 1), roof('generator_coils', S, Z3[1], 1), roof('generator_cells', S, Z3[2], 1)]),
    'bench_hoppers': bench([roof('hopper_trough', P, 1.6, 1), roof('hopper_trough', P, 5.6),
                            roof('hopper_funnel', S, Z3[0]), roof('hopper_funnel', S, Z3[1], 1), roof('hopper_funnel', S, Z3[2], 2)]),
    'bench_cargo': bench([flank('cargo_pod_box', 2.0, 0.45), flank('cargo_pod_tank', 6.6, 0.45),
                          roof('cargo_rack', P, 2.0), roof('cargo_pod_box', P, 6.0, 1), roof('cargo_pod_tank', S, 2.0, 1), roof('cargo_rack', S, 6.0, 1)]),
    'bench_lights': bench([roof('light_nav', P, Z3[0]), roof('light_nav', P, Z3[1], 1), roof('light_nav', P, Z3[2], 2),
                           roof('light_flood', S, Z3[0]), roof('light_flood', S, Z3[1], 2, look=[0.4, 0.9, 1.0]), roof('light_strip', S, Z3[2]),
                           flank('light_nav', 1.0, 0.6), flank('light_nav', 2.2, 0.6, 1), flank('light_flood', 4.2, 0.6, 1),
                           flank('light_strip', 7.0, 0.6, 1), m('light_flood', 0, 'belly', [0.0, 2.7])]),
    'bench_decoration': bench([roof('deco_antennae', P, Z3[0]), roof('deco_vents', P, Z3[1]), roof('deco_greebles', P, Z3[2]),
                               roof('deco_greebles', S, Z3[0], 1), roof('deco_antennae', S, Z3[1], 1), roof('deco_vents', S, Z3[2], 1),
                               flank('deco_pipes', 4.4, 3.35), flank('deco_greebles', 6.6, 0.6, 2)]),
}
