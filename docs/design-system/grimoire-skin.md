# Grimoire skin

The look from the 2026-12-27 mock-ups: nearly flat slate (or parchment), cut-corner panels with a fine gold line, a blot of ink, Cormorant Garamond.
Drawing only: a plugin keeps its machine, its screen, its controls and its accent.

## Opt-in
`summoner_grimoire(<Name>)` in the plugin's `plugin.cmake`, after `summoner_add_plugin` / `summoner_add_instrument`. It defines
`SK_GRIMOIRE` and `SK_LIGHT_PARCHMENT` and links the two fonts (`Common/Fonts`, SIL OFL). Without the call nothing changes.

On it: Trim, Scour, Effigy, Forsaken, Gradient, Tank, Blinkstep, Acolyte (Rite 2.0, `SkRite2.h`) and Deadfall, Caltrop, Springald,
Testudo, Palisade (`SkRite.h`), and Cataclysm (a small window of its own, `sk::rite::Window` with the skin's pieces). Cabal draws its own version of the look (`Cabal/Source/CabalLook.*`).

## Colours (`SkGrimoire.h`)
| | Dark | Light |
|---|---|---|
| ground | `#1f2028`, smoke `#423e58` at 16% and `#4a2c38` at 8%, edges a little darker | parchment `#eae0c8` |
| panels / cards | `#171a21` / `#21252d` | `#f8f2e3` / `#efe5cc` |
| text / muted | `#e8dcbc` / `#a9a08c` | `#2b2018` / `#66553f` |
| gold / ember | `#bf9f5f` / `#e8683f` | `#946f2b` / `#c0491a` |
| screens | `#171a21` | slate `#1d2129` |

A plugin's accent is a shade deeper on paper (`sk::gm::deeper`).

## Pieces
- `sk::gm::panel` (double line, the inner one in the accent when lit), `key` / `tab` (chosen: a solid fill), `rule` (fades out, hollow
  diamond), `inkBlot`, `markFrame` / `header` / `footer`, `ground` (what stands still is drawn once and kept).
- Palette: `sk::rite::grimoirePalette (accent, glow)`; `sk::rite::screenPal()` is what a screen draws with in both looks.
- A window says what stands behind it in its `Spec`: `sub` (the line under the name), `blotX/Y/R`, and for the machines `rings`, `stripY`.
  A machine stage keeps a picture of the window behind it, so its editor calls `stage.relight()` when the look changes.

## Hand windows (`SkGrimoireHand.h`)
`summoner_grimoire_hand(<Name>)` puts a Hand window (`sk::ui::Editor`, soft skin) in the look: cut cards, keys and plate,
diamond numerals, knobs and slider thumbs, Cormorant in place of the house faces. Dark keeps the plugin's own colours;
only Light takes the parchment and slate above. On it: Beastiary, Vessel, Siegecraft, Lich, Orbit, Biome.

## Released looks that keep their Dark colours
Three more opt-ins put the grimoire shapes and lettering on windows that already shipped. Dark keeps each plugin's own colours;
Light is the parchment.
- `summoner_grimoire_keep(<Name>)`: the vector Rites. On it: Aether, Corruption, Grindstone, Ouroboros, Loot, Horizon, Congregation, Reach.
- `summoner_grimoire_cantrip(<Name>)`: the pixel cantrips; the scene stays pixel art. On it: Gnomicide, Mimic, Bonecrawl, GoblinGate, SirLongbody.
- `summoner_grimoire_stand(<Name>)`: the standalones; draw boxes with `grimoire::fillBox` and `drawBox` so their corners are cut.
  On it: Warband, Matterize, QuickSolo71, Upmix71, DownmixCheck.
