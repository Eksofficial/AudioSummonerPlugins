# Conjure (1.1.0: v1 and most of the v2 list built; not compiled in CI or auditioned yet)

An instrument that plays game events, not notes. Free. VST3 instrument, group
`instruments` (`plugins/instruments/Conjure/`). Grimoire-inspired new UI.

## Decisions so far
- Kit gets an opt-in instrument layer (`SkInstrument.h`): MIDI in, `IS_SYNTH`,
  trigger queue to the engine, no audio input. Existing plugins unchanged.
- Kit mode (one key per event) in v1. Loops and surround came in 1.1.0 (see below).
- v1 headline features: Rune codes, Evolve, Era, Chain, Hum-to-sound.
- Rack of Summoner FX the user owns (3 slots). Shared reverb. 4 FX slots per layer.

## Engine
Four layers per sound, each: generator, level, time offset, length, pitch
(key-follow on/off), pitch envelope, filter + envelope, amp envelope, pan,
4 FX slots.

| Layer | Generators |
|---|---|
| Strike | click, coloured noise burst, thwack, chip blip, grain crack |
| Body | osc + pitch env (sine/tri/saw/pulse), 2-op FM, chip square + arp, formant (`SkShout`) |
| Tail | resonant noise sweep (whoosh), shimmer (`Shifter`), rumble (`Brown`) |
| Texture | crackle/dust, sparkle pings, fizz, wind (`Pink` + `Drift`), bubbles, electric |

Voices: capped at 8. One shared tail.

## Layer FX (4 slots per layer, any of 8 types)
Drive (soft/fold/tube), Crush (bits + rate), Ring, Pitch (`Shifter`), Comb,
Chop (gate/tremolo), Smear (`Allpass`), Slap (ping-pong).

## Signal order
layer FX -> layer sum -> master built-ins -> rack (3 slots) -> Limiter.

Master built-ins (each bypassable): Tone (tilt EQ), Punch (transient shaper),
Space (`Fdn8`, shared, pre-delay), Width (+ mono check), Occlude (`Occluder`,
driven by the Distance lane), Limiter (always last, ceiling).

## Rack (owned Summoner FX)
Kit engines compiled in; parameters shown by a generic panel from `ParamInfo`.
A slot unlocks only if the user owns the plugin: free ones when installed in
the VST3 folder, paid ones with a valid `SkLicense` key. Locked entries are
greyed ("You don't own this yet"). Start with kit plugins that need no memory
slots. Own-code plugins (Warband etc.) are not eligible. Courtesy gate, not
copy protection. An embedded engine ties Conjure to that plugin's version.

## Control
- Event selector (Hit, Pickup, Cast, Creature, UI, Door/Mech, Explosion,
  Whoosh, Power-up, Fail) sets a template.
- Six macros: Weight, Sparkle, Grit, Size, Decay, Magic (mapping tables).
- ~60 factory presets (6-8 per event).

## MIDI
- Chromatic mode: note = pitch, velocity = intensity.
- Kit mode: each key plays a different event (an SFX kit on a keyboard).
- Choke groups. One-shot ignores note-off; gate mode for sustained sounds.

## Variation
Seeded RNG per hit; same seed, same sound (`regenerate(seed)`). Amount split
into Pitch, Timing, Tone, Layer levels, Layer swap. Take modes: Random,
No-repeat (last N), Sequence, Locked. Freeze a take.

## RTPC lanes
Eight automatable lanes (0-1), renamable (Speed, Intensity, Health,
Distance...). Each routes to any parameter with range and curve (linear, exp,
S, stepped). Snapshot at trigger or live in gate mode.

## v1 headline features
1. **Rune codes.** Name -> same sound (`SkSigil` hashing). A sound is also a
   short shareable code string (settings + seed), pasteable and loadable.
2. **Evolve.** 8-tile grid of mutations; pick favourites, breed from one or
   two parents, repeat.
3. **Era.** One control re-skins a sound: 8-bit, 16-bit, 32-bit, modern,
   cinematic (bit depth, rate, voicing, layer choices).
4. **Chain.** One trigger fires up to 6 timed sub-events (chest = creak,
   latch, coin sparkle).
5. **Hum-to-sound.** Sing or tap; `Yin` pitch contour and loudness shape set
   the body pitch and amp envelopes.

