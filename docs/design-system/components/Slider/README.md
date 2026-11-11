A thin horizontal slider with its label at the left and its value at the right.

**When to use.** Single, wide settings that do not earn a dial (Matterize's Ceiling). It sits at the foot of the left panel, inset by `space-30`.

**Anatomy.** Label (14px row, `label` style, `muted`), value (`value` style, `fg`), a 1px `panel-track` rule, a 2px `accent` fill up to the thumb, and an 8px-radius diamond thumb that brightens to `accent-hi` on hover. Classic swaps this for a 3px rounded track and a round white thumb.

**Code.** `MzHSlider` in MatterizeUI.h. Double-click resets to the parameter default.