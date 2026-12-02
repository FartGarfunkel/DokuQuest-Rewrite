#!/usr/bin/env python3
"""tools/port/fragments.py — the story's fragment trail (gen/trail.h, sim/trail.h): its guardians, the Rift Compass, the
colour drives, the arenas' stones. Writes into data/: mobs.json and models.json (the ten guardians: nine made with the
creature kit, tools/port/life_kit.py, on the bodies the game animates, in the Base pack's own skins turned to their worlds'
palettes; the tenth, the Rift-Crowned, is him), their pictures (textures/entity/, tiles.json, packmap.json), items.json
(the Rift Compass, the five drives), their pictures (textures/item/), recipes.json (the ship's fabricator makes them; a
drive only once a guardian has taught its pattern: "trailPlan"), blocks.json (the arena's rift-stone pillars and crystal
formations, low-poly decor like the worlds' own: render/mesh_decor.cpp), the Lunar Warden's drops (the Rift Compass).

Idempotent; run alone, after planet_life.py (it reuses the creature kit and the pack's pictures as that does):
  python3 tools/port/fragments.py [data]
then re-run items_lowpoly_goods.py and items_lowpoly_consumables.py, then creature_joins.py, and ninja copies data/ to build/.

The guardians (the boss kits of docs/research/CREATURES_AND_BOSSES_NOTES.md 5.6-5.7: their bodies, numbers and ways),
one for each step: 1 the Dune Maw, 2 the Hollow Mother, 3 the Forge Titan, 4 the Swarm Mother, 5 the Bloom Queen, 6 the
Geode Choir, 7 the Pale Colossus, 8 the Lantern Stalker, 9 the Starheart Engine, 10 the Rift-Crowned (at the Centre).
Each fights with the boss brains' styles (sim/boss_brains.cpp: data "bossKit"), calls a few of the far worlds' own
creatures, and falls once. Their health from the notes (solo; the arena adds 60% for each more player in it).

The drives: each opens a colour of star to the jump coil, paid with the metal of the colour before it (the open-space
reference's ladder: its drives cost the colour before's metal): the Ember Drive (red stars) heliotite, the amber stars'; the
Verdant Drive (green) rubrite, the red stars'; the Azure Drive (blue) verdite, the green stars'; the Violet Drive (violet)
azurine, the blue stars'; the Heart Drive (the Centre) violite, the violet stars', a starheart from the last band and rift
crystal. Every open-galaxy world carries its star's metal (data/space/planet_kinds.json resources.starMetal; the metals are
tools/port/items_space.py's, by colour in data/space/star_metals.json), so each is made from what the steps before it reach."""
import copy, json, pathlib, sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from starting_system import Pack, recolour
from tech_chips import paint as paint_chip
import life_kit as LK
import guardian_bodies as GB


def sp(key, plan, role, pal, seed, size, label, tier, **more):
    g = {'key': key, 'plan': plan, 'role': role, 'pal': pal, 'seed': seed, 'size': size, 'label': label, 'tier': tier}
    g.update(more); return g

# the guardians made with the kit: body plan, role, palette (kind of world, set), seed, size, label, danger tier; their
# health and blows (the notes'), their boss kit (style, shot, charge, leap, slam, servant, how many, fire)
def kit(style, shot='', charge=False, leap=False, slam=False, minion='', cap=0, fire=False):
    return {'style': style, 'shot': shot, 'charge': charge, 'leap': leap, 'slam': slam, 'minion': minion, 'cap': cap, 'fire': fire}
