#!/usr/bin/env python3
"""tools/port/starships.py — the starship families as part trees (data/parts/starship.json; common/part_tree.h), each the
open-space reference's procedural starship family's slots (its cockpits, wings, engines, accessories and the rest, read
from its descriptors: our study, numbers and roles only) filled with our ship parts: the same corvette modules, cockpits,
rooms and outside parts the builder fits, chosen for each family's look. sim/starships.h puts one together from a seed:
the AI ships going about a system, and later the found and starter ships, draw on them.

  fighter      light and sharp: the slim and raked canopies, a short room, swept and blade wings, fins on top, guns
  hauler       heavy and boxy: the big bridges, long rooms, the wide room or the landing bay, heavy side boosters, fins
               under it, thruster stacks by the engines, cargo strapped on top, a cowl over the engines
  explorer     long and slender: the glass tube canopies, long rooms, long wings (the aerofoil, the insect wing, the folding
               wing, the rotor), dishes and domes on top, streamlined fairings
  shuttle      the scout's cousins: boxy cockpits, the ring cabin, short wings, a shuttle's clutter on its roof, cowlings
  solar        the folding wing as its sail, raked canopies, a slim room, shell and arrow wings by the engines, fin tips
  exotic       odd and rare: the bubble canopy, rotor and insect wings, a wide room now and then, sculpted caps
  living       grown, not built: the grown caps and chassis, the marrow and spur caps and the webbed casing, the crawler
               and pod feet, the arachnid engine
  interceptor  angular: the high bridge, rims along its rooms (its skirting), fin tips, arrow and blade wings, beam guns

A variant's params: module (and cut), where it goes ("on": the cockpit, the first room, each room in turn, the last room
or the engine room; "face": top, belly, sides (a pair), aft), or a body's rooms. Run alone, idempotent:
  python3 tools/port/starships.py [data]"""
import json, pathlib, sys

def v(id_, module, on, face, cut=None, **kw):
    p = {'module': module, 'on': on, 'face': face}
    if cut: p['cut'] = cut
    return dict({'id': id_, 'params': p}, **kw)
def cockpits(*ms):   # (module, cut) pairs
    return {'slot': 'cockpit', 'variants': [{'id': m.replace('cockpit_', '') + ('_' + c if c else ''), 'params': {'module': m, 'cut': c} if c else {'module': m}} for m, c in ms]}
def body(**bodies):
    return {'slot': 'body', 'variants': [{'id': k, 'params': {'rooms': r}} for k, r in bodies.items()]}
def slot(name, variants, count=None, none=False):
    s = {'slot': name, 'variants': ([{'id': 'none', 'weight': 0.5}] if none else []) + variants}
    if count: s['count'] = count
    return s
def each(on, face, mods, kind=''):   # one variant a module, all going the same place
    return [v(m.replace('hull_', '').replace('booster_', 'b').replace('decor_', 'd'), m, on, face) for m in mods]

