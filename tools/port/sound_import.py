#!/usr/bin/env python3
"""Bring recorded music and effects into the game as synthesis PROFILES, the same kind sound_analyze.py makes for the
resource pack (loudness tracks, 26 ERB noise bands, sinusoidal partial tracks): the game resynthesises them on the fly
(src/audio/resynth.cpp) like every other sound. No recording is stored: only the profiles, under our own names.

Two references feed it: a folder of .ogg pieces and effects (--folder, --sfx) and an XACT wave bank with its sound bank
(--bank, --cues: the cue names say which wave is which piece) plus a folder of .wav effects (--sounds). Every path is an
argument; nothing about where they live is kept here.

  python3 tools/port/sound_import.py music --folder <music dir> --bank <wave bank> --cues <sound bank> [--data data] [-j 6]
      -> data/music.json + data/music.bin (each piece its own zlib stream, unpacked when it plays)
      (give one source alone and the other's pieces already in data/music.* are kept; --only name,name redoes those)
  python3 tools/port/sound_import.py sfx --sfx <effects dir> [--sounds <wav effects dir>] [--data data]
      -> data/sounds_more.json + data/sounds_more.bin (loaded after the pack's; its events win)
  python3 tools/port/sound_import.py eval-music <sources> [our name...]    # quality on 30 s excerpts
  python3 tools/port/sound_import.py eval-sfx <sources> [our name...]
  python3 tools/port/sound_import.py size <sources>                       # what the listed pieces cost, and all the rest

The tables below say which recording becomes which of our sounds: MUSIC_FOLDER / MUSIC_BANK (-> our piece name and the
moments it plays in) and SFX (-> our sound name; an optional {'start', 'max'} in seconds cuts a long take, its end faded).
ALIAS gives names the game plays the pack's own events (no new bytes). SFX_LATER holds good matches nothing plays yet: move a
line up to wire it.

Music is long, so its profiles are coarser than an effect's: the loudness every 256 samples (5.3 ms) instead of 128, the
noise bands and partials every 1920 samples (40 ms; the menu theme every 960), at most 24 partials a frame, and the
analysis runs in chunks so a ten-minute piece fits in memory. The game streams a piece: it renders a few seconds ahead
at a time (resynth.h ProfileStream).
"""
import sys, os, json, zlib, struct, pathlib, argparse, subprocess
import numpy as np
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import sound_analyze as SA

SR, NB, NPK, NFFT = SA.SR, SA.NB, SA.NPK, SA.NFFT

