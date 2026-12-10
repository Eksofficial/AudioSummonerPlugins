# Sanctum (design, not built)

A mixing rack: one plugin holding a chain of up to eight mixing modules (EQ, compressor, de-esser, tape, clipper, reverb, loudness...)
in a 500-series lunchbox. Paid. Group `rack` (new, its own workflow `build-rack.yml`, `workflow_dispatch` only), licence product 65.
Price, bundle and the console-owner question are open (see the end).

Mock-up: the published canvas "Sanctum mock-up" (https://claude.ai/artifact/2y1Gd2vCefKemPVkkCaP36), board **E** (lunchbox with single and double modules)
is the chosen direction; B (mixed-width rack) and C (eight equal slots) are what it came from. A, D (eurorack) and the module table are there for reference.

## Why it exists
| | Conflagration | The consoles (Reckoner, Warden, Vault...) | Sanctum |
|---|---|---|---|
| Job | sound design: make something new | one deep processor each | finish a sound: the everyday insert |
| Routing | free patching, modulation everywhere | one plugin per job | fixed left-to-right chain, one parallel lane |
| Controls | many per module | 20+ per plugin, GAME page, placement | 4 to 12 per module (singles fewer, doubles more) |
| A full chain | a patch | 5 to 8 instances, each its own I/O, latency, meters | one instance, one DELTA / MATCH / monitor / latency |

- Chain presets by asset type (Dialogue, Creature, Footsteps, Impacts, UI, Ambience, Music bus, Master) are the main way in.
- It is the entry to the paid line: a module that needs more depth points to its console (Litany to Reckoner, Apse to Vault).
- Lighter than stacking consoles: the console-based modules are simplified.
- Overlap: Apothecary's Track mode and Vessel do part of this. Sanctum's answer is LISTEN AND SET for a whole chain (below); Apothecary stays a bus tool.

## The window (board E)
1280 x 720 at design size, Grimoire palette (`docs/design-system`: `bg`, `bg-raised`, `line`, `fg`, `muted`, `accent` ember, `accent-2` old gold,
`accent-3` blood), Cinzel names, IM Fell English SC labels, Spectral values. Not the slate console skin.

- **Header:** SANCTUM, Input, chain preset (`< III / XXIV Dialogue, Clean and Close >` with the module names under it), Output, DELTA, MATCH,
  MON (Binaural / Lo/Ro / Lt/Rt / Mono / 7.1, as on the consoles), LOW LATENCY, BYPASS ALL.
- **The case:** walnut end cheeks, an engraved top frame and a bottom frame, eight slots of 146 px. A **single** module takes one slot, a **double** two
  (296 px). Each module: a screw at top and bottom, a power light, its themed name large and plain function small (Cinzel / IM Fell italic),
  all its controls (no second page), a lit IN key (bypass, dims the module to 42 %), its own preset `< >` and slot numeral.
  Every module has its own faceplate (dark iron, oxblood, black and gold, bone, brass, violet-black); bone and brass are the light ones.
  Drag a module by its name to move it; an empty slot shows "+ raise an altar" and opens the module picker.
- **Footer:** The Side Chapel (the parallel lane: taps after one slot, one module, blends back before another), latency, a 7.1 output meter
  with LUFS and true peak, the credit line.
- Knob caps carry colour where it means something (Litany's bands: ember high, gold presence, bone body, blood low); value arcs are ember.
- Moving parts: Scroll's reels turn, Binding's needle swings, the meters move. Nothing else animates (`SkAnim.h` as the kit has it).

## Modules (21 at 1.0; names are first guesses)
Console-based modules take the console's engine with fewer controls; new ones are new engines (plain C++, tested offline like every `*Dsp.h`).

| Module | Function | From | Width | Controls |
|---|---|---|---|---|
| Veil | Filter | Vane | single | High Pass, Low Pass, Slope (12 / 24 / 48), Drive |
| Litany | EQ | Reckoner | single | 4 bands (Gain, Freq), Bell / Shelf |
| Binding | Compressor | Reckoner | double | Character (Opto / VCA / FET / Glue), Threshold, Makeup, Ratio, Attack, Release, Knee, SC HP, Mix, Look-ahead, Stereo link, Auto Release, needle meter |
| Vigil | Gate | Warden | single | Threshold, Range, Attack, Release, AUTO |
| Hush | De-esser | Warden | single | Frequency, Amount, AUTO, Listen |
| Seal | Limiter | Warden | single | Ceiling, Release, Gain |
| Brand | Saturator | Fray / Anvil | single | 6 types, Drive, Tone, Mix, Auto Gain |
| Strike | Transient | Anvil / Temper | single | Attack, Sustain, Speed |
| Undertow | Weight | Thud | single | Weight, Tune, Make Room |
| Choir | Chorus / Doubler | Chantry | single | Voices, Width, Rate, Mix |
| Echoes | Delay | Prism | double | Time / Sync, Feedback, Tone, Ping Pong, Mix, Ducking, a tap display |
| Apse | Reverb | Vault | double | Room (Chamber, Small Hall, Cathedral, Plate, Crypt, Forest), Size, Decay, Pre-delay, Mix, Damping, Bass, Width, Duck, Freeze, decay window |
| Gilding | Colour EQ | new | single | Low Boost / Atten / Freq, High Boost / Atten / Freq |
| Shackle | Character Comp | new | single | Opto / VCA / FET, Squeeze, Attack, Release |
| Covenant | Bus Glue | new | single | Threshold, Ratio, Auto Release, Mix |
| Scroll | Tape | new | single | Drive, Wow / Flutter, Head Bump, Hiss, 15 / 30 IPS |
| Shear | Clipper | new | single | Soft / Hard / Tape, Ceiling, Input, Output, Link, IN / CLIP / OUT ladders |
| Wings | Width | new | single | Width, Bass Mono, Below, Mono Check |
| Absolve | Resonance Tamer | new | single | Depth, Focus, Speed, Range |
| Measure | Loudness Target | new (Hallmark's guard) | single | Target (-14 / -16 / -18 / -23 LUFS), Gain, Ceiling, Release, Look-ahead, True Peak |
| Pilgrim | Distance | new (game) | single | Distance, Air Loss, Room (the kit's Distance curve, `SkDistance.h`) |

Binding's Character switch replaces Shackle if one compressor is enough: decide before building.

## Chain features
- **DELTA:** the whole chain against the dry input. **MATCH:** the output held at the input's loudness (as Matterize's MATCH: K-weighted, turned down
  only). Both work on the whole chain, not per module.
- **Per-module meters** (gain reduction, cut, harmonics, level) so gain staging can be read along the case.
- **Chain presets** by asset type, plus the user's own (files, as Conflagration's MY PRESETS). A module preset (`< rite >`) recalls one module.
- **LISTEN AND SET** (to build after 1.0 if it holds up): play the sound, Sanctum picks a chain preset and sets the main control of each module, with reasons,
  as Apothecary's Track doctor does for one strip.
- **LOW LATENCY:** modules with look-ahead (Binding, Measure, Seal) drop it; the chain reports the new latency.
- **Summoner Link:** on (Traits `kLink`), so Puppeteer can move any slot's controls.

## How it is built
- **A module interface in the kit, opt-in** (`SkModule.h`, plain C++): `prepare (rate, block, channels)`, `process (buffer, n)`, a parameter table
  (id, name, range, default, unit), presets, two or three meter values, latency in samples, `reset()`. Each module wraps its engine; existing plugins
  are untouched, bit for bit.
- **Fixed parameters:** VST3 cannot change its list. 8 slots x 32 parameters + about 16 for the chain = 272 (inside the Link's 384, layout 3).
  A slot's parameters take the names of the module in it (a parameter-info change to the host; REAPER and Cubase show it, some hosts keep the old names
  until the project is reopened). A double module uses its first slot's block; its second slot's block is unused while it sits there.
- **Changing a module:** 20 ms crossfade, the old module's state kept until the next load so undo can bring it back.
- **State:** the slot list (module id, slot, bypass, parallel tap points) plus every parameter. A preset from a later version with an unknown module
  loads with that slot empty and says so.
- **Latency:** the sum of the modules in the main chain; the Side Chapel is delayed to match. Reported to the host on every change.
- **Surround:** mono to 7.1 like the consoles; console-based modules keep their channel handling; new modules process each channel, LFE left alone
  unless a module says otherwise. Channels the track does not use get silence.
- **CPU:** an Eco key per module where the engine has an expensive part (oversampling, the reverb's line count).

## Tests (offline, before any window work)
Each module: every preset and the extremes of every control, NaN and level checks, CPU per module, seeds repeat. The chain: every chain preset,
module swaps and reorders while running (no clicks, no NaN), latency matches the measured delay, MATCH holds loudness. Console-based modules:
at the console's own settings, the module's output matches the console engine's (so a later console change shows up).

## Build order
1. `SkModule.h` and the fixed parameter pool, with two modules (Litany, Binding) and a chain test.
2. The other console-based modules (simplified).
3. The new modules, one by one, each with its test.
4. The processor (slots, Side Chapel, DELTA / MATCH, latency, state), then the window from board E.
5. Chain presets; the folder, a `CMakeLists.txt` line, `build-rack.yml`, `tools/gen-build-sets.py`, a `VERSIONS.md` row, VST3 categories and
   `Common/descriptions.cmake`, a website file.

## Open
- Price, and whether owners of the console bundles (206, 207) get the matching modules or a discount.
- Which modules are doubles (now Binding, Echoes, Apse); whether Shackle is folded into Binding.
- All 21 at 1.0, or a first set of 12 (Veil, Litany, Binding, Hush, Brand, Gilding, Scroll, Shear, Wings, Apse, Echoes, Measure)?
- Names: every module name above is a first guess.
