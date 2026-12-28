# Room plugins audit: Masonry, Atlas, Hollow (2026-12-14)

All numbers are SYNTHETIC (offline impulse responses, noise, formulas). Nothing was heard and nothing was run in a DAW. Published material values are quoted from memory, not checked against a copy. Per-plugin notes with full tables: `audit_rooms_masonry.md`, `audit_rooms_atlas.md`, `audit_rooms_hollow.md`.

## Second audit: Masonry and Hollow as a pair (2026-12-22, Masonry 1.23.0, Hollow 1.22.0)
All synthetic. The list of faults and fixes is in VERSIONS.md under the same versions; this keeps the numbers.

| Room | Tail in series, stereo | with After Masonry | 7.1 | with After Masonry |
|---|---|---|---|---|
| Tavern | +2.9 dB | -0.3 | +0.1 dB | -0.7 |
| Stone Hall | +5.5 | -0.6 | +1.7 | -0.5 |
| Cathedral | +8.9 | -1.2 | +6.1 | +1.4 |
| Throne Room | +7.9 | -0.9 | +3.2 | -0.6 |
| Padded Booth | +1.7 | +0.5 | +0.1 | -0.2 |

- **After Masonry**: input gain 1 / sqrt(1 + s x E), where E is the reflections' energy (`earlyEnergy` in `SkRoom.h`, within 1.1 dB of what Masonry plays) and s is the share that reaches Hollow's (L+R)/2 input: 0.38 on a stereo track, 0.08 on a surround one (only the front pair is heard). It assumes Masonry at its default level and 100 % of its reflections in the signal: a low Mix in Masonry makes it turn down too much.
- **Natural Level is right**: against the dry sound as it plays (a centred sound on L and R, energy 2) the 1 kHz tail is within +0.4 / -2.4 dB of theory over 30 presets. `room_audit.cpp` compared the whole band with a dry energy of 1; its check now uses the 1 kHz octave and both channels. A sound in one channel only gets a tail about 3 dB lower than that.
- **Chain for 7.1**: Masonry, then Hollow, on an 8-channel track. The front pair feeds the tail unless Hear All Channels is on.
- **Still weak**: After Masonry does not read Masonry's Mix, Exaggerate or Reflect (it follows Room Level since Hollow 1.27.0); four bounces off the same surface are up to 1.9 dB off the table; room modes are still not modelled.

## Summary

| | Workflow | Layout | Clarity | Design-system | Physics |
|---|---|---|---|---|---|
| Masonry 1.17.1 | 7 | 6 | 6.5 | 6 | Early reflections realistic; porous bass, air above 4 kHz, Plaster / Water off |
| Atlas | 6.5 | 5.5 | 6.5 | 6.5 | RT60 +4 to +13 % of Eyring; critical distance and wall / door losses off; rooms not coupled |
| Hollow 1.16.0 | 6 | 7 | 6 | 6 | RT60 equals Eyring + ISO air, tail +2 to +4 dB; no modes, no absolute distance level |

## Fix first
1. **Hollow: coupled chamber blows up** (22 of 150 random settings grow without limit; repro: default room, all Stone, Chamber on, Stone, Size 1, Doorway 0.5, Decay 1; presets "Hall with Chapel" and "Cave with Back Chamber" never decay).
2. **Hollow: presets leave Decay, Brightness, Endless, Natural, Auto Timing, Stereo In, LFE alone** and the edited mark ignores them; Masonry has the same gap (Exaggerate, Brightness, Giant, Physical).
3. **Atlas: link rewrites saved scenes** (overlapping rooms in 13 of 14 multi-room scenes); KEEP LEVEL overflows the WORLD panel.
4. **Hollow: Source and Listener cannot be set**, so Natural Level and Auto Timing only work linked to Masonry.
5. **Shared material table:** Plaster (the default wall) and Water are 3 to 6x too absorbent; porous surfaces lose bass in Masonry.
6. **Level:** Hollow Natural at 30 m adds +26 dB; Masonry wet reaches +13.9 dB over dry; no limiter in either.
7. Strip headers are stale in both Masonry and Hollow.

---

# Masonry

All numbers are SYNTHETIC (impulse responses, noise, formulas). Nothing was heard in a DAW. The published absorption values are quoted from memory of Kuttruff / Vorlander / Cox tables, not checked against a copy. Tests live in the session scratchpad, not in the repo; the existing `masonry_test` (ALL PASS) and `masonry_cinema_test` (all ok) were re-run. Masonry is early reflections only (no tail): RT60 belongs to Hollow.

### 1. Realism

