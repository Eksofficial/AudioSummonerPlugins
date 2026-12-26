#!/usr/bin/env python3
# Cabal modulation presets: the definitions. Writes mod_presets.json here and Source/CabalModPresetData.h. Run from anywhere.
import json, pathlib

SHAPE = dict(drawn=0, sine=1, tri=2, saw=3, square=4)
# synced LFO rate: 0 = free (Hz), else names::rate index + 1
SYNC = {"1/16": 3, "1/8": 4, "1/4": 5, "1/2": 6, "1 bar": 7, "2 bars": 8, "4 bars": 9, "8 bars": 10}
RATE = {k: v - 1 for k, v in SYNC.items()}                      # Steps and synced Random use the index itself
FEEL = dict(straight=0, triplet=1, dotted=2)

def lfo(n, rate=None, sync=None, shape="sine", feel="straight", mode=0, smooth=0, phase=0, rise=0, delay=0, voice=1):
    v = {f"lfo{n}s_shape": SHAPE[shape], f"lfo{n}s_mode": mode, f"lfo{n}s_voice": voice}
    if rate is not None: v[f"lfo{n}_rate"] = rate
    if sync: v[f"lfo{n}s_sync"] = SYNC[sync]; v[f"lfo{n}s_feel"] = FEEL[feel]
    for k, x in dict(smooth=smooth, phase=phase, rise=rise, delay=delay).items():
        if x: v[f"lfo{n}s_{k}"] = x
    return v
def env(n, a, d, s, r=0.4, curve=30, delay=0, hold=0, vel=0, loop=0, sync=0):
    return {f"env{n}_a": a, f"env{n}_d": d, f"env{n}_s": s, f"env{n}_r": r, f"env{n}_curve": curve, f"env{n}_delay": delay,
            f"env{n}_hold": hold, f"env{n}_vel": vel, f"env{n}s_loop": loop, f"env{n}s_sync": sync}
def rnd(n, rate=4, sync=None, smooth=0, stepped=1, spread=100, bias=0, seed=117):
    v = {f"rnd{n}s_rate": rate, f"rnd{n}s_smooth": smooth, f"rnd{n}s_steps": stepped, f"rnd{n}s_spread": spread, f"rnd{n}s_bias": bias, f"rnd{n}s_seed": seed}
    if sync: v[f"rnd{n}s_sync"] = SYNC[sync]
    return v
def seq(n, steps, rate="1/16", swing=50, smooth=0, voice=0):
    return {f"seq{n}s_steps": steps, f"seq{n}s_rate": RATE[rate], f"seq{n}s_swing": swing, f"seq{n}s_smooth": smooth, f"seq{n}s_voice": voice}
def merge(*d):
    o = {}
    for x in d: o.update(x)
    return o

# rows: "source>target=amount [flags]". {n} = every sounding layer; {n}_tone / {n}_move = that engine's own timbre / movement dial.
# invert = "low=100 high=0": the row pushes when the source is LOW (used to start closed and open up, amounts stay negative).
INV = "low=100 high=0"
P = []
def add(group, name, about, rows, values=None, steps=None, filt=False):
    v = dict(values or {})
    if filt: v["f1s_on"] = 1          # the only sound control a preset touches: a row on a filter that is off does nothing
    P.append(dict(group=group, name=name, about=about, values=v, rows=rows, steps=steps or {}))

# ---- Drift: slow, free running
add("Drift", "Tidal Breath", "The filter breathes and the tone leans with it, on two slow tides",
    ["lfo1>f1_cutoff=-32", "lfo2>l{n}_tone=12 both"], merge(lfo(1, 0.12, voice=0), lfo(2, 0.07, voice=0)), filt=True)
add("Drift", "Candle Draught", "Small uneven flickers of pitch, tone and level",
    ["rnd1>l{n}_fine=3 both", "rnd1>l{n}_tone=10 both", "rnd2>l{n}_level=-6"],
    merge(rnd(1, 0.6, smooth=100, stepped=0), rnd(2, 1.7, smooth=80, stepped=0, seed=311)))
add("Drift", "Slow Orbit", "The layers circle the listener while their insides turn over",
    ["lfo1>l{n}s_az=70 both", "lfo2>l{n}_move=28 both"], merge(lfo(1, 0.08, shape="tri", voice=0), lfo(2, 0.13, voice=0)))
