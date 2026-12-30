> **Retired 2026-12-29** (last version 0.8.0). The code is in `retired/Pestilence/`.

# Pestilence (0.4.0)

Swarms for games and film: up to four hundred small creatures moving round the listener in 3D, every sound synthesized from how the
creature makes it and nothing sampled. Eight kinds, two of them mixed by Blend, six behaviours, one-shot actions on MIDI notes and
buttons, out in stereo, binaural, 5.1 or 7.1. A seamless loop, an Agitation ladder and variations of every action are rendered in the
background and dragged out as WAV files for a game. Group `instruments`. Kit instrument (`SkInstrument.h`): MIDI in, VST3, plugin code
`Pstl`. Free (no licence key).

## Files
- `Source/PestilenceCore.h`: small parts (noise whose level per hertz is the same at every sample rate, a state-variable filter, one-pole
  filters, the six surface bodies, a struck four-mode resonator, decaying exciters, a windowed FM chirp, a band-limited wing oscillator,
  a fractional delay).
- `Source/PestilenceKinds.h`: the eight creatures, each as a full voice (`Creature`) and as a mass stream (`MassGen`).
- `Source/PestilenceEngine.h`: the swarm (agents, behaviours, actions), the level of detail, the output (`sk::Spatial`), a small
  eight-line room, a DC blocker, Volume and a peak limiter with no look-ahead (latency 0).
- `Source/PestilenceDsp.h`: the kit's Dsp contract: parameters, Run, MIDI, the window's events.
- `Source/PestilenceRender.h`: the offline renders for the export (loop, ladder, actions) and the file names.
- `Source/PestilenceHeft.h` (0.4.0): Heft, Smash and Punch, the same code as Carrion's `CarrionHeft.h`.
- `Source/PestilenceParams.h`: 21 parameters (Heft, Smash and Punch at the end since 0.4.0), 18 presets, help.
- `Source/PestilenceEditor.*`: the window on the kit's `sk::ui::Editor` (since 0.2.0; see "The window").
- `tests/pestilence_test.cpp`: the offline test (below).

## The creatures
- **Rats**: claws ticking on the surface in a walk, trot or four-beat gallop (stride rate from speed), fur brushing along, squeaks as short
  FM chirps, in runs when agitated.
- **Flies**: a wingbeat near 190 Hz (Size moves it from about 95 to 380 Hz) through two body resonances, turbulence pulsed by each stroke,
  a slow roll in level and a wobble in pitch as they manoeuvre; each full voice has its own Doppler.
- **Locusts**: wing membranes crackling on every stroke (about 19 a second) in flight; perched ones stridulate in trains of fast pulses.
- **Beetles**: a low droning wingbeat near 85 Hz with its weight in the fundamental, hard chitin clicks, leg taps when crawling.
- **Spiders**: bursts of fast leg-tip contacts on the surface (40 to 110 a second), a skitter, a pause, another skitter.
- **Bats**: leathery flap pulses on each downstroke (about 11 a second) and echolocation sweeps brought down into hearing (9 to 4 kHz),
  a feeding buzz of short calls when frenzied, social chirps.
- **Maggots** (worms and maggots): a wet mass of tiny bubble pops (a sine whose pitch rises as it decays), cavity pops and slow viscous
  squelches over a low bed.
- **Moths**: a soft dusty flutter of powdered wings (about 30 strokes a second) and taps where they batter against something.

Claws, legs and wings strike small modal bodies chosen by **Surface**: Stone, Wood, Earth, Leaves (with a dry crunch), Metal, Bone.

## The swarm
- Each agent has a place in the swarm (inside a ball the size of Spread, flattened to a sheet for crawlers at Height) and seeks it at its
  kind's speed, darting a little, resting and running; the more agitated, the less they rest and the more often and further they dash to
  a new place. Rats run at about 0.1 m/s on average at Agitation 0 and 1.3 m/s at 100.
- **Behaviours**: Mill (idle round its middle), Circle (round you at Distance), Approach (closes in and surrounds you over about ten
  seconds), Pass (sweeps from left to right past you at Distance, and again), Scatter (bursts outward from its middle; those that get far
  away start again in the middle), Gather (streams in to its middle; those that arrive are replaced from far out).
