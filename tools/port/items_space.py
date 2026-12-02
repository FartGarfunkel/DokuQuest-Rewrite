#!/usr/bin/env python3
"""tools/port/items_space.py — the space era's items and economy (stream 11; handoff-2026-12-02/ITEMS_COVERAGE.md): the
four basics on every world, the star metals by colour, the components, the refiners and their recipes, the hazard
consumables, the trade goods with their prices, and the four space furniture themes (tools/port/items_space_props.py).

The model (studied from the references' own tables; our names and art):
  - every world off home gives the four basics: biomass (plant fuel: every plant, the husk scrub), aerium (life air: its
    pale clusters, now and then a plant), salt crystals (the catalyst: salt crusts, sand), iron dust (every rock, the
    ironstone); their deposits stand on every world (data/space/planet_kinds.json resources.basics -> gen/planet_gen.cpp)
    and the land's share is in data/space/basics.json (sim/space_basics.cpp);
  - each star colour has its metal: amber heliotite (the home system's), red rubrite, green verdite, blue azurine, violet
    violite; the Centre's band holds starheart (data/space/star_metals.json: the fragment trail's colour drives read it);
    any of them refines into prism alloy, the better the colour the more (2 -> 1, 2, 3, 4);
  - components in round numbers, each in three or more recipes (plating, carbon weave, seal strip, micro chip, wiring
    loom, bonding gel, flux core, logic lattice);
  - refining shapes (data/space/refining.json; sim/refiner.h): refine up 2:1, down 1:2, concentrate with air or a
    catalyst, star metal to prism alloy, the biome finds' cycle (never a dead end), trade goods made and broken down;
    the field refiner has one hopper, the refinery three (the old cube refinery becomes the hands-on one);
  - hazard consumables used from the hand (sim/hazard_packs.h; the air gel is an air canister);
  - trade goods in the seven economies' categories, three tiers each (data/space/market.json; the stalls; wreck loot).

Pictures are the game's own art: each new thing's from its DokuQuest Base pack neighbour of the same kind, recoloured
along a ramp (tools/port/starting_system.py's way); items take the low-poly material shapes (assets/item_lowpoly_
materials.cpp "spaceModel", painted from their own picture), the deposits the land's low-poly shapes.

Idempotent: run it alone on data/ after starting_system.py, station_kit.py, ship_salvage.py, multitools.py and
procgen_palettes.py's planet_kinds.json (it adds to their tables), then items_lowpoly_goods.py and
items_lowpoly_consumables.py (then ninja copies data/ to build/).

  python3 tools/port/items_space.py [data]"""
import copy, json, pathlib, sys
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import starting_system as SS
import items_space_props as PROPS
import money   # (one scale for the reference's money: tools/port/money.py)
from PIL import Image

TAG = 'itemsSpace'

