#!/usr/bin/env python3
"""tools/port/space_keels.py — the keel kits (sim/ship_keel.cpp; data/space/keels.json): made at the ship's fabricator, used
aboard to refit the keel one Mk up. Mk 2 wants moonsilver (the Moon), Mk 3 sunbrass (Rust). Pictures: tools/port/space_tiles.py.
Idempotent; data_patches.py runs it.

  python3 tools/port/space_keels.py [data]"""
import json, pathlib, sys

def main(d):
    d = pathlib.Path(d)
    items = json.loads((d / 'items.json').read_text())
    items['keel_kit_mk2'] = {'key': 'keel_kit_mk2', 'name': 'Keel Kit Mk 2', 'maxStack': 1, 'icon': 'keel_kit_mk2', 'rarity': 'rare', 'keelKit': 2,
                             'desc': 'Use it aboard your ship to refit its keel to Mk 2: a lower deck under the hull, and room to build round it.'}
    items['keel_kit_mk3'] = {'key': 'keel_kit_mk3', 'name': 'Keel Kit Mk 3', 'maxStack': 1, 'icon': 'keel_kit_mk3', 'rarity': 'epic', 'keelKit': 3,
                             'desc': 'Use it aboard a Mk 2 ship to refit its keel to Mk 3: a garden and a workshop off the lower deck, and more room to build.'}
    # the ship's wrench: sees to a shorted drive coil in flight (sim/ship.cpp's faults)
    items['ship_wrench'] = {'key': 'ship_wrench', 'name': "Ship's Wrench", 'maxStack': 1, 'icon': 'ship_wrench', 'shipWrench': True, 'durability': 64,
                            'desc': "Sees to a drive coil that shorts in flight: use it on the drive's panel."}
    # hand tools for other worlds (sim/space_tools.cpp): the ore scanner, the hull welder
    items['ore_scanner'] = {'key': 'ore_scanner', 'name': 'Ore Scanner', 'maxStack': 1, 'icon': 'ore_scanner', 'oreScanner': True, 'scanRange': 24, 'rarity': 'uncommon',
                            'desc': 'Use it: the most valuable ores and fuels within 24 blocks, each the nearest of its kind, how far and which way.'}
    items['hull_welder'] = {'key': 'hull_welder', 'name': 'Hull Welder', 'maxStack': 1, 'icon': 'hull_welder', 'hullWelder': True, 'durability': 200, 'rarity': 'uncommon',
                            'desc': "Use it on a block's face: a hull plate welded into the gap there, from a piece of ship's scrap (or an iron ingot). A quick patch for a holed room."}
    rj = json.loads((d / 'recipes.json').read_text()); rs = rj['recipes']
    rs[:] = [r for r in rs if not (isinstance(r, dict) and r.get('keel'))]
    idx = max(r.get('idx', 0) for r in rs if isinstance(r, dict)) + 1
    for r in [{'out': 'keel_kit_mk2', 'n': 1, 'shape': ['MSM', 'SIS', 'MSM'], 'key': {'M': 'moonsilver_ingot', 'S': 'steel_ingot', 'I': 'iron_block'}, 'h': 3, 'w': 3, 'shipLevel': 3},
              {'out': 'keel_kit_mk3', 'n': 1, 'shape': ['BMB', 'MKM', 'BMB'], 'key': {'B': 'sunbrass_ingot', 'M': 'moonsilver_ingot', 'K': 'keel_kit_mk2'}, 'h': 3, 'w': 3, 'shipLevel': 5},
              {'out': 'ship_wrench', 'n': 1, 'shape': [' C ', ' IC', 'I  '], 'key': {'C': 'copper_ingot', 'I': 'iron_ingot'}, 'h': 3, 'w': 3, 'shipLevel': 0},
              {'out': 'ore_scanner', 'n': 1, 'shape': ['GAG', 'CRC', 'CIC'], 'key': {'G': 'glass_pane', 'A': 'amethyst_shard', 'C': 'copper_ingot', 'R': 'redstone', 'I': 'iron_ingot'}, 'h': 3, 'w': 3, 'shipLevel': 1},
              {'out': 'hull_welder', 'n': 1, 'shape': ['  M', 'IC ', 'II '], 'key': {'M': 'magma_cream', 'I': 'iron_ingot', 'C': 'copper_ingot'}, 'h': 3, 'w': 3, 'shipLevel': 3}]:
        r.update({'idx': idx, 'keel': True, 'fabricator': True}); idx += 1; rs.append(r)
    (d / 'recipes.json').write_text(json.dumps(rj, separators=(',', ':'), ensure_ascii=False))
    (d / 'items.json').write_text(json.dumps(items, separators=(',', ':'), ensure_ascii=False))
    print('space_keels: the keel kits')

if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'data')
