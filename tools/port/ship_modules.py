#!/usr/bin/env python3
"""tools/port/ship_modules.py — the ship modules (data/space/ship_modules.json): the units a ship is assembled from, the
way the open-space reference's builder snaps room cells and bolts parts onto their faces (docs/research/
CORVETTE_PARTS_NOTES.md). A module is a span of the ship's cells (its frame ring and rooms) plus the exterior parts that
dress it (src/assets/ship_parts.h), with snap faces that say which kinds may join it there. Spine modules run nose to tail
along z (a cockpit, habs, corridors, cargo holds, an engine section); mounts bolt onto a spine module's face (wings and
thrusters on its sides, legs under it, a scanner or turret on top).

  kinds       each kind: spine or mount (the faces it may sit on)
  modules     each: kind, name, cells (z0..z1 within its spine, its half width, roof height over the deck), snaps (face ->
              the kinds it takes there), params (the exterior parts' measures, src/assets/ship_hull.cpp reads them),
              variants (overrides of params, one picked per world by its seed: still the same module, a different cut),
              stats (what it adds to the ship: cargo, fuel, speed, agility, jump, shield, scan)
  assemblies  each ship design's starting assembly: its spine (modules in order, nose first, each at its fore cell z)
              and its mounts (module, the spine part it's on, the face); the scout is the owner's example ship

Run alone, idempotent: python3 tools/port/ship_modules.py [data]"""
import json, pathlib, sys

KINDS = {
    'cockpit': {'spine': True, 'name': 'Cockpit'},
    'hab': {'spine': True, 'name': 'Hab'},
    'corridor': {'spine': True, 'name': 'Corridor'},
    'cargo': {'spine': True, 'name': 'Cargo Hold'},
    'engine': {'spine': True, 'name': 'Engine Section'},
    'wing': {'mount': ['port', 'starboard'], 'name': 'Wing'},
    'thrusters': {'mount': ['port', 'starboard'], 'name': 'Thruster Stack'},
    'legs': {'mount': ['belly'], 'name': 'Landing Legs'},
    'scanner': {'mount': ['top'], 'name': 'Scanner Mast'},
    'shield': {'mount': ['top'], 'name': 'Shield Housing'},
    'turret': {'mount': ['top', 'belly'], 'name': 'Turret'},
}

# a section's outline across the ship (hull space: x from the middle line, y from the deck): keel half width, flank x,
# the flank's foot and top, the roof's edge x and height (src/assets/ship_parts.h Outline)
COCKPIT_OUTLINE = [4.45, 4.65, -1.0, 3.8, 4.3, 4.15]
BODY_OUTLINE = [4.45, 5.0, -0.6, 3.6, 4.0, 4.6]

