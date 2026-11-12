# Hand frame

The window for the kit's big plugins (`EditorSpec::frame = 2`): the Codex layout with every heading drawn as a Card, wearing one Book.

**Layout (900 × 624).** Header as the Codex: seal at (42, 33), title, book ribbon, then undo, redo, Bypass (66), help (26) and the 270px preset bar right-aligned at y = 18. Map 540 × 340 at (340, 64). Ring-knob altar 540 × 124 at (340, 412), with dotted dividers. Left: bookmark tabs 302 × 28 at (20, 64) (up to 8, a `accent` hairline under them), then the page 302 × 432 at (20, 104) holding Cards. Footer rule at y = 546; credit at the foot. A gilt frame 6px in from the window edge with the book's corners.

**What is shared with the Codex.** Everything except the cards and the book details: tabs, map, knob altar, footer.

**Where it is used.** Books I to IV, 17 plugins (see Book). Warband, Matterize and the other own-code plugins keep their own windows. The cantrip window (`SkCantrip.h`) keeps its pixel scene, rows and button and takes only a corner dot, a gold wax seal and a drawer of cards (pixel-chamfered, gold diamond, numeral, pixel-font name). Rites (`SkRite.h`) keep their ritual circle and take the corner dot, the wax mark and a drawer card.

**Known limits.** Maps are 540 × 340: a map with fixed pixel positions needs checking at that size (Beastiary, Siegecraft, Legion and Liturgy used to be 540 × 472). A wide plate above the cards was tried in mockups and rejected because the existing maps are not resizable.

**Code.** `Editor` in `SkUI.h`; `skc::hand` and `skc::bookNo` are set by the editor's constructor.
