# Masonry 1.17.1 audit (2026-12-14): realism, workflow and layout, bugs

All numbers are SYNTHETIC (impulse responses, noise, formulas). Nothing was heard in a DAW. The published absorption values are quoted from memory of Kuttruff / Vorlander / Cox tables, not checked against a copy. Tests live in the session scratchpad, not in the repo; the existing `masonry_test` (ALL PASS) and `masonry_cinema_test` (all ok) were re-run. Masonry is early reflections only (no tail): RT60 belongs to Hollow.

## 1. Realism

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

## 2. Workflow, layout, clarity (window drawn on Linux, 989 x 727, 0 layout faults reported)

| Score | /10 | Why |
|---|---|---|
| Workflow | 7 | Plan drag (source, listener, walls, line ends), material per wall with right-click, ALL WALLS, LINKED, undo/redo, user presets, tooltips on every control, double-click reset. Weak: Physical Surfaces, Bounces, Stereo Sources, Centre, LFE are only in the OPTIONS menu, with no state on screen |
| Layout | 6 | Strip section headers are stale: ROOM, TAIL, CHARACTER, OUTPUT are laid out for 9 knobs of 92 px but 12 knobs of 69 px sit under them. In the image TAIL starts over Pre-delay, Exaggerate and Brightness sit under TAIL, Seed sits left of OUTPUT. Dead band under the knobs; the 8 meters have no labels |
| Clarity | 6.5 | Echogram is clear and linked to the plan. Fade-out does nothing in most rooms (bug 4); inactive controls are dimmed without saying why; a fresh instance reads "Tavern *" while the room is 12x9x4 |
| Design-system consistency | 6 | A standalone on the Fab / Grimoire / Slate family, not the Hand, as CLAUDE.md allows. Edge inset 14 px (token 16), header 40 px with 24-26 px buttons (token control height 32). Inactive controls dimmed without a reason in the value slot (design-system content rule) |

## 3. Bugs (engine and link run offline; the processor and editor were read, and the window drawn, not run in a host)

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
