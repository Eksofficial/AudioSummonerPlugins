# Sanctum plates, re-rendered for bigger controls and writing (spec for a Blender run)

Status: done in Sanctum 0.9.0 (2026-12-14): all 22 plates re-rendered at 900 x 2100, six bays in one view, no VIEW button (Kristoff chose six bays at full size over a zoom). The notes below are the brief as it was written.
Was: not done. Written 2026-12-14 for whoever runs the Blender pipeline (`plugins/rack/Sanctum/art/blender/`, needs `bpy` under python3.13;
there is none in the cloud sessions). Kristoff's ask: "the 3D renders are great but the controls are tiny and the text even more so".
Sanctum 0.7.0 already offers VIEW: BIG (the same plates at 1.4x, six bays). This brief is the real fix: the plates themselves change.

## Goal
At the same window, the controls and the engraved writing are about 1.5x larger *relative to the plate*, by making each plate wider and its
writing and parts bigger, not by scaling the picture. The look, light, materials, hero pieces and card concepts stay as they are.

## What exists now (so the numbers below make sense)
- A plate is rendered at 600 x 2100 px ("kit 2x px", `M.PW, M.PH` in `specs6.py`) and exported to 292 x 1000 (`export.py`: `S2 = 1000 / 2100`,
  `PAD = (292 - 600 * S2) / 2`), which the editor shows as a 146 x 500 bay (`Card::kW, kH`). So one design pixel is 4.1 render pixels.
- Control sizes in render px: big knob r 36 to 60, small knob r 28 to 40; labels `lsize` 19 to 21, tick numbers `nsize` 16, selector positions
  `psize` 16. At 292 px wide in the editor a label is about 9 design px high: that is the "tiny" text.
- Controls and their exact places are in `specs6.py` / `specs16.py` (`controls`, `labels`); `art/rack.py` turns the manifest into
  `Source/SanctumArt.h` (where each control sits, which strip, its size).

## The change
1. **Wider plate, same height.** Plate 600 x 2100 -> **900 x 2100** render px (a bay of 219 x 500 design px, 438 x 1000 exported at 2x).
   The extra width is used by the controls and writing, not by empty space. Hero pieces keep their size and stay centred.
2. **Writing 1.5x:** `lsize` 21 -> 32, 19 -> 29; `nsize` 16 -> 24; `psize` 16 -> 24; engraved card name and the line under it 1.4x; the
   foot line ("SODALITAS VELI - MMXXVI") 1.4x. Keep letter spacing proportional. Labels must still sit clear of their control (`ldy`, `numr`, `lr`
   grow by the same factor) and never touch a neighbour's label: if two do, shorten the label ("Presence" -> "Pres.") before shrinking it.
3. **Controls 1.4x:** every knob, selector, toggle, button and slider cap radius `r` x 1.4 (cap and slot widths with it; slider travel stays
   the same or longer). Filmstrips are re-rendered at the new size (64 frames, 270 degrees, as now); `export.py` writes the new `W` into the manifest.
4. **Re-flow each card's controls** in the wider plate (rows of three where there were four if needed; the fader cards, Litany and Binding,
   keep their four faders side by side and gain spacing). Order top to bottom stays: hero, main controls, secondary controls, In switch, foot line.
   Do not add or remove controls; parameter ids in the specs do not change.
5. **Meters and glows** (needle swings, lamps, ladders, grids, the Flagellant candle) move with their hero piece; their `Src` mapping is unchanged.
6. **Flagellant** is built by `art/flagellant.py` on its own: give it the same width and the same writing and control factors.
7. All 22 plates, including `plate_empty` (900 wide, blank).

## Export and code
- `export.py`: `S2` stays 1000 / 2100; `PAD = (438 - 900 * S2) / 2`; bay output 438 x 1000. Run `export.py NAME [spp]` per card, then
  `python3 -I rack.py <flagellant out dir>` to regenerate `Assets/` and `Source/SanctumArt.h`.
- Editor (code, small): `Card::kW` 146 -> 219 (a bay is 219 x 500 design px); the plate and every control are placed from `SanctumArt.h`, so
  nothing else moves. In `Window` (`SanctumEditor.cpp`): `pitch()` 150 -> 223, `bayLeft()`, the shadows and rail holes follow `kW`; VIEW ALL then
  shows five bays (5 x 223 = 1115 in the 1320 stage) and VIEW BIG (the 1.4x zoom) is dropped or kept as a 1.2x third view (four bays).
  The module preset bar already takes its width from the bay.
- Bump Sanctum's version (MINOR), add a VERSIONS.md line and update `docs/SANCTUM.md`.

## Acceptance
- At the default window scale, a knob label reads at 13 design px or more (now about 9); a knob is 44 to 70 px across (now 30 to 50).
- No label overlaps another label or a control (`tools/screenshots/run.sh Sanctum` and look at all 22 cards via `SHOT_SET=slot1=<id>,...`).
- Every control still sits where `SanctumArt.h` says (turn each in the drawn window; the frame follows the value).
- Plates look the same in material and light as the current ones (same seeds, same light rig; only size and layout change).
- Assets stay under about 12 MB in total (the kit embeds them as binary data).

## Not part of this
- No change to sound, parameters or presets. No new cards. No change to the Rite frame or the preset bars.

## Test render (2026-12-14, Veil)
Blender 5.3.1 runs here (`pip install bpy openexr numpy Pillow`, python3.13). One card takes about 10 to 17 minutes on 4 cores.
The scripts now take `PLATE_W=900` (plate width in kit 2x px; default 600 = no change), `ASSETS_DIR=<dir>` (write the images there, not into
`Assets/`) and `MAPCACHE=` (empty: ignore the cached maps, which are for the 600 plate). `specs_wide.py` holds the wide spec of each card as it is converted (Veil first):

    cd plugins/rack/Sanctum/art/blender && mkdir -p /tmp/bl /tmp/out
    MAPCACHE= PLATE_W=900 ASSETS_DIR=/tmp/out python3 export.py VEIL 4

Veil, wide (900 x 2100): knob radii 52 -> 76 (high and low pass), 36 -> 54 (drive), 40 -> 58 (haunt), selector 34 -> 50; labels 21 -> 30, tick numbers
14 -> 21, selector positions 16 -> 24, title 62 -> 88, "FILTER" 19 -> 28, the maker line 17 -> 24; the window hero stays the same height and grows 140 -> 240 wide.
Knob frames went from 103 to 147 px (1.43x). Known gaps: the In toggle and its IN / OUT writing did not grow (the toggle size is fixed in the exporter's crop),
and the tick numbers on the knobs are still small. Only the Veil spec is converted; the other 20 cards still need theirs in `specs_wide.py`.
