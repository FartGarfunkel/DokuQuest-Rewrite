#!/usr/bin/env python3
"""tools/port/ship_decks.py — the cell a ship's decks are joined by (the corvette builder's grid: a room on another's roof,
src/sim/ship_modules.h ShipBranch): the holo-tube, a column of light you climb through from one deck to the next. Like the
hull's own cells (tools/port/ship_kit.py sk_hull_cell) it's never drawn (the rooms' meshes draw the tube's glow), but it
isn't solid: you stand in it and climb it as a ladder, and it gives a little light. Adds to data/blocks.json (no items: it's
laid with the room).

  sk_holo_tube   the holo-tube's cell

Idempotent (made again from sk_hull_cell, keeping its id once it has one): run it alone on data/ (then ninja copies data/
next to the game).

  python3 tools/port/ship_decks.py [data]"""
import json, pathlib, sys

def main(d):
    path = pathlib.Path(d) / 'blocks.json'
    data = json.loads(path.read_text())
    blocks = data['blocks']
    keys = {b['key']: i for i, b in enumerate(blocks)}
    if 'sk_hull_cell' not in keys: raise SystemExit('ship_decks: no sk_hull_cell in %s (run tools/port/ship_kit.py first)' % path)
    b = dict(blocks[keys['sk_hull_cell']], key='sk_holo_tube', name='Holo-tube', solid=False, opaque=False, lightAtt=0, light=6, climb=True)
    b.pop('skinSolid', None)
    if 'sk_holo_tube' in keys: b['id'] = blocks[keys['sk_holo_tube']]['id']; blocks[keys['sk_holo_tube']] = b
    else: b['id'] = max(x['id'] for x in blocks) + 1; blocks.append(b)
    path.write_text(json.dumps(data, separators=(',', ':')))
    print('ship_decks: the holo-tube cell')

if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'data')
