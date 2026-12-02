#!/usr/bin/env python3
"""tools/port/ship_paint.py — the ships' paint schemes (data/space/ship_paint.json; sim/ship_paint.h): a hull's main colour
(its rooms' plates), its second (the parts bolted on), its trim (the rims and frames), a stripe (along the flanks and across
the wing tips) and its lights (the azure trim lights take the scheme's), painted over the plates' own pictures so their
panel lines, rivets and worn edges stay (assets/shaders/ship_hull.glsl: the brightest edges worn back to the metal).

The colours are the open-space reference's own ship colour language (its paint, metal, light and pirate palettes: numbers
only), each held a little toward the Base pack's muted ramps (a fifth of the way to its own grey, never neon). Each starship
family has its own schemes, picked by a ship's seed (fighters red, orange and white; haulers the workhorse yellows and
olives; explorers white and pale blue with blue stripes; shuttles teal and cream; solar gold and ivory; exotics bright;
living ships grown purples and greens; interceptors pale grey with red lights; pirates dark metal with a loud stripe). The
player's ship keeps its gunmetal ("bare": no paint) until repainted at the workshop's paint rack; a dye used on one part
paints that part alone. Run alone, idempotent:  python3 tools/port/ship_paint.py [data]"""
import json, pathlib, sys

def held(hx, k=0.2):   # a colour held a fifth of the way toward its own grey (the pack's muted hand)
    r, g, b = (int(hx[i:i + 2], 16) for i in (0, 2, 4))
    l = 0.299 * r + 0.587 * g + 0.114 * b
    return '%02X%02X%02X' % tuple(int(round(c + (l - c) * k)) for c in (r, g, b))

def S(name, primary, secondary, trim, stripe, light):
    return {'name': name, 'primary': held(primary), 'secondary': held(secondary), 'trim': held(trim, 0.1), 'stripe': held(stripe), 'light': light}

