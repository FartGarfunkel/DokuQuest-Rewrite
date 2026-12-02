#!/usr/bin/env python3
"""tools/port/home_beasts.py — a low-poly body of our own for every creature of the creature import (data/local_models:
the emu, the platypus, the seal, the guster, the void worm, the three imported bosses...), whose import is a body of
voxel boxes only. Each is made on the creature kit (tools/port/life_kit.py): the body plan of the nearest animal we
animate (an emu on the moa's, a platypus on the axolotl's sprawl, a rhinoceros on the elephant's frame, a hammerhead on
the shark's, the guster on the whirlwind's), sized to the import, its proportions and pieces its own (a duck's bill and a
paddle of a tail, horns, a mushroom cap, barbels, a hammer of a head, a crown...: "f_" parts, shaped by kind in
src/assets/creature_lowpoly_home.cpp), its colours the import's own (main, belly, accent, dark: what its kind looks like)
painted on the DokuQuest Base pack's own creature surfaces along the pack's ramps, its eyes the way the pack paints them.

Written to data/models.json under the import's own key: the import stays what the voxel look draws, ours is what the
low-poly look draws (core/registry.cpp ownModels; render/creature_models.cpp creatureDrawRig), posed by our own rig of its
plan (sim/creature_rig.cpp), the import's ways kept. Idempotent: run alone on data/, then tools/port/creature_joins.py.
  python3 tools/port/home_beasts.py data
"""
import copy, json, math, pathlib, sys, collections, random
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from PIL import Image
from starting_system import recolour, patch, eyes, mouth, mix, clamp, lum, Pack, S
import life_kit as LK

# ---- the Base pack's surfaces: (its sheet under entity/, a box of it; None: the whole sheet) or a block picture ----
SURFACES = {
    'fur': ('wolf/wolf', (0, 0, 128, 64)), 'shortfur': ('horse_brown', None), 'feather': ('chicken_temperate', None), 'scale': ('silverfish', (0, 10, 80, 70)),
    'shell': ('turtle', (10, 70, 120, 128)), 'hide': ('frog_temperate', (0, 0, 96, 96)), 'skin': ('dolphin', None), 'fish': ('cod', None),
    'chitin': ('spider/spider', (0, 0, 128, 64)), 'wing': ('bat', None), 'wet': ('squid/squid', (68, 22, 100, 64)), 'lava': ('slime/magmacube', None),
    'bone': ('skeleton', None), 'bristle': ('hoglin', None), 'smooth': ('pig_temperate', None),
    'sand': 'block/sand', 'stone': 'block/stone', 'mushroom': 'block/red_mushroom_block', 'crystal': 'block/amethyst_block', 'cloth': 'block/white_wool',
}

def H(s): return (int(s[1:3], 16), int(s[3:5], 16), int(s[5:7], 16))

# ---- the body plans each import is made on: our model, the species whose shaper it takes ----
# per creature: base, as (the shaper; the base's own name if left out), surf (its main surface), eyes ('front', 'side',
# 'none'), drop (parts of the base it has none of), boxes ({part: (sx, sy, sz)}: its own box scaled about its pivot, what
# hangs from it moved with it), legs (its root legs this much longer, the body raised on them), add (its own pieces:
# (name, parent, at, box, role, more)), roles ({base picture or "part:<name>": role}), pal (colours over the import's),
# pattern, fit ('h', 'z' or 'both': which of the import's sizes it takes; k: a size of its own)
def A(name, parent, at, box, role='main', **more): return (name, parent, at, box, role, more)

