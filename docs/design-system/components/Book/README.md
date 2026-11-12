# Book

The batch mark. Each book keeps the same ink, type, dials and sliders and changes only the details below, so a plugin shows its batch without looking like another product.

**When to use.** Set `EditorSpec::bookNo` (1 to 4) and `book` ("BOOK I" to "BOOK IV") together. The ribbon text and the look must agree.

| | Book I | Book II | Book III | Book IV |
|---|---|---|---|---|
| Plugins | Beastiary, Siegecraft | Gauntlet, Castbound, Leviathan, Loot, Lich, Portal | Descent, Legion, Inferno | Liturgy, Harbinger |
| `tint` (Grimoire) | `#3a1a14` oxblood | `#23202a` slate | `#2c2a14` olive | `#321a38` violet |
| Wax (seal and ribbon) | `#c0503f` blood | `accent` brass | `#d9622e` ember | `fg` bone |
| Ribbon end | square | swallow-tail | pointed | deep notch |
| Corners | plain L | L with a dot | double L | diamonds |
| Cards | 3px radius | arched top | square, double rule | leaf corners |
| Pip | round | diamond | triangle | leaf |

**Rules.** The tint is mixed into the glow at 35% and into card tops at 50%, never used as a flat fill. Wax applies only in Grimoire (the kit plugins have no Classic). Do not add a fifth book without a new batch: cantrips and rites keep their own window and their own marks.

**Code.** `bookTint()`, `waxColour()`, `bookCorners()`, `bookPip()` in `SkUI.h`; ribbon and seal in `Editor::paintCodexChrome`.
