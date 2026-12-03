#!/usr/bin/env python3
"""tools/port/ship_modules.py — the ship modules (data/space/ship_modules.json): the units a ship is assembled from, the
way the open-space reference's builder snaps room cells and bolts parts onto their faces (docs/research/
CORVETTE_PARTS_NOTES.md). A module is a span of the ship's cells (its frame ring and rooms) plus the exterior parts that
dress it (src/assets/ship_parts/), with snap faces that say which kinds may join it there. Spine modules run nose to tail
along z (a cockpit, habs, corridors, cargo holds, an engine section); mounts bolt onto a spine module's face (wings and
thrusters on its sides, legs under it, a scanner or turret on top).

  kinds       here: each kind, spine or mount (the faces it may sit on)
  modules     one file a family, tools/port/ship_parts/<family>.py (MODULES = {...}; given OUTLINES): each module's kind,
              name, cells (a spine module's length, half width, roof over the deck), snaps (face -> the kinds it takes
              there), build (its builder in src/assets/ship_parts/, default its key), params (its exterior's measures, z from
              its own fore cell: a mount's from its host's), variants (overrides of params, one picked per world by its seed:
              still the same module, a different cut), stats (what it adds: cargo, fuel, speed, agility, jump, shield, scan).
              A family file may also define PICTURES(P) -> {tile name: 32x32 image}, P the hull's paint helpers
              (tools/port/ship_hull_paint.py: the Base pack's hand), for materials its builders register (registerHullMaterial).
              A mount family may say where its kinds fit on other families' modules, FITS = {module: {face: [kinds]}}
              (added to their snaps), and add SHOWCASES = {name: assembly} (its parts fitted to a ship, for the test pad);
              a family may add cuts to another's module, FITS_CUTS = {module: [variants]}.
  assemblies  here: each design's starting assembly: its spine (modules nose first, each at its fore cell's z) and its
              mounts (module, the spine module it's on, the face, its own params over the module's); the scout is the
              owner's example ship

Run alone, idempotent: python3 tools/port/ship_modules.py [data]"""
import importlib.util, json, pathlib, sys

KINDS = {
    'cockpit': {'spine': True, 'name': 'Cockpit'},
    'hab': {'spine': True, 'name': 'Hab', 'branch': ['port', 'starboard', 'top']},   # (a plain room may branch beside a room or on its roof)
    'corridor': {'spine': True, 'name': 'Corridor'},
    'cargo': {'spine': True, 'name': 'Cargo Hold'},
    'engine': {'spine': True, 'name': 'Engine Section'},
    'wing': {'mount': ['port', 'starboard'], 'name': 'Wing'},
    'thrusters': {'mount': ['port', 'starboard'], 'name': 'Thruster Stack'},
    'booster': {'mount': ['port', 'starboard'], 'name': 'Side Booster'},   # (tools/port/ship_parts/mounts_measured.py)
    'fin_thruster': {'mount': ['port', 'starboard', 'top', 'belly'], 'name': 'Fin Thruster'},
    'connector': {'mount': ['top'], 'name': 'Connector'},       # (tools/port/ship_parts/p3_measured.py)
    'tractor': {'mount': ['top'], 'name': 'Tractor Beam'},
    'airlock': {'mount': ['port', 'starboard'], 'name': 'Airlock'},
    'structure': {'mount': ['port', 'starboard', 'top', 'belly', 'aft'], 'name': 'Hull Fairing'},   # (tools/port/ship_parts/hull_styles.py)
    'drive': {'mount': ['aft'], 'name': 'Rear Engine'},   # (on a section's stern: tools/port/ship_parts/drives.py)
    'legs': {'mount': ['belly'], 'name': 'Landing Legs'},
    'lift': {'mount': ['belly'], 'name': 'Lift'},
    'scanner': {'mount': ['top'], 'name': 'Scanner Mast'},
    'cowl': {'mount': ['top'], 'name': 'Cowl'},   # (a structural piece over a section: the raked wedge over the engines)
    'shield': {'mount': ['top'], 'name': 'Shield Housing'},
    'turret': {'mount': ['top', 'belly'], 'name': 'Turret'},
    'generator': {'mount': ['top', 'port', 'starboard'], 'name': 'Generator'},
    'hopper': {'mount': ['top', 'port', 'starboard'], 'name': 'Hopper'},
    'cargo_pod': {'mount': ['port', 'starboard', 'top'], 'name': 'Cargo Pod'},
    'light': {'mount': ['top', 'belly', 'port', 'starboard'], 'name': 'Light'},
    'decoration': {'mount': ['top', 'port', 'starboard'], 'name': 'Decoration'},
}

