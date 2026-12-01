# desk_shape.py SHAPES.json BLOCKS.json — the crafting table as a plain wooden desk (top at full height: the crafting grid
# sits on it), its top the table-top picture (the cloth is the one painted in that picture), drawn from shape boxes like
# the other tables. Idempotent: run it again after changing the boxes.
#   python3 tools/models/desk_shape.py data/shapes.json data/blocks.json
import json, sys
sp, bp = sys.argv[1], sys.argv[2]
s = json.load(open(sp))
wood, leg = "dark_oak_planks", "log_side"
boxes = [
    {"b": [0, 13, 0, 16, 15.5, 16], "side": wood, "end": wood},                                # the desk's top board
    {"b": [0, 15.5, 0, 16, 16, 16], "side": wood, "end": "table_top"},                         # its top: the picture (half a pixel thick: the item's voxels catch it)
    {"b": [1.5, 11, 1.5, 14.5, 13, 2.5], "side": wood, "end": wood},                           # the apron under it
    {"b": [1.5, 11, 13.5, 14.5, 13, 14.5], "side": wood, "end": wood},
    {"b": [1.5, 11, 2.5, 2.5, 13, 13.5], "side": wood, "end": wood},
    {"b": [13.5, 11, 2.5, 14.5, 13, 13.5], "side": wood, "end": wood},
    {"b": [1, 0, 1, 3, 13, 3], "side": leg, "end": leg}, {"b": [13, 0, 1, 15, 13, 3], "side": leg, "end": leg},   # the legs
    {"b": [1, 0, 13, 3, 13, 15], "side": leg, "end": leg}, {"b": [13, 0, 13, 15, 13, 15], "side": leg, "end": leg},
    {"b": [3, 3, 1.5, 13, 4, 2.5], "side": wood, "end": wood}, {"b": [3, 3, 13.5, 13, 4, 14.5], "side": wood, "end": wood},   # stretchers
]
s["shapes"]["crafting_table"] = boxes
json.dump(s, open(sp, "w"), indent=1)
b = open(bp).read(); d = json.loads(b)
for x in d["blocks"]:
    if x["key"] == "crafting_table":
        x["render"] = 6; x["shape"] = "crafting_table"; x["opaque"] = False
open(bp, "w").write(json.dumps(d, separators=(",", ":"), ensure_ascii=False) + ("\n" if b.endswith("\n") else ""))
print("ok")
