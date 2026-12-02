#!/usr/bin/env python3
"""tools/port/ship_fittings.py — the ship's other interior fittings, after the open-space reference's corvette rooms (each a
wall's fitting there; here a piece you set on the deck against a wall, drawn as a low-poly prop: src/assets/
prop_ship_fittings.cpp; its boxes here for standing on and bumping into): the medi-pod, the waste unit, the living wall,
the cargo rack, the maintenance bench, the nutrition unit, the refiner unit, the mission radar and the mini portal (and the stations' stall counter made here too, for a ship's shop). Each
works as its kind does elsewhere: the medi-pod mends you (sim/station.cpp medBay), the waste unit is sat on, the cargo rack
holds a page of the ship's hold (sim/ship_hold.h), the bench is a crafting table, the nutrition unit cooks as a smoker, the
refiner refines by hand as the field refiner does (sim/refiner.h), the mini portal beams you down as the teleporter pad (sim/ship.cpp). Every picture is one
the game already has (the ship kit's metals). With their recipes. Idempotent; run alone on data/:

  python3 tools/port/ship_fittings.py [data]"""
import json, pathlib, sys

DARK, LIGHT = 'sk_metal_dark', 'sk_metal_light'

def box(x0, y0, z0, x1, y1, z1, side=DARK, end=None):   # (1/16 block; the back at z 0, where it stands against a wall)
    return {'b': [x0, y0, z0, x1, y1, z1], 'side': side, 'end': end or side}

SHAPES = {
    'sk_medi_pod_box': [box(1, 0, 0, 15, 8, 16, LIGHT), box(0, 8, 0, 16, 16, 4, LIGHT)],
    'sk_waste_unit_box': [box(3, 0, 2, 13, 7, 12, LIGHT), box(3, 0, 0, 13, 14, 3, LIGHT)],
    'sk_living_wall_box': [box(0, 0, 0, 16, 6, 6, LIGHT), box(0, 6, 0, 16, 16, 1)],
    'sk_cargo_rack_box': [box(0, 0, 1, 16, 16, 14, LIGHT)],
    'sk_maint_bench_box': [box(0, 0, 1, 16, 16, 15, LIGHT)],   # (its top at a standing worker's height, over its cell's)
    'sk_nutrition_unit_box': [box(0, 0, 1, 16, 8.5, 15, LIGHT), box(0, 8.5, 0, 16, 16, 4, LIGHT)],
    'sk_refiner_unit_box': [box(2, 0, 2, 14, 13, 14, LIGHT)],
    'sk_mission_radar_box': [box(2, 4, 0, 14, 14, 2)],
    'sk_mini_portal_box': [box(0, 0, 0, 16, 1.6, 16)],
    'sk_holo_shelf_box': [box(1, 0, 2, 15, 16, 12)],
    'sk_paint_rack_box': [box(0, 0, 1, 16, 16, 9)],
}

