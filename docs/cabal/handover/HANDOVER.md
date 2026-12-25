# Cabal 1.3.0: handover (2026-12-25)

Work stopped here so another session can take over. Branch `claude/awesome-keller-x75dpm`; `main` has none of it.
Nothing was built on GitHub. The owner asked for: the whole plan in `../AUDIT_2026-12-25.md`, the "One Screen" design
(`../onescreen/`, `../modules/`), screenshots, then a push to `main`. Old saved sessions need not load.

## Done
- Output stage: layers can start at their delay, bass-safe limiter, clipper, Epic and Bass with their detail controls
  (`CabalEpic.h`, `tests/epic_test.cpp`). Legion has a low-pass gate and Blend.
- Engine toys and effect toys, all 21, drawn live (`CabalToys.h`, `tests/toys_test.cpp`; `engine_toys.webp`, `effect_toys.webp`).
  The effect toys' last comparison against `fx.py` was cut off.
- 210 source and effect presets: data and loader (`CabalModules.h`, `CabalModuleData.h`, made by `../modules/gen.py`,
  `tests/modules_test.cpp`: all 210 load and render).

## Unfinished
- **Window** (`PageMain.cpp`, `CabalEditor.*`, `CabalLook.*`): compiles; Main in `main_light.webp`, `main_dark.webp`.
  Seen in the shots: modulation chips overlap the selected layer's knob labels (the harness reports 8 overlaps), the HIT
  flag sits on START at frame 0, the take tiles are blank, the footer says v1.2.0 (the harness was configured before the
  bump). Code is there for the In Game monitors, export lists, module preset menus and saving; none of it was exercised
  or reviewed. The other six pages were not looked at in the new style.
- **Main presets** (`CabalPresets*.h`): the rebuild was stopped partway, every list is changed to some degree and none was
  signed off. Levels need a full `presets_test -calibrate` pass. Brief: `../REBUILD_BRIEF.md` (its paths to a built test
  program are dead: build `tests/presets_test.cpp`).
- **Composer** (`CabalCompose.h`, `tests/compose_test.cpp`): the test passes (0 failures); the taste of its sounds and the
  examples WAV were not reviewed. A Compose button is on Main.
- Docs: the `VERSIONS.md` 1.3.0 entry still describes the dropped CUE page; `docs/CABAL.md`, the manual
  (`website/plugins/Cabal.json`) and the CLAUDE.md open item need the new window, toys, composer and module presets.
  Delete `../RESUME_2026-12-25.md` (stale) and `../REBUILD_BRIEF.md` when done.

## Test
From `plugins/instruments/Cabal`:

    g++ -std=c++17 -O2 -I ../../../Common/Source/SummonerKit -I Source -I ../Ashes/Source -I ../Gurdy/Source -I ../Forged/Source tests/<x>.cpp -lpthread

Passing on this snapshot: core, epic, modules, compose, toys, ties, fx, play. `presets_test` did not finish a full run within
10 minutes on 4 cores, so the main presets are unmeasured. The other tests were not rerun; `state_test` needs JUCE.

## Window screenshots
`harness/run.sh <workdir>` (or `tools/screenshots`). Without a window manager JUCE stops with `BadAtom`; `harness/atoms.py`
creates the atoms first.