# ------------------------------------------------------------------ items
# key, name, words, low-poly shape (assets/item_lowpoly_materials.cpp), picture (the pack's item of its kind), its colour, more
BASICS = [
    ('biomass', 'Biomass', "Plant fuel: the tough stuff of any plant off home, pressed into a wad. It burns, and the refiners make most things of it.", 'bundle', 'dried_kelp', (150, 62, 50), {'fuel': 2}),
    ('packed_biomass', 'Packed Biomass', "Biomass refined down to a dense, dark block. A good fuel, and the start of the carbon parts.", 'lump', 'charcoal', (164, 44, 38), {'fuel': 6}),
    ('aerium', 'Aerium', "Life air bound into a soft pale crystal. It fizzes when it's crushed: the air gel and the suit's gels are made of it.", 'shard', 'prismarine_crystals', (150, 226, 240), {'light': 3}),
    ('air_gel', 'Air Gel', "Aerium refined to a gel in a flask: 45 seconds of air for your helmet's tank. Use it while you wear the helmet.", 'flask', 'honey_bottle', (130, 214, 246), {'airCanister': 45, 'maxStack': 16}),
    ('salt_crystal', 'Salt Crystal', "An orange salt from the crusts that grow on every world. A catalyst: it speeds the refiners and feeds the suit's linings.", 'gem', 'quartz', (240, 170, 70), {}),
    ('salt_charge', 'Salt Charge', "Salt refined and pressed into a charge: the thermal packs and the better refining run on it.", 'orb', 'fire_charge', (250, 146, 46), {}),
    ('iron_dust', 'Iron Dust', "Grey iron dust from the rock of any world. Refined, three make an iron ingot; pressed, four make metal plating.", 'dust', 'gunpowder', (140, 122, 108), {}),
]
STAR_METALS = [   # colour, key, name, ore picture, item picture, colour, more
    ('red', 'rubrite_shard', 'Rubrite', 'redstone_ore', 'amethyst_shard', (218, 52, 60), {}),
    ('green', 'verdite_shard', 'Verdite', 'emerald_ore', 'amethyst_shard', (80, 212, 108), {}),
    ('blue', 'azurine_shard', 'Azurine', 'lapis_ore', 'prismarine_shard', (70, 140, 250), {}),
    ('violet', 'violite_shard', 'Violite', 'diamond_ore', 'echo_shard', (176, 96, 240), {'light': 4}),
]
METAL_WORDS = {
    'red': "The red stars' metal, from worlds round red suns only. The drive that reaches green stars is built of it.",
    'green': "The green stars' metal, from worlds round green suns only. The drive that reaches blue stars is built of it.",
    'blue': "The blue stars' metal, from worlds round blue suns only. The drive that reaches violet stars is built of it.",
    'violet': "The violet stars' metal, from worlds round violet suns only: the rarest colour's.",
}
OTHER = [
    ('starheart', 'Starheart', "A warm crystal from the deep rock of the worlds round the galaxy's Centre. The Heart Drive's core is cut from it.", 'gem', 'nether_star', (255, 232, 170), {'light': 9, 'rarity': 'epic'}),
    ('prism_alloy', 'Prism Alloy', "Any star's metal refined into one alloy: the better the colour, the more it makes. Chips, cores and drives are made of it.", 'ingot', 'iron_ingot', (200, 190, 236), {'rarity': 'rare'}),
]
COMPONENTS = [
    ('metal_plating', 'Metal Plating', "Iron dust pressed into plates: the walls of every machine and fitting.", 'plate', 'netherite_scrap', (170, 176, 186), {}),
    ('carbon_weave', 'Carbon Weave', "Biomass spun into a black cloth of fine tubes: light, strong, and it carries power.", 'membrane', 'leather', (56, 54, 60), {}),
    ('seal_strip', 'Seal Strip', "A strip of packed biomass cured into a gasket: it keeps air in and space out.", 'plate', 'turtle_scute', (66, 70, 78), {}),
    ('micro_chip', 'Micro Chip', "Prism alloy traced on carbon weave: the thinking part of the space machines.", 'plate', 'map', (52, 128, 84), {}),
    ('wiring_loom', 'Wiring Loom', "Copper wire and carbon weave bundled with salt-cured ties: the lights and screens run on it.", 'bundle', 'lead', (200, 120, 70), {}),
    ('bonding_gel', 'Bonding Gel', "Aerium and salt worked into a sticky amber gel: it binds parts that bolts can't.", 'flask', 'experience_bottle', (236, 190, 96), {}),
    ('flux_core', 'Flux Core', "Prism alloy and packed biomass refined into a humming core of power.", 'orb', 'heart_of_the_sea', (150, 110, 250), {'light': 6, 'rarity': 'rare'}),
    ('logic_lattice', 'Logic Lattice', "A micro chip grown round a flux core: the mind of a station's best machines.", 'gem', 'firework_star', (110, 226, 214), {'light': 4, 'rarity': 'rare'}),
]
HAZARD = [   # (the air gel is in BASICS)
    ('thermal_pack', 'Thermal Pack', "Salt charge sealed in a pack: used, your suit's exposure clears and its lining holds heat and cold off for 90 seconds.", 'cell', 'potion', (250, 120, 60), {'hazardPack': {'guard': 90}, 'maxStack': 16}),
    ('rad_flush', 'Rad Flush', "A flask that draws radiation out of you: a heart's worth of dose gone at once.", 'flask', 'dragon_breath', (190, 250, 90), {'hazardPack': {'dose': 30}, 'maxStack': 16}),
    ('toxin_filter', 'Toxin Filter', "A filter cartridge for the helmet: poison air breathes as thin air for two minutes.", 'cell', 'glass_bottle', (120, 200, 130), {'hazardPack': {'filter': 120}, 'maxStack': 16}),
    ('med_patch', 'Med Patch', "A patch of bonding gel and biomass that seals a wound: eight health back at once.", 'plate', 'paper', (232, 226, 214), {'hazardPack': {'heal': 8}, 'maxStack': 16}),
    ('med_pack', 'Med Pack', "A sealed pack of gel, weave and sea frond: sixteen health back at once.", 'cell', 'potion', (236, 96, 96), {'hazardPack': {'heal': 16}, 'maxStack': 16}),
    ('trauma_kit', 'Trauma Kit', "A field kit with a flux-warmed gel: thirty health back at once, and a heart's worth of radiation drawn off.", 'plate', 'book', (210, 60, 70), {'hazardPack': {'heal': 30, 'dose': 30}, 'maxStack': 8, 'rarity': 'rare'}),
]
# the multitool's batteries past the plain one (sim/multitool.h batteryChargeOf: "mtBattery"; drawn as the battery in a
# class's colours, assets/item_lowpoly_multitool.cpp "batteryClass"): key, name, words, charge, class
BATTERIES = [
    ('battery_dense', 'Dense Battery', "A battery packed with salt charge: two and a half plain batteries' worth for a multitool.", 250, 1),
    ('battery_flux', 'Flux Battery', "A battery round a flux core: six plain batteries' worth for a multitool.", 600, 2),
    ('battery_lattice', 'Lattice Battery', "A battery grown on a logic lattice with drift platinum contacts: fifteen plain batteries' worth.", 1500, 3),
]
# the asteroid fields' finds (the space-places stream's rocks yield them: data/space/asteroid_items.json)
ASTEROID = [
    ('void_ice', 'Void Ice', "Frozen volatiles from the asteroid fields, colder than anything on a world. Refined, it makes fuel cells.", 'shard', 'amethyst_shard', (210, 240, 255), {'light': 2}),
    ('drift_silver', 'Drift Silver', "Pale silver from the common asteroids. A refinery makes silver ingots of it.", 'lump', 'iron_nugget', (206, 212, 222), {}),
    ('drift_gold', 'Drift Gold', "Gold from the asteroids' harder rocks, rich and soft. A refinery makes gold ingots of it.", 'lump', 'gold_nugget', (250, 206, 90), {}),
    ('drift_platinum', 'Drift Platinum', "White platinum from the rare asteroids: the best contacts and the best price.", 'lump', 'raw_gold', (236, 242, 250), {'rarity': 'rare'}),
]
# a sea's own (on every open-galaxy world with water: on the sea floor)
SEA = [
    ('sea_salt', 'Sea Salt', "Salt grown in white beds on a sea floor. Refined, it makes brine crystal; with aerium, salt charge.", 'gem', 'quartz', (226, 234, 240), {}),
    ('brine_crystal', 'Brine Crystal', "Sea salt refined to a sharp green crystal: the stronger rad flushes are made with it.", 'shard', 'prismarine_shard', (110, 210, 196), {}),
    ('sea_frond', 'Sea Frond', "A frond of the sea weed that grows on the floors of other worlds' seas: it heals, and it refines to biomass.", 'bundle', 'kelp', (60, 150, 110), {}),
]
# the trade goods: the seven economies' categories (sim/market.h), three tiers each (base value in coins, sim/market.h)
TIER_UNITS = [1000, 6000, 15000, 30000, 50000]   # the reference's trade goods' five tiers, in its units
TIER = [money.coins_of_units(u) for u in TIER_UNITS]   # ours in coins on the one scale: 1, 2, 6, 12, 20
TRADE = [   # key, name, category, tier, shape, picture, colour, words
    ('ore_concentrate', 'Ore Concentrate', 'minerals', 0, 'lump', 'raw_iron', (176, 130, 96), "Crushed ore washed rich, sacked for the smelters."),
    ('cut_geode', 'Cut Geode', 'minerals', 1, 'gem', 'emerald', (180, 120, 220), "A geode sawn open and polished: collectors pay well."),
    ('core_sample', 'Deep Core Sample', 'minerals', 2, 'cell', 'glass_bottle', (150, 140, 126), "A core drilled from a world's deep rock, sealed and labelled. Surveyors' gold."),
    ('charge_bank', 'Charge Bank', 'energy', 0, 'cell', 'potion', (90, 200, 250), "A bank of small cells, charged and ready to sell."),
    ('fusion_pellets', 'Fusion Pellets', 'energy', 1, 'bulb', 'slime_ball', (255, 214, 110), "Fuel pellets for a station's fusion core."),
    ('star_battery', 'Star Battery', 'energy', 2, 'cell', 'honey_bottle', (250, 240, 150), "A battery that holds a small sun's worth: the powerful pay anything for one."),
    ('data_shard', 'Data Shard', 'tech', 0, 'shard', 'disc_fragment_5', (90, 200, 255), "Stored data on a crystal shard. Someone always wants it."),
    ('sensor_array', 'Sensor Array', 'tech', 1, 'plate', 'shulker_shell', (170, 178, 190), "A folded sensor panel for a ship or a station."),
    ('nav_matrix', 'Nav Matrix', 'tech', 2, 'orb', 'ender_eye', (110, 220, 255), "A navigation core's heart: star charts grown into a crystal."),
    ('fastener_kit', 'Fastener Kit', 'components', 0, 'lump', 'iron_nugget', (170, 170, 176), "Bolts, rivets and clips by the hundred."),
    ('servo_pack', 'Servo Pack', 'components', 1, 'plate', 'netherite_scrap', (200, 140, 60), "Servo motors packed in a crate: the yards eat them."),
    ('gyro_assembly', 'Gyro Assembly', 'components', 2, 'orb', 'heart_of_the_sea', (220, 190, 110), "A ship's gyroscope, balanced and caged."),
    ('ration_crate', 'Ration Crate', 'commodities', 0, 'plate', 'brick', (190, 160, 110), "Sealed rations for crews far from home."),
    ('spice_tin', 'Spice Tin', 'commodities', 1, 'cell', 'glass_bottle', (200, 90, 60), "Spices from a far world's gardens. Every galley wants some."),
    ('moonsilk_bolt', 'Moonsilk Bolt', 'commodities', 2, 'membrane', 'leather', (230, 232, 250), "A bolt of cloth woven from moon-moth silk, cool and shining."),
    ('star_pearl', 'Star Pearl', 'exotics', 0, 'orb', 'ender_pearl', (240, 236, 255), "A pearl from a creature of another world's seas. It glows faintly."),
    ('seed_vault', 'Sealed Seed Vault', 'exotics', 1, 'cell', 'potion', (120, 180, 90), "Seeds of a hundred worlds' plants, frozen in a sealed vault."),
    ('builder_idol', "Old Builders' Idol", 'exotics', 2, 'gem', 'totem_of_undying', (200, 170, 110), "A little figure of the old builders, from a ruin. Nobody knows what it's for."),
    ('bonded_sheet', 'Bonded Sheet', 'alloys', 0, 'plate', 'paper', (160, 168, 180), "Metal sheets bonded in layers: lighter than plate, as strong."),
    ('lattice_bar', 'Lattice Bar', 'alloys', 1, 'ingot', 'gold_ingot', (150, 200, 230), "A bar of metal grown in a lattice: the shipyards build hulls of it."),
    ('heartsteel_billet', 'Heartsteel Billet', 'alloys', 2, 'ingot', 'netherite_ingot', (210, 90, 80), "Steel forged with prism alloy: the finest a station can buy."),
    # tiers four and five (the reference's ladder has five)
    ('prism_geode', 'Prism Geode', 'minerals', 3, 'gem', 'diamond', (200, 180, 255), "A geode lined with prism crystal, from a world near a star's heart."),
    ('stellar_core_sample', 'Stellar Core Sample', 'minerals', 4, 'cell', 'glass_bottle', (255, 200, 120), "Rock from the deepest core of a world, still warm in its sealed tube."),
    ('plasma_flask', 'Plasma Flask', 'energy', 3, 'flask', 'dragon_breath', (255, 120, 220), "Plasma held in a field flask: a station's reactor runs a week on one."),
    ('sun_capsule', 'Sun Capsule', 'energy', 4, 'orb', 'fire_charge', (255, 230, 140), "A capsule of a star's own fire, caught at a jump's edge."),
    ('neural_cache', 'Neural Cache', 'tech', 3, 'plate', 'map', (120, 180, 255), "A store of thought-patterns for the stations' cleverest machines."),
    ('mind_crystal', 'Mind Crystal', 'tech', 4, 'shard', 'echo_shard', (160, 255, 230), "A crystal that thinks. Nobody's sure what about."),
    ('hull_spine', 'Hull Spine Segment', 'components', 3, 'ingot', 'iron_ingot', (150, 160, 175), "A length of a big ship's spine, forged in one piece."),
    ('jump_coil_assembly', 'Jump Coil Assembly', 'components', 4, 'orb', 'heart_of_the_sea', (120, 200, 255), "A whole jump coil, wound and tuned, crated for a shipyard."),
    ('vintage_cask', 'Vintage Cask', 'commodities', 3, 'cell', 'honey_bottle', (170, 90, 60), "A cask of something old and fine from a far world's cellars."),
    ('heirloom_tapestry', 'Heirloom Tapestry', 'commodities', 4, 'membrane', 'leather', (180, 60, 80), "A tapestry handed down for a hundred years, of a world's whole story."),
    ('dream_amber', 'Dream Amber', 'exotics', 3, 'gem', 'emerald', (255, 170, 60), "Amber with something asleep inside it. It dreams; you can feel it."),
    ('void_bloom', 'Void Bloom', 'exotics', 4, 'bulb', 'chorus_fruit', (120, 60, 200), "A flower that grows in no air at all, on the rim of a rift well."),
    ('starforged_plate', 'Starforged Plate', 'alloys', 3, 'plate', 'netherite_scrap', (230, 200, 150), "Plate forged in a star's heat: the shipyards' armour."),
    ('heart_alloy', 'Heart Alloy', 'alloys', 4, 'ingot', 'gold_ingot', (255, 130, 110), "Starheart alloyed with prism and heartsteel: there is nothing finer to buy or sell."),
]

