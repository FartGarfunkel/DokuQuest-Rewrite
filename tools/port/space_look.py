#!/usr/bin/env python3
"""Space and sky looks (data/space/sky_kit.json): brighter, more coloured space palettes and more of them; the ranges a
star system's nebulae are rolled from (render/space_backdrop.cpp); rings on about a third of the far worlds; more skies of
air for far worlds, several to a kind of world, each with its cloud deck. Idempotent: run alone on data/ as often as you
like (python3 tools/port/space_look.py [data dir]). The file stays laid out by hand (one line a palette, a look, a sky)."""
import json, sys, pathlib

D = pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else pathlib.Path(__file__).resolve().parents[2] / 'data'
P = D / 'space' / 'sky_kit.json'

# a star system's space: three bands (the middle the darkest in most), three nebula colours (mid, bright, dusty), the haze,
# the light everything in the system is lit by (a pale tint of the theme), its sun
PALETTES = {
    'amber':         {'top': '#0f6274', 'mid': '#06283a', 'bottom': '#0a6e94', 'nebula': ['#1aa2b0', '#48ecf4', '#7a4aa8'], 'haze': '#10aef0', 'light': '#dcf8ff', 'sun': '#fff1c8'},
    'amber_dusk':    {'top': '#a8702e', 'mid': '#5e2a10', 'bottom': '#bc5a40', 'nebula': ['#c2a07a', '#ffc24a', '#f0d6a8'], 'haze': '#e8785a', 'light': '#fff0c0', 'sun': '#ffe0a0'},
    'ember':         {'top': '#5e1030', 'mid': '#260818', 'bottom': '#6e3210', 'nebula': ['#b84a1c', '#ff9a3c', '#8c3a2a'], 'haze': '#c25e1a', 'light': '#ffd0b4', 'sun': '#ff9a6a'},
    'ember_rose':    {'top': '#a81e7a', 'mid': '#560c38', 'bottom': '#8a0c40', 'nebula': ['#b81e5c', '#ff58a0', '#8c3c5c'], 'haze': '#a80a48', 'light': '#ffb4cc', 'sun': '#ff86b0'},
    'verdant':       {'top': '#0e6a44', 'mid': '#062612', 'bottom': '#3a7414', 'nebula': ['#2cb04a', '#a2f060', '#4c9a6a'], 'haze': '#6ad020', 'light': '#e8ffd0', 'sun': '#c8ff8a'},
    'verdant_acid':  {'top': '#5e8a18', 'mid': '#22301a', 'bottom': '#688a22', 'nebula': ['#bcb820', '#fcf850', '#94903c'], 'haze': '#a0dc0a', 'light': '#ffff70', 'sun': '#f4ff8a'},
    'azure':         {'top': '#1e4ca2', 'mid': '#0a0c2c', 'bottom': '#10528c', 'nebula': ['#2468c0', '#5aa8ff', '#1a90e8'], 'haze': '#0aa0f0', 'light': '#cfe8ff', 'sun': '#a8d8ff'},
    'azure_ice':     {'top': '#d4560e', 'mid': '#4e1a06', 'bottom': '#100e54', 'nebula': ['#2064bc', '#50a0fc', '#3c6494'], 'haze': '#0c0a44', 'light': '#ffcac4', 'sun': '#bfe0ff'},
    'violet':        {'top': '#4e1062', 'mid': '#1e0830', 'bottom': '#5c1a84', 'nebula': ['#8a2ad8', '#f070e0', '#ffd060'], 'haze': '#9a24ff', 'light': '#f0c8ff', 'sun': '#e0a8ff'},
    'violet_orchid': {'top': '#9050c2', 'mid': '#46285a', 'bottom': '#a0388e', 'nebula': ['#b81e6c', '#fa50a8', '#943c68'], 'haze': '#c048a8', 'light': '#ffd0f0', 'sun': '#ffb0f8'},
    'slate':         {'top': '#3a5666', 'mid': '#2c4a64', 'bottom': '#204468', 'nebula': ['#1c86b8', '#4cc4fa', '#3a7490'], 'haze': '#264669', 'light': '#b8dcff', 'sun': '#e8f4ff'},
    'jade':          {'top': '#088a5c', 'mid': '#045e58', 'bottom': '#2a7884', 'nebula': ['#1cb89e', '#8ae2c2', '#6caa78'], 'haze': '#3c8690', 'light': '#b4f0dc', 'sun': '#e8fff0'},
    'wine':          {'top': '#4c0a10', 'mid': '#5a0830', 'bottom': '#320606', 'nebula': ['#b81c1c', '#ff5252', '#903a3a'], 'haze': '#380202', 'light': '#f8a0a0', 'sun': '#ff8a70'},
    'gold':          {'top': '#a67a3a', 'mid': '#784c1a', 'bottom': '#be6046', 'nebula': ['#c2b292', '#fbc44a', '#f4dcac'], 'haze': '#ff795c', 'light': '#fff0b6', 'sun': '#fff0c0'},
    'plum':          {'top': '#30306a', 'mid': '#1e2042', 'bottom': '#141a3a', 'nebula': ['#e02424', '#7a5cfa', '#8e74ff'], 'haze': '#6171ff', 'light': '#bab2e4', 'sun': '#ffb0a0'},
}
BY_STAR = {
    'a yellow star':   [['amber', 5], ['amber_dusk', 2], ['gold', 2], ['jade', 1], ['verdant', 1]],
    'an orange dwarf': [['ember', 3], ['amber_dusk', 3], ['gold', 2], ['verdant', 2]],
    'a red dwarf':     [['ember', 4], ['ember_rose', 3], ['wine', 3]],
    'a white star':    [['azure', 3], ['violet', 2], ['verdant', 2], ['slate', 2], ['jade', 2], ['violet_orchid', 1], ['verdant_acid', 1], ['plum', 1]],
    'a blue giant':    [['azure', 4], ['azure_ice', 2], ['violet', 2], ['slate', 2], ['plum', 1]],
}
# the ranges a system's nebulae roll in (its region's seed): how big (higher: smaller, more), how much open sky between,
# soft clouds to thin wisps, long streamers, how bright, the glow round them, swirl, the warp of the field; the galaxy's
# band; how tightly the middle band hugs the plane; how many great clouds gather
SPACE = {'freq': [1.75, 2.5], 'sparse': [0.62, 0.86], 'wisp': [0.2, 0.95], 'tendril': [0.0, 4.5], 'bright': [1.2, 3.0],
         'fog': [0.05, 0.5], 'turb': [0.25, 2.0], 'distort': [0.01, 0.2], 'band': [0.35, 0.85], 'centre': 2.5, 'hearts': [1, 4]}
