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

# the station's people (sim/station_folk.cpp): a creature drawn as a person of the creator's peoples
FOLK = {'model': 'raider', 'label': 'a spacer', 'hp': 20, 'w': 0.3, 'h': 1.8, 'speed': 2.2, 'npc': True, 'voice': 'villager', 'noDismember': True, 'noPush': True}

def line(item, n, price, flag=None):
    l = {'item': item, 'n': n, 'price': price}
    if flag: l['flag'] = flag
    return l

# the stalls beside the depot, the shipyard and the terminal (sim/station.cpp stationTrade): what each sells, then buys
STALLS = {
    'suit': {'sells': [line('patchwork_helmet', 1, 24), line('patchwork_suit', 1, 40), line('patchwork_boots', 1, 20), line('air_canister', 2, 4), line('pack_canister', 4, 4),
                       line('jetpack', 1, 48), line('thruster_pack', 1, 56), line('mod_air_reserve', 1, 20), line('mod_heater', 1, 24), line('mod_cooler', 1, 24),
                       line('mod_rad_baffle', 1, 32), line('mod_shock_pads', 1, 12), line('mod_signal_booster', 1, 28), line('mod_spore_filter', 1, 16)],
             'buys': [line('breathleaf', 4, 3)]},
    'tools': {'sells': [line('ore_scanner', 1, 16), line('hull_welder', 1, 20), line('ship_wrench', 1, 8), line('beam_pad', 2, 12)], 'buys': [line('ship_scrap', 8, 4)]},
    'tech': {'sells': [line('tech_scanner', 1, 30), line('tech_dash', 1, 36), line('tech_tumble', 1, 28), line('tech_jet_boost', 1, 52), line('tech_double_jump', 1, 44)],
             'buys': [line('logic_core', 1, 10)]},
    'goods': {'sells': [line('copper_wire', 4, 6), line('circuit_board', 2, 10), line('logic_core', 1, 18), line('copper_coil', 2, 8), line('fuel_cell', 2, 5)],
              'buys': [line('raw_moonsilver', 2, 5), line('heliotite_shard', 2, 5), line('fire_opal', 1, 14), line('crude_lump', 4, 4), line('frost_chunk', 2, 4)]},
    'lounge': {'sells': [line('star_chart', 1, 240, 'warden_moon'), line('nebulite_shard', 1, 30), line('sunbrass_ingot', 1, 20), line('moonsilver_ingot', 2, 8), line('fire_opal', 1, 18)],
               'buys': [line('nebulite_shard', 1, 20), line('sunbrass_ingot', 1, 12), line('fire_opal', 1, 12)]},
    'workshop': {'sells': [line('fabricator', 1, 40), line('suit_bench', 1, 16), line('refinery', 1, 32), line('life_support', 1, 24), line('ship_computer', 1, 24), line('fuel_tank', 1, 24)],
                 'buys': [line('ship_scrap', 8, 4)]},
    'med': {'sells': [line('mod_med_gel', 1, 36), line('breathleaf', 4, 6)], 'buys': []},
}

