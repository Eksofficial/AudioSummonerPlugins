# Console II

The second set of slate consoles (`plugins/console2/`): Warden, Vault and Fray. Same kit, skin, page 2 EXTRAS, Link rings, drop-down choice keys and
surround support (mono through 7.1) as the first Console set (`plugins/console/`). Paid, 25 USD each; bundle key `console2` (product 207).

## Warden (1.0.0): gate / expander, de-esser, limiter
The chain runs gate, de-esser, then limiter. The sound is delayed 5 ms (2 for the gate's look-ahead, 3 for the limiter's), reported to the host.
- **Gate / Expander:** Off, Gate (closes to Range) or Expander (by Ratio). A sidechain high-pass and low-pass, Threshold, Hysteresis, Hold, Attack, Release.
- **De-esser:** Split Band (turns the sibilant band down), Wide Band (turns the whole sound down), Clicks (softens short bright bursts: mouth clicks, cable ticks).
  Frequency, Width, Threshold, Ratio, Range, Attack, Release; Listen plays the band; Find the S moves the band to where the hiss is (three detectors, 5, 7 and 9.5 kHz).
- **Limiter:** Input push, Ceiling, Release (or Auto Release: faster after a lone peak, slower after a long loud passage), Character (Clean, Soft clip, Warm), Link,
  Safe Export (ceiling can never be above -1 dB). True peak is found between samples (a cubic through four samples).
- **Link:** 100 % makes every channel follow the loudest: the limiter turns all channels down together, the gate and de-esser follow the loudest channel's level.
- **Report:** the highest peak, the most the limiter took off, the momentary loudness, where the de-esser listens. RESET REPORT clears it.
- **Surround:** mono, stereo, 5.1 and 7.1; the LFE is left alone by the gate and de-esser unless switched on, always counted by the limiter.
Not done: a batch pass over a folder, loudness targets beyond Safe Export.

## Fray (1.0.0): distortion, saturation, tremolo
- **Drive:** 24 modes. Warm: Tape, Tube, Triode, Pentode, Transformer. Hard: Soft and Hard Diode, Hard and Soft Clip, Rails. Wave shapers: Sine Fold, Triangle Fold, Sine Shaper. Octaves and harmonics: Half and Full Rectify, Octave Fuzz, Chebyshev 2 (even), Chebyshev 3 (odd), Harmonic Stack. Fuzz. Digital: Bit Crush, Sample Reduce (neither is oversampled), Dead Zone, Staircase.
  1 Band drives the whole sound with the Low mode; 3 Bands splits at two crossovers (page 2), each band its own mode and drive, so the bass can stay clean. A level-match number (measured when a setting changes) keeps the loudness about even. 2x oversampling (8th-order filters) on by default.
- **Tremolo:** Sine, Triangle, Square, Saw Up / Down, Opto (fast attack, slow fade), Harmonic (lows and highs swing against each other), Stutter Gate, Random Steps, Smooth Random, Ducker (the sound ducks after its own loud hits), Engine, Power Fail (a wobble that slows and dies, over and over). Rate or Sync (note value, locked to the host position), Depth, Shape (wave skew, or the on-width for Square and Stutter). Order: Drive then Tremolo, or Tremolo then Drive.
- **Tremolo to Drive / Follow / Bias:** the tremolo or the sound's own level move the drive; Bias pushes the wave off centre for even harmonics (DC removed).
- **Damage and Seed:** Damage adds drive to every band and random dropouts (2 to 40 ms dips, more often as it rises). Random modes and dropouts are functions of the Seed: same seed, same pattern.
- **Surround:** every channel is driven alone. Spread offsets the tremolo phase per speaker: stereo, the right leads the left; 5.1 / 7.1, it travels L, C, R, rear, side (360 = one turn). LFE untouched unless switched on. No latency.
Not done: a modulation matrix, per-band tremolo, a Course / one-dial render of the whole journey from clean to broken.

## Vault (1.0.0): reverb
- **The room:** 16 delay lines (18 to 80 ms before Size, which scales them 0.25 to 3x), a 16x16 Hadamard mix, three all-pass diffusers on every input channel, delay reads that wobble (Modulation, Mod Rate). **Room Seed** gives the delay lengths, the injection and output patterns and the reflection times: the same seed is the same room.
- **Decay map:** four bands (below 250 Hz, 250 to 1 kHz, 1 to 4 kHz, above 4 kHz). Decay is the middle; Bass Decay (50 = the same) lengthens or tightens the lows; Damping shortens the highs. The screen draws the four times.
- **Tail shaping:** Bloom (the tail fades in over up to 1.5 s after a sound starts), Cut Length (gates the tail that many ms after the sound stops), Freeze (feedback to unity, input off), Duck (the tail turns down while sound plays), Shimmer (a pitch-shifted copy fed back; octave up, fifth up or octave down), Low Cut / High Cut on the wet only.
- **Place:** one dial for distance: the dry sound drops up to 6 dB, the early reflections fade, the pre-delay grows by up to 30 ms and the tail gets duller.
- **Surround:** each speaker takes its own +-1 mix of the 16 lines (decorrelated tails); the 8 early reflections go to speakers round the ring (L, C, R, rear, side); Width is a mid / side on each left / right pair; the LFE passes dry unless switched on.
Not done: a tail render, a reverse swell, per-band Size.

## Thud (1.0.0): low-end designer
See `docs/THUD.md` for the design. Built as planned with these changes: Low-End Lock is measured above 4 x Lock (not 2 x), 40 parameters, 41 presets, Make Room uses a low-pass at 4 x Pitch (150 to 400 Hz) so the phase of the ducked lows does not leave a hole in the cut.
