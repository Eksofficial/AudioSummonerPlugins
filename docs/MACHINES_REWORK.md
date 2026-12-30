# Rework of the five drum machines (agreed plan and where it stands)

Order: 1 layout, 2 pattern presets, 3 randomize, 4 songs. Existing projects and presets must sound the same. Cabal gets a similar workflow later, planned separately.

**Done (Caltrop 0.5.0, on the branch, waiting for the layout to be approved):** `SkRiteSource.h` (sources as pictures), `Pick::opener` and `Pick::picture`, `CaltropSources.h` (pictures, dial names and units per source), row tabs, dial pages Sound and Detail. The engine is unchanged.

**1. Layout, left to do**
- Caltrop: done (0.5.2). The row tab chooses the whole window; rows 2 and 3 are turned through the opt-in `retarget` of `Node`, `Pick` and `Bar`, and `Dsp::setFocus` points hand events, the trace and the view at the row. Since 0.5.3 Cast lots on a row can be taken back (its tab's menu, one step, while the window is open) and takes render the chosen row.
- Deadfall: done (0.7.0).
- Springald: done (0.5.0).
- Testudo: done (0.5.0).
- Palisade: done (0.2.0). Testudo and Palisade keep their source dials on the left of Sound; their Detail page holds the row-wide settings. Source left, effects right, playing controls below, the sound settings from the gear on Detail. The gear keeps output, takes and random amounts.
**2. Pattern presets: done** (Deadfall 0.6.0, Caltrop 0.5.1, the others one patch up): every preset of all five has a pattern, and Edit, "Pattern of a preset" loads its steps without its sound. Since 2026-12-30 choosing a preset brings its pattern as well (`docs/MUSTER.md`).
**3. Randomize: done** (the dice, `docs/MUSTER.md`): in the Muster, tick Patterns, Pitch, Sounds, Feel; Nudge, Vary or All new; one key, scale and rhythm style; the others leave room for the kick; a lock per machine; one Undo for all. It works with windows closed; the same die is beside each plugin's steps.
**4. Songs: done** (`docs/MUSTER.md`): 16 songs in the Muster (24 with the medieval ones), sounds for all five from built-in presets, patterns A to D as sections, an editable order line (A A B A C D). Missing machines are skipped and named; the tempo is only a suggestion.

A change to the shared table (`SkMuster.h`) needs a new `kLayout`, and all five installed together.
