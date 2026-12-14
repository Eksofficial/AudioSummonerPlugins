# Puppeteer (modulation for the other kit plugins)

Group `alternative`, free, Grand Hand (frame 3, book 4). Version 1.0.0 (2026-11-18): engine and link tested
offline on synthetic input; editor not compiled (no JUCE here); not auditioned.

## What it does
Put Puppeteer on any track. Every linked kit plugin in the project (on any track) shows up on its plate. A
**thread** joins one of Puppeteer's 25 sources to one parameter of one linked plugin, with an amount (-100..100 %
of the parameter's range) and, for LFOs and steps, a phase offset of its own. Many threads can come from one
source, so one LFO or macro moves several plugins at once. Puppeteer's own audio passes through untouched.

Linked now (Traits `kLink = true`): **Slumber**, **Aether**, and every plugin whose window carries a Book (2026-11-19): Coven, Exorcist, Herald, Masquerade, Vessel, Whorl, Beastiary, Siegecraft, Castbound, Gauntlet, Lich, Portal, Legion, Harbinger, Liturgy, Farcall, Reaver, Conjure; and (2026-11-19) the rest of `alternative`: Augur, Canopy, Conflux, Leviathan, Revenant; then Cantrips II and III (Changeling, Congregation, Corruption, Grindstone, ONO, Ouroboros, Penrose, Tongues, Wayfarer, Bell of Silence, Temper and Aeolus, Plate, Quarrel, Rift, Shroom, Undercroft, Visage), Loot, and Matterize (own code, linked by hand in its processor; no knob ring yet). Up to 384 parameters per plugin (bus layout 3; Conflux has 354). Adding a plugin is one line in its Traits
(plus, optionally, two signals in its Dsp).

Also linked (2026-12-14, Puppeteer 1.8.0): Carrion, Forged, Gurdy, Pestilence (kit `kLink`) and Warband (by hand, `WarbandProcessor.cpp`; its values move once per block). Not linked: Apothecary, Hollow, Masonry, Pan71, QuickSolo71, Upmix71, DownmixCheck, Scribe. Test for the instruments: `tests/t_linknew.cpp`.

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

## The window (Grand Hand)
- **Plate**: the 25 sources as chips (a live bar each, a bead per thread; click to choose), the linked plugins
  (track name and colour when the host gives them) with gold threads from the chosen source, a bead running
  along each. Click a plugin to add a thread from the chosen source to one of its parameters. Gear: Lock
  Randomness, RESEED and a note on how the link works.
- **I THE HANDS**: the eight macros (drag; double-click = 0; a click chooses the macro).
- **II THE THREADS**: the chosen source's threads: drag for the amount, Alt-drag for the phase (LFOs, steps),
  double-click = 25 %, right-click for remove / 100 % / -100 % / invert, X removes. **LINK**: click, then move any
  control in any linked plugin. **ADD...**: a menu of plugins and parameters.
- **III THE EARS**: the follower and hit settings.
- **THE SOURCE** (big card): a 4 s trace of the chosen source and its settings (the step bars for Steps).

## The living pictures (1.1.0)
Same layout as 1.0. Every source tile draws itself over its sigil (one cycle with a running head for LFOs and steps, the loop for Chaos, a scrolling trace for the rest); threads carry flowing sparks and end in a red knot; rows have pull meters; THE SOURCE is a synth-style screen with an afterglow, red phase marks per thread and sixteen candles on the beat; the plate has a slow summoning circle, embers and a crimson "hunger" glow that pulses on the beat. The window repaints at 30 frames a second (the card pictures at 15).

## The binding picker (1.2.0)
Clicking a linked plugin on the plate, ADD... or Listen's CHOOSE... opens a page over the window: linked plugins on the left, a search line, the parameters (or signals) as tiles with their kind and range, bound ones in gold. Hover draws a thread from the source's sigil to the tile. Click binds, Shift-click binds several, Esc closes.

## How the link works (`SkLink.h`, `SkLinkHost.h`)
- One memory-mapped file, `Audio Summoner/Link/bus-1.bin` in the user's application data (`~/Library/Application
  Support` on macOS, `%APPDATA%` on Windows), about 670 KB, mapped by every plugin binary, so it reaches across
  tracks, across plugin binaries and into plugins a host runs in separate processes. It cannot reach into a
  sandboxed host that has its own container.
- Up to 4 Puppeteers and 64 linked plugins at once; up to 24 threads from one Puppeteer into one plugin; the first
  384 parameters of a plugin can be threaded (layout 3; it was 128, then 256).
- Every slot has one writer and a heartbeat; a slot whose heartbeat is 3 s old is free again (a crash leaves
  nothing stuck). A linked plugin's saved `linkId` finds its threads again when the project reopens; a copy of a
  plugin (same saved id while the first is alive) gets a new id and no threads.
- The target never changes its host parameters. Each block it reads its threads; its engine gets
  host value + offset (normalised like the host's range, skew included; switches and choices step) every 32 samples
  while a thread moves it, and exactly the host values otherwise. The knobs show the offset (Rite `Node`: an outer
  ring; `Row`: a line under the slider).
- **Timing.** Synced LFOs and steps are worked out in each plugin from its own host position, so they line up
  exactly with the beat and with each other. Free LFOs and steps are pulled gently toward the Puppeteer's phase
  (published with a time stamp each block). Macros, follower, hits, randoms, chaos, math and Listen are published
  every 32 samples and followed through an 8 ms smoothing: up to about one block late, depending on the order the
  host processes the tracks. Fine for movement; not for audio-rate effects.
- Threads are saved in the Puppeteer's state (`threads`, `ears` properties), not as parameters: they are not
  automatable and not in Undo. Macros and every source setting are ordinary automatable parameters.

## Tests
`plugins/alternative/Puppeteer/tests/t_puppeteer.cpp` (a Puppeteer, the real Slumber and Aether engines, one bus
in memory): ranges, slots, ids, synced and free LFO timing, macros, choices, signals, every source, chaos and math,
seeds, a Lock restart, a stale Puppeteer, cleared threads, CPU (modulation adds about 5-10 %).

## To do
- A first build (send compile errors in one batch): the JUCE side (`SkLinkHost.h`, the `SkProcessor.h` hook,
  the ring in `SkRite.h` / `SkUI.h`, the whole window) is not compiled.
- In a DAW: two Slumbers and an Aether on three tracks, one synced LFO on all three (do they stay in step?), LINK,
  a project reopen (do the threads come back?), a track duplicate, REAPER with plugins in a separate process.
- Then link more plugins (one line each) and decide on the per-parameter ring for `Knob` (big kit dials).
