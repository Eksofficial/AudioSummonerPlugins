# Deathwatch

Four beetles bore rhythm patterns into old wood and tap them out from very small sounds. A kit instrument in a wide Rite
window (880 x 640) with the grimoire look. Started from a browser prototype (2026-12-27); "Deathwatch" is a working name.

## Files (`plugins/instruments/Deathwatch`)
| File | What it is |
|---|---|
| `Source/DeathwatchParams.h` | 10 controls a beetle, 15 for the nest, 24 presets, help |
| `Source/DeathwatchDsp.h` | patterns, food, timber, room, surround, clock, saved holes and sigil (no JUCE) |
| `Source/DeathwatchRender.h` | the loop render and the MIDI file (no JUCE) |
| `Source/DeathwatchEditor.*` | the window: timber, a row a beetle, eight dials, sigil pad |
| `tests/deathwatch_test.cpp` | every preset at 48 and 96 kHz, restarts, saved state, own sound, clock, surround, extremes, exports |
| `reference/` | the browser prototype's engine and a script that writes its holes, to compare with `--patterns` |

Test: `g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/instruments/Deathwatch/Source plugins/instruments/Deathwatch/tests/deathwatch_test.cpp -o /tmp/dw && /tmp/dw`

## How a pattern is made
A step's wish = the beetle's habit on that step and the seed. Appetite takes the most wished first, so turning it up only
adds holes. Each hole may become a flurry. Stir moves one hole for each time. Answer copies some of the beetle above, a
few steps later. Restless moves holes on the later passes of a phrase (not on the first, never for a sealed beetle). Holes
bored by hand are saved with the seed they were made on, for the last four seeds of each beetle.

## Choices made
- Its own pattern engine: `SkSteps` gives every row one length, and each beetle needs its own.
- Surround: the Elder in front, the Watcher left, the Borer right, the Mite behind; Spread pulls them in.
- No separate outputs, no live input, VST3 only.
- Undo takes back settings, Stir and New brood included; a hole bored by hand comes back with a second click.

## Open
- Drag and drop into a DAW, file chooser and popup lists: not reachable by the screenshot tool.
- Levels and presets by ear.
- Licence product, price, manual and website page (only on the owner's word).