# ------------------------------------------------------------------ blocks: the deposits, the star metals' ores, the refiners
DEPOSITS = [   # key, name, copied from, picture source, colour, drop, counts, more
    ('husk_scrub', 'Husk Scrub', 'dust_scrub', 'block/dead_bush', (150, 70, 52), 'biomass', [2, 4], {'sound': 'grass'}),
    ('aerium_cluster', 'Aerium Cluster', 'frost_bloom', 'block/amethyst_cluster', (150, 228, 244), 'aerium', [2, 4], {'light': 5}),
    ('salt_crust', 'Salt Crust', 'frost_bloom', 'block/amethyst_cluster', (240, 168, 70), 'salt_crystal', [2, 4], {'light': 0}),
    ('ironstone', 'Ironstone', 'rust_rock', 'block/tuff', (128, 92, 76), 'iron_dust', [3, 5], {}),
    # a sea's own, on its floor, the water kept round them (gen/planet_gen.cpp "seabed")
    ('salt_bed', 'Salt Bed', 'frost_bloom', 'block/amethyst_cluster', (225, 232, 240), 'sea_salt', [2, 4], {'wlog': True, 'light': 0}),
    ('sea_frond_plant', 'Sea Frond', 'rust_reed', 'block/sugar_cane', (60, 150, 110), 'sea_frond', [1, 3], {'wlog': True, 'sound': 'grass'}),
]
SEA_PLACE = [{"block": "salt_bed", "on": "seabed", "per": 0.5, "cluster": 3}, {"block": "sea_frond_plant", "on": "seabed", "per": 0.8, "cluster": 4}]
ORE_OF = {'red': 'rubrite_ore', 'green': 'verdite_ore', 'blue': 'azurine_ore', 'violet': 'violite_ore'}
BASICS_PLACE = [   # (planet_kinds.json resources.basics: gen/planet_gen.cpp places them on every open-galaxy world, per chunk, in little groups)
    {"block": "husk_scrub", "on": "surface", "per": 0.35, "cluster": 3},
    {"block": "aerium_cluster", "on": "surface", "per": 0.35, "cluster": 3},
    {"block": "salt_crust", "on": "surface", "per": 0.35, "cluster": 3},
    {"block": "ironstone", "on": "surface", "per": 0.35, "cluster": 2},
]
BASIC_RULES = [   # (data/space/basics.json: sim/space_basics.cpp, the land's share off home)
    {"what": "plant", "item": "biomass", "min": 1, "max": 2, "chance": 0.7},
    {"what": "plant", "item": "aerium", "min": 1, "max": 1, "chance": 0.1},
    {"what": "leaves", "item": "biomass", "min": 1, "max": 1, "chance": 0.3},
    {"what": "rock", "item": "iron_dust", "min": 1, "max": 2, "chance": 0.3},
    {"what": "sand", "item": "salt_crystal", "min": 1, "max": 1, "chance": 0.15},
    {"what": "crystal", "item": "aerium", "min": 1, "max": 1, "chance": 0.35},
]

