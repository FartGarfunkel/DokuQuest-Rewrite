#!/usr/bin/env python3
"""tools/port/space_places.py — the places on the home system's other worlds (gen/planet_gen.cpp builds them from the
worlds' cards, data/space/bodies.json "places"): the Moon's old survey landers and its Silent Observatory, whose warden
(the Lunar Warden, sim/space_life.cpp wakes it) keeps the Star Chart; Rust's survey camps; Brimstone's drilling rigs. Their
books (data/space/lore.json), the Warden and the chart. Idempotent; data_patches.py runs it.

  python3 tools/port/space_places.py [data]"""
import json, pathlib, sys

LORE = {
 'lander_log': ["Survey Lander Log", "Day 1. Down safe in the grey. The ground is fine as flour and it gets into everything. Gravity a quarter of home's: I jump like a child.\n\nDay 3. Found the frost fuel the survey promised, deep down and in the dark floors of the craters where the sun never reaches. It burns cleaner than crude. The refinery makes two cells of every chunk.\n\nDay 6. There is a building on the plain to the east. Nobody built it. It has a dome, and a light in it at night. The mites stay away from it. I am going to look.\n\n(The rest of the log is blank.)"],
 'observatory': ["The Silent Observatory", "No one knows who raised the dome on the Moon's plain, or when. It is older than the oldest ship's log, and its telescope points at stars no chart at home has names for.\n\nIts warden does not sleep. It does not speak. It stands among the instruments and waits for whoever comes to read the charts it keeps, and it will not let them be read for nothing.\n\nThe charts, they say, show the way out of the home system altogether."],
 'survey_notes': ["Rust Survey Notes", "Camp set where the dust lies thinnest. The air here is thin but it is air: a helmet's tank lasts four times as long.\n\nHeliotite in the crust, sun-coloured, in veins between sixty and a hundred and thirty down. Alloyed with copper and gold it makes sunbrass, which shrugs off heat and the radiation both. The next suit will want it.\n\nAt night the crawlers come out of the canyons. Keep a light and a blade. The caps to the north and south hold frozen crude in the ice: fuel, if you can stand the cold."],
}

def main(d):
    d = pathlib.Path(d)
    p = d / 'space' / 'lore.json'; L = json.loads(p.read_text()); L.update(LORE); p.write_text(json.dumps(L, indent=1, ensure_ascii=False) + '\n')
    p = d / 'items.json'; it = json.loads(p.read_text())
    it['star_chart'] = {'key': 'star_chart', 'name': 'Star Chart', 'maxStack': 1, 'icon': 'star_chart', 'rarity': 'epic',
                        'desc': "The charts of the stars beyond the home system, from the Moon's Silent Observatory. The ship's jump coil will need them."}
    for k, n, lore in [('lore_lander_log', 'Old Book: Survey Lander Log', 'lander_log'), ('lore_observatory', 'Old Book: The Silent Observatory', 'observatory'),
                       ('lore_survey_notes', 'Old Book: Rust Survey Notes', 'survey_notes')]:
        it[k] = {'key': k, 'name': n, 'maxStack': 64, 'icon': 'lore_book', 'lore': lore, 'rarity': 'rare', 'desc': 'Use it to read it.'}
    p.write_text(json.dumps(it, separators=(',', ':'), ensure_ascii=False))
    p = d / 'mobs.json'; m = json.loads(p.read_text())
    if 'valkyrie_queen' in m:
        w = dict(m['valkyrie_queen'])
        w.update({'label': 'the Lunar Warden', 'tint': [0.72, 0.8, 1.0, 0.35], 'spaceLife': True,
                  'drops': [['star_chart', 1, 1, 1], ['valkyrie_lance', 1, 1, 1], ['moonsilver_ingot', 4, 8, 1], ['emerald', 8, 16, 1], ['heart_crystal', 1, 1, 0.5], ['lore_observatory', 1, 1, 1]]})
        m['lunar_warden'] = w
    p.write_text(json.dumps(m, separators=(',', ':'), ensure_ascii=False))
    p = d / 'space' / 'bodies.json'; b = json.loads(p.read_text())
    b['bodies']['moon']['places'] = [{'kind': 'lander', 'cell': 448, 'chance': 0.55}, {'kind': 'observatory', 'x': 512, 'z': -384}]
    b['bodies']['rust']['places'] = [{'kind': 'camp', 'cell': 512, 'chance': 0.5}]
    b['bodies']['brimstone']['places'] = [{'kind': 'rig', 'cell': 480, 'chance': 0.45}]
    p.write_text(json.dumps(b, indent=1, ensure_ascii=False) + '\n')
    p = d / 'space' / 'repairs.json'; r = json.loads(p.read_text())
    for x in r['repairs']:
        if x['key'] == 'jump': x['needs'] = {'moonsilver_ingot': 6, 'sunbrass_ingot': 4, 'star_chart': 1}; x['unlocks'] = 'Jumps to other stars (still to come).'
    p.write_text(json.dumps(r, indent=1, ensure_ascii=False) + '\n')
    print('space_places: the landers, camps, rigs and the observatory')

if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'data')
