#!/usr/bin/env python3
"""Makes or refreshes website/plugins/<Name>.json from a plugin's own source (the parameter table, its help
text, the presets, the About text of the editor and the description), so a manual cannot drift from the plugin.

  python3 tools/gen-manual-json.py <Name> [--new]      # --new: write a full file; without it only the
                                                       # stats, the controls table, the presets and a
                                                       # "What changed" note are refreshed, the prose is kept
Then:  NODE_PATH=$(npm root -g) node website/build.mjs <Name>
"""
import re, sys, json, glob, os
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

PAID = {  # prices (USD since 2026-11-30, the same numbers as before when they were CAD), from VERSIONS.md "Licensing"
 'Aether':25,'Apothecary':30,'Beastiary':35,'Castbound':20,'Changeling':5,'Conflux':40,'Coven':40,'Exorcist':25,'Farcall':10,
 'Temper':25,'Anvil':25,'Warden':25,'Vault':25,'Fray':25,'Thud':25,'Nimbus':25,'Prism':25,'Vane':25,'Chantry':25,'Reckoner':25,'GoblinGate':5,'Grindstone':10,'Hollow':40,'Leyline':10,'Lich':40,'Liturgy':20,'Loot':10,'Masonry':35,
 'Masquerade':30,'Matterize':20,'Mimic':5,'Ono':5,'Ouroboros':10,'Pan71':20,'Penrose':5,'Reaver':10,'Revenant':10,
 'Aeolus':10,'Siegecraft':40,'Augur':5,'Canopy':15,'Cataclysm':30,'Atlas':50,'Legion':40,'Portal':20,'Rift':10,'Shroom':10,'Fracture':10,'Dwindling':10,'Sieve':10,'SirLongbody':5,'Slumber':15,'Tongues':5,'Undercroft':5,'Upmix71':15,'Vessel':10,'Leviathan':10}
SHOW = {'BellOfSilence':'Bell of Silence','SirLongbody':'Sir Longbody','GoblinGate':'Goblin Gate','Ono':'ONO','Upmix71':'Upmix71'}
MOTIF = {'Apothecary':'meter','BellOfSilence':'hollow','Exorcist':'wave','Temper':'impact','Hallmark':'meter','Leviathan':'wave','Leyline':'meter','Aeolus':'hollow','Slumber':'room'}

def cstr(s):  # concatenated C string literals -> text
    out = ''
    for m in re.finditer(r'"((?:[^"\\]|\\.)*)"', s):
        out += m.group(1).replace('\\n', '\n').replace('\\"', '"').replace('\\\\', '\\')
    return out

def find_dir(name):
    d = glob.glob(f'{root}/plugins/*/{name}')
    return d[0] if d else None

def read_all(d, pat):
    t = ''
    for f in sorted(glob.glob(f'{d}/Source/{pat}')): t += open(f, encoding='utf-8').read() + '\n'
    return t

def strip_comments(t): return re.sub(r'//[^\n]*', '', t)

def split_args(s):
    args, depth, cur, q = [], 0, '', False
    i = 0
    while i < len(s):
        c = s[i]
        if q:
            cur += c
            if c == '\\': cur += s[i+1]; i += 1
            elif c == '"': q = False
        elif c == '"': q = True; cur += c
        elif c in '([{': depth += 1; cur += c
        elif c in ')]}': depth -= 1; cur += c
        elif c == ',' and depth == 0: args.append(cur.strip()); cur = ''
        else: cur += c
        i += 1
    if cur.strip(): args.append(cur.strip())
    return args

def num(x):
    try: return float(x.replace('f', ''))
    except Exception: return None

def fmt(v):
    return str(int(v)) if abs(v - round(v)) < 1e-6 else ('%g' % round(v, 3))