# ------------------------------------------------------------------ recipes
# crafted (shapeless; at a crafting table, and the same at the fabricator): out, n, ingredients
CRAFT = [
    ('metal_plating', 2, ['iron_dust'] * 4),
    ('carbon_weave', 1, ['biomass'] * 4),
    ('seal_strip', 2, ['packed_biomass', 'packed_biomass', 'salt_crystal']),
    ('micro_chip', 1, ['prism_alloy', 'carbon_weave', 'copper_wire']),
    ('wiring_loom', 1, ['copper_wire', 'copper_wire', 'carbon_weave', 'salt_crystal']),
    ('bonding_gel', 2, ['aerium', 'aerium', 'salt_crystal', 'biomass']),
    ('logic_lattice', 1, ['micro_chip', 'flux_core', 'prism_alloy']),
    ('thermal_pack', 2, ['salt_charge', 'carbon_weave', 'seal_strip']),
    ('rad_flush', 2, ['salt_charge', 'aerium', 'bonding_gel']),
    ('toxin_filter', 2, ['carbon_weave', 'packed_biomass', 'seal_strip']),
    ('med_patch', 2, ['bonding_gel', 'biomass', 'carbon_weave']),
    ('field_refiner', 1, ['metal_plating', 'metal_plating', 'iron_ingot', 'biomass']),
    ('refinery', 1, ['metal_plating', 'metal_plating', 'metal_plating', 'metal_plating', 'wiring_loom', 'seal_strip', 'iron_ingot', 'iron_ingot']),
    ('multitool_battery', 3, ['metal_plating', 'salt_charge', 'copper_ingot']),
    ('pack_canister', 4, ['packed_biomass', 'aerium', 'metal_plating']),
    # the batteries' tiers and the health packs' (the reference's consumables climb the same way)
    ('battery_dense', 2, ['metal_plating', 'salt_charge', 'salt_charge', 'wiring_loom']),
    ('battery_flux', 2, ['flux_core', 'metal_plating', 'metal_plating', 'salt_charge']),
    ('battery_lattice', 2, ['logic_lattice', 'drift_platinum', 'drift_platinum', 'flux_core']),
    ('med_pack', 2, ['bonding_gel', 'sea_frond', 'sea_frond', 'carbon_weave']),
    ('med_pack', 1, ['med_patch', 'med_patch', 'bonding_gel']),
    ('trauma_kit', 1, ['med_pack', 'flux_core', 'brine_crystal']),
    ('trauma_kit', 1, ['med_pack', 'med_pack', 'flux_core', 'salt_charge']),
    ('rad_flush', 3, ['brine_crystal', 'aerium', 'bonding_gel']),
]
# refining (data/space/refining.json; sim/refiner.h): ins [(item, n)...], out (item, n), seconds, shape
REFINE = [
    ([('biomass', 2)], ('packed_biomass', 1), 10, 'refine up'),
    ([('packed_biomass', 1)], ('biomass', 2), 6, 'refine down'),
    ([('aerium', 2)], ('air_gel', 1), 12, 'refine up'),
    ([('salt_crystal', 2)], ('salt_charge', 1), 12, 'refine up'),
    ([('salt_charge', 1)], ('salt_crystal', 2), 6, 'refine down'),
    ([('iron_dust', 3)], ('iron_ingot', 1), 12, 'refine up'),
    ([('ship_scrap', 1)], ('iron_dust', 2), 8, 'salvage'),
    ([('cobblestone', 4)], ('iron_dust', 1), 10, 'refine down'),
    ([('raw_moonsilver', 1)], ('moonsilver_ingot', 1), 12, 'smelt'),
    ([('raw_ferrospar', 1)], ('ferrospar_ingot', 1), 14, 'smelt'),
    ([('raw_cloudgold', 1)], ('cloudgold_ingot', 1), 16, 'smelt'),
    ([('heliotite_shard', 2)], ('prism_alloy', 1), 15, 'star metal'),
    ([('rubrite_shard', 2)], ('prism_alloy', 2), 15, 'star metal'),
    ([('verdite_shard', 2)], ('prism_alloy', 3), 15, 'star metal'),
    ([('azurine_shard', 2)], ('prism_alloy', 4), 15, 'star metal'),
    ([('violite_shard', 2)], ('prism_alloy', 4), 15, 'star metal'),
    ([('starheart', 1)], ('prism_alloy', 8), 30, 'star metal'),
    # the asteroid fields' finds and a sea's
    ([('void_ice', 3)], ('fuel_cell', 2), 12, 'fuel'),
    ([('drift_silver', 1)], ('silver_ingot', 1), 10, 'smelt'),
    ([('drift_gold', 1)], ('gold_ingot', 1), 10, 'smelt'),
    ([('drift_platinum', 2)], ('prism_alloy', 3), 20, 'refine'),
    ([('sea_salt', 2)], ('brine_crystal', 1), 12, 'refine up'),
    ([('sea_frond', 1)], ('biomass', 3), 8, 'refine down'),
    ([('sea_salt', 1), ('aerium', 1)], ('salt_charge', 2), 12, 'concentrate (air)'),
    # two in: concentrate with air or with a catalyst
    ([('biomass', 2), ('aerium', 1)], ('packed_biomass', 2), 12, 'concentrate (air)'),
    ([('biomass', 1), ('salt_crystal', 1)], ('salt_charge', 1), 12, 'concentrate (catalyst)'),
    ([('iron_dust', 2), ('salt_crystal', 1)], ('iron_ingot', 1), 12, 'concentrate (catalyst)'),
    ([('aerium', 1), ('salt_crystal', 1)], ('bonding_gel', 1), 14, 'concentrate (catalyst)'),
    ([('prism_alloy', 2), ('packed_biomass', 2)], ('flux_core', 1), 30, 'concentrate'),
    ([('crude_lump', 2), ('aerium', 1)], ('fuel_cell', 3), 12, 'fuel (air)'),
    ([('frost_chunk', 1), ('salt_crystal', 1)], ('coolant_cell', 1), 14, 'fuel (catalyst)'),
    # the biome finds' cycle with iron dust (a recipe asking for one is never a dead end)
    ([('star_bulb', 2), ('iron_dust', 1)], ('fungal_mould', 1), 12, 'cycle'),
    ([('fungal_mould', 2), ('iron_dust', 1)], ('frost_petal', 1), 12, 'cycle'),
    ([('frost_petal', 2), ('iron_dust', 1)], ('fire_fruit', 1), 12, 'cycle'),
    ([('fire_fruit', 2), ('iron_dust', 1)], ('spine_flesh', 1), 12, 'cycle'),
    ([('spine_flesh', 2), ('iron_dust', 1)], ('star_bulb', 1), 12, 'cycle'),
    # three in
    ([('biomass', 2), ('aerium', 1), ('salt_crystal', 1)], ('med_patch', 1), 18, 'three in'),
    ([('iron_dust', 4), ('salt_charge', 1), ('prism_alloy', 1)], ('lattice_bar', 1), 40, 'trade good'),
    ([('prism_alloy', 2), ('iron_ingot', 2), ('flux_core', 1)], ('heartsteel_billet', 1), 60, 'trade good'),
    ([('aerium', 3), ('packed_biomass', 2), ('salt_charge', 1)], ('star_battery', 1), 50, 'trade good'),
    ([('iron_dust', 4), ('salt_crystal', 2), ('packed_biomass', 1)], ('ore_concentrate', 2), 20, 'trade good'),
    ([('star_battery', 1), ('flux_core', 1), ('aerium', 2)], ('plasma_flask', 1), 60, 'trade good'),
    ([('lattice_bar', 2), ('flux_core', 1), ('salt_charge', 1)], ('starforged_plate', 1), 60, 'trade good'),
    ([('heartsteel_billet', 1), ('starheart', 1), ('prism_alloy', 2)], ('heart_alloy', 1), 90, 'trade good'),
    ([('logic_lattice', 1), ('nav_matrix', 1), ('aerium', 2)], ('mind_crystal', 1), 90, 'trade good'),
    # the trade goods broken down again (salvage: never a dead end)
] + [([(k, 1)], None, 8, 'break down') for k, *_ in TRADE]
BREAK = {'minerals': ('iron_dust', 4), 'energy': ('packed_biomass', 2), 'tech': ('micro_chip', 1), 'components': ('metal_plating', 2),
         'commodities': ('biomass', 4), 'exotics': ('salt_charge', 2), 'alloys': ('prism_alloy', 1)}
