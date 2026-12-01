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
    # the Ship Keel: build a hull round it on a world, then use it to commission the ship (sim/ship_commission.cpp)
    bj = json.loads((d / 'blocks.json').read_text())
    bkeys = {x['key']: x for x in bj['blocks'] if isinstance(x, dict)}
    b = dict(bkeys['iron_block']); b.update({'key': 'ship_keel', 'name': 'Ship Keel', 'tex': {'top': 'keel_top', 'bottom': 'keel_side', 'side': 'keel_side'}, 'drop': 'ship_keel',
                                            'shipKeel': True, 'hardness': 5, 'sound': 'metal', 'light': 4})
    for k in ('family', 'base', 'f6'): b.pop(k, None)
    if 'ship_keel' in bkeys: b['id'] = bkeys['ship_keel']['id']; bj['blocks'][b['id']] = b
    else:
        b['id'] = len(bj['blocks']); bj['blocks'].append(b)
        while len(bj['faces']) < b['id']: bj['faces'].append([0] * 6)
        bj['faces'].append(list(bj['faces'][bkeys['iron_block']['id']]))
    (d / 'blocks.json').write_text(json.dumps(bj, separators=(',', ':'), ensure_ascii=False))
    items['ship_keel'] = {'key': 'ship_keel', 'name': 'Ship Keel', 'maxStack': 1, 'icon': 'block:ship_keel', 'block': 'ship_keel', 'rarity': 'epic',
                          'desc': ('Set it down on a world and build a ship round it: a teleporter pad, the breaker panel, a fuel tank, the navigation table, '
                                   'a sealed cabin. Use it to survey the hull; use it again to commission it in place of your old ship.')}
    rj = json.loads((d / 'recipes.json').read_text()); rs = rj['recipes']
    rs[:] = [r for r in rs if not (isinstance(r, dict) and r.get('keel'))]
    idx = max(r.get('idx', 0) for r in rs if isinstance(r, dict)) + 1
    for r in [{'out': 'keel_kit_mk2', 'n': 1, 'shape': ['MSM', 'SIS', 'MSM'], 'key': {'M': 'moonsilver_ingot', 'S': 'steel_ingot', 'I': 'iron_block'}, 'h': 3, 'w': 3, 'shipLevel': 3},
              {'out': 'keel_kit_mk3', 'n': 1, 'shape': ['BMB', 'MKM', 'BMB'], 'key': {'B': 'sunbrass_ingot', 'M': 'moonsilver_ingot', 'K': 'keel_kit_mk2'}, 'h': 3, 'w': 3, 'shipLevel': 5},
              {'out': 'ship_wrench', 'n': 1, 'shape': [' C ', ' IC', 'I  '], 'key': {'C': 'copper_ingot', 'I': 'iron_ingot'}, 'h': 3, 'w': 3, 'shipLevel': 0},
              {'out': 'ore_scanner', 'n': 1, 'shape': ['GAG', 'CRC', 'CIC'], 'key': {'G': 'glass_pane', 'A': 'amethyst_shard', 'C': 'copper_ingot', 'R': 'redstone', 'I': 'iron_ingot'}, 'h': 3, 'w': 3, 'shipLevel': 1},
              {'out': 'ship_keel', 'n': 1, 'shape': ['SSS', 'SBS', 'SSS'], 'key': {'S': 'steel_ingot', 'B': 'iron_block'}, 'h': 3, 'w': 3, 'shipLevel': 7},
              {'out': 'hull_welder', 'n': 1, 'shape': ['  M', 'IC ', 'II '], 'key': {'M': 'magma_cream', 'I': 'iron_ingot', 'C': 'copper_ingot'}, 'h': 3, 'w': 3, 'shipLevel': 3}]:
        r.update({'idx': idx, 'keel': True, 'fabricator': True}); idx += 1; rs.append(r)
    (d / 'recipes.json').write_text(json.dumps(rj, separators=(',', ':'), ensure_ascii=False))
    (d / 'items.json').write_text(json.dumps(items, separators=(',', ':'), ensure_ascii=False))
    print('space_keels: the keel kits')

if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'data')
