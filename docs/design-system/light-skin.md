# Light skin (parchment)

A light look for the Audio Summoner plugins, drawn from the Warband mock-up (paper, dark brown ink, one orange accent). It replaces the cool-grey Light mode and the dark Grimoire for the plugins that opt in. Slate (the dark charcoal skin) is untouched.

Status (2026-12-21): Warband 1.23.0 (standalone code), Beastiary 1.36.0 and Ouroboros 1.20.0 (kit code: `SkUI.h` for Hand windows, `SkRite.h` for Rites). Drawn on Linux, default window plus the settings popups and drawers; not built for a DAW. Everything below is opt-in; nothing changes for a plugin that does not set the flag.

## Why
Both dark skins were hard to read for some people. The aim is legibility first: dark ink on a pale ground, controls with edges you can see, one accent that means "on".

## Opt-in
| Where | Flag | Set in |
|---|---|---|
| Standalones (`Grimoire.h`: Warband) | `GRIMOIRE_LIGHT=1` | the plugin's `plugin.cmake` (`target_compile_definitions`) |
| Kit plugins (`SkLight.h`, `SkUI.h`, `SkRite.h`) | `SK_LIGHT_PARCHMENT=1` | the plugin's `plugin.cmake` |

In the kit the helpers are `skc::parch()` (true when Light mode is on and the flag is set, and false while painting on a dark card, see below), `skc::raisedKey`, `skc::parchGrain`, `skc::parchFrame`, `skc::parchEdge()` and `skc::parchInk()` (`SkUI.h`). The ramp from the old light mode's lightness numbers to parchment is `parchment()` in `SkLight.h`. In a Rite, `applyLight()` also darkens the plugin's pale accent (the dark screen keeps the original in `screenPal()`).

The kit's light mode (the key in the header, `light-mode.txt`, shared by every plugin that has it) stays the switch. The flag only changes what "light" looks like. In a screenshot build a shared `main.cpp` compiles the inline palette code once, so pass the flag globally (`CXXFLAGS=-DSK_LIGHT_PARCHMENT=1 tools/screenshots/run.sh Name`), otherwise the window draws half dark.

## Tokens
| Token | Value | Use | Contrast on `bg` |
|---|---|---|---|
| `bg` | `#f2ebda` | the window | |
| `bg-raised` | `#fbf7ec` | cards, panels, key tops | |
| `bg-deep` | `#e6d9ba` | the glow at the top of the window | |
| `map` | `#e7dcc2` | maps and plots on a light window | |
| `fg` / ink | `#2b2018` | text, values, thumbs | 13.4 |
| `muted` | `#5c4c38` (Warband) / `#66553f` (shared) | labels, captions | 7 / 6 |
| `line` | `#c4b392` | section rules, panel borders (decorative) | 1.7 |
| `edge` | `#8c7a58` | outlines of every control, slider tracks | about 3 |
| `accent` | `#b04416` | on state, active tab, headings, preset key | 4.8 |
| `accent-hi` | `#cc5a22` | hover | |
| `gold` | `#b98c2e` | slider fill | 3 (graphic) |
| `ink-on-accent` | `#fdf6e6` | text on an accent fill | 5.3 |
| `blue` | `#3d6580` | Deep voices | |
| `rust` | `#a83a2a` | Giant voices | |

Rules: text is at least 4.5:1 (labels 7:1); anything you must see to operate (outlines, tracks, thumbs) is at least 3:1. `line` is for decoration only. Plugins with their own accent (Beastiary green) keep it, darkened until it passes 4.5:1 as text on `bg` or 3:1 as a graphic; do not use a pale accent as text.

## Surfaces
- **Paper:** `bg`, then a fine grain (a 192 px tile of brown specks at 2 to 7% and a few white at up to 10%), then nothing else. No gradients behind controls.
- **Frame:** a double rule, 1.6 px in `muted` at 5 px from the edge and 0.8 px at 55% at 9 px, replacing gilt corners. Maps and plates get a 1 px `edge` outline.
- **Plates and screens** (Beastiary's plate, a picture box, Ouroboros's ring screen) stay dark, in the plugin's own colours, with their own light text. They are the "instrument window" in a light frame. Do not lighten them.

