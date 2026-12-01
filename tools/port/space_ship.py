#!/usr/bin/env python3
"""tools/port/space_ship.py — the ship you start aboard (space, stage 2; sim/ship.cpp): its teleporter pad, which beams you
down to the world below, and the ship's beacon, carried to beam back up (idempotent; data_patches.py runs it).

  python3 tools/port/space_ship.py [data]"""
import json, pathlib, sys

def main(d):
    d = pathlib.Path(d)
    bj = json.loads((d / 'blocks.json').read_text())
    items = json.loads((d / 'items.json').read_text())
    bkeys = {b['key']: b for b in bj['blocks']}

    def block(key, base_key, upd):
        """a block like base_key with these changes (its faces the base's); already there: brought up to date in place"""
        b = dict(bkeys[base_key]); b.update(upd); b['key'] = key
        if key in bkeys:
            b['id'] = bkeys[key]['id']; bj['blocks'][b['id']] = b
        else:
            b['id'] = len(bj['blocks']); bj['blocks'].append(b)
            base_faces = bj['faces'][bkeys[base_key]['id']] if bkeys[base_key]['id'] < len(bj['faces']) else [0] * 6
            while len(bj['faces']) < b['id']: bj['faces'].append([0] * 6)
            bj['faces'].append(list(base_faces))
        bkeys[key] = b

    # the teleporter pad: a low glowing plate set in the deck (a slab of sea lantern); stood on and used, it beams you
    # down to the world below (sim/ship.cpp)
    block('teleporter_pad', 'sea_lantern', {'render': bkeys['smooth_stone_slab']['render'], 'shapeKind': 1, 'opaque': False, 'hardness': 5,
                                            'tool': 'pickaxe', 'tier': 1, 'drop': 'teleporter_pad', 'light': 11, 'name': 'Teleporter Pad',
                                            'teleporter': True})
    # (no slab family or base block: a block with those is carved from its base (world/carve_forms.cpp) and would be a
    #  half sea lantern, not a pad)
    for k in ('family', 'base'): bj['blocks'][bkeys['teleporter_pad']['id']].pop(k, None)
    items['teleporter_pad'] = {'key': 'teleporter_pad', 'name': 'Teleporter Pad', 'maxStack': 1, 'icon': 'block:teleporter_pad', 'block': 'teleporter_pad',
                               'desc': "Your ship's teleporter. Stand on it and use it to beam down to the world below."}
    # the breaker panel: the ship's main breaker, in the engine room's wall; thrown, the ship's power comes back
    block('breaker_panel', 'observer', {'name': 'Breaker Panel', 'drop': 'breaker_panel', 'hardness': 5, 'breakerPanel': True})
    items['breaker_panel'] = {'key': 'breaker_panel', 'name': 'Breaker Panel', 'maxStack': 1, 'icon': 'block:breaker_panel', 'block': 'breaker_panel',
                              'desc': "A ship's main breaker. Use it to throw the switch."}
    # the ship's beacon: carried on the ground, used, it beams you back up to your ship's pad
    items['ship_beacon'] = {'key': 'ship_beacon', 'name': "Ship's Beacon", 'maxStack': 1, 'icon': 'compass', 'shipBeacon': True, 'rarity': 'uncommon',
                            'desc': 'Keyed to your ship. Use it to beam back up to its teleporter pad.'}

    (d / 'blocks.json').write_text(json.dumps(bj, separators=(',', ':'), ensure_ascii=False))
    (d / 'items.json').write_text(json.dumps(items, separators=(',', ':'), ensure_ascii=False))
    print("space_ship: the teleporter pad and the ship's beacon")

if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'data')
