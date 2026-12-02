#!/usr/bin/env python3
"""tools/port/ship_lamp_cells.py — the lamps of a ship module drawn as one low-poly mesh inside and out (src/gen/module_shape.h:
its room's walls and ceiling are the mesh, under them only invisible cells). A lamp there is a cell in the ceiling's row like
the hull cells round it (tools/port/ship_kit.py sk_hull_cell: never drawn, solid, light-tight, fixed), but giving light, lit
or dark (the ship's lamps, dark until the breaker is thrown: src/sim/ship.cpp); the module's mesh draws the light run down
its ceiling. Adds to data/blocks.json (no items: the module is changed by changing modules):

  sk_lamp_cell       a lamp cell, lit (the ceiling light panel's warm light)
  sk_lamp_cell_off   the same, dark

Idempotent (each block made again from sk_hull_cell, keeping its id once it has one): run it alone on data/ (then ninja copies
data/ next to the game).

  python3 tools/port/ship_lamp_cells.py [data]"""
import json, pathlib, sys

LAMPS = {'sk_lamp_cell': ('Lamp Cell', 9), 'sk_lamp_cell_off': ('Lamp Cell (dark)', 0)}

def main(d):
    path = pathlib.Path(d) / 'blocks.json'
    data = json.loads(path.read_text())
    blocks = data['blocks']
    keys = {b['key']: i for i, b in enumerate(blocks)}
    if 'sk_hull_cell' not in keys: raise SystemExit('ship_lamp_cells: no sk_hull_cell in %s (run tools/port/ship_kit.py first)' % path)
    base = blocks[keys['sk_hull_cell']]
    lit = next((b for b in blocks if b['key'] == 'sk_ceiling_light'), None)
    for key, (name, light) in LAMPS.items():
        b = dict(base, key=key, name=name, light=light)
        if lit and light: b['lightColor'] = lit['lightColor'] if 'lightColor' in lit else b.get('lightColor')
        if b.get('lightColor') is None: b.pop('lightColor', None)
        if key in keys: b['id'] = blocks[keys[key]]['id']; blocks[keys[key]] = b
        else: b['id'] = max(x['id'] for x in blocks) + 1; blocks.append(b); keys[key] = len(blocks) - 1
    path.write_text(json.dumps(data, separators=(',', ':')))
    print('ship_lamp_cells: %d lamp cells' % len(LAMPS))

if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'data')
