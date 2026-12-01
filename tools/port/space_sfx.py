#!/usr/bin/env python3
"""tools/port/space_sfx.py — the space kit's sounds, as synth recipes in data/sfx.json (played by name: "suit_chime" ->
"fx.suit_chime"): the suit's air warnings, its visor shutting and lifting with a hiss, choking with no air left
(idempotent; data_patches.py runs it).

  python3 tools/port/space_sfx.py [data]"""
import json, pathlib, sys

def tone(t, f, decay, gain, harm=0.25):
    return ['modes', t, [[f, decay, 1], [f * 2, decay * 0.4, harm]], gain]

RECIPES = {
    # a soft two-note chime, rising: the tank at half, then every four seconds under a quarter
    'fx.suit_chime': {'len': 1.0, 'gain': 0.45, 'pv': None, 'takes': [[tone(0, 880, 0.45, 0.22), tone(0.16, 1174.66, 0.6, 0.22)],
                                                                    [tone(0, 880, 0.42, 0.22), tone(0.17, 1174.66, 0.55, 0.22)]]},
    # three falling notes: the tank is empty
    'fx.suit_empty': {'len': 1.5, 'gain': 0.5, 'pv': None, 'takes': [[tone(0, 880, 0.35, 0.25), tone(0.16, 659.26, 0.35, 0.25), tone(0.32, 440, 0.8, 0.28)]]},
    # the visor shutting: a quick hiss of air and a latch
    'fx.visor_close': {'len': 0.55, 'gain': 0.5, 'pv': None, 'takes': [[['noise', 0, 0.32, 'hp', 2600, 0.8, 0.45, {'att': 0.01, 'curve': 0.6}], ['modes', 0.3, [[900, 0.03, 1], [1900, 0.02, 0.4]], 0.3]],
                                                                      [['noise', 0, 0.3, 'hp', 2400, 0.8, 0.45, {'att': 0.01, 'curve': 0.6}], ['modes', 0.28, [[860, 0.03, 1], [1800, 0.02, 0.4]], 0.3]]]},
    # the visor lifting: a latch and a softer breath of air in
    'fx.visor_open': {'len': 0.5, 'gain': 0.45, 'pv': None, 'takes': [[['modes', 0, [[760, 0.03, 1], [1500, 0.02, 0.4]], 0.25], ['noise', 0.04, 0.3, 'bp', 1600, 0.7, 0.35, {'att': 0.12, 'curve': 0.8}]]]},
    # choking: two low, rough gasps
    'fx.choke': {'len': 0.7, 'gain': 0.55, 'pv': None, 'takes': [[['noise', 0, 0.22, 'lp', 650, 0.7, 0.55, {'att': 0.02, 'curve': 0.7}], ['noise', 0.3, 0.18, 'lp', 520, 0.7, 0.45, {'att': 0.02, 'curve': 0.7}]],
                                                              [['noise', 0, 0.2, 'lp', 600, 0.7, 0.55, {'att': 0.02, 'curve': 0.7}], ['noise', 0.27, 0.2, 'lp', 560, 0.7, 0.45, {'att': 0.02, 'curve': 0.7}]]]},
    # a jetpack's burn: a low roar with a crackle in it (played a few times a second while it burns)
    'fx.jet_burn': {'len': 0.35, 'gain': 0.4, 'pv': None, 'takes': [[['noise', 0, 0.3, 'lp', 900, 0.7, 0.55, {'att': 0.03, 'curve': 0.8}], ['grains', 0, 0.3, 30, 400, 2400, 1.2, 0.2, {'fade': True}]],
                                                                [['noise', 0, 0.32, 'lp', 820, 0.7, 0.55, {'att': 0.03, 'curve': 0.8}], ['grains', 0, 0.3, 26, 400, 2200, 1.2, 0.2, {'fade': True}]]]},
    # a thruster's puff of cold gas: short and hissing
    'fx.thruster_puff': {'len': 0.2, 'gain': 0.3, 'pv': None, 'takes': [[['noise', 0, 0.15, 'bp', 3200, 1.0, 0.4, {'att': 0.005, 'curve': 0.5}]],
                                                                     [['noise', 0, 0.14, 'bp', 2900, 1.0, 0.4, {'att': 0.005, 'curve': 0.5}]]]},
    # the ship's alarm: two tones, falling and rising (a computer sounds it on the ship bus)
    'fx.alarm': {'len': 1.0, 'gain': 0.45, 'pv': None, 'takes': [[tone(0, 880, 0.2, 0.3, 0.4), tone(0.22, 660, 0.2, 0.3, 0.4), tone(0.44, 880, 0.2, 0.3, 0.4), tone(0.66, 660, 0.25, 0.3, 0.4)]]},
}

def main(d):
    p = pathlib.Path(d) / 'sfx.json'
    sj = json.loads(p.read_text())
    sj['recipes'].update(RECIPES)
    p.write_text(json.dumps(sj, separators=(',', ':'), ensure_ascii=False))
    print('space_sfx: %d sounds' % len(RECIPES))

if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'data')
