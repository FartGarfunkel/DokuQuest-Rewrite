#!/usr/bin/env python3
"""tools/port/space_electronics.py — electronics for the ship's systems (docs/research/GAP_REPORT.md 4.3): copper wire, the
circuit board, the logic core and the copper coil, made at a crafting table from home materials; the ship's machines and
tools are made with them (the computer, the life support unit, the ore scanner, the redstone port, the signal booster, the
packs). Pictures: tools/port/space_tiles.py (the coil and the core use the space kit's models). Runs after the other space
patches whose recipes it changes. Idempotent; data_patches.py runs it.

  python3 tools/port/space_electronics.py [data]"""
import json, pathlib, sys

PARTS = [
    ('copper_wire', 'Copper Wire', 'Drawn from a copper ingot. Circuit boards and coils are made with it.', None),
    ('circuit_board', 'Circuit Board', "Copper traces on a fired board. The ship's machines are made with it.", None),
    ('logic_core', 'Logic Core', 'A board, gold and quartz: the thinking part of a computer.', 'core'),
    ('copper_coil', 'Copper Coil', 'Wire wound on iron. Packs and thrusters are made with it.', 'coil'),
]
# what the machines are made with now: recipe out -> the ingredient letters changed
SWAPS = {
    'ship_computer': {'shape': ['IBI', 'ILI', 'III'], 'key': {'I': 'iron_ingot', 'B': 'circuit_board', 'L': 'logic_core'}},
    'life_support': {'shape': ['IGI', 'BCB', 'IGI'], 'key': {'I': 'iron_ingot', 'G': 'glass', 'B': 'circuit_board', 'C': 'copper_block'}},
    'ore_scanner': {'shape': ['GAG', 'CBC', 'CIC'], 'key': {'G': 'glass_pane', 'A': 'amethyst_shard', 'C': 'copper_ingot', 'B': 'circuit_board', 'I': 'iron_ingot'}},
    'redstone_port': {'shape': ['RTR', 'IBI'], 'key': {'R': 'redstone', 'T': 'redstone_torch', 'I': 'iron_ingot', 'B': 'circuit_board'}},
    'mod_signal_booster': {'shape': [' A ', 'CBC', 'CGC'], 'key': {'A': 'amethyst_shard', 'C': 'copper_ingot', 'B': 'circuit_board', 'G': 'glowstone_dust'}},
    'jetpack': {'shape': ['IKI', 'IRI', 'P P'], 'key': {'I': 'iron_ingot', 'K': 'copper_coil', 'R': 'redstone', 'P': 'pack_canister'}},
    'thruster_pack': {'shape': ['KIK', 'RGR', 'KIK'], 'key': {'I': 'iron_ingot', 'K': 'copper_coil', 'R': 'redstone', 'G': 'gold_ingot'}},
}

def main(d):
    d = pathlib.Path(d)
    items = json.loads((d / 'items.json').read_text())
    for key, name, desc, model in PARTS:
        it = {'key': key, 'name': name, 'maxStack': 64, 'icon': key, 'desc': desc}
        if model: it['spaceModel'] = model
        items[key] = it
    rj = json.loads((d / 'recipes.json').read_text()); rs = rj['recipes']
    rs[:] = [r for r in rs if not (isinstance(r, dict) and r.get('electronics'))]
    idx = max(r.get('idx', 0) for r in rs if isinstance(r, dict)) + 1
    for r in [{'out': 'copper_wire', 'n': 4, 'items': ['copper_ingot'], 'h': 1, 'w': 1},
              {'out': 'circuit_board', 'n': 1, 'shape': ['WRW', 'RBR'], 'key': {'W': 'copper_wire', 'R': 'redstone', 'B': 'brick'}, 'h': 2, 'w': 3},
              {'out': 'logic_core', 'n': 1, 'shape': ['QGQ', ' B '], 'key': {'Q': 'quartz', 'G': 'gold_ingot', 'B': 'circuit_board'}, 'h': 2, 'w': 3},
              {'out': 'copper_coil', 'n': 1, 'shape': ['WWW', 'WIW', 'WWW'], 'key': {'W': 'copper_wire', 'I': 'iron_ingot'}, 'h': 3, 'w': 3}]:
        r.update({'idx': idx, 'electronics': True, 'group': 'misc'}); idx += 1; rs.append(r)
    for r in rs:
        if isinstance(r, dict) and r.get('out') in SWAPS and not r.get('electronics'):
            sw = SWAPS[r['out']]; r['shape'] = sw['shape']; r['key'] = sw['key']; r['h'] = len(sw['shape']); r['w'] = max(len(x) for x in sw['shape'])
    (d / 'recipes.json').write_text(json.dumps(rj, separators=(',', ':'), ensure_ascii=False))
    (d / 'items.json').write_text(json.dumps(items, separators=(',', ':'), ensure_ascii=False))
    print('space_electronics: %d parts, %d machines made with them' % (len(PARTS), len(SWAPS)))

if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'data')
