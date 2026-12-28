# Puppeteer (moves the knobs of the other plugins)

Group `alternative`, free. 2.0.0 (2026-12-28) rebuilt the window and made the connections survive lost, reloaded and copied plugins; parameters, presets and saved threads are those of 1.x.

## What it does
Put Puppeteer on any track. Every linked plugin in the project, on any track, is in reach. A **connection** (a "thread" in the code and in the saved state) joins one of the 25 sources to one parameter of one plugin, with an amount (-100..100 % of the parameter's range) and, for LFOs and steps, an offset of its own. One source can move many plugins. Puppeteer's own audio passes through untouched.

## Who obeys
Every kit plugin with Traits `kLink = true`, and by hand in their own processors: Matterize, Warband, Masonry, Hollow and Pan71 (the last three through `SkStandaloneLink.h`). Not linked, because there is nothing to move over time or they only send notes: Acolyte, Apothecary, DownmixCheck, QuickSolo71, Scribe, Upmix71.

- **Left out on purpose:** parameters that change a plugin's latency (`kLinkKeepFirst` / `kLinkKeepLast`, `linkSkips`, and `keptBy` in `PuppeteerProcessor.cpp` for the ones the plugins themselves still list), and seeds and once-for-a-track settings. When a plugin gets a new parameter that changes its latency, add it to one of these.
- **More than 384 parameters:** `Traits::linkSkips (i)` picks which ones the bus carries (Cabal: 381 of 615). Without it the first 384 are carried.
- **Once per block, not every 32 samples:** Warband, Masonry, Hollow and Pan71 (a room is rebuilt when its size changes). They pass the block's length to `Target::modulate` so the 8 ms smoothing stays 8 ms.

## Sources
| # | Source | Notes |
|---|---|---|
| 0-7 | Macro 1-8 | 0..1. Automatable in the host: one automation lane moves many plugins. |
| 8-11 | LFO 1-4 | Sine, Triangle, Saw Up/Down, Square, Pulse, Smooth Random, Stepped Random; free (0.01-20 Hz) or synced (8 bars .. 1/32 T, with dotted, triplet, quintuplet and septuplet divisions for polyrhythms); phase; bipolar or unipolar. |
| 12-13 | Steps 1-2 | 16 steps (-100..100 %), length 1-16, glide, free (steps per second) or synced (step length). |
| 14 | Follower | Puppeteer's input level (-60 dBFS = 0, 0 dBFS = 1, plus Gain), attack, release. |
| 15 | Transient | An AD envelope fired by each hit in Puppeteer's input (sensitivity, attack, decay). |
| 16-17 | Random 1-2 | Sample & Hold, Smooth Drift (free or synced), New Each Hit, New Each Play; smoothing; seeded (Lock Randomness repeats it). |
| 18 | Chaos | Lorenz, Rossler (smooth, never repeating), Logistic (stepped); speed, character, smoothing. |
| 19-20 | Math 1-2 | A + B, A - B, A x B, Min, Max, Crossfade, Lag, Quantize, Invert, Rectify, Hold A on B, Scale A; any two sources (the other Math a block late). |
| 21-24 | Listen 1-4 | A signal a linked plugin publishes: In Level and Out Level for every linked plugin, plus its own (Slumber: Echo Level, Fog Level; Aether: Voice Pitch, Transient). |

## The window (2.0)
It reads 1, 2, 3.
- **1 Pick what moves:** all sources by name in four rows (Macros, Shapes, From sound, Chance and math), each with a small live picture and a dot when it moves something. Under it, only the picked source's settings.
- **2 Pick what it moves:** **Connect a knob**, then move any control of any linked plugin; or **Pick from a list** (plugins on the left, a search, their parameters as tiles).
- **3 Set how far:** a line per connection: parameter, plugin and track, amount (drag, or click the number to type), a dot for what it adds right now, the offset (LFOs and steps), X. Right-click for all the way, the other way round, 25 %, remove. The tabs show the picked source or All.
- The plugins in reach stand at the bottom; the gear holds Lock Randomness and Reseed.
- A new Puppeteer opens with LFO 1 picked, because a macro at 0 moves nothing.

## Lost, reloaded and copied plugins
- **Names are saved** (state property `names`), so a plugin that is not loaded stays in the list, in red, with its name. A click moves its connections to another plugin of the same kind.
- **A state loaded into a running plugin** (a DAW preset, a copy and paste) can give it another `linkId`; the connections follow it when it is plainly the same plugin (`followMoved`).
- **A copied Puppeteer** (a duplicated track) would move every knob twice. It holds still and asks: keep the connections or start empty (`findCopy`, `keepCopy`, `clearCopy`; the answer is saved as `copyKept`).

## How the link works (`SkLink.h`, `SkLinkHost.h`)
- One memory-mapped file, `Audio Summoner/Link/bus-3.bin` in the user's application data (`~/Library/Application
  Support` on macOS, `%APPDATA%` on Windows), about 670 KB, mapped by every plugin binary, so it reaches across
  tracks, across plugin binaries and into plugins a host runs in separate processes. It cannot reach into a
  sandboxed host that has its own container.
- Up to 4 Puppeteers and 64 linked plugins at once; up to 24 threads from one Puppeteer into one plugin; the first
  384 parameters of a plugin can be threaded (layout 3; it was 128, then 256).
- Every slot has one writer and a heartbeat; a slot whose heartbeat is 3 s old is free again (a crash leaves
  nothing stuck). A linked plugin's saved `linkId` finds its threads again when the project reopens; a copy of a
  linked plugin (same saved id while the first is alive) gets a new id and no threads.
- The target never changes its host parameters. Each block it reads its threads; its engine gets
  host value + offset (normalised like the host's range, skew included; switches and choices step) every 32 samples
  (once per block in the plugins named above) while a thread moves it, and exactly the host values otherwise. The knobs show the offset (Rite `Node`: an outer
  ring; `Row`: a line under the slider).
- **Timing.** Synced LFOs and steps are worked out in each plugin from its own host position, so they line up
  exactly with the beat and with each other. Free LFOs and steps are pulled gently toward the Puppeteer's phase
  (published with a time stamp each block). Macros, follower, hits, randoms, chaos, math and Listen are published
  every 32 samples, read once per block and followed through an 8 ms smoothing: up to about one block late, depending on the order the
  host processes the tracks. Fine for movement; not for audio-rate effects.
- Threads are saved in the Puppeteer's state (`threads`, `ears` properties), not as parameters: they are not
  automatable and not in Undo. Macros and every source setting are ordinary automatable parameters.

## Tests
All plain C++ on synthetic input: `plugins/alternative/Puppeteer/tests/t_puppeteer.cpp` (ranges, slots, ids, timing, macros, signals, every source, seeds, stale and cleared threads, CPU), `t_linknew.cpp` (instruments and Warband), `plugins/instruments/Cabal/tests/link_test.cpp` (which parameters Cabal carries, no unwritten values).

## Later
- Marks that show the movement on sliders, choices and switches of the moved plugins (only knobs with a ring show it now).