GUARDIANS = [
    (1, sp('dune_maw', 'serpent', 'ambusher', ('dust', 0), 9101, 13.0, 'the Dune Maw', 2, parts={'crest': 'horns', 'back': 'plates'}, pattern='stripes', eyes=2, glowEyes=True),
     450, 8, kit('brute', charge=True, slam=True, minion='rust_crawler', cap=3)),
    (2, sp('hollow_mother', 'sixer', 'hunter', ('frost', 1), 9102, 12.0, 'the Hollow Mother', 3, parts={'back': 'crystals', 'crest': 'feelers'}, crystal='rime_shard', eyes=4, glowEyes=True),
     650, 9, kit('brood', leap=True, minion='frost_weevil', cap=4)),
    (3, sp('forge_titan', 'brute', 'neutral', ('volcanic', 0), 9103, 2.8, 'the Forge Titan', 3, parts={'back': 'crystals', 'crest': 'horns', 'shoulders': 'crystals', 'core': 'crystals'}, crystal='fire_opal', glowEyes=True, eyes=1),
     520, 8, kit('brute', charge=True, slam=True, minion='ember_wisp', cap=2, fire=True)),
    (4, sp('swarm_mother', 'moth', 'blob', ('toxic', 0), 9104, 11.0, 'the Swarm Mother', 4, parts={'glow': True}, pattern='spots', eyes=4, glowEyes=True),
     500, 7, kit('brood', leap=True, minion='frost_weevil', cap=5)),
    (5, sp('bloom_queen', 'rooted', 'rooted', ('toxic', 1), 9105, 5.0, 'the Bloom Queen', 4, eyes=0),
     900, 10, kit('caster', shot='flask', minion='burst_bulb', cap=3)),
    (6, sp('geode_choir', 'floater', 'blob', ('crystal', 0), 9106, 7.0, 'the Geode Choir', 4, parts={'glow': True, 'back': 'crystals'}, crystal='amethyst_shard'),
     700, 6, kit('caster', shot='arcane', minion='prism_moth', cap=3)),
    (7, sp('pale_colossus', 'brute', 'neutral', ('radiation', 1), 9107, 3.2, 'the Pale Colossus', 5, parts={'back': 'crystals', 'shoulders': 'plates', 'core': 'crystals'}, crystal='glowstone_dust', glowEyes=True, eyes=1),
     1000, 11, kit('brute', charge=True, leap=True, slam=True, minion='glow_hound', cap=3)),
    (8, sp('lantern_stalker', 'stalker', 'stalker', ('toxic', 0), 9108, 5.0, 'the Lantern Stalker', 5, parts={'crest': 'feelers'}, pattern='stripes', glowEyes=True),
     1150, 12, kit('brute', charge=True, leap=True, minion='stalk_cat', cap=2)),
    (9, sp('starheart_engine', 'brute', 'neutral', ('crystal', 1), 9109, 3.6, 'the Starheart Engine', 5, parts={'back': 'crystals', 'crest': 'horns', 'shoulders': 'crystals', 'core': 'crystals'}, crystal='nebulite_shard', glowEyes=True, eyes=1),
     1400, 13, kit('brute', slam=True, charge=True, minion='shard_crawler', cap=3, fire=True)),
]
# each guardian's fight on top of its style (sim/guardian_fight.cpp): how it comes (emerge: up out of the ground; rise: up
# out of the ground slowly, standing; descend: down out of the sky), its great move (erupt: under the ground to a marked
# spot and up through it; pools: marked ground that burns, freezes or poisons for a while; pulse: a charged blast across
# the arena that only a pillar stops), its arena's device (wards: crystals that shield it till they're broken; swarm: its
# brood shields it; cover: the pillars to hide behind), and three phases; after each great move it stands open (x2)
GUARDIAN_FIGHT = {
    'dune_maw':         {'intro': 'emerge', 'move': 'erupt', 'device': 'cover', 'pool': ''},
    'hollow_mother':    {'intro': 'emerge', 'move': 'pools', 'device': 'wards', 'pool': 'chill'},
    'forge_titan':      {'intro': 'rise', 'move': 'pools', 'device': 'cover', 'pool': 'fire', 'late': 'pulse'},
    'swarm_mother':     {'intro': 'descend', 'move': 'pools', 'device': 'swarm', 'pool': 'acid'},
    'bloom_queen':      {'intro': 'emerge', 'move': 'pools', 'device': 'wards', 'pool': 'spores'},
    'geode_choir':      {'intro': 'descend', 'move': 'pulse', 'device': 'cover', 'pool': ''},
    'pale_colossus':    {'intro': 'rise', 'move': 'pulse', 'device': 'wards', 'pool': '', 'late': 'pools'},
    'lantern_stalker':  {'intro': 'emerge', 'move': 'erupt', 'device': 'cover', 'pool': ''},
    'starheart_engine': {'intro': 'rise', 'move': 'pulse', 'device': 'wards', 'pool': 'fire', 'late': 'pools'},
    'rift_crowned':     {'intro': 'rise', 'move': '', 'device': 'wards', 'pool': ''},
}

