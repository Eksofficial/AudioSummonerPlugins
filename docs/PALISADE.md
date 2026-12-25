# Palisade 0.1.0 (2026-12-24)

The design it was planned with, then "As built" at the end, which wins where the two differ.


A row of eight sharpened stakes, each tuned to a note of its own, for the hand percussion that plays between the kick and the snare: congas, bongos,
tabla, talking drum, woodblock, claves, cowbell, agogo, bamboo, kalimba. Struck by hand, or by stones that bounce along the row and make the rhythm
themselves. The fifth machine beside Deadfall, Caltrop, Springald and Testudo. Nothing is sampled. Name and accent colour are proposals.

What it must do that the other four cannot: a **melodic line of strokes** (open, slap, mute, bass, with the hand bending the note), and **rhythms that
come from bouncing stones**. If a feature serves neither, it is left out.

## The sound
Every stake is a set of 6 to 12 ringing modes. The ratios below are the starting points from acoustics; the ear decides after that.

| Material | Modes | Starting ratios | For |
|---|---|---|---|
| Wood | 6 | free bar 1 : 2.76 : 5.40 : 8.93; one control towards a tuned bar, 1 : 4 : 10 | woodblock, clave, log, marimba |
| Hide | 12 | drum skin 1 : 1.59 : 2.14 : 2.30 : 2.65 : 2.92, and the air in the body; "Loaded" pulls them to 1 : 2 : 3 : 4 : 5 | conga, bongo, talking drum; loaded is tabla |
| Iron | 10 | two strong uneven partials (about 1 : 1.5) and a clangorous top | cowbell, agogo, bell |
| Bamboo | 6 | an air column and a thin wall | bamboo, udu, "bonk" |
| Tongue | 5 | clamped bar 1 : 6.27 : 17.5 : 34.4, and an optional buzz | kalimba, tongue drum |
| Circuit | - | two-operator FM with a falling index and pitch | zaps, blips, electronic conga and cowbell |

- **Contact.** Finger, palm, stick, mallet and stone each have a mass and a softness. The push lasts as long as the contact does, so a harder blow is
  brighter without a filter. The place on the stake weighs the modes.
- **Strokes.** Open: a short touch near the edge. Slap: a hard, fast touch at the very edge that stays a moment, so the low modes are choked and the high
  ones speak. Mute: the hand stays. Bass: the palm in the middle, which speaks through the air in the body. On wood, iron and tongue they become
  open, edge, held and flat.
- **Press.** A hand resting on a ringing stake adds loss to the modes under it and tightens the skin: up to 7 semitones on hide, about 1 on
  wood, iron and tongue. The pitch moves while it rings, with no new blow. This is the talking drum and the tabla's low "ge".
- **Rail.** All stakes stand in one rail. A little of each blow reaches the others, which hum if their notes agree.
- Slow things are worked out every 16 samples, blows land on their own sample, dead modes are left out, constants are held in seconds so that every
  sample rate sounds alike: as in Testudo.

### Stage 1 as built
`Source/PalisadeStake.h` (plain C++), `tests/stage1.cpp` (`check`, `strokes <dir>`, `phrases <dir>`). Not in `CMakeLists.txt` yet.
- Hide has 72 modes, not 12: the 26 lowest of a round skin at their true places, and 46 above them for the slap, which was dull without them.
- The note is the open stroke's (the skin's second mode); the lowest mode, about an octave under it, is the bass. A loaded skin sounds its lowest mode.
- A blow is four fingers that land up to a millisecond apart, each a short push with the rub of the skin on it. A stick is one finger, harder.
- A press turns the modes faster without adding energy: at most 0.4 dB louder in the test. The range belongs to the drum (7 conga, 9 tabla, 12 talking drum).
- CPU: see stage 2.

### Stage 2 as built
`Source/PalisadeRow.h` (eight stakes in a rail), the other materials in `PalisadeStake.h`, `tests/stage2.cpp` (`check`, `levels`, `phrases <dir>`), `tests/common.h`.
- Shape is one control with a meaning for each material: a plain or tuned bar, a cowbell or a bell, a tube or a jar, a kalimba or a tongue drum, and for the
  circuit a conga, a cowbell and a zap.