# what the station's people say (sim/station_folk.cpp folkLine): {system} {station} {sells} {wants} {economy} {name}
TALK = {
    'greet': ["Welcome aboard {station}.", "Mind the pads: ships come in fast round here.", "You came in on the scout? Neat little ship.", "Good to see a new face."],
    'keeper': {
        'depot': ["Fuel cells, canisters, refined to order. What'll it be?", "Crude and frost brought in, cells handed out. That's the trade."],
        'shipyard': ["Hull parts, fuel tanks, the tools to fit them. All paid from your account.", "Bring me ship scrap and I'll make it worth your while."],
        'suit': ["A good suit keeps you breathing. I've modules for heat, cold and worse.", "Canisters, packs, suits. Try the boots, they fit everyone."],
        'blueprints': ["Every part a builder can fit, drawn up and ready. Buy the plans, build it at the workshop by the pad.", "Want a better ship? It starts with a blueprint."],
        'tools': ["Scanners, welders, wrenches. The things that keep you alive out there.", "I'll take your ship scrap, too."],
        'terminal': ["The terminal has every price in {system}. Buy low, sell where they want it.", "{economy} station: {sells} are cheap here, {wants} sell well."],
        'jobs': ["The board's fresh every day. Deliveries and bounties, paid into your account.", "Take a job, come back, get paid. Simple."],
        'tech': ["Tech for the suit: a dash, a roll, a double jump. Fit it and go.", "Every chip here was tested. Mostly."],
        'goods': ["Wire, boards, cores, coils. The bits every machine needs.", "I buy what the worlds round here dig up."],
        'med': ["Lie down in a pod and it'll mend you, radiation and all.", "Breathleaf helps the lungs. Med gel helps everything else."],
        'workshop': ["The fabricator's free to use. Machines for your ship are mine to sell.", "Need a refinery aboard? I've one crated."],
        'lounge': ["Rare things, from far stars. Nothing here's cheap and nothing's fake.", "Find the warden on the Moon and I'll sell you a star chart."],
    },
    'economy': {
        'Mining': ["{system} digs: ore's cheap here, power's dear.", "Miners everywhere. Bring energy and they'll pay well."],
        'Power': ["{system} makes power. Energy's cheap, tech's what they want.", "The cells here are the cheapest you'll find."],
        'High tech': ["{system} builds tech. Bring components and name your price.", "Every gadget in the market was made a few decks down."],
        'Manufacturing': ["The yards in {system} eat minerals. Components come out cheap.", "Bring ore and you'll leave rich."],
        'Trading': ["{station} lives on trade: commodities cheap, exotics wanted.", "Everyone passes through here sooner or later."],
        'Scientific': ["The labs in {system} pay for alloys. Exotics are cheap.", "Half the folk aboard are scientists. They don't talk much."],
        'Fusion': ["{system} runs on fusion. Alloys come cheap, commodities sell well.", "The core here runs hot. Good for business."],
    },
    'wealth': [["Times are lean in {system}.", "Credits are tight here. Don't expect bargains."],
               ["{system} gets by.", "Business is steady."],
               ["{system} is doing well for itself.", "Money flows through here. Spend some."]],
    'conflict': [["Quiet out there. Long may it last."],
                 ["Some trouble on the outer routes lately. Keep your eyes open."],
                 ["Raiders have been seen near the outer worlds. Fly careful."],
                 ["Nobody's in charge out here. Watch your back and your cargo."]],
    'small': ["I've been on three stations this year. This one has the best coffee.", "The core's humming louder today. Probably nothing.",
              "Ever watched the ships come in from the mezzanine? Best view aboard.", "My sister flies a hauler. Never home.",
              "They say there's something at the middle of the galaxy. I'm not going to find out.", "If you're heading out, top up your fuel first."],
}

# the trade terminal's market (sim/market.h): each good, its category of the seven, its base value in coins, raw or made
def good(item, cat, base, raw=True): return {'item': item, 'cat': cat, 'base': base, 'raw': raw}
MARKET = [
    good('raw_moonsilver', 'minerals', 6), good('heliotite_shard', 'minerals', 7), good('coal', 'minerals', 2), good('iron_ingot', 'minerals', 4, False),
    good('copper_ingot', 'minerals', 4, False), good('tin_ingot', 'minerals', 5, False), good('quartz', 'minerals', 3),
    good('crude_lump', 'energy', 3), good('frost_chunk', 'energy', 3), good('gas_cell', 'energy', 6), good('fuel_cell', 'energy', 6, False),
    good('pack_canister', 'energy', 2, False), good('glowstone_dust', 'energy', 4),
    good('logic_core', 'tech', 18, False), good('circuit_board', 'tech', 9, False), good('ore_scanner', 'tech', 14, False), good('redstone', 'tech', 2),
    good('copper_wire', 'components', 3, False), good('copper_coil', 'components', 6, False), good('ship_scrap', 'components', 1),
    good('leather', 'commodities', 3), good('wool', 'commodities', 2), good('bread', 'commodities', 2, False), good('paper', 'commodities', 1, False),
    good('sugar', 'commodities', 1), good('wheat', 'commodities', 1), good('breathleaf', 'commodities', 3),
    good('fire_opal', 'exotics', 16), good('nebulite_shard', 'exotics', 26), good('amethyst_shard', 'exotics', 5), good('ender_pearl', 'exotics', 12),
    good('diamond', 'exotics', 20), good('emerald', 'exotics', 8),
    good('moonsilver_ingot', 'alloys', 10, False), good('sunbrass_ingot', 'alloys', 16, False), good('bronze_ingot', 'alloys', 6, False),
    good('steel_ingot', 'alloys', 8, False), good('gold_ingot', 'alloys', 9, False), good('cinderite_shard', 'alloys', 24),
]

def main(d):
    d = pathlib.Path(d)
    (d / 'space' / 'market.json').write_text(json.dumps({'_doc': "The galaxy trade terminal's goods (sim/market.h; tools/port/station_kit.py): each an item, its category of the seven economies' (minerals, energy, tech, components, commodities, exotics, alloys), its base value in coins, raw or made (a made good's price moves more as it's sold).", 'goods': MARKET}, indent=1))
    mp = d / 'mobs.json'; mj = json.loads(mp.read_text()); mj['station_folk'] = FOLK; mp.write_text(json.dumps(mj, separators=(',', ':'), ensure_ascii=False))
    sp2 = d / 'space' / 'station.json'; st = json.loads(sp2.read_text())
    for k, v in STALLS.items(): st[k] = v
    st['talk'] = TALK
    sp2.write_text(json.dumps(st, indent=1, ensure_ascii=False))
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
