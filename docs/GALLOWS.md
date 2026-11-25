# Gallows: design note (2026-11-25)

Not built, nothing heard. Group `alternative`, a Rite, free. Subtitle: *Gallows (Build and Hit)*.

Makes any sound hold its breath before the blow lands.

## Job
Turn a sound into the build-up and release of a hit: a trailer stinger, a boss reveal, a spell charge, a level transition.

## Core model
One **Arc** from 0 to 1 over a **Length**. The Arc moves five processes together in a musical, non-random way:
- the filter tightens
- the pitch sags
- a pulse gate accelerates
- a **Hush** ducks the signal just before the hit
- a sub-drop and the tail fire at the **Snap**

## Visible controls (5)
Length, Shape (how the arc curves), Hush (how long the silence is), Impact (weight of the Snap), Aftermath (tail length). The drawer holds filter range, pitch range, pulse rate and tail material.

## Two modes
- **Render.** ARM INPUT, play the sound once, and the plugin processes it offline with a known Snap point (Revenant's path). Allows reverse-style swells and an exact Hush.
- **Live.** The Arc runs from a trigger (button, MIDI note or host time position), with no look-ahead. It cannot know when the blow comes, so Hush is manual.

## Plate
A timeline arc with a marker and live curves for filter, pitch and gate. A big SNAP button fires the release early.

## Presets
Trailer Hit, Boss Reveal, Spell Cast, Horror Sting, Level Transition (each stores Length and Shape).

## Export
The full render, plus **Build only** and **Hit only** as separate files (a game cannot know when a blow lands). UCS names via Scribe.

## Engine reuse
Revenant's render path; tape-style resampling for the pitch sag (cheaper and steadier than Aether); the Hollow or Farcall tail for Aftermath. Puppeteer can drive the Arc.

## Offline tests (synthetic only)
No NaN in any preset, the Arc is monotonic, the same seed gives the same result, the Snap lands within a sample of the marker. These cannot show it sounds good: audition on real hits and stingers.

## Risks
- Live mode cannot match Render's precision.
- Pitch sag can sound cheap on tonal material.
- Overlaps Revenant and Castbound a little: the subtitle must say "build and hit".

## To decide
Render only for 1.0.0, or both modes? Suggested: Render first.
