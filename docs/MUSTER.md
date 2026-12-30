# The Muster (working name)
Deadfall, Caltrop, Springald, Testudo and Palisade stay five plugins, but they find each other in a project and play together. The button **Muster** in each
window opens a panel with a row for every machine that is loaded. Files: `SkMuster.h` (plain C++, the engine side), `SkMusterHost.h` (the shared file, the
session, sets), `SkMusterUI.h` (the button and the panel), hooks in `SkProcessor.h` (Traits `kMuster`, `kMusterShared`). Opt-in: no other plugin has it.

## What it does
- **Together**: Play in one window starts every ticked machine on the same sample, stop stops them all; A to D change over at the same bar in all of them.
  Each keeps its own length and step size. When the project plays, they follow its position. A machine loaded later falls in.
- **The panel**: ticked in or not, the steps of every row (click or drag them), length and step size, level, mute, solo, and five dials that move Volume,
  Drive, Yard, Width and Swing in every ticked machine from where each one is.
- **Reactions**, all off until chosen: *Ducks under the kick* and *Comes back in* (all but Deadfall), *Shaken by the kick* (Caltrop's loose
  things rattle, about 16 dB under a hit at 100 %; Palisade's stakes sound lightly and its stones jump), *The roof stops it* (all but Testudo).
- **Groups**: the plugins of one host process belong together ("This project"). Groups 1 to 8 are for hosts that run plugins apart, or to keep two open
  projects apart. The choice, the tick, mute and the reactions are saved with the session (`muster` in the state).
- **A set** (`.muster`, XML): the state of every ticked machine. Opening one matches machines by kind, in order; what is not loaded is left out and said.

## How exact
- With the host playing, everything follows the host's position: exact at any block size, also after a jump.
- With Play, the plugins share no clock. `Side::Sync` compares block counts with the time of day and takes the answer most of 16 rounds agree on; the
  start waits 60 ms or four blocks, and longer when a weight in Deadfall has to fall first. It is exact as long as a host asks every plugin for its block
  within half a block's time; a host under very heavy load, or one that runs tracks ahead of time while stopped, can be one block off.
- Reactions to a **pattern** are exact to the sample: the listener runs the same pattern (`Shadow`), with its chance, repeats and changes. The roof is seen
  6 ms ahead, so what rings has faded when it falls and a hit on that very sample is heard whole.
- Reactions to **MIDI** are heard of in the same block or the next: up to a block late. A machine that plays a key of its own within 30 ms is not stopped.
- Chance is worked out from the place in the song and how often the host has looped since playback began.

- The shared table is `table-3.bin` (the lock and the order line). Versions before Deadfall 0.8.0, Caltrop, Springald and Testudo 0.6.0 and Palisade 0.3.0 use another one and are not seen: update all five together.

## The dice
`SkRoll.h` holds what all agree on (from one seed: key, scale, rhythm style, length, swing) and the common ways to lay steps and move controls; each
machine's `XxxRoll.h` holds its lots (also what Cast lots draws) and its `roll()`, reached through `Traits::rollDice`, so it works with the windows
closed. Orders `oRoll` and `oBack`; a locked or unticked machine forgets its Undo. Never rolled: Volume, Width, output settings. Caltrop's rows 2 and 3 keep
their sounds. The dice's Undo is one step; loading a preset or a project forgets it. Test: `tests/roll_test.cpp` (one machine at a time, or `songs`).

## Undo of the steps
The history (60 steps) lives in `steps::Pattern`, so the strip, the dice, a song and the panel (`oMark`, once for each gesture) share it; a loaded project or
set forgets it.

## A preset brings its pattern (2026-12-30)
Opt-in, `Traits::presetPattern` (`SkProcessor.h`; all five have it). Choosing a preset, in the window or from the host, writes its steps over the pattern on
show (A to D), with its key, scale, length and swing. The other three letters, Host and Play stay, and while it plays it goes on at its place in the bar.
- **Undo** (the strip's Edit menu) brings the player's own pattern back and leaves the new sound on. Presets looked through without touching the steps add
  nothing to it, so one Undo is enough after any number of them.
- **The user's own presets** keep all four patterns (`steps` in the file). One saved before this leaves the patterns as they are. Caltrop's rows 2 and 3 keep
  their sounds and Springald its drawn waves.
- **A project** opens with the pattern it was saved with. **Songs** write their own steps after the preset, as before. **The dice** and Cast lots choose no preset.
- Test: `plugins/instruments/tests/preset_pattern_test.sh`, the real processors and windows on Linux.

## Songs and the order line
`SkSongs.h` holds the twenty-four songs, the last eight medieval (a preset by name and patterns A to D for each machine, key, scale, swing, tempo, order; a bar of
twelve letters is in 1/8 triplets, for 12/8; new songs go at the end, because a song is asked for by its number); each machine's `playSong`
(in `XxxRoll.h`, `Traits::playSong`) writes its part, after the processor has loaded the preset. Order `oSong`; the dice's Undo takes it back, and the
order line with it (each machine is told the old line first, `oWas`, so any window can put it back). The last machine to leave a group clears its order line. Caltrop's rows 2 and 3 keep their own sounds. The order line lives in the shared table (`Group::ordered` is bars a section, 0 off),
is kept by every machine as `musterLine` and is applied on the audio thread (`Side::begin`): the pattern of the section is taken at once and the next one
is armed for its exact quarter note. While it is on and playing it overrides A to D by hand. In a jump of the host's position across a bar line, with
sections longer than a bar, one block could change early. The tempo of a song is only shown.

## Tests
`Common/Source/SummonerKit/tests/muster_test.cpp` (parts start, slots, order, reactions, blocks, table: a make-believe host with any order, block size and delay),
`plugins/instruments/tests/machines_test.cpp` (parts random, rows, slide, muster: the five real engines). The window harness also starts three real
instances, saves a set, changes them and opens it again. All of it on Linux with synthetic timing.

## Ideas for later
Caltrop striking your own sample; other plugins at the table (Cabal has a step pattern of its own).
