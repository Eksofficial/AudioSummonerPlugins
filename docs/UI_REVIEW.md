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

## Not fixed on main (lives on branch ccr-5e82fb01-hwx88k, unmerged)
- Gauntlet 1.3.0: 8 tabs crammed (the kit tab fix above should help once merged); PERFECT lane text reaches the highway edge; TAKE I / LATENCY readouts touch the baseline; Lorenz trail crosses "waiting for audio".
- Descent 1.2.0: gold trail crosses the intro text.