def parse_params(d):
    t = strip_comments(read_all(d, '*Params.h'))
    arrays = {}
    for m in re.finditer(r'(?:const\s+char\*\s+const|const\s+char\*)\s+(\w+)\s*\[[^\]]*\]\s*=\s*\{([^}]*)\}', t):
        arrays[m.group(1)] = re.findall(r'"((?:[^"\\]|\\.)*)"', m.group(2))
    em = re.search(r'enum\s+ParamIndex\s*\{(.*?)\}', t, re.S)
    enum = [x.split('=')[0].strip() for x in em.group(1).split(',')] if em else []
    enum = [x for x in enum if x and not x.startswith('kNum')]
    rows = []
    kp = re.search(r'kParams\s*\[[^\]]*\]\s*=\s*\{(.*)\};', t, re.S)
    body = kp.group(1) if kp else ''
    for m in re.finditer(r'sk::(cont|choice|toggle)\s*\(', body):
        j = m.end(); depth = 1; k = j
        while depth:
            if body[k] == '(': depth += 1
            elif body[k] == ')': depth -= 1
            k += 1
        a = split_args(body[j:k-1])
        kind = m.group(1)
        name = cstr(a[1])
        if kind == 'cont':
            lo, hi, unit = num(a[2]), num(a[3]), cstr(a[7]) if len(a) > 7 else ''
            rng = f'{fmt(lo)}–{fmt(hi)} {unit}'.strip() if lo is not None and hi is not None else 'see the window'
        elif kind == 'choice':
            opts = arrays.get(a[2], [])
            rng = ' / '.join(opts) if opts else 'choice'
        else: rng = 'on / off'
        rows.append([name, rng])
    # help text by enum token
    hm = re.search(r'help\s*\(\s*int\s+\w+\s*\)(.*)', t, re.S)
    helps = {}
    if hm:
        for m in re.finditer(r'case\s+(\w+)\s*:\s*return\s*((?:"(?:[^"\\]|\\.)*"\s*)+);', hm.group(1)):
            helps[m.group(1)] = cstr(m.group(2))
    out = []
    for i, r in enumerate(rows):
        h = helps.get(enum[i], '') if i < len(enum) else ''
        s = re.split(r'(?<=[.!?])\s+', h)
        h = ' '.join(s[:3]) if h else ''
        out.append([r[0], r[1], h, enum[i] if i < len(enum) else ''])
    # only what the window shows: a parameter the editor never mentions is a hidden or retired one
    ed = read_all(d, '*Editor.cpp') + read_all(d, '*Editor.h')
    if ed.strip():
        shown = [r for r in out if r[3] and re.search(r'\b%s\b' % re.escape(r[3]), ed)]
        if shown: out = shown
    return [r[:3] for r in out]

def parse_presets(d):
    t = strip_comments(read_all(d, '*Params.h'))
    pm = re.search(r'(?:presets|makePresets)\s*\(\s*\)(.*?)return\s+p[s]?\s*;', t, re.S)
    if not pm: return []
    names = re.findall(r'^\s*(?:\{\s*|\w*[pP]reset\s*\(\s*)"((?:[^"\\]|\\.)*)"\s*,', pm.group(1), re.M)
    names += re.findall(r'^\s*(?:add|mk)\s*\(\s*"((?:[^"\\]|\\.)*)"', pm.group(1), re.M)   # (some plugins build their presets with add ("name", ...))
    return names

def parse_about(d):
    t = read_all(d, '*Editor.cpp')
    m = re.search(r'kAbout\s*=\s*((?:\s*"(?:[^"\\]|\\.)*")+)\s*;', t)
    if m: return cstr(m.group(1))
    m = re.search(r'Editor\s*\(\s*\w+&\s*\w+\s*\)\s*:\s*Editor\s*\(\s*\w+\s*,\s*\{(.*?)\}\s*\)', t, re.S)
    if m:
        lits = re.findall(r'(?:"(?:[^"\\]|\\.)*"\s*)+', m.group(1))
        lits = sorted(lits, key=len)
        if lits: return cstr(lits[-1])
    return ''

def description(name):
    t = open(f'{root}/Common/descriptions.cmake', encoding='utf-8').read()
    m = re.search(r'SUMMONER_DESC_%s\s+"([^"]*)"' % name, t)
    return m.group(1) if m else ''