SPECS = {
    'alligator_snapping_turtle': dict(base='turtle', surf='shell', boxes={'head': (1.3, 1.25, 1.25)},
        add=[A('f_spike_%d' % i, 'body', [x, 4.2, z], [-0.9, 0, -0.9, 0.9, 2.2, 0.9], 'accent') for i, (x, z) in enumerate([(0, -6), (0, -2), (0, 2), (0, 6), (-4.5, -3), (4.5, -3), (-4.5, 3), (4.5, 3)])],
        pal={'main': H('#574136'), 'dark': H('#2d1f19'), 'belly': H('#7a6452'), 'accent': H('#3a2a22')}),
    'anteater': dict(base='wolf', surf='fur', drop=['mane'], boxes={'snout': (0.6, 0.75, 2.8), 'head': (0.85, 0.85, 1.05), 'tail': (2.4, 1.3, 2.2), 'earL': (0.6, 0.5, 1), 'earR': (0.6, 0.5, 1)},
        roles={'wolf_back': 'dark', 'wolf_leg': 'dark'}, pal={'main': H('#7d6e62'), 'dark': H('#2e2622'), 'belly': H('#d8cfc2')}),
    'blobfish': dict(base='cod', surf='skin', boxes={'body': (1.7, 1.35, 0.9)}, add=[A('f_nose', 'body', [0, -0.6, -4.3], [-1.1, -1.6, -1.6, 1.1, 0.6, 0.2], 'belly')],
        pal={'main': H('#c9a3a6'), 'belly': H('#e3c3c2'), 'accent': H('#a77f84')}),
    'blue_jay': dict(base='parrot_blue', surf='feather', pal={'main': H('#4b95fe'), 'belly': H('#dfe6ef'), 'accent': H('#171b24'), 'dark': H('#1d2a52')}),
    'bone_serpent': dict(base='green_snake', surf='bone', add=[A('f_horn_L', 'head', [-1.0, 1.6, -0.6], [-0.45, 0, -0.45, 0.45, 2.4, 0.45], 'accent', rest=[0.7, 0, 0.35]),
                                                              A('f_horn_R', 'head', [1.0, 1.6, -0.6], [-0.45, 0, -0.45, 0.45, 2.4, 0.45], 'accent', rest=[0.7, 0, -0.35])],
        pal={'main': H('#cab59e'), 'belly': H('#d4c6ae'), 'accent': H('#a7826d')}, fit='z'),
    'bunfungus': dict(base='rabbit', surf='fur', add=[A('f_cap', 'head', [0, 1.4, -1.6], [-3.6, 0, -3.6, 3.6, 3.2, 3.6], 'cap')],
        pal={'main': H('#6f6d91'), 'belly': H('#a7a3c0'), 'cap': H('#8a5aa8'), 'accent': H('#e5d6f0')}),
    'cachalot_whale': dict(base='orca', surf='skin', drop=['patchL', 'patchR'], boxes={'beak': (2.4, 3.0, 1.6), 'body': (1, 1, 1.15)}, fit='z',
        roles={'orca_ivory': 'belly'}, pal={'main': H('#6d6c73'), 'belly': H('#8e8d95')}),
    'caiman': dict(base='crocodile', surf='scale', pal={'main': H('#5c5631'), 'dark': H('#3e341e'), 'belly': H('#a39a6a')}, fit='z'),
    'capuchin_monkey': dict(base='cat_tabby', as_='cat', surf='fur', boxes={'head': (1.2, 1.3, 0.85), 'snout': (0.8, 0.7, 0.5), 'tail': (1.5, 1.7, 1.5), 'earL': (0.8, 0.6, 1), 'earR': (0.8, 0.6, 1)},
        pal={'main': H('#25211f'), 'face': H('#e2c298'), 'belly': H('#e2c298')}),
    'catfish': dict(base='cod', surf='skin', boxes={'body': (1.5, 1.1, 1.2)},
        add=[A('f_whisker_L', 'body', [-1.4, -0.6, -5.1], [-0.25, -0.25, -3.6, 0.25, 0.25, 0], 'dark', rest=[0.25, 0.5, 0]), A('f_whisker_R', 'body', [1.4, -0.6, -5.1], [-0.25, -0.25, -3.6, 0.25, 0.25, 0], 'dark', rest=[0.25, -0.5, 0])],
        pal={'main': H('#99906b'), 'belly': H('#c9c29a'), 'dark': H('#5a5240')}),
    'centipede_head': dict(base='stone_mite', surf='chitin', boxes={'head': (1, 0.7, 1), **{'seg%d' % i: (1.3, 0.6, 1.4) for i in range(1, 6)}},
        add=[A('f_feeler_%s%d' % (s, i), 'seg%d' % i, [x * 1.0, 0.6, 1.4], [-0.3, -0.3, -0.3, 0.3, 0.3, 3.2], 'accent', rest=[1.1, 0, 0], **{'_y': x})
             for i in range(1, 6) for s, x in (('L', -2.6), ('R', 2.6))] +
            [A('f_feeler_A%s' % s, 'head', [x, 1.6, -2.6], [-0.25, -0.25, -3.4, 0.25, 0.25, 0], 'accent', rest=[-0.4, x * 0.15, 0]) for s, x in (('L', -1), ('R', 1))],
        pal={'main': H('#cf674c'), 'dark': H('#3e3236'), 'accent': H('#483c41')}, fit='z'),
    'cockroach': dict(base='rust_beetle', surf='chitin', drop=['v_crest_horn'], boxes={'abdomen': (1, 0.6, 1), 'thorax': (1, 0.7, 1), 'head': (0.8, 0.7, 0.7)},
        add=[A('f_feeler_%s' % s, 'head', [x, 1.2, -5.0], [-0.25, -0.25, -6, 0.25, 0.25, 0], 'accent', rest=[-0.35, x * 0.12, 0]) for s, x in (('L', -1.4), ('R', 1.4))],
        pal={'main': H('#7b584a'), 'accent': H('#4a2e24')}),
    'comb_jelly': dict(base='hydrogen_jellyfish', as_='hydrogen_jellyfish', surf='wet', pal={'main': H('#c1d8f9'), 'belly': H('#e8f3ff'), 'glow': H('#ffc8f0')}),
    'cosmaw': dict(base='aerwhale', surf='skin', drop=['hump'], pal={'main': H('#655796'), 'belly': H('#9a8fd0'), 'accent': H('#777ad1')}, fit='z'),
    'cosmic_cod': dict(base='cod', surf='fish', pal={'main': H('#636eab'), 'belly': H('#a3b6ea'), 'wing': H('#daa6ff')}),
    'crimson_mosquito': dict(base='bee', surf='chitin', drop=['sting'], boxes={'body': (0.55, 0.6, 1.25), 'legs': (1.3, 1.8, 1.2)},
        add=[A('f_proboscis', 'body', [0, -1.0, -5.6], [-0.3, -0.3, -2.8, 0.3, 0.3, 0], 'dark', rest=[0.7, 0, 0])],
        pal={'main': H('#563b3b'), 'dark': H('#1a1418'), 'wing': H('#8a5a5a'), 'belly': H('#6e4848')}),
    'devils_hole_pupfish': dict(base='tropical_blue', surf='fish', pal={'main': H('#4e54ad'), 'belly': H('#58a2d6'), 'wing': H('#6c4475')}),
    'dropbear': dict(base='brown_bear', surf='fur', drop=['saddle', 'girth'], boxes={'earL': (1.9, 1.6, 1.2), 'earR': (1.9, 1.6, 1.2), 'snout': (1, 1, 0.6)},
        pal={'main': H('#8a2d35'), 'belly': H('#bd4b4b'), 'dark': H('#5e1830')}),
    'emu': dict(base='moa', surf='fur', drop=['saddle', 'girth'], boxes={'body': (1.15, 1.15, 1.15), 'tailM': (1.3, 2.4, 1.3), 'beak': (1.1, 0.8, 0.9), 'neck': (0.85, 1, 0.85)},
        roles={'part:neck': 'neck', 'part:head': {'all': 'neck', 'front': 'face'}}, pal={'main': H('#47322c'), 'neck': H('#6e7282'), 'face': H('#6e7282'), 'accent': H('#3a3530')}, fit='h'),
    'endergrade': dict(base='armadillo', surf='skin', boxes={'body': (1, 1.15, 1.25), 'tail': (1.6, 0.4, 1.6)},
        add=[A('f_proboscis', 'head', [0, -0.5, -4], [-0.9, -0.9, -2, 0.9, 0.9, 0], 'belly', **{'not': 'curled'})],
        roles={'armadillo_shell': 'main'}, pal={'main': H('#8478cc'), 'belly': H('#81bdeb'), 'accent': H('#7862b3')}),
    'enderiophage': dict(base='spider', surf='chitin', drop=['slegR3', 'sshinR3', 'slegL3', 'sshinL3', 'eyes'], boxes={'abdomen': (0.5, 0.5, 0.6)},
        add=[A('f_gem', 'thorax', [0, 2.4, 0], [-4, 0, -4, 4, 9, 4], 'glowmain', glow=True)],
        pal={'main': H('#463690'), 'glowmain': H('#df83d9'), 'accent': H('#b459ba')}, fit='h'),
    'flutter': dict(base='silk_moth', surf='wing', pal={'main': H('#647233'), 'wing': H('#ffa625'), 'face': H('#6c8031')}),
    'fly': dict(base='bee', surf='chitin', drop=['sting'], pal={'main': H('#31363c'), 'dark': H('#1a1d22'), 'wing': H('#dfe3ea'), 'belly': H('#475050')}),
    'flying_fish': dict(base='cod', surf='fish', boxes={'finR': (3.2, 1, 2.6), 'finL': (3.2, 1, 2.6)}, pal={'main': H('#6881b3'), 'belly': H('#bfd9f0'), 'wing': H('#7bbced')}),
    'frilled_shark': dict(base='shark', surf='skin', boxes={'body': (0.55, 0.55, 1.35), 'dorsal': (1, 0.5, 0.8)},
        add=[A('f_frill_%d' % i, 'body', [0, -2.75, -11 + i * 1.6], [-2.9, 0, -0.3, 2.9, 0.9, 0.3], 'accent') for i in range(3)],
        pal={'main': H('#685d61'), 'belly': H('#8a7e80'), 'accent': H('#54404e')}, fit='z'),
    'froststalker': dict(base='wolf', surf='fur', drop=['mane'],
        add=[A('f_spike_%d' % i, 'body', [0, 2.6, -4.5 + i * 3], [-0.8, 0, -0.8, 0.8, 3.2 - i * 0.5, 0.8], 'ice', rest=[0.35, 0, 0]) for i in range(4)],
        roles={'wolf_back': 'main'}, pal={'main': H('#6e79bc'), 'belly': H('#99bfba'), 'ice': H('#cfeefa'), 'dark': H('#4e4a92')}),
    'gelada_monkey': dict(base='lion', surf='fur', drop=['saddle', 'girth'], boxes={'snout': (0.9, 1, 1.5), 'mane': (0.85, 0.9, 0.8)},
        roles={'lion_mane': 'dark'}, pal={'main': H('#a37e62'), 'dark': H('#85594a'), 'belly': H('#c28d78')}),
    'giant_squid': dict(base='squid', surf='wet', boxes={**{'tent%d' % i: (1, 2.2, 1) for i in range(8)}}, pal={'main': H('#bf6258'), 'belly': H('#d67d6b')}, fit='h'),
    'gorilla': dict(base='raider', as_='humanoid', surf='fur', drop=['hood'], legs=0.72,
        boxes={'body': (1.55, 1.0, 1.6), 'head': (1.0, 0.95, 1.05), **{a: (1.55, 1.28, 1.55) for a in ('armR', 'armL', 'foreR', 'foreL')}, **{l: (1.5, 1, 1.4) for l in ('legR', 'legL', 'shinR', 'shinL')}},
        moves={'legR': (1.2, 0, 0), 'legL': (-1.2, 0, 0)},
        add=[A('f_crest', 'head', [0, 7.0, 0.8], [-1.2, 0, -2.6, 1.2, 2.2, 2.6], 'main'), A('f_nose', 'head', [0, 2.6, -4.0], [-2.4, -1.6, -1.2, 2.4, 1.4, 0.6], 'face')],
        roles={'raider_hood': 'main', 'raider_skin': 'face', 'raider_pants': 'main', 'raider_leather': 'main'},
        pal={'main': H('#272a33'), 'belly': H('#39474d'), 'face': H('#1a1c22')}, pattern=('saddle', H('#7d838c')), fit='h'),
    'guster': dict(base='whirlwind', surf='sand', add=[A('f_eye_L', 'core', [-1.2, 5.0, -2.9], [-0.95, -0.75, -0.4, 0.95, 0.75, 1.45], 'eye', glow=True),
                                                        A('f_eye_R', 'core', [1.2, 5.0, -2.9], [-0.95, -0.75, -0.4, 0.95, 0.75, 1.45], 'eye', glow=True)],
        set={'core': {'alpha': 0.86}, **{'rod%d' % i: {'alpha': 0.95} for i in range(8)}},
        pal={'main': H('#f3c389'), 'belly': H('#ffe6ad'), 'eye': H('#e0541c')}, fit='h'),
    'hammerhead_shark': dict(base='shark', surf='skin', add=[A('f_hammer', 'body', [0, 1.0, -14], [-9, -1.2, -2.4, 9, 1.2, 2.4], 'main')], pal={'main': H('#7c7f90'), 'belly': H('#c9cbd3')}, fit='z'),
    'jerboa': dict(base='mouse', surf='fur', boxes={'earL': (1.2, 2.1, 1), 'earR': (1.2, 2.1, 1), 'tail': (1, 1.45, 1), 'head': (1.05, 1.05, 1)},
        add=[A('f_tuft', 'tail', [0, -8.4, 0.3], [-0.7, -1.8, -0.7, 0.7, 0.2, 0.7], 'dark')],
        roles={'pink_skin': 'belly', 'mouse_ear': 'belly'}, pal={'main': H('#d6bb8b'), 'belly': H('#efe2c6'), 'dark': H('#4a3a2c')}),
    'komodo_dragon': dict(base='crocodile', surf='scale', boxes={'head': (0.8, 1, 0.65), 'jaw': (0.8, 1, 0.65), 'tail': (0.85, 0.9, 0.8)}, pal={'main': H('#6f6648'), 'dark': H('#514130'), 'belly': H('#8a8466')}, fit='z'),
    'laviathan': dict(base='turtle', surf='lava', boxes={'head': (1.2, 1.2, 1.4)},
        add=[A('f_heart_%d' % i, 'body', [x, 4.6, z], [-1.4, 0, -1.4, 1.4, 1.6, 1.4], 'glow', glow=True) for i, (x, z) in enumerate([(-3.5, -3), (3.5, -3), (-3.5, 3.5), (3.5, 3.5)])],
        roles={'turtle_shell': 'dark'}, pal={'main': H('#d68356'), 'dark': H('#27221c'), 'glow': H('#ffb050'), 'belly': H('#b04741')}, fit='z'),
    'leafcutter_ant': dict(base='spider', surf='chitin', drop=['slegR3', 'sshinR3', 'slegL3', 'sshinL3', 'eyes'], boxes={'abdomen': (0.75, 0.85, 0.65), 'head': (0.9, 0.9, 0.8)},
        add=[A('f_feeler_%s' % s, 'head', [x, 2.5, -6], [-0.3, -0.3, -6, 0.3, 0.3, 0], 'dark', rest=[-0.5, x * 0.08, 0]) for s, x in (('L', -2), ('R', 2))],
        pal={'main': H('#964023'), 'dark': H('#4a150a'), 'accent': H('#632714')}),
    'maned_wolf': dict(base='fox', surf='fur', legs=1.9, boxes={'earL': (1.1, 1.4, 1), 'earR': (1.1, 1.4, 1)},
        roles={'fox_ear': 'dark', 'fox_tail': 'main'}, pal={'main': H('#b16c43'), 'dark': H('#311813'), 'belly': H('#d9b89a')}),
    'mantis_shrimp': dict(base='lobster', surf='shell', pal={'main': H('#15991e'), 'accent': H('#bd334e'), 'belly': H('#08826c')}),
    'mimic_octopus': dict(base='squid', surf='wet', pal={'main': H('#352036'), 'belly': H('#fff0e5')}, pattern=('stripes', H('#e6bca5'))),
    'mimicube': dict(base='slime', surf='wet', pal={'main': H('#524565'), 'belly': H('#7d6c9a'), 'glow': H('#c6a8ff')}, fit='h'),
    'mudskipper': dict(base='axolotl_wild', as_='axolotl', surf='hide', drop=['gillT', 'gillL', 'gillR'], boxes={'head': (0.8, 1.1, 0.9)},
        add=[A('f_fin', 'body', [0, 1.7, -1], [-0.25, 0, -2.5, 0.25, 2.6, 2.5], 'wing')], pal={'main': H('#4e523c'), 'belly': H('#a9ae8c'), 'wing': H('#60704a')}),
    'mungus': dict(base='pig', surf='smooth', add=[A('f_cap', 'body', [0, 3.4, 1.5], [-4.5, 0, -4.5, 4.5, 4, 4.5], 'cap')], pal={'main': H('#7c69a1'), 'belly': H('#a89ac4'), 'cap': H('#b54a4a')}),
    'murmur': dict(base='wraith', surf='cloth', pal={'main': H('#c4bfa5'), 'belly': H('#d1d1b2'), 'glow': H('#e8e4c8')}, fit='h'),
    'platypus': dict(base='axolotl_wild', as_='axolotl', surf='fur', drop=['gillT', 'gillL', 'gillR', 'tail'], boxes={'head': (0.75, 0.85, 0.75), 'body': (0.85, 1.05, 1.1)},
        add=[A('f_bill', 'head', [0, -0.4, -3.6], [-2.4, -0.7, -4.2, 2.4, 0.7, 0], 'accent'),
             A('f_paddle', 'body', [0, 0.2, 5.3], [-2.8, -0.75, 0, 2.8, 0.75, 6.5], 'tail')],
        pal={'main': H('#6b362c'), 'belly': H('#9a6a55'), 'accent': H('#33302e'), 'tail': H('#542120')}),
    'potoo': dict(base='parrot_gray', surf='feather', drop=['crest'], boxes={'beak': (2.4, 0.55, 0.6), 'head': (1.15, 1, 1.1)}, pal={'main': H('#806a4d'), 'belly': H('#a38c64'), 'accent': H('#5a4a38'), 'eye': H('#f2c414')}, pattern=('mottle', H('#5b4a36'))),
    'rain_frog': dict(base='frog', surf='hide', boxes={'body': (1.15, 1.25, 1.0)}, pal={'main': H('#b6aa97'), 'belly': H('#d6cdb9'), 'accent': H('#8e7764')}),
    'rhinoceros': dict(base='elephant', surf='hide', drop=['trunk', 'trunkTip', 'tuskL', 'tuskR', 'udder', 'hornL', 'hornR'], boxes={'earL': (0.3, 0.45, 1), 'earR': (0.3, 0.45, 1), 'head': (0.95, 0.9, 1.45)},
        add=[A('f_horn_1', 'head', [0, 2.6, -7.2], [-1.7, 0, -1.7, 1.7, 7.5, 1.7], 'accent', rest=[0.3, 0, 0]), A('f_horn_2', 'head', [0, 3.0, -3.8], [-1.2, 0, -1.2, 1.2, 3.4, 1.2], 'accent', rest=[0.2, 0, 0])],
        roles={'elephant_hoof': 'main'}, pal={'main': H('#8f8181'), 'belly': H('#a19594'), 'accent': H('#6a5c5c')}, fit='h'),
    'rocky_roller': dict(base='armadillo', surf='stone', add=[A('f_spike_%d' % i, 'body', [x, 2.0, z], [-0.9, 0, -0.9, 0.9, 2.4, 0.9], 'dark', **{'not': 'curled'}) for i, (x, z) in enumerate([(0, -2.5), (0, 1), (-2.2, -0.8), (2.2, -0.8)])],
        roles={'armadillo_shell': 'main'}, pal={'main': H('#999184'), 'dark': H('#635b58'), 'belly': H('#b0a791')}, fit='h'),
    'sea_bear': dict(base='polar_bear', surf='fur', drop=['saddle', 'girth'], pal={'main': H('#87812f'), 'belly': H('#c2a64c'), 'dark': H('#6f732e')}, fit='z'),
    'seal': dict(base='axolotl_wild', as_='axolotl', surf='skin', drop=['gillT', 'gillL', 'gillR', 'tail'], legs=0.6,
        boxes={'head': (0.75, 0.9, 0.7), 'body': (1.0, 1.25, 1.3), **{l: (2.0, 1, 1.6) for l in ('legFR', 'legFL', 'legBR', 'legBL')}},
        add=[A('f_paddle', 'body', [0, -0.6, 6.4], [-3.4, -0.6, 0, 3.4, 0.6, 5], 'dark'),
             A('f_whisker_L', 'head', [-1.8, -0.8, -3.4], [-0.15, -0.15, -2.2, 0.15, 0.15, 0], 'belly', rest=[0, 0.7, 0]), A('f_whisker_R', 'head', [1.8, -0.8, -3.4], [-0.15, -0.15, -2.2, 0.15, 0.15, 0], 'belly', rest=[0, -0.7, 0])],
        pal={'main': H('#52453b'), 'belly': H('#736651'), 'dark': H('#382a25')}, pattern=('spots', H('#2e231f'))),
    'shoebill': dict(base='moa', surf='feather', drop=['saddle', 'girth'], boxes={'beak': (2.4, 1.7, 1.7), 'neck': (1, 0.8, 1)}, pal={'main': H('#848097'), 'belly': H('#9692ac'), 'accent': H('#b8a98a'), 'eye': H('#e8e2b0')}, fit='h'),
    'skelewag': dict(base='shark', surf='bone', pal={'main': H('#c5e8b0'), 'belly': H('#d9fcb1'), 'accent': H('#9ea871')}, fit='z'),
    'skunk': dict(base='raccoon', surf='fur', roles={'raccoon_tail': 'belly', 'raccoon_snout': 'main', 'fox_ear': 'main'}, pal={'main': H('#1b1d29'), 'belly': H('#e8e8ea')}, pattern=('saddle', H('#e8e8ea'))),
    'soul_vulture': dict(base='bald_eagle', surf='feather', add=[A('f_heart', 'body', [0, 0, -2.5], [-1.2, -1.2, -1.2, 1.2, 1.2, 0.4], 'glow', glow=True)],
        roles={'bald_eagle_white': 'neck'}, pal={'main': H('#252835'), 'neck': H('#698082'), 'glow': H('#7ff0ff'), 'accent': H('#5b7478')}, fit='z'),
    'spectre': dict(base='storm_ray', surf='wing', pal={'main': H('#5d5eb1'), 'belly': H('#7a83c8'), 'wing': H('#6d72b9')}, fit='z'),
    'straddler': dict(base='moa', surf='hide', drop=['neck', 'head', 'beak', 'wingR', 'wingL', 'tailM', 'saddle', 'girth'], boxes={'body': (1.5, 0.75, 0.7)},
        add=[A('f_fin_%s' % s, 'body', [x * 6.5, 3.2, 0], [-0.5, 0, -2.5, 0.5, 5, 2.5], 'dark', rest=[0, 0, -x * 0.5]) for s, x in (('L', -1), ('R', 1))],
        roles={'part:body': {'all': 'main', 'front': 'face'}}, pal={'main': H('#4b4d65'), 'dark': H('#343142'), 'accent': H('#5c627e'), 'eye': H('#ffb347')}, fit='h', k=1.6),
    'sugar_glider': dict(base='bat', surf='fur', pal={'main': H('#a8a29a'), 'belly': H('#ebebe0'), 'wing': H('#868181')}),
    'sunbird': dict(base='bald_eagle', surf='feather', roles={'bald_eagle_white': 'belly'}, pal={'main': H('#f78f65'), 'belly': H('#fad58c'), 'accent': H('#fffbb3')}, fit='z'),
    'tarantula_hawk': dict(base='bee', surf='chitin', pal={'main': H('#0e1340'), 'dark': H('#020105'), 'wing': H('#e07a2a'), 'belly': H('#172c51')}),
    'tasmanian_devil': dict(base='raccoon', surf='fur', roles={'raccoon_tail': 'main', 'raccoon_snout': 'main', 'fox_ear': 'main'}, pal={'main': H('#190f20'), 'belly': H('#c2bebc')}),
    'terrapin': dict(base='turtle', surf='shell', roles={'turtle_shell': 'dark'}, pal={'main': H('#6e6332'), 'dark': H('#252920'), 'belly': H('#a89a5e')}),
    'triops': dict(base='rust_beetle', surf='shell', drop=['v_crest_horn'], boxes={'thorax': (1.3, 0.55, 1.2), 'abdomen': (1.25, 0.45, 0.9), 'head': (1.2, 0.5, 0.7)},
        add=[A('f_feeler_%s' % sd, 'abdomen', [x, 0.2, 6.4], [-0.25, -0.25, 0, 0.25, 0.25, 6], 'accent', rest=[0.15, -x * 0.1, 0]) for sd, x in (('L', -1.4), ('R', 1.4))],
        pal={'main': H('#78614e'), 'accent': H('#6e5241'), 'belly': H('#856a54')}),
    'tusklin': dict(base='boar', surf='bristle', boxes={'tuskL': (1.6, 1.9, 1.6), 'tuskR': (1.6, 1.9, 1.6)}, roles={'white': 'accent'},
        pal={'main': H('#6e4c37'), 'dark': H('#4a3020'), 'accent': H('#e6dcc4')}, fit='h'),
    'underminer': dict(base='raider', as_='humanoid', surf='cloth', drop=['hood'],
        add=[A('f_beard', 'head', [0, 0.8, -3.6], [-2.8, -4, -1.4, 2.8, 0, 1.4], 'belly'), A('f_cap', 'head', [0, 6.2, 0], [-4.8, 0, -4.8, 4.8, 3.4, 4.8], 'dark'),
             A('f_lamp', 'f_cap', [0, 1.2, -4.6], [-0.9, -0.9, -0.6, 0.9, 0.9, 0.6], 'glow', glow=True)],
        roles={'raider_hood': 'dark'}, pal={'main': H('#8fa2ff'), 'belly': H('#c7c9ff'), 'dark': H('#5a63b8'), 'glow': H('#fff2b0')}, fit='h'),
    'void_worm': dict(base='green_snake', surf='scale', add=[A('f_frill_%d' % i, 'seg%d' % (i * 2 + 1), [0, 1.8, 1.3], [-0.25, 0, -1.2, 0.25, 2.4, 1.2], 'glow', glow=True) for i in range(4)],
        pal={'main': H('#161d3b'), 'belly': H('#094a66'), 'glow': H('#1699ab'), 'accent': H('#0f1026')}, fit='z'),
    'warped_mosco': dict(base='bee', surf='chitin', drop=['sting'], boxes={'body': (0.6, 0.65, 1.2), 'legs': (1.3, 2.0, 1.2)},
        add=[A('f_proboscis', 'body', [0, -1.0, -5.4], [-0.35, -0.35, -2.6, 0.35, 0.35, 0], 'dark', rest=[0.7, 0, 0])],
        pal={'main': H('#3e2452'), 'dark': H('#211642'), 'wing': H('#2a8f8a'), 'belly': H('#462128')}, fit='h'),
    'warped_toad': dict(base='frog', surf='hide', pal={'main': H('#166986'), 'belly': H('#179a98'), 'accent': H('#0a4772')}, fit='h'),
    'dead_king': dict(base='rot_king', as_='humanoid', surf='cloth', add=[A('f_crown', 'head', [0, 7.4, 0], [-4.2, 0, -4.2, 4.2, 2.6, 4.2], 'gold')],
        pal={'main': H('#302d30'), 'belly': H('#393939'), 'gold': H('#dc9613'), 'face': H('#8a8577'), 'eye': H('#ffcf4a')}, fit='h'),
    'graveyard_lich': dict(base='warlock', as_='humanoid', surf='cloth', pal={'main': H('#3f3f3f'), 'belly': H('#a3a3a3'), 'dark': H('#252525'), 'face': H('#bdb6a4'), 'eye': H('#7affd4')}, fit='h', k=1.65),
    'night_lord': dict(base='raider', as_='humanoid', surf='cloth', drop=['hood'], roles={'raider_hood': 'dark'},
        add=[A('f_crest', 'head', [0, 7.4, 0.5], [-0.5, 0, -3.2, 0.5, 3.6, 3.2], 'belly')], pal={'main': H('#3d3d93'), 'belly': H('#adadd1'), 'dark': H('#08084e'), 'face': H('#d4d4e4'), 'eye': H('#9aa6ff')}, fit='h', k=1.55),
}

