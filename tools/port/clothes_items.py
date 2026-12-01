#!/usr/bin/env python3
"""tools/port/clothes_items.py — the clothes you wear under armour and the space suit (sim/clothing.h,
docs/research/CHARACTER_CREATOR_NOTES.md 5.6-5.7): one item for each cut, homespun_<cut>, worn in its clothing slot.
The creator hands out the ones a character is made in at the first spawn; their colours ride on each stack's tag
("cols"), so one item serves every colour. The cuts here must match garmentCuts() in src/sim/clothing.cpp.
Crafting them (rags up to linen and wool) is the next step; these are the plain homespun ones. Idempotent.

  python3 tools/port/clothes_items.py [data]"""
import json, pathlib, sys

# (cut, name, slot) — the same order as garmentCuts()
CUTS = [
    ('tunic', 'Tunic', 'shirt'), ('workshirt', 'Work Shirt', 'shirt'), ('smock', 'Smock', 'shirt'), ('laced', 'Laced Shirt', 'shirt'),
    ('longshirt', 'Long Shirt', 'shirt'), ('wrap', 'Wrap Top', 'shirt'), ('tee', 'Short-Sleeved Shirt', 'shirt'),
    ('longsleeve', 'Long-Sleeved Shirt', 'shirt'), ('striped', 'Striped Shirt', 'shirt'), ('sleeveless', 'Sleeveless Shirt', 'shirt'),
    ('sweater', 'Knit Sweater', 'shirt'), ('turtleneck', 'Roll-Neck Shirt', 'shirt'),
    ('waistcoat', 'Waistcoat', 'coat'), ('jacket', 'Short Jacket', 'coat'), ('longcoat', 'Long Coat', 'coat'), ('poncho', 'Poncho', 'coat'),
    ('robe', 'Robe', 'coat'), ('hoodie', 'Hooded Top', 'coat'),
    ('trousers', 'Trousers', 'legs'), ('breeches', 'Breeches', 'legs'), ('shorts', 'Shorts', 'legs'), ('skirt', 'Knee Skirt', 'legs'),
    ('longskirt', 'Long Skirt', 'legs'), ('kilt', 'Kilt', 'legs'), ('leggings', 'Leggings', 'legs'), ('overalls', 'Overalls', 'legs'),
    ('boots', 'Boots', 'feet'), ('shoes', 'Low Shoes', 'feet'), ('sandals', 'Sandals', 'feet'), ('wraps', 'Foot Wraps', 'feet'),
    ('tallboots', 'Tall Boots', 'feet'), ('furboots', 'Fur Boots', 'feet'), ('moccasins', 'Moccasins', 'feet'),
    ('cap', 'Cap', 'head'), ('hood', 'Hood', 'head'), ('straw', 'Straw Hat', 'head'), ('headscarf', 'Headscarf', 'head'),
    ('bandana', 'Bandana', 'head'), ('widehat', 'Wide Hat', 'head'), ('beanie', 'Knit Cap', 'head'), ('headband', 'Headband', 'head'),
    ('spectacles', 'Spectacles', 'face'), ('eyepatch', 'Eyepatch', 'face'), ('facescarf', 'Face Scarf', 'face'), ('goggles', 'Goggles', 'face'),
    ('monocle', 'Monocle', 'face'),
    ('scarf', 'Scarf', 'neck'), ('neckerchief', 'Neckerchief', 'neck'), ('mantle', 'Fur Mantle', 'neck'), ('shawl', 'Shawl', 'neck'),
    ('gloves', 'Work Gloves', 'hands'), ('handwraps', 'Hand Wraps', 'hands'), ('fingerless', 'Fingerless Gloves', 'hands'),
    ('belt', 'Belt', 'waist'), ('sash', 'Sash', 'waist'), ('ropebelt', 'Rope Belt', 'waist'), ('apron', 'Apron', 'waist'),
    ('pouchbelt', 'Belt and Pouch', 'waist'),
    ('socks', 'Socks', 'socks'), ('legwraps', 'Leg Wraps', 'socks'),
]
SLOT_WORDS = {'shirt': 'shirt', 'coat': 'coat', 'legs': 'legs', 'feet': 'feet', 'head': 'head', 'face': 'face', 'neck': 'neck',
              'hands': 'hands', 'waist': 'waist', 'socks': 'socks'}
# not homespun cloth: leather, metal, glass or fur in them
MADE_OF = {'boots': 'leather', 'shoes': 'leather', 'sandals': 'leather', 'tallboots': 'leather', 'belt': 'leather', 'pouchbelt': 'leather',
           'gloves': 'leather', 'spectacles': 'glass', 'goggles': 'glass', 'mantle': 'fur', 'furboots': 'fur', 'moccasins': 'leather', 'monocle': 'glass'}

def main(d):
    d = pathlib.Path(d)
    items = json.loads((d / 'items.json').read_text())
    for cut, name, slot in CUTS:
        key = 'homespun_' + cut
        mat = MADE_OF.get(cut, 'homespun')
        words = {'homespun': 'Rough homespun cloth', 'leather': 'Plain leather', 'glass': 'Glass in a plain frame', 'fur': 'Fur on a hide'}[mat]
        items[key] = {'key': key, 'name': ('Homespun ' if mat == 'homespun' else '') + name, 'maxStack': 1, 'icon': 'cloth',
                      'garment': {'slot': slot, 'cut': cut, 'family': mat},
                      'desc': '%s. Worn in the %s slot of your clothes, under armour and the space suit.' % (words, SLOT_WORDS[slot])}
    (d / 'items.json').write_text(json.dumps(items, separators=(',', ':'), ensure_ascii=False))
    print('clothes: %d items' % len(CUTS))

if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else pathlib.Path(__file__).resolve().parents[2] / 'data')