NEWS = {  # what changed since the manual was written, in the player's words (from VERSIONS.md)
 'Anvil': ['A **GAME page** (the third page): **Intensity** (0 to 100) with a **Weapon** (Custom, Pistol, Rifle, Shotgun, Sword, Explosion) pushes every band\'s Attack, Sustain, Drive and Level along a map you can drag. **Busy Mix** shortens the low bands\' tails when hits come fast. Both at 0 is the old sound.'],
 'Fray': ['A **GAME page**: **Health** (100 clean to 0 broken, one value for a game) adds drive, tremolo and a level drop; **Hit Reaction** starts a burst of drive when a sudden loud sound arrives, or on FIRE. Both off is the old sound.'],
 'Vault': ['A **GAME page**: **Scene A / B**. The main dials are room A, the B dials are room B, and **Morph** walks from one to the other over the Travel Time (a game drives one value). **Door Muffle** darkens the tail while the morph is part-way.'],
 'Temper': ['A **GAME page**: **Material** (Wood, Metal, Stone, Flesh, Glass, Cloth) shapes each stream with a bank of resonances, and **Intensity** brings the streams in one after another. Off is the old sound.'],
 'Prism': ['A **GAME page**: two place tables with **Between** moving the echoes from one to the other, **Room Size**, and a **Magic Trail** of ringing notes circling the listener. The duck can listen to a band of the input. All off is the old sound.'],
 'Vane': ['A **GAME page**: **Occlusion** (a wall over part of the room: the speakers behind it go duller and quieter, with a Leak) and a **Fly-by** (the sound passes you on a straight path, with Doppler). Fly-by is also an Export Kind. HEADPHONES (PREVIEW) folds the room to a stereo pair.'],
 'Chantry': ['A **GAME page** with a **Crowd** engine: 1 to 16 voices made from the wet sound (Whispers, Chant, Horde, Swarm) placed round the room, and one **Menace** value that widens, darkens and roughens them. Crowd 0 is the old sound.'],
 'Nimbus': ['**Tempo sync** for the Looping Delay and the cloud size, **Freeze On** (Now, Beat or Bar), a surround fold, and a GAME page with **Stability**, **Charge** and **Discharge**.'],
 'Reckoner': ['A **MULTIBAND** page: 1, 3 or 4 compressor bands, each with its own Threshold, Ratio, Attack, Release and Gain, and a Solo. 1 Band is the old compressor.'],
 'Aether': ['Keep Formants works: its id clashed with the kit\'s Lock Randomness, so clicking it used to freeze pitch and formant.'],
 'Behemoth': ['The front of the window now follows a dual-band subharmonic design: **Sub** and **Deep** (the two subharmonics), **Drive** and a new **Low-pass** that only touches the added notes.', 'A **Band** choice (Low, Mid, High) sets the range it follows: half, once or twice the Range. Gate, Range, Weight, Octave Up, Grit and Slam are in the gear.', 'Five new presets (Smooth Bass Reinforcement, Kick Support, Growling Bass, Voice of the Deep, Clean Sub Only).'],
 'Changeling': ['Ten more presets for creatures and vocals: Growl Variations, Monster Roars, Creature Snarls, Hiss and Screech, Zombie Moans, Pain Grunts, Efforts and Breaths, Crowd Shouts, Laugh and Giggle, Vocal Chops.'],
 'Conflux': ['**ZOOM IN / ZOOM OUT** on the ritual ring: the ring fills the page at full size.'],
 'Coven': ['**FIX ALL**, beside undo, applies every layer\'s fixes in every open Coven instance in the project at once (instances in the same plugin host process).'],
 'Exorcist': ['A **CLEAR** button under the voice list forgets what it has heard (counts, take picture, verdict) and a dropped take with its render.'],
 'Farcall': ['A glowing orange "bloom" now sits behind the bell: it shrinks and dims as the Distance grows and darkens behind a wall.'],
 'Grindstone': ['Drag left and right across the middle of the wheel to scrub the Position (Shift for fine); the ring still turns the flame.'],
 'Hollow': ['Presets glide between rooms much faster.', 'Wood, Plaster and Water absorb more, mostly in the highs, so they no longer ring like metal.', 'Ten more rooms: Blacksmith Forge, Inn Common Room, Wizard\'s Study, Great Hall Feast, Wine Cellar, Armoury, Prison Corridor, Sunken Temple, Watchtower Top, Hay Barn.'],
 'Revenant': ['The bottom row no longer overlaps the drag chip; **Mode** and **Swell Only** are buttons in the gear.'],
 'Sieve': ['The Heat bar under the big button has its left border.'],
 'Vessel': ['**Storm** now adds as well as removes: a rising tide everywhere and a pour into whatever stands out.'],
 'Temper': [],
 'BellOfSilence': [],
}