# a picture name's role by what it is called (the base models' own names)
def role_of(name):
    n = name.lower()
    if 'face' in n: return 'face'
    if any(w in n for w in ('wing', 'fin', 'fluke', 'gill')): return 'wing'
    if any(w in n for w in ('belly', 'white', 'ivory', 'throat', 'pink')): return 'belly'
    if any(w in n for w in ('beak', 'horn', 'hoof', 'claw', 'tusk', 'sting', 'tongue', 'black_concrete', 'eye')): return 'accent'
    if any(w in n for w in ('leg', 'foot', 'shoe', 'pants')): return 'leg'
    if any(w in n for w in ('snout', 'nose', 'jaw')): return 'snout'
    if any(w in n for w in ('back', 'mane', 'shell', 'hood', 'trim')): return 'back'
    if 'tail' in n: return 'tail'
    if any(w in n for w in ('core', 'glow')): return 'glow'
    return 'main'

def colour_of(role, pal):
    main = pal['main']
    if role in pal: return pal[role]
    d = {'belly': mix(main, (240, 232, 218), 0.45), 'accent': mix(main, (30, 26, 24), 0.55), 'dark': mix(main, (20, 18, 18), 0.5), 'leg': pal.get('dark', mix(main, (20, 18, 18), 0.25)),
         'snout': mix(main, pal.get('belly', (240, 232, 218)), 0.35), 'back': pal.get('dark', mix(main, (20, 18, 18), 0.3)), 'tail': main, 'wing': mix(main, pal.get('belly', main), 0.3),
         'glow': pal.get('glow', (255, 220, 140)), 'face': main, 'neck': main, 'cap': (176, 60, 52), 'ice': (210, 240, 250), 'eye': (24, 18, 20), 'gold': (220, 160, 40), 'glowmain': main}
    return d.get(role, main)

