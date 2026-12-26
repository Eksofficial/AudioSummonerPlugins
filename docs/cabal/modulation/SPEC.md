# Cabal: modulation presets

30 presets for the modulation section only, chosen and stored apart from the sound's presets. Written against `main` at 8c2b7e19 (Cabal 1.15.0).
Wired into the window in 1.17.0: the switcher is in the Forces title bar (`ModPill`, `PageForces.cpp`), loading and saving are
`CabalProcessor::applyModPreset` / `saveModPreset`.

| Group | Presets |
| --- | --- |
| Drift | Tidal Breath, Candle Draught, Slow Orbit, Moon Phases, Moss Growth, Living Vines |
| Pulse | Ritual Steps, War Gallop, Side to Side, Tremor, Triplet Chant, Stone Sequence, Dragged Wob |
| Touch | Soft Hand, Wheel of Omens, Press to Wake, Across the Hall, Slide and Lean, Strike Hard |
| Shape | Slow Bloom, Pluck Shut, Rising Dread, Falling Star, Swell and Sigh, Second Strike, Circling Summons |
| Chaos | Restless Spirits, Broken Lantern, Poltergeist, Swarm |

## Files
- `gen.py` (the definitions) writes `mod_presets.json` and `Source/CabalModPresetData.h`. Edit presets in `gen.py` only.
- `Source/CabalModPreset.h` (the struct), `Source/CabalModPresets.h` (`apply`, `capture`; plain C++).
- `tests/modpresets_test.cpp`.

## What loading one does
- Sets every LFO, ENV 2 to 4, Random, Steps and Plant control (what a preset leaves out goes to its default), their drawn shapes and the two step rows.
- Replaces the matrix rows. Rows driven by a macro, the gesture or the flight stay, so the sound's macro knobs keep working.
- Rows written with `{n}` go onto every sounding layer. `{n}_tone` and `{n}_move` are that engine's own dials (`kTone`, `kMove`).
- Presets that move the filter switch Filter 1 on. Nothing else of the sound changes: no dials, amp envelope, effects, ties or players.
- With a nearly full matrix a few rows may not fit (`Result::dropped`); over the 263 factory sounds this happens in 6 of 7890 pairs, 2 rows at most.
- An empty `Preset` clears the modulation (use it for a "None" entry).

## Screen changes in 1.17.0
- Forces, Source tab: `modulatorEditor` (`PageSpirits.cpp`) shows the same editor as Spirits; a click on a strip cell in Forces opens it (`forcesShowSource`). "+ Add target" keeps the old list.
- Forces, Rows: one heading for each source (`Rows::items`), click to fold.
- The small windows' strip: `popStrip` (`PageCrypt.cpp`) puts the sources in use first; `sourceCell (..., true)` outlines the rest.
- `popPart` panels no longer take clicks themselves: they lay over the Ties tabs and the Forces tabs on Grid and Cables.
- The player's own presets: `name`, `about`, `values`, `rows`, `steps`, `curves` in `Documents/Cabal/Module Presets/Modulation/<name>.json`.

## Added in 1.20.0
- `mod_amount` (`pModAmount`, after the filter spreads): `ModVoice::tick` scales a row by it unless a macro, the gesture or the flight drives it (`md::scaled`). A modulation preset owns it, so loading one sets 100 % and saving one keeps it. It is not a matrix target and Dice never rolls it.
- The player's own: rename and delete from the switcher's menu (`renameModPreset`, `deleteModPreset`); the save sheet asks before writing over one.
- Forces: `Rows` has no source column (right-click a row for "Another source..."); `forcesStrip` replaces `popStrip` there (Ties and Crypt keep theirs).

## How loud each preset is
Measured offline on 31 sustained factory sounds as the mean change per third-octave band against no modulation, with wheel, slide and pressure raised and lowered. Second Strike, Strike Hard, Moss Growth, Slow Orbit and Swarm were under or near 1.5 dB and were made stronger (now 1.1 to 2.4 dB, most others 2 to 5 dB; the two struck ones are short, so their average is low). Across the Hall follows the key, so it does nothing at C4 by design. This is a measurement, not a judgement by ear.

## Checked, and not
`modpresets_test` loads each preset over five sounds (one layer, two three-layer sets, one factory pad, one factory drone): every name known,
nothing dropped, the output changes, stays finite and under full scale, the macro rows stay, and `capture` reads back as the same modulation.
The sample engines ran on the generated test tone. The levels and the taste of the presets have not been judged by ear.
The window was checked in the Linux harness (`docs/cabal/window-build`, light and dark): switching, saving and loading a preset, the strip,
folding, dragging an amount and a dial on the Source tab. It has not run in a DAW, on Windows or on a Mac.