# ---- the tables --------------------------------------------------------------------------------------------------------
# Moments (tags) the music director (src/audio/music.cpp) plays a piece in:
#   menu                      the title screen
#   surface, surface:night    the home world's open land by day / by night (any place)
#   <place>, <place>:night    one place of the home world (plains forest jungle desert savanna frost peaks swamp ocean village
#                             redlands glacier mossmire highlands seasonal thornscrub tundra meadow)
#   cave, underwater, nether, end, sky
#   space, ship, station, world_<kind> (lush frozen airless dusty volcanic toxic stormy): off the home world
#   battle                    a boss has turned on you
# A piece may carry a hop of its own (the frame step: 960 finer, 1920 the default).
MUSIC_FOLDER = {   # file in the first reference's music folder -> (our name, moments[, hop])
    'title-menu-music.ogg': ('menu_theme', ['menu'], 960),
    # open space and the ship: slow, wide, starry
    'stellar-acclimation.ogg': ('starlight_drift', ['space', 'ship', 'surface:night', 'sky']),
    'planetarium.ogg': ('orrery_glow', ['space', 'station', 'sky']),
    'vast-immortal-suns.ogg': ('long_suns', ['space', 'end']),
    'hymn-to-the-stars.ogg': ('star_hymn', ['space', 'ship', 'surface:night']),
    'accretion-disc.ogg': ('dust_ring', ['space', 'end']),
    'on-the-beach-at-night.ogg': ('night_shore', ['ship', 'world_lush', 'surface:night', 'ocean:night']),
    'swansong.ogg': ('last_song', ['ship']),
    'home-concept-loop.ogg': ('cabin_loop', ['ship', 'station']),
    'atlas.ogg': ('chart_room', ['station', 'ship']),
    # other worlds by kind
    'forest-loop.ogg': ('green_canopy', ['world_lush', 'surface', 'forest', 'plains', 'meadow']),
    'tentacle-exploration1.ogg': ('deep_growth', ['world_toxic', 'cave', 'swamp', 'mossmire']),
    'arctic-exploration1.ogg': ('white_waste', ['world_frozen', 'frost', 'tundra', 'glacier', 'peaks']),
    'arctic-exploration2.ogg': ('frost_light', ['world_frozen', 'frost:night', 'tundra', 'glacier']),
    'desert-exploration1.ogg': ('dune_walk', ['world_dusty', 'desert', 'savanna', 'redlands']),
    'desert-exploration2.ogg': ('red_sands', ['world_dusty', 'desert:night', 'redlands', 'thornscrub']),
    'lava-exploration1.ogg': ('ember_crust', ['world_volcanic', 'nether']),
    'lava-exploration2.ogg': ('magma_halls', ['world_volcanic', 'nether']),
    'crystal-exploration1.ogg': ('glass_caves', ['world_airless', 'cave']),
    'ocean-exploration2.ogg': ('tide_pools', ['world_lush', 'world_stormy', 'ocean', 'underwater']),
    'scorian-flow.ogg': ('cinder_flow', ['world_volcanic', 'world_stormy', 'nether']),
    'ultramarine.ogg': ('blue_deep', ['world_stormy', 'world_lush', 'ocean', 'underwater']),
    # a boss
    'forest-battle2.ogg': ('fight_green', ['battle']),
    'arctic-battle1-loop.ogg': ('fight_frost', ['battle']),
    'desert-battle-2.ogg': ('fight_sand', ['battle']),
    'crystal-battle1-loop.ogg': ('fight_glass', ['battle']),
}
MUSIC_BANK = {     # cue in the second reference's sound bank -> (our name, moments[, hop])
    # the home world's surface
    'Music_1': ('first_light', ['surface']), 'Music_18': ('green_hills', ['surface']),
    'Music_44': ('windy_fields', ['surface', 'peaks', 'highlands']),
    'Music_3': ('quiet_night', ['surface:night']), 'Music_46': ('market_day', ['village']),
    'Music_47': ('lantern_night', ['village:night', 'surface:night']),
    'Music_7': ('vine_canopy', ['jungle', 'world_lush']), 'Music_55': ('vine_night', ['jungle:night']),
    'Music_21': ('sun_dunes', ['desert', 'savanna', 'redlands', 'world_dusty']),
    'Music_14': ('snowfall', ['frost', 'tundra', 'glacier', 'world_frozen']),
    'Music_22': ('sea_breeze', ['ocean']), 'Music_43': ('sea_night', ['ocean:night', 'underwater']),
    'Music_19': ('rain_song', ['swamp', 'mossmire', 'world_stormy']),
    # under the ground
    'Music_4': ('stone_deep', ['cave']), 'Music_31': ('hollow_echo', ['cave']),
    'Music_29': ('glow_caps', ['cave', 'world_toxic']), 'Music_54': ('root_maze', ['cave', 'jungle:night']),
    'Music_61': ('buried_sands', ['desert:night', 'world_dusty']),
    'Music_20': ('ice_caverns', ['frost:night', 'glacier', 'world_frozen']),
    # the other lands
    'Music_36': ('ash_halls', ['nether']), 'Music_2': ('dread_moon', ['end']), 'Music_23': ('old_vaults', ['end', 'cave']),
    'Music_42': ('high_air', ['sky']), 'Music_15': ('high_night', ['sky', 'space']),
    # other worlds by kind
    'Music_52': ('thunderhead', ['world_stormy']), 'Music_40': ('sand_squall', ['world_dusty']),
    'Music_8': ('blight', ['world_toxic']), 'Music_16': ('red_rot', ['world_toxic', 'world_volcanic']),
    'Music_9': ('bright_fields', ['world_lush']),
    # a boss
    'Music_5': ('boss_rush', ['battle']), 'Music_12': ('boss_fury', ['battle']), 'Music_13': ('boss_dread', ['battle']),
    'Music_25': ('boss_storm', ['battle']),
}

