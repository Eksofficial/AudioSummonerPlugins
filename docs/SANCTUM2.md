# Sanctum 2 (2.0.0)

Six results, one dial each. Kristoff, 2026-12-29: the first Sanctum's modules were "really subtle or just don't improve the sound". The rack
of 22 cards became six dials, each with a card behind it that can be swapped; the plan and its measurements are in his doc "Sanctum 2: the plan".
Group `rack`, own plugin id (`Snc2`), free until its key is wired (licence product 65, price and bundle open).

## The dials
| Dial | Range | Cards (the arrows' order) |
|---|---|---|
| Weight | lean -100, heavy +100 | Undertow, Gilding |
| Bite | soft, sharp | Litany, Veil, Hush, Absolve |
| Punch | smooth, hard | Strike, Vigil, Covenant |
| Dirt | clean 0, ruined 100 | Brand, Scroll, Shear |
| Close | as it is, up close | Shackle, Flagellant, Binding |
| Space | dry, far away | Apse, Echoes, Choir, Wings, Pilgrim |
| Limit | on / off | Seal (warm), Measure (clean) |

## The engine (`Source/`)
- `Sanctum2Laws.h`: what a dial does to its card. `law (card, x, values)` adds to the card's own settings, past their ranges; the window calls it
  too, so the knobs on the card stand where the engine has them. Helpers beside a card (an EQ, a second Strike, a ceiling) are in `Aux`.
- `Sanctum2Dsp.h`: a dial at 0 with an untouched card is skipped (bit for bit). TRIM gives every card the sound with its loudest parts at -6 dBFS and
  undoes it after, so a threshold means the same on a quiet track. HOLD keeps each dial's output at its input's loudness: `Sanctum2Levels.h`
  (made by `tests/rend.cpp levels DIR`; make it again after changing a law) at once, a slow measurement for the rest, and a cap on peaks.
- `SanctumModules.h`, `SanctumModules2.h`: the first Sanctum's cards. Changed here: Absolve can lift rings as well as cut them, Wings makes a side from a mono sound.
- `Sanctum2Listen.h`: Listen's rules (ends against the middle, crest, what you say it is).
- Latency: 4 ms while Scroll is Dirt's card (also at 0), Measure's look-ahead while it limits, otherwise none.

## The window (`Sanctum2Editor.*`, `Sanctum2Cards.cpp`)
Blender draws the whole window twice, dark and with every light on (`art/window.py`, numbers in `art/geom.py`, the same as `Source/Sanctum2Layout.h`:
change both). Code lays the dark one down and cuts through to the lit one for an arc, a slider, a key or the chosen dial's frame. The dial caps are
nine steps of one flute, with the pointer turned in code. To make it again: `for w in base lit knob parts; do SC=2 SPP=72 python3 -I window.py OUT $w; done`
(about 25 minutes on 4 cores, needs `bpy`), then `python3 finish.py OUT`. The cards' own art is the first Sanctum's (`plugins/rack/Sanctum/art`).

## Tests
`tests/t_sanctum2.cpp` (its first lines say how). `tests/rend.cpp` renders every card and preset over a folder of sounds, for measuring.
The strength figures are measured against synthetic and library sounds and say how much changes, not whether it sounds good.

## Open
- Same Loudness is up to 6 dB off on single loud hits (Hit, Trailer Slam and Soft Landing), because peaks are capped.
- Covenant comes out about 2 dB apart on a very quiet track and a loud one.
- The first Sanctum is to be retired once Kristoff has judged this one.
