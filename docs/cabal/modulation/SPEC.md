# Cabal: modulation presets

30 presets for the modulation section only, chosen and stored apart from the sound's presets. Written against `main` at 8c2b7e19 (Cabal 1.15.0).
Nothing in the plugin uses them yet: no existing file was changed, and `VERSION` / `VERSIONS.md` are left for the commit that wires them in.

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

## Wiring it in (like `applyModule`)
```cpp
const Lock sl (guard); close(); open();
const auto res = modpresets::apply (m, st, [this] (int c, float v)
{
    v = text::cleanValue (c, v); if (c < kNumParams) { step.touched.set ((size_t) c); step.dirty = true; restore (c, v); } else st.set (c, v);
});
changed(); ++gen; close();
```
- Picker: a `< name >` pill like `ModulePill`, in the Forces window's title bar, listing by `group`.
- The player's own: `capture (st, value)` gives four strings. Save them as `name`, `about`, `values`, `rows`, `steps`, `curves` in
  `Documents/Cabal/Module Presets/Modulation/<name>.json` and load them with `Saved::preset`.
- A sound preset carries its own modulation, so after loading a sound the pill should read "From the sound".

## Checked, and not
`modpresets_test` loads each preset over five sounds (one layer, two three-layer sets, one factory pad, one factory drone): every name known,
nothing dropped, the output changes, stays finite and under full scale, the macro rows stay, and `capture` reads back as the same modulation.
The sample engines ran on the generated test tone. The levels and the taste of the presets have not been judged by ear.
The window and the processor wiring are not built.
