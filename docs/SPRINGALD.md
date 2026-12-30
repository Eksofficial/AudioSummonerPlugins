# Springald (0.4.0)

A bolt thrower with four strings that shoots notes at a target: bass lines, chord stabs, pads and plucks. The tuned partner of Deadfall (kicks) and
Caltrop (snares and hats). The note sounds while its bolt is in the air, and the target is the pattern: across is the step, up is the note. Nothing is
sampled. Group `instruments`. Kit instrument (`SkInstrument.h`) in a Rite window (`SkRite.h`) with the kit's step sequencer, a note for each step
(`SkSteps.h`, `Pattern::tuned`): MIDI in, VST3, plugin code `Sprg`. Free or paid is not decided; no licence is wired.

## Files
- `Source/SpringaldMachine.h`: the model (plain C++). `Machine::shoot / release / slideTo / stop / process`, with `Hits` (the knocks) and `Yard` (the tail).
- `Source/SpringaldDsp.h`: the kit engine: keys, pedal, wheels, takes, the pattern, speakers, the limiter, and `Trace` (shots and landings, for the window).
- `Source/SpringaldParams.h`: 33 parameters, 38 presets with a pattern each (`made()`, `showOff`), help, `toPars` (the window's values in the model's units).
- `Source/SpringaldRender.h`: takes of one shot, the pattern as a seamless loop, and the WAV writer (24 bit; 5.1 and 7.1 with the speaker mask).
- `Source/SpringaldEditor.h/.cpp`: the window. `Source/SpringaldSprites.h` (written by `art/pack.py`): where each picture is on the sheets.
- `Assets/springald_0..6.png`: the sheets (0.5 MB). `art/machine.py` models and renders the machine in Blender (`python3 -I machine.py <out>`,
  with the `bpy` module), `art/pack.py` packs it: `python3 -I pack.py <out> ../Assets ../Source/SpringaldSprites.h`.
- `reference/engine.js`: the browser preview's engine with what the plugin added, kept as the reference.

## The model
- Four voices of up to four strings (Chord). String: Gut and Wire are waveguides (cubic delay, a loss filter, for Wire two all-passes that stretch the
  upper partials), Sinew a saw that turns into a thin pulse, Skein two sines in FM, Throat a saw through three formants, Glass six struck partials.
- Draw is how far the strings are pulled: brighter, harder, more snap in the pitch. Spot is where they are let go, and means something else for each string.
- Range is the flight, 60 ms to 8 s, and Held at the top (the note lasts as long as the key). Lands: the note stops dead when the bolt goes in, with a knock
  of a few modes (straw, oak, iron, or a bell tuned to the note).
- Buzz and Twist push on the pitch from cycle to cycle. What that adds to the pitch on average is measured, weighted by the slope of the wave, and taken off,
  so the note stays in tune: within 5 cents for Gut and 12 for Wire at Buzz 60, and within 13 cents for a chord up to Twist 50. Past about 70 a chord
  tears loose from its pitch, more so on Skein. That is meant.
- A 4-pole ladder for each side (Low, Band or High), its cutoff thrown up by Swoop, then a tanh without aliasing (first-order ADAA) and eight feedback lines.
- Per-sample constants are converted from 48 kHz; the strings' losses are matched at 3 kHz at every rate.
- A buzzing string is chaotic: a change in the last digit grows until two runs part. The reference test compares only the start and the level there.

## Circuits, wavetables, envelope (0.2.0)
- String's list has 18 places (`kStringNames`): six strings, five circuits from `sCircuits`, seven wavetables from `sTables`. `toPars` turns a place into a `Kind` and a wave number.
- Supersaw: seven rounded saws, the outer ones left and right by Width. Sync: the second saw restarts with the first, its steps rounded over the sample before and after (one sample late). FM: self (feedback), row (three sines), bell (two uneven pairs).
- `Source/SpringaldWaves.h`: `WaveSet` (16 waves, nine versions each with half the partials), the six built-in spectra, `OwnWaves` (cuts 16 cycles from a file, keeps them as text after the pattern in `saveExtra`). The own table is built beside the one that sounds and swapped in.
- For these Spot is: the spread, the second saw's ratio, the feedback, the ratio, the place along the table. Draw is how far the shot throws it further.
- Envelope: `Machine::control` works on a copy of the dials for each voice when it is sent somewhere; Drive is shared, so the newest shot moves it. Attack also holds back the swoop.
- Folding back at D7, synthetic: Sinew -38 dB, Sync -32, Beast -24, the others below -30.

## Playing
Up to four notes together; a fifth takes the oldest, without a click. With Glide one note at a time, sliding from the last. No latency. Pitch bend is
two semitones, the mod wheel opens Bright by up to 40 %, the sustain pedal holds Held notes. Velocity sets the strength, the brightness and the level.
Takes: New each shot, The same, Eight in turn. Vary sets how much strength, spot and tuning differ. Lock random repeats them.

## Steps
Fifteen rows, two octaves of a scale from the key. The window's target and the strip under the buttons edit the same pattern, which is saved with the
project (`saveExtra`). A preset brings its own pattern, key and scale (`Traits::presetPattern`, `docs/MUSTER.md`); your own drawn waves stay. Play on an empty pattern takes the
preset's own (`Strip::ownPattern`). It calls the same code as MIDI notes, so both sound exactly alike.

## Speakers
Width spreads the strings of a chord; one string stays in the middle. 5.1 and 7.1: the shot across the front with some of it in the centre, a wide chord
round to the sides, the yard all round, LFE Send to the sub (90 Hz).

## The window
As Deadfall's: ten dials round the machine, every part a picture rendered once and slid about or swapped, no OpenGL, nothing drawn at rest. The machine
has states: loosed, the claw goes out for the strings, the windlass brings them back. Bolts fly as slowly as the note is long. The target can be drawn
on; the strings, the windlass (Draw), the nails (Buzz), the ropes (Twist), the quivers (Chord) and the target's frame (Lands) work by hand. How smoothly it
draws on Windows has to be looked at in a host (2 to 3 ms a frame on Linux). No Light mode yet.

## Patterns, random amounts, the Muster
- Patterns: up to 32 steps on every row, a strength, a chance and up to eight repeats for each step (right-click it), patterns A to D that change over at the bar, MIDI dragged out (`SkSteps.h`, `SkStepsUI.h`). A slide into a step, and an accent (velocity 127, 0.3 more Draw, 0.2 more Knock).
- A random amount for every dial round the machine: right-drag the dial, or the last settings page. Each hit moves the dial by up to half that share of its range either way, for that hit only; the same take gives the same numbers (`SkScatter.h`).
- Playing together with the other machines: `docs/MUSTER.md`.

## Tests
- `tests/springald_test.cpp` (parts: tune, tune2, tune3, circuits, own, twist, random, takes, play, surround, cpu, steps, loop, presets): `g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/instruments/Springald/Source ...`
- `tests/reference.sh`: 22 cases against `reference/engine.js`, sample by sample (needs node).
