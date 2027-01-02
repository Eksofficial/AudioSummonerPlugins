# Grimoire skin

One exception: Conflagration sets `SK_GRIMOIRE_SLEEK`, an opt-in matte skin over the same drawing calls (`docs/CONFLAGRATION.md`, 0.29.0).

The look from the 2026-12-27 mock-ups: nearly flat slate (or parchment), cut-corner panels with a fine gold line, Cormorant Garamond.
(The thrown blot of ink behind the screen or the machine is gone since 2026-12-28, at Kristoff's wish; do not bring it back. Cataclysm, Beastiary and Cabal draw one themselves and keep it: his choice of the same day.)
Drawing only: a plugin keeps its machine, its screen, its controls and its accent.

## Opt-in
`summoner_grimoire(<Name>)` in the plugin's `plugin.cmake`, after `summoner_add_plugin` / `summoner_add_instrument`. It defines
`SK_GRIMOIRE` and `SK_LIGHT_PARCHMENT` and links the two fonts (`Common/Fonts`, SIL OFL). Without the call nothing changes.

On it: Trim, Scour, Forsaken, Gradient, Tank, Blinkstep, Acolyte (Rite 2.0, `SkRite2.h`) and Deadfall, Caltrop, Springald,
Testudo, Palisade, Deathwatch, Conflagration (`SkRite.h`), and Cataclysm (a small window of its own, `sk::rite::Window` with the skin's pieces). Cabal draws its own version of the look (`Cabal/Source/CabalLook.*`).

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
  diamond), `markFrame` / `header` / `footer`, `ground` (what stands still is drawn once and kept).
- Palette: `sk::rite::grimoirePalette (accent, glow)`; `sk::rite::screenPal()` is what a screen draws with in both looks.
- A window says what stands behind it in its `Spec`: `sub` (the line under the name), and for the machines `rings`, `stripY`.
  A machine stage keeps a picture of the window behind it, so its editor calls `stage.relight()` when the look changes.

## Hand windows (`SkGrimoireHand.h`)
`summoner_grimoire_hand(<Name>)` puts a Hand window (`sk::ui::Editor`, soft skin) in the look: cut cards, keys and plate,
diamond numerals, knobs and slider thumbs, Cormorant in place of the house faces. Dark keeps the plugin's own colours;
only Light takes the parchment and slate above. On it: Beastiary, Vessel, Siegecraft, Lich, Orbit, Biome.

The windows that joined on 2026-12-28 use `summoner_grimoire_cards(<Name>)`: the same, with names squeezed rather than cut off, smaller cuts on the
card pictures, and the footer's right text stopping short of the format key. It also defines `SK_GRIMOIRE_R2`, which gates everything that
would change the plugins above; new windows take the `_cards`, `_rite` and `_window` forms.
Anything on the plate must draw with `skc::screenText` and its kind, or inside `beginClip` / `endClip` (both: a missing `endClip` draws the light mode key inside the plate).

On `_cards`: Exorcist, Coven, Colosseum, Glacier, Herald, Liturgy, Puppeteer, Reaver, Forged.
On `_rite`: Crema, Ono, Revenant, Starchaser, Wayfarer, Farcall, and Sanctum 2's menus and drawer (with `SK_NO_LIGHT`: it has no Light mode; its window is its own).
On `_window`: Atlas, Hollow, Masonry, Pan71, Scribe, Apothecary.

## Pillars: the lettering only
The Pillars keep their rendered 3D windows (Kristoff: never port them to the flat look). `summoner_grimoire_lettering(<Name>)` gives a console window
(`SkConsole.h`, and Temper's own copy) Cormorant on the panels, the keys and the name plate, and a diamond on the dials (`sk::slate::letter`, `titled`,
`namePlate`, `dialDiamond` in `SkSlate.h`). What stands on a screen stays in the console's mono face.
On it: Anvil, Chantry 2, Nimbus, Prism, Vane, Fray, Temper, Thud, Vault, Warden. Not Chisel: it has a window of its own.

## Digits
The two Cormorant files in `Common/Fonts` have the font's own lining figures in place of the old-style ones (OFL; no reserved name), so numbers
stand at full height. They are about 6% wider: use `drawFittedText` for values in tight boxes.

## Released looks that keep their Dark colours
Three more opt-ins put the grimoire shapes and lettering on windows that already shipped. Dark keeps each plugin's own colours;
Light is the parchment.
- `summoner_grimoire_keep(<Name>)`: the vector Rites. On it: Aether, Corruption, Grindstone, Ouroboros, Loot, Horizon, Congregation, Reach.
  Later ones use `summoner_grimoire_rite` (keep and `SK_GRIMOIRE_R2`: cut choice tiles, `grimoire::fillBox` cut). `cardOrPal()` is for the dark disc only: anything outside it stands on paper in Light and takes `pal()`.
- `summoner_grimoire_cantrip(<Name>)`: the pixel cantrips; the scene stays pixel art. On it: Gnomicide, Mimic, Bonecrawl, GoblinGate, SirLongbody, Leyline, Sieve, Slumber.
- `summoner_grimoire_stand(<Name>)`: the standalones; draw boxes with `grimoire::fillBox` and `drawBox` so their corners are cut.
  Later ones use `summoner_grimoire_window` (an empty meter is a pale track in Light).
  On it: Warband, Matterize, QuickSolo71, Upmix71, DownmixCheck.
