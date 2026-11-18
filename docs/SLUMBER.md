# Slumber - an ambience bed from any sound

Status (2026-11-17): 0.2.0. Engine tested offline (`plugins/alternative/Slumber/`: `SlumberDsp.h`, `SlumberParams.h`, `tests/t_slumber.cpp`); editor (`SlumberEditor`, `SlumberArt.h`) written and wired into CMake and the workflows, not compiled with JUCE (none here), not built, not heard. Effect only. Name chosen: Slumber.
Source idea: the `dreamlegs.zip` (a first-draft engine) you sent (a drone voice + looper + filter +
resonator, then a tape/BBD/digital delay with freeze and a fog reverb). Its
engine is an idea source only; this one is rewritten on the kit and tested offline.
No Eurorack brand or module names in the UI, manual or file names.

## The job
Feed it any sound (a field recording, a footstep, a voice, a hit) and get a
long, evolving bed back: a held tail, a slow loop, a soft drone under it.
Use cases: room tone and ambience beds, "underworld" and dream sequences, stretching a short SFX into a loop, a pad that follows a sound.

## Group and shape
- Group `alternative`, a Rite (SkRite.h): circle window, Nodes on the ring, preset chips, a drawer page for the rest.
- Effect only (decided), stereo in, stereo out, latency 0, `tailSeconds` about 12 s (Freeze holds it until released).
- Optional ARM INPUT (SkCapture) + DragSet (SkRiteExport): render the bed and drag it out as a file (as Revenant's Render mode does). Phase 2.
- Offline-testable `DreamlegsDsp.h` (plain C++), kit blocks reused: `Fdn8` (fog), `Resonator`, `Biquad`, `Drift`, `Rng`, `Limiter`.

## Signal flow
`In + Drone -> Loop -> Filter -> Resonator -> Echo (Tape / BBD / Digital) -> Fog -> Out`
Freeze holds the Echo + Fog tail. Drift (slow smooth random) moves pitch, cutoff and echo time a little.

## Main controls (Nodes on the ring, 8)
| Node | Range | Does |
|---|---|---|
| Drone | 0-100 % | level of the oscillator bed under the input (sine + detuned saw) |
| Pitch | -24..+24 st (root + MIDI optional, phase 2) | drone and resonator pitch |
| Loop | 0-100 % | how much of the captured loop is mixed in |
| Speed | -2..+2 (0 = stopped) | loop speed and direction, a bit like a tape |
| Tone | 0-100 % | filter cutoff; one dial sweeps LP -> open -> HP |
| Echo | 0-100 % | echo feedback and level |
| Fog | 0-100 % | reverb size and wet level |
| Mix | 0-100 % | dry / wet |

Freeze is one big button (RiteButton) beside the ring; Loop Rec is a second one (record on, off to start looping, 5 s max).

## Drawer (second page)
- Model: Tape / BBD / Digital (one macro, sets the wobble, filtering and drive of the echo).
- Echo Time (ms or a note value), Spread (Ping-Pong / L-R / Wide).
- Wobble: shape (sine, tri, smooth random, S&H, wow/flutter, envelope follower) and depth.
- Drive, Noise, Echo HP, Echo LP.
- Filter mode (LP / HP / BP / Comb), Resonance.
- Resonator mix, decay.
- Drift amount, Loop source (Input or Output), Loop position (pre or post filter).
- Randomize (with Lock Randomness) and Out level.

## Presets (about 12, start small)
Room Hold, Dream Sequence, Underworld Bed, Slow Tape Loop, Frozen Breath, Glass Pad, Radio Memory, Cave Drone, Dust, Long Ghost, Wide Fog, Clean Hold.

## As built (engine)
- Kit blocks used: `Rng`, `Biquad`, `Lp1`, `Env`, `Ring`, `Drift`, `Fdn8`, `Pink`, `sin01`, `sat`. Everything else is in `SlumberDsp.h`.
- Filter: Sweep is one dial (left of centre = low-pass 120 Hz to 20 kHz, right = high-pass 20 Hz to 3 kHz, centre open). The other modes use Tone as a plain cutoff (80 Hz to 16 kHz). Comb tunes from Tone (40 Hz to 2 kHz).
- Resonator: a tuned feedback comb (a string) per channel with a second one an octave up, damped at 5.5 kHz. It answers a sound that has harmonics near its pitch; a tone off the pitch passes mostly untouched. This is a change from the zip, whose two-pole resonator barely answered a voice.
- Echo: two lines. Ping-Pong feeds a mono sum to the left line and bounces; Dual runs both channels with the right line 25 % shorter; Wide feeds a mono sum to two lines, the right 19 % longer. Time changes slide (Tape 90 ms, BBD 130 ms, Digital 15 ms) so a turned dial bends the pitch of the repeats. Model: Tape = soft low-pass and extra drive; BBD = a two-stage low-pass that follows the echo time (a 3072-stage chip's clock), grit; Digital = clean.
- Freeze closes the echo loop (feedback 1, input off, a tanh in the loop keeps it bounded) and sets the fog's reverb time to 400 s with its input off.
- Loop speed 0 stops the loop (fades to silence); the loop seam is a 20 ms fade, not a crossfade.
- Drift moves the drone pitch (up to +-14 cents), the filter cutoff and the echo time (+-2 %).

## Look (from the picture you sent)
A black card with a worn red border and corner marks, one red picture in stipple (a frog with a back covered in open eyes), a pixel title in red and two lines of small red text below ("Guardian's Instinct: watches your back and warns you of danger"), a red four-point star as an accent. For Slumber: the same card in red on black (`sk::card::makeCard` with a red border instead of gold, `SkCard.h`), a stipple picture of a sleeper under many closed eyes that open as Drone, Echo and Fog rise (the picture follows the settings, as the Hand cards do), title "Slumber" in the pixel face and the line "Holds the room while you sleep.", the Freeze button a red star. Drawn in 0.2.0: 16 eyes, in `SlumberArt.h` (stipple) and `SlumberEditor.cpp` (the eyes and the card).

## Build steps (remaining)
1. (Done in 0.2.0) editor, `plugin.cmake`, CMake and workflow lines, VST3 categories, description. Still to do: the website file.
2. First build (send the compile errors in one batch), then audition on real material: field recordings, footsteps, voices, hits.
3. Phase 2: ARM INPUT + drag-out render, MIDI pitch.

## Original build steps
1. Engine `DreamlegsDsp.h` + params/presets, written fresh (reading the zip only for ideas).
2. Offline test `tests/t_dreamlegs.cpp`: every model and preset, NaN, levels, CPU, seeds repeat, Freeze holds a steady level, the loop is click-free, silence in gives silence out unless Drone is up.
3. Editor (Rite), syntax-checked only. Docs, `plugin.cmake`, `CMakeLists.txt`, `build-alternative.yml`, `build-all.yml`, `python3 tools/gen-build-sets.py`, VERSIONS.md row, VST3 categories, `descriptions.cmake`.
4. Phase 2: ARM INPUT + drag-out render, MIDI pitch, website manual.

## Risks and open questions
- Unauditioned: every level and the "feel" of Tape / BBD / Digital come from listening notes, not from tests.
- Scope: if the drawer grows, it becomes a synth. Rule: anything not on the job line goes out.
- Overlap: Revenant (reverse swell), Farcall (delay-like). This one is a held, evolving bed, not a swell or a repeat.
- Decided: effect only.

## Summoner Link (2026-11-18)
Linked to Puppeteer (`docs/PUPPETEER.md`): any parameter can be threaded to its sources; the knobs show the offset. It publishes two signals for Puppeteer's Listen (Echo Level, Fog Level), beside its input and output levels. Without a Puppeteer it sounds and looks as before.
