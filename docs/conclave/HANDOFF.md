# Conclave: where the work stands (paused 2026-12-23, about 6 pm AST)

Contract: `docs/CONCLAVE.md` (wins). Brief: `BRIEF.txt`. Coordinates: `COORDS.txt`. Pictures: `pictures/pic-NNN.webp`
(000 main, 001 other tabs, 002 light, 003 engine picker, 004 SPIRITS tabs, 005 shared bar, 006-008 TIES, 009-011 CRYPT, 012-013 filter picker,
014-015 FORCES, 016-018 RITES, 019-021 GRIMOIRE, 022-024 the ten engines, 025-026 panels and states).

## How to work (the owner, 2026-12-23: the full 1.0, nothing cut, but more efficient)
- One helper at a time, a fresh one for each job, ended when the job is done. Do not resume the long-running helpers from the first day. A helper whose history
  gets long writes a short handover here and a new one goes on.
- Brief a helper with only the files and the sections it needs. This file is the status file: keep it short and current, and read it instead of the history.
- Few, larger edits; short command output. During a job run only the tests of what changed; run everything and draw all pages once, at the end of a stage.
- The lead checks a job once, at its end; commit and push after each one. Same quality and scope as agreed.

## Where it stands (second pause, 2026-12-23, about 11:15 pm AST)
Accepted, tested by the lead, in the commits before the pause: ten engines, ties, voices, filters (24), modulation, players, effects, gestures; the first window.
The pause commit holds three unfinished jobs. The engine headers compile together; the window was not built again; none of it is reviewed or tested by the lead:
| Job | Done so far | Next |
|---|---|---|
| CPU (engines, voice, filters, `ConclaveSimd.h`) and the frequency shifter | edits in most Spirit*.h and in Voice, Dsp, Ties, Mod, Filters | Relic: go back to skipping noise bands in groups of eight, or the noise differs; compare every engine with commit 93e70a8 (difference under -80 dBFS); finish `uCpuLimit`; the shifter (docs/CONCLAVE.md); all engine tests; a before, after, goal table |
| Saving, sound import, undo, A/B, user presets, MIDI learn | `ConclaveStateText.h`, `ConclaveStore.h`, `ConclaveProcessor.*`, `tests/state_test.cpp`; its developer saw all its tests pass | memory checks, a look at the window with the new controls, MIDI learn if missing, learned controllers in offline renders |
| Window round 2 | layout fixes begun | the four fixes (tie tags, text at box edges, lower macro row, FORCES with few rows), mouse and keyboard test (Xvfb without a window manager gives a harmless X error: ignore it in the test), light theme, animation depth, frame times |
`window-build/` holds the scripts that build and draw the window; their paths point at the old scratch folder.
The owner trusts our judgment on layout, and wants pictures of the fixes. Then: the eleventh engine, Similar, Cross, Randomise, variation sets, slicing controls, surround, Conclave FX, presets, QA, manual.

## Plan change, agreed 2026-12-23
Sound design first: see "Sound design" in `docs/CONCLAVE.md` (gestures, variation sets, record and slice, 160 presets, simpler chords and arpeggiator).
The owner also asked for lower usage: one or two developers at a time, tests at milestones.

Order from here: the window's six pages as pictures (the owner wants to see them soon), gesture engine, the eleventh engine, animated displays,
variations and slicing, presets, QA, manual, registration.

## What the owner asked for at the end (2026-12-23)
When Conclave is done: push to `main`, and start a GitHub build of Conclave and of every other plugin created that day that was never built.
Candidates by date: Caltrop, Deadfall, AshesFX, Hailstone, Tank, Forsaken, Gradient (Chisel is only a rename of Reckoner). Check each against the past
runs and artifacts before starting; use `Build Selected`.
