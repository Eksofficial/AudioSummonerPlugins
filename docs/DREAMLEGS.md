# Dreamlegs (working name) - an ambience bed from any sound

Status: PLAN, nothing built. Not compiled, not heard. Awaiting approval.
Source idea: the `dreamlegs.zip` you sent (a drone voice + looper + filter +
resonator, then a tape/BBD/digital delay with freeze and a fog reverb). Its
engine is an idea source only; this one is rewritten on the kit and tested offline.
No Eurorack brand or module names in the UI, manual or file names.

## The job
Feed it any sound (a field recording, a footstep, a voice, a hit) and get a
long, evolving bed back: a held tail, a slow loop, a soft drone under it.
Use cases: room tone and ambience beds, "underworld" and dream sequences, stretching a short SFX into a loop, a pad that follows a sound.

## Group and shape
- Group `alternative`, a Rite (SkRite.h): circle window, Nodes on the ring, preset chips, a drawer page for the rest.
- Effect, stereo in, stereo out, latency 0, `tailSeconds` about 12 s.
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

## Build steps
1. Engine `DreamlegsDsp.h` + params/presets, written fresh (reading the zip only for ideas).
2. Offline test `tests/t_dreamlegs.cpp`: every model and preset, NaN, levels, CPU, seeds repeat, Freeze holds a steady level, the loop is click-free, silence in gives silence out unless Drone is up.
3. Editor (Rite), syntax-checked only. Docs, `plugin.cmake`, `CMakeLists.txt`, `build-alternative.yml`, `build-all.yml`, `python3 tools/gen-build-sets.py`, VERSIONS.md row, VST3 categories, `descriptions.cmake`.
4. Phase 2: ARM INPUT + drag-out render, MIDI pitch, website manual.

## Risks and open questions
- Unauditioned: every level and the "feel" of Tape / BBD / Digital come from listening notes, not from tests.
- Scope: if the drawer grows, it becomes a synth. Rule: anything not on the job line goes out.
- Name: "Dreamlegs" is the working name. It is close enough to the two source modules to be avoided on release. An in-theme name (Lullaby, Slumber, Somnus) is better.
- Overlap: Revenant (reverse swell), Farcall (delay-like). This one is a held, evolving bed, not a swell or a repeat.
- Decide: Rite (effect-only) or also an instrument (MIDI-played drone, like Conjure)? Plan assumes effect.
