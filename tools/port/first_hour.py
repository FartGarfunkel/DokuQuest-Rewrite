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


# the guardians' weak points and armour (sim/guardian_fight.cpp guardianPartShare; the creatures notes' 5.6 "parts"): where a
# blow lands on its sculpted body (tools/port/guardian_bodies.py's parts; "name*" every part so named). The weak point is
# what its weak window bares (the Maw's gullet between its four jaws, the Mother's belly sac, the Titan's vents and core,
# the Bloom's heart, the Choir's heart between its halves, the Colossus's heart behind its ribs, the Stalker's lure, the
# Engine's core behind its shutters, his crown); its plates and shell take a quarter
PARTS = {
    'dune_maw': {'throat': 2.5, 'head': 0.5, 'seg9': 0.25, 'seg10': 0.25},
    'hollow_mother': {'sac': 2.5, 'thorax': 0.5, 'sleg*': 0.25, 'sshin*': 0.25},
    'forge_titan': {'vent*': 2.5, 'core': 2.5, 'lid*': 0.25, 'chest*': 0.25, 'fore*': 0.5},
    'swarm_mother': {'brood': 2.0, 'abdomen': 1.5, 'wing*': 0.5},
    'bloom_queen': {'core': 2.5, 'pet*': 0.25, 'ten*': 0.5},
    'geode_choir': {'core': 2.5, 'shell*': 0.25, 'shard*': 0.5},
    'pale_colossus': {'core': 2.5, 'rib*': 0.25, 'pad*': 0.5},
    'lantern_stalker': {'lure': 2.5, 'leg*': 0.5, 'shin*': 0.5},
    'starheart_engine': {'core': 2.5, 'shut*': 0.25, 'chest': 0.5, 'pack': 0.5},
    'rift_crowned': {'crown': 2.0, 'head': 1.5, 'cape': 0.5, 'skirt*': 0.5},
}


PIRATES = {'hitOdds': 0.5, 'faultEvery': 8}
# a world's own boss (far_life.py's "boss": its bite as a share of a huge creature's, by its world's danger tier): 2.2 had
# felled a player standing still in ~10 s from the second band on; its health (2.5 shares) stays
FAR_BOSS = {'damage': 0.8}

# the guardians' blows against the gear of their step (tools/test_fight_balance.cpp: a player who stands still lasts long
# enough to read the tells and fire back; one who keeps firing beats it in a minute or two). Their health stays
# fragments.py's; only their bite is set here, as {guardian: damage}
GUARD_DAMAGE = {   # (was 8, 9, 8, 7, 10, 6, 11, 12, 13, 9: a player standing still fell in 7-19 s, the Maw's in ~10)
    'dune_maw': 3.5, 'hollow_mother': 3.0, 'forge_titan': 2.0, 'swarm_mother': 3.0, 'bloom_queen': 8.0,
    'geode_choir': 2.6, 'pale_colossus': 4.0, 'lantern_stalker': 3.8, 'starheart_engine': 5.0, 'rift_crowned': 4.5}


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
    p = d / 'mobs.json'
    mobs = json.loads(p.read_text())
    for k, parts in PARTS.items():
        if k in mobs and isinstance(mobs[k].get('guardianFight'), dict): mobs[k]['guardianFight']['parts'] = parts
    for k, dmg in GUARD_DAMAGE.items():
        if k in mobs: mobs[k]['damage'] = dmg
    p.write_text(json.dumps(mobs, separators=(',', ':'), ensure_ascii=False))
    p = d / 'space' / 'far_life.json'
    fl = json.loads(p.read_text())
    fl['boss'].update(FAR_BOSS)
    p.write_text(json.dumps(fl, indent=1, ensure_ascii=False) + '\n')
    # the pirates (space_places.py's raid): their hits on the hull land half the time and a fault comes every eighth, so
    # three raiders take ten seconds or more to make the first (time to get out through the airlock and fire back)
    p = d / 'space' / 'space_places.json'
    sp = json.loads(p.read_text())
    sp['pirates'].update(PIRATES)
    p.write_text(json.dumps(sp, indent=1, ensure_ascii=False) + '\n')
    print('first_hour: landing seams on', ', '.join(LANDING), '·', len(DESC), 'descriptions')


if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'data')