# a section's outline across the ship (hull space: x from the middle line, y from the deck): keel half width, flank x,
# the flank's foot and top, the roof's edge x and height (src/assets/ship_parts.h Outline). Sections whose outlines match
# join flush; a step between two is closed by a ring.
OUTLINES = {
    'tube': [2.5, 2.56, -0.85, 4.06, 2.5, 4.06],   # (the glazed cockpit's tube: about half the body's width, under its roof)
    'body': [4.45, 5.35, -0.6, 3.9, 4.25, 5.0],    # (wider and taller than the cockpit's glass box: it runs out ahead of the body)
}

def _pair(module, on, **params):   # a mount on both sides (one variant: a matched pair)
    return [dict({'module': module, 'on': on, 'face': f}, **({'params': params} if params else {})) for f in ('port', 'starboard')]
# the scout: the reference's cockpit d (tools/port/ship_parts/cockpits.py), its flange against the cabin's fore cell; the
# short ring hab (its 1x1 room core with the big doorway: tools/port/ship_parts/habs.py) z -3..3, the pad at its middle; the
# engine room (its 1x1 core: engines.py) z 4..10, the cowl over it, the stacks on its sides. Every module at 7/6 blocks a
# metre; all inside z -16..15. Short and stout like the owner's shots (about three times as long as it stands, gear and cowl
# in: the 1x2 hab made it twice that)
_SCOUT_SPINE = [{'module': 'cockpit_d', 'z': -11}, {'module': 'hab_core_1x1', 'z': -3}, {'module': 'engine_room', 'z': 4}]
_NOSE_GEAR = {'at': [[1.45, 3.5]]}
# the gear: a pair under the nose's skid rails, a pair under the hab's fore end (ahead of the doorway), a pair under the engine room, standing
# the shallow ring hull its belly about three quarters of a block off the ground (the reference's squat gear: the belly a
# metre or less up; the owner's shots: the belly low over the grass)
_SCOUT_GROUND = -1.1
_SCOUT_LEGS = [{'module': 'legs_squat', 'on': 0, 'face': 'belly', 'params': dict(_NOSE_GEAR, ground=_SCOUT_GROUND)},
               {'module': 'legs_squat', 'on': 1, 'face': 'belly', 'params': {'at': [[2.2, 1.0]], 'ground': _SCOUT_GROUND}},
               {'module': 'legs_squat', 'on': 2, 'face': 'belly', 'params': {'at': [[2.2, 3.5]], 'ground': _SCOUT_GROUND}}]
# the stacks: three drums up each side of the engine room, from its middle out past its stern under the cowl's overhang;
# the wings low on its sides ahead of them
_SCOUT_STACKS = _pair('thrusters_stack3', 2, x=4.32, y0=-0.33, pitch=1.3, r=0.64, z0=3.0, z1=7.9)
_SCOUT_WINGS = _pair('wing_swept', 2, x=3.45, y=0.15, z0=0.2, z1=3.0, span=3.6, tz0=1.7, tz1=3.0, thick=0.5, tipThick=0.24)
_SCOUT_MOUNTS = [{'module': 'cowl_raked', 'on': 2, 'face': 'top'}] + _SCOUT_STACKS + _SCOUT_WINGS + _SCOUT_LEGS
_SCOUT_TURRET = {'module': 'turret_cannon', 'on': 1, 'face': 'top'}
_CORVETTE_GROUND = -3.5   # (the reference's rooms stand on their gear 3 m up: B_LND_A at y 0 under rooms at y 3)
# the block-built body before it (the drive and wing-set showcases, the long test ship): the nose at z -11 on the portal hab
_NOSE = {'module': 'cockpit_d', 'z': -11}
_OLD_LEGS = [{'module': 'legs_squat', 'on': 0, 'face': 'belly', 'params': _NOSE_GEAR}, {'module': 'legs_squat', 'on': 1, 'face': 'belly', 'params': {'at': [[3.1, 7.6]]}},
             {'module': 'legs_squat', 'on': 2, 'face': 'belly', 'params': {'at': [[2.6, 3.8]]}}]
