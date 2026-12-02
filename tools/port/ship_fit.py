#!/usr/bin/env python3
"""tools/port/ship_fit.py — the ship's fittings fitted to its rooms (the owner, 2026-12-02): the maintenance bench's top at a
standing worker's height over its cell, so its collision box is the whole cell (tools/port/ship_fittings.py holds the same
box; this patches only it, so the recipes keep their order). Idempotent; run alone on data/:

  python3 tools/port/ship_fit.py [data]"""
import json, pathlib, sys

SHAPES = {
    'sk_maint_bench_box': [{'b': [0, 0, 1, 16, 16, 15], 'side': 'sk_metal_light', 'end': 'sk_metal_light'}],
}

def main(d):
    sp = pathlib.Path(d) / 'shapes.json'; sj = json.loads(sp.read_text())
    for k, v in SHAPES.items(): sj['shapes'][k] = v
    sp.write_text(json.dumps(sj, indent=1))
    print('ship_fit: %d shapes' % len(SHAPES))

if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'data')
