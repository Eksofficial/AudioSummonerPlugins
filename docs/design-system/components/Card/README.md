# Card

A framed group of controls with a numbered header. The Hand frame draws one for every `heading()` on a page.

**When to use.** Any group of two to six rows on a Hand page (Castbound's CHARGE, CAST, PROJECTILE, IMPACT, AURA; Liturgy's THE NOTE, THE CHANT). One heading is one card; the next heading ends it. Do not use for a plugin's own panel (`custom()`): those keep the full page width and no card.

**Anatomy.** A 1px `line` outline, filled from the book's `tint` mixed into `bg-raised` at the top to a darker `bg-raised` at the foot. Header 26px: the book's pip (6px, `accent`), the roman numeral (`accent`, number within the page), the name in `label` style (`fg`, sentence case in Grimoire), then a 1px `accent` hairline at 35% under it, inset 8px. Rows sit inside with a 10px inset. Cards stack with a 6px gap and end 2px below their last row.

**Shape by book.** I: 3px radius. II: 12px on the two top corners (an arch), square below. III: square, with a second hairline 3px inside. IV: 14px on the top-left and bottom-right corners only (a leaf).

**Page budget.** A page holds 440px: each card costs 32px for its header and gap plus its rows (26px each, 31px for a one-row choice grid).

**Code.** `Page::paintCard` in `SkUI.h`; `Editor::heading` starts a card and `Editor::finish` closes the last one.