_SCOUT_STERN = [_NOSE, {'module': 'hab_portal', 'z': -3}, {'module': 'engine_stern', 'z': 6}]

ASSEMBLIES = {
    # showcases of the drive and wing-set families (tools/port/ship_parts/drives.py, wingsets.py) fitted to the scout's cells:
    # its cockpit and hab, the stern engine section in place of the cowled one, a rear engine on its bulkhead, back or
    # manoeuvring thrusters and a pair of wings on its sides (the rule shipAssembly picks one: tools/playtests/
    # ship_drives_wings_showcase.json)
    'showcase_drive_twin': {'spine': _SCOUT_STERN, 'mounts': [{'module': 'drive_twin', 'on': 2, 'face': 'aft'}] + _pair('thrusters_slot', 2, y0=0.45)
                            + _pair('rcs_quad', 2, at=[[4.0, 0.7]]) + _pair('wing_pod', 2) + _OLD_LEGS},
    'showcase_drive_ring': {'spine': _SCOUT_STERN, 'mounts': [{'module': 'drive_ring', 'on': 2, 'face': 'aft'}] + _pair('thrusters_cage', 2)
                            + _pair('wing_delta', 2, y=-1.15) + _OLD_LEGS},
    'showcase_drive_pods': {'spine': _SCOUT_STERN, 'mounts': [{'module': 'drive_pods', 'on': 2, 'face': 'aft'}] + _pair('rcs_quad', 2)
                            + _pair('wing_blade', 2) + _OLD_LEGS},
    'showcase_drive_caged': {'spine': _SCOUT_STERN, 'mounts': [{'module': 'drive_caged', 'on': 2, 'face': 'aft'}] + _pair('thrusters_stack3', 2)
                             + _pair('wing_nacelle', 2, y=-1.1) + _OLD_LEGS},
    'scout': {   # the owner's example ship: cockpit d, the ring hab with its big doorway, the engine room under its cowl
        'spine': _SCOUT_SPINE, 'mounts': _SCOUT_MOUNTS,
    },
    # THE CORVETTE: every new world's starting ship, snapped together the reference starter's way (metadata/simulation/
    # shipbases/emergencyshipbase: cockpit d at the bow, a closed hab with the wings on its flanks and a turret on its roof,
    # the airlock at the stern boarded up its ramp; our engine room between them carries the repairs' machines): cockpit d,
    # the closed 1x1 room core (no side doorway), the engine room open aft into the stern airlock (its bulkhead's round
    # doorway the way aboard, the ramp let down from its sill); the cowl and the stacks on the engine room; legs under the
    # nose, the cabin and the airlock
    'corvette': {
        'spine': [{'module': 'cockpit_d', 'z': -11}, {'module': 'hab_1x1', 'z': -3}, {'module': 'engine_room_through', 'z': 4}, {'module': 'airlock_stern', 'z': 11}],
        'mounts': [{'module': 'cowl_raked', 'on': 2, 'face': 'top'}] + _SCOUT_STACKS + _pair('wing_swept', 1, x=3.45, y=0.15, z0=0.2, z1=3.0, span=3.6, tz0=1.7, tz1=3.0, thick=0.5, tipThick=0.24)
                  + [_SCOUT_TURRET,
                     {'module': 'legs_squat', 'on': 0, 'face': 'belly', 'params': dict(_NOSE_GEAR, ground=_CORVETTE_GROUND)},
                     {'module': 'legs_squat', 'on': 1, 'face': 'belly', 'params': {'at': [[2.2, 1.0]], 'ground': _CORVETTE_GROUND}},
                     {'module': 'legs_squat', 'on': 3, 'face': 'belly', 'params': {'at': [[2.2, 5.5]], 'ground': _CORVETTE_GROUND}}],
    },
    # the scout with the other nose the owner may pick: cockpit c9 (its nose gear under the head's keel pod)
    'scout_c9': {
        'spine': [{'module': 'cockpit_c9', 'z': -11}] + _SCOUT_SPINE[1:],
        'mounts': [m for m in _SCOUT_MOUNTS if m['on'] != 0]
                  + [{'module': 'legs_squat', 'on': 0, 'face': 'belly', 'params': {'at': [[0.85, 3.4]], 'keel': -0.42, 'ground': _SCOUT_GROUND}}],
    },
    # a test of modules composing: the scout with a second hab inserted (the engines moved aft) and a lift under it; its
    # cells come from the templates alone (gen/ship_shell.h), its outside from the families (tools/test_ship_parts.cpp)
    'test_long': {
        'spine': [_NOSE, {'module': 'hab_portal', 'z': -3}, {'module': 'hab_portal', 'z': 6},
                  {'module': 'engine_cowled', 'z': 15}],
        'mounts': [{'module': 'wing_swept', 'on': 3, 'face': 'port'}, {'module': 'wing_swept', 'on': 3, 'face': 'starboard'},
                   {'module': 'thrusters_stack3', 'on': 3, 'face': 'port'}, {'module': 'thrusters_stack3', 'on': 3, 'face': 'starboard'},
                   {'module': 'legs_squat', 'on': 0, 'face': 'belly', 'params': _NOSE_GEAR}, {'module': 'legs_squat', 'on': 2, 'face': 'belly', 'params': {'at': [[3.1, 7.6]]}},
                   {'module': 'legs_squat', 'on': 3, 'face': 'belly', 'params': {'at': [[2.6, 3.8]]}}, {'module': 'lift_platform', 'on': 2, 'face': 'belly'}],
    },
    # showcases: the scout's cells dressed in other parts, to see them on the test pad (the rule shipAssembly picks one;
    # tools/playtests/ship_parts_showcase.json); their spines are the scout's, so only mounts differ
    # the builder's grid: the scout with a walkway beside its cabin (starboard: its doorway's side kept) and another on the
    # cabin's roof as the deck above, up the holo-tube (tools/playtests/ship_grid.json)
    'showcase_grid': {'spine': _SCOUT_SPINE, 'mounts': _SCOUT_MOUNTS + [{'module': 'hab_1x1', 'on': 1, 'face': 'starboard'}, {'module': 'hab_1x1', 'on': 1, 'face': 'top'}]},
    'showcase_gear': {   # the other gear and the belly lift (under the cabin's aft end, clear of the pad: its hatch at (0, 3))
        'spine': _SCOUT_SPINE,
        'mounts': [{'module': 'cowl_raked', 'on': 2, 'face': 'top'}] + _SCOUT_STACKS + _SCOUT_WINGS
                  + [{'module': 'legs_wheels', 'on': 0, 'face': 'belly', 'params': dict(_NOSE_GEAR, ground=_SCOUT_GROUND)},
                     {'module': 'legs_crawler', 'on': 1, 'face': 'belly', 'params': {'at': [[2.2, 1.0]], 'ground': _SCOUT_GROUND}},
                     {'module': 'legs_pods', 'on': 2, 'face': 'belly', 'params': {'at': [[2.2, 3.5]], 'ground': _SCOUT_GROUND}},
                     {'module': 'lift_platform', 'on': 1, 'face': 'belly', 'params': {'at': [0.0, 6.5]}}],
    },
}

