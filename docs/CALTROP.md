# Caltrop (0.4.0)

One small machine for snares, hi-hats, rolls and shakers: something to strike (Under), loose things lying on it (Loose), and a lid on a press
above them. The lid's height is the whole of open and closed: shut, it pins the loose things and stills the metal; open, both ring. The partner
of Deadfall. Every sound is worked out from the motion the window shows, nothing is sampled. Group `instruments`. Kit instrument
(`SkInstrument.h`) in a Rite window (`SkRite.h`) with the kit's step sequencer (`SkSteps.h`): MIDI in, VST3, plugin code `Clrp`. Free or paid is
not decided; no licence is wired.

## Files
- `Source/CaltropMachine.h`: the model (plain C++). `Machine::play / release / lidTo / letLidGo / process`, and `Yard`, the tail.
- `Source/CaltropDsp.h`: the kit engine: keys, takes, the step sequencer, speakers, the limiter, and `Trace` (the motion, for the window).
- `Source/CaltropParams.h`: 28 parameters, 38 presets, help, `toPars` (the window's values in the model's units), `padOf` (what each key plays).
- `Source/CaltropVolts.h`: the seven circuits (`Volts`), and the hex with the low cut (`Hex`). Neither touches the sound of the older choices.
- `Source/CaltropRender.h`: offline takes and the WAV writer (24 bit; 5.1 and 7.1 with the speaker mask).
- `Source/CaltropEditor.h/.cpp`: the window. `Source/CaltropSprites.h` (written by `art/pack.py`): where each picture is on the sheets.
- `Assets/caltrop_0..8.png`: the sheets (0.6 MB). `art/machine.py` models and renders the machine in Blender (`python3 -I machine.py <out>`,
  with the `bpy` module), `art/pack.py` packs it: `python3 -I pack.py <out> ../Assets ../Source/CaltropSprites.h`.
- `reference/engine.js`: the browser preview's engine, kept as the reference.

## The model
- Under is a bank of ringing modes: 20 for the skin, 84 for bronze, 34 for iron, 15 for glass, 8 for bone; Six irons adds seven tuned square
  tones. The plates' modes are spread evenly with small random offsets, so that no chord can be heard in them.
- A stick is a half-sine push whose length follows Tip and the strength. Spot weighs the modes: the middle moves some, the edge others.
- The lid is a second bank on a spring. It is a body of its own: it falls, is knocked by what is under it and rattles on it when it is half open.
  While it is pressed down everything under it is damped (Press).
- Loose things are up to 16 particles that fall, are thrown up, hit the lid and ring when they land, each a little heavier or lighter than the
  next. Their landings also drive a hiss (the wires of a snare) and push back on what they lie on.
- Wash: a hard hit on metal sends energy up into the high modes. Bend: the pitch starts above its note (skin, glass and bone).
- Smooth compares the band round 4.1 kHz with the rest and turns down only what sticks out of it. Drive is a tanh without aliasing (first-order ADAA).
- Rolls only time the sticks (Flam, Drag, Bounce, Ratchet) or shake the machine (Shake), so their hits land on a machine that still rings.
- Per-sample constants are converted from 48 kHz, so it sounds alike at every rate. When all is still the machine sleeps (about 0.3 % of a core).

## Playing
One machine, so an open hat is choked by the next shut one or by the foot. No latency. Pitch bend is two semitones.
- 36 to 47: pads. 36 and 47 strike with the lid as it is; 37 rim; 38, 40 and 46 open; 39, 41, 43 and 45 half open; 42 shut; 44 foot.
- 48 to 59 shut, 60 to 71 half open, 72 and up open, each tuned from its C. Below 36: shut, tuned down.
- The mod wheel opens the lid; a foot pedal (CC 4) shuts it, also while it rings.
- Ratchet and Shake go on while the key is down, at Roll speed, in beats of the host.
Takes: New each hit, The same, Eight in turn. Vary sets how much strength, tip and spot differ. Lock random repeats them.

## Steps
The kit's step sequencer under the buttons, one row for the pad of its key. It calls the same code as a MIDI note, so both sound exactly alike.
A step with a ring (Shift-click) plays the lid the other way: open in a shut row, shut in an open one (`otherLid`). A shield pressed in the
window becomes the pattern's; until then the pattern follows the preset. It is saved with the project (`saveExtra`), and a preset brings its own
(`Traits::presetPattern`, `docs/MUSTER.md`): the steps of all three rows, while the sounds of rows 2 and 3 stay as they are, also with a preset of the user's own.

## Speakers
The strike stays in the middle. Width spreads the rattle, the high modes of the plates and the yard; the sides cancel in mono.
5.1 and 7.1: the hit across the front with some of it in the centre, rattle and yard all round, LFE Send to the sub (90 Hz).

## The window
As Deadfall's: ten dials round the machine, every part a picture rendered once and slid about or swapped, no OpenGL, nothing drawn at rest. Bend and
Wash share a place. The coals round the drum glow with 24 bands of the sound, low at the front. Loose things are drawn at the heights the
engine works out. How smoothly it draws on Windows has to be looked at in a host. No Light mode yet.

## Patterns, random amounts, the Muster
- Patterns: up to 32 steps on every row, a strength, a chance and up to eight repeats for each step (right-click it), patterns A to D that change over at the bar, MIDI dragged out (`SkSteps.h`, `SkStepsUI.h`). Three rows. Row 1 is the window; rows 2 and 3 have a machine of their own (`Core`), with any preset or this window's sound kept (`usePreset`, `keepSound`, saved after `;rows1;`), a level each, and MIDI channels 1 to 3 when "Channels play rows" is on.
- A random amount for every dial round the machine: right-drag the dial, or the last settings page. Each hit moves the dial by up to half that share of its range either way, for that hit only; the same take gives the same numbers (`SkScatter.h`).
- Playing together with the other machines: `docs/MUSTER.md`.

## Tests
- `tests/run.sh [part]`: keys, random, takes, lid, rolls, steps, surround, cpu, presets.
- `tests/reference.sh`: 20 cases against `reference/engine.js`, sample by sample (needs node).

## Circuits, hex and low cut (0.2.0)
- Under holds six machines and, from `voltFirst`, seven circuits (`Volt`): Analog (two falling bodies and a band of noise), Slap (four hands and the room), FM (two pairs), Noise (a hiss through a filter that can sing), Nine (six squares and
  a counter's noise in 6 bits), XOR (squares through a gate), Grains (a crowd of short tones). They use the machine's own strikes, lid, Bend and Ring; Tip is their brightness, Spot their character, Body what lies low.
- After the machine and before the yard: Hex (`pHexKind`, `pHex`): Ring, Comb, Shards, Rust, one dial; then the low cut (`pCut`, off at 20 Hz) with a peak (`pReso`). Off, both let every bit through. A new kind waits until the old one has faded.
- The new parameters stand at the end of the list, so old sessions keep theirs.
- Window: `sk::rite::Pick` lists and `Bar` bars in two rows of four under the machine. A circuit is drawn as dark glass in the iron stand, with the last samples of the sound running round it.
- Tests: `caltrop_test volts` (seed, rates, Tip, Spot, Ring, lid, octave, CPU) and `caltrop_test hex` (bits when off, clicks, limits, silence).
- Later: the user's own sample as something to strike.