# (paint: the reference's ship paint palette; metal: its dark metals; light: its light palette)
SCHEMES = {
    'bare': {'name': 'Gunmetal', 'bare': True},
    'red_white': S('Red and White', 'D2484A', 'E6E6E6', '3B3535', 'F3F3F3', 'F99797'),
    'orange_slate': S('Orange and Slate', 'FC853D', '4C4C4E', '2E2E2E', 'F4B928', 'F9C290'),
    'white_red': S('White and Red', 'E6E6E6', 'C74B43', '383838', 'D2484A', 'FFB0DC'),
    'crimson': S('Crimson', 'A03A46', '444444', '2A2A2A', 'FFBB66', 'FFACC8'),
    'yellow_olive': S('Yellow and Olive', 'F4B928', '647974', '333333', '3B3737', 'FFF0B6'),
    'amber_grey': S('Amber and Grey', 'FFA002', '5C5B62', '2B2B2B', 'E6E6E6', 'FFD9B0'),
    'olive_cream': S('Olive and Cream', '537157', 'FFDFB5', '303030', 'F4B928', 'E8FFC7'),
    'rust': S('Rust', 'C8593D', '5A5E5F', '312C2C', 'E6C592', 'FFB5A0'),
    'white_blue': S('White and Blue', 'EFF5FB', '416EB4', '39485D', '3D87DA', '94D5FD'),
    'ivory_sky': S('Ivory and Sky', 'FFDFB5', '6F8DED', '3A3C70', '416EB4', 'DCFEFF'),
    'pale_blue': S('Pale Blue', 'D5E2F1', '5B77A7', '2F363C', 'FC853D', 'B1D8FF'),
    'teal_cream': S('Teal and Cream', '91C4C7', 'FCF2CF', '2C4F4F', '3E8FCA', '97F9D8'),
    'navy_cream': S('Navy and Cream', '456087', 'E6C592', '232328', 'FFA002', 'B1D8FF'),
    'jade': S('Jade', '33826C', 'D5E2F1', '1D2327', 'F9EC11', 'B2FFC6'),
    'gold_ivory': S('Gold and Ivory', 'F7D06B', 'FCF2CF', '4F3422', 'FFA002', 'FFF0B6'),
    'lemon': S('Lemon', 'F9EC11', '3D87DA', '2A2A2A', 'E6E6E6', 'FEFFC6'),
    'coral': S('Coral', 'FB6B57', '91C4C7', '2C2C31', 'FCF2CF', 'FFD3E4'),
    'sky': S('Sky', '3D87DA', 'F9EC11', '29292E', 'FB6B57', 'CDFCFF'),
    'grown_violet': S('Grown Violet', '772B9D', '388667', '2C0A30', 'CE6844', 'CC93F9'),
    'grown_green': S('Grown Green', '388667', '905194', '135A2D', 'D17D29', 'B9FFF8'),
    'grown_plum': S('Grown Plum', '64065F', 'CE6844', '210454', '388667', 'FFB0DC'),
    'sentinel': S('Pale Grey', 'C2BCAF', '6B7065', '393836', 'BD3535', 'F99797'),
    'sentinel_dark': S('Steel', '747676', '3A3839', '212324', 'DA5858', 'F99797'),
    'pirate_red': S('Raider Red', '4A4B4B', '2C2C2B', '212324', 'BD3535', 'F99797'),
    'pirate_gold': S('Raider Gold', '524A47', '393836', '212324', 'DA9C36', 'FFD9B0'),
    'pirate_violet': S('Raider Violet', '3B3737', '4A4A49', '212324', 'AC3CB5', 'CC93F9'),
}
FAMILIES = {
    'fighter': ['red_white', 'orange_slate', 'white_red', 'crimson', 'rust'],
    'hauler': ['yellow_olive', 'amber_grey', 'olive_cream', 'rust', 'orange_slate'],
    'explorer': ['white_blue', 'ivory_sky', 'pale_blue', 'navy_cream'],
    'shuttle': ['teal_cream', 'navy_cream', 'jade', 'ivory_sky', 'amber_grey'],
    'solar': ['gold_ivory', 'ivory_sky', 'white_blue'],
    'exotic': ['lemon', 'coral', 'sky', 'gold_ivory'],
    'living': ['grown_violet', 'grown_green', 'grown_plum'],
    'interceptor': ['sentinel', 'sentinel_dark'],
    'pirate': ['pirate_red', 'pirate_gold', 'pirate_violet'],
    # the workshop's paint rack, in turn (the player's ship starts bare)
    'player': ['bare', 'red_white', 'white_blue', 'yellow_olive', 'teal_cream', 'orange_slate', 'navy_cream', 'gold_ivory', 'jade', 'crimson', 'sentinel'],
}
# a dye used on one part at the build pad paints it that colour (the reference's paint palette, nearest each dye)
DYES = {'white_dye': 'E6E6E6', 'light_gray_dye': 'B4B4B4', 'gray_dye': '5C5B62', 'black_dye': '2E2E2E', 'red_dye': 'D2484A', 'orange_dye': 'FC853D',
        'yellow_dye': 'F4B928', 'lime_dye': '98C89C', 'green_dye': '537157', 'cyan_dye': '91C4C7', 'light_blue_dye': '6F8DED', 'blue_dye': '416EB4',
        'purple_dye': '772B9D', 'magenta_dye': 'A03A46', 'pink_dye': 'E8707A', 'brown_dye': '945F3C'}

def main(d):
    d = pathlib.Path(d); (d / 'space').mkdir(exist_ok=True)
    out = {'_doc': "The ships' paint schemes (tools/port/ship_paint.py; sim/ship_paint.h): primary (the rooms' plates), secondary (the parts bolted on), trim (rims and frames), stripe, light (the trim lights); each starship family's schemes, the pirates', the workshop's paint rack's in turn; a dye's colour for one part. Hex RGB.",
           'schemes': SCHEMES, 'families': FAMILIES, 'dyes': {k: held(v) for k, v in DYES.items()}}
    (d / 'space' / 'ship_paint.json').write_text(json.dumps(out, indent=1))
    print('ship_paint: %d schemes, %d families, %d dyes' % (len(SCHEMES), len(FAMILIES), len(DYES)))

if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'data')
