# Aether - live pitch and formant shifter

Group `alternative`, a Rite (`SkRite.h`). Engine `AetherEngine.h` (plain C++, `aether::Engine`), kit wrapper `AetherDsp.h`.

## Why a new engine
The Gemini draft (AetherShift) had the right ideas (Signalsmith-style tonality limit, true-envelope formants, IPD copy) but did not shift correctly. Research basis: Laroche and Dolson (1999, improved phase vocoder: peak shifting with regions of influence, phase locked to the peak), Signalsmith Stretch's design notes (locally 1:1 maps around partials, tonality limit, copy the inter-channel phase difference from the input), true-envelope cepstral smoothing for formants.

## Signal flow
STFT (Hann, 4x overlap; 8x at Ultra) -> peaks in the mid spectrum (Stereo Link) or per channel -> each peak's true frequency from its phase advance -> peak and region move whole bins to the shifted frequency, rotated to continue the matched peak's output phase -> same rotation on L and R -> optional formant gain (input envelope read at the Formant position over the envelope the shift left) -> above Tonality Limit the original spectrum -> inverse FFT, window, overlap-add. A transient (spectral flux jump, set by Transient Focus) resets peak phases to the input's own.

## Parameters
Pitch (+-24 st), Fine (+-100 ct), Formant (+-12 st), Keep Formants, Tonality Limit, Transient Focus, Stereo Link, Quality (Live 1024 / Balanced 2048 / Ultra 4096 samples of latency, 21 / 43 / 85 ms at 48 kHz), Mix (dry is delayed to line up), Output.

## Notes
- 0 st and 0 formant is the input delayed exactly. Pitch and formant changes glide over a few frames.
- Partials closer than about two bins merge (50 Hz at Balanced): use Ultra for low, close chords.
- Keep Formants on a pure tone or a chord attenuates it (the input envelope there is low): use it for voices; leave it off for music.
- Tests: `plugins/alternative/Aether/tests/`.