- **Actions** (one-shots over the behaviour): Scatter, Swarm passes (streams in from one side, past you and away), Gather, Burst out (they
  pour out of a hole in front of you and spread).
- **Level of detail**: the 32 agents that would be heard best (near, loud, moving) are full voices with their own direction, distance,
  air absorption and Doppler delay; everyone else is the mass: one stream per kind and per eighth of the circle whose event rate,
  spectrum and level follow the agents it stands for. An agent crossfades between the two.
- **Agitation** is the main control for a game parameter: speed, rest, gait, wingbeat, calls and level all follow it. A held note's
  velocity adds a burst that dies away over a couple of seconds; the mod wheel adds up to 50 points.
- **Seed** sets the swarm; a change dips the sound for under a tenth of a second while the new swarm is built.

## How it plays
- **Run**: Off (only while a MIDI note or Hold is held), With host (while the host plays, and with notes), Always. The swarm fades in with
  a time constant of a quarter of a second and out with one of 0.6 s.
- **MIDI**, any channel, C3 = 60:

  | Note | | What it does |
  |---|---|---|
  | 36 (C1) | Scatter | velocity sets how hard |
  | 37 (C#1) | Swarm passes | |
  | 38 (D1) | Gather | |
  | 39 (Eb1) | Burst out | |
  | 40 (E1) and up | Hold | runs the swarm while held; velocity is an Agitation burst |
  | CC 1 | Mod wheel | adds Agitation |

  The same actions are buttons in the window; an action runs the swarm while it plays, even with Run Off.
- **Output**: stereo, or binaural with Headphones on a stereo track (each full voice placed at its own ears, near ones closer), 5.1 or
  7.1, following the track; the kit's LFE Send feeds the sub. Unused speakers stay silent.

## Heft, Smash and Punch (0.4.0)
The owner found the swarms weak, so the master now has the weight stage Carrion got in 0.6.0 (`Source/PestilenceHeft.h`, the same
code), after the room and before Volume and the limiter:
- **Heft** (default 50 %): a sub an octave below the swarm's own low end (35 to 160 Hz; a flip-flop on that band's zero crossings,
  shaped by its envelope and smoothed into a sine-like wave) and two low resonances (62 and 104 Hz) that the low end rings, added to
  the front speakers in mono and sent on to the LFE. Then the DC blocker.
- **Smash** (30 %): three bands (under 160 Hz, the middle, over 2.6 kHz) each brought toward -16 dB, so quiet scratching and the room
  come up.
- **Punch** (35 %): a slow-attack compressor (8 ms in, 150 ms out) that lets the front of each scrape and wingbeat through.
- At the defaults, over the 18 presets: 7.6 dB more under 120 Hz on average (8.2 dB over the four the test checks), 1.4 dB louder on average (the limiter takes most of the
  rest). All three at 0 is the 0.3.0 sound. Presets set none of them yet, so every preset gets the defaults.

## Export for games
Rendered offline on a background thread from the settings at the moment you press Render, at the session's rate, as 24-bit stereo WAV
(binaural when Headphones is on), and dragged out of the window as a set (right-click to save copies or show the folder). Sets never
dragged out are removed when the window closes.
- **Seamless loop** (Loop Length 5 to 30 s): the swarm is warmed up first, then Length plus a crossfade (a fifth of the length, 0.5 to
  2 s) is rendered and the extra tail is laid over the head with an equal-power fade, so the last sample runs on into the first.
- **Agitation ladder**: the same loop (same seed, same length) at Agitation 0, 25, 50, 75 and 100, for a game to crossfade between.
- **Actions**: Variations (1 to 16) of each of the four actions, each starting and ending in silence.
- Names: `Pestilence_Rats_Loop.wav`, `Pestilence_Rats_Loop_Agit3.wav` (the third step, Agitation 50), `Pestilence_Rats_Scatter_01.wav`;
  with two kinds heard, `Pestilence_Rats-Flies_...`.