# Every z below is the module's own: from its fore cell (a spine module's cells run 0..length-1 from where the assembly puts
# it; a mount's measures from its host's fore cell). x is mirrored to the mount's side.
MODULES = {
    'cockpit_glazed': {
        'kind': 'cockpit', 'name': 'Glazed Cockpit', 'length': 7, 'halfWidth': 4, 'roof': 3,
        'snaps': {'aft': ['hab', 'corridor', 'cargo'], 'belly': ['legs'], 'top': ['scanner']},
        'params': {'outline': COCKPIT_OUTLINE, 'bayZ': 0.5, 'front': 2.0,
                   'panes': [[2, 6, 1, 2], [2, 5, 2, 3]], 'roofPanes': [1.5, 4, 6], 'ribs': 1.0, 'spines': 1.6, 'chinLight': 'amber'},
        'variants': [{}, {'ribs': 2.0, 'spines': 0.0}, {'chinLight': 'azure', 'spines': 2.2}],
        'stats': {'scan': 1},
    },
    'hab_portal': {
        'kind': 'hab', 'name': 'Portal Hab', 'length': 9, 'halfWidth': 4, 'roof': 3,
        'snaps': {'fore': ['cockpit', 'hab', 'corridor'], 'aft': ['engine', 'hab', 'cargo', 'corridor'], 'port': ['wing', 'thrusters'],
                  'starboard': ['wing', 'thrusters'], 'top': ['scanner', 'shield', 'turret'], 'belly': ['legs', 'turret']},
        'params': {'outline': BODY_OUTLINE, 'door': [-1, 1, 5, 3], 'doorThick': 1.0, 'windows': [[1, 2, 5, 2, 3]],
                   'roofSteps': [0.25, 0.45, 0.65], 'roofEnd': 8.0, 'flankSeed': 7, 'mast': [2.6, 6.4]},
        'variants': [{}, {'roofSteps': [0.35, 0.35, 0.6], 'flankSeed': 17}, {'roofSteps': [0.2, 0.55, 0.45], 'flankSeed': 27, 'mast': [-2.6, 5.4]}],
        'stats': {'cargo': 9, 'crew': 2},
    },
    'engine_cowled': {
        'kind': 'engine', 'name': 'Cowled Engine Section', 'length': 6, 'halfWidth': 4, 'roof': 4,   # (its last cell row: the drive's nozzles)
        'snaps': {'fore': ['hab', 'cargo', 'corridor'], 'port': ['thrusters', 'wing'], 'starboard': ['thrusters', 'wing'], 'belly': ['legs'], 'top': ['scanner']},
        'params': {'outline': BODY_OUTLINE, 'flankTop': 4.0, 'wall': 5.0,
                   'cowl': [-1.0, 3.9, 5.05, 7.6, 6.9, 6.3, 4.1], 'vent': [0.1, 2.45, 0.15, 3.05], 'stern': [4.5, 6.15], 'flankSeed': 11},
        'variants': [{}, {'cowl': [-1.0, 3.9, 5.2, 7.3, 6.6, 6.1, 4.1], 'flankSeed': 21},
                     {'cowl': [-1.0, 3.9, 4.95, 7.8, 7.2, 6.4, 4.1], 'vent': [0.2, 2.2, 0.4, 2.8], 'flankSeed': 31}],
        'stats': {'speed': 1.0, 'fuel': 20, 'jump': 1},
    },
    'thrusters_stack3': {
        'kind': 'thrusters', 'name': 'Triple Thruster Stack',
        'params': {'x': 4.85, 'y0': -0.1, 'pitch': 1.5, 'r': 0.74, 'z0': 2.5, 'z1': 6.9, 'n': 3, 'plume': 3.8},
        'variants': [{}, {'r': 0.72, 'z0': 2.7}, {'pitch': 1.48, 'z1': 7.1}],
        'stats': {'speed': 0.5},
    },
    'wing_swept': {
        'kind': 'wing', 'name': 'Swept Wing',
        'params': {'x': 4.75, 'y': -1.2, 'z0': -2.6, 'z1': 5.0, 'span': 4.0, 'tz0': 2.3, 'tz1': 4.9, 'droop': 0.18, 'thick': 0.64, 'tipThick': 0.3},
        'variants': [{}, {'span': 3.6, 'tz0': 1.6, 'tz1': 4.6}, {'span': 4.3, 'tz0': 2.8, 'tz1': 5.0, 'droop': 0.3}],
        'stats': {'agility': 0.5},
    },
    'legs_squat': {
        'kind': 'legs', 'name': 'Squat Landing Legs',
        'params': {'at': [[3.1, 3.7]], 'ground': -1.95},
        'variants': [{}],
        'stats': {},
    },
}

ASSEMBLIES = {
    'scout': {   # the owner's example ship: the glazed cockpit, the portal hab, the cowled engines, swept wings, three drums a side
        'spine': [{'module': 'cockpit_glazed', 'z': -10}, {'module': 'hab_portal', 'z': -3}, {'module': 'engine_cowled', 'z': 6}],
        'mounts': [{'module': 'wing_swept', 'on': 2, 'face': 'port'}, {'module': 'wing_swept', 'on': 2, 'face': 'starboard'},
                   {'module': 'thrusters_stack3', 'on': 2, 'face': 'port'}, {'module': 'thrusters_stack3', 'on': 2, 'face': 'starboard'},
                   {'module': 'legs_squat', 'on': 0, 'face': 'belly'}, {'module': 'legs_squat', 'on': 1, 'face': 'belly', 'params': {'at': [[3.1, 7.6]]}},
                   {'module': 'legs_squat', 'on': 2, 'face': 'belly', 'params': {'at': [[2.6, 3.8]]}}],
    },
}

def main(d):
    d = pathlib.Path(d); (d / 'space').mkdir(exist_ok=True)
    out = {'_doc': 'The ship modules (tools/port/ship_modules.py; sim/ship_modules.h): kinds, modules (cells, snap faces and the kinds they take, '
                   'exterior params, variants picked by the world seed, stats), and each design\'s starting assembly. Hull space: x from the middle '
                   'line (port -x), y from the deck, z along (the bow -z).',
           'faces': ['fore', 'aft', 'port', 'starboard', 'top', 'belly'], 'kinds': KINDS, 'modules': MODULES, 'assemblies': ASSEMBLIES}
    (d / 'space' / 'ship_modules.json').write_text(json.dumps(out, indent=1))
    print('ship_modules: %d kinds, %d modules, %d assemblies' % (len(KINDS), len(MODULES), len(ASSEMBLIES)))

if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'data')
