# UI review log (uishot pass)

Every change made from rendered screenshots (`tools/uishot`), so any of them can be reverted on its own.
Rule: one commit per plugin or per shared-code change, listed here with its hash.
To undo one: `git revert <hash>` (then drop its VERSIONS.md line / version bump if you want the number back).
Nothing here touches DSP, parameters or presets: only layout, drawing and labels.

## Tooling
| Commit | What | Revert impact |
|---|---|---|
| 4428a17, 792eb63, 087c1cc | `tools/uishot/`: offscreen editor screenshot harness (local only; not in the plugin build or any workflow) | none on plugins |

## Plugin changes
| Commit | Plugin / version | Change | Files |
|---|---|---|---|
| 69ee85b | DownmixCheck 1.0.2 -> 1.0.3 | Meter bars 100 -> 88 px tall so the footer text no longer prints over the dB numbers | DownmixEditor.cpp (`drawMeters`) |
| 69ee85b | DownmixCheck | LFE switches 220 -> 190 px wide; gain-reduction readout moved up 6 px (no overlap, no clip) | DownmixEditor.cpp (`resized`, `drawGuardReadout`) |
| 69ee85b | DownmixCheck | Flag labels use `drawFittedText` (down to 70%) so "PHASE COLLAPSE" fits | DownmixEditor.cpp (`drawAnalysis`) |
| 69ee85b | DownmixCheck | Top bar: undo/redo 26 px and moved left; style switch 130 px, bypass 160 px (no overlap) | DownmixEditor.cpp (`resized`) |
| 69ee85b | DownmixCheck | Disabled custom-coefficient knobs alpha 0.35 -> 0.5 | DownmixEditor.cpp (`timerCallback`) |
| 69ee85b | Polymorph 1.7.1 -> 1.7.2 | Species legend: removed the square bullet, text starts at the entry edge (names no longer touch the next entry); herd highlight is a 1 px underline | PolymorphEditor.cpp (legend block) |
| 69ee85b | Polymorph | MENAGERIE / VOCALIZE / MUTATE bars: `labelW` 96 -> 116 (MENAGERIE was clipped) | PolymorphEditor.cpp (bar setup) |
| 01c2bd1 | Masonry 1.1.0 -> 1.1.1 | Surface legend (W E N S FLOOR CEIL 2ND/3RD) starts at x=96 so it no longer prints over the DIRECT label | MasonryEditor.cpp (legend block) |
| 01c2bd1 | Masonry, Pan71 1.0.0 -> 1.0.1 | Credit line ("Made by...") moved to x=260, width kW-520 so it is not under the Headphone Preview switch (same as Hollow) | MasonryEditor.cpp, PanEditor.cpp (`paint`) |
| d81e6ca | Kit (SkCantrip.h `PresetChip`); Bonecrawl, Bramble, Gnomicide, ItsComing, Polymorph, Mimic, GoblinGate, SirLongbody patch-bumped | Preset names longer than the chip fits draw at scale 1 instead of being truncated ("APPRENTIC." -> "APPRENTICE PASTURE"). Names that fit are unchanged. Revert this commit to restore the truncation | SkCantrip.h |
| bd5b731 | Siegecraft, Descent (version bumps are in bf9b2eb) | Siegecraft: empty-bank help text shortened (it was cut off with "..."). Descent: dark panel (`window`, alpha 0.7) behind the start-screen intro paragraph | SiegecraftEditor.cpp, DescentEditor.cpp |
| bf9b2eb | Kit (SkUI.h `TextButton` tab branch); all 14 batch1-3 plugins patch-bumped | Tab names use `drawFittedText` in a 5 px-margin cell (2 px, min scale 0.5, for 7-8 tab rows). Fixes touching/ellipsized tabs in Legion, Siegecraft, Descent, Gauntlet. Revert to restore the old drawText | SkUI.h |

## Seen, not changed (needs a decision)
- DownmixCheck: "7.1"/"5.1" use old-style numerals in the Grimoire font, so they look smaller than "STEREO"/"MONO". Font limitation.

- Weathercaller: the scene is a flat tan block in a dark UI (other kit scenes are dark). May be the idle/offline frame; check in a DAW before touching.
- Kit plugins in general: labels and footers are small (about 8-10 px) and dim; legible at full size, hard at a glance. Not changed.
- Note: the VERSIONS.md lines for the PresetChip change are in 01c2bd1, not d81e6ca.

(Entries above are added as each further plugin is fixed.)

| fb6f40a | Gauntlet 1.3.1 -> 1.3.2 | `drawResults` only when a view exists (idle showed four PERFECT popups); dark backing behind "waiting for audio" | GauntletEditor.cpp |

## Seen on the merged Gauntlet 1.3.x / Descent 1.2.x, not changed
- Gauntlet: the highway baseline ends right against the "LATENCY" readout in the right column; HUD text is very small. (The 8-tab crowding is fixed by the kit tab change; the Descent intro is readable now with the backing panel.)

## Fixes from the review page (2026-11-11), not re-rendered
| Change | Files | Revert impact |
|---|---|---|
| Rite footer: STEREO tag and preset line up 3 px, credit on its own line (kH-18) | SkRite.h | all Rites |
| Rite palette: panel #1a1316, line #3a2a26, ink #e8dfcd, dim #a8977c (system tokens); accents unchanged | SkRite.h (`Palette`) | all Rites look slightly warmer |
| Cantrip kit: four rows use a 19 px pitch (3 rows unchanged) | SkCantrip.h `resized` | Gnomicide, GoblinGate |
| Sieve label width 108; Sporedom SEASON label; Wayfarer row labels and half-size long values | each editor | that plugin |

## Fixes 2 (2026-11-11), not re-rendered
| Change | Files |
|---|---|
| Behemoth hash2 unsigned (undefined behaviour made an optimised build hang) | BehemothEditor.cpp |
| Rite main buttons 12.5 px (was 11.5, wide tracking), status line 11 px | SkRite.h |
| Conflux title fitted; Tongues blurb two lines; Matterize credit right of Delta; Gauntlet baseline stops at x 424 | ConfluxEditor.cpp, TonguesEditor.cpp, MatterizeEditor.cpp, GauntletEditor.cpp |

## Design calls (2026-11-11)
| Finding | Call |
|---|---|
| Sieve empty display | Done: faint example plus a hint line (SieveEditor.cpp) |
| Corruption sun too bright | Done: 28% darker (CorruptionEditor.cpp) |
| Vessel gauge markings | Not done: the liquid height has no defined dB scale; labels would be false. Needs the DSP to say what the height means |
| Wayfarer black band | Not a design problem: the ground is textured (WayfarerEditor.cpp); the band is the first frame before the scene is built. Check in a DAW |
| Legion 8 tabs | Kept: the labels already shrink to fit. A second tab row costs 28 px of the left page. Revisit with the Book II rebuild |
| Portal / kit primary button, Leviathan balance, Harbinger density | Folded into the Book II redesign (docs/BOOK_II_REDESIGN.md) rather than patched one by one |

## Book II chassis (2026-11-12)
Built as frame 2 in SkUI.h and applied to Gauntlet, Castbound, Leviathan, Lich, Loot, Portal. Revert: set the frame argument back to 1 in each editor (the frame code is opt-in and can stay).
