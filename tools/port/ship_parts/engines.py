"""tools/port/ship_parts/engines.py — the engine family's modules (src/assets/ship_parts/engines.cpp builds them).
Loaded by tools/port/ship_modules.py, which gives it OUTLINES. z from the module's fore cell."""
import importlib.util, pathlib
_spec = importlib.util.spec_from_file_location('ship_measure', pathlib.Path(__file__).resolve().parent.parent / 'ship_measure.py')
SM = importlib.util.module_from_spec(_spec); _spec.loader.exec_module(SM)   # (the measured modules' helpers)
_hspec = importlib.util.spec_from_file_location('ship_habs', pathlib.Path(__file__).resolve().parent / 'habs.py')
M = SM.METRE

# the engine room: the reference's 1x1 room core measured (the section the habs share: tools/port/ship_measure.py), its
# fore end the flange where the hab before it joins, a bulkhead a block deep there with a round doorway through it (the
# cockpit's: 1.18 m round, its sill on the floor), its stern closed; behind it the kit's stern housing, the cowl over it
# (a mount: cowl_raked) and the triple thruster stacks on its sides (thrusters_stack3)
ENGINE_LEN = 7   # (6 m)
ENGINE_STATIONS = SM.room_stations([0.0, 6.0])
AIRLOCK_LEN = 7   # (6 m, the reference's 1x1 airlock room)
AIRLOCK_STATIONS = SM.room_stations([0.0, 6.0])

# the cowl: the reference's raked structural piece (the wedge a builder bolts over a free face: its top rising from 0.5 m
# at its low end through 1.04 m at 1 m, 1.6 at 2, 2.08 at 3, 2.5 at 4, 2.86 at 4.5, 2.95 at 5 to 3.0 m over its last metre;
# measured along its length), laid over the engine room's roof rising toward the stern and overhanging the stacks behind
# it. Its rise drawn to the owner's shots (its top about half the body's height over the roof, not the piece's full 3 m,
# which would stand twice the body's height): the profile's heights times 0.55.
COWL_PROFILE = [[0.0, 0.5], [1.0, 1.04], [2.0, 1.6], [3.0, 2.08], [4.0, 2.5], [4.5, 2.86], [5.0, 2.95], [6.0, 3.0]]
COWL_RISE = 0.55
def PICTURES(P):   # the cowl's big light slab: a light fill laid a picture a block (registered by engines.cpp)
    return {'sk_hull_slab': P.fill(P.PALE, 43, 0.55)}

def _engine_params(seed):
    hab = importlib.util.module_from_spec(_hspec); hab.OUTLINES = OUTLINES; _hspec.loader.exec_module(hab)
    return dict(hab.ring_params(ENGINE_LEN, SM.SIL_1X1, seed),
                shape=SM.shape(ENGINE_STATIONS, SM.ROOM_FLOOR, 0, bulkhead=1.0, door=[1.31, 1.18], dir=1),
                vent=[2.2, 5.6, 0.45, 2.55], stern=[2.55, 0.65])

