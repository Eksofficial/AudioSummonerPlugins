#!/usr/bin/env python3
"""Writes Vessel's factory presets (the table in Source/VesselParams.h) from the recipes below, then (with --cal FILE) sets each Output
from `t_audit calib` output. Names and categories are kept (the loudness targets in tests/vsl_audit.h and the manual go by name); the values
are new: each preset is one job, three to eight controls, Amount always stated (0 when Remove / Add or the dynamics do the work).
  python3 plugins/alternative/Vessel/tests/remake_presets.py            # Output 0 everywhere
  python3 plugins/alternative/Vessel/tests/remake_presets.py --cal cal.txt   # Output from the calibration (CAL<TAB>name<TAB>dB lines)
"""
import re, sys
PARAMS = dict(Amount='pAmount', Focus='pFocus', Threshold='pThreshold', Range='pRange', Bands='pBands', Lift='pLift', Liquid='pLiquid', Speed='pSpeed',
              Cross1='pCross1', Cross2='pCross2', Wall3='pWall3', Walls='pWalls', WallHeight='pWallHeight', WallLeak='pWallLeak', Loudness='pLoudness',
              Squash='pSquash', DynThr='pDynThresh', Splash='pSplash', Pool='pPool', Hush='pHush', Low='pLow', Mid='pMid', High='pHigh', Heat='pHeat',
              Style='pHeatStyle', Sizzle='pSizzle', Storm='pStorm', Mix='pMix', Output='pOutput', Ceiling='pCeiling', Take='pTake')
