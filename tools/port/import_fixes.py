#!/usr/bin/env python3
"""tools/port/import_fixes.py — fixes to the creature import's own art (data/local_models/beasts.json) where the import
lost it. The flutter (a little flying flowering bush with orange eyes): its body's picture was a cut-out one, and its
clear texels came through as black voxels, so it was a black box. Its body is painted again in the DokuQuest Base pack's
hand from its nearest neighbour there, the flowering azalea's leaves (the leaves where they have them, the azalea's own
green under them), its eyes kept. Idempotent: run alone on data/ (the import tool writes the file afresh: run it after).
  python3 tools/port/import_fixes.py data
"""
import json, pathlib, sys
from PIL import Image

def main(d):
    d = pathlib.Path(d)
    f = d / 'local_models' / 'beasts.json'
    j = json.loads(f.read_text())
    tex = d / 'resourcepacks' / 'DokuQuest Base' / 'assets' / 'minecraft' / 'textures' / 'block'
    flower = Image.open(tex / 'flowering_azalea_leaves.png').convert('RGBA'); leaf = Image.open(tex / 'azalea_leaves.png').convert('RGBA')
    m = j['models'].get('flutter')
    if not m: print('import_fixes: no flutter'); return
    body = next(p for p in m['parts'] if p['name'] == 'body')
    nx, ny, nz = body['vox']['n']
    W, H = flower.size
    def colour(s, t):   # (s, t 0..1 across a face)
        for im in (flower, leaf):
            r, g, b, a = im.getpixel((min(W - 1, int(s * W)), min(H - 1, int(t * H))))
            if a >= 128: return (r << 16) | (g << 8) | b
        return (58 << 16) | (84 << 8) | 38
    cells = []
    for z in range(nz):
        for y in range(ny):
            for x in range(nx):
                if y == ny - 1: c = colour((x + 0.5) / nx, (z + 0.5) / nz)
                elif x in (0, nx - 1): c = colour((z + 0.5) / nz, 1 - (y + 0.5) / ny)
                elif z in (0, nz - 1): c = colour((x + 0.5) / nx, 1 - (y + 0.5) / ny)
                elif y == 0: c = colour((x + 0.5) / nx, (z + 0.5) / nz)
                else: c = (46 << 16) | (66 << 8) | 30   # (inside: the leaves' shade)
                cells.append([x, y, z, 1, 1, 1, c])
    body['vox']['c'] = cells
    f.write_text(json.dumps(j, separators=(', ', ': '), ensure_ascii=False))
    print('import_fixes: the flutter\'s body painted from the flowering azalea (%d voxels)' % len(cells))

if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'data')
