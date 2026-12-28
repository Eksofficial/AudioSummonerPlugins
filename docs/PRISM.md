# Prism 4.0

A delay of 16 separate echoes that you draw, or that a falling stone or a recording's rhythm makes. In Pillars (`plugins/console/Prism`, paid,
plugin code `Prsm`). Mono, stereo, binaural, 5.1, 7.1 and the monitor key. 4.0.0 is a rebuild on Hailstone's engine (`docs/HAILSTONE.md`, copied
into Prism under the namespace `prm`); sessions from 3.x and earlier do not load the same. Hailstone is retired (`retired/Hailstone`); Glacier took its place.

## The three pages
**MAIN.** The glass: the echoes on a time line (drag a stone for one echo's time and level), and under it one lane at a time, chosen by the keys
below: TIME, LEVEL, PITCH, FILTER (cutoff, resonance, type), PLACE (angle, distance, and the room from above). Drag across to draw all 16;
double-click puts one back; six shape keys start a lane off.
- Cells: **Echoes** 1 to 16, **Length** (or a note value with **Tempo Sync**), **Freeze**; **Feedback**, **Feeds Back** (Last Echo or All
  Echoes), **FB Tone**, **Repeat Dry** (the clean sound round again).
- Cards: Grid, Tighten, Tone; Pitch, Range, Filter, Pitch Set, Purge; Reverse, Grain, Wobble, Rate.

**EXTRAS.** The glass is TERRAIN (draw the ground, drag the stone and the arrow that throws it) or CAST (drop or load a recording, arm the input,
or tap; its hits become the echoes). The stone only sets the echoes when **Times From** is on Terrain; the tab, the ground keys and drawing
do not switch it.
- Cells: Times From, Gravity, Bounce, Stone Size, Hardness, Walls, Skip The Fall, Launch.
- Cards: Shatter, Pieces, Scatter, Pitch Up; the six surfaces and Ring; Spread, Rotate, Radius.

**GAME.** The game dial is **Shatter**, with the sweep preview, and **Distance**. Your sound (load, play, arm, forget) and eight variations to
drag into the DAW. Every Sound or On Hits, Sensitivity, Hit Length; Humanise, Hold One, Re-roll, Lock Seed; Duck, Attack, Release, Echo Level,
Ceiling.

## How it works
- Everything Hailstone's engine does, as in `docs/HAILSTONE.md`. With Feedback, Reverse, Wobble and Freeze off, Prism's output matches
  Hailstone's sample for sample.
- **Feedback** writes the echoes back to the tape after their filter and before the surface's ring. It is trimmed by what the filter can add (and,
  for All Echoes, by the sum of their levels), has a high cut and a soft ceiling, so a loop always dies away. All Echoes therefore fades faster
  than Last Echo at the same setting. Echoes sooner than 10 ms are not fed back.
- **Reverse** reads an echo backwards in two half-overlapped pieces of Grain length. Each piece keeps the time it started with, so a change makes
  no click. An echo too close to the sound plays shorter pieces.
- **Wobble** delays each echo by up to 6 ms in a slow sine, each at its own phase.
- **Freeze** stops the input and copies the last pattern length of the tape round, crossfaded at the seam. No new hits are taken. The loop keeps the
  length it froze at, whatever Length or the tempo do afterwards.
- **Repeat Dry** reads its own record of the clean sound and its repeats, not the tape, so it cannot add its gain to Feedback's.
- **Purge** fades the echoes out, forgets what the tape holds and fades them in again.
- The game Distance is the kit's (`SkDistance.h`).

## Tests (`tests/`)
`t_prism` (what Prism adds), `t_core`, `t_more`, `t_terrain`, `t_presets` (from Hailstone; `t_presets cpu` for the speed). All use synthetic
sounds: they show that it does what it says, not that it sounds good.

## Known limits
- Each echo is mono: the input is folded, as in Hailstone.
- Feedback does not carry a surface's ring or the shards of Shatter, only the echoes themselves.
- Preset levels were set by numbers, for tuning by ear.
