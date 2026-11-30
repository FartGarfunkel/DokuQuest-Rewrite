#!/usr/bin/env python3
"""tools/port/smith_hammer.py — the smith's hammer can be made (idempotent; data_patches.py runs it): a heavy iron head on a
haft at the crafting table, five iron ingots and two sticks, in every way of playing. It had no recipe at all.

  python3 tools/port/smith_hammer.py [data]"""
import json, pathlib, sys

def main(d):
    d = pathlib.Path(d)
    data = json.loads((d / 'recipes.json').read_text())
    rs = data['recipes']
    rs[:] = [r for r in rs if not (isinstance(r, dict) and r.get('out') == 'smith_hammer')]
    idx = max(r.get('idx', 0) for r in rs if isinstance(r, dict)) + 1
    rs.append({'out': 'smith_hammer', 'n': 1, 'shape': ['III', 'ISI', ' S '], 'key': {'I': 'iron_ingot', 'S': 'stick'},
               'group': 'tools', 'idx': idx, 'h': 3, 'w': 3})
    (d / 'recipes.json').write_text(json.dumps(data, separators=(',', ':'), ensure_ascii=False))
    print('smith_hammer: a recipe')

if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'data')
