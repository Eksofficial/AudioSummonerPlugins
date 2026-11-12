# Summoner UI

The look shared by Audio Summoner's VST3 plugins, taken from Matterize, Warband and `Common/Source/Grimoire.h`. Sounds, summoned by hand: a dark, engraved, occult-instrument look in near-black soot, bone-white text and ember accents.

## Three themes, one set of tokens
_Update 2026-11-12: the kit plugins (everything except the standalones) have no Classic style and open in Grimoire only. Classic and Warband Classic remain for Matterize, Warband and the other standalones._

Every colour token has a **Grimoire** value (the default look in every plugin), and most also have **Classic** (Matterize: graphite and navy, a light left panel, blue accents) or **Warband Classic** (Warband: warm brown ground, brass, parchment text and steel-blue). Plugins switch at run time with the Classic | Grimoire switch, so use the token names, never hex values. Design in Grimoire first. A token with no value in a theme falls back to Grimoire.

## Frames and books (2026-11-12)
The kit's big plugins use the **Hand frame** (`components/HandFrame`): the Codex layout with every heading drawn as a numbered **Card**, wearing one of four **Books** (`components/Book`) that set the page tone, the wax of the seal and ribbon, the corners, the card shape and the pip. Books I to IV cover Beastiary and Siegecraft; Gauntlet, Castbound, Leviathan, Loot, Lich and Portal; Descent, Legion and Inferno; Liturgy and Harbinger. The Hand is designed in Grimoire; Classic falls back to plain brass and no tint. Cantrips keep their pixel scene and window and take only the book marks and a drawer of cards. Warband and Matterize keep their own windows.

## Content fundamentals
- Plain, short labels in small caps: MATTER, SQUASH, PUSH, CEILING. Values carry units (`60 %`, `1.5 ms`, `-6.0 dB`, `12.4 kHz`).
- Names are ritual or fantasy words (Warband, Conflux, Vessel, Siegecraft) and presets read like places or armies (Orc Horde, Siege Below the Walls).
- Inactive controls say why, in the value slot: "MATTER is 0". Never hide a control; dim it to 42%.
- Credit line at the foot: "Made by Audio Summoner, with the help of AI | v1.3.1". It links to audiosummoner.com.

## Visual foundations
- **Ground.** `bg` everywhere; panels step up to `bg-raised`; the right panel fades from `bg-glow` to `bg`. Borders are `line` hairlines, never shadows.
- **Accent.** `accent` (ember) means a live value or an on state; `accent-hi` is hover. `accent-2` (old gold) and `accent-3` (blood) colour-code a second and third group of controls. One accent per group.
- **Type.** IM Fell English SC for labels, values on big knobs, buttons and preset names; Spectral for small values and menus; IM Fell English Italic for hints; Cinzel Bold for brand marks (as on Warband's art). Fonts ship in `Common/Fonts`.
- **Shape.** Nearly square (2px radius), diamond slider thumbs, circular dials with a 24-tick ring. Classic rounds to 7px.
- **Layout (Matterize, 940 × 660).** A left control panel with three big knobs (160 × 150 cells at y = 80, 236, 392) and the Ceiling slider at y = 560. A right panel with the header (Bypass 112 × 32 at y = 24, preset bar 262 × 32 right-aligned, undo, redo and help buttons beside it), a 196px display at y = 66, then tabbed knob rows. Credit line at the bottom, 16px from the edges.
- **Layout (Warband, 900 × 584).** A live map (540 × 432 at x = 20, y = 64) on the left; a right panel with five tabs (ARMY, VOICES, SPACE, OUTPUT, TONE; 26px tall, pages 36px below) of slider rows (22px) and toggles, a six-way ShapeGrid and a Re-roll button. Header at y = 18, 30px tall: undo, redo, Bypass (66), help (26) and the preset bar (270, right-aligned). Footer: licence button at the left, style switch in the middle.
- **Motion.** Knobs glide to new values and glow while hovered or dragged (`SkMotion.h`). Nothing else animates.

## Colour usage rules
- Text is `fg` on `bg`, `bg-raised` or `bg-glow`; labels are `muted`. Text on a filled `accent` is `ink`.
- Value arcs use `accent`; tracks use `line` (right panel) or `panel-track` (left).
- Classic's `panel-dim` on its light panel is under 4.5:1 (about 3.3:1); it is the source's own pair and only used at label size. Do not use it for body text.

## For Claude Code: reuse across plugins
1. Take colours from `grimoire::col::*` (Grimoire.h) and, in Matterize, the `mzui::` palette set by `mzui::applyStyle()`. Token map: `bg`=col::bg, `bg-raised`=col::bg2, `bg-glow`=col::glow, `line`=col::line, `line-soft`=col::lineSoft, `fg`=col::fg, `muted`=col::muted, `accent`=col::ember, `accent-hi`=col::emberHi, `accent-2`=col::bone, `accent-3`=mzui::violet (Grimoire 0xffc0503f), `ink`=col::ink.
2. Draw controls with the shared helpers: `grimoire::sigilKnob`, `grimoire::button`, `grimoire::display / body / italic`, `sk::motion::animate / drawHalo`, `sk::sigil` for preset sigils.
3. `MzKnob`, `MzHSlider`, `MzPowerButton`, `MzPresetBar` and `mzui::` live in `MatterizeUI.h` and are Matterize-only. For another plugin, copy their structure (or, if you want one shared copy, lift them into `Common/Source/SummonerKit` as opt-in) rather than redrawing from scratch. Kit plugins already share a Grimoire UI; keep their current look.
4. Warband keeps its current art. Do not restyle plugins unprompted: the repo's rules say kit changes are opt-in and any plugin change bumps its `VERSION` and `VERSIONS.md`.
5. Warband's `wt::` palette maps as: `bg`=wt::bg, `bg-raised`=wt::panel, `map-bg`=wt::mapBg, `line`=wt::border, `line-strong`=wt::line, `fg`=wt::text, `muted`=wt::dim, `accent`=wt::brass, `accent-hi`=wt::alert, `accent-2`=wt::steel, `accent-3`=wt::rust, `tree`, `spark`. Its widgets (`WtRow`, `WtToggleRow`, `WtShapeGrid`, `WtTextButton`, `WtArrowButton`, `WtPresetBar`) live in `WarbandUI.h` and are Warband-only.
6. New window sizes: keep the 16px edge inset, 24px header margin and 32px control height from the spacing tokens.

## Not synced
Read from Matterize, Warband's `WarbandUI.h` and Grimoire.h. Other plugins' editors were not read, so their local colours and sizes are not in this system. Not yet documented: Matterize's main display and tab rows, Warband's live map drawing (only its colours), the help panel and the Warband preset bar's differences from Matterize's. Previews are HTML redraws of the C++ and show the Grimoire theme.
