# Crone

A monophonic semi-modular synth. It takes the layout of a well-known kind of small analog
mono synth as its starting point; the name, panel and art are our own, and no maker's or
product's name goes on it, the site or the manual.

## State
Crone is a playable VST3 instrument: engine (`CroneDsp.h`), kit layer (`CroneKit.h`), window
(`CroneEditor.cpp`, grimoire look, 1160 x 768) and 31 presets, levelled by their loudest 0.4 s. Sustain pedal, pitch wheel and mod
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

## Step loom, spring, sync and touch
The step sequencer is the kit's (`SkSteps.h`, `SkStepsUI.h`), tuned to a scale, saved with the
project and in the user's own presets. A factory preset brings its own tune, or an empty strip
(the strip's Undo brings yours back). The spring is `CroneSpring.h`, Crone's own small two-spring
tank (not Tank's). LFO sync locks its turn to the tempo and, while the host plays, to the song.
Velocity to filter and to volume are off by default.

## Thicket, the second machine (0.7.0)
The switch at the top picks Hearth (everything above) or Thicket. Each keeps its own controls and
presets (the kit's "two sides"); spring, Host tempo and Tempo are shared. Only the one that is on
sounds. Engine: `CroneThicket.h`.

It is modelled on the signal path of a parallel generative percussion synth, from its published
description and general knowledge; the makers' manual could not be fetched, so envelope times,
Corrupt's odds and the patch points are this plugin's own choices.

- **Two paths** of eight steps, each with its own length and range, quantised to a scale. The first
  gives the oscillator its notes and strikes envelope A (the amp); the second gives the modulator
  its notes and strikes envelope B (to FM, pitch, cutoff and fold).
- **Corrupt**: up to the middle it only rewrites notes; past it steps switch on and off too. The
  sequence that plays is saved with the project. Keep writes it into the steps (so a user preset
  holds it); Reset goes back to the steps.
- **Voice**: oscillator and modulator (sine, triangle, square) with FM, ring and noise, a wave
  folder with bias, a low-pass to band-pass filter, three orders and a blend of the two outputs.
- **Running**: the Run button, a held key, or the project playing (with Host tempo). A key moves
  both paths from middle C. Presets leave Run alone.
- **Patch bay**: 12 outputs, 13 inputs.

## Patching
`Patch::patch[input] = output` replaces that input's normal connection. One cable per input,
any number from an output. The attenuator (-5..5) turns an unpatched input into a steady
value. The jacks are the `Out` and `In` lists in `CroneDsp.h`. In the plugin each input's cable is
a hidden parameter, and the patch bay (`CroneBay`) is where you drag them.

## Still to come
1. A manual and website page. Later, maybe: a two-note mode.

## Test
`tests/crone_test.cpp` (build line at its top). Give it a folder to get seven demo WAVs.
