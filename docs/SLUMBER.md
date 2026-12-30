# Slumber - a sleeping beast that dreams your sound back

Group `cantrips` since 1.0.0 (2026-12-30; before that a Rite in `alternative`). Effect, stereo in and out, no latency. Keyed (product 38).
Kristoff's brief: "hide a bunch of the controls and let the presets do the work", the drone always at 100 % follow, very few controls,
pixel art, "a happy accident kind of fx".

## What you see
Three bars (**Mix**, **Restless**, **Key**), **Roll Over**, **Go Back**, **Keep**, and the beast: a click on it is Freeze (held until the next click).
The gear holds Output and Lock Random. Everything else is set by the presets and has no control in the window.

- **Roll Over** picks a dream number from 1 to 999. The same number on the same preset is always the same sound. 0 is the preset as made.
- **Go Back** walks back through the last 40 dreams of this preset; the list is saved in the project (`dreams`, "preset|12,0,417").
- **Keep** saves "Ghost Choir, dream 214" as a user preset. **Key** is the note of the drone and the ringing; presets and dreams leave it and Restless alone (`factoryKeeps`).

## The files (`plugins/cantrips/Slumber/Source`)
| File | Holds |
|---|---|
| `SlumberParams.h` | the table (29 bed controls, Whorl's 70, then `dream`, `restless`, `key`, `classic`), `oldDefault()`, the 16 presets, help |
| `SlumberDream.h` | `dreamt()` (what a number does to a preset) and `Sleeper` (memory, self-filling loop, accidents, level) |
| `SlumberDsp.h` | the engine: the bed (since 0.2.0), then Whorl (`WhorlDsp.h`, once a plugin of its own), with the Sleeper's hooks |
| `SlumberProcessor.h` | old projects and presets (`upgradeState`, `upgradePreset`) |
| `SlumberArt.h`, `SlumberEditor.*` | the pixel room, the 16 dream pictures, the window |

Signal: `In + Drone + Loop + Accident -> Filter -> Resonator -> Echo -> Fog -> Whorl -> level -> Out`.

## Dreams
`dreamt()` nudges Tone, Fog, Drift, Wobble, Resonance and Echo by up to 10 % of their range, may move the pitch by an octave, a fifth or a fourth, then makes two or three
large changes out of nine: the loop (backwards, half, twice, quarter speed), ringing, echo time, wobble, a filter, Whorl's pitch, texture or motion, more drone.
A change of dream dips the output (12 ms down, 25 ms held, 25 ms up), so it does not click.

## Accidents
Six: backwards, half speed, twice as fast, stuck, a tape slip, a hum. Time is cut into slots of 3 s; whether a slot has one, and which, comes from the
song position and the dream number alone, so the same bar has the same accident every time (without a host position: a clock of its own).
Measured on synthetic signals: one every 6.5 s at Restless 40, every 3.4 s at 100, none at 0.

## The loop fills itself
Seven of the old presets used a loop that somebody first had to record, so part of them never played. The Sleeper keeps the last 8 s and loops the newest stretch.

## Level
A slow follower holds the output near the loudness of the input. It reads left and right as power (not a mono sum, which under-read wide sound) above 45 Hz, goes up in 0.12 s and down in 5 s.
Synthetic test, 157 random dreams: -8.2 to +8.0 dB against the input, 9 of them outside -6 to +5 dB; peak 0.993. CPU 4 to 5 % of a core at 48 kHz, 6.8 % at worst.

## Old projects
A project or user preset without `dream` opens with `classic` ("Old Sound") on: the 0.20 engine, every hidden control as saved, the drone follow as saved, no accidents.
Missing values come from `oldDefault()`, because the table's defaults are now the first preset. Roll Over, Go Back and Keep are greyed there; choosing a preset switches to the new sound.
Checked with the real processor: 40 projects saved by 0.20.0 sound the same (largest difference 0.0001). Automation and Puppeteer still reach the hidden controls.

## Tests
- `tests/t_dream.cpp`: dreams repeat, accidents land in the same place, block size and rate change nothing, levels, no clicks.
- `tests/t_slumber.cpp`: the old engine, in Old Sound.
Run them from the repo root as `CLAUDE.md` says.

## Puppeteer
Linked since 2026-11-18. It publishes Echo Level and Fog Level for Listen. The threads can move every control, the hidden ones too.

## Left
By ear: the 16 presets, how wild a dream is, the six accidents and their loudness. Its price (15 USD in `tools/gen-manual-json.py`), or free.
