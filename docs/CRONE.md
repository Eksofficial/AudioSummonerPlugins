# Crone

A monophonic semi-modular synth. It takes the layout of a well-known kind of small analog
mono synth as its starting point; the name, panel and art are our own, and no maker's or
product's name goes on it, the site or the manual.

## State
0.3.0 is a playable VST3 instrument: engine (`CroneDsp.h`), kit layer (`CroneKit.h`), window
(`CroneEditor.cpp`, grimoire look, 1160 x 660) and thirteen presets. Sustain pedal, pitch wheel and mod
wheel work; the arpeggiator follows the host's tempo and position. The window has no on-screen
keys yet. Nothing was measured from hardware:
the model comes from circuit theory, so treat its match to any real unit as unverified.

## The voice
Two oscillators (triangle, saw, square, narrow pulse, hard sync, drift) and noise go into a
mixer, a four-stage transistor ladder (24 dB, drive, self-oscillation from about 0.9, key
tracking) and the amp. One ADSR, one LFO (pitch, cutoff, width; the mod wheel adds vibrato),
glide, last-note priority. The one-pole high-pass is only heard when patched.

## Arpeggiator
Up, down, up and down, the order played, or random; one to three octaves; steps per beat at a
tempo, and a gate length. With latch on the chord runs on after the keys, and the first key
after all are let go starts a new chord. With Host tempo on it follows the project.

**Word.** Up to 16 letters, kept as 16 hidden parameters so presets and projects hold it. With a
word the arpeggiator plays it instead of the chord: A to G are those notes, H is the next A, and
on up (Z is an E three octaves higher). A space is a rest. The lowest held key places it (with C,
the letters sound as written). Up and Played spell it forwards; Down, Up/Down and Random reorder it.

## Patching
`Patch::patch[input] = output` replaces that input's normal connection. One cable per input,
any number from an output. The attenuator (-5..5) turns an unpatched input into a steady
value. The jacks are the `Out` and `In` lists in `CroneDsp.h`. In the plugin each input's cable is
a hidden parameter, and the patch bay (`CroneBay`) is where you drag them.

## Still to come
1. Step sequencer.
2. The spring reverb (from Tank).
3. A manual and website page. Later, maybe: a two-note mode.

## Test
`tests/crone_test.cpp` (build line at its top). Give it a folder to get seven demo WAVs.