# a good broken down at the refinery gives about half its worth back in its kind's stuff, the dearest that fits (never more
# than it's worth: no buying goods to break them for profit); a good worth a coin gives one of the cheapest
BREAK_INTO = {'minerals': ['prism_alloy', 'salt_charge', 'iron_dust'], 'energy': ['flux_core', 'packed_biomass', 'biomass'],
              'tech': ['micro_chip', 'copper_wire', 'iron_dust'], 'components': ['wiring_loom', 'metal_plating', 'iron_dust'],
              'commodities': ['bonding_gel', 'biomass'], 'exotics': ['salt_charge', 'salt_crystal'], 'alloys': ['prism_alloy', 'metal_plating', 'iron_dust']}


def tables(d):
    worth = {k: b for k, c, b, raw in MARKET}
    worth.update({'copper_wire': 3})
    out = {}
    for k, nm, cat, tier, *_ in TRADE:
        base = TIER[tier]
        for m in BREAK_INTO[cat]:
            if worth[m] <= base * 0.5 or m == BREAK_INTO[cat][-1]:
                out[k] = (m, max(1, int(base * 0.5 / worth[m])))
                break
    return out


# ------------------------------------------------------------------ the market and the stalls
MARKET = [   # item, category, base coins, raw
    ('biomass', 'commodities', 1, True), ('packed_biomass', 'energy', 3, False), ('aerium', 'energy', 2, True), ('air_gel', 'energy', 5, False),
    ('salt_crystal', 'minerals', 2, True), ('salt_charge', 'minerals', 5, False), ('iron_dust', 'minerals', 1, True),
    ('rubrite_shard', 'minerals', 12, True), ('verdite_shard', 'minerals', 16, True), ('azurine_shard', 'minerals', 20, True),
    ('violite_shard', 'exotics', 24, True), ('starheart', 'exotics', 120, True), ('prism_alloy', 'alloys', 12, False),
    ('metal_plating', 'components', 3, False), ('carbon_weave', 'components', 4, False), ('seal_strip', 'components', 4, False),
    ('micro_chip', 'tech', 16, False), ('wiring_loom', 'components', 9, False), ('bonding_gel', 'components', 5, False),
    ('flux_core', 'tech', 40, False), ('logic_lattice', 'tech', 70, False),
    ('thermal_pack', 'tech', 9, False), ('rad_flush', 'tech', 10, False), ('toxin_filter', 'tech', 8, False), ('med_patch', 'commodities', 7, False),
    ('med_pack', 'commodities', 14, False), ('trauma_kit', 'tech', 30, False), ('battery_dense', 'tech', 8, False), ('battery_flux', 'tech', 18, False),
    ('battery_lattice', 'tech', 40, False), ('void_ice', 'energy', 3, True), ('drift_silver', 'minerals', 6, True), ('drift_gold', 'minerals', 12, True),
    ('drift_platinum', 'minerals', 20, True), ('sea_salt', 'minerals', 3, True), ('brine_crystal', 'minerals', 7, False), ('sea_frond', 'commodities', 3, True),
] + [(k, cat, TIER[tier], False) for k, nm, cat, tier, *_ in TRADE]
REF_UNITS = {k: TIER_UNITS[tier] for k, nm, cat, tier, *_ in TRADE}   # (the trade goods' values in the reference's units)
STALLS = {   # stall -> (sells, buys): lines added to station.json's stalls (sim/station.cpp)
    'depot': ([('air_gel', 2, 10), ('packed_biomass', 4, 10)], [('biomass', 8, 6), ('aerium', 4, 6), ('void_ice', 6, 8)]),
    'suit': ([('air_gel', 2, 10), ('thermal_pack', 2, 18), ('rad_flush', 1, 12), ('toxin_filter', 2, 16), ('med_patch', 2, 14), ('med_pack', 1, 16)], [('salt_crystal', 4, 6), ('sea_salt', 4, 6)]),
    'med': ([('med_patch', 2, 14), ('med_pack', 1, 16), ('trauma_kit', 1, 34)], [('sea_frond', 4, 6)]),
    'shipyard': ([], [('hull_spine', 1, 118), ('jump_coil_assembly', 1, 190), ('drift_platinum', 2, 36)]),
    'tools': ([('field_refiner', 1, 24), ('battery_dense', 2, 18)], [('metal_plating', 4, 10)]),
    'workshop': ([('refinery', 1, 32), ('field_refiner', 1, 24)], []),
    'lounge': ([('rubrite_shard', 2, 30), ('prism_alloy', 1, 16), ('dream_amber', 1, 130)], [('star_pearl', 1, 9), ('cut_geode', 1, 26), ('builder_idol', 1, 66), ('heartsteel_billet', 1, 66),
               ('dream_amber', 1, 120), ('void_bloom', 1, 200), ('starforged_plate', 1, 120), ('heart_alloy', 1, 200), ('vintage_cask', 1, 120), ('heirloom_tapestry', 1, 200)]),
    'tech': ([('flux_core', 1, 48), ('battery_flux', 1, 45)], [('data_shard', 1, 10), ('micro_chip', 1, 12), ('logic_lattice', 1, 60), ('neural_cache', 1, 120), ('mind_crystal', 1, 200)]),
    'goods': ([('metal_plating', 4, 12), ('carbon_weave', 2, 8), ('seal_strip', 2, 8), ('wiring_loom', 1, 10), ('micro_chip', 1, 18)],
              [('iron_dust', 8, 6), ('salt_crystal', 4, 6), ('ore_concentrate', 1, 10), ('fastener_kit', 1, 10), ('ration_crate', 1, 10), ('drift_silver', 4, 22), ('drift_gold', 2, 22),
               ('prism_geode', 1, 120), ('stellar_core_sample', 1, 200), ('plasma_flask', 1, 120), ('sun_capsule', 1, 200)]),
}
# wreck and crate loot (data/space/salvage.json tables, sim/ship_salvage.h): lines added to each table
LOOT = {
    'little_wreck': [('metal_plating', 2, 4, 40), ('data_shard', 1, 1, 25), ('fastener_kit', 1, 1, 25), ('carbon_weave', 1, 2, 30)],
    'crash_container_s': [('ration_crate', 1, 1, 15), ('charge_bank', 1, 1, 15), ('air_gel', 2, 2, 20), ('thermal_pack', 1, 1, 12)],
    'crash_container_m': [('sensor_array', 1, 1, 12), ('servo_pack', 1, 1, 12), ('spice_tin', 1, 1, 12), ('micro_chip', 1, 1, 10), ('med_patch', 2, 2, 15),
                          ('battery_dense', 1, 2, 10), ('med_pack', 1, 1, 8), ('plasma_flask', 1, 1, 3), ('vintage_cask', 1, 1, 3)],
    'corvette_wreck': [('wiring_loom', 1, 2, 30), ('metal_plating', 3, 6, 50), ('nav_matrix', 1, 1, 6), ('gyro_assembly', 1, 1, 6), ('hull_spine', 1, 1, 4),
                       ('jump_coil_assembly', 1, 1, 2), ('battery_flux', 1, 1, 8)],
}


