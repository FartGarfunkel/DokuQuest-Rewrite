#!/usr/bin/env python3
"""tools/port/crates_open.py — every crate opens where it stands (the owner, 2026-12-01: "all the new crates ... need in world
immersion"; sim/prop_store.h): the ship kit's bulk crate was a plain cube that opened a screen; it becomes a low-poly prop
like the other crates (assets/prop_ship.cpp bulkCrate, in the kit's own bulk-crate panels), its lid cut from its model and
lifted by hand, its things lying on the tray inside. tools/port/ship_kit.py makes it the same way (its PROPS and its model).
Idempotent: run it alone on data/ (then ninja copies data/ next to the game).

  python3 tools/port/crates_open.py [data]"""
import json, pathlib, sys


def main(d):
    p = d / 'blocks.json'
    bj = json.loads(p.read_text())
    n = 0
    for b in bj['blocks']:
        if b.get('key') == 'sk_bulk_crate':
            b.update(render=6, opaque=False, lightAtt=0, facingModel=True, shape='sk_cargo_crate', lowpoly='bulk_crate')
            b.pop('shapeKind', None)
            n += 1
    if n != 1:
        sys.exit('crates_open: no sk_bulk_crate in blocks.json')
    p.write_text(json.dumps(bj, separators=(',', ':'), ensure_ascii=False))
    k = d / 'space' / 'ship_kit.json'   # (the kit's list: drawn from its model, as tools/test_ship_kit.cpp checks)
    kj = json.loads(k.read_text())
    for piece in kj['pieces']:
        if piece.get('key') == 'sk_bulk_crate': piece['model'] = 'sk_cargo_crate'
    k.write_text(json.dumps(kj, indent=1))
    print('crates_open: the bulk crate is a low-poly crate that opens where it stands')


if __name__ == '__main__':
    main(pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else 'data'))
