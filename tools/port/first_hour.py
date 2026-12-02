#!/usr/bin/env python3
"""tools/port/first_hour.py — the first hours' pace (the first-hour pass, 2026-12-02): the starting system's special
materials are had near each landing ground, the way the open-space reference seeds its opening.

The reference's opening sends you to the nearest deposit of what its first repair wants (its tutorial's first resource is
"the nearest terrain resource"), and its start puts the crash within 150-600 blocks and the shelter 500-1000. Ours had the
Moon's moonsilver, Rust's ferrospar and Brimstone's fire opal and ignium only deep in the rock (40-140 blocks down), so a
landing never showed the metal you came for. Each world now gets a few seams of its repair metals within a short walk of
the landing ground ("landing" in its card: gen/planet_gen.cpp landingDeposits), showing at the surface (the rarest just
under it) and a few blocks deep: enough for the repair it is the way to, with some over. The deep veins stay as they were.
WHICH materials the repairs use is unchanged.

Also: the descriptions that said a metal was only "deep under" its world now say a seam shows near the landing ground.

Idempotent. Run it alone on data/ after starting_system.py (which rewrites the cards):
  python3 tools/port/first_hour.py data
"""
import json, pathlib, sys

# per world: [block, how many seams, [nearest, farthest] blocks from the landing ground, the seam's half-width, how deep it
# runs, how far under the surface it starts]. The harsher the world, the smaller and the deeper (Brimstone's ignium starts
# two blocks down and is the smallest).
LANDING = {
    'moon': [
        {'block': 'moonsilver_ore', 'n': 3, 'r': [14, 54], 'size': 1.8, 'depth': 3, 'top': 0},   # (the drive: 6 ingots)
        {'block': 'moon_garnet_ore', 'n': 2, 'r': [12, 50], 'size': 1.3, 'depth': 2, 'top': 0},  # (the star lens)
        {'block': 'frost_fuel', 'n': 2, 'r': [18, 58], 'size': 1.4, 'depth': 2, 'top': 1},       # (coolant cells, fuel)
    ],
    'rust': [
        {'block': 'ferrospar_ore', 'n': 3, 'r': [14, 54], 'size': 1.8, 'depth': 3, 'top': 0},    # (the tank: 6 ingots)
        {'block': 'heliotite_ore', 'n': 2, 'r': [12, 50], 'size': 1.6, 'depth': 3, 'top': 0},    # (sunbrass, the star lens)
    ],
    'thane': [   # (on the landing island itself: the deck below cooks you)
        {'block': 'cloudgold_ore', 'n': 2, 'r': [3, 8], 'size': 1.5, 'depth': 3, 'top': 0},      # (the jump coil: 4 ingots)
    ],
    'brimstone': [
        {'block': 'fire_opal_ore', 'n': 2, 'r': [14, 52], 'size': 1.4, 'depth': 2, 'top': 0},    # (the jump coil: 2)
        {'block': 'ignium_ore', 'n': 2, 'r': [20, 60], 'size': 1.2, 'depth': 3, 'top': 2},       # (2 ignium cells)
    ],
}

DESC = {
    'moonsilver_ingot': "A light, bright metal from the Moon: a seam of it shows near the landing ground, and richer veins lie deep.",
    'raw_ferrospar': "Rust's ore, rust-red and heavy: a seam shows near the landing ground, more lies deep. Smelt it into a ferrospar ingot.",
    'ferrospar_ingot': "Hull-grade metal from Rust (a seam near the landing ground, more deep down): the ship's fuel tank is walled with it.",
    'fire_opal': "A stone with fire inside it, from Brimstone: a seam glints near the landing ground, more lies beside the lava.",
    'raw_ignium': "A green-glowing ore from Brimstone: a little lies a few blocks under the ground near the landing, the rest deep. It is warm in the hand and the suit ticks near it. Refine it into an ignium cell.",
}


def main(d):
    d = pathlib.Path(d)
    p = d / 'space' / 'bodies.json'
    j = json.loads(p.read_text())
    for k, seams in LANDING.items():
        j['bodies'][k]['land']['landing'] = seams
    if 'landing:' not in j['_doc']:
        j['_doc'] += (" landing: seams of the world's repair metals near its landing ground (tools/port/first_hour.py; "
                      "gen/planet_gen.cpp landingDeposits): n seams r blocks out, size their half-width, depth how deep they "
                      "run, top how far under the surface they start.")
    p.write_text(json.dumps(j, indent=1, ensure_ascii=False) + '\n')
    p = d / 'items.json'
    items = json.loads(p.read_text())
    for k, t in DESC.items():
        if k in items: items[k]['desc'] = t
    p.write_text(json.dumps(items, separators=(',', ':'), ensure_ascii=False))
    print('first_hour: landing seams on', ', '.join(LANDING), '·', len(DESC), 'descriptions')


if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'data')
