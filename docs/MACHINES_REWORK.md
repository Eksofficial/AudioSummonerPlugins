# Rework of the five drum machines (agreed plan and where it stands)

Order: 1 layout, 2 pattern presets, 3 randomize, 4 songs. Existing projects and presets must sound the same. Cabal gets a similar workflow later, planned separately.

**Done (Caltrop 0.5.0, on the branch, waiting for the layout to be approved):** `SkRiteSource.h` (sources as pictures), `Pick::opener` and `Pick::picture`, `CaltropSources.h` (pictures, dial names and units per source), row tabs, dial pages Sound and Detail. The engine is unchanged.

**1. Layout, left to do**
- Caltrop: a row tab only chooses which row the steps belong to. The dials, lists, Cast lots, stage and hand strikes must follow it. Rows 2 and 3 are not parameters (`Dsp::Sound`): give `Node`, `Pick` and `Bar` an opt-in get/set instead of a parameter, and let the engine's `Trace` and hand events follow the chosen row. No parameter may be added, removed or reordered for this.
- Deadfall, Springald, Testudo, Palisade: same layout. Source left, effects right, playing controls below, the sound settings from the gear on Detail. The gear keeps output, takes and random amounts.
**2. Pattern presets:** `showOff` and `strip.ownPattern` for every Deadfall and Caltrop preset (see `SpringaldParams.h`; Caltrop has three rows). In all five, a visible way to load a preset's pattern without its sound.
**3. Randomize:** in the Muster, tick Patterns, Pitch, Sounds, Feel; Nudge, Vary or All new; one key, scale and rhythm style; the others leave room for the kick; a lock per machine; one Undo for all. It must work with windows closed, so it lives beside the processor (`SkMusterHost.h`), not in `castLots()`. The same dice beside each plugin's steps.
**4. Songs:** 16 songs in the Muster, sounds for all five from built-in presets, patterns A to D as sections, an editable order line (A A B A C D). Missing machines are skipped and named; the tempo is only a suggestion.

A change to the shared table (`SkMuster.h`) needs a new `kLayout`, and all five installed together.