# (source, file) -> our sound name: the game plays "<name>", looked up as the pack event fx.<name>. A name listed more
# than once gets one take per file, in order. Source 'a' = the first reference's effects folder (--sfx), 'b' = the
# second's (--sounds). Picked where the game had no sound at all, where ours was built by hand to imitate one of these very
# recordings (the ship's), or where ours was a stand-in.
SFX = [
    # sounds the game asked for and had none
    ('a', 'interface/crafting_tech1.ogg', 'anvil_use'), ('a', 'interface/crafting_tech2.ogg', 'anvil_use'),
    ('a', 'melee/bite.ogg', 'bite'), ('a', 'npc/monsters/monster_bite1.ogg', 'bite'), ('a', 'npc/monsters/monster_bite2.ogg', 'bite'),
    ('a', 'tech/mech_deactivate.ogg', 'break'),
    ('a', 'tech/tech_dash.ogg', 'breeze_shoot'),
    ('a', 'interface/clickon_success.ogg', 'click_on'),
    ('a', 'tools/energypickaxe_hit1.ogg', 'dig_stone'), ('a', 'tools/energypickaxe_hit2.ogg', 'dig_stone'), ('a', 'tools/energypickaxe_hit3.ogg', 'dig_stone'),
    ('a', 'projectiles/flame_burn.ogg', 'fire_ignite'), ('a', 'projectiles/blast_small_fire1.ogg', 'fire_ignite'),
    ('a', 'objects/bookcase_open.ogg', 'page'),
    ('a', 'objects/steel_elevator_hit.ogg', 'piston'), ('a', 'objects/mechanical_elevator_hit1.ogg', 'piston'),
    ('a', 'melee/swing_dagger.ogg', 'swing_light'), ('a', 'melee/swing_shortsword.ogg', 'swing_light'),
    # the ship: ours were built to these recordings' measured numbers; now the recordings themselves, resynthesised
    ('a', 'objects/airlock_open.ogg', 'ship_airlock_open'), ('a', 'objects/airlock_close.ogg', 'ship_airlock_close'),
    ('a', 'objects/airlock_heavy_open.ogg', 'ship_hatch_open'), ('a', 'objects/airlock_heavy_close.ogg', 'ship_hatch_close'),
    ('a', 'objects/metalslidingdoor_open.ogg', 'ship_door_open'), ('a', 'objects/metalslidingdoor_close.ogg', 'ship_door_close'),
    ('a', 'cinematics/teleporting_start.ogg', 'ship_beam_charge'),
    ('a', 'tools/teleport_up.ogg', 'ship_beam_out'), ('a', 'tools/teleport_down.ogg', 'ship_beam_in'),
    ('a', 'interface/hyperspace_start.ogg', 'ship_jump', {'max': 6.0}), ('a', 'interface/hyperspace_end.ogg', 'ship_jump_out', {'max': 6.0}),
    ('a', 'interface/nav_select.ogg', 'ship_ui_blip'), ('a', 'interface/nav_select2.ogg', 'ship_ui_select'),
    ('a', 'interface/ship_confirm1.ogg', 'ship_ui_confirm'), ('a', 'interface/ship_confirm2.ogg', 'ship_ui_confirm'),
    ('a', 'interface/ship_error1.ogg', 'ship_ui_deny'), ('a', 'interface/nav_insufficient_fuel.ogg', 'ship_no_fuel'),
    ('a', 'interface/nav_computer_on.ogg', 'ship_ui_open'), ('a', 'interface/nav_computer_off.ogg', 'ship_ui_close'),
    ('a', 'interface/keypad_press.ogg', 'ship_ui_type'),
    ('a', 'interface/aichatter1.ogg', 'ship_computer_chatter'), ('a', 'interface/aichatter2.ogg', 'ship_computer_chatter'),
    ('a', 'interface/ship_powerup.ogg', 'ship_power_up'), ('a', 'interface/thruster_off.ogg', 'ship_arrive'),
    ('a', 'cinematics/ship_upgrade/ship_repair.ogg', 'ship_repair_done', {'max': 4.0}),
    # the multitool (sim/multitool.cpp; the beam's start, hum and stop: client/tool_audio.cpp)
    ('a', 'interface/actionbar_select.ogg', 'mt_mode'),
    ('a', 'gun/reload/pistol_reload_clip1.ogg', 'mt_battery'), ('a', 'gun/reload/pistol_reload_clip2.ogg', 'mt_battery'),
    ('a', 'interface/energy_out1.ogg', 'mt_empty'), ('a', 'projectiles/fire_out.ogg', 'mt_overheat'), ('a', 'interface/energy_full1.ogg', 'mt_cooled'),
    ('a', 'gun/plasma_pistol1.ogg', 'mt_bolt'), ('a', 'gun/plasma_pistol2.ogg', 'mt_bolt'),
    ('a', 'interface/scan.ogg', 'mt_scan'),
    ('a', 'gun/mech_beamdrill_windup.ogg', 'mt_beam_start', {'max': 0.7}), ('a', 'gun/mech_beamdrill_loop.ogg', 'mt_beam_loop', {'max': 3.0, 'start': 1.0}),
    ('a', 'gun/mech_beamdrill_winddown.ogg', 'mt_beam_stop', {'max': 1.0}),
    # scanning, the tools, the benches and machines, the suit
    ('a', 'interface/nav_scanning_single.ogg', 'scan_pulse'), ('a', 'interface/stationtransponder_valid1.ogg', 'scan_found'),
    ('a', 'interface/clickon_error_single.ogg', 'scan_none'), ('a', 'objects/mechcrafting_weld.ogg', 'weld'),
    ('a', 'interface/crafting_furnacetech.ogg', 'fab_start', {'max': 1.6}),
    ('a', 'interface/inventory_pickup1.ogg', 'item_take'), ('a', 'interface/inventory_pickup2.ogg', 'item_take'),
    ('a', 'interface/inventory_putdown1.ogg', 'item_lay'), ('a', 'interface/inventory_putdown2.ogg', 'item_lay'),
    ('a', 'interface/item_holster.ogg', 'module_remove'),
    ('a', 'interface/mech_energy_refill.ogg', 'jet_refuel'), ('a', 'objects/gasbooster_off.ogg', 'suit_air_refill'),
    ('a', 'statuseffects/stimuse.ogg', 'hazard_recharge'),
    # more the game played with nothing behind them
    ('a', 'melee/swing_hammer.ogg', 'swing_heavy'), ('a', 'melee/swing_axe.ogg', 'swing_heavy'),
    ('a', 'gun/paintgun1.ogg', 'dye_use'), ('a', 'interface/clickon_error.ogg', 'door_locked'),
    ('a', 'projectiles/gustchime1.ogg', 'amethyst_chime', {'max': 2.0}),
    # the suit and its jets
    ('a', 'tech/tech_jetpack_thrust1.ogg', 'jet_burn'), ('a', 'tech/tech_jetpack_thrust2.ogg', 'jet_burn'),
    ('a', 'interface/drowning1.ogg', 'choke'), ('a', 'interface/drowning2.ogg', 'choke'),
]
# Sounds the game asks for by a name of their own that the pack already has under another event: the same profiles, no bytes.
# our name -> the pack events to borrow (the first the pack has)
ALIAS = {'wool_place': ['wool.place'], 'wood_place': ['wood.place'], 'chain_place': ['chain.place', 'iron.place', 'stone.place'],
         'ghast_moan': ['mob.ghast'], 'ghast_fireball': ['fx.ghast_shoot']}