# the tenth: him, crowned with the rift (his own fight: sim/rift.cpp herobrineAI; his own sculpted body: guardian_bodies.py)
RIFT_CROWNED = {'model': 'herobrine', 'label': 'the Rift-Crowned', 'hp': 1600, 'w': 0.3, 'h': 1.8, 'speed': 4.6, 'hostile': True, 'special': True, 'boss': True,
                'mini': True, 'damage': 9, 'knockResist': 0.95, 'xp': 1200, 'fireImmune': True, 'drops': [['rift_crown', 1, 1, 1]], 'trailGuardian': 10,
                'crown': 'rift_crown'}   # (worn on his head: his sculpted body's own crown, else render/creature_layer.cpp draws the item; it falls when he flees)

# the items: key, name, rarity, picture (gem lens over the pack's iron case, or the pack's compass turned), words, more
DRIVE_MARK = 'swirl'   # (the chips' own mark for a drive's turning field, under the lens)
DRIVES = [
    ('ember_drive', 'Ember Drive', 'ember', 'rare', 'ruby', 'the red stars', {'shape': ['HCH', 'HLH', 'HCH'], 'key': {'H': 'heliotite_shard', 'C': 'copper_coil', 'L': 'logic_core'}}),
    ('verdant_drive', 'Verdant Drive', 'verdant', 'rare', 'emerald', 'the green stars', {'shape': ['RSR', 'RLR', 'RSR'], 'key': {'R': 'rubrite_shard', 'S': 'sunbrass_ingot', 'L': 'logic_core'}}),
    ('azure_drive', 'Azure Drive', 'azure', 'epic', 'sapphire', 'the blue stars', {'shape': ['EGE', 'ELE', 'EGE'], 'key': {'E': 'verdite_shard', 'G': 'storm_glass', 'L': 'logic_core'}}),
    ('violet_drive', 'Violet Drive', 'violet', 'epic', 'amethyst_shard', 'the violet stars', {'shape': ['SFS', 'SLS', 'SFS'], 'key': {'S': 'azurine_shard', 'F': 'fire_opal', 'L': 'logic_core'}}),
    ('heart_drive', 'Heart Drive', 'heart', 'epic', 'nether_star', 'the Centre of the galaxy, from anywhere in the last band', {'shape': ['NHN', 'NLN', 'NRN'], 'key': {'N': 'violite_shard', 'H': 'starheart', 'R': 'rift_crystal', 'L': 'logic_core'}}),
]
JUMP_LEVEL = 8   # the jump coil's repair: the drives go on it
EGG_KEYS = []
GLOW = {}   # the guardians' glowing pixels, per picture (data/creature_glow.json: src/assets/tileset.cpp)

