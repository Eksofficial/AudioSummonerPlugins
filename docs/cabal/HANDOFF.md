# Cabal: where the work stands (2026-12-24, last stretch before 1.0)

Contract: `docs/CABAL.md` (wins). Brief: `BRIEF.txt`. Coordinates: `COORDS.txt`. Pictures: `pictures/pic-NNN.webp`
(000 main, 001 other tabs, 002 light, 003 engine picker, 004 SPIRITS tabs, 005 shared bar, 006-008 TIES, 009-011 CRYPT, 012-013 filter picker,
014-015 FORCES, 016-018 RITES, 019-021 GRIMOIRE, 022-024 the ten engines, 025-026 panels and states).

## Now (2026-12-24, about 3 pm AST). This section wins over the older ones below
Done and pushed: all engines, ties, filters, effects, gestures, Flight, surround, Cabal FX; six pages in the Rite 2 look, both themes; 160 presets with the analog feel; the rename;
the build lists (`build-instruments`, `build-set-5`), names and descriptions; the manuals (`website/plugins/Cabal.json`, `CabalFX.json`).
Fixed today: two reads past the end of a light buffer (`CabalLight.cpp`, the likely cause of the rare crash while closing), and two locks taken in opposite orders
(`windowUp` replaces `getActiveEditor()`). The thread checker saw no data race.
Left, in order:
1. Flight: the Material buttons and "Drag it out" (being built), then the "Keep sounds as links" menu entry and a few tooltips.
2. The memory-checked clicking run; the preset test and the engine tests from the renamed folder; 30 clicking runs.
   Similar takes 41 s for 163 presets the first time in a session (busy machine): once the Flight job is in, let it listen to two presets at once (`Shop::lookForSimilar` has one job out at a time, the Shop has two
   threads) and keep what it heard on disk (key: the sound's hash and the plugin version), so it waits once and not in every session.
   With it: `HasRestart` in `SkProcessor.h` must ask for a named switch (`static constexpr bool kRestartsInPlace = true;` in Cabal's Dsp), not only for a function called `restart`: Tank has a private one of that name.
   Checked on 2026-12-24: Deadfall and Gurdy compile to the same machine code with and without the kit change; the memory-checked clicking run is clean (66 of 66, no leaks); clang accepts the engine and all window files.
3. CPU with real presets and 16 notes on a quiet machine; frame times (SPIRITS 6.0 / 11.9 ms on a busy machine, target 4 / 10); another kit plugin compiled to prove the `SkProcessor.h` hooks change nothing.
4. All pages drawn in both themes; screenshots into the manuals; the PDFs built.
5. VERSION 1.0.0 for both, `VERSIONS.md`, `CLAUDE.md`, `docs/OPEN_ITEMS.md`; `main`; ONE build (see the end of this file).
Never edit a header while a window build runs: the object files mix and the window crashes. Build from a copy (`git archive`).

## Owner's answers, 2026-12-24, about 1:30 pm AST
- The Rite 2 look of the main page is approved ("Yes"); carry on with the other pages (item 1 below is done: compiled, drawn, 66 clicking checks pass).
- Retire nothing because of Cabal; compare Ashes with Relic once Cabal is out. (Ashes was retired on 2026-12-29 at the owner's word.)
- Conflux: its modulators are NOT wanted. From its effects, only the list below, and only in 1.1.

### Planned for 1.1 (nothing of this in 1.0)
- Proposed 2026-12-24, not yet agreed: a sidechain input on the instrument, so that another track can be its Input layer where the host allows it. Cabal FX stays, for processing a track directly.
- **PS5 controller**: read directly over USB or Bluetooth; sticks, triggers and tilt as sources; touchpad for the mix pad and Flight; buttons for notes, variations and recording; light bar in the
  layer's colour, rumble over USB.
- **From Conflux, written fresh for Cabal's quality and surround** (ideas in `retired/Conflux/Source`):
  - **Resonators**, a new effect on CRYPT: eight tuned bodies (bell, chamber, strings) in a key and scale, rung by hits. Display: rods that light up when struck. (`InvMore.h:328`)
  - **Rend**, a new effect on CRYPT: a two-second buffer that tears, skips, reverses, drops in pitch and scratches. Display: a strip of sound you watch being torn. (`InvTime.h:415`)
  - **Decay** as a Drive type: the curve is damaged by the sound passing through it, until Purify. (`InvCore.h:160`)
  - **Aether** as a Reverb type: a shimmer, each pass of the tail climbs by a fifth or an octave. (`InvMore.h:122`)
  - **The Echo** as a Delay type: repeats that age: they drift in pitch, dull and break up. (`InvCore.h:69`)

## Paused 2026-12-24, 10:36 am AST; resume 1:01 pm AST
1. **Look, in progress (lead).** The owner said the new main page's knobs and panels are too different from the other plugins: follow Rite 2 (`pictures/family-trim-tank.png`,
   `Common/Source/SummonerKit/SkRite2.h`, `SkRite.h` Node). `CabalLook.*`, `CabalColours.h`, `CabalEditor.cpp` are changed for it but NOT COMPILED OR DRAWN YET: flat slate panels with a line,
   ring dials with the number inside, lit outlined pills for what is chosen, old-style lettering for dial names, parchment light theme, corner marks. Next: compile (scratchpad `lead/touch.sh`,
   `nl/run.sh`), draw both themes, fix, show the owner, wait for a yes, then the other pages. The last version that compiled and passed is the commit before this one.
   Frame time was 5.5 to 7 ms against a target of 4 ms on a busy machine: measure again. The lamp, the menu and the Page's `face` calls were not looked at yet.
2. **Presets.** All 160 are in the list; the second 80 have the analog feel. Their helper was stopped mid-check. Left: the six waterphone presets on the final sound (Bow 0, Water 30, Rods 50 through Excite is
   the owner's favourite; at least two built that way), rebalance the presets with drive (Match level changed: 32 differ, Drill Head -3.1 dB), clear the last flags, then the analog feel for the first 80.
3. **Then:** the other pages, the Flight tab in RITES, `cnc::routable(c)` for matrix targets, a `flight.input` toggle in FX, the 13th lock `gFlight` in GRIMOIRE, CPU with many notes, the rename, QA, manual, registration,
   `main`, one build.

## Decided on 2026-12-24
- The name is Cabal, and Cabal FX. Still to do, in one commit once no helper is editing: folders, targets, classes, plugin codes, state tags, user folders, docs. Nothing was released, so no old name has to load.
- The waterphone is settled (`docs/CABAL.md`). Caltrop, Springald and Testudo went into a build of their own; Springald and Testudo built, Caltrop is being fixed in another chat. The last build is for Cabal and Cabal FX only, plus whatever is new and never built by then.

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
| CPU, CPU limit, frequency shifter | done: 35 to 45 % less CPU, full scene 68.5 to 40.7 % on a 2.3 GHz server; the comparison with 93e70a8 stays under -80 dBFS except at 100 % resonance | in the final QA measure 16 notes of the full scene (goal under 60 % on a desktop; about 108 % expected here). If too heavy: filter two notes at once in `Voice::render` |
| Saving, sound import, undo, A/B, user presets, MIDI learn | done; 46 checks pass, sanitizers clean | a learned controller acts from the start of its audio block; nothing was tried in a DAW, on Windows or on macOS |
| Window round 2 | done: layout, light theme, animation; mouse and keyboard script 66 of 66 | SPIRITS with Relic open draws in 4.6 / 12.4 ms (budget 4 / 10); most light tabs were not looked at; page fades not timed |
| Eleventh engine (Legion, 40 models) | done, tests pass; notices in `Source/legion/NOTICE.txt` | the manual must list the authors; uneven levels: Byte music, Droplets, Talker, Brass; `Source/legion/` has two hand edits, do not generate it again |
| Similar, Cross, Randomise, variation sets, render, capture, slices to layers | done; vary_test, render_test, state_test pass | Cross lacks Swap; Steps lanes do not drag as MIDI; measure Similar with all presets; not checked: dragging into a host, folder chooser, slices over keys, AIFF and FLAC output |
| Surround panel, Cabal FX | done; surround_test, input_test 1 to 5 and the older tests pass | run core_test alone: one timing check fails on a busy machine. Not tried: quad, 5.0 and mono on FX; CabalFX/plugin.cmake compiled through CMake; contrast of the Input colour |
| Presets, first 80 (impacts, whooshes, creatures, machines, weapons, 6 interface) | done, presets_test has no flags | least sure: Pressure Burst, Thunder Step, Wet Blow, Coffin Lid, Blade Pass, Tide Mill, Small Devil, Hungry Door, Bone Launcher, Ember Drake; the format is explained at the top of `CabalPresets.h` |
| Presets, second 80 | started 2026-12-24 | magic, ambiences, risers and falls, textures, 6 interface, drones, pads, basses, keys and plucks |
| Living displays (`CabalLight.*`) | step one done: SPIRITS and TIES | the owner sees them now; to do: TIES 5.6 to 7.4 ms at 100 % on a busy machine (budget 4), Codex's land is too flat and has a seam, Breath, Idol and Two shapes are the plainest; then CRYPT, FORCES, RITES, GRIMOIRE. Edit PageSpirits.cpp directly |
| Owner's note on the presets | "a lot of the presets are missing an analog feel" | second 80: being made with it; then revise the first 80 (41 % of their layers are Legion, Drift is used in 3 lines) and fix what the engine itself lacks |
| The new look | SPIRITS started 2026-12-24 | "The new look" in `docs/CABAL.md`; old-style lettering stays for the titles |
| Waterphone source ("Water rods", model 41) and the Analog control (`g_analog`) | done and tested; at 0 % the old sounds are bit-identical | the window needs an Analog dial beside Drift and one Physical heading in the model menu; six Water rods presets; CabalFX has them too |
| Flight, the motion page | the sound engine is done (`CabalFlight.h`, flight_test, old sounds bit-identical); the page is to build after the displays | also open: Render must use the flight's length and write the hit as a marker; variation sets and Randomise leave Flight alone; the Cabal FX Input does not fly |
| For the final QA | matrix routes to the settings of Random and Steps do nothing; Drive's match level is off on peaky sounds; preset descriptions are not shown on any page; 16-note CPU | |
`window-build/` holds the harness that builds, draws and clicks through the window (`run.sh <workdir>`).
The owner trusts our judgment on layout, and wants pictures of the fixes. Then: the eleventh engine, Similar, Cross, Randomise, variation sets, slicing controls, surround, Cabal FX, presets, QA, manual.

## Plan change, agreed 2026-12-23
Sound design first: see "Sound design" in `docs/CABAL.md` (gestures, variation sets, record and slice, 160 presets, simpler chords and arpeggiator).
The owner also asked for lower usage: one or two developers at a time, tests at milestones.

Order from here: the window's six pages as pictures (the owner wants to see them soon), gesture engine, the eleventh engine, animated displays,
variations and slicing, presets, QA, manual, registration.

## What the owner asked for at the end (2026-12-23)
When Cabal is done: push to `main`, and start a GitHub build of Cabal and of every other plugin created that day that was never built.
Candidates by date: Caltrop, Deadfall, AshesFX, Hailstone, Tank, Forsaken, Gradient (Chisel is only a rename of Reckoner). Check each against the past
runs and artifacts before starting; use `Build Selected`.
