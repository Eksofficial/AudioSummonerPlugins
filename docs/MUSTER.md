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

- The shared table is `table-2.bin` since Palisade (eight rows). Versions before Deadfall 0.5.1, Caltrop, Springald and Testudo 0.4.1 use the old one and are not seen.

## Tests
`Common/Source/SummonerKit/tests/muster_test.cpp` (parts start, slots, reactions, blocks, table: a make-believe host with any order, block size and delay),
`plugins/instruments/tests/machines_test.cpp` (parts random, rows, slide, muster: the five real engines). The window harness also starts three real
instances, saves a set, changes them and opens it again. All of it on Linux with synthetic timing.

## Ideas for later
Cast lots for all ticked machines at once; Caltrop striking your own sample; other plugins at the table (Cabal has a step pattern of its own).