# ------------------------------------------------------------------ pictures
def pictures(d):
    P = SS.Pack(d)
    out = {}
    def item(key, src, col):
        out['item/' + key] = SS.recolour(P.pic('item/' + src), col)
    for key, nm, words, shape, src, col, more in BASICS + OTHER + COMPONENTS + HAZARD + ASTEROID + SEA: item(key, src, col)
    # the batteries' tiers (their models are the battery's, in their class's colours: B emerald, A amethyst, S gold)
    for key, nm, words, charge, cls in BATTERIES: item(key, 'glass_bottle', [(60, 200, 110), (170, 100, 230), (240, 200, 70)][cls - 1])
    for c, key, nm, ore, src, col, more in STAR_METALS:
        item(key, src, col)
        out['block/' + ORE_OF[c]] = SS.ore(P, 'block/' + ore, col)
    out['block/starheart_ore'] = SS.ore(P, 'block/diamond_ore', (255, 232, 170))
    for key, nm, cat, tier, shape, src, col, words in TRADE: item(key, src, col)
    for key, nm, base, src, col, drop, cnt, more in DEPOSITS: out['block/' + key] = SS.recolour(P.pic(src), col)
    out.update(PROPS.pictures(d, P))   # (the furniture themes' own pictures: recoloured from the ship kit's and the pack's)
    for k, im in out.items():
        p = d / 'textures' / (k + '.png'); p.parent.mkdir(parents=True, exist_ok=True)
        im.save(p)
    return out


def tiles_patch(d, made):
    tj = json.loads((d / 'tiles.json').read_text()); pm = json.loads((d / 'packmap.json').read_text())
    names, files = tj['names'], tj['files']
    tj['res'] += [32] * max(0, tj['count'] - len(tj['res']))
    entry = {e[0]: i for i, e in enumerate(pm)}
    for rel in made:
        kind, name = rel.split('/')
        if name not in names:
            names[name] = tj['count']; files.append('textures/%s.png' % rel); tj['res'].append(32); tj['count'] += 1
        e = [name, [name], [name]]
        if name in entry: pm[entry[name]] = e
        else: entry[name] = len(pm); pm.append(e)
    (d / 'tiles.json').write_text(json.dumps(tj, separators=(',', ':'), ensure_ascii=False))
    (d / 'packmap.json').write_text(json.dumps(pm, separators=(',', ':'), ensure_ascii=False))
    return names


# ------------------------------------------------------------------ blocks and items
def set_block(bj, bkeys, key, base, upd, names, drop_keys=('f6', 'family', 'base', 'id', 'stackPlant', 'climb', 'harvest', 'refill', 'tree', 'fuel', 'carriable')):
    b = copy.deepcopy(bkeys[base])
    for k in drop_keys: b.pop(k, None)
    for k, v in upd.items():
        if v is None: b.pop(k, None)
        else: b[k] = v
    b['key'] = key; b[TAG] = True
    if key in bkeys: b['id'] = bkeys[key]['id']; bj['blocks'][b['id']] = b
    else: b['id'] = len(bj['blocks']); bj['blocks'].append(b)
    bkeys[key] = b
    faces = bj['faces']
    while len(faces) <= b['id']: faces.append([0] * 6)
    t = b.get('tex', key)
    if isinstance(t, str) and t in names: faces[b['id']] = [names[t]] * 6
    elif isinstance(t, dict):
        side = names.get(t.get('side', t.get('top')), 0); top = names.get(t.get('top', t.get('side')), side); bottom = names.get(t.get('bottom', t.get('top', t.get('side'))), top)
        faces[b['id']] = [side, side, top, bottom, side, side]
    return b


def blocks_items(d, bj, items, names):
    bkeys = {b['key']: b for b in bj['blocks'] if isinstance(b, dict)}
    def block_item(key, name):
        items[key] = {'key': key, 'name': name, 'maxStack': 64, 'icon': 'block:' + key, 'block': key, TAG: True}
    # the deposits: low-poly land shapes (render/mesh_organic.cpp, mesh_decor.cpp), each drops its basic
    for key, nm, base, src, col, drop, cnt, more in DEPOSITS:
        upd = {'name': nm, 'tex': key, 'drop': drop, 'dropCount': cnt, 'natural': True, 'basic': True, 'planetLife': None, 'startingSystem': None, 'planetFlora': None, 'planetDecor': None}
        upd.update(more)
        set_block(bj, bkeys, key, base, upd, names)
        block_item(key, nm)
    # the star metals' ores: as the amber star's heliotite ore, their clusters turned
    for c, key, nm, ore, src, col, more in STAR_METALS:
        set_block(bj, bkeys, ORE_OF[c], 'heliotite_ore', {'name': nm + ' Ore', 'tex': ORE_OF[c], 'drop': key, 'dropCount': [1, 2], 'tier': 3, 'xp': 5 + list(ORE_OF).index(c), 'light': more.get('light', 0)}, names)
        block_item(ORE_OF[c], nm + ' Ore')
    set_block(bj, bkeys, 'starheart_ore', 'heliotite_ore', {'name': 'Starheart Ore', 'tex': 'starheart_ore', 'drop': 'starheart', 'dropCount': [1, 1], 'tier': 4, 'xp': 12, 'light': 9, 'hardness': 5}, names)
    block_item('starheart_ore', 'Starheart Ore')
    # the items
    def add(key, nm, words, shape, col, more):
        it = {'key': key, 'name': nm, 'maxStack': more.get('maxStack', 64), 'icon': key, 'desc': words, 'spaceModel': shape,
              'spaceCol': [list(col), [int(v * 0.62) for v in col], [min(255, int(v * 1.25 + 30)) for v in col]], TAG: True}
        for k, v in more.items():
            if k != 'maxStack': it[k] = v
        items[key] = it
    for key, nm, words, shape, src, col, more in BASICS + OTHER + COMPONENTS + HAZARD + ASTEROID + SEA: add(key, nm, words, shape, col, more)
    for key, nm, words, charge, cls in BATTERIES:
        items[key] = {'key': key, 'name': nm, 'maxStack': 16, 'icon': key, 'desc': words + ' Used from your hand it tops up the multitool in your other hand; the weakest one in your bag goes in by itself when the tool runs dry.',
                      'spaceModel': 'battery', 'mtBattery': charge, 'batteryClass': cls, 'rarity': ['uncommon', 'rare', 'epic'][cls - 1], TAG: True}
    for c, key, nm, ore, src, col, more in STAR_METALS: add(key, nm, METAL_WORDS[c], 'shard', col, dict(more, starMetal=c))
    items['heliotite_shard']['starMetal'] = 'amber'
    items['starheart']['starMetal'] = 'centre'
    for key, nm, cat, tier, shape, src, col, words in TRADE:
        add(key, nm, words + " A trade good (%s): sold at the trade terminals, cheap where it's made and dear where it's wanted; a refinery breaks it down." % cat,
            shape, col, {'tradeGood': cat, 'rarity': ['common', 'uncommon', 'rare', 'rare', 'epic'][tier]})
    # the refiners: the field refiner (one hopper) and the refinery (three; the old cube refinery becomes it)
    PROPS.refiner_blocks(bj, bkeys, items, names, set_block, block_item)
    # the furniture themes
    PROPS.furniture_blocks(bj, bkeys, items, names, set_block, block_item)
    return bkeys