# Good matches for things the game doesn't make yet, or would make better with them: not built (move a line into SFX).
SFX_LATER = [
    ('a', 'objects/alarmbell_loop.ogg', 'ship_alarm_bell'), ('a', 'interface/hyperspace_loop.ogg', 'ship_jump_loop'),
    ('a', 'cinematics/teleporting_loop.ogg', 'ship_beam_loop'), ('a', 'objects/shipengine.ogg', 'ship_engine_loop'),
    ('a', 'tools/area_scan1.ogg', 'scanner_sweep'), ('a', 'tools/drill_hit.ogg', 'drill_hit'), ('a', 'objects/mechcrafting_loop.ogg', 'fab_running'),
    ('a', 'blocks/footstep_metallic.ogg', 'metal.step'), ('a', 'blocks/footstep_lightmetal.ogg', 'metal.step'),
    ('a', 'blocks/footstep_girder.ogg', 'girder.step'), ('a', 'tech/tech_doublejump.ogg', 'double_jump'),
    ('a', 'environmental/moon_surface.ogg', 'amb_airless'), ('a', 'environmental/arctic_day.ogg', 'amb_frozen'),
    ('a', 'environmental/desert_day.ogg', 'amb_dusty'), ('a', 'environmental/magma_day.ogg', 'amb_volcanic'),
    ('a', 'environmental/ocean_surface_stormy.ogg', 'amb_stormy'), ('a', 'environmental/jungle_day.ogg', 'amb_lush'),
    ('a', 'weather/blizzard.ogg', 'amb_blizzard'), ('a', 'weather/sandstorm.ogg', 'amb_sandstorm'),
    ('a', 'gun/ar1.ogg', 'rifle_shot'), ('a', 'gun/bow_loose.ogg', 'bow_loose'),
    ('a', 'melee/blunt_hit_metal1.ogg', 'hit_metal'), ('a', 'interface/item_equip.ogg', 'equip_item'),
    ('b', 'Door_Opened.wav', 'door_open'), ('b', 'Door_Closed.wav', 'door_close'),
    ('b', 'Menu_Tick.wav', 'ui_tick'), ('b', 'Menu_Open.wav', 'ui_open'), ('b', 'Menu_Close.wav', 'ui_close'),
    ('b', 'Grab.wav', 'pickup'), ('b', 'Coin_0.wav', 'coin'), ('b', 'Unlock.wav', 'unlock'), ('b', 'Double_Jump.wav', 'double_jump'),
    ('b', 'Shatter.wav', 'shatter'), ('b', 'Tink_0.wav', 'tink'), ('b', 'MaxMana.wav', 'energy_full'), ('b', 'Research.wav', 'research'),
]
SFX_PEAK = 0.55          # every take brought to this peak (the variant's volume): the ship's own level

# ---- the second reference's wave bank (XACT: WBND + SDBK) --------------------------------------------------------------
MSADPCM_COEF = [(256, 0), (512, -256), (0, 0), (192, 64), (240, 0), (460, -208), (392, -232)]

def bank_cues(xsb):
    """cue name -> wave index (simple cues, each one sound on one wave)."""
    d = pathlib.Path(xsb).read_bytes()
    if d[:4] != b'SDBK': raise ValueError('not a sound bank')
    simple = struct.unpack_from('<H', d, 0x13)[0]; total = struct.unpack_from('<H', d, 0x19)[0]
    cnl = struct.unpack_from('<H', d, 0x1e)[0]; offs = struct.unpack_from('<IIII', d, 0x22)
    names = [n.decode() for n in d[offs[2]:offs[2] + cnl].split(b'\0')][:total]
    out = {}
    for i in range(simple):
        _, so = struct.unpack_from('<BI', d, offs[0] + 5 * i)
        if d[so] & 1: continue   # (a complex sound: none in this bank)
        out[names[i]] = struct.unpack_from('<H', d, so + 9)[0]
    return out