FAMILIES = pathlib.Path(__file__).with_name('ship_parts')

def families():
    """Each family file, loaded (OUTLINES given to it): [(name, module)], in name order."""
    out = []
    for f in sorted(FAMILIES.glob('*.py')):
        spec = importlib.util.spec_from_file_location('ship_parts_' + f.stem, f)
        m = importlib.util.module_from_spec(spec); m.OUTLINES = OUTLINES
        spec.loader.exec_module(m)
        out.append((f.stem, m))
    return out

def modules():
    mods = {}
    for name, m in families():
        for k, v in getattr(m, 'MODULES', {}).items():
            if k in mods: raise SystemExit('ship_modules: %s defined twice (%s)' % (k, name))
            if v.get('kind') not in KINDS: raise SystemExit('ship_modules: %s has no kind %r' % (k, v.get('kind')))
            mods[k] = dict(v, family=name)
    for name, m in families():   # a mount family's FITS = {module: {face: [kinds]}}: where its kinds fit on other families' modules
        for k, faces in getattr(m, 'FITS', {}).items():
            if k not in mods: raise SystemExit('ship_modules: %s fits its kinds on %s, no such module' % (name, k))
            snaps = mods[k]['snaps'] = {f: list(ks) for f, ks in mods[k].get('snaps', {}).items()}
            for f, kinds in faces.items(): snaps.setdefault(f, []).extend(x for x in kinds if x not in snaps.get(f, []))
    for name, m in families():   # a family's FITS_CUTS = {module: [variants]}: more cuts of another family's module (its parts
        for k, vs in getattr(m, 'FITS_CUTS', {}).items():   # measured on the same head, say)
            if k not in mods: raise SystemExit('ship_modules: %s adds cuts to %s, no such module' % (name, k))
            ids = {v.get('id') for v in mods[k].get('variants', [])}
            for v in vs:
                if v.get('id') in ids: raise SystemExit('ship_modules: %s cut %s twice' % (k, v.get('id')))
                mods[k]['variants'] = list(mods[k].get('variants', [])) + [v]
    return mods

