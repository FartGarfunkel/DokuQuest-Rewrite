"""tools/port/ship_parts/p3_measured.py — the corvette's other outside parts, each measured from the open-space
reference's part (our numbers in tools/port/ship_parts/measured/p3.json) and built by src/assets/ship_parts/
measured_mounts.cpp measured_mount: the connectors and joints, the hull decor, the reactors, the turrets, the shield
generators, the tractor beam and the airlocks. Each was measured standing on a room's roof (the airlocks round their cell's
middle, set out beside a side face: "side" with an offset); on a face it wasn't measured for it's turned (under the belly upside down, on a side
its up outward). Loaded by tools/port/ship_modules.py; KINDS there knows connector, tractor and airlock."""
import json, pathlib
_F = pathlib.Path(__file__).resolve().parent / 'measured' / 'p3.json'
MEAS = json.loads(_F.read_text()) if _F.exists() else {}

CONNECTORS = {'1x1_l_0': 'Girder Array', '1x1_l_1': 'Light Scaffold', '1x1_l_2': 'Heavy Scaffold', '1x1_l_3': 'Hull Linkage',
              '1x1_4': 'Cell Joint', '1x1_5': 'Industrial Joint', '1x1_6': 'Relay Joint', '1x1_7': 'Bolted Joint', '1x1_8': 'Ducting Joint',
              '1x1_9': 'Shielded Joint', '1x1_14': 'Shielded Joint II', '1x1_10': 'Ballast Tank', '1x1_11': 'Coolant Distributor',
              '1x1_12': 'Fuel Cell Joint', '1x1_13': 'Plasma Core', '1x1_15': 'High-energy Ducting', '1x1_16': 'Alloy Joint',
              '1x2_0': 'Hull Link', '1x2_1': 'Cargo Link', '1x2_2': 'Canister Link', '1x2_3': 'Gantry Link'}
GUNS = {'a': 'Photon Array', 'b': 'Twin Array', 'c': 'Phase Beam', 'd': 'Cyclotron', 'e': 'Infra-knife', 'f': 'Spitter',
        'g': 'Disintegrator', 'h': 'Heavy Turret'}

def _cut(d):   # (silTol: how far, in blocks, our straight runs between its sections stray from its silhouettes at worst)
    return {'pieces': d['pieces'], 'nozzles': d.get('nozzles', []), 'silhouette': d['silhouette'], 'silTol': d.get('silTol', 0.25)}

# (the last few re-measured with each part cut where its halves' lofts follow it best, its stray bits and the tractor's beam
# left out: none left out now)
LEFT_OUT = set()
# (the game's own build of these strays a little more than our study's loft: their tolerance as built, blocks)
AS_BUILT = {'connector_1x1_9': 0.35, 'connector_1x1_13': 0.6, 'gun_a': 1.0, 'generator_0': 0.45}

MODULES = {}
def _add(key, meas, kind, name, stats, extra=None, face='top'):   # (extra: an offset where it was measured off its cell's middle)
    if meas not in MEAS or meas in LEFT_OUT: return
    params = {face: _cut(MEAS[meas])}
    if meas in AS_BUILT: params[face]['silTol'] = max(params[face]['silTol'], AS_BUILT[meas])
    if extra: params.update(extra)
    MODULES[key] = {'kind': kind, 'name': name, 'build': 'measured_mount', 'params': params, 'variants': [{'id': 'measured'}], 'stats': stats}

for k, n in CONNECTORS.items(): _add('connector_' + k, 'connector_' + k, 'connector', n, {})
# the hull decor by what each is (the reference's decor letters B..W in order: 1..22)
DECOR = {1: 'Cargo Link', 2: 'Small Vent', 3: 'Cargo Capsule', 4: 'Cargo Box', 5: 'Cargo Pod', 6: 'Cargo Sphere', 7: 'Satellite Receiver',
         8: 'Torpedo Launcher', 9: 'Air Purifier', 10: 'Fuel Rods', 11: 'Radiator Vent', 12: 'Ducting Outlet', 13: 'Streamlined Trim',
         14: 'Trim Cap', 15: 'Radar Dome', 16: 'Rounded Trim Cap', 17: 'Swept Trim Cap', 18: 'Amplifier', 19: 'Grown Cap', 20: 'Grown Chassis',
         21: 'Grown Cap II', 22: 'Grown Chassis II'}