# the arena's stones: decor on the worlds' own low-poly shapes, in rift stone and rift crystal
SOLID = {'render': 1, 'solid': True, 'opaque': False, 'replaceable': False, 'tool': 'pickaxe', 'sound': 'stone'}
ARENA_DECOR = [
    ('rift_pillar', dict(SOLID, name='Rift Pillar', tex='rift_pillar_stone', organic=True, organicShape='pillar', drop='rift_crystal', dropCount=[1, 1], hardness=3.0,
                         needsSupport=True, natural=True, planetDecor=True, light=3)),
    ('rift_formation', dict(SOLID, name='Rift Crystal Formation', tex='rift_formation', organic=True, organicShape='formation', drop='rift_crystal', dropCount=[1, 2],
                            hardness=2.5, needsSupport=True, natural=True, planetDecor=True, light=11, sound='glass')),
    ('rift_spire', dict(SOLID, name='Rift Spire', tex='rift_spire_stone', organic=True, organicShape='spire', drop='rift_crystal', dropCount=[1, 1], hardness=4.0,
                        needsSupport=True, natural=True, planetDecor=True, light=7)),
    # a ward crystal: called up round a guardian, shielding it till it's broken (sim/guardian_fight.cpp); quick to break
    ('rift_ward', dict(SOLID, name='Ward Crystal', tex='rift_ward', organic=True, organicShape='formation', drop='shardglass', dropCount=[1, 2], hardness=1.0,
                       needsSupport=True, natural=True, planetDecor=True, light=15, sound='glass', riftWard=True)),
    # shardglass: the rift's glass in the rock of the fragments' worlds (the trail's arenas' worlds' own ore)
    ('shardglass_ore', {'render': 1, 'solid': True, 'opaque': True, 'replaceable': False, 'tool': 'pickaxe', 'sound': 'glass', 'name': 'Shardglass Ore',
                        'tex': 'shardglass_ore', 'drop': 'shardglass', 'dropCount': [1, 2], 'hardness': 3.0, 'tier': 3, 'light': 5, 'natural': True, 'terrain': True, 'xp': 5}),
]
# the ship's Rift Compass panel: a wall fitting aboard (assets/prop_rift.cpp), its needle live (render/trail_layer.cpp)
PANEL = ('rift_compass_panel', {'render': 6, 'solid': True, 'opaque': False, 'replaceable': False, 'tool': 'pickaxe', 'sound': 'metal', 'name': 'Rift Compass Panel',
                                'tex': 'sk_pegboard', 'hull': True, 'facingModel': True, 'shape': 'sk_tool_rack', 'lowpoly': 'rift_compass_panel', 'hardness': 2,
                                'tier': 1, 'drop': 'rift_compass_panel', 'riftPanel': True, 'light': 6})


def pictures(d, P):
    """the new items' and blocks' pictures in the pack's hand: the drives as the tech chips are painted (the pack's iron case
    and gold contacts, a lens of the pack's gem, a drive's ring), the compass the pack's own compass turned violet, the
    arena's stone and crystal from the pack's deepslate and amethyst turned to the rift's colours"""
    made = {}
    for key, name, drive, rarity, gem, opens, rec in DRIVES: paint_chip(d, key, gem, DRIVE_MARK)
    made['item/rift_compass'] = recolour(P.pic('item/compass_00'), (150, 96, 226))
    made['block/rift_pillar_stone'] = recolour(P.pic('block/polished_deepslate'), (74, 52, 104))
    made['block/rift_formation'] = recolour(P.pic('block/amethyst_block'), (186, 120, 255))
    made['block/rift_spire_stone'] = recolour(P.pic('block/blackstone'), (92, 58, 132))
    made['block/rift_ward'] = recolour(P.pic('block/amethyst_block'), (226, 176, 255))
    made['block/shardglass_ore'] = recolour(P.pic('block/deepslate_emerald_ore'), (150, 104, 210))
    made['item/shardglass'] = recolour(P.pic('item/echo_shard'), (196, 140, 255))
    made['item/rift_crown'] = recolour(P.pic('item/ember_crown'), (170, 110, 240))
    made['item/rift_compass_panel'] = recolour(P.pic('item/compass_00'), (120, 80, 190))
    return made


