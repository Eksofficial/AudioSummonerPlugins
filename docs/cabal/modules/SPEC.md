# Cabal: source and effect presets

356 presets: 48 for Legion (one a model), 14 for each of the other 12 engines, 14 for each of the 10 effects. They are separate from the main presets: loading one changes one layer's source, or one effect.

Written against branch `claude/awesome-keller-x75dpm` at commit 76ee15bc. Nothing in the repo was changed.

## Files
- `source_presets.json`, `effect_presets.json`: what to load. Keys are the control ids of `CabalTable.h`, values are stored values (engine dials 0..1, the rest in their own units, switches 0/1, choices by index, engine by name).
- `CabalSourcePresets.h`, `CabalEffectPresets.h`: the same presets as text in the `CabalPresets.h` language, if compiled-in strings are easier.
- `render_report.txt`: peak and level of every preset from an offline render.
- `tool/`: the definitions and the program that reads them with `factory::Reader`, renders them and writes the files above. `tool/check.py` checks the JSON against the control table (`mod dump x > controls.txt`).

## Loading a source preset onto layer n (1..8)
1. Replace `{n}` in each key with n and set every value. The set is complete, so no reset is needed. `_d01.._d12`, `_oct`, `_semi`, `_fine`, `_key`, `_a/_d/_s/_r` and the unison ids are host parameters; `l{n}s_*` are soft controls.
2. Clear the layer's drawn amp curve (`State::layerCurve`). For Flame, replace `State::opEnv` of the layer with `opEnv` (4 curves of [x, y, bend]).
3. Leave alone: level, pan, mute, solo, F1/F2, drive, routing, delay, "starts at delay", key and velocity limits, root, random start, placement, the layer's sound, zones, slices and drawn waveform, ties, matrix rows, macros.
4. One undo step. Changing the engine makes matrix rows made for the old engine's dials go quiet (`Row::engine`); that is existing behaviour.

A source preset includes the amp envelope, octave, tuning and unison, because many of these sounds depend on them. If you offer a "sound only" load, skip those ids.

Relic, Dust and Witness presets work on whatever sound the layer holds. Witness "Sliced One-shots" and "Drum Kit" need slices or zones to be worth using.

## Loading an effect preset
1. Set every value in the preset (the on switch, all dials, its type and mode options, and for EQ the eight band types and channels). The effect comes on.
2. Leave alone: lane (Main, Send A, Send B), effect order, send points, solo, bypass, the Compressor's key layer, Tape stop's button and key, Grain freeze, Afterimage hold, the EQ's analyser options.
3. Tape stop: presets with `fxs6_b` above 0 trigger by themselves on the host's bars. The others wait for the button or key.

## Saving a user module preset
Write the same keys from the current state (put `{n}` back in layer ids), with a name and a one-line description, as one file per preset, for example `Documents/Cabal/Module Presets/<engine or effect>/<name>.json`. A source menu shows the presets of the layer's current engine; an "all engines" view can change the engine too.

## Loading the header strings instead
Build `"x\nx\nx\n" + line`, read it with `factory::Reader` (it fills layer L1 / the effect), then copy the module's controls from the scratch preset to the target. Ignore its two errors "needs eight macros" and "needs a sound of the player's own".

## What was and was not checked
- Every name and value was accepted by `factory::Reader` and checked against the control ranges.
- Every preset was rendered offline with the engine code: none was silent or non-finite, and none peaked above -1.2 dBFS before the limiter. Sources: one layer, two notes. Effects: a drum hit and a held chord (bar-synced Tape stop on the chord only).
- Relic, Dust and Witness were rendered with a generated test tone, not with real samples.
- **Nothing was judged by ear.** Levels between presets are not matched. Loading and saving in the plugin is not built or tested.