NEWS_MORE = {  # the 2026-12-09 and 12-10 rounds
 'Anvil': ["Each band has its own **S** and **M** keys and a saturator picker, with two new saturators: **Clip** and **Fuzz**. The Drives are vertical faders, and there are 14 new presets. Level controls glide, so automating them makes no zipper noise."],
 'Chantry': ["Stronger: the Mix, the depth of the lines and the Crowd are all more pronounced. The EXTRAS page gets Freeze Mode, Freeze In / Out, Duck Release and the Ceiling. A line that comes back on starts silent instead of replaying old sound."],
 'Nimbus': ["Changing **Quality** keeps what is recorded. Five more Quality modes (Stereo 2 s, 4 s and 8 s, and two crushed ones), 14 new presets, and Freeze is off in every preset."],
 'Prism': ["A place table's angles now sound as drawn, and the **Magic Trail** goes into the delay lines. Echoes no longer go dull when Time falls between samples, and a line you switch off fades out and rings out."],
 'Reckoner': ["**AUTO LEVELS** on the Gale page listens for up to 15 seconds and sets **Calm At** and **Gale At**. Multiband has a 1 / 3 / 4 band switch and a SOLO key for each band, and 12 new game presets."],
 'Vane': ["GAME page: **LOOP** makes the fly-by run again and again. The FLY-BY key is gone (FIRE and AUTO turn it on). The window is a little taller so the footer clears the knobs."],
 'Temper': ["Every stream now starts centred in front. **Material** is about twice as strong and level-matched, so the material presets stay within about 3 dB of their old loudness."],
 'Fray': ["SPLIT and MORE are small knobs in the DAMAGE panel, and there are 14 new presets."],
 'Vault': ["The four shimmer voices are faders on MAIN, and a voice at 0 is silent. The shimmer is also heard directly. A new **Algorithm** switch: Hall, Plate or Chamber."],
 'Warden': ["An **AUTO** key for the gate and another for the de-esser: play the sound, click, and it sets the threshold from what it hears."],
 'Lich': ["**BEAST**: up to four of your own animal recordings play under the voice, following its loudness, pitch and shape. **RENDER**: record a phrase and get four takes to drag out. **Mouth** makes the creature's first two resonances follow your vowels."],
 'Liturgy': ["Servo and Vox-caster are removed, and a limiter keeps the glitches in check."],
 'Vessel': ["The tank's EQ bands now stay accurate up to 20 kHz. Sizzle and Clip run oversampled, so they alias far less. The analysis listens to both channels, so sound that is only in the sides moves the water."],
 'Siegecraft': ["128 voices instead of 80. When every voice is busy the quietest one fades out, instead of the oldest being cut off. Your sounds are read with a better filter, so re-pitched sounds are cleaner."],
 'Upmix71': ["On a 5.1 or quad track, and in the headphone preview, the fold down now happens before the limiter, so the sum can no longer clip past the ceiling."],
 'Ouroboros': ["No more clicks at Play, Stop or when a new loop is built."],
 'Grindstone': ["A grain no longer starts so close to the end of the sound that it reads off the edge."],
 'Beastiary': ["No more clicks going into or out of Brood."],
 'Mimic': ["64 bells instead of 24, so a rare reveal no longer cuts its first fanfare note."],
 'Gnomicide': ["48 voices instead of 24. No preset cuts a syllable now."],
 'Bonecrawl': ["The swing, hurt, whirl and potion noise bursts fade out instead of stopping dead."],
}
for _k, _v in NEWS_MORE.items(): NEWS[_k] = NEWS.get(_k, []) + _v