class Painter:
    def __init__(self, P):
        self.P = P; self.cache = {}
    def surface(self, name):
        if name not in self.cache:
            s = SURFACES[name]
            if isinstance(s, str): self.cache[name] = self.P.pic(s)
            else:
                sheet, region = s
                if region is None:
                    w, h = Image.open(self.P.root / 'entity' / (sheet + '.png')).size
                    region = (0, 0, w, h)
                self.cache[name] = patch(self.P, sheet, region)
        return self.cache[name]
    def picture(self, key, role, spec, pal, rnd):
        """its picture of this role: the surface of its kind (a horn's, a wing's...) turned to the role's colour; a face with
        its eyes (and a mouth on a beast's face) as the pack paints them"""
        surf = spec['surf']
        if role == 'accent': surf = 'shell' if spec['surf'] not in ('shell', 'bone', 'stone') else spec['surf']
        elif role == 'wing' and spec['base'] in ('bat', 'silk_moth', 'dragonfly', 'bee', 'storm_ray', 'aerwhale'): surf = 'wing'
        elif role in ('glow', 'glowmain'): surf = 'wet' if spec['surf'] != 'lava' else 'lava'
        elif role == 'cap': surf = 'mushroom'
        elif role == 'ice': surf = 'crystal'
        elif role == 'gold': surf = 'shell'
        elif role == 'eye': surf = 'wet'
        base_role = role.split('@')[0]
        im = recolour(self.surface(surf), colour_of(base_role, pal), soft=True)
        if spec.get('pattern') and base_role in ('main', 'back', 'tail'):
            kind, col = spec['pattern']
            im = LK.pattern(im, kind, col, random.Random(rnd))
        if base_role == 'face':
            iris = pal.get('eye', (70, 50, 34))
            spots = [(4, 12), (27, 12)] if spec['eyes'] == 'wide' else [(10, 13), (21, 13)]
            im = eyes(im, spots, iris)
            if spec['eyes'] == 'front': im = mouth(im, 12, 19, 22)
        return '%s_%s' % (key, base_role), im

