# Cabal in the Summoner look: design mockups

Design only, no audio and no plugin code. 1280 x 820, Dark (Grimoire) and Light (parchment); switch under the window, or `?light` / `?dark`.
Drawn from the real window of `claude/awesome-keller-x75dpm` (Cabal 1.10.1).

| File | State |
|---|---|
| `cabal.css`, `cabal.js` | shared: tokens, type, keys, segments, tabs, lamps, dials, sliders, header, pop-up frame |
| `main.html` | MAIN with the Effects, Macros, Takes, Export and Modulators drawers (`?drawer=effects`, `macros`, `takes`, `export`, `mods`) |
| `crypt.html` | CRYPT, all ten effects, Toy view |
| `ties.html` | TIES: Circle, Grid, Patterns, Mix pad; a tie's Signal, Response, All; Drive, Envelope, Level, Path (`?tab=n`) |
| `forces.html` | FORCES: the list and its filters, Grid, Cables, the four row tabs, MIDI, MPE, Voices, Tuning, Quality (`?tab=n`) |
| `rites.html` | RITES: Flight, Gesture, Chords and arp, Steps 1 and 2, Stutter (`?tab=n`; `?strip=n` picks the foot strip) |
| `spirits.html` | SPIRITS: layer cards, the source tabs (`?tab=n`, `?engine=witness` for sampler slices), ties, filters, env, LFO, steps panels and the bottom strip |
| `grimoire.html` | GRIMOIRE: types, preset browser, Variations, and Preset, Ties, Similar, Cross, Randomise, Save (`?tab=n`, `?side=n`) |
| `sheets.html` | Presets, Render, Capture, Surround, Dice, Settings, Help, Keys, engine picker, save a source, and the menus (`?sheet=`) |

## Rules for building it
- Nothing under 14 px (JUCE design units); no text fainter than `muted`. Labels 16 px Fell SC, values Spectral.
- Square 2 px corners, hairline borders, `edge` on every control. Switched on or chosen = `accent` fill with `on-accent` text.
- Lamps are diamonds. Dials follow `grimoire::sigilKnob`; tracks and arcs as in `cabal.js`.
- In Light, everything near-black (displays, toy tiles, circle nodes, black keys) is dark slate `#2a2f36`, with lines `#434b55`, raised `#343a43`, text `#e9eaed` and muted `#b9bcc2`. Layer colours stay by slot, effect colours by effect (mixed 58 % with ink on parchment). Toys unchanged.

## Where controls went (only what moved or changed shape)
- MAIN toolbar: same items and order. "A" is still A/B. "30 fps" and "hit f0" sit on the ruler row as now.
- Header: unchanged set; the CPU figure shares a line with the sub level.
- CRYPT chain: the lamp is at a box's top left and S at its top right; the name is below. Click a box to open it.
- MAIN Takes drawer: "Lock parts" moved to the bottom row, next to "Drag the set".
- CRYPT "Presets": one key with a menu (keep the previous / next arrows if width allows in JUCE).
- CRYPT Returns: one row labelled A send, A return, B send, B return.
- CRYPT modulator strip: two rows of 20 cells, so the names are readable.
- TIES, FORCES, RITES: same sections and tabs as now. Hints that sat under a display are written below it.
- SPIRITS: the engine menu is a short key at the right of the source tabs. The bottom strip has its tabs on their own row, above the controls.
- Modulators, Macros and Keyboard strips: the same three, at the foot of every pop-up and of Grimoire.

## Stand-ins: take these from the real window, not the mockup
- Displays, meters and graphs are drawings of the idea, not the real curves. CRYPT's graph view and Output tab are not drawn.
- SPIRITS shows the Strings engine only (and the sampler slices). Other engines keep their own dials, views and toys in the same frame.
- Lists (presets, matrix rows, slices) show sample rows.
