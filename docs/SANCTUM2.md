# Sanctum 2 (2.1.0)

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

- The order: `pPlace0..5` say where each dial stands (`chainOrder`); a new order fades out and in for 10 ms, like a new card. A preset sets the order too.
- `Sanctum2Moves.h`: Movement. Eight movers (`moveParam (slot, mvRate)`, 30 parameters each: kind, shape, rate, sync, rise, fall, four targets with an amount,
  sixteen points). An amount is a share of the knob's whole travel: a Wave swings half of it either way, a Follow and a Draw go from where the knob stands.
  Every 32 samples `mv::apply` puts them on the settings and the cards they touch are set again; the window calls it too. In time with the project it follows
  the host's position; free movers start their round where playback starts. Wave's Random repeats. A target is a parameter's number + 1, so parameters may only be added at the end.
- A card's helpers (`Aux`) are on for the whole range, neutral where they are not needed: a filter let in as a dial crosses 0 clicks.

## The window
Flat, no renders (Kristoff, 2026-12-30: "drop the 3d and just keep the style of each module"; the layout follows a rack he sent as a reference).
- `Sanctum2Look.*`: each card's colours, emblem and plan (which control stands where). A new control needs a place in `plan()` and, if its name is long, a short one in `label()`.
- `Sanctum2Panel.*`: `Knob` (knob, chooser, switch, fader, big dial), `Hero` (a card's picture), `Picture` (the sound before and after), `Panel`.
- `Sanctum2Movement.*`: the strip and the pane for one mover. `Sanctum2Editor.*`: the header, the chain, the cable, the frame loop (30 a second).
- Only what is on screen is redrawn; with nothing playing the pictures rest (about 4% of a core here).
- `art/emblems.py` makes `Assets/` from the first Sanctum's sigils. The first Sanctum's renders and the 3D window of 2.0.0 are kept in `retired/Sanctum` (see its README).
- The orange dot outside a knob is where a mover has it now. The wheel scrolls the panels; it does not turn knobs.

## Tests
`tests/t_sanctum2.cpp` (its first lines say how): also every order, every mover on every knob, and that a slow wave on a dial is no rougher than the dial at rest.
The window with a real mouse: `SHOT_CLICK` with drags (`tools/screenshots/README.md`), `Xvfb -noreset` and `xatoms.c`. `tests/rend.cpp` renders every card and preset over a folder of sounds, for measuring.
The strength figures are measured against synthetic and library sounds and say how much changes, not whether it sounds good.

## Open
- Same Loudness is up to 6 dB off on single loud hits (Hit, Trailer Slam and Soft Landing), because peaks are capped.
- Covenant comes out about 2 dB apart on a very quiet track and a loud one.
- The first Sanctum was retired on 2026-12-30; only its renders are kept.