for i in range(1, 23): _add('decor_%d' % i, 'decoration_%d' % i, 'decoration', DECOR[i], {'firepower': 1} if i == 8 else {})
for k in ['0', '1', '2', '3', '4', '5', '6', '6_1']:   # (the long reactor array, 3, centred on its host: it runs 22 m)
    _add('reactor_' + k, 'generator_' + k, 'generator', 'Reactor %s' % k.replace('_', '.'), {'power': 3 if k == '3' else 2}, {'offset': [0, 0, 1.77]} if k == '3' else None)
for c, n in GUNS.items(): _add('gun_' + c, 'gun_' + c, 'turret', n, {'firepower': 1})
for c in 'abcde': _add('shield_' + c, 'shield_' + c, 'shield', 'Shield Generator ' + c.upper(), {'shield': 1})
_add('tractor_1x1', 'tractor_1x1', 'tractor', 'Tractor Beam', {'tractor': 12})
_add('tractor_1x2', 'tractor_1x2', 'tractor', 'Long Tractor Beam', {'tractor': 18}, {'offset': [0, 0, 6.0]})   # (two cells long, measured from its fore end)
# the airlocks: a cell of their own beside the room, measured round its middle (its floor 1.5 m under the face's middle,
# its inner side 3.3 m in from it, a little aft): set out beside the face
for c in 'abc': _add('airlock_' + c, 'airlock_' + c, 'airlock', 'Airlock ' + c.upper(), {'crew': 0}, {'offset': [3.3, -1.5, -1.35]}, face='side')
_add('airlock_d', 'airlock_d', 'airlock', 'Airlock D', {'crew': 0}, {'offset': [3.3, -1.5, -3.06]}, face='side')   # (measured from its fore wall)
_add('airlock_hatch', 'airlock_ew', 'airlock', 'Airlock Hatch', {}, {'offset': [1.4, -1.5, 0.2]}, face='side')

# where they fit: the room cores' roofs take the connectors, decor, reactors, turrets, shields and tractor beams; their
# sides (not a doorway's) the airlocks
_CORES = ('hab_core', 'hab_core_1x1', 'hab_1x1', 'hab_1x2', 'engine_room')
FITS = {k: {'top': ['connector', 'decoration', 'generator', 'turret', 'shield', 'tractor']} for k in _CORES}
for k in ('hab_1x1', 'hab_1x2'): FITS[k].update({'port': ['airlock'], 'starboard': ['airlock']})
for k in ('hab_core', 'hab_core_1x1'): FITS[k].update({'starboard': ['airlock']})

# on the test pad (the rule shipAssembly picks one: tools/playtests/ship_mount_shots.json): the last of them fitted to cockpit
# d, the ring hab and the engine room
def _bench(mounts):
    spine = [{'module': 'cockpit_d', 'z': -16}, {'module': 'hab_core', 'z': -8}, {'module': 'engine_room', 'z': 6}]   # (the ring hab: its doorway to port)
    legs = [{'module': 'legs_squat', 'on': i, 'face': 'belly', 'params': {'at': [[2.2, a]], 'ground': -1.1}} for i, a in ((0, 3.5), (1, 3.0), (2, 3.5))]
    return {'spine': spine, 'mounts': mounts + legs}
SHOWCASES = {
    'showcase_p3_more': _bench([{'module': 'tractor_1x2', 'on': 1, 'face': 'top'}, {'module': 'airlock_d', 'on': 1, 'face': 'starboard'},
                                {'module': 'reactor_3', 'on': 2, 'face': 'top'}]),
    'showcase_p3_guns': _bench([{'module': 'gun_h', 'on': 1, 'face': 'top'}, {'module': 'decor_10', 'on': 2, 'face': 'top'},
                                {'module': 'airlock_c', 'on': 1, 'face': 'starboard'}]),
}
