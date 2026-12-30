# Testudo (0.4.0)

A wall of five shields for claps, toms and cymbals, struck by one to twelve hands, under a tortoise-shell roof that falls shut and cuts everything
off. The fourth machine beside Deadfall, Caltrop and Springald. Each shield can be made of something else, so one window can hold a clap, three toms
and a crash. Nothing is sampled. Group `instruments`. Kit instrument (`SkInstrument.h`) in a Rite window (`SkRite.h`) with the kit's step sequencer
(`SkSteps.h`): MIDI in, VST3, plugin code `Tstd`. Free or paid is not decided; no licence is wired.

## Files
- `Source/TestudoMachine.h`: the model (plain C++). `Shield`, and `Machine::strike / drop / hold / letGo / process`, with the yard in it.
- `Source/TestudoDsp.h`: the kit engine: keys, takes, the step sequencer, speakers, the limiter, and `Trace` (the motion, for the window).
- `Source/TestudoParams.h`: 49 parameters (seven for each shield, `at (shield, what)`, and fourteen for the wall), 30 presets with their patterns
  (`made`, `showOff`), help, `toPars` (the window's values in the model's units), `keyOf` (what each key plays).
- `Source/TestudoRender.h`: offline takes and the WAV writer (24 bit; 5.1 and 7.1 with the speaker mask).
- `Source/TestudoEditor.h/.cpp`: the window. `Source/TestudoSprites.h` (written by `art/pack.py`): where each picture is on the sheets.
- `Assets/testudo_0..10.png`: the sheets (0.8 MB). `art/machine.py` models and renders the machine in Blender (`python3 -I machine.py <out>`,
  with the `bpy` module), `art/pack.py` packs it: `python3 -I pack.py <out> ../Assets ../Source/TestudoSprites.h`.
- `reference/engine.js`: the browser preview's engine, kept as the reference.

## The model
- Palms: every hand is a burst of noise a few milliseconds long through three bands of its own, plus the hollow between the hands ringing on (Ring).
- Hide, oak and shell: 16, 7 and 6 ringing modes in the ratios of a drum skin, a wooden bar and a hollow shell. Bend makes the pitch fall after a hit.
- Bronze: 400 modes from the shield's own note to 15.5 kHz, spread as evenly as a real plate's and each pushed off its place, so that no chord and no
  whistle can be heard in them. Over them lies a thin layer of 12 noise bands fed from below. Wash sets how loud that layer is and how much a hard hit
  spreads upwards. Iron is the same with 120 modes, and it buzzes when it is hit hard.
- The first preview had 74 modes and mostly noise above 1.5 kHz, and it was too noisy. If a cymbal hisses, turn the noise down (`cloud` in
  `Shield::control`) before touching the modes; if one whistles, add modes.
- A hand is a half-sine push: how long depends on the striker and the strength. Spot weighs the modes from the middle to the edge.
- Spread: to the right a crowd inside at most 140 ms, to the left in order at most 110 ms apart and growing louder (`spreadOf`).
- The roof is a gate and a damper at once: 60 dB in about 60 ms, the yard too. A hit throws it open. Shut drops it 1.8 s to 45 ms after each hit (`shutSec`).
- Smooth compares the band round 4.1 kHz with the rest and turns down only what sticks out of it. Drive is a tanh without aliasing (first-order ADAA).
- Slow things are worked out every 16 samples; hits land on their own sample, with no latency. Modes that have died are left out, highest first.
- Per-sample constants are converted from 48 kHz, so it sounds alike at every rate. When all is still the machine sleeps (under 0.1 % of a core).

## Playing
No latency. Pitch bend is two semitones.
- 36 to 40: shields 1 to 5, small to large. 41 drops the roof. 42 holds it shut while the key is down. 43 to 47: shields 1 to 5 with one hand only.
- From 48 an octave for each shield, tuned from its C, the largest first (48 to 59 shield 5, 96 to 107 shield 1). Below 36: shield 5, tuned down.
- The mod wheel and a foot pedal (CC 4) pull the roof down.
Takes: New each hit, The same, Eight in turn, counted for each shield. Vary sets how much strength and spot differ. Lock random repeats them.

## Swell (0.2.0)
`Dsp::play / roll`. While a key is held, a shield is held in the window (`evPress`, `evRelease`) or a step is waiting for the next one, one hand after another strikes the
same shield: Grows, Steady or Fades, over Swell time, Swell speed hands a second, never quite even. The hands come from their own dice, so a take repeats. The roof ends it.
A step that also drops the roof does not swell. `evSwell` plays one whole swell and lets go: the render chip and the buttons use it.

## Steps
The kit's step sequencer with a row for each shield (`Pattern::voices`): the steps shown are those of the shield struck last, and a step can hold several. The wheel over a step moves it
to another. Shift-click drops the roof on a step, with a hit or by itself (`Pattern::markAlone`). With a hit, the roof falls 110 ms after it unless Shut
says otherwise. It calls the same code as a MIDI note, so both sound exactly alike. It is saved with the project (`saveExtra`), and a preset brings its
own (`Traits::presetPattern`, `docs/MUSTER.md`); each preset's pattern is also in the Edit menu, and Play uses it when the pattern is empty.

## Speakers
The shields stand from left to right and the hands spread round them (Width). 5.1 and 7.1: the wall across the front with some of it in the centre, the
yard and what the walls scatter all round, LFE Send to the sub (90 Hz).

## The window
As Deadfall's: ten dials round the machine, every part a picture rendered once and slid about or swapped, no OpenGL, nothing drawn at rest. The five
dials on the left are there once for each shield and the chosen one's are shown. With Knobs on all, a drag moves the other four shields by the same
amount, so shields that differ go on differing (`TestudoEditor::follow`). Shields, hands (drag for how many) and the roof (tap, or pull and hold) work
by hand. The coals glow with the shield in front of them. How smoothly it draws on Windows has to be looked at in a host (1 to 2 ms a frame on Linux).
No Light mode yet.

## Patterns, random amounts, the Muster
- Patterns: up to 32 steps on every row, a strength, a chance and up to eight repeats for each step (right-click it), patterns A to D that change over at the bar, MIDI dragged out (`SkSteps.h`, `SkStepsUI.h`). A row for each shield, so several can be struck on one step; the roof belongs to a step of any row.
- A random amount for every dial round the machine: right-drag the dial, or the last settings page. Each hit moves the dial by up to half that share of its range either way, for that hit only; the same take gives the same numbers (`SkScatter.h`).
- Playing together with the other machines: `docs/MUSTER.md`.

## Tests
- `tests/run.sh [part]`: keys, random [seed], takes, roof, hands, steps, surround, cpu, presets.
- `tests/reference.sh`: 22 cases against `reference/engine.js`, sample by sample (needs node).
