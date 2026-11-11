Two button styles. Both are rectangles with a 1px outline and no shadow.

**Hairline (Matterize, site-style).** A 1px `accent` outline with display-face text; filled `accent` when the state is on. Radius `radius-sharp`. Hover on a hairline adds an 18% accent wash; hover on a filled one moves to `accent-hi`. Text on a filled button is `ink`. Bypass is 112 × 32 and reads "Bypass" or "Bypassed". Never stack two filled buttons in one header. Code: `grimoire::button (g, bounds, text, primary, hover, fontHeight)` in `Common/Source/Grimoire.h`.

**Panel (Warband).** A `bg-raised` fill with a `line-strong` outline, `radius-button` (6px), 11px bold label in `accent` (13.5px in Grimoire). Hover turns the outline `accent`; on turns outline and label `accent-hi`; pressed adds a 30% accent wash. Bypass is 66 × 30; undo and redo are 30 × 30 icon buttons with a curved-arrow glyph in `accent` (30% opacity when disabled). Code: `WtTextButton`, `WtArrowButton` in WarbandUI.h.

Classic in Matterize draws a power icon and an `accent-hi` label instead (amber when bypassed). Pick one style per plugin and keep it; do not mix.