# Atlas CPU: handoff (2026-12-22)

## Goal
Lower Atlas's CPU, above all at 96 kHz with many sources and Coupling, Tail Position and Routes on. Target from before: worst block under 50 % of real time at 96 kHz (not met).

## Rules from the owner
- Do **not** run the reverb at half rate (48 kHz inside a 96 kHz host): ruled out.
- A lighter reverb for rooms you are not standing in was "maybe"; not done.
- Every change so far is bit-identical. Ask before changing the sound.
- `CLAUDE.md` rules apply: bump `VERSION` and `VERSIONS.md`, no GitHub builds unless asked, ask before coding when asked for ideas.
- Hollow (`plugins/standalones/Hollow/Source/HollowDsp.h`) is its own plugin and Atlas includes it: a change there changes both.

## Done
- Atlas 1.21.0: per-room surface tables, image hash, voice caches (total instructions -17 %).
- Hollow 1.22.1 / Atlas 1.21.1: Hollow's line filters, Hadamard and speaker taps in SSE2/NEON. Hollow about 30 % faster.
- Atlas 1.23.1: voice smoothing and panning in SSE2/NEON. About 3 to 5 %.
- Note: another session released Atlas 1.22.0 and 1.23.0 the same day (Coupling now carries the sound, not noise; objects absorb the tail; new main screen). Check `git log origin/main` before starting.

## Where the time goes (cycle counters, 96 kHz; measured just before Atlas 1.22.0, so the all-three column may have moved)
| | heavy | heavy, all three on |
|---|---|---|
| per-voice loop in `processMulti` | 61 % | 45 % |
| Hollow reverbs (`process`) | 22 % | 41 % |
| `control()` | 11 % | 8 % |
| speaker render | 1 % | 1 % |

About 145 to 150 voices are sounding in these scenes. Each costs about 60 cycles a sample: two ring reads (cubic, double), two one-poles, four smoothers, a pan to every speaker.

## Ideas not tried
1. **Fewer voices** (likely the biggest): drop or merge echoes far below the direct sound. Changes the sound; needs a threshold the owner can judge, perhaps a Quality switch.
2. **Voices four or eight at a time** (struct of arrays). With doubles, SSE2 only does two; floats or AVX would do more but floats are not bit-identical and AVX needs a runtime check.
3. **Smooth gains and pans at control rate**, interpolating per sample or skipping voices that have arrived. Small sound change.
4. **Lighter reverb for other rooms** (8 lines, not 16): perhaps 5 to 8 % with all three on. Estimate, not measured.
5. **Coupled rooms fall asleep sooner** (-90 dB, not -120 dB; `AtlasDsp.h`, the `1.0e-6` test in the coupling loop). Helps tails only.
6. **Split rooms' reverbs across blocks or threads**: lowers peaks, not the total; threads are risky in a plugin.

## Measuring
```
g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Atlas/Source plugins/alternative/Atlas/tests/atlas_cpu.cpp -DATL_HAVE_ROOMS2=1 -o /tmp/acpu
/tmp/acpu 96000 512 6 heavy        # also heavyall3, and 48000
```
Single runs on a cloud machine swing by 30 % or more (one build gave 82 % and 136 % worst). Run old and new alternately, at least seven times, and compare best and median.

Best / median of 7, before today's two SIMD changes and after:

| | mean before | mean after | worst before | worst after |
|---|---|---|---|---|
| 48 kHz heavy | 24.9 / 25.7 | 23.1 / 23.6 | 27.5 / 31.3 | 25.7 / 26.8 |
| 96 kHz heavy | 52.7 / 53.7 | 48.6 / 49.0 | 62.7 / 69.6 | 56.3 / 59.5 |
| 96 kHz heavy, all three | 80.5 / 81.6 | 70.4 / 71.6 | 91.8 / 97.0 | 79.5 / 88.3 |

This table is from before Atlas 1.22.0. On 1.23.1 (3 runs): heavy mean 46 to 47 %, worst 49 to 52 %; all three mean 69 to 72 %, worst 77 to 89 %. So it does not overrun on this machine; earlier single-run figures above 100 % were mostly the machine.

## Checking the sound did not change
```
g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Atlas/Source plugins/alternative/Atlas/tests/atlas_dump.cpp -o /tmp/adump
mkdir /tmp/before /tmp/after
/tmp/adump /tmp/before 3 2 96000          # mode 0 stereo, 1 binaural, 2 5.1, 3 7.1; ATL_ANIM=1 moves doors and sources
# change, rebuild, render into /tmp/after
python3 -I plugins/alternative/Atlas/tests/atlas_cmp.py /tmp/before /tmp/after   # wants "identical: 52"
```
Tests: `atlas_test`, `atlas_regress`, `atlas_rooms2`, `atlas_plugin_test` (same folder, same flags, add `-lpthread`); Hollow's in `plugins/standalones/Hollow/tests/` (also `-I Common/Source`). All pass at 1.23.1 / 1.22.1, with `ray_test`. Everything is synthetic; nothing was run in a DAW or on ARM.
