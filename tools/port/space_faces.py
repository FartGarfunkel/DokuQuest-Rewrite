#!/usr/bin/env python3
"""tools/port/space_faces.py — the space kit's pictures made known to the game (data/tiles.json: each picture a tile,
data/packmap.json: our own, a pack's of the same name first) and its blocks' six faces set from their pictures (a block's
faces are tiles, not names: +x, -x, top, bottom, front (+z), -z). Runs after the other space patches (data_patches.py).
Idempotent.

  python3 tools/port/space_faces.py [data]"""
import json, pathlib, sys

BLOCK_PICS = ['regolith', 'crude_shale', 'moonsilver_ore', 'frost_fuel', 'heliotite_ore', 'frozen_crude', 'fire_opal_ore', 'gas_pocket',
              'refinery_front', 'refinery_side', 'refinery_top', 'fuel_tank', 'computer_front', 'computer_side', 'monitor_front', 'monitor_side',
              'keyboard_top', 'station_side', 'depot_front', 'medbay_front', 'terminal_front', 'shipyard_front', 'suitbench_front', 'jobboard_front', 'nebulite_ore', 'lifesupport_front', 'rsport_side', 'rsport_top', 'breathleaf', 'keel_side', 'keel_top']
ITEM_PICS = ['copper_wire', 'circuit_board', 'logic_core', 'copper_coil', 'ore_scanner', 'hull_welder', 'air_canister', 'ship_wrench', 'nebulite_shard', 'mod_air_reserve', 'mod_heater', 'mod_cooler', 'mod_rad_baffle', 'mod_shock_pads', 'mod_signal_booster', 'mod_med_gel', 'mod_spore_filter', 'keel_kit_mk2', 'keel_kit_mk3', 'star_chart', 'crude_lump', 'frost_chunk', 'gas_cell', 'fuel_cell', 'raw_moonsilver', 'moonsilver_ingot', 'heliotite_shard', 'sunbrass_ingot', 'fire_opal']
BLOCKS = ['regolith', 'crude_shale', 'moonsilver_ore', 'frost_fuel', 'heliotite_ore', 'frozen_crude', 'fire_opal_ore', 'gas_pocket',
          'refinery', 'fuel_tank', 'ship_computer', 'computer_monitor', 'computer_keyboard', 'fuel_depot', 'med_bay', 'trade_terminal', 'shipyard', 'suit_bench', 'job_board', 'nebulite_ore', 'life_support', 'redstone_port', 'breathleaf', 'ship_keel']

def hull_keys():   # the ship-building blocks (tools/port/space_hull.py): each its own picture of the same name
    import importlib.util
    sp = importlib.util.spec_from_file_location('space_hull', pathlib.Path(__file__).with_name('space_hull.py'))
    m = importlib.util.module_from_spec(sp); sp.loader.exec_module(m)
    return m.keys()

def kit():   # the ship block kit (tools/port/ship_kit.py): its pictures and its blocks
    import importlib.util
    sp = importlib.util.spec_from_file_location('ship_kit', pathlib.Path(__file__).with_name('ship_kit.py'))
    m = importlib.util.module_from_spec(sp); sp.loader.exec_module(m)
    return m.pictures(), m.blocks() + list(m.restyled()), m.item_pictures(), m.uppers()

def main(d):
    d = pathlib.Path(d)
    HULL = hull_keys()
    KIT_PICS, KIT_BLOCKS, KIT_ITEM_PICS, KIT_UPPERS = kit()
    tj = json.loads((d / 'tiles.json').read_text()); pm = json.loads((d / 'packmap.json').read_text())
    bj = json.loads((d / 'blocks.json').read_text())
    names, files = tj['names'], tj['files']
    tj['res'] += [32] * max(0, tj['count'] - len(tj['res']))
    entry = {e[0]: i for i, e in enumerate(pm)}
    def tile(name, kind):
        rel = 'textures/%s/%s.png' % (kind, name)
        if not (d / rel).exists(): raise SystemExit('space_faces.py: no picture %s (run tools/port/space_tiles.py first)' % rel)
        if name not in names:
            names[name] = tj['count']; files.append(rel); tj['res'].append(32); tj['count'] += 1
        e = [name, [name], [name]]
        if name in entry: pm[entry[name]] = e
        else: entry[name] = len(pm); pm.append(e)
        return names[name]
    for n in BLOCK_PICS + HULL + KIT_PICS: tile(n, 'block')
    for n in ITEM_PICS + KIT_ITEM_PICS: tile(n, 'item')
    faces = bj['faces']
    while len(faces) < len(bj['blocks']): faces.append(None)
    byKey = {b['key']: b for b in bj['blocks'] if isinstance(b, dict)}
    for key in BLOCKS + HULL + KIT_BLOCKS:
        b = byKey.get(key)
        if not b: continue
        t = b.get('tex')
        if isinstance(t, str): f = [names[t]] * 6
        else:
            side = names[t.get('side', t.get('top'))]; top = names[t.get('top', t.get('side'))]; bottom = names[t.get('bottom', t.get('top', t.get('side')))]
            front = names[t['front']] if 'front' in t else side
            f = [side, side, top, bottom, front, side]
        faces[b['id']] = f
        if key in KIT_UPPERS: b['upperTile'] = names[KIT_UPPERS[key]]   # (a door's upper half)
        if isinstance(t, dict) and isinstance(b.get('f6'), dict) and 'frontV' in t:   # (a six-way machine restyled by the kit)
            b['f6'] = {k: names[t[k]] for k in ('front', 'frontV', 'back', 'backOn', 'side', 'top') if k in t}
    (d / 'tiles.json').write_text(json.dumps(tj, separators=(',', ':'), ensure_ascii=False))
    (d / 'packmap.json').write_text(json.dumps(pm, separators=(',', ':'), ensure_ascii=False))
    (d / 'blocks.json').write_text(json.dumps(bj, separators=(',', ':'), ensure_ascii=False))
    print('space_faces: %d pictures, %d blocks\' faces' % (len(BLOCK_PICS) + len(ITEM_PICS) + len(HULL), len(BLOCKS) + len(HULL)))

if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'data')
