# Sanctum (0.7.0: Rite frame, bigger plates, ~120 chain presets and presets on every card; 0.6.0: 22 cards, any card in any bay; all 21 faceplates rendered in Blender)

A mixing rack: one plugin holding a chain of up to eight mixing modules (EQ, compressor, de-esser, tape, clipper, reverb, loudness...)
in a 500-series lunchbox. Paid. Group `rack` (new, its own workflow `build-rack.yml`, `workflow_dispatch` only), licence product 65.
Price, bundle and the console-owner question are open (see the end).

Mock-up: the published canvas "Sanctum mock-up" (https://claude.ai/artifact/2y1Gd2vCefKemPVkkCaP36), board **F** (eight equal bays, house rules)
is the reference to build from. It takes the layout of a design-AI pass on board C and puts it back in the house style; A to E are earlier steps.

**0.1.0 (2026-12-10):** `plugins/rack/Sanctum`. The window of board F with the bays fixed (Veil, Litany, Hush, Binding, Brand, an empty bay,
Apse in the Side Chapel, Measure), 57 saved parameters, nine chain presets. No DSP: the sound passes through; the meters move with the input
level only. 

**0.2.0 (2026-12-11, Kristoff's ask: "feels more 3d like a real console", modules "more unique and feel analog (slight wobble or
saturation, etc. not super clean)", "a tool to mix and fix issues quickly such as too much low end"):**
- **Look:** each bay is a faceplate with its own material and grain (brushed iron Veil, hammered oxblood Litany, painted Hush and Binding,
  brushed brass Brand, hammered bronze Undertow, lacquered violet Apse, crinkle black Measure), bevels, screws, a lamp, engraved labels,
  bays standing off a deep well with shadows, walnut cheeks, brushed rails, knobs with a body (machined, capped, bakelite, oxblood, copper),
  lit push keys, displays sunk behind glass. This replaces the "no drop shadows or bevels" rule below for Sanctum. Textures are made once.
- **Sound:** Veil, Litany, Binding and the new Undertow (bay VI, in place of the empty bay) are built in `Source/SanctumModules.h`
  (in the plugin, not the kit). Each drifts a little per channel (deterministic, about 0.3 Hz, under 1 % of a corner), and saturates in
  its own way through first-order anti-aliased tanh: Veil's Drive (0..20 dB, between its high and low pass; slope changes fade), Litany's
  "iron" (lows only) and passive shelf interaction (a low shelf cut leaves a small bump above it), Binding's colour that rises with gain
  reduction (Opto, VCA, FET with grit, Glue each its own knee, detector and release), Undertow's harmonics on Weight.
- **Undertow** (`un_in`, `un_weight` -100..100 %, `un_tune` 30..160 Hz, `un_room` 0..100 %): left of centre tightens (a low shelf that
  cuts only while the lows are louder than they should be next to the rest), right of centre adds weight (a lift at Tune plus harmonics so
  small speakers hear it), Make Room dips the mud above (Tune x 3.5) as the lows play. At 0 it passes the sound exactly.
- Chain: Input, Veil, Litany, Binding, Undertow, Output, then MATCH (turns the chain down to the input's K-weighted loudness, never up) and
  DELTA. Hush, Brand, Apse and Measure still pass through; their help says so. Latency 0.
- Defaults: Litany's shape is Shelf, Binding's Makeup 0 dB (auto makeup covers it), Undertow -25 % at 70 Hz, Make Room 20 %. Presets set
  Undertow, Veil Drive and SC HP; a tenth chain preset, **Too Much Low End** (HP 70 Hz 24 dB, Litany low -3 dB at 120 Hz and body -2 dB
  at 260 Hz, Glue 2.5:1 with SC HP, Undertow -65 % at 75 Hz, Make Room 45 %).
- Tested offline only (`tests/t_sanctum.cpp`, g++, synthetic signals; 171 checks): no clicks on any control move or switch, silence stays
  silent, every preset under +3 dBFS and not louder than its input, about 3 % of one core for the default chain in stereo.
- Next: Hush, Brand, Apse and Measure; then the picker and moving bays.

**0.3.0 (2026-12-12, Kristoff: "Make sure not to add too much distortion as it will compound. Build the other ones on the panel. Then
estimate how long to build all 13 planned ones", and a reference photo of silver modular faceplates):**
- **Chain:** Input, Veil, Litany, Hush, [Side Chapel tap], Binding, Brand, Undertow, + Blend x Apse (tap), Measure, Output, then MATCH /
  DELTA against the dry input delayed by Measure's latency (0 to 5.1 ms; 0 with Low Latency or Measure out). Tail 10 s.
- **Hush:** a band-pass detector around Freq (0.8x to 1.8x), a dynamic high shelf from 0.75x Freq that is flat (exact) at rest, ratio
  2..10, up to 20 dB of cut with Amount; Auto puts the threshold 4 dB (plus Amount) under the voice's own level; Listen plays the band.
- **Brand:** Tape (pre/post emphasis), Tube (biased), Iron (lows), Diode (asymmetric), Fold, Rust (a wandering bias and a little grit),
  all first-order anti-aliased, unity for small signals, silent in silence; Drive 0..24 dB (more of it early on the knob), Tone tilt +-6 dB at 700 Hz, parallel Mix (100 % by default),
  Auto Gain (holds the level, 0.5..2x), 30 ms crossfade between types.
- **Apse:** 8 delay lines with a Householder matrix, two sets of four allpass diffusers, one-pole damping per room, slow line wobble;
  rooms Chamber, Small Hall, Cathedral, Plate, Crypt, Forest; Size, Decay (RT60), Pre-delay up to 210 ms, Mix; Duck (-9 dB under the
  sound), Freeze (holds the tail, takes no new sound); a 90 Hz high pass on its input, no LFE.
- **Measure:** look-ahead limiter (Look up to 5.1 ms, Release, Gain, Ceiling, True Peak by 4x cubic interpolation), the LFE delayed
  but not limited; the screen shows the output's short-term LUFS (the kit's `LoudMeter`) against the Target, which is a reference and
  does not move the gain.
- **Distortion budget** (Kristoff: it compounds): Veil Drive 0..12 dB with its colour faded in, Litany's iron and Binding's colours cut to
  about a quarter; default chain -58 dB of harmonics at -18 dBFS (1 kHz, room out), the first four modules -65 dB. A test holds this.
- **Look:** every bay a different (made-up) maker's module, as a real rack mixes brands (Kristoff, after the modular photo): its own
  plate, knob style (new: `modular`, `chicken` pointer, `ledring`, `ivory`), type, screen colour, decoration (`Face::deco`) and wordmark.
  Ferro & Sons (Veil), Halvorsen Broadcast (Litany), Signal Works (Hush), Marlowe Electronics (Binding), Atelier Noir (Brand),
  Bramble & Co. (Undertow, walnut), Lumen Hall (Apse), Kessler Instruments (Measure). No real maker's panel or name is copied. Meters wired: Hush cut, Brand heat, Apse window, Measure LUFS and limiter, latency.

**0.9.0 (2026-12-14, Kristoff: "Wider plates ... the text and various controls to take more space, more readable"; "6 bays but rework the layout so there is no black space"; "Fix and render"):**
see VERSIONS.md "Sanctum 0.9.0". A bay is 219 x 500 (`Card::kW`); the rack (`Window`) is 1402 x 608 with six bays every 223 points from the top at 58 and the footer at 568;
no VIEW button. The wide specs are `art/blender/specs_wide_a.py` to `_d.py` (gathered by `specs_wide.py`), written with the helpers in `wide.py` (minimum and label sizes,
bigger toggles); render each with `PLATE_W=900 python3 -I export.py NAME`, Flagellant with `PLATE_W=900 python3 -I flagellant.py <dir>`, then `python3 -I rack.py <dir>`.
`export.py NAME 32 LABEL[,LABEL]` re-renders only those controls (the plate, glows and rows stay).

**0.7.0 (2026-12-14, Kristoff: presets had no dropdown and too few, each module needs its own, controls and text too small, layout like Conflagration):**
see VERSIONS.md "Sanctum 0.7.0". The window is a `sk::rite::Editor` (`RackEditor`) with the rack in its stage (`Window`, 1320 x 800); VIEW BIG (1.4x, six bays) or ALL;
chain presets in `SanctumParams.h` `presets()` ("Category, Name"), card presets in `modulePresets (card)` and the files `Modules/<Card>/*.txt` in the presets folder (`id=value` lines).

**0.6.0 (2026-12-12, Kristoff: "Push to main when done"; the same spec as 0.5.0):**
- The other 12 cards are rebuilt in Blender: Measure (a brass rider on an ivory loudness rod), Vigil (a hanging iron lantern that glows while
  the gate is open), Strike (an anvil and a hammer that swings with the transients), Choir (four stained-glass lancets, one lit per voice),
  Echoes (a nested crypt arch with five lamps receding into it), Gilding (two gilded cartouches holding the frequency steps), Shackle (a
  chained gauge with a strain bar), Covenant (a framed parchment GR meter over a wax drop that swells with it), Shear (crossed shears pinned by a red jewel that lights when peaks are cut), Wings (two fan
  meters, phase and flap), Absolve (a board of 64 lamps, one per band) and Pilgrim (a road to a star, with a small lantern walking away down it as Distance grows).
  Flagellant keeps its own rendered face.
- `export.py` draws meters of any shape (circle, rect, fan), poses any object as a filmstrip (`anim`: rotate, move, scale) and renders
  named glows. `tools/screenshots/main.cpp`: `SHOT_SET` takes `name=value,...` pairs and sets saved parameters too, so any cards can be
  put in the bays for a screenshot.
- The old 2D plates and parts no longer used are removed from `Assets/` (71 files).

**0.5.0 (2026-12-12, Kristoff: each module its own object with one hero element, a shared family trait, a Blender spec for geometry,
PBR materials, light, camera and export; "Push to main when done", then "Can you push to main the 8 that are ready while you keep working"):**
- `art/blender/`: `scene.py` (bpy scene, materials, lights, AgX, render), `maps.py` (plate height, albedo, roughness, metal and normal maps,
  engraving, inlay, recesses), `bparts.py` (knobs, skirts, toggles, buttons, lenses, screws), `heroes.py` (meters of any shape, shroud,
  grille, rod, lantern, anvil, lancets, crypt, cartouche, blades, board, road...), `specs6.py` and `specs16.py` (each card's concept, hero,
  material, sigil and controls with their parameter ids), `export.py NAME [spp]` (layers, filmstrips, glows, manifest, `sanctum.json`),
  `preview.py`, `sheet.py`. Needs Blender as a Python module (`bpy`, run with python3.13). Renders go to `art/blender/out/` (not committed).
- `art/rack.py` writes a card's binding from `art/blender/out/<card>/sanctum.json` when it exists, and skips the old plate and parts for it.
- Rebuilt so far: Veil, Litany, Hush, Binding, Brand, Undertow, Apse, Seal, Scroll. The other 12 follow the same way.

**0.4.0 (2026-12-12, Kristoff: "do all 13 other modules, the swapping and reordering tech and push to main again. Remember to keep it
analog feeling and to make the modules weird and unique in look and functionality", his philosophy notes, the Flagellant spec, and "Build the
panels as layered, photoreal skeuomorphism, not a flat illustration"):**
- **The rack:** `slot1`..`slot8` (saved, not automated) pick the card in each bay; a card sits in one bay (the lowest wins). Click a card's
  name (or right-click it, or click an Empty card) for the menu: any card, Empty, Move left or right, In. A card already in another bay
  trades places. Drag a card onto another bay to swap. Swaps fade over 10 ms. Bay VII is always the Side Chapel (tap after bay III).
- **Cards (22 with Empty):** the first eight, plus Vigil, Seal, Strike, Choir, Echoes, Gilding, Shackle, Covenant, Scroll, Shear, Wings,
  Absolve, Pilgrim and Flagellant (`Source/SanctumModules2.h`). Shared analog parts in `SanctumDsp.h`: a birth certificate of tolerances
  per rack (Moon seed, Age), 1/f drift with L/R mismatch, transformer hysteresis, supply sag shared across bays, wear through a session.
  Every card stays inside the distortion budget (default chain -57.6 dB at -18 dBFS, -46.3 dB at -6 dBFS, 1 kHz).
- **Art pipeline:** faceplates are rendered offline, never drawn as vectors in code. `art/rack.py` (numpy + Pillow; `sart.py` materials
  and the light, `sigils.py`, `parts.py`) renders `Assets/plate_<card>.jpg`, the shared knob, toggle, button, lamp and needle sprites,
  and writes `Source/SanctumArt.h` (where every control sits and which frames it uses; generated, do not hand-edit). Flagellant comes from
  `art/flagellant.py`: render it into a folder, then `python3 -I rack.py <that folder>` copies its layers in as `fl_*`. One light from the
  top-left, warm and dim; every control has a base gradient, inner highlight, contact shadow and occlusion; grain and soot on every plate.
  The editor only picks knob frames, turns needles, lights lamps and animates Flagellant's candle, needle, soot and eye.
- Tested offline (317 checks, synthetic). Drawn on Linux in three sets of cards; not yet heard in a host.

## Why it exists
| | Conflagration | The consoles (Chisel, Warden, Vault...) | Sanctum |
|---|---|---|---|
| Job | sound design: make something new | one deep processor each | finish a sound: the everyday insert |
| Routing | free patching, modulation everywhere | one plugin per job | fixed left-to-right chain, one parallel lane |
| Controls | many per module | 20+ per plugin, GAME page, placement | 4 to 10 per module, all on the faceplate |
| A full chain | a patch | 5 to 8 instances, each its own I/O, latency, meters | one instance, one DELTA / MATCH / monitor / latency |

- Chain presets by asset type (Dialogue, Creature, Footsteps, Impacts, UI, Ambience, Music bus, Master) are the main way in.
- It is the entry to the paid line: a module that needs more depth points to its console (Litany to Chisel, Apse to Vault).
- Lighter than stacking consoles: the console-based modules are simplified.
- Overlap: Apothecary's Track mode and Vessel do part of this. Sanctum's answer is LISTEN AND SET for a whole chain (below); Apothecary stays a bus tool.

## The window (board F)
1280 x 720 at design size. Eight **equal bays** of 146 px in a lunchbox (walnut end cheeks, engraved top and bottom frames). No double modules
and no second page: everything a module has is on its faceplate.

**Look: the house style, not the design AI's.** Grimoire tokens from `docs/design-system` (`bg` #120d0f, `bg-raised` #1a1316, `line` #3a2a26,
`line-soft` #2a1f1d, `fg` #e8dfcd, `muted` #a8977c, `accent` #d9622e, `accent-hi` #f08a52, `accent-2` #c9a46a, `accent-3` #c0503f).
- Corners 2 px; borders are `line` hairlines, no drop shadows or bevels (a module's faceplate may have a soft top-to-bottom gradient). From 0.2.0 Sanctum is drawn as a physical console instead (above).
- Type: Cinzel Bold for SANCTUM and module names, IM Fell English SC for labels, keys and preset names, Spectral for values (with units),
  IM Fell English Italic for the function under a name and for hints. All through `sk::kTextScale`; the window opens at `sk::kDefaultUiScale`.
- Value arcs ember on a `line-soft` track; knob caps dark, coloured only where it means something (Litany's bands: ember high, gold presence,
  bone body, blood low; Measure's Gain and Ceiling ember).
- Faceplates: dark (iron, oxblood, black, violet-black) for most; parchment (#e6dcc8) for Hush and Binding, brass (#c9a46a) for Brand.
  On the light ones labels are #4a3a30, values #2a1f1d, tracks #bfb39b.
- Motion as the kit has it (`SkAnim.h`): knobs glide, keys snap; meters and Binding's needle follow the sound; nothing loops for decoration.

**The parts:**
- **Header:** SANCTUM, Input, the chain preset (`< III / XXIV Dialogue, Clean and Close >`; the module names under it on one line, cut with an
  ellipsis), Output, DELTA, MATCH, MON (Binaural / Lo/Ro / Lt/Rt / Mono / 7.1, as on the consoles), LOW LATENCY, BYPASS ALL.
- **A bay:** screws top and bottom, a grip (six dots; drag to move), a power light, the name and function, the controls, a bottom row with the
  slot numeral, the IN key and the module's own preset `< >`.
- **Bypassed:** IN unlit, the light off, the whole bay at 42 % (the house rule for inactive controls).
- **Empty bay:** dashed hairline, a `+` key, "raise an altar"; opens the module picker.
- **The Side Chapel:** the parallel module sits in a bay like any other, with a gold `chapel` tag; the footer says where it taps from, where it
  returns and how much of it is mixed in. One chapel module at most. Since 0.10.1 its Blend slider sits on bay VII's own bar, right of the
  card's preset chooser (`kBlendW` 96 points); the dry chain always passes, so Blend only adds the chapel on top of it.
- **Case (0.11.0):** a Blender render, `Assets/rack_frame.jpg` from `art/blender/rack_frame.py`: walnut cheeks, a brass top rail with the bays' tapped holes
  and a slot for the engraving, leather behind the bays, an iron footer plate. The editor draws the bay shadows, the rail text and the footer panels on it.
- **Footer:** The Side Chapel line (with Blend's share), latency, a 7.1 output meter with LUFS and true peak, the credit line.

**Taken from the design AI's pass:** the bay layout, parchment and brass for Hush, Binding and Brand, the S CUT readout under Hush, Measure's
screen with the LUFS figure. **Not taken:** 10 to 22 px radii, drop shadows and bevels, JetBrains Mono labels, unused success / warning /
error colours. It did not know the house rules (`docs/design-system/README.md`).

## Modules (21 at 1.0; names are first guesses)
Console-based modules take the console's engine with fewer controls; new ones are new engines (plain C++, tested offline like every `*Dsp.h`).

| Module | Function | From | Controls |
|---|---|---|---|
| Veil | Filter | Vane | High Pass, Low Pass, Slope (12 / 24 / 48), Drive |
| Litany | EQ | Chisel | 4 bands (Gain, Freq), Bell / Shelf |
| Binding | Clean compressor (no colour since 0.9.0) | Chisel | Character (Opto / VCA / FET / Glue, a `< >` picker), Threshold, Ratio, Attack, Release, Makeup, Auto, SC HP, needle meter |
| Vigil | Gate | Warden | Threshold, Range, Attack, Release, AUTO |
| Hush | De-esser | Warden | Frequency, Amount, AUTO, Listen |
| Seal | Limiter | Warden | Ceiling, Release, Gain |
| Brand | Saturator | Fray / Anvil | 6 types, Drive, Tone, Mix, Auto Gain |
| Strike | Transient | Anvil / Temper | Attack, Sustain, Speed |
| Undertow | Weight | Thud | Weight, Tune, Make Room |
| Choir | Chorus / Doubler | Chantry (retired) | Voices, Width, Rate, Mix |
| Echoes | Delay | Prism | Time / Sync, Feedback, Tone, Ping Pong, Mix |
| Apse | Reverb | Vault | Room (`< >`: Chamber, Small Hall, Cathedral, Plate, Crypt, Forest), Size, Decay, Pre-delay, Mix, Duck, Freeze, decay window |
| Gilding | Colour EQ | new | Low Boost / Atten / Freq, High Boost / Atten / Freq |
| Shackle | Character Comp | new | Opto / VCA / FET, Squeeze, Attack, Release |
| Covenant | Bus Glue | new | Threshold, Ratio, Auto Release, Mix |
| Scroll | Tape | new | Drive, Wow / Flutter, Head Bump, Hiss, 15 / 30 IPS |
| Shear | Clipper | new | Soft / Hard / Tape, Ceiling, Input, Output, Link, IN / CLIP / OUT ladders |
| Wings | Width | new | Width, Bass Mono, Below, Mono Check |
| Absolve | Resonance Tamer | new | Depth, Focus, Speed, Range |
| Measure | Loudness Target | new (Hallmark's guard) | Target (-14 / -16 / -18 / -23 LUFS), Gain, Ceiling, Release, Look-ahead, True Peak |
| Pilgrim | Distance | new (game) | Distance, Air Loss, Room (the kit's Distance curve, `SkDistance.h`) |

Binding is the clean one since 0.9.0 (its characters differ in movement only), which keeps it apart from Shackle (colour), Flagellant (character) and Covenant (bus).

## Chain features
- **DELTA:** the whole chain against the dry input. **MATCH:** the output held at the input's loudness (as Matterize's MATCH: K-weighted). Since 0.15
  it is off for a new rack and works both ways (up to +12 dB, never past the input's own peaks); it was on and turned down only, which
  took the level out of every boost. Both work on the whole chain, not per module.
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
  until the project is reopened). No module needs more than 32.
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
4. The processor (slots, Side Chapel, DELTA / MATCH, latency, state), then the window from board F.
5. Chain presets; the folder, a `CMakeLists.txt` line, `build-rack.yml`, `tools/gen-build-sets.py`, a `VERSIONS.md` row, VST3 categories and
   `Common/descriptions.cmake`, a website file.

## Open
- Price, and whether owners of the console bundles (206, 207) get the matching modules or a discount.
- Whether Shackle is folded into Binding's Character picker.
- All 21 at 1.0, or a first set of 12 (Veil, Litany, Binding, Hush, Brand, Gilding, Scroll, Shear, Wings, Apse, Echoes, Measure)?
- Names: every module name above is a first guess.
