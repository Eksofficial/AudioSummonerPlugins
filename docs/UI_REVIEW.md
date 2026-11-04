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

## Seen, not changed (needs a decision)
- Polymorph: preset chip truncates long names ("APPRENTIC."): the fix is in shared `SkCantrip.h` (`PresetChip`), which affects every cantrip.
- DownmixCheck: "7.1"/"5.1" use old-style numerals in the Grimoire font, so they look smaller than "STEREO"/"MONO". Font limitation.

(Entries below are added as each further plugin is fixed.)
