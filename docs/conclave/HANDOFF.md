# Conclave: where the work stands (paused 2026-12-23, about 6 pm AST)

Contract: `docs/CONCLAVE.md` (wins). Brief: `BRIEF.txt`. Coordinates: `COORDS.txt`. Pictures: `pictures/pic-NNN.webp`
(000 main, 001 other tabs, 002 light, 003 engine picker, 004 SPIRITS tabs, 005 shared bar, 006-008 TIES, 009-011 CRYPT, 012-013 filter picker,
014-015 FORCES, 016-018 RITES, 019-021 GRIMOIRE, 022-024 the ten engines, 025-026 panels and states).

## Written; developers were stopped mid-edit, everything compiles, the last edits are untested and unreviewed
| Part | State | Next |
|---|---|---|
| Iron, plucked, reed, lips | pass the lead's rerun | rerun after the dial change below |
| Bowed, flute | FAIL pitch and level: engines still read the old dial units | read `kBowedSrc` (cm/s, rosin), `kLipsSrc` (Mute), `kFluteSrc` (0.4 kPa normal); even bowed level over every semitone; smooth instant jumps |
| Codex, Flame, Idol, Witness | pass, except Witness robin (test does not count `NoteInfo::turn`; check "random" too) and Idol FM-tie aliasing (-56 dB at worst, goal -70) | Codex second warp amount = opt[6], Flame fine = opt[6..9], `codexTable` / `witnessAux`; edits had begun in SpiritIdol.h |
| Relic, Dust, Choir | written, no final report | run `spirit_spectral_test`, finish, report |
| Voices, ties, Dsp | written, no final report | finish; interleaved modulation ticks were being added; `mode` for bowed; `turn`; `allNotesOff()`; the 600 engine pairs, 5,000 random tables, block sizes |
| Filters, modulation, players | their developer reports passes; not rerun by the lead | `Row::engine`, `Row::shared`; note-off never delayed past the next note-on (a new test's expected count was being fixed) |
| Effects | their developer reports passes; not rerun by the lead | rerun |
| Processor, window | no code yet | the whole of stage 5 |

## Then
Independent QA of every module; SPIRITS and TIES, then CRYPT, FORCES, RITES, GRIMOIRE; capture, render, surround, Conclave FX; 240 presets; manual,
descriptions, VST3 categories, names, `VERSIONS.md` row, CMakeLists, workflows (dispatch only). Tie clips to the owner as early as possible:
they are written by `ties_test` / `core_test`. Compile another kit plugin once, to prove the two opt-in hooks in SkProcessor.h change nothing.

## Plan change, agreed 2026-12-23
Sound design first: see "Sound design" in `docs/CONCLAVE.md` (gestures, variation sets, record and slice, 160 presets, simpler chords and arpeggiator).
The owner also asked for lower usage: one or two developers at a time, tests at milestones.

Order from here: the window's six pages as pictures (the owner wants to see them soon), gesture engine, the eleventh engine, animated displays,
variations and slicing, presets, QA, manual, registration.

## What the owner asked for at the end (2026-12-23)
When Conclave is done: push to `main`, and start a GitHub build of Conclave and of every other plugin created that day that was never built.
Candidates by date: Caltrop, Deadfall, AshesFX, Hailstone, Tank, Forsaken, Gradient (Chisel is only a rename of Reckoner). Check each against the past
runs and artifacts before starting; use `Build Selected`.
