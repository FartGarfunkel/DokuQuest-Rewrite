#!/usr/bin/env python3
"""tools/port/space_ship.py — the ship you start aboard (space, stage 2; sim/ship.cpp): its teleporter pad, which beams you
down to the world below, and the ship's beacon, carried to beam back up (idempotent; data_patches.py runs it).

  python3 tools/port/space_ship.py [data]"""
import json, pathlib, sys

def main(d):
    d = pathlib.Path(d)
    bj = json.loads((d / 'blocks.json').read_text())
    items = json.loads((d / 'items.json').read_text())
    bkeys = {b['key']: b for b in bj['blocks']}

    def block(key, base_key, upd):
        """a block like base_key with these changes (its faces the base's); already there: brought up to date in place"""
        b = dict(bkeys[base_key]); b.update(upd); b['key'] = key
        if key in bkeys:
            b['id'] = bkeys[key]['id']; bj['blocks'][b['id']] = b
        else:
            b['id'] = len(bj['blocks']); bj['blocks'].append(b)
            base_faces = bj['faces'][bkeys[base_key]['id']] if bkeys[base_key]['id'] < len(bj['faces']) else [0] * 6
            while len(bj['faces']) < b['id']: bj['faces'].append([0] * 6)
            bj['faces'].append(list(base_faces))
        bkeys[key] = b

    # the teleporter pad: a low glowing plate set in the deck (a slab of sea lantern); stood on and used, it beams you
    # down to the world below (sim/ship.cpp)
    block('teleporter_pad', 'sea_lantern', {'render': bkeys['smooth_stone_slab']['render'], 'shapeKind': 1, 'opaque': False, 'hardness': 5,
                                            'tool': 'pickaxe', 'tier': 1, 'drop': 'teleporter_pad', 'light': 11, 'name': 'Teleporter Pad',
                                            'teleporter': True})
    # (no slab family or base block: a block with those is carved from its base (world/carve_forms.cpp) and would be a
    #  half sea lantern, not a pad)
    for k in ('family', 'base'): bj['blocks'][bkeys['teleporter_pad']['id']].pop(k, None)
    items['teleporter_pad'] = {'key': 'teleporter_pad', 'name': 'Teleporter Pad', 'maxStack': 1, 'icon': 'block:teleporter_pad', 'block': 'teleporter_pad',
                               'desc': "Your ship's teleporter. Stand on it and use it to beam down to the world below."}
    # the breaker panel: the ship's main breaker, in the engine room's wall; thrown, the ship's power comes back
    block('breaker_panel', 'observer', {'name': 'Breaker Panel', 'drop': 'breaker_panel', 'hardness': 5, 'breakerPanel': True})
    items['breaker_panel'] = {'key': 'breaker_panel', 'name': 'Breaker Panel', 'maxStack': 1, 'icon': 'block:breaker_panel', 'block': 'breaker_panel',
                              'desc': "A ship's main breaker. Use it to throw the switch."}
    # a burnt-out panel aboard: where a system failed (sparking now and then); fit the salvaged part and the materials to it
    # and it's mended (data/space/repairs.json; sim/ship.cpp)
    block('ship_fault', 'coal_block', {'name': 'Burnt-Out Panel', 'drop': '', 'hardness': 50, 'tier': 4, 'needTier': True, 'shipFault': True, 'sound': 'metal'})
    # the ship's lost parts, salvaged from where they came down (debris sites), and the scrap of its hull
    # (each drawn by its own shape: "spaceModel", assets/item_lowpoly_space.cpp)
    parts = [('coupling_housing', 'Coupling Housing', 'coupling', 'The housing of the power couplings. Fit it to the burnt-out panel in the engine room.'),
             ('focus_lens', 'Focus Lens', 'lens', "The teleporter's focus. Fit it to the burnt-out panel by the pad."),
             ('pressure_seal', 'Pressure Seal', 'seal', 'A seal for the breached stern. Fit it to the burnt-out panel there.'),
             ('cargo_coil', 'Cargo Coil', 'coil', "The cargo beam's coil. Fit it to the burnt-out panel in the cabin."),
             ('drive_core', 'Drive Core', 'core', 'The heart of the drive. Fit it to the burnt-out panel in the engine room.'),
             ('tank_valve', 'Tank Valve', 'valve', "The fuel tank's valve. Fit it to the burnt-out panel by the tank.")]
    for key, name, model, desc in parts:
        items[key] = {'key': key, 'name': name, 'maxStack': 1, 'icon': key, 'spaceModel': model, 'shipPart': True, 'rarity': 'rare', 'desc': desc}
    items['ship_scrap'] = {'key': 'ship_scrap', 'name': 'Ship Scrap', 'maxStack': 64, 'icon': 'ship_scrap', 'spaceModel': 'scrap',
                           'desc': "Torn plating from your ship. It smelts down to iron."}

    # the fabricator: the ship's own workbench (a crafting grid that makes the suit kit and spare ship parts; sim/ship.cpp:
    # dark till the power couplings are mended). Its face the crafter's, none of the crafter's redstone
    block('fabricator', 'crafter', {'name': 'Fabricator', 'drop': 'fabricator', 'hardness': 5, 'table': True, 'fabricator': True})
    for k in ('container', 'rs'): bj['blocks'][bkeys['fabricator']['id']].pop(k, None)
    items['fabricator'] = {'key': 'fabricator', 'name': 'Fabricator', 'maxStack': 1, 'icon': 'block:fabricator', 'block': 'fabricator',
                           'desc': "The ship's fabricator: a crafting grid for the suit, its packs, and spare parts for the ship."}
    # a beam pad: set it on the ground; beam up from it once (with the beacon) and the teleporter can set you down on it
    block('beam_pad', 'sea_lantern', {'render': bkeys['smooth_stone_slab']['render'], 'shapeKind': 1, 'opaque': False, 'hardness': 4,
                                      'tool': 'pickaxe', 'tier': 1, 'drop': 'beam_pad', 'light': 9, 'name': 'Beam Pad', 'beamPad': True})
    for k in ('family', 'base'): bj['blocks'][bkeys['beam_pad']['id']].pop(k, None)
    items['beam_pad'] = {'key': 'beam_pad', 'name': 'Beam Pad', 'maxStack': 16, 'icon': 'block:beam_pad', 'block': 'beam_pad',
                         'desc': 'Set it down and beam up from it once: from then on the teleporter can set you down on it.'}
    # the fuel tank (repair 6 mends the burnt-out panel by the tank into it): fuel cells poured in (sim/ship.cpp)
    block('fuel_tank', 'iron_block', {'name': 'Fuel Tank', 'tex': 'fuel_tank', 'drop': '', 'hardness': 50, 'tier': 4, 'needTier': True, 'fuelTank': True, 'sound': 'metal'})
    # the navigation table (repair 7): the star charts, where the ship's trips are set (ui/nav_screen.cpp)
    block('nav_table', 'cartography_table', {'name': 'Navigation Table', 'drop': '', 'hardness': 50, 'tier': 4, 'needTier': True, 'navTable': True})
    for k in ('station', 'table', 'carry'): bj['blocks'][bkeys['nav_table']['id']].pop(k, None)
    # the ship's manual (a book: data/space/lore.json "ship_manual"), in the locker from the start
    items['ship_manual'] = {'key': 'ship_manual', 'name': "Ship's Manual", 'maxStack': 1, 'icon': 'lore_book', 'lore': 'ship_manual', 'rarity': 'uncommon',
                            'desc': 'Use it to read it: the panels, the repairs, the teleporter.'}
    # the ship's beacon: carried on the ground, used, it beams you back up to your ship's pad
    items['ship_beacon'] = {'key': 'ship_beacon', 'name': "Ship's Beacon", 'maxStack': 1, 'icon': 'ship_beacon', 'spaceModel': 'beacon', 'shipBeacon': True, 'rarity': 'uncommon',
                            'desc': 'Keyed to your ship. Use it to beam back up to its teleporter pad.'}

    # the hollow crystal: at the heart of a geode, a crystal with a space folded inside it (gen/decorate.cpp): the Pocket
    # Key's, the ender chest's and the end crystal's, in place of the Skylands' crystal
    block('hollow_crystal', 'amethyst_cluster', {'name': 'Hollow Crystal', 'drop': 'hollow_crystal', 'dropCount': [1, 1], 'light': 7, 'hollowCrystal': True})
    items['hollow_crystal'] = {'key': 'hollow_crystal', 'name': 'Hollow Crystal', 'maxStack': 64, 'icon': 'block:hollow_crystal', 'rarity': 'rare',
                               'desc': 'A crystal with a space folded inside it, grown at the heart of a geode. Look into it and it goes on further than it should.'}
    rj = json.loads((d / 'recipes.json').read_text())
    rj.setdefault('smelting', {})['ship_scrap'] = 'iron_nugget'   # (the scrap of the hull melts down to iron)
    rs = rj['recipes']
    rs[:] = [r for r in rs if not (isinstance(r, dict) and (r.get('hollow') or r.get('spare')))]
    idx = max(r.get('idx', 0) for r in rs if isinstance(r, dict)) + 1
    for r in [{'out': 'pocket_key', 'n': 1, 'shape': ['AGA', 'AOA', ' G '], 'key': {'A': 'hollow_crystal', 'G': 'gold_ingot', 'O': 'obsidian'}, 'h': 3, 'w': 3},
              {'out': 'ender_chest', 'n': 1, 'shape': ['OOO', 'OAO', 'OOO'], 'key': {'O': 'obsidian', 'A': 'hollow_crystal'}, 'h': 3, 'w': 3},
              {'out': 'end_crystal', 'n': 1, 'shape': ['GGG', 'GEG', 'GAG'], 'key': {'G': 'glass', 'E': 'ender_eye', 'A': 'hollow_crystal'}, 'group': 'misc', 'h': 3, 'w': 3}]:
        r['idx'] = idx; r['hollow'] = True; idx += 1; rs.append(r)
    for r in [{'out': 'beam_pad', 'n': 2, 'shape': ['GGG', 'IRI', 'III'], 'key': {'G': 'glass', 'I': 'iron_ingot', 'R': 'redstone_block'}, 'h': 3, 'w': 3}]:
        r.update({'idx': idx, 'spare': True, 'fabricator': True, 'shipLevel': 2}); idx += 1; rs.append(r)
    # spare parts at the fabricator, for one lost or burnt (about three times what fitting it takes: no dead ends)
    for r in [{'out': 'coupling_housing', 'shape': ['CRC', 'RBR', 'CRC'], 'key': {'C': 'copper_block', 'R': 'redstone', 'B': 'clay'}},
              {'out': 'focus_lens', 'shape': ['GQG', 'QEQ', 'GQG'], 'key': {'G': 'glass', 'Q': 'quartz', 'E': 'ender_eye'}},
              {'out': 'pressure_seal', 'shape': ['SIS', 'I I', 'SIS'], 'key': {'S': 'slime_block', 'I': 'iron_block'}},
              {'out': 'cargo_coil', 'shape': ['GQG', 'QDQ', 'GQG'], 'key': {'G': 'gold_block', 'Q': 'quartz_block', 'D': 'diamond'}},
              {'out': 'drive_core', 'shape': ['SMS', 'MCM', 'SMS'], 'key': {'S': 'steel_ingot', 'M': 'mithril_ingot', 'C': 'cinder_powder'}},
              {'out': 'tank_valve', 'shape': ['S S', 'OSO', 'S S'], 'key': {'S': 'steel_ingot', 'O': 'obsidian'}}]:
        r.update({'n': 1, 'h': 3, 'w': 3, 'idx': idx, 'spare': True, 'fabricator': True}); idx += 1; rs.append(r)
    (d / 'recipes.json').write_text(json.dumps(rj, separators=(',', ':'), ensure_ascii=False))
    (d / 'blocks.json').write_text(json.dumps(bj, separators=(',', ':'), ensure_ascii=False))
    (d / 'items.json').write_text(json.dumps(items, separators=(',', ':'), ensure_ascii=False))
    print("space_ship: the teleporter pad and the ship's beacon")

if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'data')