add("Drift", "Moon Phases", "An eight bar sweep that rings a little as it closes",
    ["lfo1>f1_cutoff=-48", "lfo1>f1_reso=28", "lfo2>l{n}_width=40 both"],
    merge(lfo(1, sync="8 bars", mode=1), lfo(2, sync="4 bars")), filt=True)
add("Drift", "Moss Growth", "A held note slowly thickens, brightens and spreads",
    ["env2>l{n}_tone=55", "env2>l{n}_detune=40", "env2>l{n}_width=45", "env2>l{n}_drive=30"], env(2, 3.5, 1, 100, r=2, curve=0))
add("Drift", "Living Vines", "The Plant moves four things at its own pace",
    ["plant1>l{n}_tone=28", "plant2>f1_cutoff=-28", "plant3>l{n}_pan=30 both", "plant4>l{n}_fine=4 both"],
    {"g_plantrate": 1, "g_plantsense": 65, "g_plantsmooth": 55, "g_plantseed": 7}, filt=True)

# ---- Pulse: locked to the tempo
add("Pulse", "Ritual Steps", "Sixteen steps open and shut the filter",
    ["seq1>f1_cutoff=-55", "seq1>f1_reso=18"], seq(1, 16),
    steps={"1": [0,.8,.8,.35, .1,.8,.55,.8, 0,.8,.8,.35, .2,.55,0,.8]}, filt=True)
add("Pulse", "War Gallop", "A galloping chop of the level",
    ["seq1>l{n}_level=-30"], seq(1, 8, smooth=8), steps={"1": [0,1,0,0, 0,1,0,0]})
add("Pulse", "Side to Side", "Jumps left and right on the beat, softened",
    ["lfo1>l{n}_pan=45 both"], lfo(1, sync="1/2", shape="square", smooth=25, voice=0))
add("Pulse", "Tremor", "A sixteenth tremble that creeps in after the hit",
    ["lfo1>l{n}_level=-18"], lfo(1, sync="1/16", mode=1, rise=1.2))
add("Pulse", "Triplet Chant", "Tone and filter nod in triplets",
    ["lfo1>l{n}_tone=22 both", "lfo1>f1_cutoff=-30"], lfo(1, sync="1/8", feel="triplet", mode=1, voice=0), filt=True)
add("Pulse", "Stone Sequence", "Eight notes of root, minor third, fifth and octave from one held key",
    ["seq1>l{n}_semi=50"], seq(1, 8, "1/8"), steps={"1": [0,0,.5833,0, 1,.5833,.25,0]})
add("Pulse", "Dragged Wob", "A dotted eighth filter wobble",
    ["lfo1>f1_cutoff=-58", "lfo1>f1_reso=30"], lfo(1, sync="1/8", feel="dotted", shape="tri", mode=1), filt=True)

# ---- Touch: what the player does
add("Touch", "Soft Hand", "Gentle notes are darker and plainer, hard ones open up",
    [f"vel>f1_cutoff=-50 {INV}", "vel>l{n}_tone=28"], filt=True)
add("Touch", "Wheel of Omens", "The mod wheel brings in vibrato and turns the engine",
    ["lfo1>l{n}_fine=14 both via=wheel", "wheel>l{n}_move=35"], lfo(1, 5.4, mode=1))
add("Touch", "Press to Wake", "Aftertouch stirs the tone, swells it and shakes it",
    ["press>l{n}_tone=40", "press>l{n}_level=10", "lfo1>l{n}_fine=10 both via=press"], lfo(1, 5.8, mode=1))
add("Touch", "Across the Hall", "Low keys sit left and dull, high keys right and bright",
    ["key>l{n}_pan=90 both", "key>l{n}_tone=40 both"])
add("Touch", "Slide and Lean", "MPE slide turns the engine, pressure makes the filter ring",
    ["slide>l{n}_move=45", "press>f1_reso=40", "press>f1_cutoff=-35"], filt=True)
add("Touch", "Strike Hard", "The harder the hit, the bigger the burst of tone and drive",
    ["env2>l{n}_tone=75 via=vel", "env2>l{n}_drive=70 via=vel", "env2>l{n}_level=24 via=vel"], env(2, 0.001, 0.9, 0, curve=20))

# ---- Shape: envelopes
add("Shape", "Slow Bloom", "Starts closed and narrow, opens over a second and a half",
    [f"env2>f1_cutoff=-55 {INV}", "env2>l{n}_width=35"], env(2, 1.5, 3, 75, r=1.5, curve=20), filt=True)