def bank_wave(xwb, index):
    """One wave of the bank, decoded to mono 48 kHz (MS-ADPCM or PCM entries; ffmpeg decodes, nothing is written)."""
    with open(xwb, 'rb') as f:
        h = f.read(52)
        if h[:4] != b'WBND': raise ValueError('not a wave bank')
        segs = [struct.unpack_from('<II', h, 12 + 8 * i) for i in range(5)]
        f.seek(segs[0][0]); bd = f.read(segs[0][1]); mes = struct.unpack_from('<I', bd, 72)[0]
        f.seek(segs[1][0] + index * mes); fd, fmt, po, pl = struct.unpack_from('<IIII', f.read(16))
        f.seek(segs[4][0] + po); data = f.read(pl)
    tag, ch, sr, ba, bits = fmt & 3, (fmt >> 2) & 7, (fmt >> 5) & 0x3ffff, (fmt >> 23) & 0xff, fmt >> 31
    if tag == 2:
        align = (ba + 22) * ch; spb = (align - 7 * ch) * 2 // ch + 2
        ext = struct.pack('<HH', spb, len(MSADPCM_COEF)) + b''.join(struct.pack('<hh', *c) for c in MSADPCM_COEF)
        fmtc = struct.pack('<HHIIHHH', 2, ch, sr, sr * align // spb, align, 4, len(ext)) + ext
    elif tag == 0:
        bps = 16 if bits else 8
        fmtc = struct.pack('<HHIIHH', 1, ch, sr, sr * ch * bps // 8, ch * bps // 8, bps)
    else: raise ValueError('wave %d: format %d not supported' % (index, tag))
    wav = b'RIFF' + struct.pack('<I', 4 + 8 + len(fmtc) + 8 + len(data)) + b'WAVE' + b'fmt ' + struct.pack('<I', len(fmtc)) + fmtc + b'data' + struct.pack('<I', len(data)) + data
    r = subprocess.run(['ffmpeg', '-v', 'error', '-f', 'wav', '-i', 'pipe:0', '-ac', '1', '-ar', str(SR), '-f', 'f32le', '-'], input=wav, capture_output=True)
    if r.returncode: raise RuntimeError('wave %d: %s' % (index, r.stderr.decode()[:200]))
    return np.frombuffer(r.stdout, np.float32).astype(np.float64)

# ---- analysis of a long piece (the same model as sound_analyze.analyze, in chunks) ------------------------------------
def split_lo(x, chunk=1 << 20, pad=16384):
    """The part below the crossover (a brick-wall split like sound_analyze's), done in overlapping chunks."""
    lo = np.zeros_like(x)
    for s in range(0, len(x), chunk):
        a, b = max(0, s - pad), min(len(x), s + chunk + pad)
        seg = x[a:b]; m = len(seg)
        l = np.fft.irfft(np.fft.rfft(seg) * (np.fft.rfftfreq(m, 1 / SR) < SA.XO), m)
        e = min(len(x), s + chunk)
        lo[s:e] = l[s - a:e - a]
    return lo

def frame_rows(x, n, hop, i0, i1):
    idx = np.arange(i0, i1)[:, None] * hop + np.arange(n)[None, :] - n // 2
    return np.where((idx >= 0) & (idx < len(x)), x[np.clip(idx, 0, len(x) - 1)], 0.0)

def analyze_long(x, hop=1920, fine=256, npk=24, min_len=4, chunk=384):
    n = len(x); nfr = n // hop + 1
    lo = split_lo(x)
    fine_lo, fine_hi = SA.loudness(lo, fine), SA.loudness(x - lo, fine)
    del lo
    wpk = np.hanning(NPK); swp = wpk.sum(); nb = NPK // 2 + 1
    nblk = (nb - 1) // 64
    pos = (np.arange(nb) - 32) / 64.0
    j0 = np.clip(np.floor(pos).astype(int), 0, nblk - 1); j1 = np.minimum(j0 + 1, nblk - 1)
    u = np.clip(pos - j0, 0, 1); u[pos < 0] = 0
    kmin = int(np.ceil(35 * NPK / SR))
    peaks = [None] * nfr; rowmax = np.full(nfr, -400.0)
    for i0 in range(0, nfr, chunk):
        i1 = min(nfr, i0 + chunk)
        L = 20 * np.log10(np.abs(np.fft.rfft(frame_rows(x, NPK, hop, i0, i1) * wpk, axis=1)) + 1e-12)
        blk = np.median(L[:, :nblk * 64].reshape(len(L), nblk, 64), axis=2)
        floor = blk[:, j0] * (1 - u) + blk[:, j1] * u
        rm = L.max(axis=1); rowmax[i0:i1] = rm
        c = np.zeros_like(L, dtype=bool)
        c[:, 1:-1] = (L[:, 1:-1] > L[:, :-2]) & (L[:, 1:-1] >= L[:, 2:]) & (L[:, 1:-1] > floor[:, 1:-1] + 14) & (L[:, 1:-1] > (rm - 50)[:, None])
        c[:, :kmin + 1] = False
        for r in range(len(L)):
            ks = np.nonzero(c[r])[0]
            if len(ks) > npk: ks = ks[np.argsort(-L[r, ks])[:npk]]
            if not len(ks): peaks[i0 + r] = (np.zeros(0), np.zeros(0), np.zeros(0)); continue
            a, b, cc = L[r, ks - 1], L[r, ks], L[r, ks + 1]
            den = a - 2 * b + cc
            p = np.where(den != 0, 0.5 * (a - cc) / np.where(den != 0, den, 1), 0)
            lv = b - 0.25 * (a - cc) * p
            peaks[i0 + r] = ((ks + p) * SR / NPK, 2 * 10 ** (lv / 20) / swp, lv)
    fmax = rowmax.max()
    # link peaks into tracks (as sound_analyze: the nearest within 3 %, greedy)
    tracks, active = [], []
    for i in range(nfr):
        f, a, lv = peaks[i]; keep = lv > fmax - 70
        free = list(zip(f[keep].tolist(), a[keep].tolist())); nxt = []
        for tr in active:
            f0 = tr['f'][-1]; best, bd = None, max(15.0, f0 * 0.03)
            for j, (ff, aa) in enumerate(free):
                d = abs(ff - f0)
                if d < bd: best, bd = j, d
            if best is not None:
                ff, aa = free.pop(best); tr['f'].append(ff); tr['a'].append(aa); nxt.append(tr)
            else: tracks.append(tr)
        for ff, aa in free: nxt.append({'s': i, 'f': [ff], 'a': [aa]})
        active = nxt
    tracks += active
    tracks = [t for t in tracks if len(t['f']) >= min_len]
    tracks.sort(key=lambda t: t['s'])
    # noise bands: the spectrum with the partials' bins taken out
    Fr = np.concatenate([np.arange(t['s'], t['s'] + len(t['f'])) for t in tracks]) if tracks else np.zeros(0, int)
    Kb = np.concatenate([np.round(np.array(t['f']) * NFFT / SR).astype(int) for t in tracks]) if tracks else np.zeros(0, int)
    order = np.argsort(Fr, kind='stable'); Fr, Kb = Fr[order], Kb[order]
    wn = np.hanning(NFFT); s2 = (wn ** 2).sum()
    nbins = NFFT // 2 + 1; fb = np.arange(nbins) * SR / NFFT
    Bsel = np.zeros((nbins, NB))
    for b in range(NB):
        sel = (fb >= SA.EDGES[b]) & (fb < SA.EDGES[b + 1]) if b < NB - 1 else (fb >= SA.EDGES[b])
        if not sel.any():
            d = np.abs(fb - (SA.EDGES[b] + SA.EDGES[b + 1]) / 2); sel = d == d.min()
        Bsel[:, b] = sel
    bands = np.zeros((nfr, NB))
    for i0 in range(0, nfr, chunk):
        i1 = min(nfr, i0 + chunk)
        P = np.abs(np.fft.rfft(frame_rows(x, NFFT, hop, i0, i1) * wn, axis=1)) ** 2 / s2
        M = np.ones_like(P)
        a, b = np.searchsorted(Fr, i0), np.searchsorted(Fr, i1)
        for d in range(-2, 3): M[Fr[a:b] - i0, np.clip(Kb[a:b] + d, 0, nbins - 1)] = 0
        cnt = M @ Bsel; tot = (P * M) @ Bsel; allm = (P @ Bsel) / Bsel.sum(axis=0)
        bands[i0:i1] = np.where(cnt > 0, tot / np.maximum(cnt, 1), allm * 0.1)
    bands = np.round(10 * np.log10(bands + 1e-30) / 2) * 2
    return {'n': n, 'hop': hop, 'fine': np.round(fine_hi), 'fine_lo': np.round(fine_lo), 'bands': bands, 'tracks': tracks}

def encode_checked(p):
    if len(p['bands']) > 65535 or len(SA.split_tracks(p['tracks'])) > 65535: raise ValueError('profile too long for the format')
    return SA.encode(p)

def with_fine(fine, fn, *a, **k):
    """sound_analyze's decode/resynth with another loudness block."""
    B0, B1 = SA.FINE, SA.FINE_LO
    try:
        SA.FINE = SA.FINE_LO = fine; return fn(*a, **k)
    finally:
        SA.FINE, SA.FINE_LO = B0, B1

# ---- music ------------------------------------------------------------------------------------------------------------
FINE_MUSIC = 256
NPK_MUSIC = 24

def music_list(a):
    """[(our name, moments, hop, loader)] for the sources given."""
    out = []
    if a.folder:
        for f, e in MUSIC_FOLDER.items():
            p = pathlib.Path(a.folder) / f
            if p.exists(): out.append((e[0], e[1], e[2] if len(e) > 2 else 1920, ('file', str(p))))
            else: print('not found:', f, file=sys.stderr)
    if a.bank:
        cues = bank_cues(a.cues)
        for c, e in MUSIC_BANK.items():
            if c in cues: out.append((e[0], e[1], e[2] if len(e) > 2 else 1920, ('bank', a.bank, cues[c])))
            else: print('no cue', c, file=sys.stderr)
    return out

def load_source(src):
    return SA.decode(src[1]) if src[0] == 'file' else bank_wave(src[1], src[2])

def _music_one(job):
    name, moods, hop, src = job
    x = load_source(src)
    if len(x) < SR: return name, None, 0
    return name, encode_checked(analyze_long(x, hop=hop, fine=FINE_MUSIC, npk=NPK_MUSIC)), len(x) / SR

def cmd_music(a):
    data = pathlib.Path(a.data); out_json, out_bin = data / 'music.json', data / 'music.bin'
    only = set(a.only.split(',')) if a.only else None
    todo = [j for j in music_list(a) if not only or j[0] in only]
    # pieces made before stay unless redone here (one source at a time, or --only)
    old, oldbin, oldmoods = {}, b'', {}
    if out_json.exists() and out_bin.exists():
        oj = json.loads(out_json.read_text()); oldbin = out_bin.read_bytes(); old = oj.get('sounds', {}); oldmoods = oj.get('pieces', {})
    names_all = {e[0] for e in MUSIC_FOLDER.values()} | {e[0] for e in MUSIC_BANK.values()}
    from multiprocessing import Pool
    got, secs = {}, {}
    with Pool(max(1, a.j)) as pool:
        for name, b, s in pool.imap_unordered(_music_one, todo):
            if b is None: continue
            got[name] = zlib.compress(b, 9); secs[name] = s
            print('%-16s %5.0f s  %8d B  %5.0f B/s' % (name, s, len(got[name]), len(got[name]) / s), file=sys.stderr, flush=True)
    moods = {e[0]: e[1] for e in list(MUSIC_FOLDER.values()) + list(MUSIC_BANK.values())}
    blob, index, pieces = bytearray(), {}, {}
    for name in sorted(names_all):
        if name in got: z, raw = got[name], len(zlib.decompress(got[name]))
        elif name in old: o, n, raw = old[name]; z = oldbin[o:o + n]
        else: continue
        index[name] = [len(blob), len(z), raw]; blob += z; pieces[name] = moods[name]
    out_bin.write_bytes(bytes(blob))
    meta = {'about': 'Synthesis profiles of recorded music pieces (tools/port/sound_import.py music). No audio: levels, bands and partials only. Each piece is its own zlib stream: sounds = name -> [offset, packed, unpacked].',
            'rate': SR, 'bands': NB, 'nfft': NFFT, 'fine': FINE_MUSIC, 'db0': SA.DB0, 'packed': 'each',
            'edges': [round(e, 2) for e in SA.EDGES], 'sounds': index, 'events': {}, 'pieces': pieces}
    out_json.write_text(json.dumps(meta, separators=(',', ':')))
    print('music: %d pieces, %.2f MB (+ json %d B)' % (len(index), len(blob) / 1e6, out_json.stat().st_size))

def excerpt(x, at, secs):
    s = int(len(x) * at); return x[s:s + int(secs * SR)]

def cmd_size(a):
    """Every piece of the sources (listed or not) measured on a 60 s excerpt and scaled to its length."""
    rows = []
    listed = set(MUSIC_FOLDER) | set(MUSIC_BANK)
    srcs = []
    if a.folder: srcs += [(f.name, ('file', str(f))) for f in sorted(pathlib.Path(a.folder).glob('*.ogg'))]
    if a.bank: srcs += [(c, ('bank', a.bank, w)) for c, w in sorted(bank_cues(a.cues).items(), key=lambda t: t[1])]
    for key, src in srcs:
        x = load_source(src); s = len(x) / SR
        ex = excerpt(x, 0.3, 60) if s > 70 else x
        bps = len(zlib.compress(encode_checked(analyze_long(ex, fine=FINE_MUSIC, npk=NPK_MUSIC)), 9)) / max(1, len(ex) / SR)
        rows.append((key, s, bps * s, key in listed))
        print('%-32s %5.0f s  ~%6.0f kB %s' % (key, s, bps * s / 1e3, 'listed' if key in listed else ''), flush=True)
    for lab, sel in (('listed', True), ('not listed', False)):
        r = [x for x in rows if x[3] == sel]
        print('%s: %d pieces, %.0f min, ~%.1f MB' % (lab, len(r), sum(x[1] for x in r) / 60, sum(x[2] for x in r) / 1e6))

def cmd_eval_music(a, names, secs=30.0):
    rows = []
    for name, moods, hop, src in music_list(a):
        if names and name not in names: continue
        x = load_source(src)
        for at in (0.25, 0.6):
            ex = excerpt(x, at, secs)
            b = encode_checked(analyze_long(ex, hop=hop, fine=FINE_MUSIC, npk=NPK_MUSIC))
            p = with_fine(FINE_MUSIC, SA.decode_profile, b)
            y = with_fine(FINE_MUSIC, SA.resynth, p, seed=7); y2 = with_fine(FINE_MUSIC, SA.resynth, p, seed=8)
            d, c = SA.distance(ex, y); floor = SA.distance(y2, y)[0]
            dn = SA.distance(ex, SA.match_fine(np.random.default_rng(3).standard_normal(len(ex)), SA.loudness(ex, SA.FINE), SA.FINE))[0]
            rows.append((d, c, floor, dn, len(zlib.compress(b, 9)) / secs / 1e3))
            print('%-16s @%2.0f%%  dist %5.2f dB  env r %.3f  (floor %5.2f, noise-with-envelope %5.2f)  %.2f kB/s' % ((name, at * 100) + rows[-1]), flush=True)
    if rows:
        R = np.array(rows)
        print('N=%d  mean dist %.2f dB  env r %.3f  floor %.2f  noise-with-envelope %.2f  %.2f kB/s' % ((len(R),) + tuple(R.mean(axis=0))))

# ---- effects ----------------------------------------------------------------------------------------------------------
def sfx_path(a, src, rel):
    root = a.sfx if src == 'a' else a.sounds
    return pathlib.Path(root) / rel if root else None

def trim(x, opt):
    """A take cut to the part that fits ('start', 'max' seconds), its end faded (a tenth of it, at most 0.4 s)."""
    if opt.get('start'): x = x[int(opt['start'] * SR):]
    if opt.get('max') and len(x) > opt['max'] * SR:
        x = x[:int(opt['max'] * SR)].copy(); f = min(int(0.4 * SR), len(x) // 10)
        x[-f:] *= np.linspace(1, 0, f) ** 2
    return x

def cmd_sfx(a):
    data = pathlib.Path(a.data)
    blob, index, events, take = bytearray(), {}, {}, {}
    for e in SFX:
        src, rel, ours = e[:3]; opt = e[3] if len(e) > 3 else {}
        p = sfx_path(a, src, rel)
        if not p or not p.exists(): print('not found:', src, rel, file=sys.stderr); continue
        x = trim(SA.decode(p), opt)
        if len(x) < 64: continue
        x = x * min(1.0, 0.7 / max(float(np.abs(x).max()), 1e-6))   # (headroom: a take mastered to full scale would soft-clip when resynthesised)
        b = SA.encode(SA.analyze(x))
        take[ours] = take.get(ours, 0) + 1
        key = 'more/%s_%d' % (ours, take[ours])
        index[key] = [len(blob), len(b)]; blob += b
        y = SA.resynth(SA.decode_profile(b), seed=3)   # the take's volume: its resynthesis brought to the common peak
        vol = round(min(10.0, SFX_PEAK / max(float(np.abs(y).max()) if len(y) else 1.0, 1e-4)), 3)
        events.setdefault('fx.' + ours, []).append([key, 1.0, vol])
    pack = json.loads((data / 'sounds.json').read_text()).get('events', {}) if (data / 'sounds.json').exists() else {}
    for ours, evs in ALIAS.items():
        got = next((pack[e] for e in evs if e in pack), None)
        if got: events['fx.' + ours] = got
        else: print('no pack event for', ours, file=sys.stderr)
    z = zlib.compress(bytes(blob), 9)
    (data / 'sounds_more.bin').write_bytes(z)
    meta = {'about': 'Synthesis profiles of more recorded effects (tools/port/sound_import.py sfx). No audio: levels, bands and partials only.',
            'rate': SR, 'bands': NB, 'nfft': NFFT, 'fine': SA.FINE, 'db0': SA.DB0, 'raw': len(blob),
            'edges': [round(e, 2) for e in SA.EDGES], 'sounds': index, 'events': events}
    (data / 'sounds_more.json').write_text(json.dumps(meta, separators=(',', ':')))
    print('sfx: %d takes for %d sounds, %d B (+ json %d B)' % (len(index), len(events), len(z), (data / 'sounds_more.json').stat().st_size))

def cmd_eval_sfx(a, names):
    rows = []
    for e in SFX:
        src, rel, ours = e[:3]
        p = sfx_path(a, src, rel)
        if (names and ours not in names) or not p or not p.exists(): continue
        x = trim(SA.decode(p), e[3] if len(e) > 3 else {})
        y = SA.resynth(SA.decode_profile(SA.encode(SA.analyze(x))), seed=7); d, c = SA.distance(x, y)
        dn = SA.distance(x, SA.match_fine(np.random.default_rng(3).standard_normal(len(x)), SA.loudness(x, SA.FINE), SA.FINE))[0]
        rows.append((d, c, dn)); print('%-22s dist %5.2f dB  env r %.3f  (noise-with-envelope %5.2f)' % (ours, d, c, dn), flush=True)
    if rows:
        R = np.array(rows); print('N=%d  mean dist %.2f dB  env r %.3f  noise-with-envelope %.2f' % ((len(R),) + tuple(R.mean(axis=0))))

if __name__ == '__main__':
    ap = argparse.ArgumentParser(description='recorded music and effects -> synthesis profiles')
    ap.add_argument('cmd', choices=['music', 'sfx', 'eval-music', 'eval-sfx', 'size']); ap.add_argument('names', nargs='*')
    ap.add_argument('--folder', help='the first reference: its music folder (.ogg)')
    ap.add_argument('--bank', help='the second reference: its wave bank (.xwb)'); ap.add_argument('--cues', help='...and its sound bank (.xsb)')
    ap.add_argument('--sfx', help='the first reference: its effects folder'); ap.add_argument('--sounds', help='the second reference: its effects folder (.wav)')
    ap.add_argument('--data', default='data'); ap.add_argument('-j', type=int, default=6); ap.add_argument('--only', default='')
    a = ap.parse_args()
    if a.bank and not a.cues: ap.error('--bank needs --cues')
    {'music': lambda: cmd_music(a), 'sfx': lambda: cmd_sfx(a), 'size': lambda: cmd_size(a),
     'eval-music': lambda: cmd_eval_music(a, set(a.names)), 'eval-sfx': lambda: cmd_eval_sfx(a, set(a.names))}[a.cmd]()
