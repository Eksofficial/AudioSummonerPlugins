# UI review, 2026-11-12 (screenshots and comments)

Screenshots of the Hand-frame windows taken in a DAW after the first build, with the comments made on them and what was done. Files are named `<batch>-<plugin>`; the `mock-*` files are the "The Hand in Two Sizes" mockups (the wide plate above tall cards) that the real windows are compared against. `daw-plugin-list.png` is the VST3 list of the audited install (all 45 plugins in the build, plus a leftover Descent).

## Batch 1
| Plugin | Comment | Done |
|---|---|---|
| Beastiary | Looks good. Double the presets. | 15 presets added (30). Beastiary 1.7.0. |
| Castbound | Change the blue to a more pleasing multicolor with some chromatic aberration; move the waveform, drag-spell, cast and arm input somewhere better. | Accent follows the Element (six palettes), light red/cyan fringes on the map; arm input removed from the map, one top row (waveform card, drag chip, CAST). Castbound 1.7.0. |
| Gauntlet | Looks good. Double the presets. | 21 presets added (38); none sets Lookahead or Prediction. Gauntlet 1.9.0. |
| Leviathan | Looks ok. | No change. |
| Lich (OUT tab) | Cut off at the bottom. | Hand frame squeezes an overflowing page to fit. Lich 1.11.1. |

## Batch 2
| Plugin | Comment | Done |
|---|---|---|
| Loot | Same comments as Castbound; replace "Your own layers" with 3 arm-record buttons that replace those layers. | Accent follows the Kind, top row tidied, ARM: CHIME / SPARKLE / SHINE. Loot 1.6.0. |
| Portal | UI ok, don't like the plugin; propose 3 reworks. Chosen: the crossing as a transition. | Transition mode, your sound, drag-out render, 8 presets. Portal 1.8.0. |
| Descent | Ditch completely. | Removed. |
| Harbinger | Overlapping text and cut boxes; no solo or mute; too large by default (all plugins should open at the same size); propose workflow improvements. | Text fixed (1.9.3); mute, solo, level per layer and calmer pages (1.10.0); every plugin opens at its design size. Engine work in progress: design pages per generator, build shape per Character, hit kinds, loudness target. |

## Batch 3
| Plugin | Comment | Done |
|---|---|---|
| Liturgy | Looks ok. | No change. |
| Conflux | Title is cut. | Title font smaller. Conflux 1.10.2. |
| Vessel | Looks good; all cantrips look great. | No change. |
| Conjure | Does not match the others, opens too small, tabs disjointed, text too small, no way to stop loops. Chose: move onto the shared window. | On the Hand frame, five tabs, a permanent PLAY / STOP / LOOP / PANIC row. Conjure 1.9.0. |
| Masonry | Looks ok; surfaces seem to do little; make the room plan interactive. | Wider material table (carpet is about -29 dB against stone), hover/click/drag on plan walls. Masonry 1.6.0. |

## Open
- Hollow: realism check done (6/10). Cheap fixes proposed, not applied.
- Harbinger: engine work (generators as synth-style pages, Character build shapes, hit kinds, loudness) and the DESIGN page, stems out.
- The real windows do not use the mockups' layout (wide plate above tall illustrated cards, grand layer cards); see the discussion in the session notes: the kit frame puts a card column beside the map.
