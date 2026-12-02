#!/usr/bin/env python3
"""tools/port/space_suit.py — the space suits (space, stage 3; sim/suit.h): a helmet, a suit and boots for each Mk, worn in
the suit's own three slots over the armour (drawn as an armour material of their own: assets/suit_armour.cpp). Each piece's
"suit" says its slot (0 helmet, 1 suit, 2 boots), its Mk, the look (the painted material) and what it does. The Mk 1, the
Patchwork, is made at the ship's fabricator once its hull and life support are mended (repair 3: its recipes' "shipLevel"); the later Mks
wait for the metals of other worlds (idempotent; data_patches.py runs it).

  python3 tools/port/space_suit.py [data]"""
import json, pathlib, sys

# Mk: (look, name, air s, warmth lo, hi degC, radiation shield, pressure, energy, sockets, boots: fall damping, mag-lock)
MKS = [(1, 'patchwork', 'Patchwork', 120, -30, 50, 0, 0, 100, 1, 0.2, False),
       (2, 'voidwalker', 'Voidwalker', 300, -80, 80, 1, 1, 200, 2, 0.3, True),
       (3, 'pathfinder', 'Pathfinder', 480, -140, 140, 2, 1, 300, 3, 0.4, True),
       (4, 'deepfarer', 'Deepfarer', 720, -200, 200, 3, 2, 400, 4, 0.5, True),
       (5, 'starborn', 'Starborn', 1200, -260, 260, 4, 3, 600, 5, 0.6, True)]
RARITY = {1: 'uncommon', 2: 'rare', 3: 'rare', 4: 'epic', 5: 'epic'}

