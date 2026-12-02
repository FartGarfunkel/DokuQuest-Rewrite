#!/usr/bin/env python3
"""tools/port/waystones_net.py — the waystones as the universe's network (sim/way_net.h): every waystone in every realm is a
place you can step to through a gate with a live window. Changes:

  blocks   waystone, waystone_upper   drawn as the low-poly standing stone (assets/prop_way.cpp: "lowpoly"), turned to face
                                       whoever sets it down ("facingModel"); the item is the whole stone ("lowpolyItem")
  items    waystone                   its words: the network, the gate, one to a base
  recipes  waystone at the fabricator: four metal plates, two carbon weaves and three salt crystals (the reference's base
           teleporter: 4 metal plating, 2 carbon nanotubes, 40 sodium; our salt at about a tenth). The old stone-brick recipe
           at a crafting table stays.

Idempotent: run it alone on data/ (then ninja copies data/ next to the game).

  python3 tools/port/waystones_net.py [data]"""
import json, pathlib, sys


def main(data):
    d = pathlib.Path(data)
    bj = json.loads((d / 'blocks.json').read_text())
    n = 0
    for b in bj['blocks']:
        if not isinstance(b, dict): continue
        if b.get('key') == 'waystone':
            b.update({'lowpoly': 'waystone', 'lowpolyItem': 'waystone_item', 'facingModel': True}); n += 1
        elif b.get('key') == 'waystone_upper':
            b.update({'lowpoly': 'waystone_top', 'facingModel': True}); n += 1
    assert n == 2, 'the waystone blocks'
    (d / 'blocks.json').write_text(json.dumps(bj, separators=(',', ':'), ensure_ascii=False))

    items = json.loads((d / 'items.json').read_text())
    items['waystone']['desc'] = ("A standing stone with an address ring. Touch its holo to open a gate beside it to any other waystone you "
                                 "know, on any world, station or ship, and walk through. Yours the moment you set it down; a station's once "
                                 "you've been aboard; any other once you've touched it. One to a base. A hop across one land costs a level "
                                 "or two of experience by how far; to another world it's free.")
    (d / 'items.json').write_text(json.dumps(items, separators=(',', ':'), ensure_ascii=False))

    rj = json.loads((d / 'recipes.json').read_text()); rs = rj['recipes']
    rs[:] = [r for r in rs if not (isinstance(r, dict) and r.get('wayNet'))]
    idx = max(r.get('idx', 0) for r in rs if isinstance(r, dict)) + 1
    rs.append({'out': 'waystone', 'n': 1, 'shape': ['PCP', 'SSS', 'PCP'], 'key': {'P': 'metal_plating', 'C': 'carbon_weave', 'S': 'salt_crystal'},
               'h': 3, 'w': 3, 'idx': idx, 'wayNet': True, 'itemsSpace': True, 'fabricator': True, 'group': 'misc'})
    (d / 'recipes.json').write_text(json.dumps(rj, separators=(',', ':'), ensure_ascii=False))
    print('waystones_net: the waystone low-poly and facing, its words, its fabricator recipe')


if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'data')