NEWS_1214 = {  # the 2026-12-10 to 12-14 rounds: new windows, the 3D look, audit fixes, richer presets
 'Prism': ["A new window, the same sound: a glass screen with the delay lines as points you drag (time across, pitch up and down), the path through them, the echoes as hills along the floor and a live cursor, with cards for the groove, the duck and freeze and the place tables. The window is drawn on rendered 3D plates in both skins. The Distance track link is gone: each Prism keeps its own Distance."],
 'Anvil': ["A new window, the same sound: the three crossovers and the gain over time on a glass screen, the four bands as cards, and Mix and Output as long faders on every page. It sits on rendered 3D plates in both skins. Mix and Delta no longer comb at the crossovers, and switching a saturator makes no click. The Distance track link is gone."],
 'Chantry': ["A new window, the same sound: the Density axis and the lines on a glass screen, with cards for the lines, the region, the notes and the wet sound, on rendered 3D plates in both skins. Surround rings no longer lean to one side on 5.1 and 7.1. The Distance track link is gone."],
 'Nimbus': ["A new window, the same sound, on rendered 3D plates in both skins: the buffer and its grains on a glass screen, with cards for the cloud, the mode, the buffer and the reverb. New after Clouds: a **Clouds Texture** key, **Delay Glide** (the Looping Delay bends in pitch as its time moves), a grain-count level that keeps bursts from hitting the limiter, a feedback high-pass and a freeze bloom. The Distance track link is gone."],
 'Reckoner': ["A new window, the same sound: the spectrum and the chosen node on a glass screen, cards for the compressor, Learn and the filters, and a COMP page for the bands, on rendered 3D plates in both skins. The Fix Timeline survives Lock Randomness."],
 'Temper': ["A new window, the same sound: the streams graph on a glass screen, with cards for the split and the streams, on rendered 3D plates in both skins. The Distance track link is gone."],
 'Vane': ["A new window, the same sound: the room on a tall glass screen (drag a dot for its cutoff, drag the room for the Orbit), cards for the room and every speaker, and an EXPORT page, on rendered 3D plates in both skins. No clicks when the fly-by jumps. The Distance track link is gone."],
 'Aether': ["The window draws carved stone behind the dials, fading out toward the middle, with embers that rise when the sound is loud. Always at its calm level; the sound is unchanged."],
 'Beastiary': ["Obsidian cards that wake when the sound is loud, with embers. One ON / OFF switch in the gear turns the card effects off (on by default). The sound is unchanged."],
 'Warband': ["A **MIX tab**: Level, Low and High for each of the four voice layers, with a solo (S) and mute (M) key, and **Duck**, which pushes the army down while your own sound plays. **Clean Voices** (on by default) removes the hollow comb that made hits grainy, and **Clean Echo** makes the hillside echo a clear copy. DRY and ARMY are sliders in the footer, there is an output meter, and switching presets no longer clicks. The window follows the wide Hand's frame. Warband can be moved by Puppeteer."],
 'Puppeteer': ["Every plugin now answers the link, the instruments and Warband included. The picker scrolls through all of them, a bound tile unbinds when clicked, a plugin takes 24 threads and says so when it is full, and adding a thread tells your DAW the project changed."],
 'Siegecraft': ["Distance Haze darkens more than it quietens. The map rings go to 300 m, and your Army Roar and Murmur sounds can be 8 s long and play longer pieces. Each bank of your sounds says which regiments use it, with a play mark to hear one sound on its own."],
 'Orbit': ["The Speakers decode is even on 5.1 and 7.1 (a source going round no longer swells at the speakers), Yaw, Pitch and Roll no longer zipper, Size keeps the level, and the limiter works only in Decode on four or more channels."],
 'Lich': ["Slam works on every output in 5.1 and 7.1. The creature amount and tricks fade instead of clicking. A module's power button now also turns off what Tier and Size add to it. Renders wait for the tail to die away."],
 'Loot': ["Your own Chime, Sparkle and Shine are used in the dragged render, and RESET ALL LAYERS clears all three layers."],
 'GoblinGate': ["ARM INPUT works on a noisy track and survives a host save in the middle of a take, and loops are written as seamless files."],
 'SirLongbody': ["Noise, breath and Smear keep their level when stretched, Level and Ceiling no longer re-render the stretch, and Link no longer stops playback."],
 'Horizon': ["A take sounds the same at every sample rate, the level eases back after the horizon instead of dropping, and the last echo no longer clicks. Takes render with Summoner Link's values."],
 'Congregation': ["Loading a voice no longer stalls the audio, timings match across sample rates, Level and Dry glide, and a 15 Hz tone passes untouched."],
}
for _k, _v in NEWS_1214.items(): NEWS[_k] = NEWS.get(_k, []) + _v
RICHER = ['Wayfarer','Masquerade','Lich','Delve','Slumber','Biome','Starchaser','Chantry','Reckoner','Exorcist','Herald','Prism','Beastiary','Revenant','Siegecraft','Nimbus','Cataclysm','Reaver','Farcall','Atlas','Conflux','Harbinger','Puppeteer','Orbit','GoblinGate','SirLongbody','Vane','Temper','Anvil','Apothecary','Warband','Hollow','Pan71']
for _k in RICHER: NEWS[_k] = NEWS.get(_k, []) + ['More presets, and the older presets now set more of the controls, so each one shows off a different part of the plugin.']

