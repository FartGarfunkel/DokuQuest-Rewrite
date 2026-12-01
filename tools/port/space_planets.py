#!/usr/bin/env python3
"""tools/port/space_planets.py — the home system's other worlds' blocks and materials, and the fuel chain (space, stage 4;
docs/research/PLANETS_FUEL_TRAVEL_NOTES.md 7): the Moon's regolith, moonsilver and frost fuel; Rust's heliotite and frozen
crude; Brimstone's fire opal and gas pockets; crude shale deep at home. Raw fuels go into the refinery (a furnace of its
own kind) and come out as fuel cells for the ship's tank. Pictures: tools/port/space_tiles.py. Idempotent; data_patches.py
runs it.

  python3 tools/port/space_planets.py [data]"""
import json, pathlib, sys

def main(d):
    d = pathlib.Path(d)
    bj = json.loads((d / 'blocks.json').read_text())
    items = json.loads((d / 'items.json').read_text())
    bkeys = {b['key']: b for b in bj['blocks'] if isinstance(b, dict)}

    def block(key, base_key, upd, drop_keys=('family', 'base')):
        b = dict(bkeys[base_key]); b.update(upd); b['key'] = key
        for k in ('f6',): b.pop(k, None)
        if key in bkeys:
            b['id'] = bkeys[key]['id']; bj['blocks'][b['id']] = b
        else:
            b['id'] = len(bj['blocks']); bj['blocks'].append(b)
            base_faces = bj['faces'][bkeys[base_key]['id']] if bkeys[base_key]['id'] < len(bj['faces']) else [0] * 6
            while len(bj['faces']) < b['id']: bj['faces'].append([0] * 6)
            bj['faces'].append(list(base_faces))
        for k in drop_keys: bj['blocks'][b['id']].pop(k, None)
        bkeys[key] = bj['blocks'][b['id']]
        items.setdefault(key, {'key': key, 'name': upd.get('name', key), 'maxStack': 64, 'icon': 'block:' + key, 'block': key})
        items[key].update({'name': upd.get('name', key), 'icon': 'block:' + key, 'block': key})

    # the worlds' ground and stones
    block('regolith', 'gravel', {'name': 'Regolith', 'tex': 'regolith', 'drop': 'regolith', 'hardness': 0.6, 'sound': 'sand', 'natural': True, 'terrain': True})
    block('crude_shale', 'stone', {'name': 'Crude Shale', 'tex': 'crude_shale', 'drop': 'crude_lump', 'hardness': 2.5, 'tier': 1, 'natural': True, 'terrain': True})
    block('moonsilver_ore', 'silver_ore', {'name': 'Moonsilver Ore', 'tex': 'moonsilver_ore', 'drop': 'raw_moonsilver', 'tier': 2, 'xp': 3})
    block('frost_fuel', 'silver_ore', {'name': 'Frost Fuel', 'tex': 'frost_fuel', 'drop': 'frost_chunk', 'tier': 2, 'light': 4, 'xp': 2, 'sound': 'glass'})
    block('heliotite_ore', 'gold_ore', {'name': 'Heliotite Ore', 'tex': 'heliotite_ore', 'drop': 'heliotite_shard', 'tier': 3, 'xp': 4})
    block('frozen_crude', 'packed_ice', {'name': 'Frozen Crude', 'tex': 'frozen_crude', 'drop': 'crude_lump', 'dropCount': [2, 2], 'tool': 'pickaxe', 'tier': 1, 'natural': True})
    block('fire_opal_ore', 'diamond_ore', {'name': 'Fire Opal Ore', 'tex': 'fire_opal_ore', 'drop': 'fire_opal', 'tier': 3, 'light': 3, 'xp': 6})
    block('gas_pocket', 'stone', {'name': 'Gas Pocket', 'tex': 'gas_pocket', 'drop': 'gas_cell', 'hardness': 2, 'tier': 1, 'gasPocket': True, 'natural': True})
    # the refinery: raw fuels in, fuel cells out (a furnace of its own kind: sim/worldsys.cpp smeltResult "refinery")
    block('refinery', 'furnace', {'name': 'Refinery', 'tex': {'top': 'refinery_top', 'bottom': 'refinery_side', 'side': 'refinery_side', 'front': 'refinery_front'},
                                  'drop': 'refinery', 'hardness': 4, 'furnace': 'refinery', 'carry': False})
    # materials
    mats = [('crude_lump', 'Crude Lump', 'Oily rock from deep down. Refine it into a fuel cell.', 64, None),
            ('frost_chunk', 'Frost Fuel', "A shard of the Moon's frozen fuel. Refined, it makes two fuel cells.", 64, None),
            ('gas_cell', 'Gas Cell', 'Gas from a sealed pocket in volcanic rock. Refined, it makes three fuel cells.', 16, None),
            ('fuel_cell', 'Fuel Cell', "Refined fuel for the ship's tank. Use it on the fuel tank aboard.", 16, None),
            ('raw_moonsilver', 'Raw Moonsilver', 'Smelt it into a moonsilver ingot.', 64, None),
            ('moonsilver_ingot', 'Moonsilver Ingot', 'A light, bright metal from deep under the Moon.', 64, None),
            ('heliotite_shard', 'Heliotite Shard', "Rust's sun-coloured crystal. Alloyed with copper and gold it makes sunbrass.", 64, None),
            ('sunbrass_ingot', 'Sunbrass Ingot', 'Heliotite alloyed with copper and gold: it shrugs off heat and radiation.', 64, None),
            ('fire_opal', 'Fire Opal', "A stone with fire inside it, from beside Brimstone's lava.", 64, 'epic')]
    for key, name, desc, ms, rar in mats:
        it = {'key': key, 'name': name, 'maxStack': ms, 'icon': key, 'desc': desc}
        if rar: it['rarity'] = rar
        items[key] = it
    items['crude_lump']['fuel'] = 8   # (it burns in a furnace too, well)
    rj = json.loads((d / 'recipes.json').read_text())
    rj.setdefault('smelting', {})['raw_moonsilver'] = 'moonsilver_ingot'
    rj['refining'] = {'crude_lump': ['fuel_cell', 1], 'frost_chunk': ['fuel_cell', 2], 'gas_cell': ['fuel_cell', 3]}
    rs = rj['recipes']
    rs[:] = [r for r in rs if not (isinstance(r, dict) and r.get('planets'))]
    idx = max(r.get('idx', 0) for r in rs if isinstance(r, dict)) + 1
    for r in [{'out': 'refinery', 'n': 1, 'shape': ['IHI', 'IFI', 'CCC'], 'key': {'I': 'iron_ingot', 'H': 'hopper', 'F': 'blast_furnace', 'C': 'copper_ingot'}, 'h': 3, 'w': 3},
              {'out': 'sunbrass_ingot', 'n': 2, 'items': ['heliotite_shard', 'heliotite_shard', 'copper_ingot', 'gold_ingot'], 'h': 2, 'w': 2}]:
        r.update({'idx': idx, 'planets': True}); idx += 1; rs.append(r)
    (d / 'recipes.json').write_text(json.dumps(rj, separators=(',', ':'), ensure_ascii=False))
    (d / 'blocks.json').write_text(json.dumps(bj, separators=(',', ':'), ensure_ascii=False))
    (d / 'items.json').write_text(json.dumps(items, separators=(',', ':'), ensure_ascii=False))
    print('space_planets: the worlds\' blocks, materials and the fuel chain')

if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'data')
