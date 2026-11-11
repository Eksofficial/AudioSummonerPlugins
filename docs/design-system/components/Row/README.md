A labelled slider row: label at the left (96px), a brass track, value at the right (58px). The workhorse control of Warband's right-hand tabs.

**When to use.** Any continuous parameter in a list of settings, where dense and readable beats a dial. Use Knob when a parameter is a hero control with its own place on the panel.

**Anatomy.** Row height 22px. Label in `row` style, `muted`; value in `row` style, medium weight, `fg`. Track 4px high, `line` (the unfilled part) and `accent` (up to the thumb; `accent` brightens a little under the mouse), thumb a 12px `fg` disc, and two small `muted` notches above and below the track at the default value.

**States.** Dimmed rows go to 40% opacity and swap the value for a short reason in 10.5px ("Echo is off"). Click the value to type one; shift fine-adjusts; double-click resets. Values: `%`, `ct` (cents), `dB`, `Hz`, or a plain number; level and size values show a leading `+` above 0.

**Code.** `WtRow` and `WtLookAndFeel::drawLinearSlider` in `plugins/standalones/Warband/Source/WarbandUI.h`.