## Render
Batch N variations to WAV: start seed, auto-trim by silence, fade, peak
normalize, 44.1/48/96 kHz, 16/24/32f, name template `sword_hit_{nn}`, CSV/JSON
manifest. Ladder render: lane at 0/25/50/75/100% as separate files + mapping
JSON. Reuses `SkRender.h` (`Renderer`, `DragChip`).

## UI
New Grimoire-inspired window (not Codex). Pages: Conjure (event, macros,
trigger, scope of last hit), Layers, Variation, Evolve, Chain, RTPC, Rack,
Render, Codex (help). `fillView` draws the last hit.

## Build order
1. Kit: `SkInstrument.h` + test. **Done.**
2. **Done.** `plugins/instruments/Conjure/Source/ConjureEngine.h` (18 generators, 8 FX, master, 8 voices, seeded variation, gate, choke, kit mode, event templates) + `tests/t_conjure.cpp`. Build line is in the test header. Not yet a plugin: no `plugin.cmake`, `VERSION` or kit `Dsp` wrapper (step 3). Offline: worst case 8 voices x 16 FX ~25% of a core, a typical Hit ~2%. Original plan: `ConjureDsp.h` + offline test (every event and preset: NaN, level, CPU,
   seeds repeat).
3. **Done** (no RTPC, no editor yet). `ConjureParams.h`: 162 kit parameters (23 host-automatable: macros, Era, variation, take mode, master; the 132 layer/FX controls are saved but hidden from automation via `ParamInfo::automatable`), 31 presets (10 events x base + 2 variations, plus Init), macros (Weight, Sparkle, Grit, Size, Decay, Magic, -100..100), Era (Native, 8-Bit, 16-Bit, 32-Bit, Modern, Cinematic), take modes (Random, No-repeat, Sequence, Locked), help text. `ConjureDsp.h`: the kit `Dsp` wrapper (MIDI, kit mode with 16 keys saved in `saveExtra`, view with the last hit's envelope). `ConjureProcessor.h`: traits (uncompiled). Test: `tests/t_params.cpp`. Still to do for a buildable plugin: editor (step 5), then `plugin.cmake`, `VERSION`, `CMakeLists.txt`, workflow, `descriptions.cmake`, `VERSIONS.md` row. Original plan: params, macros, presets, variation, Era.
4. **Done** (cores only; their screens come with the editor). `ConjureRune.h` (rune codes `CNJ1-...`: changed parameters only, 16 bits each, seed, CRC; about 220 characters for a typical preset; name-to-sound with keyword events and adjectives), `ConjureEvolve.h` (mutate, crossbreed, 8-child generations from subtle to wild, audition), `ConjureHum.h` (offline analysis of a recording: pitch contour -> Body pitch + pitch envelope, loudness -> attack/length/curve, sharp start -> click, noise -> whoosh), Chain (up to 5 follow-up sounds with delay, pitch, gain, chance; chromatic mode; saved in `saveExtra`), the automatable Trigger + Trigger Velocity parameters, and on-screen keyboard events (`Dsp::event` 2/3). Test: `tests/t_tools.cpp`. Original: Rune codes, Evolve, Chain, Hum-to-sound (plain C++ cores, tested offline).
5. **Done.** `ConjureEditor.cpp`: eight pages (Summon, Layers, Vary, Evolve, Chain, RTPC, Rack, Render) in the Grimoire look, one fixed-ratio window that scales (laid out in 1040 x 700). Syntax-checked against JUCE 8.0.6 only. Hum-to-sound's Record button reads the plugin's optional audio input (the host must enable the sidechain / input bus).
6. **Done** (snapshot at hit start; the "live while a gate sound plays" mode is not built). `ConjureRtpc.h`: 8 lanes, up to 16 routes (lane, parameter, from, to, curve), saved in the extra state.
7. **Done.** `ConjureRack.h`: Gnomicide, Mimic, Bonecrawl, Sieve, Behemoth, Polymorph, It's Coming; unlocked when the VST3 is installed (paid entries would use a license checker); one slot each at a time; engines built in `prepare`, so choosing never allocates.
8. **Done.** `ConjureRender.h`: batch and ladder render to WAV (16/24/32f), manifest.csv and ladder json.
9. **Done.** `plugin.cmake`, `VERSION` 1.0.0, `CMakeLists.txt`, `.github/workflows/build-instruments.yml` (manual only), `descriptions.cmake`, `DAW_SETUP.md`, REAPER tags, `VERSIONS.md`. Housekeeping list: `VERSION`, `VERSIONS.md`, `CMakeLists.txt`, group workflow
   (`workflow_dispatch` only), `DAW_SETUP.md` categories, `descriptions.cmake`.

## Risks / open
- Nothing auditioned yet; macro mappings will need listening notes.
- 1.1.0 changed how a patch reaches the engine (built per hit, not per parameter change): the first CI build and a
  session with Lock Randomness on are the first real test of it.
- Parameter count: 4 layers x ~12 + 16 FX slots x 3 + macros, lanes, master is
  roughly 120. Decide which are host-automatable (macros, lanes, key controls)
  vs saved-only.
- CPU: 8 voices x 16 FX slots + rack. Needs a measured budget.
- Hum-to-sound needs audio input, which an instrument normally lacks; confirm
  the host gives a sidechain/input bus or use a record-in-plugin button.

## 1.1.0: what was added (the old v2 list)
Order for every hit: the sound (live parameters, a kit key's sound or a chain step's) -> switch overrides -> RTPC
routes -> mods -> macros -> Era. The wrapper builds that patch when the hit starts (`HitHook`), and again every
64 samples for held sounds when Live Control is on.

| # | Feature | Where | Notes |
|---|---|---|---|
| 1 | Loops | `Patch::loop`, `pLoop`; `render::renderLoops` | Latched: same key stops it; Trigger off stops it; all-notes-off stops it. Loop render: pre-roll, cut, equal-power crossfade, `smpl` chunk. |
| 2 | Surround | `Layer::depth`, `Engine::processPre(..., rear)` | Stereo core plus a rear pair: Depth sends a layer back, Pan keeps left/right. 5.1: rear pair = Ls/Rs. 7.1: shared by sides and rears. Centre is silent. Rack on the front only (the rear waits for its latency). |
| 3 | Mod page | `ConjureMod.h` | 8 mods, 9 sources, 2 LFOs (Sine, Triangle, Ramp, Square, Random). Added after RTPC. |
| 4 | Live | `Engine::liveUpdate`, `setMaster`, `pLive` | Never changes a playing layer's generator, FX types or start delay; a layer that was off stays off. |
| 5 | Switches | `ConjureMod.h` (`SwitchDef`), `render::renderSwitches` | 2 switches x 4 states x 8 overrides; templates Surface / Size / Element; Learn in the editor. |
| 6 | Feed | `gFeed`, kit memory (1 slot, 6 s) | Record or load; never picked by Vary Swap, Evolve or names. |
| 7 | Audio trigger | `pAudioTrig`, `pTrigThresh` | Fast/slow envelope, 70 ms hold-off, velocity from the peak in the first 3 ms. |
| 8 | Auto-repeat | `pRepeat`, `pRepRate`, `pRepDiv`, `pRepJitter` | Starts counting at the key press (not locked to the bar). Skipped while a Loop sound is held. |
| 9 | Kit chains | `KitChains`, `Engine::setKitChain` | A follow-up key does not start its own chain. |
| 10 | Rune seeds | `SkProcessor::setSeed` | Codes are `CNJ2`. |
| 13 | Presets | `factoryPatches()` | 66: 6 per event, 5 loops, Init. |

Tests: `tests/t_v2.cpp`. Parameters: 190. Extra state: `conjure-kit 5`.

## Still open (v3 list)
1. **Paid Rack entries**: license checks for Bonecrawl / It's Coming if they become paid; more entries as plugins are added.
2. **Real VST3 hosting** in the Rack: large, risky, maybe.
3. **Rack in surround**: the Rack is stereo, so the rear pair bypasses it.
4. **Centre channel**: nothing goes to C yet (a per-layer "to centre" amount would suit dialogue-like and UI sounds).
5. **Mods and RTPC on Rack parameters**.
6. **Feed**: one sample for the whole plugin; a sample per layer or per kit key, and loop points inside the sample, would need more memory slots.
7. **Auto-repeat on the grid** (start on the next division instead of at the key press).
8. **Listening pass**: macro tables, the 35 new presets, the switch templates and the loop presets' levels are untuned.

## 1.11
The Generator menu leads with twelve essential generators; seven others sit under "More generators". Sound unchanged.
