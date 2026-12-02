"""tools/port/ship_parts/mounts_measured.py — the corvette's wings, side boosters, thrusters and rear engines, each measured
from the open-space reference's part (our numbers in tools/port/ship_parts/measured/mounts.json) and built by
src/assets/ship_parts/measured_mounts.cpp measured_mount: its parts lofted through eight-sided sections, plated in the
hull's pictures, the plumes out of its nozzles while the drive burns.

  wings      (kind wing, a side's face: the port side's part, mirrored to starboard) the reference's broad, swept and slab
             plates, the insect and shell wings, the aerofoil, the rugged wing, the rotor and the fin set, the folding wing
             (stands folded up landed, lies out flat in flight)
  (the long thruster's 26 m boom drawn at seven tenths: 18 m, as long as the longest wings)
  boosters   (kind booster: a side) the heavy side boosters, the landing thruster pods, the sublight side thrusters; (kind
             fin_thruster: a side, the roof or the belly) the side thrusters cut for the roof and the belly too
  engines    (kind drive, on a section's stern) the reference's ten rear engines: twin jets, the stream thruster, the booster,
             the wide-body, twin sublights, the firebox, longshore, arachnid and razor jets
Loaded by tools/port/ship_modules.py; KINDS there knows booster and fin_thruster."""
import json, pathlib
MEAS = json.loads((pathlib.Path(__file__).resolve().parent / 'measured' / 'mounts.json').read_text())

# (letter: name, kind, stats, extra params) — the reference's wing and booster parts by their letters in its catalogue
SIDE = {
    'a': ('Heavy Side Booster', 'booster', {'speed': 0.4, 'agility': 0.1}),
    'b': ('Landing Thruster Pod', 'booster', {'agility': 0.3}),
    'c': ('Ribbed Side Booster', 'booster', {'speed': 0.4, 'agility': 0.1}),
    'd': ('Twin Side Booster', 'booster', {'speed': 0.5}),
    'e': ('Broad Plate Wing', 'wing', {'agility': 0.6}),
    'f': ('Sublight Pod', 'booster', {'speed': 0.3, 'agility': 0.2}),
    'g': ('Swept Plate Wing', 'wing', {'agility': 0.7}),
    'h': ('Sublight Ram', 'booster', {'speed': 0.3, 'agility': 0.2}),
    'i': ('Folding Wing', 'wing', {'agility': 0.6}, {'fold': 90}),
    'j': ('Slab Wing', 'wing', {'agility': 0.5}),
    'k': ('Aerofoil', 'wing', {'agility': 0.8}),
    'l': ('Sublight Block', 'booster', {'speed': 0.3, 'agility': 0.2}),
    'm': ('Insect Wing', 'wing', {'agility': 0.7}),
    'n': ('Cluster Side Booster', 'booster', {'speed': 0.6}),
    'o_0': ('Rugged Wing', 'wing', {'agility': 0.5}),
    'o_1': ('Rotor Wing', 'wing', {'agility': 0.6}),
    'o_2': ('Fin Set', 'wing', {'agility': 0.4}),
    'p': ('Keel Thruster', 'booster', {'speed': 0.3, 'agility': 0.2}),
    'q': ('Long Boom Thruster', 'booster', {'speed': 0.5, 'agility': 0.1}),
    'r': ('Spine Thruster', 'booster', {'speed': 0.3, 'agility': 0.2}),
    's': ('Side Thruster', 'booster', {'speed': 0.3, 'agility': 0.2}),
    't': ('Shell Wing', 'wing', {'agility': 0.6}),
    'u': ('Blade Fin Wing', 'wing', {'agility': 0.7}),
    'v': ('Arrow Wing', 'wing', {'agility': 0.7}),
    'w': ('Ridge Thruster', 'booster', {'speed': 0.3, 'agility': 0.2}),
    'x': ('Stub Thruster', 'booster', {'speed': 0.2, 'agility': 0.3}),
    'y': ('Fork Thruster', 'booster', {'speed': 0.3, 'agility': 0.2}),
}
ENGINES = {'a': 'Twin Jet', 'b': 'Twin Jet Mk II', 'c': 'Stream Thruster', 'd': 'Booster Engine', 'e': 'Wide-body Thruster',
           'f': 'Twin Sublight', 'g': 'Firebox Thruster', 'h': 'Longshore Thruster', 'i': 'Arachnid Thruster', 'j': 'Razor Jet'}

