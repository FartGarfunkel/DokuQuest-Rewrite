#!/usr/bin/env python3
"""tools/port/station_kit.py — the stations' blocks (gen/station_realm.cpp builds the rooms with them): the docking field
across the mouth, the stalls' and decks' fittings drawn as low-poly props (src/assets/prop_station.cpp; their boxes here
for standing on and bumping into), the ship workshop's terminal and the blueprint vendor's, and the station's service
blocks (trade terminal, job board, shipyard, fuel depot, med bay) drawn as props instead of cubes. Every picture is one
the game already has (the Base pack's glass, the ship kit's metals). Idempotent; run alone on data/:

  python3 tools/port/station_kit.py [data]"""
import json, pathlib, sys

DARK, LIGHT = 'sk_metal_dark', 'sk_metal_light'

def box(x0, y0, z0, x1, y1, z1, side=DARK, end=None):   # (1/16 block; the back at -z, where it stands against a wall)
    return {'b': [x0, y0, z0, x1, y1, z1], 'side': side, 'end': end or side}

SHAPES = {
    'sk_railing': [box(0, 0, 11, 16, 17, 16, LIGHT)],
    'sk_shop_counter': [box(0, 0, 0, 16, 15.5, 16)],
    'sk_floodlight': [box(4, 3, 4, 12, 16, 12)],
    'sk_pad_post': [box(4, 0, 4, 12, 14, 12, LIGHT)],
    'sk_plant_pot': [box(4, 0, 4, 12, 10, 12, LIGHT)],
    'sk_bench': [box(0, 0, 3, 16, 8, 13)],
    'sk_standing_lamp': [box(6, 0, 6, 10, 16, 10, LIGHT)],
    'sk_kiosk': [box(3, 0, 3, 13, 16, 13)],
    'sk_job_board': [box(0, 1, 0, 16, 15, 2)],
    'sk_console': [box(0, 0, 1, 16, 14, 15)],
    'sk_pump': [box(2, 0, 2, 14, 16, 14)],
    'sk_med_pod': [box(2, 0, 2, 14, 16, 14, LIGHT)],
    'sk_stair': [box(0, 0, 0, 16, 8, 16), box(0, 8, 0, 16, 16, 8)],
}

PROP = dict(render=6, opaque=False, facingModel=True, lightAtt=0, hull=True, tool='pickaxe', tier=1, hardness=3, sound='metal')
# new blocks: key -> (the block it's made from, what it is)
NEW = {
    'sk_dock_field': ('light_blue_stained_glass', dict(name='Docking Field', light=9, lightColor=[0.561, 0.839, 1.0], hardness=50, drop='air', hull=True, dockField=True)),
    'sk_railing': ('sk_crew_seat', dict(PROP, name='Deck Railing', tex=LIGHT, shape='sk_railing', lowpoly='railing')),
    'sk_shop_counter': ('sk_crew_seat', dict(PROP, name='Stall Counter', tex=DARK, shape='sk_shop_counter', lowpoly='shop_counter', table=True)),
    'sk_floodlight': ('sk_crew_seat', dict(PROP, name='Pad Floodlight', tex=LIGHT, shape='sk_floodlight', lowpoly='floodlight', light=15, lightColor=[1.0, 0.83, 0.57])),
    'sk_pad_post': ('sk_crew_seat', dict(PROP, name='Pad Post', tex=LIGHT, shape='sk_pad_post', lowpoly='pad_post', light=6, lightColor=[1.0, 0.706, 0.361])),
    'sk_plant_pot': ('sk_crew_seat', dict(PROP, name='Plant Pot', tex=LIGHT, shape='sk_plant_pot', lowpoly='plant_pot', sound='stone')),
    'sk_bench': ('sk_crew_seat', dict(PROP, name='Concourse Bench', tex=DARK, shape='sk_bench', lowpoly='bench', furniture='chair', seat=5)),
    'sk_standing_lamp': ('sk_crew_seat', dict(PROP, name='Standing Lamp', tex=LIGHT, shape='sk_standing_lamp', lowpoly='standing_lamp', light=13, lightColor=[1.0, 0.83, 0.57])),
    'sk_workshop_terminal': ('sk_crew_seat', dict(PROP, name='Ship Workshop Terminal', tex=DARK, shape='sk_console', lowpoly='shipyard_console', shipWorkshop=True, light=5, lightColor=[0.561, 0.839, 1.0])),
    'sk_stair': ('sk_crew_seat', dict(PROP, name='Deck Stair', tex=DARK, shape='sk_stair', lowpoly='stair_step')),
    'sk_blueprint_terminal': ('sk_crew_seat', dict(PROP, name='Blueprint Terminal', tex=DARK, shape='sk_kiosk', lowpoly='kiosk_terminal', blueprintVendor=True, light=5, lightColor=[0.42, 1.0, 0.54])),
}
DROP = ('seat', 'furniture', 'helm', 'translucent', 'selfCull', 'color', 'table')   # (keys a base may bring that a new block mustn't keep)
# the station's own service blocks drawn as props (their use is the same: sim/station.cpp)
RESTYLE = {'trade_terminal': ('sk_kiosk', 'kiosk_terminal'), 'job_board': ('sk_job_board', 'job_board'), 'shipyard': ('sk_console', 'shipyard_console'),
           'fuel_depot': ('sk_pump', 'fuel_pump'), 'med_bay': ('sk_med_pod', 'med_pod')}

def main(d):
    d = pathlib.Path(d)
    sp = d / 'shapes.json'; sj = json.loads(sp.read_text())
    for k, v in SHAPES.items(): sj['shapes'][k] = v
    sp.write_text(json.dumps(sj, indent=1))
    tj = json.loads((d / 'tiles.json').read_text()); names = tj['names']
    bj = json.loads((d / 'blocks.json').read_text()); items = json.loads((d / 'items.json').read_text())
    bkeys = {b['key']: b for b in bj['blocks'] if isinstance(b, dict)}
    for key, (base, upd) in NEW.items():
        b = dict(bkeys[base])
        for x in (DROP if base == 'sk_crew_seat' else ()) + ('family', 'base', 'f6', 'furnace', 'carry', 'lowpoly', 'shape', 'name'): b.pop(x, None)
        b.update(upd); b['key'] = key
        b.pop('color', None)   # (no dye takes to it)
        if key in bkeys: b['id'] = bkeys[key]['id']; bj['blocks'][b['id']] = b
        else:
            b['id'] = len(bj['blocks']); bj['blocks'].append(b)
        while len(bj['faces']) <= b['id']: bj['faces'].append([0] * 6)
        t = b.get('tex', key)
        bj['faces'][b['id']] = [names[t]] * 6
        bkeys[key] = b
        if b.get('drop') != 'air':
            b['drop'] = key
            items[key] = {'key': key, 'name': upd['name'], 'maxStack': 64, 'icon': 'block:' + key, 'block': key}
    for key, (shape, prop) in RESTYLE.items():
        if key in bkeys:
            bkeys[key].update(dict(render=6, opaque=False, facingModel=True, lightAtt=0, shape=shape, lowpoly=prop)); bkeys[key].pop('shapeKind', None)
    (d / 'blocks.json').write_text(json.dumps(bj, separators=(',', ':'), ensure_ascii=False))
    (d / 'items.json').write_text(json.dumps(items, separators=(',', ':'), ensure_ascii=False))
    print('station_kit: %d blocks, %d restyled, %d shapes' % (len(NEW), len(RESTYLE), len(SHAPES)))

if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'data')
