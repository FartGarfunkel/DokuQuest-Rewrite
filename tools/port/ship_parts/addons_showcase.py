"""tools/port/ship_parts/addons_showcase.py — the add-on families fitted to the scout, to see them on the test pad (the rule
shipAssembly picks one): showcase_addons (one or more of each family where a ship would carry it) and a bench a family
(bench_scanners, bench_shields, ...: its modules and their cuts along the hab's roof, either side of its stepped segments,
and down its starboard flank). The spine is the scout's (the hab's mast left off on the benches so the roof is clear), with
its wings, drums and legs. Loaded by tools/port/ship_modules.py; no modules of its own. A mount's measures from its host's
fore cell: on the hab's roof x -2.6 is the port strip, 2.6 the starboard one, the segments' tops (x 0) at y 4.85, 5.05 and
5.25 over z 0..2.7, 2.8..5.3, 5.4..7.9; its starboard flank [z, y] with the windows at z 2..5, y 2..3."""
SCOUT_MOUNTS = [{'module': 'wing_swept', 'on': 2, 'face': 'port'}, {'module': 'wing_swept', 'on': 2, 'face': 'starboard'},
                {'module': 'thrusters_stack3', 'on': 2, 'face': 'port'}, {'module': 'thrusters_stack3', 'on': 2, 'face': 'starboard'},
                {'module': 'legs_squat', 'on': 0, 'face': 'belly'}, {'module': 'legs_squat', 'on': 1, 'face': 'belly', 'params': {'at': [[3.1, 7.6]]}},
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

SHOWCASES = {
    'showcase_addons': {   # the scout carrying the add-ons where a ship would
        'spine': spine(),
        'mounts': SCOUT_MOUNTS + [
            m('scanner_dish', 0, 'top', [2.8, 3.4]),
            m('light_nav', 0, 'port', [2.6, 0.3]), m('light_nav', 0, 'starboard', [2.6, 0.3]),
            m('light_flood', 0, 'belly', [0.0, 2.7]),
            m('turret_twin', 1, 'top', [0.0, 4.0, 5.05]),
            roof('hopper_trough', -2.6, 2.0, variant=1),
            roof('shield_pylon', 2.6, 1.3),
            roof('generator_cells', 2.6, 4.3),
            flank('cargo_pod_box', 6.6, 0.5), m('cargo_pod_tank', 1, 'port', [7.6, 0.5], variant=1),
            flank('light_strip', 2.2, -0.25),
            flank('deco_pipes', 4.6, 3.25, len=2.3),
            m('deco_antennae', 2, 'top', [-2.4, 3.2, 6.22]),
            m('deco_vents', 2, 'top', [2.4, 3.6, 6.38]),
        ],
    },
    'bench_scanners': bench([roof('scanner_dish', -2.6, 1.3), roof('scanner_array', -2.6, 4.2), roof('scanner_radome', -2.6, 7.0),
                             roof('scanner_dish', 2.6, 1.3, 1), roof('scanner_array', 2.6, 4.2, 1), roof('scanner_radome', 2.6, 7.0, 1),
                             m('scanner_dish', 0, 'top', [2.8, 3.4], variant=2), m('scanner_array', 0, 'top', [-2.8, 3.4], variant=2)]),
    'bench_shields': bench([roof('shield_pylon', -2.6, 1.3), roof('shield_dome', -2.6, 4.2), roof('shield_ring', -2.6, 7.0),
                            roof('shield_pylon', 2.6, 1.3, 1), roof('shield_dome', 2.6, 4.2, 1), roof('shield_ring', 2.6, 7.0, 1)]),
    'bench_turrets': bench([roof('turret_twin', -2.6, 1.2), roof('turret_cannon', -2.6, 5.2), roof('turret_rotary', 2.6, 1.2),
                            roof('turret_twin', 2.6, 5.2, 1), m('turret_cannon', 1, 'top', [0.0, 4.0, 5.05], variant=1)]),
    'bench_generators': bench([roof('generator_reactor', -2.65, 1.4), roof('generator_coils', -2.6, 4.3), roof('generator_cells', -2.6, 6.9),
                               roof('generator_reactor', 2.65, 1.4, 1), roof('generator_coils', 2.6, 4.3, 1), roof('generator_cells', 2.6, 6.9, 1)]),
    'bench_hoppers': bench([roof('hopper_trough', -2.6, 1.6, 1), roof('hopper_trough', -2.6, 5.4),
                            roof('hopper_funnel', 2.6, 1.3), roof('hopper_funnel', 2.6, 4.2, 1), roof('hopper_funnel', 2.6, 7.0, 2)]),
    'bench_cargo': bench([flank('cargo_pod_box', 2.0, 0.45), flank('cargo_pod_tank', 6.6, 0.45),
                          roof('cargo_rack', -2.6, 2.0), roof('cargo_pod_box', -2.6, 6.0, 1), roof('cargo_pod_tank', 2.6, 2.0, 1), roof('cargo_rack', 2.6, 6.0, 1)]),
    'bench_lights': bench([roof('light_nav', -2.6, 1.3), roof('light_nav', -2.6, 4.2, 1), roof('light_nav', -2.6, 7.0, 2),
                           roof('light_flood', 2.6, 1.3), roof('light_flood', 2.6, 4.2, 2, look=[0.4, 0.9, 1.0]), roof('light_strip', 2.6, 7.0),
                           flank('light_nav', 1.0, 0.6), flank('light_nav', 2.2, 0.6, 1), flank('light_flood', 4.2, 0.6, 1),
                           flank('light_strip', 7.0, 0.6, 1), m('light_flood', 0, 'belly', [0.0, 2.7])]),
    'bench_decoration': bench([roof('deco_antennae', -2.6, 1.3), roof('deco_vents', -2.6, 4.2), roof('deco_greebles', -2.6, 7.0),
                               roof('deco_greebles', 2.6, 1.3, 1), roof('deco_antennae', 2.6, 4.2, 1), roof('deco_vents', 2.6, 7.0, 1),
                               flank('deco_pipes', 4.4, 3.25), flank('deco_greebles', 6.6, 0.6, 2)]),
}
