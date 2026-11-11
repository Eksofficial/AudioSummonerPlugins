A grid of six equal buttons for choosing one of six options (Warband's Timing Shape), in two rows of three.

**When to use.** A small set of named, mutually exclusive choices where seeing all of them beats a menu. Do not use for more than six.

**Anatomy.** Cells split the width in thirds and the height in halves, each inset 2px with `radius-cell`. Selected: filled `accent`, text `bg` and medium weight. Idle: `bg-raised` fill, `line` outline, `muted` text; hover brightens the outline to `muted`. When the setting has no effect the whole grid drops to 45% opacity and a note card (92% `bg`) explains why.

**Code.** `WtShapeGrid` in WarbandUI.h.