TREES = {
    'fighter': {'slots': [
        cockpits(('cockpit_c1', 'c1'), ('cockpit_c1', 'c2'), ('cockpit_c1', 'c3'), ('cockpit_c4', 'c4'), ('cockpit_c4', 'c5'), ('cockpit_c4', 'c6'), ('cockpit_e', None)),
        body(short=['hab_1x1'], cabin=['hab_core_1x1']),
        slot('wings', each('last', 'sides', ['wing_e', 'wing_g', 'wing_j', 'wing_k', 'wing_m', 'wing_t', 'wing_u', 'wing_v', 'wing_delta', 'wing_blade'])),
        slot('engine', each('engine', 'aft', ['engine_a', 'engine_b', 'engine_f', 'engine_j'])),
        slot('fins', each('first', 'top', ['booster_p', 'booster_r', 'booster_w', 'booster_x', 'booster_y']), none=True),
        slot('guns', each('engine', 'top', ['gun_a', 'gun_b', 'gun_c', 'gun_d', 'gun_e', 'gun_f', 'gun_g'])),
        slot('accessories', each('engine', 'sides', ['hull_a_cap', 'hull_b_cap', 'hull_c_cap', 'hull_d_cap', 'hull_k_cap', 'hull_m_cap', 'hull_aa_cap', 'hull_s_cap']), none=True),
    ]},
    'hauler': {'slots': [
        cockpits(('cockpit_a', None), ('cockpit_b', None), ('cockpit_e', None), ('cockpit_d', None), ('cockpit_glazed', 'paned'), ('cockpit_glazed', 'wide_panes'),
                 ('cockpit_glazed', 'azure_sill'), ('cockpit_c9', 'bubble'), ('cockpit_c9', 'c7')),
        body(long=['hab_1x2'], long_short=['hab_1x2', 'hab_1x1'], wide=['hab_2x2'], bay=['bay_b'], two_long=['hab_1x2', 'hab_1x2']),
        slot('wings', each('last', 'sides', ['booster_a', 'booster_c', 'booster_d', 'booster_n', 'booster_l', 'booster_s', 'wing_o_0', 'wing_j'])),
        slot('sub_wings', each('first', 'belly', ['booster_p', 'booster_r', 'booster_w', 'booster_x', 'booster_y']), none=True),
        slot('thrusters', [v('stack', 'thrusters_stack3', 'engine', 'sides', 'stock'), v('stack_slim', 'thrusters_stack3', 'engine', 'sides', 'slim'),
                           v('stack_long', 'thrusters_stack3', 'engine', 'sides', 'long'), v('bf', 'booster_f', 'engine', 'sides'), v('bh', 'booster_h', 'engine', 'sides')]),
        slot('engine', each('engine', 'aft', ['engine_c', 'engine_d', 'engine_e', 'engine_g'])),
        slot('cargo', each('rooms', 'top', ['decor_1', 'decor_3', 'decor_4', 'decor_5', 'decor_6', 'connector_1x2_1', 'connector_1x2_2', 'tractor_1x1', 'tractor_1x2']), count=[1, 2]),
        slot('hull', [v('cowl', 'cowl_raked', 'engine', 'top', 'raked'), v('cowl_low', 'cowl_raked', 'engine', 'top', 'low'), v('cowl_tall', 'cowl_raked', 'engine', 'top', 'tall')]),
    ]},
    'explorer': {'slots': [
        cockpits(('cockpit_c9', 'bubble'), ('cockpit_c9', 'c7'), ('cockpit_c9', 'c8'), ('cockpit_d', None)),
        body(long=['hab_1x2'], two_short=['hab_1x1', 'hab_1x1'], long_short=['hab_1x2', 'hab_1x1']),
        slot('wings', each('last', 'sides', ['wing_k', 'wing_m', 'wing_i', 'wing_o_1', 'wing_v', 'wing_u', 'wing_e'])),
        slot('engine', each('engine', 'aft', ['engine_h', 'engine_c', 'engine_i', 'engine_f'])),
        slot('canopy_accessories', each('rooms', 'top', ['decor_7', 'decor_15', 'decor_9', 'decor_18', 'scanner_dish', 'scanner_array', 'scanner_radome']), count=[1, 2]),
        slot('fairings', each('engine', 'sides', ['hull_j', 'hull_r', 'hull_s', 'hull_i_cap', 'hull_j_cap']), none=True),
    ]},
    'shuttle': {'slots': [
        cockpits(('cockpit_d', None), ('cockpit_a', None), ('cockpit_b', None), ('cockpit_glazed', 'paned'), ('cockpit_glazed', 'wide_panes'), ('cockpit_c9', 'bubble'),
                 ('cockpit_c1', 'side2'), ('cockpit_c4', 'side2')),
        body(cabin=['hab_core_1x1'], ring=['hab_core'], cabin_walk=['hab_core_1x1', 'hab_1x1']),
        slot('wings', [v('swept', 'wing_swept', 'engine', 'sides', 'swept'), v('swept_short', 'wing_swept', 'engine', 'sides', 'short'),
                       v('swept_drooped', 'wing_swept', 'engine', 'sides', 'drooped')] + each('engine', 'sides', ['wing_o_2', 'wing_j', 'booster_b'])),
        slot('engine', each('engine', 'aft', ['engine_a', 'engine_b', 'engine_e', 'engine_f', 'engine_g'])),
        slot('accessories', each('rooms', 'top', ['deco_antennae', 'deco_vents', 'deco_pipes', 'deco_greebles', 'decor_2', 'decor_11', 'decor_12', 'decor_13', 'decor_14',
                                                  'shield_a', 'reactor_0', 'reactor_1']), count=[1, 2]),
        slot('hull', each('engine', 'top', ['hull_a', 'hull_c', 'hull_e', 'hull_g', 'hull_h', 'hull_l', 'hull_n']), none=True),
    ]},
    'solar': {'slots': [
        cockpits(('cockpit_c4', 'c4'), ('cockpit_c4', 'c5'), ('cockpit_c4', 'c6'), ('cockpit_c9', 'bubble'), ('cockpit_e', None)),
        body(slim=['hab_1x1'], long=['hab_1x2']),
        slot('sails', [v('folding', 'wing_i', 'last', 'sides')]),
        slot('wings', each('engine', 'sides', ['wing_t', 'wing_u', 'wing_v', 'wing_g', 'wing_e', 'wing_o_1'])),
        slot('tips', each('first', 'top', ['booster_p', 'booster_r', 'booster_w', 'booster_x', 'booster_y'])),
        slot('engine', each('engine', 'aft', ['engine_j', 'engine_a', 'engine_f'])),
    ]},
    'exotic': {'slots': [
        cockpits(('cockpit_c9', 'bubble'), ('cockpit_c9', 'c7'), ('cockpit_e', None)),
        body(squid=['hab_1x1'], royal=['hab_2x2']),
        slot('wings', each('last', 'sides', ['wing_o_1', 'wing_m', 'wing_t'])),
        slot('top_wing', each('first', 'top', ['hull_ae_cap', 'hull_ag_cap', 'hull_ad_cap'])),
        slot('engine', each('engine', 'aft', ['engine_i', 'engine_j', 'engine_h'])),
        slot('fins', each('engine', 'sides', ['hull_ab_cap', 'hull_f_cap', 'hull_m_cap'])),
    ]},
    'living': {'slots': [
        cockpits(('cockpit_c9', 'bubble'), ('cockpit_c9', 'c7'), ('cockpit_c9', 'c8')),
        body(short=['hab_1x1'], long=['hab_1x2']),
        slot('top_hat', each('rooms', 'top', ['decor_19', 'decor_20', 'decor_21', 'decor_22', 'reactor_6_1', 'hull_ap', 'hull_am_cap', 'hull_an_cap']), count=[1, 2]),
        slot('feet', [v('crawler', 'legs_crawler', 'engine', 'belly', 'stock'), v('crawler_fwd', 'legs_crawler', 'engine', 'belly', 'forward'),
                      v('pods', 'legs_pods', 'engine', 'belly', 'stock'), v('pods_narrow', 'legs_pods', 'engine', 'belly', 'narrow'), v('squat', 'legs_squat', 'engine', 'belly')]),
        slot('back_pedals', each('engine', 'sides', ['hull_am_cap', 'hull_an_cap', 'hull_ap', 'hull_ae_cap', 'hull_af_cap'])),
        slot('engine', each('engine', 'aft', ['engine_i', 'engine_g'])),
    ]},
    'interceptor': {'slots': [
        cockpits(('cockpit_e', None), ('cockpit_b', None), ('cockpit_c4', 'c4')),
        body(short=['hab_1x1'], long=['hab_1x2']),
        slot('skirting', each('last', 'sides', ['hull_t_rim', 'hull_u_rim', 'hull_v_rim', 'hull_w_rim', 'hull_x_rim', 'hull_y_rim', 'hull_z_rim',
                                                 'hull_ah_rim', 'hull_ai_rim', 'hull_aj_rim', 'hull_ak_rim'])),
        slot('tips', each('first', 'top', ['booster_p', 'booster_r', 'booster_w', 'booster_x', 'booster_y'])),
        slot('type', each('engine', 'sides', ['wing_v', 'wing_u', 'wing_g', 'wing_t'])),
        slot('flames', each('engine', 'aft', ['engine_b', 'engine_j', 'engine_e', 'engine_a'])),
        slot('guns', each('engine', 'top', ['gun_c', 'gun_e', 'gun_g'])),
    ]},
}

def main(d):
    d = pathlib.Path(d); (d / 'parts').mkdir(exist_ok=True)
    out = {'_doc': "The starship families as part trees (tools/port/starships.py; sim/starships.h puts one together from a seed): each the "
                   "reference family's slots filled with our ship parts. A variant's params: module, cut, on (cockpit, first, rooms, last, engine), "
                   "face (top, belly, sides, aft); a body's rooms.", 'family': 'starship',
           'trees': {k: dict(t, kit='starship', rig=k, version=1) for k, t in TREES.items()}}
    (d / 'parts' / 'starship.json').write_text(json.dumps(out, indent=1))
    print('starships: %d families, %d slots, %d variants' % (len(TREES), sum(len(t['slots']) for t in TREES.values()),
          sum(len(s['variants']) for t in TREES.values() for s in t['slots'])))

if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'data')