# ---- the import's own look: its colours by part, its size ----
def import_stats(m):
    parts = {p['name']: p for p in m['parts']}
    lo, hi = [1e9] * 3, [-1e9] * 3
    for p in m['parts']:
        v = p.get('vox')
        if not (isinstance(v, dict) and v.get('c')): continue
        piv, q = [0, 0, 0], p
        while q:
            piv = [piv[i] + q['pivot'][i] for i in range(3)]; q = parts.get(q.get('parent'))
        for i in range(3): lo[i] = min(lo[i], piv[i] + p['min'][i]); hi[i] = max(hi[i], piv[i] + p['max'][i])
    sc = m.get('scale', 1)
    return [(hi[i] - lo[i]) * sc for i in range(3)]

def own_size(m):
    """our model's size at rest (blocks, its scale in): every part's box from its pivot chain (turns left out)"""
    parts = {p['name']: p for p in m['parts']}
    lo, hi = [1e9] * 3, [-1e9] * 3
    for p in m['parts']:
        piv, q = [0, 0, 0], p
        while q:
            piv = [piv[i] + q['at'][i] for i in range(3)]; q = parts.get(q.get('parent'))
        b = p['box']
        for i in range(3): lo[i] = min(lo[i], piv[i] + b[i]); hi[i] = max(hi[i], piv[i] + b[i + 3])
    sc = m.get('scale', 1)
    return [(hi[i] - lo[i]) * sc / 16 for i in range(3)]

