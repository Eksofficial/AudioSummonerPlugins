# Book II redesign: the chassis (built 2026-11-12)

**Status: built.** The decisions below were made (Dusk only, the same knobs as the other plugins, cables on every Book II plugin, no new font, Legion/Siegecraft/Harbinger untouched). It is `EditorSpec::frame = 2` in `SkUI.h`; Gauntlet, Castbound, Leviathan, Lich, Loot and Portal use it. The first mockup (`book2-redesign-mockup.html`, Pale) went further than that toward the reference and is kept only as the concept. The reference feel is a soft, tactile, light "rack": pale lavender chassis, white knobs, dark navy module headers with power buttons, M and S, in and out jacks with patch cables, and dark glass displays set into the plates.

## Philosophy
1. **The glass is the magic.** One dark glass per plugin holds its own picture (Gauntlet's highway, Castbound's target field, Leviathan's sea). The rest of the window is calm.
2. **A chain you can see.** Pages and bookmark tabs become modules on screen: power, name, mute, solo, four knobs and a small glass. Stages that feed each other are patched with cables.
3. **One control grammar.** Soft knob, tall switch, pill. Value shows while touched. Nothing under 11 px; labels 12 px.

## Layout (900 x 624, same window as today)
| Area | Box (x, y, w, h) |
|---|---|
| Header | 0, 0, 900, 64: seal, name, "Book II", preset pill (max 300 wide), undo, redo, Bypass, help |
| Cable rail | 0, 64, 54, 526 |
| Modules (3 or 4, equal height) | 52, 70, 500, 526; each 34 px header + body with four 76 px knobs and a small glass |
| Glass | 584, 70, 300, about 330 |
| Master row | 584, 464, 300, 132: three knobs and two tall switches |
| Footer | 0, 590, 900, 34: status left, style switch, credit line right |

## Components (new, opt-in: `SkBook2.h`)
- `Book2::Chassis` (frame, header, footer), `Book2::Module` (header, M/S, power, LED), `Book2::Jack` plus a cable painter, `Book2::Glass`, `Book2::SoftKnob`, `Book2::SoftSwitch`.
- Plates and wells are drawn once into cached images at each window size; cables and the glass are the only live painting.
- Themes: **Pale** (reference) and **Dusk** (Grimoire soot with ember). The Classic | Grimoire switch maps to them, so the existing control stays.
- Fonts: one sans (DM Sans, SIL OFL) added to `Common/Fonts`; IM Fell SC stays for the plugin name and seal.

## Where each plugin lands
| Plugin | Modules | Glass | Master row |
|---|---|---|---|
| Gauntlet | Wisp, Well, Brazier, Bones | highway | Familiar, Dry/Wet, Output; Prediction, Lock |
| Castbound | Element, Your sound, Casting, Path | target field + charge strip | Dry/Wet, Output, Ceiling; Input hits, Lock |
| Leviathan | Water, Life, Encounter, Space | the sea | Dry/Wet, Output, Ceiling; Lock, Binaural |
| Loot | Kind, Layers, Tuning, Trigger | card + curve | Rarity, Step, Chime, Sparkle, Shine |
| Lich | Body, Voices, Spells, Beyond | rune field | Pitch, Throat, Growl, Doubles, Dead |
| Portal | Mode, Motion, Teleport, The crossing | gate and realms | Crossing, Warp, Height, Room, Loop |

## Open decisions
1. Default look: Pale (the reference) or Dusk (Grimoire soot)? The mockup has both.
2. Cables: only where stages really feed each other (Gauntlet, Castbound), or drawn on every Book II plugin as flow decoration?
3. Do Legion, Siegecraft (the war-table frame) and Harbinger (Book IV) stay as they are? This redesign only touches the six Book II plugins.
4. A new sans font in the kit: yes or no.

## Decisions (2026-11-12)
1. Always Dusk, the same sigil knobs as every other plugin; the styles are merged (modules, jacks and cables, a glass, on the Grimoire soot with hairlines).
2. Cables on every Book II plugin.
3. Legion, Siegecraft and Harbinger: not yet.
4. No new font: IM Fell SC and Spectral everywhere.

## How it is built (SkUI.h)
- `skc::chassis` (set from `spec.frame == 2`), `Editor::layoutChassis()`, `paintChassisModules()`.
- Each tab is a module strip (`TextButton` tab branch): name, an arrow, an LED. The page sits in a `Viewport` under it.
- Left column x 24..326, y 64..536; strips 28 px, gaps 5 px; the open module fills what is left.
- The glass: `MapBase::endClip` draws the hairline edge and the falling shadow; gilt corners are skipped.
- Not done yet: per-module Power, Mute and Solo (they need a parameter each), and the one-accent rule (each plugin keeps its accent).

## The rack (frame 3, 2026-11-12)
Chosen from the alternatives canvas: modules with a small glass each, a big glass for the plugin's picture, and a master panel. The cables are **leylines**: flowing mana (a glow, a dark bed, a coloured core, motes of light that travel down it and speed up with the sound). Built in `SkUI.h` (`Leylines`, `addModule`, `moduleKnob`, `paintModuleGlass`); Gauntlet is the first plugin on it. Frame 2 (the chassis) stays for Castbound, Leviathan, Lich, Loot and Portal until they are ported.
