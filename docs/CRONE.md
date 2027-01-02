# Crone

A monophonic semi-modular synth. It takes the layout of a well-known kind of small analog
mono synth as its starting point; the name, panel and art are our own, and no maker's or
product's name goes on it, the site or the manual.

## State
0.1.0 is the engine only (`plugins/instruments/Crone/Source/CroneDsp.h`). It is not in
`CMakeLists.txt` and cannot be built as a plugin yet. Nothing was measured from hardware:
the model comes from circuit theory, so treat its match to any real unit as unverified.

## The voice
Two oscillators (triangle, saw, square, narrow pulse, hard sync, drift) and noise go into a
mixer, a four-stage transistor ladder (24 dB, drive, self-oscillation from about 0.9, key
tracking) and the amp. One ADSR, one LFO (pitch, cutoff, width; the mod wheel adds vibrato),
glide, last-note priority. The one-pole high-pass is only heard when patched.

## Arpeggiator
Up, down, up and down, the order played, or random; one to three octaves; steps per beat at a
tempo, and a gate length. With latch on the chord runs on after the keys, and the first key
after all are let go starts a new chord. It does not follow a host's song position yet.

## Patching
`Patch::patch[input] = output` replaces that input's normal connection. One cable per input,
any number from an output. The attenuator (-5..5) turns an unpatched input into a steady
value. The jacks are the `Out` and `In` lists in `CroneDsp.h`.

## Still to come
1. The plugin: MIDI, the window in the grimoire look, presets.
2. Drag cables between jacks.
3. Step sequencer; the arpeggiator locked to the host's tempo and position.
4. The spring reverb (from Tank).
5. Later, maybe: a two-note mode.

## Test
`tests/crone_test.cpp` (build line at its top). Give it a folder to get seven demo WAVs.