def items_patch(items):
    for key, name, drive, rarity, gem, opens, rec in DRIVES:
        was = items.get(key, {})
        it = {'key': key, 'name': name, 'maxStack': 1, 'icon': key, 'rarity': rarity, 'starDrive': drive, 'trail': True,
              'desc': 'A drive for the jump coil, from a guardian\'s pattern: it opens ' + opens + ' to the ship. Fit it by using it on the drive core '
                      '(or the jump coil\'s panel in the engine room). It stays the ship\'s for good.'}
        if 'lpGoods' in was: it['lpGoods'] = was['lpGoods']
        items[key] = it
    was = items.get('rift_compass', {})
    it = {'key': 'rift_compass', 'name': 'Rift Compass', 'maxStack': 1, 'icon': 'rift_compass', 'rarity': 'epic', 'trail': True,
          'desc': 'Its needle points to the next Realm Fragment out among the stars, and on the fragment\'s own world to its keeper\'s '
                  'arena. Use a fragment while you carry it to set the fragment in its socket: the rift drinks it as if you stood before it.'}
    if 'lpGoods' in was: it['lpGoods'] = was['lpGoods']
    items['rift_compass'] = it
    items['shardglass'] = {'key': 'shardglass', 'name': 'Shardglass', 'maxStack': 64, 'icon': 'shardglass', 'rarity': 'rare', 'trail': True, 'light': 5,
                           'desc': 'Glass of the rift, grown in the rock of the fragments\' worlds and in the ward crystals round their guardians. Fused, it makes rift glass.'}
    items['rift_crown'] = {'key': 'rift_crown', 'name': 'Rift Crown', 'maxStack': 1, 'icon': 'rift_crown', 'rarity': 'epic', 'trail': True, 'hat': 'crown_rift',
                           'armor': {'slot': 0, 'points': 4, 'durability': 900},
                           'desc': 'What he wore at the Centre, left behind as he tore his way home. It hums against your brow.'}
    was = items.get('rift_compass_panel', {})
    items['rift_compass_panel'] = {'key': 'rift_compass_panel', 'name': 'Rift Compass Panel', 'maxStack': 16, 'icon': 'rift_compass_panel', 'block': 'rift_compass_panel',
                                   'trail': True, 'desc': 'The Rift Compass as a wall fitting for the ship: its needle points the way to the next fragment from the '
                                   'ship\'s star, and a fragment used on it is set as in the compass.'}
    if 'realm_fragment' in items:
        items['realm_fragment']['desc'] = ('A shard of his realm, warm and humming. Ten lie out among the stars, one in a system of each band on the way '
                                           'to the centre of the galaxy, the tenth at the Centre. Set it in the Rift Compass, or hold it up to the rift '
                                           'in the village square and use it: it counts once the rift drinks it.')


def recipes_patch(rj):
    rs = rj['recipes']
    ours = {r['out']: r.get('idx') for r in rs if isinstance(r, dict) and r.get('trailItem')}
    rs[:] = [r for r in rs if not (isinstance(r, dict) and r.get('trailItem'))]
    idx = max([r.get('idx', 0) for r in rs if isinstance(r, dict)] + [v for v in ours.values() if v is not None]) + 1
    def add(r):
        nonlocal idx
        r['idx'] = ours.get(r['out']) if ours.get(r['out']) is not None else idx
        if ours.get(r['out']) is None: idx += 1
        rs.append(r)
    for key, name, drive, rarity, gem, opens, rec in DRIVES:
        r = {'out': key, 'n': 1, 'h': 3, 'w': 3, 'trailItem': True, 'trailPlan': drive, 'fabricator': True, 'shipLevel': JUMP_LEVEL, 'group': 'armor'}
        r.update(rec); add(r)
    # the compass: another, should the warden's be lost (the pack's compass, moonsilver and the Rust's heliotite)
    add({'out': 'rift_compass', 'n': 1, 'items': ['compass', 'moonsilver_ingot', 'moonsilver_ingot', 'heliotite_shard'], 'w': 2, 'h': 2,
         'trailItem': True, 'fabricator': True, 'shipLevel': JUMP_LEVEL, 'group': 'armor'})
    add({'out': 'rift_compass_panel', 'n': 1, 'items': ['rift_compass', 'glass_pane', 'circuit_board', 'iron_ingot'], 'w': 2, 'h': 2,
         'trailItem': True, 'fabricator': True, 'shipLevel': JUMP_LEVEL, 'group': 'building'})
    add({'out': 'rift_glass', 'n': 2, 'items': ['shardglass', 'shardglass', 'shardglass', 'shardglass'], 'w': 2, 'h': 2, 'trailItem': True, 'group': 'building'})


