Outlined preset selector: the preset's sigil and name on the left, previous and next arrows on the right.

**When to use.** One per plugin, top right of the header (262 × 32). Click the name for the menu (factory presets, your presets, Save as new). Arrows step through both lists.

**Anatomy.** `bg-raised` fill, 1px `accent` outline, `radius-sharp` (Classic: `radius-soft` and `accent-hi`), name in the `preset` style. The sigil is a small ring pattern (hub, spokes and chords) derived from the preset name, so the same name always draws the same mark.

**Code.** `MzPresetBar` and `drawSigil` in MatterizeUI.h; the pattern generator is `SummonerKit/SkSigil.h`.