- Edge and flat lean the blow towards the small or the large modes (`kTilt`). Hard materials throw the hand back sooner (`kGives`), so they sound brighter.
- Rail: each stake hears the seven others 16 samples late, scaled by its own loss, so a mode that agrees rises to a tenth of what it hears at the most and
  can only die away. Do not raise `Row::setRail` past 0.2: at 0.3 with twice the coupling, eight equal stakes fed each other and grew.
- Buzz lifts off when the stake moves enough and rattles at each swing. The circuit does not go through the rail's modes (it has none), but is heard by them.
- Everything is worked out in pieces of up to 16 samples on a fixed grid; any block size gives the very same samples.
- CPU, all eight struck eight times a second: about 1 to 4 % of a core, hide the dearest, a mixed row about 2 %.

## The stones
Up to three. Each has a height, a speed and a stake it is flying to.
- It falls, strikes with the speed it really has, loses energy by the material (iron gives much back, hide little) and leaves for the next stake. When it
  has too little left it rattles faster and faster and lies still.
- **Path**: along the row, there and back, by chance to a neighbour, or on one stake.
- **Bounce** is how much each landing keeps. At the top the rail throws the stone back up, and it goes on until it is caught.
- **Snap** puts landings on the project's grid. The next landing is known at every take-off, so Snap changes the *throw* (time in the air = 2 x speed /
  gravity) and never the sound afterwards. What you see stays true.
- Stones have dice of their own, so a take repeats exactly, and an offline render matches what was played.

