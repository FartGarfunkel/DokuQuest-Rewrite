#!/usr/bin/env python3
"""tools/port/space_modules.py — the suit's modules (sim/suit_modules.cpp; docs/research/SPACE_IDEAS_2.md b.6): small parts
set in the suit's sockets (one a Mk: the Patchwork suit has one, the Starborn five). Use one from your hand to fit it to
the suit you wear; a suit bench takes them out again. Made at the ship's fabricator once the hull is mended, or bought at
the waystation. Each item's "suitModule" says what it does (sim/suit.cpp reads it):
  air: the helmet's tank grows by that share; cold / heat: degrees more the suit keeps out on that side; rad: radiation
  shield; fall: the share of a fall's harm taken off; signal: the ship's beacon reaches you 32 blocks under the ground;
  gel: a hazard hurting you is healed a little every 8 seconds; spores: poison air breathes as thin.
Pictures: tools/port/space_tiles.py. Also the suit bench. Idempotent; data_patches.py runs it.

  python3 tools/port/space_modules.py [data]"""
import json, pathlib, sys

MODULES = [
 ('mod_air_reserve', 'Air Reserve Module', {'air': 0.5}, 'The helmet holds half again as much air.', {'shape': ['ICI', 'C C', 'ICI'], 'key': {'I': 'iron_ingot', 'C': 'pack_canister'}}),
 ('mod_heater', 'Heater Module', {'cold': 40}, 'The suit keeps out 40 degrees more cold.', {'shape': ['CRC', 'RMR', 'CRC'], 'key': {'C': 'copper_ingot', 'R': 'redstone', 'M': 'magma_cream'}}),
 ('mod_cooler', 'Cooler Module', {'heat': 40}, 'The suit keeps out 40 degrees more heat.', {'shape': ['CRC', 'RPR', 'CRC'], 'key': {'C': 'copper_ingot', 'R': 'redstone', 'P': 'packed_ice'}}),
 ('mod_rad_baffle', 'Radiation Baffle', {'rad': 1}, 'One more step of radiation kept out.', {'shape': ['MIM', 'IGI', 'MIM'], 'key': {'M': 'moonsilver_ingot', 'I': 'iron_ingot', 'G': 'gold_ingot'}}),
 ('mod_shock_pads', 'Shock Pads', {'fall': 0.5}, "Half a fall's harm taken off.", {'shape': ['LSL', 'SWS', 'LSL'], 'key': {'L': 'leather', 'S': 'slime_ball', 'W': 'wool'}}),
 ('mod_signal_booster', 'Signal Booster', {'signal': True}, "The ship's beacon reaches you up to 32 blocks under the ground.", {'shape': [' A ', 'CRC', 'CGC'], 'key': {'A': 'amethyst_shard', 'C': 'copper_ingot', 'R': 'redstone', 'G': 'glowstone_dust'}}),
 ('mod_med_gel', 'Med-Gel Module', {'gel': True}, 'While cold, heat or radiation hurts you, it heals you a little every 8 seconds.', {'shape': ['SBS', 'MHM', 'SBS'], 'key': {'S': 'slime_ball', 'B': 'glass_bottle', 'M': 'glistering_melon_slice', 'H': 'honey_bottle'}}),
 ('mod_spore_filter', 'Spore Filter', {'spores': True}, 'Poison air breathes as thin air.', {'shape': ['PCP', 'CWC', 'PCP'], 'key': {'P': 'paper', 'C': 'charcoal', 'W': 'wool'}}),
]

