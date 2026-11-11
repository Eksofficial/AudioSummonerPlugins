A rotary control drawn as an engraved dial: 24 outer ticks, a track and value arc, a dark inner disc and a bone pointer.

**When to use.** Every continuous parameter in a plugin. Big knobs (160 × 150 cell) carry a pentagram inside and a 17px display value; small knobs (about 100px) a 13px body value.

**Geometry.** The sweep runs from 1.2π to 2.8π (a 288° arc, open at the bottom). Radius R = diameter/2 + 5; the label sits 14px above, the value 1px below the ring.

**Colour.** Track `line`, value arc `accent` (`accent-hi` while hovered or dragged), pointer `fg`, inner disc `bg-raised`. The accent can be swapped per knob group (`accent-2`, `accent-3`) to colour-code sections.

**States.** Inactive: 42% opacity and the value replaced by a reason ("MATTER is 0"). Double-click returns to the default. Values with units: `%`, `ms`, `dB`, `Hz` (switch to kHz from 1000), `oct`.

**Code.** `grimoire::sigilKnob (g, centre, radius, proportion, hot, big, accent)` in `Common/Source/Grimoire.h`; Matterize wraps it in `MzKnob` (MatterizeUI.h).