def showcases():   # the families' SHOWCASES = {name: assembly}: their parts fitted to a ship, to see them on the test pad
    out = {}
    for name, m in families():
        for k, a in getattr(m, 'SHOWCASES', {}).items():
            if k in ASSEMBLIES or k in out: raise SystemExit('ship_modules: assembly %s defined twice (%s)' % (k, name))
            out[k] = a
    return out

def pictures(P):   # the families' own pictures, painted with the hull's helpers P (tools/port/ship_hull_paint.py adds them)
    out = {}
    for name, m in families():
        if hasattr(m, 'PICTURES'): out.update(m.PICTURES(P))
    return out

def main(d):
    d = pathlib.Path(d); (d / 'space').mkdir(exist_ok=True)
    # the ship part item (sim/ship_builder.h): one item, its tag the module and its cut (made at the station workshop from
    # a blueprint, or salvaged from a wreck); fitted at the workshop. In hand a low-poly hull section on its flange
    # (assets/item_lowpoly_space.cpp "module")
    ip = d / 'items.json'
    if ip.exists():
        items = json.loads(ip.read_text())
        items['ship_part'] = {'key': 'ship_part', 'name': 'Ship Part', 'maxStack': 1, 'icon': 'block:sk_hull_panel', 'rarity': 'uncommon', 'shipModule': True, 'spaceModel': 'module',
                              'desc': "A ship module, made at a station's ship workshop from its blueprint or salvaged from a wreck: fit it to your ship at the workshop."}
        ip.write_text(json.dumps(items, separators=(',', ':'), ensure_ascii=False))
    mods = modules()
    out = {'_doc': 'The ship modules (tools/port/ship_modules.py and tools/port/ship_parts/*.py; sim/ship_modules.h): kinds, modules (cells, snap '
                   'faces and the kinds they take, exterior params, variants picked by the world seed, stats), and each design\'s starting assembly. '
                   'Hull space: x from the middle line (port -x), y from the deck, z along (the bow -z).',
           'faces': ['fore', 'aft', 'port', 'starboard', 'top', 'belly'], 'kinds': KINDS, 'modules': mods, 'assemblies': dict(ASSEMBLIES, **showcases())}
    # (compact: the measured parts' numbers run to megabytes laid out a number a line; it's generated, never edited by hand)
    (d / 'space' / 'ship_modules.json').write_text(json.dumps(out, separators=(',', ':')))
    print('ship_modules: %d kinds, %d modules from %d families, %d assemblies' % (len(KINDS), len(mods), len(families()), len(out['assemblies'])))

if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'data')