def main(d):
    d = pathlib.Path(d)
    items = json.loads((d / 'items.json').read_text())
    for key, name, eff, desc, _ in MODULES:
        items[key] = {'key': key, 'name': name, 'maxStack': 16, 'icon': key, 'rarity': 'uncommon', 'suitModule': eff, 'desc': desc + ' Use it to fit it to the suit you wear.'}
    rj = json.loads((d / 'recipes.json').read_text()); rs = rj['recipes']
    rs[:] = [r for r in rs if not (isinstance(r, dict) and r.get('suitModule'))]
    idx = max(r.get('idx', 0) for r in rs if isinstance(r, dict)) + 1
    for key, _, _, _, rec in MODULES:
        r = {'out': key, 'n': 1, 'h': 3, 'w': 3, 'idx': idx, 'suitModule': True, 'fabricator': True, 'shipLevel': 3, 'group': 'armor'}; r.update(rec); idx += 1; rs.append(r)
    # the suit bench: takes the modules out of the suit you wear (the waystation has one; the fabricator makes them)
    bj = json.loads((d / 'blocks.json').read_text())
    bkeys = {b['key']: b for b in bj['blocks'] if isinstance(b, dict)}
    b = dict(bkeys['furnace']); b.update({'key': 'suit_bench', 'name': 'Suit Bench', 'drop': 'suit_bench', 'hardness': 3, 'suitBench': True, 'sound': 'metal',
                                         'tex': {'top': 'station_side', 'bottom': 'station_side', 'side': 'station_side', 'front': 'suitbench_front'}})
    for k in ('furnace', 'carry', 'family', 'base', 'f6'): b.pop(k, None)
    if 'suit_bench' in bkeys: b['id'] = bkeys['suit_bench']['id']; bj['blocks'][b['id']] = b
    else:
        b['id'] = len(bj['blocks']); bj['blocks'].append(b)
        while len(bj['faces']) < b['id']: bj['faces'].append([0] * 6)
        bj['faces'].append(list(bj['faces'][bkeys['furnace']['id']]))
    items['suit_bench'] = {'key': 'suit_bench', 'name': 'Suit Bench', 'maxStack': 64, 'icon': 'block:suit_bench', 'block': 'suit_bench'}
    # the life support unit: set in the wall or floor of a sealed room on another world, it keeps the room's air good, warm and
    # shielded (sim/rooms.h inLifeSupportedRoom); use it to see whether its room is sealed
    bkeys = {x['key']: x for x in bj['blocks'] if isinstance(x, dict)}
    b = dict(bkeys['furnace']); b.update({'key': 'life_support', 'name': 'Life Support Unit', 'drop': 'life_support', 'hardness': 3, 'lifeSupport': True, 'sound': 'metal', 'light': 6,
                                         'tex': {'top': 'station_side', 'bottom': 'station_side', 'side': 'station_side', 'front': 'lifesupport_front'}})
    for k in ('furnace', 'carry', 'family', 'base', 'f6'): b.pop(k, None)
    if 'life_support' in bkeys: b['id'] = bkeys['life_support']['id']; bj['blocks'][b['id']] = b
    else:
        b['id'] = len(bj['blocks']); bj['blocks'].append(b)
        while len(bj['faces']) < b['id']: bj['faces'].append([0] * 6)
        bj['faces'].append(list(bj['faces'][bkeys['furnace']['id']]))
    items['life_support'] = {'key': 'life_support', 'name': 'Life Support Unit', 'maxStack': 64, 'icon': 'block:life_support', 'block': 'life_support',
                             'desc': "Set it in the wall or floor of a sealed room on another world: the room's air stays good, warm and shielded. Use it to see whether its room is sealed."}
    # breathleaf: a plant that keeps a sealed room's air good by itself (a greenhouse on another world, no unit needed)
    bkeys = {x['key']: x for x in bj['blocks'] if isinstance(x, dict)}
    b = dict(bkeys['fern']); b.update({'key': 'breathleaf', 'name': 'Breathleaf', 'tex': 'breathleaf', 'drop': 'breathleaf', 'replaceable': False, 'lifeSupport': True, 'light': 3})
    for k in ('tint', 'natural', 'family', 'base', 'f6'): b.pop(k, None)
    if 'breathleaf' in bkeys: b['id'] = bkeys['breathleaf']['id']; bj['blocks'][b['id']] = b
    else:
        b['id'] = len(bj['blocks']); bj['blocks'].append(b)
        while len(bj['faces']) < b['id']: bj['faces'].append([0] * 6)
        bj['faces'].append(list(bj['faces'][bkeys['fern']['id']]))
    items['breathleaf'] = {'key': 'breathleaf', 'name': 'Breathleaf', 'maxStack': 64, 'icon': 'block:breathleaf', 'block': 'breathleaf',
                           'desc': "A plant that breathes out good air. Grown in a sealed room on another world it keeps the room's air good, as a life support unit does: a greenhouse that needs nothing else."}
    rs.append({'out': 'breathleaf', 'n': 2, 'shape': ['VMV', ' S '], 'key': {'V': 'vine', 'M': 'moss_block', 'S': 'slime_ball'}, 'h': 2, 'w': 3, 'idx': idx + 3, 'suitModule': True})
    items['air_canister'] = {'key': 'air_canister', 'name': 'Air Canister', 'maxStack': 16, 'icon': 'air_canister', 'airCanister': 60,
                             'desc': "A minute of air for your helmet's tank. Use it while you wear the helmet."}
    rs.append({'out': 'life_support', 'n': 1, 'shape': ['IGI', 'RCR', 'IGI'], 'key': {'I': 'iron_ingot', 'G': 'glass', 'R': 'redstone', 'C': 'copper_block'}, 'h': 3, 'w': 3,
               'idx': idx + 1, 'suitModule': True, 'fabricator': True, 'shipLevel': 3})
    rs.append({'out': 'air_canister', 'n': 2, 'shape': [' I ', 'IBI', ' F '], 'key': {'I': 'iron_nugget', 'B': 'glass_bottle', 'F': '#ice_fuel'}, 'h': 3, 'w': 3,
               'idx': idx + 2, 'suitModule': True, 'fabricator': True, 'shipLevel': 3})
    rj.setdefault('tags', {}).pop('ice_fuel', None); rj['tags']['#ice_fuel'] = ['ice', 'packed_ice', 'frost_chunk', 'snowball']
    rs.append({'out': 'suit_bench', 'n': 1, 'shape': ['III', 'RTR', 'III'], 'key': {'I': 'iron_ingot', 'R': 'redstone', 'T': 'crafting_table'}, 'h': 3, 'w': 3,
               'idx': idx, 'suitModule': True, 'fabricator': True, 'shipLevel': 3})
    (d / 'blocks.json').write_text(json.dumps(bj, separators=(',', ':'), ensure_ascii=False))
    (d / 'recipes.json').write_text(json.dumps(rj, separators=(',', ':'), ensure_ascii=False))
    (d / 'items.json').write_text(json.dumps(items, separators=(',', ':'), ensure_ascii=False))
    print('space_modules: %d suit modules and the suit bench' % len(MODULES))

if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'data')