## Controls
- **Slider:** a 7 px track filled `bg-raised`, 1 px `edge` outline, the fill inside (1 px inset), a cream diamond thumb (r 8) with a 1.2 px ink outline and a soft shadow. No tick marks, no default notch. Hover brightens the fill. The fill is gold in Warband and the plugin's own accent in the kit (from zero for a bipolar range).
- **Key (button, arrow, S / M, shape cell):** a raised rounded rectangle: shadow (black 12%, 1.6 px down), a gradient `bg-raised` to `#eee5cf`, 1 px `edge`. On: ember gradient, outline `accent` darkened, text `ink-on-accent`. Pressed: one pixel down, lighter shadow. Hover: outline `accent`.
- **Preset bar:** two raised arrow keys and the name on an ember key with its sigil and menu arrow in `ink-on-accent`.
- **Tab:** text only, `muted`; the active one in `accent` with a 2 px underline 28 px wide.
- **Toggle (pill):** off: `bg-raised` with `edge`; on: ember with `ink-on-accent` knob.
- **Dial:** unchanged drawing (value arc in the accent, ring of ticks, pointer in ink).
- **Disabled:** alpha 0.62 at least (about 4:1 on paper; `grimoire::dimmed()` in standalones, `skc::dimmedAlpha()` in the kit; the dark skin keeps its 0.3 to 0.45), and the row says why in the value slot.
- **Licence key (ENTER KEY / UNLICENSED):** a raised key in the kit's lettering, never a system button.
- **Map:** voice dots larger (x1.4), Voice in `accent`, Deep `blue`, Giant `rust` ring, High dark gold; trees `#a9b48a`.
- **Credit line:** full strength `muted` (small text on paper).

## One rule for every plugin (audit 2026-12-21)
- **One setting.** `AudioSummoner/light-mode.txt` (`light=1`) decides for every plugin that has the skin, standalones included (their "Slate | Light" switch writes it too). Where the switch sits differs by family: a Slate | Light switch (standalones), a key in the header or settings row (kit), a LIGHT MODE button in the drawer (Cantrips).
- **Fill colour.** A fill is the plugin's own accent: gold in Warband and the Cantrips (their accent), ember or the plugin colour elsewhere. Never a fixed colour across plugins.
- **Plates.** Screens that show data or pictures (analysers, the Rite dial card, Vessel's plate, Cantrip scenes) stay dark in a light window. Only Warband's map is paper, as in the mock-up.
- **Keys.** Raised everywhere the shared drawing is used (`grimoire::button`, `grimoire::lightRaised`, `skc::raisedKey`); the Cantrips keep their flat pixel look on purpose (pixel font), with paper colours.
- **Frame.** Paper grain (`grimoire::background`) and a double rule (`grimoire::lightFrame`, `parchFrame`) on every window.
- **Lines.** Panel borders `#a89770` (about 2.6:1); control outlines `edge` `#8c7a58` (3:1 and over); pure decoration may stay `line`.

## Dark cards inside a light window
A popup, drawer or plate that stays dark must draw with the dark look, not the parchment one, or its keys become cream with cream text (this happened in Beastiary's output settings). In the kit this is automatic: those cards swap `skc::text` to the light text, and `skc::parch()` is false while it is light. Anything new that sits on a dark card needs the same swap.

## What not to do
- No dark text on a dark plate by accident: anything drawn on a plate uses the plate's text, not `fg`.
- No `brighter()` hover on a light ground (it vanishes); darken or switch to `accent`.
- No semi-transparent ink for body text; alpha under 0.7 fails contrast on paper.
- No pale accents as text (yellow, lime, light green).

## Checklist before a plugin opts in
1. Set the flag; screenshot the default window, every page, an open menu, the settings drawer, a disabled control, hover and a loaded sound.
2. Measure the accent as text and as a graphic on `bg`; darken it if needed.
3. Find hardcoded colours (`Colours::white`, `Colours::black`, `Colour (0x...)`) in the plugin's editor and its art; each is either a plate (leave) or paper (map it to a token).
4. Bump the plugin's `VERSION`, add the `VERSIONS.md` line.

## Seen in Beastiary and Ouroboros (2026-12-21)
- Works: paper, double rule, outlined sliders, raised keys, the preset on an accent key, dark plates and cards in a light frame. Beastiary's green and Ouroboros's pale green needed darkening (x0.45 and x0.55) to read as text.
- Fixed on the way: the version label at the top of a Rite sat under the double rule and the help button (the credit line at the foot already carries the version, so it is not drawn in parchment); cream keys on a dark popup (above).
- Open: card values under the dials are the darkened accent at partial strength (readable, a little light); on a dark card the darkened accent is dimmer than before (slider fills in Beastiary's output settings); "PACK BEHAVIOUR" now reads (OFF) so it fits; Rite pages other than the main window and the settings drawer, the About page and tooltips were not looked at; nothing is built for a DAW.