# rings: about a third of the far worlds (giants more often), their edges in the world's radii, how solid
RINGS = {'chance': 0.3, 'gasChance': 0.7, 'inner': [1.25, 1.6], 'outer': [1.8, 2.7], 'alpha': [0.5, 0.9]}

def sky(day, dusk, night, thick, clouds):
    keys = ['upper', 'sky', 'solar', 'horizon', 'sun', 'fog', 'light']
    return {'thick': thick, 'clouds': clouds, 'day': dict(zip(keys, day)), 'dusk': dict(zip(keys, dusk)), 'night': dict(zip(keys, night))}

# more skies of air: the horizon the palest, the fog darker and often the sky's complement, the sun a warm white, the
# night blue-lit (upper, sky, solar, horizon, sun, fog, light)
AIRS = {
    'lilac':      sky(['#b890d8', '#e8c0f8', '#fff0ff', '#f4e8ff', '#fffee0', '#8a6a9a', '#fff0ff'],
                      ['#4a4aa0', '#a888a8', '#ffb090', '#ffc0a8', '#ff7040', '#5a4060', '#f0a8a0'],
                      ['#1a2a6a', '#0a0c20', '#0a0c20', '#10102a', '#000000', '#080c1a', '#4a6ad0'], 0.3, 0.4),
    'mint':       sky(['#70c8a0', '#a8f8d8', '#f0fff8', '#d8fcff', '#fffee0', '#2c5a7a', '#f0fff8'],
                      ['#3a5aa0', '#90a890', '#ffb880', '#ffc8a0', '#ff7a40', '#3a4a50', '#f0b090'],
                      ['#0c2a4a', '#050f18', '#050f18', '#08141e', '#000000', '#040e16', '#3a7ad0'], 0.3, 0.45),
    'tangerine':  sky(['#e85a10', '#f88a40', '#fff8c0', '#fff4a0', '#fffee0', '#467f8f', '#fff0d8'],
                      ['#3a2a6a', '#9a5a40', '#ffa050', '#ffb070', '#ff5020', '#4a3040', '#f09060'],
                      ['#1a1438', '#0c0810', '#0c0810', '#160c18', '#000000', '#0a0610', '#5a5aa0'], 0.26, 0.25),
    'coral':      sky(['#f05a80', '#ff8898', '#fff0f0', '#f0ff90', '#fffee0', '#2c82ca', '#fff0f0'],
                      ['#4a3a90', '#a07080', '#ffa070', '#ffc090', '#ff6030', '#4a3a60', '#f0a090'],
                      ['#1a1a4a', '#0a0814', '#0a0814', '#120c20', '#000000', '#080610', '#5a5ab0'], 0.28, 0.35),
    'lemon':      sky(['#e0d070', '#f8ffa8', '#fffff0', '#f8ffd8', '#f4f0c8', '#227280', '#fffff0'],
                      ['#4a4a8a', '#a09860', '#ffc070', '#ffd090', '#ff8a30', '#3a4040', '#f0c080'],
                      ['#10243a', '#060c12', '#060c12', '#0a1218', '#000000', '#050a10', '#3a7aa0'], 0.32, 0.4),
    'periwinkle': sky(['#d080f8', '#a8acff', '#f8f0ff', '#40a8ff', '#fffee0', '#414d8a', '#f4f0ff'],
                      ['#3a3a90', '#8a78b0', '#ffa0a0', '#ffb0b0', '#ff6050', '#3a3a6a', '#e0a0c0'],
                      ['#141c5a', '#08081c', '#08081c', '#0c0c26', '#000000', '#06061a', '#5060e0'], 0.3, 0.35),
    'scarlet':    sky(['#9e3a18', '#d84a20', '#ffe0a0', '#fff070', '#fffee0', '#836338', '#ffe8d0'],
                      ['#3a1a3a', '#7a2a2a', '#ff8040', '#ff9050', '#ff4010', '#4a2020', '#e07050'],
                      ['#1a0c1a', '#0c0608', '#0c0608', '#140a0e', '#000000', '#0a0406', '#6a4a8a'], 0.24, 0.2),
    'emerald':    sky(['#30c878', '#70f8a8', '#f0fff0', '#d0ffa8', '#fffee0', '#1f3a86', '#f0fff0'],
                      ['#2a4a8a', '#7a9a70', '#ffb070', '#ffd090', '#ff7030', '#2a3a40', '#e8b080'],
                      ['#0a2a3a', '#041010', '#041010', '#061614', '#000000', '#040c0c', '#3a8aa0'], 0.32, 0.45),
}
AIR_CLOUDS = {'rust': 0.2, 'frost': 0.35, 'spore': 0.4, 'thane': 0.75, 'garden': 0.45}
AIR_BY_ARCH = {'dust': ['rust', 'tangerine', 'scarlet', 'coral'], 'frost': ['frost', 'periwinkle', 'mint', 'lilac'],
               'spore': ['spore', 'lemon', 'emerald', 'lilac'], 'garden': ['garden', 'mint', 'lilac', 'coral']}
