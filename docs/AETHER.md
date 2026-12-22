# Aether - live pitch and formant shifter

Group `alternative`, a Rite (`SkRite.h`). Engine `AetherEngine.h` (plain C++, `aether::Engine`), kit wrapper `AetherDsp.h`. Revenant also runs this engine (Live quality, Spectral mode, Stereo Link off).

## Why a new engine
The Gemini draft (AetherShift) had the right ideas (Signalsmith-style tonality limit, true-envelope formants, IPD copy) but did not shift correctly. Research basis: Laroche and Dolson (1999, improved phase vocoder: peak shifting with regions of influence, phase locked to the peak), Signalsmith Stretch's design notes (locally 1:1 maps around partials, tonality limit, copy the inter-channel phase difference from the input), true-envelope cepstral smoothing for formants, YIN (de Cheveigne and Kawahara 2002) for the pitch tracker, TD-PSOLA (Moulines and Charpentier 1990) for the grain mode.

## Modes
- **Spectral** (default): STFT (Hann, 4x overlap; 8x at Ultra), analysed zero-phase (frame rotated by N/2, so a partial's main lobe has one phase) -> peaks in the mid spectrum (Stereo Link: L + R, or L - R while the channels are mostly out of phase) or per channel -> each peak's true frequency from its phase advance -> peak and region move by the exact, fractional number of bins: every output bin reads the input at its fractional position (6-point Lagrange, with the interpolator's level loss on a Hann lobe undone from a table) and is rotated to continue the matched peak's output phase; regions that land on each other add (pitch down) -> same rotation on L and R -> optional Body, formant gain, Weight / Punch -> above Tonality Limit the original spectrum -> inverse FFT, window, overlap-add.
- **Voice**: as Spectral, but while the tracker hears one voiced note (and its harmonics are at least 3 bins apart) the regions are the harmonics n f0 +- f0/2 and each lands on exactly n f0 ratio with its own continuous phase (f0 refined each frame from the strong harmonics' true frequencies). Unvoiced, polyphonic or very low notes (110 Hz at Live) fall back to Spectral frame by frame; phases carry over both ways.
- **PSOLA** (1.7.0: where no voice is found it still shifts, with marks at a fixed 9 ms, a granular shift, instead of passing the sound through): time domain, for one voice. Analysis marks one tracked period apart, each on the peak of the low-passed waveform (within a sixth of a period); a Hann grain two periods long is cut at the analysis mark nearest each synthesis mark and laid period / ratio apart. Formants stay by nature with Keep Formants (grains read at rate 1); Keep Formants off reads the grains at rate ratio x formant (0.25..4), so formants follow. Gain 1 / sqrt(ratio / max(rate, 1)) keeps the level. Unvoiced sound passes through (grains at their own place, Hann at 50 %: the input exactly). Tonality Limit, Stereo Link, Quality, Body, Weight, Punch and Low Detail do not apply. 1.7.0: Weight (up to +18 dB, below 150 Hz, full from -6 st down) and Punch (up to +15 dB below 250 Hz, full from -4 st down, finds hits itself, so it works with Transient Focus at 0) are stronger, Transient Focus lets the attack through for up to 25 ms (the whole band above 70 %), and all three default to 0.

- **Chord** (1.22.0, `AetherChord.h`, class `aether::Chord`, run by `AetherDsp.h` in place of `Engine`): moves single notes inside a chord after any distortion. See the header's comment for the method. Notes come from the parameters (`note1..3`, `move1..3`), the notes' true pitch is tracked from there (within about a semitone). Output = delayed input + (new lines - old lines), so nothing moved is the input bit for bit. Works at sr / round(sr / 24 kHz); lines up to 9 kHz; the rest passes. A hit or a change of the notes cuts the analysis windows. Test: `tests/t_chord.cpp`.

## Pitch tracker (Voice, PSOLA, Formant Tracking)
YIN cumulative-mean-normalised difference on the mid, low-passed at 1.1 kHz (two Butterworth sections) and decimated to about 8 kHz; 75-1000 Hz; threshold 0.15, parabolic refinement, then refined on the full-rate low-passed signal. An estimate every 16 decimated samples (2 ms), for the time one longest period (13 ms) back. Confidence gate: voiced below a dip of 0.25 (0.38 while the note goes on) and above -66 dBFS; three estimates (6 ms) of dropout keep the last period. Continuity (1.6.0): a candidate more than 7 % from the last voiced period is taken only if the dip near the old period is worse by more than 0.12. With no clear dip, the dip at half the lag wins if within 0.08 (octave-below error); a clear dip with a dip at 2-4 times its lag under half as deep means a weak fundamental. Reading: median of three estimates, log-domain interpolation. Input: L + R, or L - R while the channels are mostly out of phase. Only runs when a mode or Formant Tracking needs it.

## Parameters
Pitch (+-24 st), Fine (+-100 ct), Formant (+-12 st), Keep Formants, Tonality Limit, Transient Focus, Stereo Link, Quality, Mix (dry is delayed to line up), Output, Weight, Punch, then (1.2.0, at the end of the table):
- **Mode**: Spectral (default) / Voice / PSOLA.
- **Body** 0-100 % (default 0): between the partials (outside +-2 bins of each shifted peak) the residual (the input with each partial's modelled Hann lobe, main lobe and first sidelobes, taken out) read at the stretched position bin / ratio, gain 1.5 (set on a synthetic voice with noise at -30 dB), equal-power blend with what the regions left there. Off on hit frames.
- **Formant Tracking** off / on (default off): the cepstral lifter follows the tracked pitch (0.5 sr / f0, between sr / 1200 and sr / 160; sr / 220 without it), the envelope rests on a running maximum one harmonic spacing wide (so it cannot follow single harmonics), the formant gain may reach +-30 dB (+-20 dB without it) and is smoothed per bin over frames (0.5; since 1.6.0 also without Formant Tracking, restarted on a hit). The envelope is built from the input magnitude.
- **Low Detail** off / on (default off): a second STFT twice as long (same overlap) shifts every partial whose input frequency is below 1 kHz; the first one shifts the rest and carries the band above the Tonality Limit. Each partial belongs to one STFT, so their phases cannot fight; a partial gliding across 1 kHz switches over in one frame.

## Latency (reported to the host; dry path delayed to match)
| Mode | Live | Balanced | Ultra |
|---|---|---|---|
| Spectral, Voice | 1024 (21 ms) | 2048 (43 ms) | 4096 (85 ms) |
| Spectral, Voice + Low Detail | 2048 (43 ms) | 4096 (85 ms) | 8192 (171 ms) |
| PSOLA (any Quality) | 1608 (33.5 ms) | | |
| Chord (any Quality) | 8708 (181 ms) | | |

Samples at 48 kHz; 88.2 kHz and up double the frame sizes (same milliseconds); PSOLA is 2.5 longest periods (75 Hz) + 8 samples at any rate. `Engine::kMaxN` = 16384 is the most it can be (`maxLatencySamples`). Changing Mode between PSOLA and the others, Quality or Low Detail resets the engine and the latency.

## Notes
- 0 st and 0 formant is the input delayed exactly, bit for bit, in every mode: while no shifted frame or grain reaches a sample, the output is the delayed input itself. Pitch and formant changes glide over a few frames.
- Attack (1.6.0, `Params::attack`, driven by Transient Focus in the plugin, 0 in Revenant): a time-domain onset detector on the input (peak followers, full band and above 1.5 kHz, fast against a slow average: a hit is a jump to 2.8 times the slow one at 70 %, 25 ms dead time). The engine's latency is its look-ahead: the gate is laid down on the output positions ahead of the hit (raised-cosine rise of 1.5 ms ending 0.5 ms before the sample that fired, hold 5 ms, fall 8 ms) and crossfades the output above about 250 Hz (one-pole) from the shifted sound to the delayed input. The low end stays shifted. Spectral and Voice only.
- Transients: a hit frame (spectral flux jump, Transient Focus) resets peak phases to the input's own and turns each region by -2 pi delta tau / N, where tau is the hit's delay from the frame centre (from the phase slope across bins) and delta the region's shift, so the hit stays at its own time.
- Peak picking: a local maximum is kept unless something 2-4 bins away is 28 dB louder (Hann sidelobes are -31 dB), so weak harmonics next to loud ones stay. No peaks are searched above the Tonality Limit.
- Partials closer than about two bins merge (50 Hz at Balanced): use Ultra or Low Detail for low, close chords.
- Keep Formants on a pure tone or a chord attenuates it (the input envelope there is low): use it for voices; leave it off for music.
- Fixed in 1.2.0: the kit wrapper never passed Weight and Punch to the engine (1.1.0 pitched down without them).
- Tests: `plugins/alternative/Aether/tests/` (`t_aether.cpp` checks, `t_quality.cpp` metrics and before/after, `-DOLD_API` against a 1.1.0 engine copy, `t_presets.cpp`). All synthetic: none of them can say a real voice sounds better.

## Summoner Link (2026-11-18)
Linked to Puppeteer (`docs/PUPPETEER.md`): any parameter can be threaded to its sources; the knobs show the offset. It publishes two signals for Puppeteer's Listen (Voice Pitch, Transient), beside its input and output levels. Without a Puppeteer it sounds and looks as before.