## The window (0.2.0)
The house's wide Hand (`EditorSpec::frame = 3`, soft skin) with Pestilence's own accent, a bile yellow-green, beside Beastiary, its closest
relative. Design size 900 x 624, scaled.
- **Plate**: Kind A and Kind B (a drawing of each kind; Kind B says how many of the swarm are its kind) on the left; the swarm seen from
  above in the middle (you facing up, rings at 2 and 5 m, every creature a dot, the count heard up close); Behaviour and the four Actions
  (notes 36 to 39) on the right; Run (Off, With host, Always), Hold and Silence under the map. The gear holds the rarer settings.
- **Tabs** under the plate: Swarm and Export.
- **Swarm cards, in the order the sound flows**: I the swarm (Count, Blend, Size, Seed), II the mood (Agitation, Speed), III the place
  (Distance, Spread, Height, Surface), IV the room (Room), V the heft (Heft, Smash, Punch; since 0.4.0), VI the output (Volume, a meter per speaker, LFE Send, Headphones, the limiter). Export's Files card takes three of the six places.
- **Export**: Loop Length and Variations, and Render with a drag chip for the seamless loop, the Agitation ladder and the action variations.
- Footer: Agitation, Behaviour, Run, the output format and the swarm's size and kinds ("120 rats and maggots" when Blend is up). Undo and Redo and the preset bar are the house ones.

## Presets
Plague cellar, Fly-blown corpse, Locust cloud, Bat cave startled, Spider nest, Rats in the walls, Maggot pit, Moths at the lantern, Swarm
passes overhead, Carrion flies, Ossuary beetles, The horde comes, Gathering storm of flies, Bat colony at dusk, Leaf litter crawlers,
Crypt of bones, Scattering vermin, Giant moths. Presets leave Run, Loop Length and Variations alone. The parameter defaults are Plague cellar, so a new instance opens on it.

## Checked offline (synthetic, no listening)
`tests/pestilence_test.cpp` (recipe at its top; `quick` runs 48 kHz only; 1105 checks, all pass in 0.4.0):
- every kind with every behaviour and every preset at 44.1, 48 and 96 kHz: finite, peaks at most 0.70 (0.675 in 0.4.0), DC under 0.001 (worst 6.4e-4 with Heft), not silent; the
  same swarm sits within 1.6 dB at the three rates;
- 5.1 and 7.1: the speakers the track lacks are exactly silent, the others carry sound, the LFE gets the send; binaural works;
- seeds repeat and differ for every kind; odd host blocks (1 to 999 samples) give the same samples as 512-sample blocks; no allocation
  in `process()` (operator new counted) with notes, actions and a seed change;
- Run Off is silent, a held note runs the swarm, it falls more than 50 dB within 4 s of the release; notes 36 to 39 fire the actions;
- loops of 5, 6 and 30 s: exact length, the step across the seam under twice the 99th-percentile step inside the loop, the level across
  the seam within the loop's own variation; the ladder rises at every step, 7.7 to 12.2 dB from 0 to 100 by kind; every action starts
  and ends in silence and its variations differ;
- CPU at 48 kHz on one core of the test machine: 5 to 14 % at Count 50, 7 to 16 % at Count 400 in stereo, up to 20 % at Count 400
  binaural (Maggots are the dearest);
- plausibility by measurement: fly wingbeat 190 Hz, beetle 87.5 Hz, locust strokes 19.6 a second, bat 11.6, moth 30.3; rat strides 2.2
  a second walking and 9.1 sprinting.

Not heard, not built for a DAW; every level and preset is a first guess. Known to be weak by design: the limiter has no look-ahead, so
loud presets (Maggot pit, Fly-blown corpse, Bat cave startled) reach its 0.7 ceiling on single clicks.

Preset audit (0.7.0, `tests/preset_audit.cpp`, synthetic, stereo 48 kHz, 45 s per preset, K-weighted integrated level): the three
Pass and quiet-circle presets were 8 to 12 dB under the rest (Bat colony at dusk -26.2 LUFS, Swarm passes overhead -24.6, Giant moths
-23.3 against about -15); their Volume is raised (150, 140, 125) so the spread is 9.5 dB (-20.7 to -11.2, "The horde comes" the
loudest) with all peaks under the 0.7 ceiling. Left as they are: Fly-blown corpse, Carrion flies, Gathering storm of flies and Maggot
pit sit within 0.7 dB of each other in octave-band shape (they differ in behaviour and place), and so do Bat cave startled and Bat
colony at dusk (0.16 dB).