def blocks_patch(bj, items):
    bkeys = {b['key']: b for b in bj['blocks'] if isinstance(b, dict)}
    for key, upd in ARENA_DECOR + [PANEL]:
        b = copy.deepcopy(upd)
        b['key'] = key; b['trail'] = True
        b.setdefault('light', 0); b.setdefault('lightAtt', 0); b.setdefault('tier', 0)
        if key in bkeys and not bkeys[key].get('trail'): raise SystemExit('fragments.py: %s is someone else\'s block already' % key)
        if key in bkeys: b['id'] = bkeys[key]['id']; bj['blocks'][b['id']] = b
        else: b['id'] = len(bj['blocks']); bj['blocks'].append(b)
        bkeys[key] = b
        items[key] = {'key': key, 'name': b['name'], 'maxStack': 64, 'icon': 'block:' + key, 'block': key}


def tiles_patch(d, made, bj):
    tj = json.loads((d / 'tiles.json').read_text()); pm = json.loads((d / 'packmap.json').read_text())
    names, files = tj['names'], tj['files']
    tj['res'] += [32] * max(0, tj['count'] - len(tj['res']))
    entry = {e[0]: i for i, e in enumerate(pm)}
    eggName = {'item/%s_spawn_egg' % k: 'spawn_egg_' + k for k in EGG_KEYS}
    for rel in list(made) + ['item/' + k for k, *_ in DRIVES]:   # (the drives' pictures: painted straight to their files by the chips' painter)
        kind, name = rel.split('/')
        name = eggName.get(rel, name)
        if name in names and files[names[name]] != 'textures/%s.png' % rel: raise SystemExit('fragments.py: the picture %s is someone else\'s already' % name)
        if name not in names:
            names[name] = tj['count']; files.append('textures/%s.png' % rel); tj['res'].append(32); tj['count'] += 1
        e = [name, [name], [name]]
        if name in entry: pm[entry[name]] = e
        else: entry[name] = len(pm); pm.append(e)
    faces = bj['faces']
    while len(faces) < len(bj['blocks']): faces.append(None)
    byKey = {b['key']: b for b in bj['blocks'] if isinstance(b, dict)}
    for key, _ in ARENA_DECOR + [PANEL]:
        b = byKey[key]
        if b['tex'] not in names: raise SystemExit('fragments.py: %s: no tile %s' % (key, b['tex']))
        faces[b['id']] = [names[b['tex']]] * 6
    (d / 'tiles.json').write_text(json.dumps(tj, separators=(',', ':'), ensure_ascii=False))
    (d / 'packmap.json').write_text(json.dumps(pm, separators=(',', ':'), ensure_ascii=False))