# Liquid: 0 Font (clean), 1 Chrism (smooth), 2 Mead (thick, slow), 3 Quicksilver (fast, hard), 4 Elixir (light), 5 Ichor (narrow spikes), 6 Pitch (barely moves)
R = {
 # ---- Mix Bus
 'Mix Bus: Glue':            dict(Amount=-5, Focus=35, Squash=26, DynThr=-19, Liquid=2, Speed=18),
 'Mix Bus: Open':            dict(Amount=0, Take=35, Focus=20, Cross2=7500, High=2, Sizzle=18, Liquid=4, Speed=45),
 'Mix Bus: Warm':            dict(Amount=0, Take=-10, Heat=28, Style=2, Low=2, High=-2.5, Liquid=1, Speed=25),
 'Mix Bus: Tight':           dict(Amount=-10, Squash=33, DynThr=-23, Pool=-40, Cross1=140, Low=-3, Liquid=3),
 'Mix Bus: Even Out':        dict(Amount=0, Take=-48, Focus=5, Threshold=1.0, Range=11, Speed=10, Lift=1, Liquid=1),
 'Mix Bus: Punchy Glue':     dict(Amount=0, Squash=42, DynThr=-21, Splash=85, Low=1.5, Liquid=3, Speed=60),
 'Mix Bus: Smooth Top':      dict(Amount=-28, Focus=45, Cross2=4500, High=-5, Squash=10, DynThr=-16, Liquid=1),
 'Mix Bus: Wide Open':       dict(Amount=0, Take=28, Focus=15, Lift=1, Cross1=200, Cross2=4200, Mid=-1.5, High=3, Sizzle=28, Liquid=4, Speed=55),
 'Mix Bus: Vintage Console': dict(Amount=-12, Heat=38, Style=1, Squash=18, DynThr=-19, Low=1, High=-1, Liquid=2),
 'Mix Bus: Loud Pop':        dict(Amount=5, Loudness=42, Squash=36, DynThr=-22, Splash=40, Pool=-15, High=2, Sizzle=14, Liquid=3),
 'Mix Bus: Rock Glue':       dict(Amount=-8, Squash=48, DynThr=-25, Mid=2.5, Heat=22, Style=2, Liquid=5, Speed=65),
 'Mix Bus: Dance Pump':      dict(Amount=0, Squash=62, DynThr=-27, Splash=55, Pool=-50, Cross1=90, Low=3.5, Liquid=3, Speed=85),
 # ---- Drums
 'Drums: Punch':             dict(Amount=0, Splash=85, Pool=-25, Squash=15, DynThr=-15, Cross1=170, Low=2, Liquid=3),
 'Drums: Snap':              dict(Amount=5, Splash=95, Pool=-55, Cross1=450, Cross2=4000, Low=-3, High=4, Liquid=5),
 'Drums: Room':              dict(Amount=0, Splash=-35, Pool=95, Squash=42, DynThr=-27, Liquid=2, Speed=30),
 'Drums: Tame':              dict(Amount=0, Take=-55, Focus=65, Threshold=2, Range=14, Cross2=5500, High=-3, Splash=-30, Liquid=0),
 'Drums: Tight Kit':         dict(Amount=0, Splash=25, Pool=-90, Hush=50, Liquid=3, Speed=70),
 'Drums: Fat Kit':           dict(Amount=-10, Squash=52, DynThr=-27, Pool=35, Low=4.5, Mid=-2, Heat=30, Style=1, Liquid=2, Speed=20),
 'Drums: Parallel Smash':    dict(Amount=0, Squash=95, DynThr=-38, Loudness=45, Low=3, High=4, Mix=45, Liquid=3),
 'Drums: Kick Weight':       dict(Amount=0, Cross1=100, Cross2=1500, Low=6, Mid=-2.5, Splash=35, Liquid=0),
 'Drums: Sustain':           dict(Amount=0, Splash=-45, Pool=90, Cross1=220, Low=2.5, High=3, Heat=15, Liquid=1),
 'Drums: Gated Room':        dict(Amount=0, Splash=45, Pool=95, Hush=75, Squash=38, DynThr=-29, Liquid=3),
 'Drums: Crisp Hats':        dict(Amount=20, Focus=60, Cross1=1000, Cross2=6500, Low=-8, High=5, Sizzle=45, Splash=55, Liquid=4),
 'Drums: Vintage Kit':       dict(Amount=-20, Heat=48, Style=2, Cross2=4800, High=-4, Low=3, Squash=26, DynThr=-21, Liquid=2),
 'Drums: Snare Crack':       dict(Amount=12, Cross1=650, Cross2=4500, Mid=3, High=2.5, Splash=100, Pool=-65, Liquid=5),
 'Drums: Big Toms':          dict(Amount=0, Cross1=140, Cross2=1100, Low=4.5, Mid=-3, Pool=55, Squash=28, DynThr=-23, Liquid=2),
 'Drums: Lo-fi Loop':        dict(Amount=-15, Cross1=280, Cross2=2200, Low=2.5, High=-10, Heat=50, Style=1, Squash=42, DynThr=-25, Liquid=6),
 # ---- Bass
 'Bass: Tight Low End':      dict(Amount=0, Take=-30, Focus=75, Squash=38, DynThr=-23, Pool=-70, Cross1=130, Low=2, Liquid=3),
 'Bass: Sub Control':        dict(Amount=0, Cross1=85, Cross2=1000, Low=7, Squash=75, DynThr=-23, Liquid=1),
 'Bass: Growl':              dict(Amount=-15, Cross1=110, Cross2=1400, Mid=3.5, Squash=32, Heat=55, Style=2, Sizzle=22, Liquid=5),
 'Bass: Round':              dict(Amount=0, Take=-35, Cross2=1000, High=-7, Low=2, Heat=16, Liquid=1),
 'Bass: Clear':              dict(Amount=0, Take=22, Focus=80, Cross1=130, Cross2=1000, Mid=4, Low=-2, Sizzle=10, Liquid=4),
 'Bass: Even Notes':         dict(Amount=0, Cross1=140, Cross2=1000, Low=4, Mid=3, Squash=58, DynThr=-25, Liquid=2, Speed=18),
 'Bass: Synth Weight':       dict(Amount=0, Cross1=65, Cross2=1000, Low=4.5, High=-4, Squash=52, DynThr=-27, Liquid=3),
 'Bass: Finger Pop':         dict(Amount=18, Cross1=190, Cross2=1700, Mid=4, High=2, Splash=50, Sizzle=18, Liquid=5),
 'Bass: Dirty Grit':         dict(Amount=0, Cross1=135, Heat=70, Style=1, Mid=2, Squash=32, Liquid=5),
 # ---- Vocals
 'Vocals: Presence':         dict(Amount=0, Take=30, Focus=75, Cross1=300, Cross2=2800, Mid=-1.5, High=4, Sizzle=14, Squash=18, Liquid=1),
 'Vocals: De-mud':           dict(Amount=0, Take=-50, Focus=40, Threshold=2, Cross1=400, Low=-5, Liquid=1),
 'Vocals: Smooth':           dict(Amount=0, Take=-60, Focus=85, Range=10, Speed=65, Squash=22, DynThr=-23, Cross2=3500, High=-2.5, Liquid=1),
 'Vocals: Intimate':         dict(Amount=-18, Squash=28, DynThr=-27, Low=3, High=-4, Hush=38, Heat=16, Style=2, Liquid=6),
 'Vocals: Loud Voice':       dict(Amount=-20, Focus=70, Loudness=52, Squash=33, DynThr=-21, Hush=22, Heat=10, Sizzle=16, Liquid=1),
 'Vocals: Air':              dict(Amount=0, Cross2=6500, High=5, Sizzle=50, Liquid=4),
 'Vocals: Level It':         dict(Amount=0, Squash=62, DynThr=-23, Loudness=22, Liquid=1),
 'Vocals: Broadcast':        dict(Amount=-12, Squash=52, DynThr=-25, Cross1=190, Cross2=3300, Low=4, Mid=-1, High=4, Hush=28, Heat=22, Style=1, Liquid=3),
 'Vocals: Rap Forward':      dict(Amount=8, Focus=70, Squash=52, DynThr=-23, Cross1=240, Low=-2, Mid=2, High=3, Sizzle=22, Liquid=5),
 'Vocals: Soft Whisper':     dict(Amount=-28, Hush=33, Squash=32, DynThr=-29, Cross2=4800, High=3, Sizzle=18, Liquid=6, Speed=18),
 'Vocals: Backing Pad':      dict(Amount=-45, Focus=28, Squash=38, DynThr=-25, Cross1=280, Mid=-3, High=-3, Pool=38, Liquid=2),
 'Vocals: Choir Blend':      dict(Amount=-30, Focus=18, Speed=14, Pool=55, Low=-2, High=2, Liquid=2),
 'Vocals: Radio Pop':        dict(Amount=30, Focus=80, Cross1=340, Cross2=3300, Low=-3, Mid=-2, Loudness=32, Squash=42, DynThr=-23, High=4, Sizzle=38, Heat=28, Liquid=4),
 'Vocals: Polish Bright':    dict(Amount=22, Focus=68, Cross1=290, Cross2=3300, Low=-2, High=3, Sizzle=32, Squash=38, DynThr=-23, Loudness=28, Liquid=4),
 'Vocals: Polish Loud':      dict(Amount=12, Focus=58, Cross1=240, Cross2=3000, High=2.5, Sizzle=22, Squash=58, DynThr=-25, Loudness=50, Heat=16, Liquid=3),
 'Vocals: Air and Body':     dict(Amount=8, Focus=40, Cross1=240, Cross2=4800, Low=2.5, High=3, Sizzle=38, Squash=28, DynThr=-23, Heat=18, Liquid=2),
 # ---- Guitars and keys
 'Guitars: Loud Solo':       dict(Amount=-18, Loudness=62, Squash=42, DynThr=-23, Heat=28, Style=2, Low=-3, High=2, Liquid=0),
 'Guitars: Pick Tamer':      dict(Amount=0, Take=-45, Focus=85, Splash=-65, Pool=18, Liquid=1),
 'Guitars: Ring Remover':    dict(Amount=-80, Focus=95, Threshold=6, Range=15, Speed=55, Walls=0, Liquid=5),
 'Guitars: Crunch':          dict(Amount=0, Heat=52, Style=1, Cross1=300, Cross2=3000, Low=-3, Mid=3, Squash=22, Liquid=3),
 'Guitars: Acoustic Sparkle':dict(Amount=0, Take=25, Focus=40, Cross2=5000, High=4, Sizzle=42, Splash=32, Liquid=4),
 'Guitars: Wall of Rhythm':  dict(Amount=-22, Heat=38, Style=1, Squash=42, DynThr=-21, Cross1=250, Low=-3, Mid=2, Liquid=1),
 'Guitars: Clean Chime':     dict(Amount=14, Focus=70, Cross1=500, Cross2=4000, High=3, Low=-3, Speed=40, Liquid=4),
 'Keys: Piano Bloom':        dict(Amount=0, Low=3, Pool=65, Squash=14, DynThr=-23, Liquid=2),
 'Keys: Sit Back':           dict(Amount=0, Take=-40, Focus=30, Cross1=500, Cross2=3500, Mid=-4, Squash=18, Liquid=6, Speed=10),
 'Keys: Living Pad':         dict(Amount=0, Take=40, Focus=30, Threshold=2, Speed=18, WallLeak=25, Liquid=1),
 'Keys: Electric Piano':     dict(Amount=-14, Heat=24, Style=2, Low=2, Pool=28, Cross2=4000, High=-2, Liquid=1),
 'Keys: Organ Glue':         dict(Amount=-38, Focus=25, Squash=33, DynThr=-21, Mid=-3, Cross1=400, Liquid=2, Speed=12),
 # ---- Master
 'Master: Gentle Lift':      dict(Amount=0, Take=18, Focus=30, Lift=1, Loudness=22, Squash=10, DynThr=-19, Heat=6, Liquid=2, Speed=25),
 'Master: Loud Safe':        dict(Amount=8, Focus=40, Lift=1, Loudness=58, Squash=28, DynThr=-18, Heat=18, Ceiling=-1, Liquid=2),
 'Master: Warm':             dict(Amount=-14, Heat=32, Style=2, Low=2.5, High=-2, Squash=14, Liquid=2),
 'Master: Transparent Glue': dict(Amount=0, Squash=14, DynThr=-18, Liquid=2, Speed=30),
 'Master: Streaming Ready':  dict(Amount=0, Take=4, Focus=35, Loudness=38, Squash=24, DynThr=-18, High=1.5, Ceiling=-1, Liquid=1),
 'Master: Wide Air':         dict(Amount=0, Take=20, Lift=1, Cross2=8000, High=3, Sizzle=28, Liquid=4, Speed=40),
 'Master: Low End Control':  dict(Amount=0, Take=-15, Focus=70, Cross1=120, Low=-3, Squash=28, DynThr=-20, Pool=-30, Liquid=1),
 # ---- Sound design
 'Sound Design: Underwater': dict(Amount=40, Focus=20, Speed=15, Cross1=150, Cross2=1200, Mid=-3, High=-12, Pool=40, Liquid=6),
 'Sound Design: Telephone':  dict(Amount=0, Cross1=400, Cross2=3200, Low=-12, High=-12, Mid=3, Squash=38, Heat=18, Style=1, Liquid=0),
 'Sound Design: Lo-fi Cup':  dict(Amount=0, Cross1=600, Cross2=2000, Low=-12, High=-12, Mid=6, Squash=38, Heat=42, Style=2, Hush=22, Liquid=6),
 'Sound Design: Huge':       dict(Amount=0, Pool=100, Squash=48, DynThr=-30, Loudness=38, Low=4, High=3, Sizzle=22, Liquid=6),
 'Sound Design: Squashed Sea':dict(Amount=-8, Squash=82, DynThr=-28, Loudness=68, Heat=14, Liquid=2),
 'Sound Design: Radio':      dict(Amount=0, Cross1=300, Cross2=4000, Low=-9, High=-8, Mid=2, Heat=22, Liquid=0),
 'Sound Design: Megaphone':  dict(Amount=0, Cross1=700, Cross2=3000, Low=-12, High=-12, Mid=8, Squash=68, DynThr=-26, Heat=58, Style=1, Liquid=3),
 'Sound Design: Gate Garden':dict(Amount=0, Hush=100, Pool=-100, Squash=20, Liquid=3),
 'Sound Design: Glass':      dict(Amount=55, Focus=50, Cross2=5000, High=7, Low=-3, Sizzle=85, Liquid=4),
 'Sound Design: Alien Shimmer':dict(Amount=48, Focus=30, Cross2=4500, High=6, Sizzle=65, Storm=38, Speed=70, Liquid=4),
 'Sound Design: Pumping Cave':dict(Amount=0, Pool=85, Squash=68, DynThr=-29, Splash=38, Low=3, High=-4, Liquid=6, Speed=15),
 'Sound Design: Broken Speaker':dict(Amount=0, Cross1=600, Cross2=2600, Low=-10, High=-9, Mid=4, Heat=82, Style=1, Storm=28, Liquid=5),
 # ---- Problem solvers
 'Problem: Harsh Fix':       dict(Amount=0, Cross1=1000, Cross2=6000, Mid=8, Squash=68, DynThr=-26, Liquid=0),
 'Problem: Muddy Fix':       dict(Amount=0, Take=-50, Focus=45, Cross1=350, Low=-2.5, Liquid=1),
 'Problem: Thin Fix':        dict(Amount=0, Take=22, Focus=30, Cross1=300, Low=6, Heat=18, Style=2, Liquid=1),
 'Problem: Boxy Fix':        dict(Amount=0, Cross1=300, Cross2=1100, Mid=9, Squash=62, DynThr=-26, Liquid=3),
 'Problem: Sibilance Fix':   dict(Amount=0, Cross1=1000, Cross2=5500, High=10, Squash=82, DynThr=-28, Liquid=3),
 'Problem: Boom Fix':        dict(Amount=0, Take=-75, Squash=16, DynThr=-16, Focus=90, Threshold=4, Cross1=200, Low=-3, Range=15, Liquid=1),
 'Problem: Noise Fix':       dict(Amount=0, Hush=100, Take=-40, Pool=-45, Splash=18, Liquid=3),
 'Problem: Dull Fix':        dict(Amount=0, Cross1=1000, Cross2=4000, Mid=3, High=6, Splash=20, Liquid=4),
 'Problem: Harsh Vocal Sibilance':dict(Amount=-80, Squash=28, DynThr=-20, Focus=100, Cross1=1000, Cross2=8000, High=-3, Threshold=2, Range=12, Speed=85, Liquid=5),
 'Problem: Flat Mix':        dict(Amount=32, Focus=30, Lift=1, Splash=48, Pool=-18, High=2, Low=1.5, Liquid=3),
 'Problem: Honky Fix':       dict(Amount=-55, Focus=75, Cross1=450, Cross2=1800, Mid=-3, Threshold=2, Liquid=5),
 # ---- The liquids
 'Font: Clean Water':        dict(Amount=0, Take=-35, Focus=95, Splash=55, Pool=-35, Liquid=0),
 'Chrism: Silk':             dict(Amount=0, Take=-40, Focus=20, Speed=18, Squash=14, Heat=16, High=-2, Liquid=1),
 'Mead: Mead Bus':           dict(Amount=-25, Focus=10, Loudness=18, Squash=28, DynThr=-20, Pool=18, Liquid=2, Speed=8),
 'Quicksilver: Slam':        dict(Amount=0, Loudness=68, Squash=68, DynThr=-25, Splash=100, Heat=35, Style=1, Liquid=3),
 'Elixir: Air':              dict(Amount=32, Focus=60, Splash=38, Sizzle=42, High=2, Liquid=4, Speed=60),
 'Ichor: Spike Hunter':      dict(Amount=0, Take=-90, Squash=32, DynThr=-21, Focus=100, Threshold=2, Range=18, Speed=100, Liquid=5),
 'Pitch: The Pitch':         dict(Amount=0, Take=-55, Focus=62, Squash=52, DynThr=-21, Heat=8, Liquid=6, Speed=10),
 # ---- Storm
 'Storm: Drizzle':           dict(Amount=-12, Storm=22, Liquid=3),
 'Storm: Front':             dict(Amount=18, Storm=50, Liquid=0, Loudness=22, Squash=22),
 'Storm: Rolling':           dict(Amount=-18, Storm=42, Liquid=2, Speed=15),
 'Storm: Whiplash':          dict(Amount=0, Storm=68, Liquid=3, Splash=30),
 'Storm: Overflow':          dict(Amount=0, Storm=100, Liquid=3, Heat=20),
 # ---- Remove / Add
 'Remove: Take Away':        dict(Amount=0, Take=-55, Focus=70, Liquid=1),
 'Remove: Deep Clean':       dict(Amount=0, Take=-100, Focus=85, Hush=38, Squash=22, Liquid=5),
 'Add: Give Life':           dict(Amount=0, Take=50, Focus=55, Liquid=4, Speed=40),
 'Add: Body':                dict(Amount=0, Take=28, Focus=15, Cross1=350, Low=5, Heat=14, Liquid=2, Speed=15),
 'Add: Maximum':             dict(Amount=0, Take=100, Focus=60, Liquid=3),
 # ---- Strings, synth, podcast, lo-fi, cinematic
 'Strings: Smooth Section':  dict(Amount=0, Take=-50, Focus=30, Cross2=4000, High=-3, Speed=15, Liquid=1),
 'Strings: Attack Bite':     dict(Amount=10, Splash=65, Cross1=800, Mid=3, Sizzle=18, Liquid=5),
 'Strings: Wide Pad':        dict(Amount=0, Take=20, Focus=15, Pool=75, Cross2=6000, High=2, Speed=15, Liquid=2),
 'Synth: Tame Lead':         dict(Amount=0, Take=-55, Squash=16, DynThr=-16, Focus=80, Cross1=700, Cross2=5000, High=-3, Threshold=2, Liquid=1),
 'Synth: Pluck Snap':        dict(Amount=0, Splash=95, Pool=-75, Cross2=6000, High=3, Sizzle=18, Liquid=3),
 'Synth: Fat Pad':           dict(Amount=14, Focus=20, Pool=55, Low=3, Heat=18, Style=2, Speed=25, Liquid=2),
 'Synth: Saw Tamer':         dict(Amount=0, Take=-58, Squash=16, DynThr=-16, Low=-2, Heat=14, Focus=60, Threshold=3, Range=14, Cross1=600, Cross2=4500, High=-2, Liquid=5),
 'Podcast: Warm Voice':      dict(Amount=-28, Squash=52, DynThr=-26, Cross1=200, Low=3, Mid=-1, Hush=32, Heat=18, Style=2, Liquid=2),
 'Podcast: Clear Talk':      dict(Amount=8, Focus=65, Squash=48, DynThr=-24, Cross1=300, Low=-4, High=3, Hush=38, Liquid=4),
 'Podcast: Fix Bad Room':    dict(Amount=0, Take=-65, Focus=70, Threshold=2, Cross1=350, Low=-4, Pool=-75, Hush=68, Squash=38, DynThr=-26, Liquid=1),
 'Podcast: Voice Over':      dict(Amount=-18, Squash=66, DynThr=-27, Loudness=28, Low=2, High=2, Hush=28, Liquid=3),
 'Lo-fi: Dusty Tape':        dict(Amount=-8, Cross2=4000, High=-7, Low=2, Heat=56, Style=2, Squash=22, Liquid=6, Speed=10),
 'Lo-fi: Crushed Radio':     dict(Amount=0, Cross1=500, Cross2=3000, Low=-8, High=-6, Mid=3, Heat=66, Style=1, Squash=56, DynThr=-26, Liquid=3),
 'Lo-fi: Vinyl Warmth':      dict(Amount=-18, Heat=32, Style=0, Low=3, High=-5, Pool=28, Speed=15, Liquid=2),
 'Cinematic: Big Trailer':   dict(Amount=22, Pool=58, Loudness=58, Squash=72, DynThr=-24, Low=5, Heat=28, Style=1, Storm=18, Liquid=0),
 'Cinematic: Tension Bed':   dict(Amount=0, Take=-38, Focus=25, Pool=58, High=-4, Low=2, Storm=24, Speed=10, Liquid=2),
 'Cinematic: Impact Tail':   dict(Amount=0, Splash=95, Pool=95, Low=3, Heat=18, Sizzle=18, Liquid=3),
 'Cinematic: Dialogue Lift': dict(Amount=-8, Focus=68, Squash=38, DynThr=-26, Cross1=250, Low=-3, Mid=2, High=2, Hush=22, Liquid=1),
 # ---- Creatures
 'Creature: Beast Body':     dict(Amount=0, Cross1=180, Low=5, Mid=2, Squash=52, DynThr=-24, Heat=38, Style=1, Sizzle=14, Loudness=32, Liquid=2),
 'Creature: Growl Bite':     dict(Amount=10, Focus=60, Cross1=250, Cross2=2200, Mid=4, High=3, Heat=52, Style=1, Sizzle=28, Squash=48, DynThr=-24, Liquid=5),
 'Creature: Ogre Chest':     dict(Amount=0, Cross1=140, Cross2=1800, Low=7, Mid=-2, High=-2, Squash=58, DynThr=-26, Heat=32, Style=2, Pool=20, Liquid=2),
 'Creature: Goblin Shriek':  dict(Amount=20, Focus=60, Cross1=350, Cross2=3500, Low=-3, High=4, Sizzle=44, Squash=42, DynThr=-24, Splash=28, Hush=18, Liquid=4),
 'Creature: Demon Throat':   dict(Amount=0, Cross1=160, Cross2=2000, Low=4, Mid=3, Heat=66, Style=1, Sizzle=24, Squash=52, DynThr=-26, Storm=18, Liquid=5),
 'Creature: Spirit Whisper': dict(Amount=25, Focus=40, Cross2=5000, High=3, Sizzle=44, Hush=38, Pool=38, Squash=32, DynThr=-28, Loudness=18, Liquid=6),
 'Creature: Monster Glue':   dict(Amount=10, Cross1=200, Low=5, Mid=2, Squash=66, DynThr=-28, Loudness=42, Heat=28, Style=2, Sizzle=18, Liquid=2, Speed=68),
 'Creature: Tame the Harsh': dict(Amount=-45, Focus=88, Threshold=2, Cross2=3000, High=-3, Squash=30, DynThr=-22, Liquid=5, Speed=70),
}
def fmt(v):
    if isinstance(v, float) and v != int(v): return ('%g' % v) + 'f'
    return str(int(v))