def feet_low(parts):
    kids = {}
    for p in parts: kids.setdefault(p.get('parent'), []).append(p)
    low = None
    def walk(p, y):
        nonlocal low
        y = y + p['at'][1]; b = y + p['box'][1]
        low = b if low is None else min(low, b)
        for c in kids.get(p['name'], []): walk(c, y)
    for p in parts:
        if p.get('parent') is None and p.get('role') in ('qleg', 'bleg', 'legR', 'legL'): walk(p, 0.0)
    return low

def texes_of(t):
    if isinstance(t, str): return {t}
    if isinstance(t, list): return set().union(*[texes_of(x) for x in t]) if t else set()
    if isinstance(t, dict): return set().union(*[texes_of(x) for x in t.values()]) if t else set()
    return set()

def retex(t, m):
    if isinstance(t, str): return m.get(t, t)
    if isinstance(t, list): return [retex(x, m) for x in t]
    if isinstance(t, dict): return {f: retex(v, m) for f, v in t.items()}
    return t

def build(key, spec, own, imp_models, imp_mobs, painter, made):
    spec = dict(spec); spec.setdefault('fit', 'both')
    base = own[spec['base']]
    spec.setdefault('eyes', 'front' if base.get('rig') in ('quad', 'biped') else 'wide')   # (a beast's face; a bird's, a fish's eyes to its sides)
    m = copy.deepcopy(base)
    for k in ('packBase', 'packTex', 'packTint', 'uvTex', 'uvTexW'): m.pop(k, None)
    m['lowPolyAs'] = spec.get('as_', spec['base'])
    parts = [p for p in m['parts'] if p['name'] not in spec.get('drop', ())]
    names = {p['name'] for p in parts}
    for p in parts:
        if p.get('parent') and p['parent'] not in names: raise SystemExit('home_beasts.py: %s: %s hangs from a dropped part' % (key, p['name']))
        if 'at' not in p: p['at'] = [round(v * 16, 4) for v in p['pivot']]
        if 'box' not in p: p['box'] = [round(v * 16, 4) for v in p['min'] + p['max']]
    byName = {p['name']: p for p in parts}
    kids = {}
    for p in parts: kids.setdefault(p.get('parent'), []).append(p)
    # its own proportions: a part's box scaled about its pivot, what hangs from it moved with it
    for n, (sx, sy, sz) in spec.get('boxes', {}).items():
        p = byName.get(n)
        if not p: raise SystemExit('home_beasts.py: %s: no part %s on %s' % (key, n, spec['base']))
        b = p['box']; p['box'] = [round(b[0] * sx, 3), round(b[1] * sy, 3), round(b[2] * sz, 3), round(b[3] * sx, 3), round(b[4] * sy, 3), round(b[5] * sz, 3)]
        for c in kids.get(n, []): c['at'] = [round(c['at'][0] * sx, 3), round(c['at'][1] * sy, 3), round(c['at'][2] * sz, 3)]
    for n, f in spec.get('set', {}).items(): byName[n].update(f)   # (a part's own: a whirlwind's sand thicker than its wind)
    for n, d in spec.get('moves', {}).items():   # (a piece set deeper into what it grows from)
        byName[n]['at'] = [round(byName[n]['at'][i] + d[i], 3) for i in range(3)]
    # longer legs (a maned wolf's stilts): each root leg and its shin longer, the whole body raised so its feet stay down
    if spec.get('legs'):
        L = spec['legs']; low0 = feet_low(parts)
        for p in parts:
            if p.get('parent') is None and p.get('role') in ('qleg', 'legR', 'legL'):
                chain = [p] + [c for c in kids.get(p['name'], []) if c.get('role') in ('qshin', 'shinR', 'shinL')]
                for c in chain:
                    b = c['box']; c['box'] = [b[0], round(b[1] * L, 3), b[2], b[3], round(b[4] * L, 3), b[5]]
                    for g in kids.get(c['name'], []): g['at'] = [g['at'][0], round(g['at'][1] * L, 3), g['at'][2]]
        delta = low0 - feet_low(parts)
        for p in parts:
            if p.get('parent') is None: p['at'] = [p['at'][0], round(p['at'][1] + delta, 3), p['at'][2]]
        for f in ('hipY', 'height', 'bodyY'):
            if f in m: m[f] = round(m[f] + delta, 3)
        if 'legH' in m: m['legH'] = round(m['legH'] * L, 3)
    # its pieces of its own
    for name, parent, at, box, role, more in spec.get('add', []):
        q = {'name': name, 'parent': parent, 'at': list(at), 'box': list(box), 'tex': '@' + role}
        par = byName[parent]
        for f in ('only', 'not'):
            if f in par and f not in more: q[f] = par[f]
        q.update({k: v for k, v in more.items() if not k.startswith('_')})
        parts.append(q); byName[name] = q
    # its pictures: one for each role its parts' pictures (the base's names) have
    pal = dict(spec.get('pal', {}))
    rnd = sum(ord(c) for c in key)
    texmap = {}
    for p in parts:
        for t in texes_of(p.get('tex')):
            if t.startswith('@'): r = t[1:]
            else: r = spec.get('roles', {}).get(t, role_of(t))
            if t not in texmap:
                name, im = painter.picture(key, r, spec, pal, rnd)
                made['entity/' + name] = im; texmap[t] = name
    for p in parts:
        over = spec.get('roles', {}).get('part:' + p['name'])
        if over is not None:
            roles = over if isinstance(over, dict) else {'all': over}
            t = {}
            for face, r in roles.items():
                name, im = painter.picture(key, r, spec, pal, rnd)
                made['entity/' + name] = im; t[face] = name
            p['tex'] = t
        elif 'tex' in p: p['tex'] = retex(p['tex'], texmap)
    m['parts'] = parts
    # its size: the import's (its height, its length or both)
    want = import_stats(imp_models[imp_mobs[key].get('model', key)] if key in imp_mobs else imp_models[key])
    have = own_size(m)
    kh, kz = want[1] / max(1e-3, have[1]), max(want[2], want[0] * 0.5) / max(1e-3, have[2])
    k = spec.get('k') or (kh if spec['fit'] == 'h' else kz if spec['fit'] == 'z' else math.sqrt(kh * kz))
    m['scale'] = round(m.get('scale', 1) * k, 3)
    for p in parts:
        p['pivot'] = [round(v / 16, 5) for v in p['at']]; p['min'] = [round(v / 16, 5) for v in p['box'][:3]]; p['max'] = [round(v / 16, 5) for v in p['box'][3:]]
    m['homeKit'] = {'base': spec['base'], 'shaper': m['lowPolyAs']}
    return m, round(k, 2)