def guardians(d, P, mobs, models):
    painter = LK.Painter(P)
    made = {}
    for step, g, hp, dmg, bk in GUARDIANS:
        plan = LK.PLANS[g['plan']]
        pal = LK.PALETTES[g['pal'][0]][g['pal'][1]]
        base = models[plan['base']]
        texes = set()
        for p in base['parts']:
            if p['name'] not in plan['drop'] and 'tex' in p: texes |= LK.texes_of(p['tex'])
        pics = painter.pictures(g['key'], plan, texes, pal, g)
        for t, (name, im) in pics.items(): made['entity/' + name] = im
        part_pics = {}
        for slot, kind in g.get('parts', {}).items():
            if slot == 'glow': continue
            name, im = painter.part_picture(g['key'], kind, pal)
            part_pics[kind] = name; made['entity/' + name] = im
        model = LK.build_model(models, g['key'], plan, g, pics, part_pics)
        m = LK.build_mob(mobs, g['key'], plan, g, model)
        # its own sculpted body (tools/port/guardian_bodies.py) over the kit's, at the kit body's size (the fight's hit box)
        own = GB.body(g['key'], P, pal, m['h'])
        if own:
            models[g['key']], mats = own
            for name, im in mats.pics.items(): made['entity/' + name] = im
            GLOW.update(mats.glow)
        # a guardian: a boss that keeps its circle (never a world's wandering life), its numbers the notes', its kit's ways
        for k in ('spaceLife', 'planetLife', 'ambient', 'herd', 'skittish', 'grazer', 'pack', 'carry', 'carryScale', 'tame', 'ride', 'mount'): m.pop(k, None)
        m.update({'hostile': True, 'boss': True, 'special': True, 'hp': hp, 'damage': dmg, 'knockResist': 0.95, 'xp': 200 + 60 * step,
                  'trailGuardian': step, 'bossKit': bk, 'guardianFight': GUARDIAN_FIGHT[g['key']]})
        if m.get('ai') == 'passive': m['ai'] = 'predator'   # (it hunts whoever comes into its circle)
        if g['role'] == 'rooted': m['speed'] = 0
        else: m['speed'] = max(m.get('speed', 2.5), 2.6)
        m['drops'] = [d_ for d_ in m.get('drops', []) if d_[0] not in ('alien_meat',)] + [['alien_hide', 2, 4, 1]]
    rc = dict(RIFT_CROWNED)
    # his own sculpted body (tools/port/guardian_bodies.py: robed, caped, crowned with the rift), at a man's height as his
    # fight was made for; the crown it wears is part of it (it falls as an item when he flees)
    own = GB.body('rift_crowned', P, None, rc['h'])
    if own:
        models['rift_crowned'], mats = own
        for name, im in mats.pics.items(): made['entity/' + name] = im
        GLOW.update(mats.glow)
        rc['model'] = 'rift_crowned'; rc.pop('crown', None)
    elif 'herobrine' in mobs and 'skin' in mobs['herobrine']: rc['skin'] = mobs['herobrine']['skin']
    rc['guardianFight'] = GUARDIAN_FIGHT['rift_crowned']
    mobs['rift_crowned'] = rc
    # the Moon's warden carries the compass now (the way to the first fragment)
    w = mobs.get('lunar_warden')
    if w is not None:
        drops = w.setdefault('drops', [])
        if not any(x[0] == 'rift_compass' for x in drops): drops.append(['rift_compass', 1, 1, 1])
    return made


# the arena stones' rock trees (data/parts/rock.json, render/mesh_decor.cpp) and the guardians' creature trees
# (data/parts/creature.json): each a fixed tree of its kit, as the worlds' own decor and kit creatures are. (planet_life.py
# writes those two files whole: run this after it.)
ROCK_RANGES = {'rift_pillar': {'scale': [0.95, 1.15]}, 'rift_formation': {'scale': [0.9, 1.3]}, 'rift_ward': {'scale': [0.85, 1.1]},
               'rift_spire': {'scale': [1.0, 1.3], 'rough': [0.1, 0.22], 'sides': {'min': 6, 'max': 8, 'int': True}}}
def parts_patch(d, bj):
    pd = d / 'parts'
    rp, cp = pd / 'rock.json', pd / 'creature.json'
    R = json.loads(rp.read_text()); C = json.loads(cp.read_text())
    byKey = {b['key']: b for b in bj['blocks'] if isinstance(b, dict)}
    for key, b in ARENA_DECOR:
        if 'organicShape' not in b: continue
        R['trees'][key] = {'kit': 'rock', 'rig': b['organicShape'], 'version': 1, 'block': key, 'slots': [], 'ranges': ROCK_RANGES.get(key, {})}
        byKey[key]['rockTree'] = 'rock/' + key
    for step, g, hp, dmg, bk in GUARDIANS:
        slots = [{'slot': sl, 'variants': [{'id': 'on' if v is True else v}]} for sl, v in g.get('parts', {}).items()]
        C['trees'][g['key']] = {'kit': 'creature', 'rig': LK.PLANS[g['plan']]['base'], 'version': 1, 'plan': g['plan'], 'slots': slots,
                                'ranges': {'size': [g['size'], g['size']]}, 'species': {k: v for k, v in g.items() if k not in ('parts', 'size')}}
    rp.write_text(json.dumps(R, indent=1, ensure_ascii=False) + '\n')
    cp.write_text(json.dumps(C, indent=1, ensure_ascii=False) + '\n')