def main():
    path = 'plugins/alternative/Vessel/Source/VesselParams.h'
    src = open(path).read()
    a = src.index('static const std::vector<sk::Preset> p ='); a = src.index('{', src.index('=', a)) + 1
    b = src.index('return p;', a); b = src.rindex('};', a, b)
    names = re.findall(r'\{ "([^"]+)",\s*\{', src[a:b])
    cal = {}
    if '--cal' in sys.argv:
        for l in open(sys.argv[sys.argv.index('--cal') + 1]):
            if l.startswith('CAL\t'): _, n, v = l.rstrip('\n').split('\t'); cal[n] = float(v)
    missing = [n for n in names[1:] if n not in R]; extra = [n for n in R if n not in names]
    if missing or extra: sys.exit('names: missing %s extra %s' % (missing, extra))
    out = ['\n            { "Vessel",             {} },']
    last = None
    for n in names[1:]:
        cat = n.split(': ')[0]
        if cat != last: out.append('            // ' + cat); last = cat
        kv = dict(R[n]); kv['Output'] = cal.get(n, 0.0)
        body = ', '.join('{ %s, %s }' % (PARAMS[k], fmt(float(v) if not isinstance(v, int) else v)) for k, v in kv.items())
        out.append('            { %-32s { %s } },' % ('"%s",' % n, body))
    src = src[:a] + '\n'.join(out) + '\n        ' + src[b:]
    open(path, 'w').write(src); print('wrote', len(names) - 1, 'presets;', len(cal), 'outputs from the calibration')
main()
