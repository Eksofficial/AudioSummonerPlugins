# Conjure (built: all nine steps; not compiled in CI or auditioned yet)

An instrument that plays game events, not notes. Free. VST3 instrument, group
`instruments` (`plugins/instruments/Conjure/`). Grimoire-inspired new UI.

## Decisions so far
- Kit gets an opt-in instrument layer (`SkInstrument.h`): MIDI in, `IS_SYNTH`,
  trigger queue to the engine, no audio input. Existing plugins unchanged.
- Kit mode (one key per event) in v1. Loops and surround are v2.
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
- Parameter count: 4 layers x ~12 + 16 FX slots x 3 + macros, lanes, master is
  roughly 120. Decide which are host-automatable (macros, lanes, key controls)
  vs saved-only.
- CPU: 8 voices x 16 FX slots + rack. Needs a measured budget.
- Hum-to-sound needs audio input, which an instrument normally lacks; confirm
  the host gives a sidechain/input bus or use a record-in-plugin button.

## v2 list (everything deferred or promised for later)
1. **Loops**: seamless loops for engines, hums and ambience (loop point with crossfade, loop render).
2. **Surround**: 5.1 / 7.1 output through the kit's `SkSpatial.h` (placement per layer, a ladder per speaker).
3. **Mod page (like Inferno's MOD)**: sources picked per route, not only lanes. Per hit: Velocity, Note, Random, Take number, Beat position, Hit counter, LFO 1 and LFO 2 (free-running, sampled when the hit starts), Input level (from the optional audio input). Targets and curves as in the RTPC routes (8 slots, source / target / amount). Continuous modulation once loops and Gate sounds exist.
4. **RTPC live mode**: lanes (and mod sources) move a Gate / looping sound while it plays, not only when the hit starts.
5. **Switches**: middleware-style discrete selectors (Surface = grass / stone / wood / metal, Size = small / large) that swap generators; the ladder render exports every switch combination.
6. **Feed layer**: a fifth layer source that plays your own sound from a memory slot, or one built from the input with `SkForge`.
7. **Audio-triggered mode**: a transient on the optional input fires hits (velocity from level), to replace or layer drums and game captures.
8. **Auto-repeat**: a tempo-synced or free-running trigger with a random offset (footsteps, drips, sparks).
9. **Chain in Kit mode**: a chain per kit key (v1 has one chain, Chromatic only).
10. **Seeds in rune codes**: loading a code also sets the take seed (needs a kit hook).
11. **Paid Rack entries**: license checks for Bonecrawl / It's Coming if they become paid (and Batch I plugins if wanted); more entries as plugins are added.
12. **Real VST3 hosting** in the Rack (any plugin, not only the Summoner ones): large, risky, maybe.
13. **More presets**: about 60 planned (6 to 8 per event); v1 has 31, to grow from listening notes.
