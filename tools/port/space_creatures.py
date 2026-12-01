#!/usr/bin/env python3
"""tools/port/space_creatures.py — the other worlds' own creatures (space, stage 4; docs/research/PLANETS_FUEL_TRAVEL_NOTES.md
7.2-7.4): kin of the home world's, changed by where they live (tinted, renamed, their ways a little different). Where each
lives and when: data/space/bodies.json "life" (sim/space_life.cpp spawns them). Idempotent; data_patches.py runs it.

  python3 tools/port/space_creatures.py [data]"""
import copy, json, pathlib, sys

KIN = [
    # (new key, from, label, tint [r, g, b, amount], changes)
    ('regolith_mite', 'stone_mite', 'a regolith mite', [0.72, 0.76, 0.84, 0.55], {}),
    ('rust_crawler', 'scorpion', 'a rust crawler', [0.82, 0.36, 0.16, 0.55], {'dayNeutral': True, 'variantDefs': []}),
    ('salt_hopper', 'armadillo', 'a salt hopper', [0.96, 0.93, 0.86, 0.5], {'variantDefs': [], 'farm': False, 'carry': 'pet'}),
    ('dust_devil', 'whirlwind', 'a dust devil', [0.82, 0.48, 0.3, 0.5], {}),
    # out in open space round the ship: drift jellies, gentle (no blast when they die, no fighting back)
    ('drift_jelly', 'hydrogen_jellyfish', 'a drift jelly', [0.55, 0.75, 1.0, 0.55], {'deathBlast': 0, 'retaliates': False, 'damage': 0, 'hostile': False,
                                                                                       'paintedNether': False, 'speed': 0.35, 'fly': 0.4, 'glows': 12}),
]

def main(d):
    p = pathlib.Path(d) / 'mobs.json'
    mobs = json.loads(p.read_text())
    for key, base, label, tint, changes in KIN:
        if base not in mobs: continue
        m = copy.deepcopy(mobs[base])
        m['label'] = label; m['tint'] = tint; m['spaceLife'] = True
        for k, v in changes.items():
            if v == [] and k == 'variantDefs': m.pop(k, None)
            else: m[k] = v
        mobs[key] = m
    p.write_text(json.dumps(mobs, separators=(',', ':'), ensure_ascii=False))
    print('space_creatures: %d kin' % len(KIN))

if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'data')