## The window
A Rite window like the other four (644 x 857, ten dials round a rendered machine, no OpenGL, nothing drawn at rest). Proposed accent: moss green
`#9CC65A`; teal, blue, rose and amber are taken.
- **Left dials, for the chosen stake or all** (Testudo's "Knobs" rule): Tune, Ring, Spot, Body, Level.
- **Right dials, for the row**: Bounce, Rail, Buzz, Drive, Yard.
- **Buttons**: Stake (material), Struck by, Scale, Cast lots. Second row: Stones (0 to 3), Path, Snap, Press.
- **By hand**: tap a stake high or low for the stroke, hold and push to bend it, drag its top to tune it (snaps to the scale), pick up a stone and
  drop it anywhere, catch one in flight. Everything that moves in the picture is what is heard.
- Every stake can be of its own material, so one window can hold two congas, a clave, a cowbell and a kalimba.
- The gear: yard length, width, velocity, takes, vary, volume, lock random, LFE send, and a random amount for every dial.

## Keys
- 36 to 43 the eight stakes, open. 24 to 31 slap, on the same stakes an octave below. 44 mute, 45 bass, 46 drop a stone (all on the stake last struck), 47 catch them all.
- 8 to 11 and 20 to 23 drop a stone on stake 1 to 8 (a marked step in a dragged-out MIDI file uses these).
- From 48 up the stake last struck is played as a melody, up to eight notes at once.
- Pitch wheel, channel pressure and polyphonic aftertouch press the hand on it (the range is set in the gear).

## Patterns
Eight rows of up to 32 steps, with everything the others have (A to D, chance, repeats, MIDI out). Right-click a step for its stroke; Shift-click drops a stone there.

This needs two changes to the kit, and they are the only part that touches the four finished machines:
1. `SkSteps.h` has at most five rows (`kLanes = 5`). It becomes 8. A saved step is numbered row x 32 + step, so old projects should load unchanged; a test has to prove it
   with sessions saved by today's versions.
2. The stroke of a step goes in the page's `row` value, which patterns with rows of voices do not use now.

The Muster shares those pages between plugins, so its shared table changes size and must get a new file name (`table-2.bin`). **Old and new versions of the
machines will then not see each other**, so all five have to be built and installed together, and the four get a new version number.

## In the Muster
A fifth kind, drawn with eight rows in the panel (it scrolls when all five are loaded). Reactions, off until chosen: ducks under the kick; the kick
shakes the row and makes the stones jump; the roof stops the stakes and the stones.

## Checks
- Tuning: every material within 3 cents of its note over its range, at 44.1, 48 and 96 kHz.
- Strokes measurably differ: a slap has less low end and is brighter than an open stroke, a mute is shorter, a bass is lower.
- Press moves the pitch smoothly and never makes the sound louder.
- Stones: energy never grows when Bounce is below the top; snapped landings fall on the grid to the sample; a stone always comes to rest or is caught.
- Random patches: no bad samples, none silent, none over the ceiling. Takes and seeds repeat. Block size changes nothing.
- CPU: aim for under 2 % of a core at 48 kHz with three stones and all eight stakes ringing.
- The four finished machines: every preset bit-identical before and after stage 7.
These numbers can show that it works, not that a conga sounds like a conga. That is what the audio is for.

## Risks
- **The slap** is the hardest sound here; it is mostly the hand's own noise and very fast loss. If the model will not do it, a burst of shaped noise like
  Testudo's palms is added on top.
- **The tabla's bend** needs the partials to stay in tune with each other while they move.
- **Overlap**: Caltrop has six tuned irons and Testudo has hide toms. Palisade should be drier, more tuned and played by strokes; presets that sound like
  theirs are dropped.
- **Stones as a gimmick**: if stage 3 gives no rhythms worth keeping, they shrink to a roll on one stake.

## Left out of the first version
Loading your own sample as a stake, more than eight stakes, microtonal scale files, and rhythm styles that play by themselves.

## To decide
- The name and the accent colour.
- Free or paid. No licence is wired until then.

## As built (0.1.0)
Group `instruments`, workflow `Build Instruments`, Build Set 5, plugin code `Plsd`. No licence is wired.
| File | What |
|---|---|
| `PalisadeStake.h`, `PalisadeRow.h` | a stake, and eight of them in the rail |
| `PalisadeStones.h` | the stones: when and where each lands, on the grid or free |
| `PalisadeYard.h` | the room (eight delay lines, four outputs for the back speakers) and the saturation |
| `PalisadeParams.h` | parameters (seven for each stake, then the row's), 32 presets with patterns, keys, help |
| `PalisadeDsp.h`, `PalisadeRender.h` | the engine for the kit; takes as files |
| `PalisadeEditor.*`, `PalisadeSprites.h`, `Assets/`, `art/` | the window; `art/machine.py` (Blender) and `art/pack.py` make the sheets and `PalisadeSprites.h` |

- **Dials**: Tune, Ring, Spot, Shape, Level for the stakes; Bounce, Rail, Buzz, Drive, Yard for the row. Body moved under the gear, with Throw (how long a stone stays up), Stones fall (when asked, or with every hit) and Press range.
- **Keys**: 36 to 43 open, 24 to 31 slap, 12 to 19 mute, 0 to 7 bass, the same stakes each time (a pattern dragged out as MIDI uses these); 44 mute and 45 bass of the stake struck last; 46 drops the stones, 47 catches them; 8 to 11 and 20 to 23 drop them on stake 1 to 8 (what a marked step is in dragged MIDI); 48 and up play that stake as a melody on eight voices outside the rail.
- **By hand**: the middle of a head is open, its rim slaps, Shift mutes; drag down to press, drag the post to tune (Shift: fine), click the basket to drop or catch, drag a stone on to a stake.
- **Scale** is no parameter: it tunes the eight stakes from the lowest one up, and the button reads the stakes to say which scale they stand in.
- **Snap** counts from the project's beat while it plays, otherwise from the moment the stones were dropped.
- **Shaken by the kick** strikes every stake lightly and gives flying stones more speed.
- **Tests**: `tests/stage1.cpp`, `tests/stage2.cpp`, `tests/palisade_test.cpp` (parts stones, keys, takes, random, steps, surround, cpu, presets). Synthetic, on Linux: about 2 % of a 2.3 GHz core with three stones, 3 to 4 % with all eight struck eight times a second.
- **To tune by ear**: levels of the presets (Dry sticks is about 8 dB quieter than the rest because it is all clicks), how hard the stones hit against the hands, the yard, Buzz.
