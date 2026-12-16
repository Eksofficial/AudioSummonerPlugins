# Hollow audit (v1.16.0, engine of 1.14.3), 2026-12-14

All numbers come from synthetic impulse responses and noise bursts rendered offline (48 kHz unless stated). Nothing was heard and nothing was run in a DAW. Reference values for materials are the standard published tables quoted from memory (Cox and D'Antonio, Egan, Vorlander, Kuttruff, ISO 354 style), not looked up here: treat them as +-0.03. Tests are in `/tmp/claude-0/s/763476037204/scratchpad/h/` (`phys.cpp`, `phys2.cpp`, `t3.cpp`, `t7.cpp`, `t9.cpp`, `link.cpp`); nothing in the repo was edited.

## Top findings (act on these)
1. **Critical: the coupled chamber can blow up.** 22 of 150 random chamber settings grow without limit (9 of 150 in 1.14.2; the 1.14.3 modulation cut made it worse); another 15 never decay. Repro: default 12x9x4 room, all six walls Stone, Chamber ON, Chamber Material Stone, Size 1.0, Doorway 0.5, Decay 1.0, feed a 0.5 s noise burst at -14 dBFS rms: peak is -9 dBFS at 5 s, +50 dBFS at 10 s, +148 dBFS at 20 s (floats overflow by 60 s). Also: presets "Hall with Chapel" (late tail stuck at about -73 dBFS rms, ring at 191 Hz, never reaches silence) and "Cave with Back Chamber" (-54 dBFS rms at 60-70 s). This is why the existing `hollow_test` Silence check fails.
2. **High: presets do not reset Decay, Brightness, Endless, Natural, Auto Timing, Stereo In, LFE Send** (`presetIdx` in `HollowProcessor.cpp`), and `presetIsEdited()` ignores them, so a preset can sound wrong with no asterisk.
3. **High (workflow): Source and Listener cannot be set in Hollow**, yet Natural Level and Auto Timing depend on them. The S / L dots in the top view are fixed drawings, not the parameters.
4. **Medium: no level control behind Natural / presets.** Natural adds up to +21.6 dB with no compensation (+26 dB total output at 30 m in the Cathedral), presets differ by 25 dB in level, and there is no limiter.

## 1. Realism against room acoustics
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

### Material table (seven bands, 125 Hz to 8 kHz) vs published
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

## 2. Workflow and layout (from `HollowEditor.cpp`, docs/design-system and `website/screens/Hollow.png`, which is v1.15.1)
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

## 3. Bugs (repro, severity)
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

### Checks that passed
- No NaN / inf in 42 presets (impulse and noise), 9 extreme settings (including NaN and out-of-range inputs, 2 m rooms at size 0.25, 60x60x30 at size 4, Endless x4) and 22.05 / 44.1 / 88.2 / 192 kHz.
- CPU: 2.7-4.5 % of one core per instance at 48 kHz (all presets, 10 s of noise), 1.2 % at 22.05 kHz, 11 % at 192 kHz.
- Seed repeatability: same seed gives identical output across runs, re-prepare + reset, a seed change and back, and block sizes 1 / 37 / 64 / 512 / 1000 / 4096; seeds 0, 5, 6 and 999 all differ.
- Presets: all values inside parameter ranges, no duplicate names, positions inside the room.
- Silence: exact zeros after a burst in 2.2 s (Tavern); 44-76 s for 30 s class stone rooms (never for bug 1).
