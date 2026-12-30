**Merged into Slumber 0.10.0 (2026-11-23): this is now Slumber's second stage (hidden behind its presets since Slumber 1.0.0). Whorl itself is retired (`retired/Whorl`). What follows describes the engine.**

# Whorl

A stereo multi-effect with a lot of built-in modulation. The functions follow the controls of a hardware multi-effect module; the name, the window and the text are Audio Summoner's own. Group `alternative`, free, a wide Hand in rust. Engine: `plugins/alternative/Whorl/Source/WhorlDsp.h` (plain C++; test: `tests/t_whl.cpp`).

## Signal flow
In -> Pitch (stage A) -> Delay (two lines, ping-pong by Spread; Pitch stage B and drive in the loop) -> Reverb (it takes the echoes too) -> Mod -> Color (Wet Only) -> Mix -> Color (Master) -> Output. Texture adds a layer after the effects (Post) or feeds them (Pre).

## The front (every bipolar control is off at the centre)
| Control | Left / down | Right / up |
|---|---|---|
| Delay | distorted repeats, darker each pass | clean repeats |
| Reverb | gated (cuts off when the input stops) | hall |
| Pitch | one octave down | one octave up (past half, the shimmer feeds the echoes) |
| Mod | flanger | chorus |
| Texture | granular rumble | white noise (both follow your playing) |
| Color | low-pass | high-pass |
| Motion | sample and hold, 0.25 to 8 Hz | LFO, 0.05 to 2 Hz |

Delay Range (Long up to 10 s, Mid, Short) with ten tempo steps each (Delay Time); Mix Mode Blend / Add; Texture Route Post / Pre; Color Acts On Master / Wet Only; Freeze. Details: Delay Tone, Spread, Reverb Size and Damping, Color Resonance, Mod Rate, Output, Follow Host Tempo or Free Tempo.

## Modulation
Sources: LFO 1 and LFO 2 (sine, triangle, saw up, saw down, square, smooth random, sample and hold; Hz or a tempo division; phase), the envelope follower (attack, release, sensitivity), the random source (division, glide). Each reaches eight destinations (Mix, Time, Delay, Reverb, Pitch, Mod, Texture, Color) by -100 to 100 % in the matrix on the MOTION Hand. A destination moves by its amount times the source, added to where its own control is (Mix by up to half the range, Time by up to 4.5 steps, the others across their whole range). Motion keeps its own fixed routes (Mix, Time, Delay, Pitch, Mod, Texture).

## Known limits
- The octave shifter is a four-tap delay line: a pure sine beats against its taps; pitched material with partials reads right.
- Written offline, not heard: tune from notes.