def main(d):
    d = pathlib.Path(d)
    items = json.loads((d / 'items.json').read_text())
    for mk, look, name, air, lo, hi, rad, pres, energy, sockets, fall, mag in MKS:
        base = {'maxStack': 1, 'rarity': RARITY[mk]}
        items[look + '_helmet'] = dict(base, key=look + '_helmet', name=name + ' Space Helmet', icon=look + '_helmet',
            suit={'slot': 0, 'mk': mk, 'look': look, 'air': air, 'def': 1},
            desc='A sealed helmet with %d seconds of air in its tank. Worn in the helmet slot of the suit, over any armour.' % air)
        items[look + '_suit'] = dict(base, key=look + '_suit', name=name + ' Spacesuit', icon=look + '_suit',
            suit={'slot': 1, 'mk': mk, 'look': look, 'seal': True, 'warmLo': lo, 'warmHi': hi, 'rad': rad, 'pressure': pres, 'energy': energy, 'sockets': sockets, 'def': 2},
            desc='Keeps you from %d to %d degrees, radiation shield %d, pressure %d. Worn over any armour.' % (lo, hi, rad, pres))
        items[look + '_boots'] = dict(base, key=look + '_boots', name=name + ' Space Boots', icon=look + '_boots',
            suit={'slot': 2, 'mk': mk, 'look': look, 'grip': True, 'mag': mag, 'fall': fall, 'def': 1},
            desc=('Gripping soles' + (', magnetic: they hold you to metal in no gravity' if mag else '') + '. They take %d%% off a fall.' % round(fall * 100)))
    # the packs, worn in the cape slot (sim/space_move.h): the jetpack lifts you in gravity (hold jump in the air), the
    # thruster pack flies you every way in no gravity and brakes itself; floating, neither runs out
    items['jetpack'] = {'key': 'jetpack', 'name': 'Jetpack', 'maxStack': 1, 'icon': 'jetpack', 'spaceModel': 'jetpack', 'rarity': 'rare',
                        'pack': {'kind': 'jet', 'mk': 1, 'lift': 1.6, 'climb': 6.0, 'tank': 2.75, 'zeroAccel': 1.5},
                        'desc': 'Worn in the cape slot. Where there is gravity, hold jump in the air for a short boost (2.75 s in its tank; with sneak '
                                'held too it hovers you), and the tank fills itself again once you are down. Floating in no gravity it flies you every '
                                'way you push, stops you when you let go (tap sneak twice for drift) and never runs out. Pack tech makes it better.'}
    # (the jetpack's numbers, its pack tech and the zero-gravity flight: tools/port/space_flight.py)
    items['thruster_pack'] = {'key': 'thruster_pack', 'name': 'Thruster Pack', 'maxStack': 1, 'icon': 'thruster_pack', 'spaceModel': 'thrusters', 'rarity': 'rare',
                              'pack': {'kind': 'thruster', 'mk': 1, 'lift': 0.8, 'climb': 3.0, 'tank': 2.75, 'zeroAccel': 4.0, 'top': 8.0, 'brake': 6.0},
                              'desc': 'Worn in the cape slot. Floating in no gravity it flies you every way you push, quicker than a jetpack, stops you '
                                      'when you let go (tap sneak twice for drift) and never runs out. Too weak to lift you where there is gravity.'}
    items['pack_canister'] = {'key': 'pack_canister', 'name': 'Pack Canister', 'maxStack': 16, 'icon': 'pack_canister', 'spaceModel': 'canister',
                              'desc': "Fuel for a pack, used from your hand: it fills a jetpack's tank at once. The tank fills itself on the ground, "
                                      "and floating in no gravity it never runs out."}
    rj = json.loads((d / 'recipes.json').read_text())
    rs = rj['recipes']
    rs[:] = [r for r in rs if not (isinstance(r, dict) and r.get('suitRecipe'))]
    idx = max(r.get('idx', 0) for r in rs if isinstance(r, dict)) + 1
    for r in [{'out': 'patchwork_helmet', 'n': 1, 'shape': ['CIC', 'LGL'], 'key': {'C': 'copper_ingot', 'I': 'iron_ingot', 'L': 'leather', 'G': 'glass'}, 'h': 2, 'w': 3},
              {'out': 'patchwork_suit', 'n': 1, 'shape': ['LIL', 'CLC', 'L L'], 'key': {'L': 'leather', 'I': 'iron_ingot', 'C': 'copper_ingot'}, 'h': 3, 'w': 3},
              {'out': 'patchwork_boots', 'n': 1, 'shape': ['I I', 'L L'], 'key': {'I': 'iron_ingot', 'L': 'leather'}, 'h': 2, 'w': 3},
              {'out': 'jetpack', 'n': 1, 'shape': ['ICI', 'IRI', 'P P'], 'key': {'I': 'iron_ingot', 'C': 'copper_ingot', 'R': 'redstone', 'P': 'pack_canister'}, 'h': 3, 'w': 3},
              {'out': 'thruster_pack', 'n': 1, 'shape': ['CIC', 'RGR', 'CIC'], 'key': {'I': 'iron_ingot', 'C': 'copper_ingot', 'R': 'redstone', 'G': 'gold_ingot'}, 'h': 3, 'w': 3},
              {'out': 'pack_canister', 'n': 4, 'shape': [' I ', 'CRC', ' I '], 'key': {'I': 'iron_nugget', 'C': '#coal', 'R': 'redstone'}, 'h': 3, 'w': 3}]:
        r.update({'idx': idx, 'suitRecipe': True, 'shipLevel': 3, 'fabricator': True, 'group': 'armor'}); idx += 1; rs.append(r)   # (made at the ship's fabricator)
    # the next Mks from the one before, at the fabricator: the Voidwalker with the Moon's moonsilver and steel, the Pathfinder
    # with Rust's sunbrass and a geode's amethyst (docs/research/PLANETS_FUEL_TRAVEL_NOTES.md 7.9)
    for prev, nxt, a, b in [('patchwork', 'voidwalker', 'moonsilver_ingot', 'steel_ingot'), ('voidwalker', 'pathfinder', 'sunbrass_ingot', 'amethyst_shard'),
                            ('pathfinder', 'deepfarer', 'fire_opal', 'moonsilver_ingot')]:   # (the Deepfarer with Brimstone's fire opal)
        for r in [{'out': nxt + '_helmet', 'shape': [' A ', 'AHA', ' B '], 'key': {'A': a, 'B': b, 'H': prev + '_helmet'}, 'h': 3, 'w': 3},
                  {'out': nxt + '_suit', 'shape': ['ABA', 'AHA', 'ABA'], 'key': {'A': a, 'B': b, 'H': prev + '_suit'}, 'h': 3, 'w': 3},
                  {'out': nxt + '_boots', 'shape': ['AHA', 'B B'], 'key': {'A': a, 'B': b, 'H': prev + '_boots'}, 'h': 2, 'w': 3}]:
            r.update({'n': 1, 'idx': idx, 'suitRecipe': True, 'shipLevel': 7, 'fabricator': True, 'group': 'armor'}); idx += 1; rs.append(r)
    (d / 'recipes.json').write_text(json.dumps(rj, separators=(',', ':'), ensure_ascii=False))
    (d / 'items.json').write_text(json.dumps(items, separators=(',', ':'), ensure_ascii=False))
    print('space_suit: %d Mks of suit' % len(MKS))

if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'data')
