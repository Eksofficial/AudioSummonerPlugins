# Deadfall (0.5.0)

A heavy weight on a spring makes tuned kicks, 808 lines, bells and big impacts. A hammer strikes it; magnets brake it, make it growl,
or hold it up and drop it on the beat. Every sound is worked out from the motion the window shows, nothing is sampled. Group
`instruments`. Kit instrument (`SkInstrument.h`) in a Rite window (`SkRite.h`): MIDI in, VST3, plugin code `Dfal`. Free or paid is not
decided; no licence is wired.

## Files
- `Source/DeadfallMachine.h`: one voice of the model (plain C++). `Machine::strike / release / slideTo / grab / letGo / process`.
- `Source/DeadfallDsp.h`: the kit engine: voices, takes, the spring echo, the yard, speakers, the limiter, and `Trace` (the motion, for the window).
- `Source/DeadfallParams.h`: 35 parameters, 34 presets, help, and `toPars` (the window's values in the model's units).
- `Source/DeadfallRender.h`: offline takes and the WAV writer (24 bit; 5.1 and 7.1 with the speaker mask).
- `Source/DeadfallEditor.h/.cpp`: the window. `Source/DeadfallSprites.h` (written by `art/pack.py`): where each picture is on the sheets.
- `Assets/deadfall_0..7.png`: the sheets (under 1 MB). `art/machine.py` models and renders the machine in Blender (`python3 -I machine.py <out>`,
  with the `bpy` module), `art/pack.py` packs it: `python3 -I pack.py <out> ../Assets ../Source/DeadfallSprites.h`.
- `reference/engine.js`: the browser preview's engine, kept as the reference.

## The model
The weight's position is stepped four times per sample at 44.1 and 48 kHz (twice at 88.2 and 96, once above).
- The spring hardens as it stretches (Spring), and is tight for a moment after a hit (Drop, Settle): that is the fall in pitch of a kick.
- The hammer is a mass with a Hertz contact: Hammer is how stiff its face is, Hammer weight its mass.
- Growl: 0 pushed from below, 1 between two magnets, 2 a magnet switched at half the note, 3 torn in two (a double well with a push).
- Fall: Hum, Hoist, Clunk hold the weight for Lands after (a beat length or Free) and let it fall so that it lands to the sample. Tumble lands
  at once and falls again up to seven times, each time sooner. A note has to be put that much early to land on the beat.
- The heard low note is the weight's speed. Contacts ring banks of modes: the hammer, the floor, the timber, the coils, and what hangs. The
  bell and the drum skin follow the note; bone, glass, stone and the plate do not.
- A weight that has landed is no longer pressed down after 0.1 s (the preview pressed for ever, which left a faint noise).
- Notes above about F6 play an octave lower.

## Fold, Clip, Low cut (0.3.0)
- Fold and Clip sit either side of Drive in `DeadfallMachine.h`, for each voice, at the machine's raised rate: folded, then rounded, then cut flat at 0.92. At 0 they are left out, so older sounds do not change.
- `LowCut` in `DeadfallDsp.h`: four poles on every speaker alike, before the limiter. The LFE Send goes through it as well.

## Playing
One voice: the last key wins; with Glide, a key pressed over another slides there without a new hit. Four voices: the same key strikes the same
machine. Hold keeps the swing alive while a key is down. Pitch bend is two semitones. No latency.
Takes: New each hit, The same, Eight in turn. Vary sets how much the strength, the face and the spot differ. Lock random repeats them.

## Steps (0.2.0)
The kit's step sequencer (`SkSteps.h`, `SkStepsUI.h`) under the buttons: up to 32 steps with a velocity each, one key. It calls the same `noteOn` and
`noteOff` as MIDI. The pattern is the engine's extra state (`saveExtra` / `loadExtra`), so it is saved with the project; a preset brings its own (`Traits::presetPattern`, `docs/MUSTER.md`). With Hum, Hoist or
Clunk a hit comes early by Lands after, or by 60 % of the gap to the step before when that is shorter, and lands on its step. When playback starts too
close to such a step, the weight falls in the time that is left (at least 0.03 s). A key pressed in the window becomes the pattern's; until then it follows the preset. A window that opens takes the key from the pattern (`followPattern`), so a project keeps the one it was saved with.

## Speakers
The low note stays in the middle. Width spreads the rubble, the splash, the partials of the bell, the echo and the yard; the sides cancel in mono.
5.1 and 7.1: the hit across the front with some of it in the centre, rubble and yard all round, LFE Send to the sub (90 Hz).

## The window
A Rite with ten dials round the machine. The camera never turns, so every part is a picture rendered once and slid about or swapped; there is no
OpenGL. The pictures are scaled once to the window's size, the machine is drawn into one image sixty times a second while something moves, and
nothing is drawn at rest. Strobe picks real positions of the weight so that the eye can follow; Slow replays the last hit at an eighth of its
speed. The drawing speed on Windows (the kit's software renderer) has to be looked at in a host. No Light mode yet.

## Patterns, random amounts, the Muster
- Patterns: up to 32 steps on every row, a strength, a chance and up to eight repeats for each step (right-click it), patterns A to D that change over at the bar, MIDI dragged out (`SkSteps.h`, `SkStepsUI.h`). A note on a scale and a slide for each step: a slide moves the note with no new blow (70 ms).
- A random amount for every dial round the machine: right-drag the dial, or the last settings page. Each hit moves the dial by up to half that share of its range either way, for that hit only; the same take gives the same numbers (`SkScatter.h`).
- Playing together with the other machines: `docs/MUSTER.md`.

## Tests
- `tests/deadfall_test.cpp` (parts: tune, land, edges, random, takes, play, surround, cpu, steps, presets): `g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/instruments/Deadfall/Source ...`
- `tests/reference.sh`: 22 cases against `reference/engine.js`, sample by sample (needs node).
