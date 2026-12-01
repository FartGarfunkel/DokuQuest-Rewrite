#!/usr/bin/env python3
"""tools/port/space_far.py — what the stars past the home system bring (gen/space_systems.cpp makes their worlds from
data/space/archetypes.json): nebulite, a violet-blue crystal only the far ring's worlds carry, its ore and shard; the
Starborn suit (Mk 5) made from the Deepfarer with nebulite and sunbrass; the jump coil's repair open (it wants the Star
Chart from the Moon's observatory). Pictures: tools/port/space_tiles.py. Idempotent; data_patches.py runs it.

  python3 tools/port/space_far.py [data]"""
import json, pathlib, sys

def main(d):
    d = pathlib.Path(d)
    bj = json.loads((d / 'blocks.json').read_text()); items = json.loads((d / 'items.json').read_text())
    bkeys = {b['key']: b for b in bj['blocks'] if isinstance(b, dict)}
    base = bkeys['diamond_ore']
    b = dict(base); b.update({'key': 'nebulite_ore', 'name': 'Nebulite Ore', 'tex': 'nebulite_ore', 'drop': 'nebulite_shard', 'dropCount': [1, 2], 'tier': 4, 'light': 7, 'xp': 8, 'sound': 'glass'})
    for k in ('family', 'base', 'f6'): b.pop(k, None)
    if 'nebulite_ore' in bkeys: b['id'] = bkeys['nebulite_ore']['id']; bj['blocks'][b['id']] = b
    else:
        b['id'] = len(bj['blocks']); bj['blocks'].append(b)
        while len(bj['faces']) < b['id']: bj['faces'].append([0] * 6)
        bj['faces'].append(list(bj['faces'][base['id']]))
    items['nebulite_ore'] = {'key': 'nebulite_ore', 'name': 'Nebulite Ore', 'maxStack': 64, 'icon': 'block:nebulite_ore', 'block': 'nebulite_ore'}
    items['nebulite_shard'] = {'key': 'nebulite_shard', 'name': 'Nebulite Shard', 'maxStack': 64, 'icon': 'nebulite_shard', 'rarity': 'epic', 'light': 6,
                               'desc': 'A violet-blue crystal from the worlds of the far stars. The Starborn suit is made with it.'}
    rj = json.loads((d / 'recipes.json').read_text()); rs = rj['recipes']
    rs[:] = [r for r in rs if not (isinstance(r, dict) and r.get('far'))]
    idx = max(r.get('idx', 0) for r in rs if isinstance(r, dict)) + 1
    a, bb, prev, nxt = 'nebulite_shard', 'sunbrass_ingot', 'deepfarer', 'starborn'
    for r in [{'out': nxt + '_helmet', 'shape': [' A ', 'AHA', ' B '], 'key': {'A': a, 'B': bb, 'H': prev + '_helmet'}, 'h': 3, 'w': 3},
              {'out': nxt + '_suit', 'shape': ['ABA', 'AHA', 'ABA'], 'key': {'A': a, 'B': bb, 'H': prev + '_suit'}, 'h': 3, 'w': 3},
              {'out': nxt + '_boots', 'shape': ['AHA', 'B B'], 'key': {'A': a, 'B': bb, 'H': prev + '_boots'}, 'h': 2, 'w': 3}]:
        r.update({'n': 1, 'idx': idx, 'far': True, 'shipLevel': 7, 'fabricator': True, 'group': 'armor'}); idx += 1; rs.append(r)
    p = d / 'space' / 'repairs.json'; rp = json.loads(p.read_text())
    for x in rp['repairs']:
        if x.get('key') == 'jump': x.pop('locked', None); x['unlocks'] = 'Jumps to the stars past the home system (the navigation table lists them).'
    p.write_text(json.dumps(rp, indent=1, ensure_ascii=False) + '\n')
    (d / 'blocks.json').write_text(json.dumps(bj, separators=(',', ':'), ensure_ascii=False))
    (d / 'recipes.json').write_text(json.dumps(rj, separators=(',', ':'), ensure_ascii=False))
    (d / 'items.json').write_text(json.dumps(items, separators=(',', ':'), ensure_ascii=False))
    print('space_far: nebulite, the Starborn suit, the jump coil open')

if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'data')
