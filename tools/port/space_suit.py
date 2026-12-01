#!/usr/bin/env python3
"""tools/port/space_suit.py — the space suits (space, stage 3; sim/suit.h): a helmet, a suit and boots for each Mk, worn in
the suit's own three slots over the armour (drawn as an armour material of their own: assets/suit_armour.cpp). Each piece's
"suit" says its slot (0 helmet, 1 suit, 2 boots), its Mk, the look (the painted material) and what it does. The Mk 1, the
Patchwork, is made once the ship's hull and life support are mended (repair 3: its recipes' "shipLevel"); the later Mks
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
    rj = json.loads((d / 'recipes.json').read_text())
    rs = rj['recipes']
    rs[:] = [r for r in rs if not (isinstance(r, dict) and r.get('suitRecipe'))]
    idx = max(r.get('idx', 0) for r in rs if isinstance(r, dict)) + 1
    for r in [{'out': 'patchwork_helmet', 'n': 1, 'shape': ['CIC', 'LGL'], 'key': {'C': 'copper_ingot', 'I': 'iron_ingot', 'L': 'leather', 'G': 'glass'}, 'h': 2, 'w': 3},
              {'out': 'patchwork_suit', 'n': 1, 'shape': ['LIL', 'CLC', 'L L'], 'key': {'L': 'leather', 'I': 'iron_ingot', 'C': 'copper_ingot'}, 'h': 3, 'w': 3},
              {'out': 'patchwork_boots', 'n': 1, 'shape': ['I I', 'L L'], 'key': {'I': 'iron_ingot', 'L': 'leather'}, 'h': 2, 'w': 3}]:
        r.update({'idx': idx, 'suitRecipe': True, 'shipLevel': 3, 'group': 'armor'}); idx += 1; rs.append(r)
    (d / 'recipes.json').write_text(json.dumps(rj, separators=(',', ':'), ensure_ascii=False))
    (d / 'items.json').write_text(json.dumps(items, separators=(',', ':'), ensure_ascii=False))
    print('space_suit: %d Mks of suit' % len(MKS))

if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'data')
