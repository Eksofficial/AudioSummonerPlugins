# Handoff: DSP and bug audit of every plugin (kit plugins and standalones)

Written 2026-11-27 from a session that audited the 20 Book plugins and rebuilt Vessel's window. Start a fresh session in this repo and give it this file. Do the work in the order below. Follow `CLAUDE.md` (version bump plus a `VERSIONS.md` line per change, kit changes opt-in, commit trailers, no GitHub builds unless asked in that request, keep answers short).

## Where things stand

- `main` has the non-visual clean fixes for the 20 audited kit plugins (commit `41d8a8a`: `kSnapToggles` and `kSanitizeInput` Traits lines, safety and engine fixes) and Vessel 1.24.0 (4x oversampled Heat, click-free automation, toggle restore, skipped never-moved EQ bands).
- Branch `claude/vessel-w` (pushed, HEAD `b1f5569`) has Vessel 1.31.0, the window rebuilt to layout W (editor only, no DSP). It is not merged. Ask before touching `main`. A stop hook keeps claiming this branch has unpushed commits: it is wrong, check with `git ls-remote --heads origin claude/vessel-w`.
- `claude/vessel-presets` is unmerged (the user is listening to it). Leave it.
- Visual work (arc card colours, glass, glow) is done for Castbound, Beastiary, Farcall, Siegecraft and Vessel only. The user said to hold the visuals for the rest. This handoff is DSP and bugs only.
- Everything below was measured on synthetic signals. Nothing was heard. Say so when a number comes from a synthetic test.

## Tools

| Need | How |
|---|---|
| Build a kit plugin VST3 plus host test | `tools/plugin-verify/build.sh <Name> [...]` (`NOHOST=1` for VST3 only; `FETCHCONTENT_SOURCE_DIR_JUCE=/path/to/JUCE` to reuse a JUCE checkout; a few minutes). Output in `build-verify/build/`. |
| Host test (state round trip, whole-step toggles, NaN/Inf input) | `build-verify/build/HostTest_<Name>_artefacts/Release/HostTest_<Name>`; source `tools/vessel-verify/host_test.cpp` (also `--shot FILE.png scale sizeFactor [dump.json]` to draw the real editor under `xvfb-run`; `SHOT_PLAY`, `SHOT_SET`, `SHOT_COMMAND` env vars) |
| pluginval 10 | `pluginval --strictness-level 10 --validate-in-process --output-dir DIR <Name>.vst3` under `xvfb-run -a`. Run Castbound ten times, not once: its failure is intermittent. |
| UI layout check | `tools/vessel-verify/ui_check.py` with a `--shot ... dump.json` |
| Offline engine test (no JUCE) | `g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/<group>/<Plugin>/Source plugins/<group>/<Plugin>/tests/<test>.cpp` |
| Click scan and golden renders | Stage A used scripts that lived in a session scratchpad (a per-plugin render, a parameter-jump click scan and golden diffs). They are not in the repo and may be gone. Rebuild a small harness rather than assume they exist, and commit it under `tools/` so it survives. |

## Standing rule for every fix

1. Fix one plugin at a time. Offline engine test first, then the VST3 and host test, then pluginval 10.
2. A fix that changes steady-state sound changes the golden render. Say which presets moved and by how much, and bump the version accordingly.
3. Report per plugin: what was broken, evidence before and after, what was not fixed and why.

## Work list

### 1. Castbound crash (do first)
pluginval 10 segfaults in "Fuzz parameters" in about 1 of 3 runs. Run it ten times to find the failing step, build with debug symbols for a backtrace. Likely a race between a parameter change and a cast in flight (check anything the audio thread reads that the message thread resizes or frees).

### 2. Engine clicks (measured as the largest jump in output when one parameter is changed mid-signal)
- **Beastiary:** Reaction Spread 22x, Pack Size 14x. Fade creatures in and out when the count changes, glide per-creature delays over about 60 ms. Steady state must not change; confirm with the golden diff.
- **Siegecraft:** Reverb Decay 4.7x, Dry 2.6x. Ramp the decay change and the dry gain. The scan needed a synthetic sound bank, so re-measure with a real folder of sounds if one is available.
- **Farcall:** Barrier 2.2x, Opening 2.2x, Go 2.1x. Ramp the barrier filter and opening change over about 30 ms.

### 3. Conditional controls that read "no change"
Confirm each is only audible when its parent is on, then grey it out when the parent is off so it never looks live:
Beastiary (Fly-by Time, Fly-by Path, Charge Cue), Farcall (Closest in Pass By, Barrier Body behind a barrier, Haunt Weather with a haunting), Castbound (Curve, Target Distance, Impact, Flight Time, Projectile: time a cast so each stage is active at the jump, then re-measure), Siegecraft (3 controls tied to the route or a loaded bank). Also delete the unused `rmsOf` helper at `FarcallEditor.cpp:275`.

### 4. Click items that need the user's decision (do not change sound without asking)
Cataclysm Top Cut and Type, Reaver swing path, Dwindling Mode, Changeling Look-ahead, Exorcist Listen, Liturgy Crush, Gauntlet Filter Type. For each, list what the click is, the cheapest fix (a ramp or crossfade) and what it costs in latency or sound, then ask.

### 5. Stage B batch 2, not started
Cataclysm, Reaver, Dwindling, Shellshock: run the same Stage A scan (NaN/Inf input, click scan, host test, pluginval 10, warnings) and fix what it finds, same as batch 1.

### 6. Re-verify on current `main` (nothing in this session re-ran these)
- NaN/Inf input across all 20 kit plugins (host test check 3). Expectation: all pass after `kSanitizeInput`; confirm.
- pluginval 10 on every kit plugin that has a VST3 build.
- Vessel 1.31.0: pluginval 10, `ui_check.py`, and a minimum-size render (`--shot ... 0.7`).

### 7. Standalones (not audited at all)
Apothecary, DownmixCheck, Hollow, Loudmark, Masonry, Matterize, Pan71, QuickSolo71, Scribe, Upmix71, Warband. They do not use the kit (see `CLAUDE.md`), so `kSnapToggles` and `kSanitizeInput` do not apply: look for the same classes of fault by hand.
- Output finite after a NaN and an Inf input sample; add a sanitise step at the input if not.
- Discrete parameters and toggles restore through `setStateInformation` (whole steps, state round trip).
- Parameter changes mid-signal (click scan), bypass and preset-switch clicks. Warband already has a polish pass on offer for exactly this (smoothing, click-free bypass and preset switches); it was not started and Warband's art must stay as it is.
- Compiler warnings in their own files, and pluginval 10 where a VST3 build exists.
- Check how each is built (some are not in `tools/plugin-verify/CMakeLists.txt`); extend the harness rather than build ad hoc.
Report them as a table first (fault, evidence), then fix in the same one-at-a-time order.

## Do not

- Merge `claude/vessel-w` or `claude/vessel-presets`, or push to `main`, without the user saying so (a cloud session may be limited to its own `claude/...` branch).
- Start GitHub workflow builds.
- Restyle any window.
- Describe a synthetic-signal result as proof for real material.