def _cut(d):   # (silTol: how far, in blocks, our straight runs between its sections stray from its silhouettes at worst)
    return {'pieces': d['pieces'], 'nozzles': d['nozzles'], 'silhouette': d['silhouette'], 'silTol': d.get('silTol', 0.25)}

MODULES = {}
for k, spec in SIDE.items():
    name, kind, stats = spec[:3]
    m = MEAS['wing_' + k]
    params = {c: _cut(d) for c, d in m.items()}
    if len(spec) > 3: params.update(spec[3])
    if kind == 'booster' and 'top' in m: kind = 'fin_thruster'   # (cut for the roof and the belly too)
    MODULES['wing_%s' % k if kind == 'wing' else 'booster_%s' % k] = {
        'kind': kind, 'name': name, 'build': 'measured_mount', 'params': params,
        'variants': [{'id': 'measured'}], 'stats': stats}
for k, name in ENGINES.items():
    MODULES['engine_%s' % k] = {'kind': 'drive', 'name': name, 'build': 'measured_mount', 'params': {'aft': _cut(MEAS['engine_' + k]['aft'])},
                                'variants': [{'id': 'measured'}], 'stats': {'speed': 0.6 + 0.05 * 'abcdefghij'.index(k)}}

# where they fit: the room cores and the engine room take wings and boosters on their sides, boosters on their roofs and
# bellies too (a booster cut for it: tools/port/ship_parts/measured), and the rear engines on the engine room's stern
_CORES = ('hab_core', 'hab_core_1x1', 'hab_1x1', 'hab_1x2', 'engine_room')
FITS = {k: {'port': ['wing', 'booster', 'fin_thruster'], 'starboard': ['wing', 'booster', 'fin_thruster'], 'top': ['fin_thruster'], 'belly': ['fin_thruster']} for k in _CORES}
FITS['engine_room']['aft'] = ['drive']

# showcases on the test pad (the rule shipAssembly picks one: tools/playtests/ship_mount_shots.json): cockpit d, the ring hab
# with a part on its starboard side and one on its roof (its port side the doorway's), the engine room with a part on its
# starboard side and a rear engine
def _showcase(hab_side, roof, engine_side, aft):
    spine = [{'module': 'cockpit_d', 'z': -16}, {'module': 'hab_core', 'z': -8}, {'module': 'engine_room', 'z': 6}]
    mounts = [{'module': hab_side, 'on': 1, 'face': 'starboard'}, {'module': roof, 'on': 1, 'face': 'top'},
              {'module': engine_side, 'on': 2, 'face': 'starboard'}, {'module': aft, 'on': 2, 'face': 'aft'}]
    mounts += [{'module': 'legs_squat', 'on': i, 'face': 'belly', 'params': {'at': [[2.2, a]], 'ground': -1.1}} for i, a in ((0, 3.5), (1, 3.0), (2, 3.5))]
    return {'spine': spine, 'mounts': mounts}
SHOWCASES = {
    'showcase_mounts_1': _showcase('wing_e', 'booster_p', 'booster_a', 'engine_a'),
    'showcase_mounts_2': _showcase('wing_i', 'booster_r', 'booster_n', 'engine_c'),
    'showcase_mounts_3': _showcase('wing_t', 'booster_w', 'wing_k', 'engine_j'),
    'showcase_mounts_4': _showcase('booster_q', 'booster_x', 'wing_o_2', 'engine_h'),
}