MODULES = {
    'engine_room': {   # the reference's 1x1 room core measured: the scout's engine section, the cowl over it, stacks on its sides
        'kind': 'engine', 'name': 'Engine Room', 'length': ENGINE_LEN, 'halfWidth': 3, 'roof': 3,
        'snaps': {'fore': ['hab', 'cargo', 'corridor'], 'port': ['thrusters', 'wing'], 'starboard': ['thrusters', 'wing'], 'belly': ['legs'],
                  'top': ['scanner', 'cowl']},
        # params: the room core's (tools/port/ship_parts/habs.py ring_params); the big rust-framed vent on each flank [z0, z1,
        # y0, y1] (blocks from its fore cell, over the deck); the stern housing [half width, depth] behind its closed end
        'params': _engine_params(11),
        'variants': [{'id': 'vented'}, {'id': 'plated', 'flankSeed': 21}, {'id': 'louvred', 'flankSeed': 31, 'vent': [2.6, 5.4, 0.6, 2.4]}],
        'stats': {'speed': 1.0, 'fuel': 20, 'jump': 1},
        # its cells (gen/ship_shell.h): from its shape, the engine room's air, the deck, the cells round it, the bulkhead at
        # its fore end round the round doorway
        'interior': {'ops': [{'op': 'shape'}]},
    },
    'cowl_raked': {   # the raked wedge over the engine room, overhanging the stacks behind it
        'kind': 'cowl', 'name': 'Raked Cowl',
        # params: its side profile [[z, height over the roof]...] (blocks: z from its host's fore cell), its half width (out
        # over the stacks on the host's sides, as the owner's shots show it)
        'params': {'profile': [[round(1.0 + z * M, 3), round(h * COWL_RISE * M, 3)] for z, h in COWL_PROFILE], 'hw': 4.9},
        'variants': [{'id': 'raked'}, {'id': 'low', 'profile': [[round(1.0 + z * M, 3), round(h * 0.42 * M, 3)] for z, h in COWL_PROFILE]},
                     {'id': 'tall', 'profile': [[round(1.0 + z * M, 3), round(h * 0.68 * M, 3)] for z, h in COWL_PROFILE]}],
        'stats': {},
    },
    'engine_cowled': {   # the owner's example's engine section: a raked cowl over the stern, the big rust-framed vents
        'kind': 'engine', 'name': 'Cowled Engine Section', 'length': 6, 'halfWidth': 4, 'roof': 4,   # (its last cell row: the drive's nozzles)
        'snaps': {'fore': ['hab', 'cargo', 'corridor'], 'port': ['thrusters', 'wing'], 'starboard': ['thrusters', 'wing'], 'belly': ['legs'], 'top': ['scanner']},
        'params': {'outline': OUTLINES['body'], 'flankTop': 4.0, 'wall': 5.0,
                   'cowl': [-1.0, 3.9, 6.1, 7.6, 7.9, 6.3, 4.1], 'vent': [0.1, 2.45, 0.15, 3.05], 'stern': [4.5, 6.15], 'flankSeed': 11},
        'variants': [{'id': 'raked'}, {'id': 'short', 'cowl': [-1.0, 3.9, 6.2, 7.3, 7.6, 6.1, 4.1], 'flankSeed': 21},
                     {'id': 'tall', 'cowl': [-1.0, 3.9, 6.0, 7.8, 8.2, 6.4, 4.1], 'vent': [0.2, 2.2, 0.4, 2.8], 'flankSeed': 31}],
        'stats': {'speed': 1.0, 'fuel': 20, 'jump': 1},
        # its cells (gen/ship_shell.h): the engine room a block taller, in metal frames (rows 0..4, its back wall at row
        # 4), its fore bulkhead with a doorway 3 wide and 3 high, the drive's three nozzles out behind (row 5)
        'interior': {
            'shell': [0, 4], 'wall': 'sk_frame', 'roofBlock': 'sk_frame', 'closeAft': True,
            'ops': [{'op': 'wall', 'z': 0, 'block': 'sk_frame', 'open': [1, 3]},
                    {'op': 'cells', 'block': 'sk_drive_nozzle', 'meta': 2, 'at': [[x, y, 5] for x in (-2, 0, 2) for y in (0, 1)]}],
        },
    },
    # ---- the corvette's stern, the reference starter's way (metadata/simulation/shipbases/emergencyshipbase: its airlock
    # B_ALK_A behind the hab, boarded by a ramp walked up from the ground): the engine room open at its back into the
    # airlock behind it, the airlock's stern a bulkhead with the round doorway (an air curtain across it) and the ramp let
    # down from its sill to the ground landed, stowed under the deck in flight (src/assets/ship_parts/engines.cpp)
    'engine_room_through': {
        'kind': 'engine', 'name': 'Engine Room (walk-through)', 'length': ENGINE_LEN, 'halfWidth': 3, 'roof': 3, 'build': 'engine_room',
        'snaps': {'fore': ['hab', 'cargo', 'corridor'], 'aft': ['corridor'], 'port': ['thrusters', 'wing', 'booster'], 'starboard': ['thrusters', 'wing', 'booster'],
                  'belly': ['legs'], 'top': ['scanner', 'cowl', 'generator', 'turret']},
        'params': dict({k: v for k, v in _engine_params(11).items() if k != 'stern'},
                       shape=SM.shape(ENGINE_STATIONS, SM.ROOM_FLOOR, 0, bulkhead=1.0, door=[1.31, 1.18], dir=1, open=[False, True])),
        'variants': [{'id': 'vented'}, {'id': 'plated', 'flankSeed': 21}],
        'stats': {'speed': 1.0, 'fuel': 20, 'jump': 1},
        'interior': {'ops': [{'op': 'shape'}]},
    },
    'airlock_stern': {
        'kind': 'corridor', 'name': 'Stern Airlock', 'length': AIRLOCK_LEN, 'halfWidth': 3, 'roof': 3, 'build': 'airlock_stern',
        'snaps': {'fore': ['engine', 'hab'], 'aft': ['drive', 'structure'], 'port': ['thrusters', 'wing', 'booster'], 'starboard': ['thrusters', 'wing', 'booster'],
                  'belly': ['legs'], 'top': ['scanner', 'generator', 'turret', 'shield']},
        # params: the room core's; its shape from its stern (the flange its length back, toward the bow: its bulkhead the
        # ship's sealed stern); hatch [z0, z1]: the floor hatch over its fore cells (blocks from its fore cell, the room's
        # width), rampLen: the ramp's length (blocks), hinged at the hatch's back edge, down forward under the belly (the
        # reference's airlock_nesw: its LANDINGRAMP_ foot 3 m down and 5.6 m forward)
        'params': dict({k: v for k, v in _engine_params(13).items() if k not in ('stern', 'vent')},
                       shape=SM.shape(AIRLOCK_STATIONS, SM.ROOM_FLOOR, AIRLOCK_LEN, bulkhead=1.0, dir=-1, open=[False, True]),
                       hatch=[0, 5], rampLen=6.5),
        'variants': [{'id': 'stern'}],
        'stats': {'crew': 0},
        # its cells: from its shape; the hatch in its deck over its fore cells (z 0..4, across the room: the ramp passes under
        # the next room's deck only once it's a head and a deck below it) an air curtain (the
        # reference's force field): the ramp goes down through it
        'interior': {'ops': [{'op': 'shape'}, {'op': 'hatch', 'x0': -2, 'x1': 2, 'z0': 0, 'z1': 4}]},
    },
}