| Item | Measured | Reference | Verdict |
|---|---|---|---|
| Image-source timing, orders 1..4 (3 rooms, seed 0, Diffuse 0) | max error 0.000 ms | independent image-source model | Realistic |
| Image-source level | mean -0.2 dB, max 1.1 dB low | 1/r, product of reflectances | Realistic (the max is the 0.85+0.15cos(elevation) tilt, by design) |
| Bounce order 4 | order 1: 6/6 images kept, 2: 16-18/18, 3: 32-35/38, 4: 37-41/66 (cap 96 taps; Stereo Sources cap 64) | all images to order 4 | Plausible: order 4 is only 60 % present; every one of the 33 room presets sits on the 96 cap |
| Early field length | last tap at 33 ms (5x4x2.7), 69 ms (12x9x4), 134-156 ms (Stone Hall), 230-272 ms (Cathedral) | RT60 Eyring 0.45 / 1.51 / 12.8 / 27.2 s (Sabine 0.50 / 1.60 / 13.0 / 27.7) | Realistic until the cutoff, then empty. Energy per 25-100 ms bin is within 0.5-0.8 dB of an ideal specular field up to the last tap, then 8-10 dB short |
| RT60 | no tail by design | Sabine / Eyring | N/A (Masonry); the shared table gives the Eyring values above to Hollow |
| Per-band loss of one reflection (floor tap, rendered, 125 Hz to 8 kHz) | Stone, Flagstone, Vaulted, Metal, Water, Plaster, Wood: 0.0-0.8 dB from 10log(1-alpha); Glass up to 1.4 dB | shared alpha7 table | Realistic |
| Same, porous: Carpet, Tapestry, Earth | 125 Hz: -2.3 / -2.7 / -1.4 dB too dead; 250 Hz: -1.8 / -1.8 / -1.2 | table (low bands reflect more than mids) | Off at low frequencies |
| Four bounces, porous (engine's lumped LP+HP vs true cascade) | Carpet -9.1 dB at 125 Hz, Tapestry -10.7, Earth -5.7; +2 to +3.6 dB too bright at 2-4 kHz | (1-alpha)^4 per band | Off. Cause: physicalSurface() can only filter (HP/LP), it cannot make bass reflect more than the mid band, and one lumped LP at fc/sqrt(n) is shallower than n cascaded ones |
| Air absorption (path 100 m) | 1 kHz -0.17, 4 kHz -2.2, 8 kHz -5.5, 16 kHz -10.5 dB | ISO 9613-1, 20 C 50 %: -0.47, -3.0, -10.5, -36 dB | Plausible to 4 kHz, Off above (one-pole, 6 dB/oct instead of f^2) |
| Distance law, floor reflection vs 1/path | within 0.15 dB from 4 m up, -1.3 dB at 0.1-0.5 m | -6 dB per doubling | Realistic. The dry sound is not attenuated (host path); only reflections relative to it follow direct/path |
| Direct-to-reverberant, Stone Hall 16x30x10 | full image field matches theory within 0.9 dB (reference check). Masonry's early field is 7-11 dB under it; slope 4.5 dB per doubling (theory 6) | 16 pi r^2 (1-a)/(S a); critical distance 1.1 m | Plausible as an early-only field; its own 0 dB point is 3.0 m, not 1.1 m, so a tail must come from Hollow |
| Flutter echo (8 m, metal W/E) | pure-axis taps 12.6, 23.9, 41.2, 58.6, 70.2, 87.6 ms and -10.1 to -24.6 dB, all equal to the ideal | 2W/c = 46.6 ms period | Realistic to the 4th bounce, then it stops (real one runs for the RT60) |
| Slapback timing | 2d/c exact, 10-170 m | 2d/c | Realistic |
| Slapback level / repeats | first echo level ignores distance (25 to 100 m: -3.0 dB both); repeats fall linearly in dB (-3, -13, -23) | -12 dB for 4x distance; 1/n and R per bounce (-3, -9.7, -14) | Off physically, fine as an art control |
| Open air walls | W/E/N/S: far wall 24 m out, 0.55 | none or a far echo | Plausible. The ceiling is not treated the same (bug 3) |

Material table vs published (125 Hz to 4 kHz, worst band):

| Material | Worst difference | Verdict |
|---|---|---|
| Glass | 0.00 | Realistic |
| Stone, Metal, Flagstone, Vaulted | 0.01-0.02 (4 kHz up to 2x) | Realistic |
| Tapestry | 0.17 at 1 kHz (0.55 vs 0.72) | Plausible |
| Carpet | 0.16 at 500 Hz (0.30 vs 0.14) | Plausible (between thin and thick pile) |
| Earth | 0.20 at 1 kHz | Plausible |
| Wood | 0.10 at 4 kHz (0.20 vs 0.10) | Plausible |
| Plaster (the default for four walls) | 0.15 at 4 kHz (0.18 vs 0.03); 500 Hz to 2 kHz 2-3x high, and it rises with frequency, unlike plaster | Off above 500 Hz. Matters mostly for Hollow's RT (about 2x short), per bounce here it is 0.4 dB |
| Water | 0.09 (0.12 vs 0.025 at 4 kHz, 4.8x) | Off |

### 2. Workflow, layout, clarity (window drawn on Linux, 989 x 727, 0 layout faults reported)

| Score | /10 | Why |
|---|---|---|
| Workflow | 7 | Plan drag (source, listener, walls, line ends), material per wall with right-click, ALL WALLS, LINKED, undo/redo, user presets, tooltips on every control, double-click reset. Weak: Physical Surfaces, Bounces, Stereo Sources, Centre, LFE are only in the OPTIONS menu, with no state on screen |
| Layout | 6 | Strip section headers are stale: ROOM, TAIL, CHARACTER, OUTPUT are laid out for 9 knobs of 92 px but 12 knobs of 69 px sit under them. In the image TAIL starts over Pre-delay, Exaggerate and Brightness sit under TAIL, Seed sits left of OUTPUT. Dead band under the knobs; the 8 meters have no labels |
| Clarity | 6.5 | Echogram is clear and linked to the plan. Fade-out does nothing in most rooms (bug 4); inactive controls are dimmed without saying why; a fresh instance reads "Tavern *" while the room is 12x9x4 |
| Design-system consistency | 6 | A standalone on the Fab / Grimoire / Slate family, not the Hand, as CLAUDE.md allows. Edge inset 14 px (token 16), header 40 px with 24-26 px buttons (token control height 32). Inactive controls dimmed without a reason in the value slot (design-system content rule) |

### 3. Bugs (engine and link run offline; the processor and editor were read, and the window drawn, not run in a host)

| # | Bug | Repro | Severity |
|---|---|---|---|
| 1 | Strip section headers do not match the 12 knobs | open Room mode, look at the strip (`paint`: cell 92 px, counts 2/3/2/2 = 9; `resized`: 69 px x 12) | Low |
| 2 | Size x Giant pushes delays past the delay line (5.46 s at 44.1-96 k; 5.94 s at 44.1 k) and 95 of 96 taps clamp to its end: 91 % of the wet energy in one burst at 5.46 s | 60x60x30 room, Size 4, Giant 10, Fade 3000, impulse | Low-Medium (extreme settings) |
| 3 | Open-air ceiling is a 0.55 ceiling at room height (the 24 m far-wall offset covers x and y only). Courtyard ceiling tap -15 dB at 40 ms, Flyby -9.4 dB at 16 ms; a sky returns nothing | `computeRoomTargets` loop `a < 2`; load Courtyard or Flyby, read the View | Medium |
| 4 | Fade-out knob changes nothing in the presets (energy identical at 3000, 800, 400 ms on Tavern, Stone Hall, Cathedral, Warehouse, Cave): the window starts at fade/2, the last tap is 55-272 ms. Dead over most of its 10-3000 ms range | set Fade 3000 vs 400 on Cathedral | Low-Medium |
| 5 | Exaggerate, Brightness, Giant and Physical are not in `presetIdx` or `presetParams()`: a preset load leaves them, user presets do not store them, the "edited" mark ignores them (from the code, not run: needs JUCE) | Giant 8, load Cathedral: still 8 | Medium |
| 6 | Defaults do not equal preset 0: new instance shows "Tavern *" over a 12x9x4 room | open a fresh window | Low |
| 7 | Max Order 4 keeps about 60 % of the order-4 images (cap 96; 64 with Stereo Sources, which halves each source's field) | Stone Hall with Stereo Sources: 64 taps | Low |
| 8 | Porous surfaces lose bass (Carpet, Tapestry, Earth 2-3 dB per bounce at 125 Hz, 9-11 dB at four bounces) | section 1 | Medium |
| 9 | Help text says seed 0 has "no random changes at all": with Diffuse 0.3 the taps still move up to 3.0 ms | seed 0, Diffuse 0.3 | Low (text) |
| 10 | Hot wet level: reflected energy up to +13.9 dB over the dry (Cathedral), +13.4 (Prison Corridor); noise at 0.5 amplitude gives a wet peak of 1.73 at Mix 50 %, no limiter | load Prison Corridor, feed noise | Low-Medium |
| 11 | Preset load sets about 44 parameters one by one with `setValueNotifyingHost`: the audio thread can see a new room size with the old positions for a block (clamped, smoothed; code reading) | load Cathedral to Dungeon Cell during playback | Low |
| 12 | Seed means different things: Masonry 0 = exact geometry, Hollow 0 = a seed, and the link shares the number | link a Masonry and a Hollow, set seed 0 | Low |

Passed: all 37 presets finite at 44.1, 48 and 96 kHz; NaN / Inf input leaves no state (peak 0 after silence); 600 random preset changes finite; LFE exact 0 at send 0; same params and seed are bit exact; seed 42 vs 43 differ; block sizes 64, 512, 1000 and random give identical samples; sample rates 22.05 to 192 kHz put the first reflection at the same time; CPU 4.8 % of a core worst preset at 48 kHz (existing test: 3.4 % worst case, 9.8 % at 96 kHz).

SkRoomLink, real `Side` logic run against a stand-in for the few JUCE calls it uses, three instances in one process (two Masonry-like, one Hollow-like): a change reaches all linked instances; idle ticks do not move the version (no ping-pong); an unlinked instance neither follows nor leaks; relinking joins the live room; occupancy and openness set by a Hollow-like peer survive a Masonry-like edit; a seed above 999 settles at 999 on all; room text round trip is exact and garbage, BOM, 1e9 and nan are handled; moves under 0.01 m are not published (by design). Not tested: two processes, the file on Windows, the real timer.

---

# Atlas

All numbers come from synthetic offline tests (noise, sines, impulses) on the plain-C++ engine, `-O2`, 48 kHz. Nothing was heard in a DAW, the window was not run (layout is judged from `website/screens/Atlas.png`, v1.11.2, and from the editor code; no `build-shots/png/Atlas*.png` exists), and the link was tested as a plain-C++ port of the `SkRoomLink.h` timer logic, not with JUCE. Test sources are in the session scratchpad (`t_rt.cpp`, `t_crit2.cpp`, `t_phys.cpp`, `t_wall.cpp`, `t_coup.cpp`, `t_early.cpp`, `t_all.cpp`, `t_fuzz.cpp`, `t_link.cpp`), not in the repo; the repo test `plugins/alternative/Atlas/tests/atlas_test.cpp` passes ("all ok"). Real-world reference values for wall and door loss are typical published ranges quoted from memory, not a measurement.

### 1. Realism (measured vs reference)

| Topic | Measured in Atlas | Reference | Verdict |
|---|---|---|---|
| RT60 per band (impulse, Schroeder T20, bandpassed), 6 rooms, 0.1 to 30 m | 10x8x3 plaster: 1k 1.25 s; 12x9x4: 1.53 s; 20x15x8 stone: 9.7 s; 6x5x2.5 carpet: 0.26 s; 30x20x12 stone: 11.95 s | Eyring + air (ISO 9613): 1.18, 1.47, 8.9, 0.23, 10.9 s | Realistic. 1k and 4k within +4 to +13 %; 4x3x2.5 room +31 % at 1k; 125 Hz in the two big stone halls 16 to 22 % short (17.9 vs 21.2 s) |
| Tail level (reverb vs direct at 1 m, Reference Distance 1 m, white noise, 7.1 power) | 12x9x4: reverb 2.6 dB under direct; 30x20x12 stone: 7.5 dB under; carpet room: 4.6 dB under. Stereo is a further 2.9 dB lower (down-fold) | Eyring critical distance: reverb = direct at 1 m (+0.3 / -1.6 / -0.1 dB) | Plausible. Reverb 3 to 7 dB low, so critical distance is 1.4 to 2x too far (1.4 vs 0.95 m; 2.4 vs 1.21 m); reverb is constant with distance as it should be |
| Critical distance at the DEFAULT Reference Distance (3 m) | 12x9x4: reverb = direct at about 6.5 m; 30x20x12 stone: past 10 m | 0.95 m and 1.2 m | Off at defaults (the room sounds 5 to 7x drier than physics). The 3 m reference is deliberate (1.4.0) but the tail is still calibrated to the 1 m direct level |
| Distance law | 6.0 to 6.1 dB per doubling from 3 m to 150 m | -6 dB per doubling | Realistic |
| Maximum Distance | linear fade from Max to 1.25 x Max, silent beyond (150 m: -51.0 dB; 170 m: -58.7; 188 m: silent) | physics keeps going at 1/r | Plausible (a game convention, not physics) |
| Air absorption (vs 1/r, ISO 9613 20 C 50 %) | 100 m: 1k -0.3, 2k -1.3, 4k -4.3, 8k -10.6 dB. 200 m: 4k -7.1, 8k -15.2 | 100 m: 0.5, 1.0, 3.0, 10.4. 200 m: 5.9, 20.8 | Plausible. Within 1.5 dB to 4k at 100 m; 8k 5.6 dB too bright at 200 m |
| Doppler, listener moving (path) | 1058.25 / 941.75 Hz at 20 m/s; 1116.5 Hz at 40 m/s | f(1 +/- v/c): 1058.3 / 941.7 / 1116.6 | Realistic (exact) |
| Doppler, source moving | 20 m/s approaching 1058.25 Hz; 40 m/s approaching 1116.5 Hz; 40 m/s receding 883.5 Hz | f c/(c-v): 1061.9 / 1132.0 / 895.6 Hz | Plausible. The engine applies the moving-listener law to both, so a moving source is 6 cents off at 20 m/s and 24 cents at 40 m/s |
| Early reflection timing (8x6x3 box, impulse) | 6 of 6 first-order arrivals within 0.01 ms of the image method, after Atlas's own 1.50 ms limiter latency (72 samples, reported to the host) | image method | Realistic |
| Early order and density | 16 voices at most: 14 distinct peaks in 80 ms at order 3 | about 75 echoes by 40 ms and 600 by 80 ms in 144 m3 | Plausible. Sparse (about 6 % of the image count) but the Hollow tail takes over at about 40 ms |
| Scattering | echo energy 3.3 / 3.1 / 2.7 dB re direct at Scattering 0 / 1 / 2 | mirror + scatter should conserve energy | Realistic (loss is the 3 kHz low-pass on the scattered share) |
| Listener / source height | adds to distance (z in the 3-D length and the image method); no elevation panning; z is NOT limited to the room (listener at 10 m in a 3 m room: accepted, level moves 0.6 dB) | height within the room | Plausible; see bug 5 |
| Door, open to closed (1 m door, plaster wall, 4 m path, noise) | 100 %: -0.8 dB; 50 %: -2.1 (125 Hz) to -3.9 (4k); 25 %: -4.5 to -7.8; closed: 9.9 dB at 125 Hz, 10.9 at 1k, 19.3 at 4k, 28 at 8k; same leak for a 0.6 m and a 3 m door | half-open about -3 dB, quarter about -6 dB; closed hollow-core 15 to 20 dB, solid door 25 to 30 dB | Plausible for the opening; Off for the closed door (10 to 11 dB low in the mids, and the leak ignores the door's size and material) |
| Diffraction past a 1 m opening (3 m behind it, source on axis 2 m before) | ray through the opening: 0 dB. 4 m off axis: 125 Hz -14.9, 500 Hz -21.6, 1k -17.6, 4k -22.0 dB | Maekawa at 1k -15.4; at 125 Hz about -8.5 (a 1 m slit hardly shadows 125 Hz); at 4k -21 | Plausible at 1 to 4 kHz; Off at 125 Hz (about 6 dB too much shadow). The loss is one 1 kHz number for all frequencies; only the low-pass varies |
| Wall transmission loss (two touching rooms, Wall Loss 1, noise bands) | Stone 30.0 dB at 125 Hz to 31.8 at 1k, 43 at 4k, 53 at 8k; Plaster 20 / 21 / 29 / 38; Wood 14 / 14.6 / 21 / 29; Glass 16 / 16.8 / 24 / 32; Metal 24 / 25 / 35 / 44; Earth 28 / 30 / 41 / 50; Tapestry 4 / 4 / 5 / 8 | at 1 kHz: brick or concrete wall 45 to 55 dB, plastered partition 35 to 45, wood-stud wall 30 to 35, single glazing 25 to 30, thin steel 25 to 30; loss rises about 5 to 6 dB per octave | Off (10 to 25 dB low for stone, plaster, wood, glass, earth; metal and tapestry close). Flat below 1k, then 6 to 10 dB per octave (mass-law-like at the top only). Done on purpose in 1.6.0 and scaled by Wall Loss 0 to 2 |
| Coupled rooms (double-slope decay) | source in a dry room, listener in a 20x15x8 stone hall through an open 2 m door: the hall's own tail never starts (tail follows the source room and is gone in 1 s). Source in the hall, listener in the dry room: the hall's tail is heard at its own RT (about 10 s) | a live room fed through a door rings at its own RT (double slope) | Off. Coupling is one-way level scaling of each room's own tail, no energy passes between rooms (Hollow's chamber coupling is unused: `chamberOn` stays 0) |
| Impossible doors | arrival 21.92 ms vs real neighbour 21.92 ms, level within 0.1 dB (repo test) | by design | n/a (works as documented) |

### 2. Workflow and layout (from code and the Nov 26 screenshot)

| Score /10 | Why |
|---|---|
| Workflow 6.5 | Good: one plan with drag for everything, snap, magnets, a SELECTED panel with numbers, scenes. Weak: right-click deletes with no confirm; moving a room leaves its doors and sources behind; no typed numbers (every slider is `NoTextBox`); no keyboard, multi-select, copy or undo on the plan; 50 scenes in one flat popup; no category or search |
| Layout 5.5 | KEEP LEVEL overflows the WORLD panel and sits on the THE WALK caption (visible in the screenshot); 8-9 controls in a 160 px panel; the 286 px SELECTED panel is a text block until something is clicked; the plan takes 40 % of the window but shows one small room at the default zoom |
| Clarity 6.5 | Tooltips on every control and a footer status line are good. Outdoor controls stay live when they do nothing and are explained by a footnote; Auto Timing / Timing Scale, Smoothing and Keep Level have no hint of what they do on the panel |
| Design-system consistency 6.5 | Follows the Masonry / Hollow Grimoire family (IM Fell caps, gold accent, credit line, units on values). Off: 14 px inset and 28 / 24 px control height vs 16 / 32 tokens; inactive controls are not dimmed to 42 % with a reason in the value slot; REMOVE and the licence button are hidden, not dimmed; the MATERIALS popup (`ParamPopup`) uses stock JUCE sliders, combo and checkbox; Atlas has its own `At*` widgets instead of the shared ones |

### 3. Bugs (severity, repro)

All repros are synthetic or by reading code; none was seen in a host.

| # | Sev | Finding and repro |
|---|---|---|
| 1 | Medium | KEEP LEVEL overlaps THE WALK. `AtlasEditor::resized`: 9 controls, 5 rows x 31 px + 30 px header = 185 px in a 160 px panel (`ph`). Open the window at any scale |
| 2 | Medium-High | Room link rewrites a saved scene. Port of the timer logic: a linked peer that enlarges Room 1 by 30 % gives overlapping rooms in 13 of 14 multi-room scenes (doors, other rooms and sources do not move); a new Atlas beside a live linked Masonry / Hollow replaces Room 1 and Source 1 of its scene ('Two Rooms and a Door': width 12 to 30, Source 1 x 25.5 to 15.5); re-linking discards the local edit. Link logic otherwise behaves: peer change followed in one tick, no ping-pong (version stable 20 ticks), unlinked instances neither send nor receive, a stale record (peer gone 4 s) is ignored. Not verified: whether a host restores saved state before the first 100 ms tick |
| 3 | Low-Medium | `reset()` and a second `prepare()` do not equal a fresh instance. Two fresh instances are bit-identical (scenes 0, 7, 14 ... 49, rooms seeds fixed per room), but after `reset()` the same input differs by -58 dB (scene 0), -56 (14), -15 (scene 2, 'Two Rooms and a Door') re signal, converging over about 3.5 s; a third run differs from the second. Playback and a later bounce can differ in the first seconds. Cause not traced (Hollow state kept across reset) |
| 4 | Low | Dragging a room's west or north edge past the minimum size slides the room: `mouseDrag` sets X unclamped and Width is clamped to 2 (read from code, not run) |
| 5 | Low | Source and listener height are not limited to the room: listener z 10 m in a 3 m room is accepted and image sources are built from outside the box |
| 6 | Low | Moving a room by its body leaves its doors (they stop being "on a wall" and vanish from the plan with no message), sources and listener behind |
| 7 | Low | Right-click removes a room, door, source or waypoint at once (no confirm; a waypoint closes the path) |
| 8 | Low | + ROOM / + DOOR / + OBJECT do nothing at 4 / 6 / 4 with no disabled state; a new room can overlap an existing one (no check); a new door lands on the first room's east wall at mid-depth, on top of the last one |
| 9 | Low | Wheel over a door (7 px) changes Open instead of zooming; a trackpad scroll across a door opens or closes it |
| 10 | Low | Stereo output has the tail 2.9 dB lower than 7.1 for the same scene (fold-down), so the direct / reverb balance depends on the track layout |
| 11 | Low | Source moved by 256-sample parameter steps at 46 m/s or more (receding) reads 1041 to 1053 Hz instead of 870 to 880; a stepped delay target (reached in one 64-sample tick, then held). Listener paths are smooth. Test-setup limit, not run in a host |
| 12 | Low | `docs/ATLAS.md` is stale: wall losses (stone 45, wood 22, plaster 32), closed door -18 dB, "eight scenes" (50), "twelve strongest of 24" (16 up to order 3), air 5 kHz at 100 m, "free" (paid, 50 CAD), test figures (door 100 % -36.2 dB etc.); `AtlasDsp.h` header still talks about version A / B |
| 13 | Info | Dead or odd code: `ParamPopup` is only used for MATERIALS now |

Checked and fine: all 50 scenes x stereo / 5.1 / 7.1 with loud noise bursts: finite, peak at most -1.00 dBFS (the ceiling), none silent in the front pair except 'Behind the Wall' and 'Greenhouse' in 7.1 where the sound is only in the rear channels (pairwise panning); 24 fuzz runs (random and extreme parameters every 0.25 s, 1 to 8 inputs, up to 7.1): 0 non-finite, 0 over 0 dBFS; source exactly on the listener, overlapping rooms, 60 m door, Open air walls: finite; sample rates 22.05 to 192 kHz finite; 50 scenes load with every door on a wall. A single NaN or Inf input sample poisons the bare engine for about 2.7 s (the ring length), but the kit processor zeroes non-finite input (`SkProcessor.h` line 696) and output. CPU, one core at 48 kHz: default scene 8 % stereo (2 in), 17 % 5.1, 23 % 7.1 (8 in), the worst of the 50; 22 % at 192 kHz stereo; no denormal cost with flush-to-zero (the processor sets it; without it silence after a tail costs up to 3x).

---

# Hollow

All numbers come from synthetic impulse responses and noise bursts rendered offline (48 kHz unless stated). Nothing was heard and nothing was run in a DAW. Reference values for materials are the standard published tables quoted from memory (Cox and D'Antonio, Egan, Vorlander, Kuttruff, ISO 354 style), not looked up here: treat them as +-0.03. Tests are in `/tmp/claude-0/s/763476037204/scratchpad/h/` (`phys.cpp`, `phys2.cpp`, `t3.cpp`, `t7.cpp`, `t9.cpp`, `link.cpp`); nothing in the repo was edited.

### Top findings (act on these)
1. **Critical: the coupled chamber can blow up.** 22 of 150 random chamber settings grow without limit (9 of 150 in 1.14.2; the 1.14.3 modulation cut made it worse); another 15 never decay. Repro: default 12x9x4 room, all six walls Stone, Chamber ON, Chamber Material Stone, Size 1.0, Doorway 0.5, Decay 1.0, feed a 0.5 s noise burst at -14 dBFS rms: peak is -9 dBFS at 5 s, +50 dBFS at 10 s, +148 dBFS at 20 s (floats overflow by 60 s). Also: presets "Hall with Chapel" (late tail stuck at about -73 dBFS rms, ring at 191 Hz, never reaches silence) and "Cave with Back Chamber" (-54 dBFS rms at 60-70 s). This is why the existing `hollow_test` Silence check fails.
2. **High: presets do not reset Decay, Brightness, Endless, Natural, Auto Timing, Stereo In, LFE Send** (`presetIdx` in `HollowProcessor.cpp`), and `presetIsEdited()` ignores them, so a preset can sound wrong with no asterisk.
3. **High (workflow): Source and Listener cannot be set in Hollow**, yet Natural Level and Auto Timing depend on them. The S / L dots in the top view are fixed drawings, not the parameters.
4. **Medium: no level control behind Natural / presets.** Natural adds up to +21.6 dB with no compensation (+26 dB total output at 30 m in the Cathedral), presets differ by 25 dB in level, and there is no limiter.

### 1. Realism against room acoustics
Hollow is the late tail only: no direct sound, early reflections or Doppler (Masonry / Atlas own those).

| Item | Measured | Reference | Verdict |
|---|---|---|---|
| RT60, engine model (View rt7) vs Eyring + ISO air | identical within 0.7 % in 5 rooms, 7 bands | Eyring | **Realistic** (by construction) |
| RT60, rendered (T20, octave filters) vs Eyring, default Axis 0.5 | +5 to +18 % (hall 1 kHz 1.65 s vs 1.47 s; cathedral 1 kHz 17.2 vs 15.5 s; 4 kHz 4.95 vs 4.19 s with a steep filter) | Eyring; Sabine is +6 to +40 % above Eyring | **Realistic** |
| RT60 vs image-source truth (rigid specular box) | hall 1 kHz 1.65 vs 1.84 s; cathedral 17.2 vs 16.6 s; living room (carpet floor) 0.51 vs 0.77 s | image sources | **Plausible** (a box with one soft surface rings longer than Eyring; Hollow sits between) |
| Decay limits | 125 Hz cathedral 31 s vs 51 s physical (30 s cap); dead booth (3x2.5x2.4, carpet, tapestry) measures 0.11 s at 4-8 kHz vs 0.06-0.08 s | n/a | **Plausible** (cap is at 30 s; a floor of about 0.1 s) |
| Frequency-dependent decay (7 octaves, 125 Hz to 8 kHz) | follows the table; the old audit's "three bands" is fixed | per-octave Eyring | **Realistic** |
| Air absorption | engine vs ISO 9613-1 (20 C, 50 % RH): 250 Hz to 8 kHz within 1 %; 125 Hz 0.00009 vs 0.00010 | ISO 9613-1 | **Realistic** (main room). Chamber and exterior still use a 3-band set (0.0018 at mid vs 0.0011 at 1 kHz; 0.010 for 4 and 8 kHz vs 0.0068 / 0.024): **Plausible** |
| Early reflections | none in Hollow. Auto pre-delay: first output sample 5.6-42 ms vs first-reflection excess 0.7-4 ms (clamped at 2 ms, then onset ramp) | image-source timing | **N/A**; tail onset is later than the first reflection by design |
| Echo density (normalised, 1 = Gaussian) | closet 0.98 at 40 ms; hall 0.81 at 40 ms, 1.00 at 80 ms; stone hall 0.98 at 80 ms; cathedral 0.81 at 80 ms | mixing time about sqrt(V) ms (3, 21, 69, 190 ms) | **Plausible** (late in small rooms, early in cathedrals) |
| Direct-to-reverberant ratio, critical distance | View critical distance within 1-2 % of sqrt(R/16 pi) (hall 0.98 vs 0.99 m, cathedral 1.25 vs 1.27 m). Rendered tail is hotter than theory by +2.9 / +2.5 / +1.9 dB (hall 250 Hz / 1 kHz / 4 kHz) and +4.1 / +2.8 / -0.5 dB (cathedral); effective critical distance about 0.7x the shown one | Kuttruff R/D = 16 pi r^2 (1-a) / (S a) | **Plausible** |
| Distance law | tail/dry rises exactly +6.0 dB per doubling from 1 m to 32 m; flat below 1 m (clamp r >= 1 m, gain 0.05..12) | -6 dB per doubling direct, reverb constant | ratio **Realistic**; the dry sound is never attenuated, so absolute level **Off** (see bug 4); below 1 m **Off** |
| Modal behaviour, 2.5x2x2.4 to 4x3x2.5 m | no energy preference at axial modes c n / 2L (mean -7 to -33 dB vs the local average, where real rooms show +6 to +12 dB peaks); Schroeder frequencies 290-870 Hz | room modes below the Schroeder frequency | **Off** (statistical tail only; fine for a late tail, wrong for small-room low end) |
| Doppler | not present | n/a | **N/A** (Atlas) |
| Occupancy | 0.42 m2 per person at 1 kHz, up to V/8 people | seated/standing person 0.2-0.5 m2 | **Plausible** |
| Presets (42) vs real rooms | mid RT: Tavern 0.50 s, Library 0.71 s, Cellar 0.60 s (fine); Stone Hall 8.8 s, Chapel 6.3 s, Warehouse 13.3 s, Cathedral 16.3 s with 30 s at 125 Hz (real cathedrals 5-10 s mid, big halls 2-5 s) | published RT of such rooms | small rooms **Realistic**; large stone rooms **Plausible but long** (alphas are for an empty, sealed vault) |

#### Material table (seven bands, 125 Hz to 8 kHz) vs published
| Material | Hollow alpha | Published (typical) | Verdict |
|---|---|---|---|
| Stone | .02 .02 .03 .03 .04 .05 .07 | unpainted brick .03 .03 .03 .04 .05 .07 | Realistic |
| Flagstone / Vaulted stone | .01 .02 .02 .03 .03 .04 .05 / .01 .015 .015 .02 .03 .04 .06 | stone, tile, sealed masonry .01-.02 mid, .02-.05 high | Realistic |
| Glass | .35 .25 .18 .12 .07 .04 .03 | window glass .35 .25 .18 .12 .07 .04 | Realistic |
| Metal | .04 .03 .03 .02 .03 .03 .04 | sheet metal .01-.05 (panel resonance at low ignored) | Realistic |
| Open air | 1.0 | 1.0 | Realistic |
| Carpet | .05 .15 .30 .45 .55 .65 .70 | heavy carpet .02 .06 .14 .37 .60 .65; on underlay .08 .24 .57 .69 .71 .73 | Realistic |
| Tapestry | .14 .30 .45 .55 .60 .65 .65 | heavy drape .14 .35 .55 .72 .70 .65 | Plausible (mids a little low) |
| Earth | .10 .15 .25 .35 .45 .55 .60 | packed soil / gravel .15 .25 .40 .55 ..; grass is higher | Plausible |
| Wood | .28 .25 .20 .18 .17 .20 .22 | panelling on battens .28 .22 .17 .09 .10 .11; wood floor .15 .11 .10 .07 .06 .07 | Plausible (mid / high 1.5-2x; raised on purpose in 1.7) |
| **Plaster** (the default wall) | .13 .12 .10 .12 .15 .18 .20 | plaster on brick .01 .02 .02 .03 .04 .05; lath and plaster .14 .10 .06 .05 .04 .03 | **Off**: 3-6x too absorbent from 1 kHz up, so the default hall is dull at 4 kHz (0.96 s) |
| **Water** | .02 .05 .06 .07 .09 .12 .15 | pool surface .008 .008 .013 .015 .020 .025 | **Off**: 3-6x too absorbent |

### 2. Workflow and layout (from `HollowEditor.cpp`, docs/design-system and `website/screens/Hollow.png`, which is v1.15.1)
| Score | /10 | Why |
|---|---|---|
| Workflow | 6 | 42 presets, undo/redo, live link, tooltips and a clear top-to-bottom order. Held back by the faults below. |
| Layout | 7 | Display row, room / chamber / opening panels, knob strip: balanced. Duplicate Size, wrong strip headers, 38 px dead space in the ROOM panel, a big panel for one Occupancy knob. |
| Clarity | 6 | The "energy decay curve" is only the model's straight line (no per-band curves although the engine has 7 bands); fixed S / L dots; stale labels; hidden effects. |
| Design-system consistency | 6 | Slate / Grimoire skin and credit line are right. Against `docs/design-system`: controls 18-20 px tall (spec 32), edge inset 14 px (spec 16), captions 8-9.5 pt, inactive controls dimmed to 40 / 50 % (spec 42 %) with no reason in the value slot, round thumbs (spec diamond), five controls hidden in a menu ("never hide a control"). Standalones are not covered by the system, so this is a mild deduction. |

Specific faults:
- **Strip headers are wrong.** Sections are ROOM (3 knobs), TAIL (3), OUTPUT (2) over 11 knobs: Endless and Low Decay sit under OUTPUT, High Decay, Mix and Output have no header (`sections[]`, `kStripKnobs = 11`).
- **Size appears twice** (slider in the ROOM panel and knob in the strip, same parameter); "ROOM" is also a heading twice.
- **Source / Listener (6 parameters) have no control**; S / L are drawn at 0.33 / 0.66 depth whatever the parameters are (so after a link from Masonry the sketch is wrong). `View.criticalDistance` and `naturalDb` are never shown, so Natural is blind.
- **Options menu hides Stereo Input, Natural Level, Auto Timing, LFE Send and Seed**; its tooltip lists only stereo input, LFE and seed. With Auto Timing on (default) the Pre-delay and Onset knobs read "10 ms / 40 ms" but are x1 multipliers; the real times are not shown.
- **Opens as "Tavern *"** with the default 12x9x4 hall (preset 0 is never applied), so the name does not match the room.
- Stale text: RT rows "LOW <250 / MID 1k / HIGH >4k" and the Low / High Decay help ("below 250 Hz", "above 4 kHz") vs real crossovers of 350 Hz and 2.8 kHz; "ROOM LINK (with Masonry)" omits Atlas; "fl" / "ce" legend; Axis Amount vs ANISOTROPY jargon.
- Dimming is inconsistent: chamber controls 40 %, Outside Level 50 %, Outside Type and Open Speed never dimmed when Openness is 0.
- Dead code: `setStatus()` is never called (status row at y+220 of the ROOM panel is empty), `chooser`, `lastFolder`, `RoomFiles.h`.

### 3. Bugs (repro, severity)
| # | Sev | Bug and repro |
|---|---|---|
| 1 | **Critical** | Chamber instability, see top finding 1. Peaks in the 150-config run (45 s render) range from +4 dBFS to +558 dBFS. 150 random settings, from a 0.5 s burst: Stone 3/10 unstable, Vaulted stone 4/14, Flagstone 3/10, Metal 4/16, Water 4/13, Earth 3/17, Wood / Plaster / Glass / Carpet 0. No test covers it (`hollow_test` only tries a plaster hall). Idle shutdown then never fires (CPU stays at 3.4 % for a plateau). Suggested direction (not verified): enforce k12 * k21 < r1 * r2 per band including the 30 s caps, or a loss margin, or restore some modulation, plus a soft ceiling before the output as a last resort. |
| 2 | High | Preset leak (see top 2). Also Pre-delay / Onset stored in ms are multipliers under Auto Timing: Cathedral (30 / 90 ms) starts at 44.9 ms instead of 68.9 ms, Stone Hall 23.9 vs 38.3 ms. Repro: set Endless 1, load "Tavern": it still rings endlessly and shows no asterisk. |
| 3 | High | Source / Listener not editable (see section 2). Natural Level is only usable with Masonry linked. |
| 4 | Medium | Level: output power vs the dry input in the Cathedral at default Mix 35 %: tail +4.3 dB over the input (Warehouse +4.6, Stone Hall +3.0, Party Next Door -20.8 dB); a -18 dBFS rms program peaks at about -0.4 dBFS. Natural at 30 m: +26 dB total. Tail +12 dB: +23 dB. Output can reach +30 dBFS in extreme settings. |
| 5 | Medium | Strip headers (section 2). |
| 6 | Low-Medium | Link: each remote edit applies 19 parameters as one undo step: 30 edits give 30 undo steps (cap 100) and clear Redo; likely also writes automation with write / latch on (from `applyAsOneUndo`, not tested in a host). |
| 7 | Low | Link (tested with the real `SkRoomLink.h` on JUCE core / events / data structures, no host): link, unlink and relink work as documented. Faults: (a) simultaneous edits in one 100 ms window: the follower's edit is discarded; (b) a one-step change of Occupancy or Openness from 0 to 0.01 is not sent (threshold `> 0.01f` in `same()`); (c) relinking takes the others' room and drops local changes silently; (d) if the file cannot be mapped, the button still says LINKED; (e) out-of-range records are clamped correctly (checked). |
| 8 | Low | Mono input is fed to the dry L and R at gain 1.0 (`render (..., 1.0f, ...)`; the stage documents 0.7071 for a mono source): +3 dB vs stereo (from code, not measured). |
| 9 | Low | Plugin reports a 30 s tail; Endless runs to 120 s and the Cathedral needs 76 s to silence. |
| 10 | Low | `HollowDsp.h` header comment says air 0.00115 / 0.0058, code has 0.0018 / 0.010 (chamber / exterior). |
| 11 | Info | Existing tests: `hollow_new_test`, `hollow_cinema_test` pass; `room_test` passes (needs `-I plugins/standalones/Masonry/Source`, which the recipe omits); `hollow_test` has 1 FAIL (Silence, caused by bug 1); `room_audit` check "natural tail within 2.5 dB" fails for the Cathedral (3.2 vs 7.5 dB at 3 m) because it compares broadband energy with a 1 kHz theory: per octave the engine is -0.5 to +4 dB, so the test is wrong, not the engine. |

#### Checks that passed
- No NaN / inf in 42 presets (impulse and noise), 9 extreme settings (including NaN and out-of-range inputs, 2 m rooms at size 0.25, 60x60x30 at size 4, Endless x4) and 22.05 / 44.1 / 88.2 / 192 kHz.
- CPU: 2.7-4.5 % of one core per instance at 48 kHz (all presets, 10 s of noise), 1.2 % at 22.05 kHz, 11 % at 192 kHz.
- Seed repeatability: same seed gives identical output across runs, re-prepare + reset, a seed change and back, and block sizes 1 / 37 / 64 / 512 / 1000 / 4096; seeds 0, 5, 6 and 999 all differ.
- Presets: all values inside parameter ranges, no duplicate names, positions inside the room.
- Silence: exact zeros after a burst in 2.2 s (Tavern); 44-76 s for 30 s class stone rooms (never for bug 1).

## Status and re-score (2026-12-14)

Fixed: the seven items except 5 (left on purpose), plus typed values, grouped scene menu, tighter FIT, EDC band lines, Auto Timing readout, labelled meters, strip headers, mono dry level, tail length, docs. Offline tests pass; all three windows drawn on Linux with 0 layout notes. Nothing was heard in a DAW; scores are my own judgment.

| | Workflow | Layout | Clarity | Design-system |
|---|---|---|---|---|
| Masonry | 8 | 7.5 | 8 | 6.5 |
| Atlas | 7.5 | 7 | 7.5 | 7 |
| Hollow | 8 | 8 | 8 | 6.5 |

Still below 8: design-system (32 px controls, 16 px inset, dimming reasons, Atlas's own widgets need a layout rework), Atlas layout, and the physics items left alone (wall/door loss, porous bass, air above 4 kHz, room modes, Plaster/Water).

## Design-system rework (2026-12-14)

Hollow, Masonry and Atlas now follow the tokens: 16 px inset, 32 px controls, 48 px header, 8 px gaps, dimming to 42 % with the reason in the value slot (`SkMetrics.h`, `FabSwitch::setReason`). Windows drawn on Linux, 0 layout notes; engines untouched, tests pass. Not seen in a DAW. Re-score (my judgment): design-system Masonry 8, Hollow 8, Atlas 8; Atlas layout 7.5. Atlas still uses its own At* widgets (same metrics, not the shared class).