PROP = dict(render=6, opaque=False, facingModel=True, lightAtt=0, hull=True, tool='pickaxe', tier=1, hardness=3, sound='metal')
AZURE, AMBER, GREEN, WHITE = [0.561, 0.839, 1.0], [1.0, 0.706, 0.361], [0.42, 1.0, 0.54], [0.92, 0.95, 1.0]
# key -> (name, its picture, shape, prop, what it does)
NEW = {
    'sk_medi_pod': ('Medi-Pod', LIGHT, 'sk_medi_pod_box', 'medi_pod', dict(medBay=True, light=5, lightColor=AZURE)),
    'sk_waste_unit': ('Waste Unit', LIGHT, 'sk_waste_unit_box', 'waste_unit', dict(furniture='chair', seat=7)),
    'sk_living_wall': ('Living Wall', LIGHT, 'sk_living_wall_box', 'living_wall', dict(light=9, lightColor=WHITE, sound='grass')),
    'sk_cargo_rack': ('Cargo Rack', LIGHT, 'sk_cargo_rack_box', 'cargo_rack', dict(container=27, shipHold=True)),
    'sk_maint_bench': ('Maintenance Bench', DARK, 'sk_maint_bench_box', 'maint_bench', dict(table=True, light=4, lightColor=AMBER)),
    'sk_nutrition_unit': ('Nutrition Unit', LIGHT, 'sk_nutrition_unit_box', 'nutrition_unit', dict(furnace='smoker', light=5, lightColor=AMBER)),
    'sk_refiner_unit': ('Refiner Unit', LIGHT, 'sk_refiner_unit_box', 'refiner_unit', dict(refiner=1, light=6, lightColor=AMBER)),   # (a hopper, worked by hand: sim/refiner.h)
    'sk_mission_radar': ('Mission Radar', DARK, 'sk_mission_radar_box', 'mission_radar', dict(light=4, lightColor=GREEN)),
    'sk_mini_portal': ('Mini Portal', DARK, 'sk_mini_portal_box', 'mini_portal', dict(teleporter=True, light=8, lightColor=AZURE)),
    # (the station's build pad's shelf of parts, sim/ship_build_hands.h: no recipe, the station's own)
    'sk_holo_shelf': ('Holo Shelf', DARK, 'sk_holo_shelf_box', 'holo_shelf', dict(holoShelf=True, light=6, lightColor=AZURE, hardness=50)),
    # (the build pad's paint rack, sim/ship_paint.h: the ship's next paint scheme; the station's own)
    'sk_paint_rack': ('Paint Rack', DARK, 'sk_paint_rack_box', 'paint_rack', dict(paintRack=True, light=4, lightColor=AMBER, hardness=50)),
}
Pn = 'sk_hull_panel'
RECIPES = {
    'sk_medi_pod': (['GKG', 'LBL', 'PPP'], {'G': 'glass_pane', 'K': 'circuit_board', 'L': 'leather', 'B': 'white_bed', 'P': Pn}),
    'sk_waste_unit': (['P  ', 'PQP', ' P '], {'P': Pn, 'Q': 'quartz'}),
    'sk_living_wall': (['WLW', 'WLW', 'PDP'], {'W': 'stick', 'L': 'oak_leaves', 'D': 'dirt', 'P': Pn}),
    'sk_cargo_rack': (['PIP', 'CPC', 'PIP'], {'P': Pn, 'I': 'iron_ingot', 'C': 'chest'}),
    'sk_maint_bench': (['TTT', 'ICI', 'P P'], {'T': 'iron_ingot', 'I': 'iron_ingot', 'C': 'crafting_table', 'P': Pn}),
    'sk_nutrition_unit': (['PKP', 'PSP', 'PPP'], {'P': Pn, 'K': 'circuit_board', 'S': 'smoker'}),
    'sk_refiner_unit': (['PHP', 'PRP', 'PPP'], {'P': Pn, 'H': 'hopper', 'R': 'field_refiner'}),
    'sk_mission_radar': (['PGP', 'KRK', 'PPP'], {'P': Pn, 'G': 'glass_pane', 'K': 'circuit_board', 'R': 'compass'}),
    'sk_mini_portal': (['IGI', 'GTG', 'PPP'], {'I': 'iron_ingot', 'G': 'glass_pane', 'T': 'teleporter_pad', 'P': Pn}),
    # (the stations' stall counter, tools/port/station_kit.py: a ship's shop counter too, made here)
    'sk_shop_counter': (['TTT', 'P P', 'PPP'], {'T': 'sk_carbon_deck', 'P': Pn}),
}
DROP = ('seat', 'furniture', 'helm', 'translucent', 'selfCull', 'color', 'table', 'family', 'base', 'f6', 'furnace', 'carry', 'lowpoly',
        'shape', 'name', 'container', 'shipHold', 'medBay', 'teleporter', 'light', 'lightColor', 'refiner', 'holoShelf', 'paintRack')

def main(d):
    d = pathlib.Path(d)
    sp = d / 'shapes.json'; sj = json.loads(sp.read_text())
    for k, v in SHAPES.items(): sj['shapes'][k] = v
    sp.write_text(json.dumps(sj, indent=1))
    tj = json.loads((d / 'tiles.json').read_text()); names = tj['names']
    bj = json.loads((d / 'blocks.json').read_text()); items = json.loads((d / 'items.json').read_text())
    bkeys = {b['key']: b for b in bj['blocks'] if isinstance(b, dict)}
    for key, (name, tex, shape, prop, does) in NEW.items():
        b = dict(bkeys['sk_crew_seat'])
        for x in DROP: b.pop(x, None)
        b.update(PROP); b.update(does); b.update(name=name, tex=tex, shape=shape, lowpoly=prop, key=key, drop=key)
        if key in bkeys: b['id'] = bkeys[key]['id']; bj['blocks'][b['id']] = b
        else: b['id'] = len(bj['blocks']); bj['blocks'].append(b)
        while len(bj['faces']) <= b['id']: bj['faces'].append([0] * 6)
        bj['faces'][b['id']] = [names[tex]] * 6
        bkeys[key] = b
        items[key] = {'key': key, 'name': name, 'maxStack': 16, 'icon': 'block:' + key, 'block': key}
    (d / 'blocks.json').write_text(json.dumps(bj, separators=(',', ':'), ensure_ascii=False))
    (d / 'items.json').write_text(json.dumps(items, separators=(',', ':'), ensure_ascii=False))
    rp = d / 'recipes.json'; rj = json.loads(rp.read_text()); rs = rj['recipes']
    known = set(items) | set(bkeys)
    rs[:] = [r for r in rs if not (isinstance(r, dict) and r.get('shipFittings'))]
    for out, (shape, key) in RECIPES.items():
        key = {k: v for k, v in key.items() if v in known}   # (an ingredient the game hasn't: its slot left empty)
        shape = [''.join(c if c == ' ' or c in key else ' ' for c in row) for row in shape]
        rs.append({'group': 'building', 'h': len(shape), 'w': max(len(r) for r in shape), 'key': key, 'n': 1, 'out': out, 'shape': shape,
                   'shipFittings': True, 'idx': len(rs)})
    rp.write_text(json.dumps(rj, separators=(',', ':'), ensure_ascii=False))
    print('ship_fittings: %d fittings, %d shapes, %d recipes' % (len(NEW), len(SHAPES), len(RECIPES)))

if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'data')