LOOK_CLOUDS = {'rust_world': 0.15, 'dust_world': 0.15}


def line(k, v, w):
    return '    ' + json.dumps(k) + ':' + ' ' * max(1, w - len(k)) + json.dumps(v, separators=(', ', ': '))


def main():
    j = json.loads(P.read_text())
    j['palettes'].update(PALETTES)
    j['byStar'] = BY_STAR
    j['space'] = SPACE
    j['rings'] = RINGS
    for k, a in AIRS.items(): j['airSkies'][k] = a
    for k, c in AIR_CLOUDS.items():
        if k in j['airSkies']: j['airSkies'][k]['clouds'] = c
    j['airByArchetype'] = AIR_BY_ARCH
    for k, c in LOOK_CLOUDS.items():
        if k in j['looks']: j['looks'][k]['clouds'] = c
    doc = j['_doc']
    add = (' space: the ranges a star system\'s nebulae are rolled in from its region\'s seed (render/space_backdrop.cpp).'
           ' rings: the share of far worlds that wear rings (giants more often) and their ranges. An air sky\'s clouds:'
           ' its cloud deck\'s cover; airByArchetype lists the skies a far world of each kind picks from (by its own hash).')
    if 'space: the ranges' not in doc: j['_doc'] = doc + add
    # laid out by hand: a palette, a look, a sky's day/dusk/night to a line
    out = ['{', '  "_doc": ' + json.dumps(j['_doc']) + ',', '  "home": ' + json.dumps(j['home']) + ',', '  "palettes": {']
    out += [',\n'.join(line(k, v, 14) for k, v in j['palettes'].items())]
    out += ['  },', '  "byStar": {', ',\n'.join(line(k, v, 16) for k, v in j['byStar'].items()), '  },']
    out += ['  "space": ' + json.dumps(j['space'], separators=(', ', ': ')) + ',']
    out += ['  "rings": ' + json.dumps(j['rings'], separators=(', ', ': ')) + ',']
    airs = []
    for k, a in j['airSkies'].items():
        head = {kk: vv for kk, vv in a.items() if kk not in ('day', 'dusk', 'night')}
        s = '    ' + json.dumps(k) + ': ' + json.dumps(head, separators=(', ', ': '))[:-1]
        parts = [n for n in ('day', 'dusk', 'night') if n in a]
        if not parts: airs.append(s + '}'); continue
        s += ',\n' + ',\n'.join('      ' + json.dumps(n) + ':' + ' ' * (6 - len(n)) + json.dumps(a[n], separators=(', ', ': ')) for n in parts) + '}'
        airs.append(s)
    out += ['  "airSkies": {', ',\n'.join(airs), '  },']
    out += ['  "looks": {', ',\n'.join(line(k, v, 14) for k, v in j['looks'].items()), '  },']
    tail = [k for k in j if k not in ('_doc', 'home', 'palettes', 'byStar', 'space', 'rings', 'airSkies', 'looks')]
    out += [',\n'.join('  ' + json.dumps(k) + ': ' + json.dumps(j[k], separators=(', ', ': ')) for k in tail)]
    out += ['}', '']
    txt = '\n'.join(out)
    json.loads(txt)
    P.write_text(txt)
    print('sky_kit.json:', len(j['palettes']), 'palettes,', len(j['airSkies']), 'air skies')


if __name__ == '__main__':
    main()
