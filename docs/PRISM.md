# Prism 4.2

A delay of 16 separate echoes that you draw, or that a falling stone or a recording's rhythm makes. In Pillars (`plugins/console/Prism`, paid,
plugin code `Prsm`). Mono, stereo, binaural, 5.1, 7.1 and the monitor key. 4.0.0 is a rebuild on Hailstone's engine (`docs/HAILSTONE.md`, copied
into Prism under the namespace `prm`); sessions from 3.x and earlier do not load the same. Hailstone is retired (`retired/Hailstone`); Glacier took its place.

## What makes the echoes: DRAWN or TERRAIN (4.2)
One switch (`source`, still "Times From" to the host), in the same place under the glass on MAIN and on EXTRAS. **The glass only shows the one in
charge.** Drawn: MAIN has the lanes, EXTRAS has Cast (which fills the drawing in). Terrain: MAIN and EXTRAS both have the ground and the stone; TIME
becomes GROUND, LEVEL and PLACE are dark (the stone sets them), PITCH and FILTER stay yours, LENGTH shows how long the fall is. The drawing waits
underneath, untouched. COPY TO MY DRAWING turns the landings into a drawing and switches to Drawn.
- In Terrain the pegs, the dots and the path are the throw **heard last** (`Seen::work` with `view.variation`). Up to 4.1 they were the throw without
  Humanise, on average 77 to 542 ms away from the echoes in seven of the eight terrain presets.
- **Tempo Sync** stretches the whole fall evenly: the same path under another gravity. **Grid and Tighten** move echoes off their landings: the
  window says so and rings mark the real landings (`Pattern::raw`).

## The three pages
**MAIN.** The glass: the echoes on a time line (drag a stone for one echo's time and level), and under it one lane at a time, chosen by the keys
below: TIME, LEVEL, PITCH, FILTER (cutoff, resonance, type), PLACE (angle, distance, and the room from above). Drag across to draw all 16;
double-click puts one back; six shape keys start a lane off.
- Cells: **Echoes** 1 to 16, **Length** (or a note value with **Tempo Sync**), **Freeze**; **Feedback**, **Feeds Back** (Last Echo or All
  Echoes), **FB Tone**, **Repeat Dry** (the clean sound round again).
- Cards: Grid, Tighten, Tone; Pitch, Range, Filter, Pitch Set, Purge; Reverse, Grain, Wobble, Rate.

**EXTRAS.** Terrain: draw the ground, drag the stone and the arrow that throws it. Drawn: CAST (drop or load a recording, arm the input, or tap; its
hits become the drawing).
- Cells: Shape, Gravity, Bounce, Stone Size, Hardness, Walls, Skip The Fall, Launch.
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

## The stone (4.2, `PrismStone.h`)
A rounded seven-sided body with a radius (Stone Size, 2 to 20 cm), a Shape (0 round, 100 % jagged) and a spin, over a smooth line through the 24 points.
Exact flight, contacts bisected to under a microsecond, rigid-body impacts: restitution that falls with the speed (about v^-1/4 for hard hits),
Coulomb friction, the lever arm of the corner that touches, and small bumps that lean against the way it travels. When it bounces no more it rolls;
a jagged one clatters (one knock a seventh of a turn). Rolling itself makes no sound.
- **Surface** sets restitution, friction, rolling and ploughing (`kFootings`). Bounce 85 % is lifelike; Bounce scales it. Bare keeps the same share of every hit.
- Up to 64 landings; the **loudest** (as many as Echoes) are heard, and the last four fade when there were more. Two blows within 8 ms are one.
- **Humanise** changes the throw as in 4.1 and turns the stone in the hand; it no longer moves Bounce.
- **Numbers and sources.** Stone: 0.80 +- 0.06 for granite at 0.1 to 1.5 m/s (Durda et al. 2011, in the survey arXiv 1204.0001). Steel falls from about 0.3 m/s up
  (Lifshitz and Kolsky 1964, same survey). A jagged 10 cm stone against limestone on concrete (NHESS 18, 3045, 2018, impact angles under 15 degrees): it comes
  up faster than it went down in 67 % of hits (measured: over 60 %), at most about 1.7 times (0.71 to 1.99), keeps 0.85 of its speed along the ground
  (0.5 to 1.0; rockfall practice on rock 0.83 to 0.92, TRR 1288), with 3.5 % of the energy in spin (3.3 to 13.7 %). Metal, wood, ice and mud are set by hand from
  published ranges. No recording was used.
- **The same everywhere:** the state is rounded to a millionth after every impact; a difference in the last digit changes 0 of 500 throws.
- **Cost:** a throw takes 0.1 ms on average, up to about 1 ms. `Dsp::workAhead` keeps the throw as set, this hit's and the next one's ready, a few microseconds at
  a time; while a dial of the throw moves, the echoes keep the landings they have until the new ones are ready.
- **Old Stone** (`oldstone`, hidden): the stone of 4.0 and 4.1 (`PrismTerrain.h`), bit for bit. `PrismTraits::upgradeState` and `upgradePreset` set it for a session or a
  preset file that has no such parameter. A key on the ground changes to the new one and back.
- With a jagged stone a small change of any control can change every later bounce. Shape 0 is the one to automate.

## Tests (`tests/`)
`t_stone` (the stone: closed forms, fine steps, the measurements above, energy, rounding, slices, speed) and `t_fall` (it in the engine: to the sample, ahead or at once,
Old Stone, dials dragged, the dearest block) are 4.2's.
`t_prism` (what Prism adds), `t_core`, `t_more`, `t_terrain`, `t_presets` (from Hailstone; `t_presets cpu` for the speed). All use synthetic
sounds: they show that it does what it says, not that it sounds good.

## Known limits
- Each echo is mono: the input is folded, as in Hailstone.
- Feedback does not carry a surface's ring or the shards of Shatter, only the echoes themselves.
- Preset levels were set by numbers, for tuning by ear.