def build(name, new, skip_table=False):
    d = find_dir(name)
    ver = open(f'{d}/VERSION').read().strip()
    show = SHOW.get(name, name)
    rows = parse_params(d); presets = parse_presets(d)
    path = f'{root}/website/plugins/{name}.json'
    exists = os.path.exists(path)
    paid = name in PAID
    last = ['Key', 'one-time, works offline'] if paid else ['Free', 'no key needed']
    if exists and not new:
        j = json.load(open(path, encoding='utf-8'))
        stats = j['stats']
        for s in stats:
            if 'preset' in s[1] and presets: s[0] = str(len(presets)); s[1] = 'presets, Init included' if 'Init' in s[1] else 'presets'
            if 'version' in s[1]: s[0] = ver
        stats[3] = last
        secs = j['sections']
        secs[:] = [x for x in secs if not x['title'].startswith('New in')]
        if NEWS.get(name): secs.append({'title': f'New in {ver}', 'bullets': NEWS[name]})
        # the controls table, refreshed (only when the parameter table could be read)
        tab = {'cols': ['Control', 'Range', 'What it does'], 'rows': rows}
        if rows and not skip_table:
            for s in secs:
                if 'table' in s and s['title'] == 'The controls':
                    s['table'] = tab; break
        secs[:] = [s for s in secs if not s['title'].startswith('Presets and version') and s['title'] != 'Your licence key']
        if presets: secs.append({'title': f'Presets and version {ver}', 'paras': [f'**{len(presets)} presets** ship with {show} {ver}.'], 'bullets': presets[:40]})
        if paid: secs.append({'title': 'Your licence key', 'paras': [f'{show} is a paid plugin. Until you enter a licence key it works fully, but the sound goes silent for 5 seconds in every 50. Paste your key (it starts with **AS-**) with the button in the window; it is checked on your computer, so no internet is needed, and it is kept in one shared file, so a key for a bundle unlocks every plugin in it. Version {ver}.']})
        else: secs.append({'title': 'Your licence key', 'paras': [f'{show} is free: no key is needed. Version {ver}.']})
        json.dump(j, open(path, 'w', encoding='utf-8'), indent=1, ensure_ascii=False)
        return f'refreshed {name} {ver}: {len(rows)} controls, {len(presets)} presets'
    about = parse_about(d)
    paras = [p for p in about.split('\n\n') if p.strip()] or [description(name)]
    j = {
      'name': show, 'tagline': description(name).split(':')[0] if ':' in description(name)[:60] else description(name),
      'stats': [[str(len(presets)), 'presets'], [str(len(rows)), 'controls'], [ver, 'current version'], last],
      'caption': f'{show} {ver}',
      'cover': {'motif': MOTIF.get(name, 'wave'), 'seed': (sum(map(ord, name)) % 40) + 1},
      'sections': [
        {'title': 'What it is', 'paras': paras},
        {'title': 'Getting started', 'steps': [
          f'Copy **{show.replace(" ", "")}.vst3** into C:\\Program Files\\Common Files\\VST3.',
          'Rescan plugins in your DAW.',
          'Put it on a track that has sound playing: it is an effect and needs audio.',
          f'Open the preset menu and try **{presets[1] if len(presets) > 1 else "a preset"}**, then move the dials.',
          'The gear opens the rest of the settings, and **?** shows this plugin\'s help.']},
        {'title': 'The controls', 'table': {'cols': ['Control', 'Range', 'What it does'], 'rows': rows}},
        {'title': 'Presets', 'paras': [f'**{len(presets)} presets** ship with {show} {ver}.'], 'bullets': presets[:40]},
        {'title': 'Good to know', 'bullets': (['Until you enter a licence key it works fully, but the sound goes silent for 5 seconds in every 50. Paste your key (it starts with AS-) with the button in the window; it is checked on your computer, no internet needed.'] if paid else ['It is free: no key needed.']) +
           ['It is a plain VST3: no installer, no account. Your DAW may need a rescan after you copy it.'],
         'note': f'Version {ver}.'}],
      'readme': {'intro': description(name), 'install': ['Copy the .vst3 into C:\\Program Files\\Common Files\\VST3 (Windows).', 'Rescan plugins in your DAW.'],
                 'quickstart': ['Put it on a track with sound.', f'Try the preset {presets[1] if len(presets) > 1 else ""}.', 'Open the gear for more settings.'],
                 'notes': ['Licence key: paste it with the button in the window (starts with AS-); it works offline.' if paid else 'Free: no key.', f'Version {ver}.']}}
    json.dump(j, open(path, 'w', encoding='utf-8'), indent=1, ensure_ascii=False)
    return f'wrote {name} {ver}: {len(rows)} controls, {len(presets)} presets, {len(about)} chars of about'

if __name__ == '__main__':
    names = [a for a in sys.argv[1:] if not a.startswith('--')]
    for n in names: print(build(n, '--new' in sys.argv, '--keep-table' in sys.argv))
