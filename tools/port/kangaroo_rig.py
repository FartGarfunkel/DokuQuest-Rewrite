#!/usr/bin/env python3
"""tools/port/kangaroo_rig.py — the kangaroo's own rig (idempotent; run after new_mobs.py, which keeps it: own_rig). Our own
design: it stands up, its body leaning forward over big hind legs that end in long flat feet, a small head held level with
a muzzle and tall ears, short arms held in front of the chest, and a long thick tail drooping to the ground behind as a
third leg. Its legs are the quad rig's (the hind ones thighs with the feet as their shins, the arms the front legs), so it
walks, hops (a hopper: both hind legs together, sim/creature_rig.cpp) and is shaped (assets/creature_lowpoly_quads.cpp)
as the others are. Its pictures: its fur (new_mobs.py's), the end of its muzzle drawn here (a dark nose), its eyes small dark beads on the
sides of its head.

  python3 tools/port/kangaroo_rig.py [data]"""
import json, pathlib, sys
from PIL import Image

d = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else 'data')
models = json.loads((d / 'models.json').read_text())
mobs = json.loads((d / 'mobs.json').read_text())
tj = json.loads((d / 'tiles.json').read_text())
m = models['kangaroo']
FUR, NOSE, DARK = 'kangaroo_fur', 'kangaroo_nose', 'black_concrete'

# the end of its muzzle: its fur, a dark nose across the top half with two nostrils (our own picture), the mouth's line
fur = Image.open(d / tj['files'][tj['names'][FUR]]).convert('RGBA').resize((32, 32), Image.NEAREST)
nose = fur.copy(); px = nose.load()
for y in range(32):
    for x in range(32):
        r, g, b, a = px[x, y]
        if 10 <= x <= 21 and 3 <= y <= 12 and not (y >= 10 and (x <= 11 or x >= 20)):
            k = 0.28 + 0.05 * ((x * 5 + y * 3) % 3)
            px[x, y] = (int(r * k), int(g * k), int(b * k), a)
        if (y in (7, 8) and x in (12, 13, 18, 19)): px[x, y] = (14, 10, 8, a)
        if y == 24 and 12 <= x <= 19: px[x, y] = (int(r * 0.45), int(g * 0.45), int(b * 0.45), a)
rel = 'textures/entity/new_mobs/%s.png' % NOSE
nose.save(d / rel)
if NOSE not in tj['names']:
    tj['names'][NOSE] = tj['count']; tj['files'].append(rel); tj['res'].append(32); tj['count'] += 1

# (name, parent, at: model pixels, its parent's pivot the origin, box about it, extra fields)
PARTS = [
    ('body', None, [0, 4.4, 0.4], [-1.6, -1.6, -1.5, 1.6, 2.6, 1.5], dict(role='qbody', rest=[-0.3, 0, 0])),
    ('head', 'body', [0, 2.5, -0.5], [-0.85, -0.6, -2.4, 0.85, 1.0, 0.4], dict(role='qhead', limb='head', rest=[0.3, 0, 0], tex={'all': FUR, 'front': NOSE})),
    ('eyeL', 'head', [-0.84, 0.45, -1.15], [-0.1, -0.16, -0.2, 0.1, 0.16, 0.2], dict(tex=DARK)),
    ('eyeR', 'head', [0.84, 0.45, -1.15], [-0.1, -0.16, -0.2, 0.1, 0.16, 0.2], dict(tex=DARK)),
    ('earL', 'head', [-0.45, 0.9, -0.1], [-0.35, 0, -0.2, 0.35, 1.8, 0.2], dict(role='ear', rest=[-0.15, 0, -0.18])),
    ('earR', 'head', [0.45, 0.9, -0.1], [-0.35, 0, -0.2, 0.35, 1.8, 0.2], dict(role='ear', rest=[-0.15, 0, 0.18])),
    ('legFR', None, [0.9, 5.6, -1.5], [-0.3, -1.9, -0.3, 0.3, 0, 0.3], dict(role='qleg', front=True, side=1, limb='legFR', rest=[-0.4, 0, 0])),
    ('legFL', None, [-0.9, 5.6, -1.5], [-0.3, -1.9, -0.3, 0.3, 0, 0.3], dict(role='qleg', front=True, side=-1, limb='legFL', rest=[-0.4, 0, 0])),
    # (the haunches slope forward from the hip to the knee; the feet turned back level on the ground)
    ('legBR', None, [1.25, 3.2, 0.7], [-0.85, -2.9, -1.5, 0.85, 0.6, 1.2], dict(role='qleg', front=False, side=1, limb='legBR', rest=[0.45, 0, 0])),
    ('legBL', None, [-1.25, 3.2, 0.7], [-0.85, -2.9, -1.5, 0.85, 0.6, 1.2], dict(role='qleg', front=False, side=-1, limb='legBL', rest=[0.45, 0, 0])),
    ('shinBR', 'legBR', [0, -2.7, 0.6], [-0.4, -0.5, -3.1, 0.4, 0, 0.5], dict(role='qshin', limb='legBR', rest=[-0.45, 0, 0])),
    ('shinBL', 'legBL', [0, -2.7, 0.6], [-0.4, -0.5, -3.1, 0.4, 0, 0.5], dict(role='qshin', limb='legBL', rest=[-0.45, 0, 0])),
    ('tail', 'body', [0, -1.4, 1.4], [-0.7, -0.7, 0, 0.7, 0.7, 5.4], dict(role='tail', limb='tail', rest=[0.9, 0, 0])),
]
parts = []
for name, parent, at, box, extra in PARTS:
    p = {'name': name, 'parent': parent, 'at': at, 'box': box, 'tex': FUR}
    p.update(extra)
    p['pivot'] = [round(v / 16, 6) for v in at]
    p['min'] = [round(v / 16, 6) for v in box[:3]]
    p['max'] = [round(v / 16, 6) for v in box[3:]]
    parts.append(p)
m['parts'] = parts
m.update(scale=3.4, gallop=False, bodyY=4.4, bodyLen=4.2, legH=3.0, height=9.7)   # (about a block and a half stood up)
models['kangaroo'] = m
mobs['kangaroo']['w'] = 0.55
mobs['kangaroo']['h'] = 1.6
(d / 'models.json').write_text(json.dumps(models, separators=(',', ':'), ensure_ascii=False))
(d / 'mobs.json').write_text(json.dumps(mobs, separators=(',', ':'), ensure_ascii=False))
(d / 'tiles.json').write_text(json.dumps(tj, separators=(',', ':')))
print('kangaroo: %d parts' % len(parts))