def recipes_patch(rj):
    rs = rj['recipes']
    rs[:] = [r for r in rs if not (isinstance(r, dict) and r.get(TAG))]
    idx = max(r.get('idx', 0) for r in rs if isinstance(r, dict)) + 1
    def shapeless(out, n, ins, extra):
        nonlocal idx
        w = 1 if len(ins) == 1 else 2 if len(ins) <= 4 else 3
        r = {'out': out, 'n': n, 'items': list(ins), 'w': w, 'h': (len(ins) + w - 1) // w, 'idx': idx, TAG: True}
        r.update(extra); idx += 1
        rs.append(r)
    for out, n, ins in CRAFT:
        shapeless(out, n, ins, {'group': 'misc'})
        shapeless(out, n, ins, {'group': 'misc', 'fabricator': True})
    for out, n, ins, grp in PROPS.furniture_recipes():
        shapeless(out, n, ins, {'group': grp, 'fabricator': True, 'shipLevel': 1})


def refining(d):
    br = tables(d)
    out = []
    for ins, o, secs, shape in REFINE:
        if o is None: o = br[ins[0][0]]
        out.append({'in': [[k, n] for k, n in ins], 'out': [o[0], o[1]], 'secs': secs, 'shape': shape})
    (d / 'space' / 'refining.json').write_text(json.dumps({
        '_doc': "The refiners' recipes (sim/refiner.h; tools/port/items_space.py): what's in a refiner's hoppers, each thing at least its count, makes `out` every `secs` seconds. "
                "The field refiner takes the one-input ones, the refinery all of them (and the recipe book's one-input \"refining\" fuel lines). "
                "Shapes: refine up 2:1, down 1:2, concentrate with air or a catalyst, star metal into prism alloy (2 -> 1, 2, 3, 4 by colour), the biome finds' cycle, trade goods made and broken down.",
        'recipes': out}, indent=1, ensure_ascii=False) + '\n')
    return out


def basics_and_metals(d):
    (d / 'space' / 'basics.json').write_text(json.dumps({
        '_doc': "The four basics on every world off home (sim/space_basics.cpp; tools/port/items_space.py): what breaking a plant, leaves, rock or sand there adds, how often. Their deposits: data/space/planet_kinds.json resources.basics (gen/planet_gen.cpp).",
        'rules': BASIC_RULES}, indent=1) + '\n')
    metals = {'_doc': "The star metals by star colour (tools/port/items_space.py): each colour's ore and metal; the alloy any of them refines into (sim/refiner.h), and how much 2 of each make. The fragment trail's colour drives are paid in the previous colour's metal (UNIVERSE_AUDIT area 16).",
              'amber': {'ore': 'heliotite_ore', 'metal': 'heliotite_shard', 'alloyPer2': 1}, 'alloy': 'prism_alloy', 'centre': {'ore': 'starheart_ore', 'metal': 'starheart'}}
    for i, (c, key, nm, ore, src, col, more) in enumerate(STAR_METALS):
        metals[c] = {'ore': ORE_OF[c], 'metal': key, 'alloyPer2': [2, 3, 4, 4][i]}
    (d / 'space' / 'star_metals.json').write_text(json.dumps(metals, indent=1) + '\n')
    # the asteroid fields' finds, for the space-places stream's rocks (its rock kinds -> what a mined rock gives)
    (d / 'space' / 'asteroid_items.json').write_text(json.dumps({
        '_doc': "What the asteroid fields' rocks give (tools/port/items_space.py; the rocks are the space-places stream's): by the rock's kind, "
                "item, how many (min, max) and how often (0-1). Cruise fuel from the common ice, metals by rarity (the reference's pale, yellow and white asteroid metals).",
        'common': [{'item': 'drift_silver', 'min': 3, 'max': 5, 'chance': 1}, {'item': 'void_ice', 'min': 2, 'max': 4, 'chance': 0.5}],
        'fuel': [{'item': 'void_ice', 'min': 3, 'max': 6, 'chance': 1}],
        'uncommon': [{'item': 'drift_gold', 'min': 2, 'max': 4, 'chance': 1}, {'item': 'drift_silver', 'min': 1, 'max': 3, 'chance': 0.5}],
        'rare': [{'item': 'drift_platinum', 'min': 2, 'max': 4, 'chance': 1}, {'item': 'drift_gold', 'min': 1, 'max': 2, 'chance': 0.5}]}, indent=1) + '\n')
    # planet_kinds.json (laid out by hand: edited as text, line by line)
    p = d / 'space' / 'planet_kinds.json'
    lines = p.read_text().split('\n')
    out = []
    for ln in lines:
        if ln.strip().startswith('"starMetal":'):
            ln = '  "starMetal": {"amber": "heliotite_ore", "red": "rubrite_ore", "green": "verdite_ore", "blue": "azurine_ore", "violet": "violite_ore"},'
        if ln.strip().startswith('"basics":') or ln.strip().startswith('"starMetalNear":') or ln.strip().startswith('"seaBasics":'): continue
        if ln.strip().startswith('{"block": "starheart_ore"'): continue
        out.append(ln)
        if ln.strip().startswith('"starMetal":'):
            out.append('  "starMetalNear": {"amber": "heliotite_ore", "red": "ruby_ore", "green": "emerald_ore", "blue": "sapphire_ore", "violet": "nebulite_ore"},')
            out.append('  "basics": ' + json.dumps(BASICS_PLACE) + ',')
            out.append('  "seaBasics": ' + json.dumps(SEA_PLACE) + ',')
    txt = '\n'.join(out)
    # the deep finds: the Centre's starheart, and the gems the colours used to give (kept, rarer)
    # the Centre's starheart: the last of the deep finds (after the others, so their rolls stay as they were)
    last = '   {"block": "nebulite_ore", "tier": 4, "rings": {"3": 1.0, "2": 0.3}}\n'
    txt = txt.replace(last.rstrip('\n') + ',\n', last)   # (its line as it was before: a rerun puts the starheart back after it)
    if last in txt and '"starheart_ore"' not in txt:
        txt = txt.replace(last, last.rstrip('\n') + ',\n   {"block": "starheart_ore", "tier": 4, "minDifficulty": 0.88, "chance": 0.7}\n', 1)
    p.write_text(txt)
    json.loads(txt)   # (still JSON)


def market_and_stalls(d):
    p = d / 'space' / 'market.json'; mj = json.loads(p.read_text())
    keys = {k for k, *_ in MARKET}
    mj['goods'] = [g for g in mj['goods'] if g['item'] not in keys] + [dict({'item': k, 'cat': c, 'base': b, 'raw': raw, TAG: True}, **({'ref': REF_UNITS[k]} if k in REF_UNITS else {})) for k, c, b, raw in MARKET]
    mj['money'] = money.MONEY   # (the one scale the trade goods' worth came from: tools/port/money.py)
    p.write_text(json.dumps(mj, indent=1))
    p = d / 'space' / 'station.json'; st = json.loads(p.read_text())
    tier = {k: t for k, nm, cat, t, *_ in TRADE}
    def line_of(k, n, pr, sells):
        if k in tier:   # (a trade good: priced from its worth on the one scale, a stall's sale dearer than its offer; the cheap ones by the handful)
            n = {0: 4, 1: 2}.get(tier[k], 1)
            pr = max(1, int(TIER[tier[k]] * n * (1.3 if sells else 1.15) + 0.5))
        return {'item': k, 'n': n, 'price': pr, TAG: True}
    for stall, (sells, buys) in STALLS.items():
        s = st.setdefault(stall, {'sells': [], 'buys': []})
        for side, lines in (('sells', sells), ('buys', buys)):
            s[side] = [l for l in s.get(side, []) if not l.get(TAG)] + [line_of(k, n, pr, side == 'sells') for k, n, pr in lines]
    p.write_text(json.dumps(st, indent=1, ensure_ascii=False))
    p = d / 'space' / 'salvage.json'; sj = json.loads(p.read_text())
    for t, lines in LOOT.items():
        if t not in sj['tables']: continue
        T = sj['tables'][t]
        T['lines'] = [l for l in T['lines'] if not l.get(TAG)]
        sj['tables'].pop(t + '_space', None); T.pop('also', None)
        mine = [{'give': 'item', 'item': k, 'min': a, 'max': b, 'chance': c, 'ref': 'the space era\'s goods', TAG: True} for k, a, b, c in lines]
        if T.get('mode') == 'one':
            # a one-pick table keeps the reference's odds: our goods are their own pick rolled beside it ("also"), with
            # nothing as often as the reference's whole table, so a good turns up as often as when it shared the pick
            ref = sum(l.get('chance', 0) for l in T['lines'])
            sj['tables'][t + '_space'] = {'mode': 'one', TAG: True, 'lines': mine + [{'give': 'none', 'chance': ref, 'ref': 'nothing more', TAG: True}]}
            T['also'] = t + '_space'
        else:
            T['lines'] += mine
    p.write_text(json.dumps(sj, indent=1, ensure_ascii=False))


def missing_eggs(d, items):
    """a spawn egg for each creature that came in without one (the fragment trail's guardians, the far worlds' and home's
    newer creatures), painted as tools/port/spawn_eggs.py paints every egg; the eggs there already are left as they are"""
    import spawn_eggs as SE
    pack = d / 'resourcepacks' / 'DokuQuest Base' / 'assets' / 'minecraft' / 'textures' / 'item'
    base = Image.open(pack / 'spawn_egg.png').convert('RGBA').resize((32, 32), Image.NEAREST)
    over = Image.open(pack / 'spawn_egg_overlay.png').convert('RGBA').resize((32, 32), Image.NEAREST)
    mobs = json.loads((d / 'mobs.json').read_text()); tj = json.loads((d / 'tiles.json').read_text())
    pm = json.loads((d / 'packmap.json').read_text()); sh = json.loads((d / 'itemshapes.json').read_text())
    tiles, files = tj['names'], tj['files']
    tj['res'] += [32] * max(0, tj['count'] - len(tj['res']))
    inPm = {e[0] for e in pm}; itemTiles = set(sh['itemTiles'])
    made = 0
    for key, m in mobs.items():
        if key in SE.SKIP or not isinstance(m, dict) or m.get('npc') or (key + '_spawn_egg') in items: continue
        tname, rel = 'spawn_egg_' + key, 'textures/item/%s_spawn_egg.png' % key
        c1, c2 = SE.colours(d, key, m.get('model', key), tiles, files)
        SE.paint(base, over, c1, c2).save(d / rel)
        if tname not in tiles: tiles[tname] = tj['count']; files.append(rel); tj['res'].append(32); tj['count'] += 1
        if tname not in inPm: pm.append([tname, [], [key + '_spawn_egg']]); inPm.add(tname)
        if tname not in itemTiles: sh['itemTiles'].append(tname); itemTiles.add(tname)
        items[key + '_spawn_egg'] = {'key': key + '_spawn_egg', 'name': SE.title(key) + ' Spawn Egg', 'maxStack': 64, 'icon': tname, 'spawnEgg': key}
        made += 1
    (d / 'tiles.json').write_text(json.dumps(tj, separators=(',', ':'), ensure_ascii=False))
    (d / 'packmap.json').write_text(json.dumps(pm, separators=(',', ':'), ensure_ascii=False))
    (d / 'itemshapes.json').write_text(json.dumps(sh, separators=(',', ':'), ensure_ascii=False))
    return made


def main(d):
    d = pathlib.Path(d)
    made = pictures(d)
    names = tiles_patch(d, made)
    bj = json.loads((d / 'blocks.json').read_text()); items = json.loads((d / 'items.json').read_text())
    rj = json.loads((d / 'recipes.json').read_text())
    blocks_items(d, bj, items, names)
    eggs = missing_eggs(d, items)
    recipes_patch(rj)
    ref = refining(d)
    basics_and_metals(d)
    market_and_stalls(d)
    PROPS.write(d)   # (data/space/props_space.json, the collision shapes in data/shapes.json)
    (d / 'blocks.json').write_text(json.dumps(bj, separators=(',', ':'), ensure_ascii=False))
    (d / 'items.json').write_text(json.dumps(items, separators=(',', ':'), ensure_ascii=False))
    (d / 'recipes.json').write_text(json.dumps(rj, separators=(',', ':'), ensure_ascii=False))
    n_items = len(BASICS) + len(OTHER) + len(COMPONENTS) + len(HAZARD) + len(STAR_METALS) + len(TRADE) + len(BATTERIES) + len(ASTEROID) + len(SEA)
    print('items_space: %d items, %d pictures, %d refining recipes, %d furniture props in %d themes, %d spawn eggs painted for creatures without one' % (n_items, len(made), len(ref), PROPS.count(), len(PROPS.THEMES), eggs))


if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'data')
