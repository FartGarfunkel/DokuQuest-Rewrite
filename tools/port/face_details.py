#!/usr/bin/env python3
"""tools/port/face_details.py — faces for animals whose pictures don't give them one in every pack (idempotent; run after
mob_variants.py): a rabbit's eyes, dark beads on the sides of its head, and its pink nose at the end of its muzzle (a pack
laid out otherwise left a rabbit's or a jackalope's face a dark smudge). Our own design.

  python3 tools/port/face_details.py [data]"""
import json, pathlib, sys

d = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else 'data')
models = json.loads((d / 'models.json').read_text())

def part(name, parent, at, box, tex):
    return {'name': name, 'parent': parent, 'at': at, 'box': box, 'tex': tex,
            'pivot': [round(v / 16, 6) for v in at], 'min': [round(v / 16, 6) for v in box[:3]], 'max': [round(v / 16, 6) for v in box[3:]]}

done = 0
for key, m in models.items():
    if not (key == 'rabbit' or key.startswith('rabbit_') or key == 'aerbunny' or key.startswith('aerbunny_')): continue
    parts = [p for p in m['parts'] if p['name'] not in ('eyeL', 'eyeR', 'nose')]
    head = next((p for p in parts if p['name'] == 'head'), None)
    if not head: continue
    x0, y0, z0, x1, y1, z1 = head['box']
    hx, cy, depth = (x1 - x0) / 2, (y0 + y1) / 2, z1 - z0
    ey, ez = cy + 0.25 * (y1 - y0) / 2, z0 + 0.35 * depth
    parts.append(part('eyeL', 'head', [x0 + 0.05, ey, ez], [-0.12, -0.4, -0.42, 0.12, 0.4, 0.42], 'black_concrete'))
    parts.append(part('eyeR', 'head', [x1 - 0.05, ey, ez], [-0.12, -0.4, -0.42, 0.12, 0.4, 0.42], 'black_concrete'))
    parts.append(part('nose', 'head', [0, cy - 0.2 * (y1 - y0) / 2, z0 + 0.05], [-0.5, -0.35, -0.16, 0.5, 0.35, 0.05], 'pink_wool'))
    m['parts'] = parts
    done += 1
(d / 'models.json').write_text(json.dumps(models, separators=(',', ':'), ensure_ascii=False))
print('face_details: %d models' % done)