def tiles_patch(d, made):
    tj = json.loads((d / 'tiles.json').read_text()); pm = json.loads((d / 'packmap.json').read_text())
    names, files = tj['names'], tj['files']
    tj['res'] += [32] * max(0, tj['count'] - len(tj['res']))
    entry = {e[0]: i for i, e in enumerate(pm)}
    for rel in sorted(made):
        kind, name = rel.split('/')
        if name in names and files[names[name]] != 'textures/%s.png' % rel: raise SystemExit('home_beasts.py: the picture %s is someone else\'s already' % name)
        if name not in names:
            names[name] = tj['count']; files.append('textures/%s.png' % rel); tj['res'].append(32); tj['count'] += 1
        e = [name, [name], [name]]
        if name in entry: pm[entry[name]] = e
        else: entry[name] = len(pm); pm.append(e)
    (d / 'tiles.json').write_text(json.dumps(tj, separators=(',', ':'), ensure_ascii=False))
    (d / 'packmap.json').write_text(json.dumps(pm, separators=(',', ':'), ensure_ascii=False))

def main(d):
    d = pathlib.Path(d)
    own = json.loads((d / 'models.json').read_text())
    imp_models, imp_mobs = {}, {}
    for f in sorted((d / 'local_models').glob('*.json')):
        j = json.loads(f.read_text())
        if isinstance(j, dict):
            imp_models.update(j.get('models', {})); imp_mobs.update(j.get('mobs', {}))
    missing = [k for k in SPECS if k not in imp_models]
    if missing: raise SystemExit('home_beasts.py: no import of %s' % missing)
    painter = Painter(Pack(d))
    made, sizes = {}, {}
    for key in sorted(SPECS):
        m, k = build(key, SPECS[key], own, imp_models, imp_mobs, painter, made)
        own[key] = m; sizes[key] = k
    tiles_patch(d, made)
    for rel, im in made.items():
        p = d / 'textures' / (rel + '.png'); p.parent.mkdir(parents=True, exist_ok=True)
        im.save(p)
    (d / 'models.json').write_text(json.dumps(own, separators=(',', ':'), ensure_ascii=False))
    print('home_beasts: %d bodies on the kit, %d pictures' % (len(SPECS), len(made)))
    if '-v' in sys.argv: print(' '.join('%s x%.2f' % kv for kv in sorted(sizes.items())))

if __name__ == '__main__':
    main(next((a for a in sys.argv[1:] if not a.startswith('-')), 'data'))
