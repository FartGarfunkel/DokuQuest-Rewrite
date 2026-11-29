# desk_shape.py SHAPES.json BLOCKS.json — the crafting table as a desk with a white cloth draped over it (top at full
# height: the crafting grid sits on it), drawn from shape boxes like the other tables
import json, sys
sp, bp = sys.argv[1], sys.argv[2]
s = json.load(open(sp))
wood, leg, cloth = "dark_oak_planks", "log_side", "wool"
boxes = [
    {"b": [0.5, 12, 0.5, 15.5, 14, 15.5], "side": wood, "end": wood},                         # the desk's top board
    {"b": [1, 0, 1, 3, 12, 3], "side": leg, "end": leg}, {"b": [13, 0, 1, 15, 12, 3], "side": leg, "end": leg},
    {"b": [1, 0, 13, 3, 12, 15], "side": leg, "end": leg}, {"b": [13, 0, 13, 15, 12, 15], "side": leg, "end": leg},
    {"b": [3, 3, 2, 13, 4, 3], "side": wood, "end": wood}, {"b": [3, 3, 13, 13, 4, 14], "side": wood, "end": wood},   # stretchers
    {"b": [0, 14, 0, 16, 15.5, 16], "side": cloth, "end": cloth},                              # the cloth over the top,
    {"b": [1, 15.5, 1, 15, 16, 15], "side": wood, "end": "table_top"},                         # and the grid board on it
    {"b": [0, 8, -0.3, 16, 14, 0.3], "side": cloth, "end": cloth},                             # hanging down the front,
    {"b": [0, 9, 15.7, 16, 14, 16.3], "side": cloth, "end": cloth},                            # the back,
    {"b": [-0.3, 7, 0, 0.3, 14, 16], "side": cloth, "end": cloth},                             # and the sides, in folds
    {"b": [15.7, 10, 0, 16.3, 14, 16], "side": cloth, "end": cloth},
]
s["shapes"]["crafting_table"] = boxes
json.dump(s, open(sp, "w"), indent=1)
b = open(bp).read(); d = json.loads(b)
for x in d["blocks"]:
    if x["key"] == "crafting_table":
        x["render"] = 6; x["shape"] = "crafting_table"; x["opaque"] = False
open(bp, "w").write(json.dumps(d, separators=(",", ":"), ensure_ascii=False) + ("\n" if b.endswith("\n") else ""))
print("ok")