# the guardians' spawn eggs (the registry gives every creature one: core/registry.cpp ensureSpawnEggs, its picture
# "spawn_egg_<key>"): the pack's spotted egg turned to the guardian's own two colours, its body and its glow
EGG_FROM = 'item/spider_spawn_egg'
def egg_picture(P, base, spots):
    from starting_system import lum
    im = P.pic(EGG_FROM).convert('RGBA'); px = im.load(); W, H = im.size
    body = [lum(px[x, y]) for y in range(H) for x in range(W) if px[x, y][3] > 0 and lum(px[x, y]) > 34]
    med = sorted(body)[len(body) // 2] if body else 128
    light = {(x, y) for y in range(H) for x in range(W) if px[x, y][3] > 0 and lum(px[x, y]) >= med}
    out = recolour(im, base, lambda x, y, c: (x, y) in light)
    return recolour(out, spots, lambda x, y, c: (x, y) not in light)
def eggs(P):
    made, names = {}, []
    for step, g, hp, dmg, bk in GUARDIANS:
        pal = LK.PALETTES[g['pal'][0]][g['pal'][1]]
        made['item/%s_spawn_egg' % g['key']] = egg_picture(P, pal[0], pal[3]); names.append(g['key'])
    made['item/rift_crowned_spawn_egg'] = egg_picture(P, (70, 40, 110), (226, 190, 255)); names.append('rift_crowned')
    return made, names

def main(d):
    d = pathlib.Path(d)
    P = Pack(d)
    made = pictures(d, P)
    bj = json.loads((d / 'blocks.json').read_text()); items = json.loads((d / 'items.json').read_text())
    mobs = json.loads((d / 'mobs.json').read_text()); models = json.loads((d / 'models.json').read_text()); rj = json.loads((d / 'recipes.json').read_text())
    made.update(guardians(d, P, mobs, models))
    em, keys = eggs(P); made.update(em); EGG_KEYS[:] = keys
    items_patch(items)
    recipes_patch(rj)
    blocks_patch(bj, items)
    tiles_patch(d, made, bj)
    parts_patch(d, bj)
    for k, im in made.items():
        p = d / 'textures' / (k + '.png'); p.parent.mkdir(parents=True, exist_ok=True)
        im.save(p)
    (d / 'blocks.json').write_text(json.dumps(bj, separators=(',', ':'), ensure_ascii=False))
    (d / 'items.json').write_text(json.dumps(items, separators=(',', ':'), ensure_ascii=False))
    (d / 'mobs.json').write_text(json.dumps(mobs, separators=(',', ':'), ensure_ascii=False))
    (d / 'models.json').write_text(json.dumps(models, separators=(',', ':'), ensure_ascii=False))
    (d / 'recipes.json').write_text(json.dumps(rj, separators=(',', ':'), ensure_ascii=False))
    (d / 'creature_glow.json').write_text(json.dumps({'_comment': 'the fragment guardians\' glowing pixels per picture (tools/port/fragments.py, guardian_bodies.py)', 'tiles': GLOW}, indent=1) + '\n')
    print('fragments: %d guardians and the Rift-Crowned, %d drives, the Rift Compass, %d arena stones, %d pictures' % (len(GUARDIANS), len(DRIVES), len(ARENA_DECOR), len(made)))


if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'data')
