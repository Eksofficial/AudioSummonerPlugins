# Cataclysm: a bass and sub generator that follows what you play into it

`plugins/alternative/Cataclysm`, group `alternative`, a wide Hand, free, 1.4.0. Engine tested offline on synthetic sounds; the editor is not compiled (no JUCE here); not heard. This page describes the engine as of 1.4.0; the changelog in `VERSIONS.md` has the history.

## What it does
Put it on a track or a bus. It makes bass and sub from the sound's own loudness and pitch, and your sound still passes through (Dry; Dry Lows Cut clears its bottom end for the new bass).

1. **Listening.** The input is made mono and low-passed at **Detect Low-pass** (500 Hz, a 4th-order filter). A YIN pitch tracker runs on a 4 kHz copy of that low band (80 ms window, a result every 20 ms, a median of three results, held through silence). The loudness comes from the same low band (**Follow Source** = Low Band) or from the whole sound.
2. **Level.** A follower (Attack, Release) in dB; nothing below the **Threshold**; **Window** dB above it is the range up to full bass; **Curve** bends it. **Follow** 0 holds the bass at full level whenever the sound is above the Threshold; 100 tracks every dip. **Hits** (a fast follower jumping over a slow one; **Hit Sensitivity**) fire **Hit Drop** (the bass starts high and falls onto its note) and the **Boom** type.
3. **Pitch.** Tracked or the fixed **Note** (switch **Track Pitch** off; the TRACK button or a double click on the card does the same), then **Transpose**, **Quantize** (chromatic, major, minor, pentatonic, fifths, octaves, in a **Key**), then **Fold to Range** (by octaves into **Floor** .. Floor x 2^**Span**, so a 440 Hz tone gives a bass A), then **Glide** (in log pitch).
4. **Voice**, ten **Types**: Pure Sub (a warm sine; Shape warms it, Detune beats a second sine against it), Saw Stack (1 to 7 band-limited saws; Shape = how many, Detune = spread), Pulse Wall (two pulses with a slow PWM), Reese (three saws whose detune breathes), FM Growl (a sine with two modulators at 1x and 2x, the index grows with the level; Detune makes them beat), Wavetable (8 built-in single cycles; Shape = position, the level pushes it on), Throat Choir (24 harmonics under a formant that Shape and the level move), Iron (a sine ring-modulated by a root-two partner plus inharmonic bell partials), Rumble (brown noise through two tracked resonant band-passes) and Boom (a decaying sine with a pitch fall; Shape = tail, Detune = click).
5. **Body**: Type -> 4-pole low-pass (**Filter**, **Resonance**, **Filter Follow** opens it up to four octaves with the level) -> **Drive** with six **Distortions** (Soft, Tube, Fold, Hard Clip, Rectify, Crush) -> **Top Cut** -> DC block -> **Bass** level.
6. **Sub**: a clean sine (**Sub Octave** puts it an octave down) added after the drive, so it stays pure.
7. **Space**: split at 140 Hz. The lows stay mono. The highs get a chorus (**Width**) and a dark 8-line reverb (**Cavern**, **Cavern Time**). Then **Slam** (the kit's three-band squash), the dry sound, **Output** and a bass-safe true-peak limiter (**Ceiling**, 8 ms).
8. **Look-ahead** (Off, 30, 60, 100 ms): the dry sound, the level and the hits are delayed; the pitch tracker is not, so the pitch of a note is known when its bass starts. The plugin reports that latency (plus the limiter's 8 ms).

## Window
The Rite card: a seismograph of the last two seconds of output, the note name and Hz, the Type, a tracking light, cracks that open with the level and rings that leave the centre on every hit. Eight dials: Shape, Bass, Sub, Drive, Cavern, Width, Dry, Follow. TRACK and NEXT TYPE. The gear drawer has three pages: pitch, following, sound and output. 23 presets. Linked to Puppeteer (`kLink`).

## Tested offline (`tests/t_cataclysm.cpp`, synthetic input only)
- Tracks A1 55.00, E2 82.41 and C2 65.42 Hz from a harmonic bass line (the tracker reads 55.00, 82.41, 65.42); a 440 Hz tone folds to 110.65 Hz (A2).
- Fixed note exact; Quantize snaps A# in A minor to a scale note.
- Thumps give bass on the hit and silence between (rms 0.61 against 0.00003 with Release 40 ms); hits are found; Follow 0 holds a quiet input louder than Follow 100.
- Every Type and every preset: finite, no overshoot above the ceiling, repeatable bit for bit; every Type x every Distortion with every dial at its maximum and loud noise in; every dial at its minimum; 44.1 and 96 kHz.
- CPU: about 4 to 7 % of one core at 48 kHz (a desktop build, -O2).

## What this cannot show
Nothing here was heard. The numbers come from synthetic bass lines and thumps. Still to find out with real material: how the tracker copes with a real voice, a noisy room or a kick with a long pitch fall; whether the type levels are balanced by ear (the body goes through the drive after the level, so quiet notes distort less); whether 140 Hz is the right split; whether the distortions alias audibly at high Drive (no oversampling yet; the first fix is 2x around the drive); the preset values (first guesses).

## To do
A first build (send compile errors in one batch), then audition on kicks, impacts, footsteps, a growl and a voice, and tune from notes.


## 1.4.0 additions (the changelog has the numbers)
- **Glue** (bus compressor on the bass and your sound, deaf below 90 Hz) and **Squeeze** (compressor on the bass alone) are in the chain after the bass is summed and before the final limiter; both are exactly off at 0.
- **Edge**: a parallel hard saturation of the body, band-passed to 120 Hz to 1 kHz, stronger for 70 ms after a hit. **Sub Warmth** warms the sub.
- **Pitch**: a result every 10 ms from four window lengths, an octave-down check, a stability stage (Pitch Stability). Transpose is applied after the fold.
- **Level**: a peak detector that holds half a period, then **Auto Level** (the full bass at the recent loudest part of the input).
- **Defaults** are lower and darker (Floor 26, Span 1.4, Filter 200, Top Cut 800 at 24 dB per octave).
- **Pictures**: the four cards draw live data from the engine's `View` (a cycle of the voice before and after the drive, 3 s trails of the pitch, the level and the hits, the compressors' gain reduction).
- Tests: `tests/t_cataclysm.cpp` (everything) and `tests/t_track.cpp` (the pitch battery and the level follower).
