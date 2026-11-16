# Revenant - a reversed-reverb swell before every phrase

Group `alternative`, a Rite. Engine `RevenantDsp.h` (plain C++; uses `aether::Engine` for the pitch, via a relative include of `../../Aether/Source/AetherEngine.h`).

## Why it can work in playback
The plugin reports a latency L (Look-ahead). Output at timeline position p is computed when the input has reached p + L, so a swell placed at p - Swell - Gap is still in the output's future when the phrase starts arriving. Condition: L >= Source + Swell + Gap + 0.35 s of working margin; Swell is shortened to fit.

## Per phrase
1. Onset: fast envelope above a gate (Sensitivity) after Pause of quiet. 2. At onset + Source: the head is read from the delay ring and run through Aether (Swell Pitch; a +12 copy for Shimmer), a few samples per call. 3. The 8-line reverb (`sk::Fdn8`) rings for Swell samples. 4. The ring is read backwards with the Curve power, Width and Tone applied, and added into the output timeline ending Gap before the onset. One phrase at a time.

## File render
`RevenantEditor.cpp` job: the loaded sound is run through a fresh engine with a lead-in of silence (Swell + Gap + 0.5 s), the first L output samples are dropped, and two takes come out (voice and swell, swell only).

Tests: `tests/t_revenant.cpp`.

## Modes (1.1)
Render (default): ARM INPUT records the next sound (`sk::Capture`, memory slot 0, saved with the session); the editor's TakeSet renders two takes with `processEngine` (a lead-in of silence, the first Look-ahead samples dropped); AUDITION plays the stored sound through the same engine on the track (run ahead by the look-ahead). Latency 0, the track passes through. Live: as 1.0.
