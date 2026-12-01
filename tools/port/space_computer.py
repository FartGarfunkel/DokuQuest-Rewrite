#!/usr/bin/env python3
"""tools/port/space_computer.py — the ship computer's blocks (sim/shipcomp.h): the computer (its program in its block,
running while switched on), the monitor (its screen drawn while a computer within 8 shows one: render/monitor_layer.cpp)
and the keyboard (type to the nearest computer). Made at the fabricator once it has power. Pictures:
tools/port/space_tiles.py. Idempotent; data_patches.py runs it.

  python3 tools/port/space_computer.py [data]"""
import json, pathlib, sys

def main(d):
    d = pathlib.Path(d)
    bj = json.loads((d / 'blocks.json').read_text())
    items = json.loads((d / 'items.json').read_text())
    bkeys = {b['key']: b for b in bj['blocks'] if isinstance(b, dict)}

    def block(key, base_key, upd, pop=()):
        b = dict(bkeys[base_key]); b.update(upd); b['key'] = key
        if key in bkeys:
            b['id'] = bkeys[key]['id']; bj['blocks'][b['id']] = b
        else:
            b['id'] = len(bj['blocks']); bj['blocks'].append(b)
            base_faces = bj['faces'][bkeys[base_key]['id']] if bkeys[base_key]['id'] < len(bj['faces']) else [0] * 6
            while len(bj['faces']) < b['id']: bj['faces'].append([0] * 6)
            bj['faces'].append(list(base_faces))
        for k in ('family', 'base') + tuple(pop): bj['blocks'][b['id']].pop(k, None)
        bkeys[key] = bj['blocks'][b['id']]

    block('ship_computer', 'furnace', {'name': 'Ship Computer', 'drop': 'ship_computer', 'hardness': 4, 'computer': True, 'sound': 'metal', 'light': 2,
                                       'tex': {'top': 'computer_side', 'bottom': 'computer_side', 'side': 'computer_side', 'front': 'computer_front'}}, ('furnace', 'carry'))
    block('computer_monitor', 'furnace', {'name': 'Monitor', 'drop': 'computer_monitor', 'hardness': 3, 'monitor': True, 'sound': 'glass',
                                          'tex': {'top': 'monitor_side', 'bottom': 'monitor_side', 'side': 'monitor_side', 'front': 'monitor_front'}}, ('furnace', 'carry'))
    block('computer_keyboard', 'smooth_stone_slab', {'name': 'Keyboard', 'drop': 'computer_keyboard', 'hardness': 1.5, 'keyboard': True, 'sound': 'metal',
                                                     'tex': {'top': 'keyboard_top', 'bottom': 'computer_side', 'side': 'computer_side'}, 'shapeKind': 1})
    # the waystation's services (sim/station.cpp): the fuel depot and the trade terminal open its trade (data/space/station.json),
    # the med bay heals you and clears your radiation
    for key, name, prop, front in [('fuel_depot', 'Fuel Depot', 'fuelDepot', 'depot_front'), ('med_bay', 'Med Bay', 'medBay', 'medbay_front'),
                                   ('trade_terminal', 'Trade Terminal', 'tradeTerminal', 'terminal_front'), ('shipyard', 'Shipyard Console', 'shipyard', 'shipyard_front'), ('job_board', 'Job Board', 'jobBoard', 'jobboard_front')]:
        block(key, 'furnace', {'name': name, 'drop': '', 'hardness': 50, 'tier': 4, 'needTier': True, prop: True, 'sound': 'metal',
                               'tex': {'top': 'station_side', 'bottom': 'station_side', 'side': 'station_side', 'front': front}}, ('furnace', 'carry'))
    # the redstone port: set against a computer, its program reads the signal coming in and gives one out (sim/shipcomp.cpp
    # device 4); a source like a struck target, its level kept in its meta
    block('redstone_port', 'furnace', {'name': 'Redstone Port', 'drop': 'redstone_port', 'hardness': 2, 'redstonePort': True, 'rs': 'target', 'sound': 'metal',
                                       'tex': {'top': 'rsport_top', 'bottom': 'computer_side', 'side': 'rsport_side', 'front': 'rsport_side'}}, ('furnace', 'carry'))
    for key, name, desc in [('ship_computer', 'Ship Computer', 'A computer you can program. Use it to write and run its program; a monitor and a keyboard within 8 blocks are wired to it.'),
                            ('computer_monitor', 'Monitor', "Shows a ship computer's screen (one within 8 blocks)."),
                            ('computer_keyboard', 'Keyboard', 'Use it to type to the nearest ship computer.'),
                            ('redstone_port', 'Redstone Port', "Set it against a ship computer: its program reads the redstone signal coming into the port and gives one out (device 4).")]:
        items[key] = {'key': key, 'name': name, 'maxStack': 16, 'icon': 'block:' + key, 'block': key, 'desc': desc}
    rj = json.loads((d / 'recipes.json').read_text())
    rs = rj['recipes']
    rs[:] = [r for r in rs if not (isinstance(r, dict) and r.get('computerRecipe'))]
    idx = max(r.get('idx', 0) for r in rs if isinstance(r, dict)) + 1
    for r in [{'out': 'ship_computer', 'n': 1, 'shape': ['IGI', 'RQR', 'IRI'], 'key': {'I': 'iron_ingot', 'G': 'gold_ingot', 'R': 'redstone', 'Q': 'quartz'}, 'h': 3, 'w': 3},
              {'out': 'computer_monitor', 'n': 1, 'shape': ['III', 'IGI', 'IRI'], 'key': {'I': 'iron_ingot', 'G': 'glass_pane', 'R': 'redstone'}, 'h': 3, 'w': 3},
              {'out': 'computer_keyboard', 'n': 1, 'shape': ['BBB', 'IRI'], 'key': {'B': 'stone_button', 'I': 'iron_ingot', 'R': 'redstone'}, 'h': 2, 'w': 3},
              {'out': 'redstone_port', 'n': 1, 'shape': ['RTR', 'IQI'], 'key': {'R': 'redstone', 'T': 'redstone_torch', 'I': 'iron_ingot', 'Q': 'quartz'}, 'h': 2, 'w': 3}]:
        r.update({'idx': idx, 'computerRecipe': True, 'fabricator': True, 'shipLevel': 1}); idx += 1; rs.append(r)
    (d / 'recipes.json').write_text(json.dumps(rj, separators=(',', ':'), ensure_ascii=False))
    (d / 'blocks.json').write_text(json.dumps(bj, separators=(',', ':'), ensure_ascii=False))
    (d / 'items.json').write_text(json.dumps(items, separators=(',', ':'), ensure_ascii=False))
    print('space_computer: the computer, the monitor, the keyboard')

if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'data')