add("Shape", "Pluck Shut", "Any sound becomes a short pluck of brightness",
    [f"env2>f1_cutoff=-62 {INV}", "env2>l{n}_tone=30"], env(2, 0.001, 0.28, 0, r=0.2, curve=60), filt=True)
add("Shape", "Rising Dread", "Eight seconds of opening, detuning and creeping sharp",
    [f"env2>f1_cutoff=-48 {INV}", "env2>l{n}_fine=30", "env2>l{n}_detune=35"], env(2, 8, 1, 100, r=1, curve=-40), filt=True)
add("Shape", "Falling Star", "Drops an octave into the note",
    ["env2>l{n}_semi=50", "env2>l{n}_tone=30"], env(2, 0.001, 0.9, 0, r=0.3, curve=45))
add("Shape", "Swell and Sigh", "Rises, turns away as it settles, sighs out on release",
    ["env2>l{n}_tone=35", "env2>l{n}s_az=25", "env3>l{n}_level=-10"],
    merge(env(2, 1.2, 2.5, 35, r=2), env(3, 1.6, 3, 0, r=1.5, curve=-30)))
add("Shape", "Second Strike", "A second hit of tone a third of a second after the first",
    ["env2>l{n}_tone=80", "env2>l{n}_level=45", "env2>l{n}_drive=55"], env(2, 0.004, 0.6, 0, delay=0.35, curve=10))
add("Shape", "Circling Summons", "An envelope that goes round again, one turn a beat",
    ["env2>l{n}_tone=38", "env2>f1_cutoff=-30"], env(2, 0.5, 0.5, 0, loop=1, sync=1, curve=10), filt=True)

# ---- Chaos
add("Chaos", "Restless Spirits", "The tone jumps eight times a second while the place wanders",
    ["rnd1>l{n}_tone=35 both", "rnd2>l{n}_pan=45 both"], merge(rnd(1, 8, smooth=10), rnd(2, 1.3, smooth=100, stepped=0, seed=52)))
add("Chaos", "Broken Lantern", "Sudden dropouts and sour little bends, in time",
    ["rnd1>l{n}_level=-28", "rnd2>l{n}_fine=8 both"], merge(rnd(1, sync="1/16", bias=-60, seed=9), rnd(2, sync="1/8", smooth=40, seed=640)))
add("Chaos", "Poltergeist", "Something throws the sound about at a changing speed",
    ["rnd1>lfo1_rate=30 both", "lfo1>l{n}_pan=55 both", "lfo1>l{n}_level=-12"],
    merge(rnd(1, 2.3, smooth=30, seed=77), lfo(1, 3.5, shape="tri")))
add("Chaos", "Swarm", "Two vibratos that never agree, with a wandering angle",
    ["lfo1>l{n}_fine=9 both", "lfo2>l{n}_move=22 both", "rnd1>l{n}s_az=50 both"],
    merge(lfo(1, 5.3), lfo(2, 6.9, shape="tri"), rnd(1, 3, smooth=100, stepped=0, seed=404)))

def num(x): return f"{x:.6g}"
def cstr(s): return '"' + s.replace('\\', '\\\\').replace('"', '\\"') + '"'
here = pathlib.Path(__file__).resolve().parent
(here / "mod_presets.json").write_text(json.dumps(P, indent=1) + "\n")
lines = ["#pragma once", "// Cabal: the modulation presets. Generated by docs/cabal/modulation/gen.py: do not edit by hand.",
         '#include "CabalModPreset.h"', "", "namespace cnc::modpresets", "{", "    inline const Preset kFactory[] = {"]
for p in P:
    values = "".join(f"{k}={num(v)};" for k, v in p["values"].items())
    steps = "".join(f"{k}:{','.join(num(x) for x in v)};" for k, v in p["steps"].items())
    lines.append(f"        {{ {cstr(p['group'])}, {cstr(p['name'])}, {cstr(p['about'])},\n          {cstr(values)},\n          {cstr(';'.join(p['rows']))},\n          {cstr(steps)}, \"\" }},")
lines += ["    };", f"    constexpr int kFactoryCount = {len(P)};", "}", ""]
(here.parents[2] / "plugins/instruments/Cabal/Source/CabalModPresetData.h").write_text("\n".join(lines))
print(len(P), "presets")
